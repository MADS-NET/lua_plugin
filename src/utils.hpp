#include <filesystem>
#include <nlohmann/json.hpp>
#include <siglua/siglua.h>
// The Lua built with siglua, included before sol2: otherwise sol2 prefers any
// <lua/lua.h> on the include path (e.g. Homebrew's, a different Lua version)
extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}
#include <sol/sol.hpp>

#if defined(_WIN32)
#include <Shlwapi.h>
#include <io.h>
#include <windows.h>
#define PATH_MAX MAX_PATH
#define access _access_s
#endif

#ifdef __APPLE__
#include <libgen.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <unistd.h>
#endif

#ifdef __linux__
#include <libgen.h>
#include <limits.h>
#include <unistd.h>

#if defined(__sun)
#define PROC_SELF_EXE "/proc/self/path/a.out"
#else
#define PROC_SELF_EXE "/proc/self/exe"
#endif

#endif

#ifndef INSTALL_PREFIX
#define INSTALL_PREFIX "/usr/local"
#warning "INSTALL_PREFIX not defined, using /usr/local"
#endif

#define LUA_ADD_PATH(lua, p)                                                   \
  lua["package"]["path"] = lua["package"]["path"].get<string>() + ";" + p

using namespace std;
using json = nlohmann::json;

namespace MADS {

// JSON to Lua, recursively: arrays become 1-based sequences, so matrices
// (arrays of arrays) reach siglua as it expects them; null becomes nil
sol::object to_lua(sol::state &lua, json const &j) {
  if (j.is_object() || j.is_array()) {
    sol::table t = lua.create_table();
    int i = 1;
    for (auto &el : j.items()) {
      if (j.is_array())
        t[i++] = to_lua(lua, el.value());
      else
        t[el.key()] = to_lua(lua, el.value());
    }
    return t;
  }
  if (j.is_string())
    return sol::make_object(lua, j.get<string>());
  if (j.is_boolean())
    return sol::make_object(lua, j.get<bool>());
  if (j.is_number_integer())
    return sol::make_object(lua, j.get<int64_t>());
  if (j.is_number())
    return sol::make_object(lua, j.get<double>());
  return sol::lua_nil;
}

std::filesystem::path exec_path() {
  char raw_path[PATH_MAX];
#if defined(_WIN32)
  GetModuleFileNameA(NULL, raw_path, MAX_PATH);
  return std::string(raw_path);
#elif defined(__linux__)
  realpath(PROC_SELF_EXE, raw_path);
#elif defined(__APPLE__)
  uint32_t rawPathSize = (uint32_t)sizeof(raw_path);
  _NSGetExecutablePath(raw_path, &rawPathSize);
#endif
  return std::filesystem::weakly_canonical(raw_path);
}

std::filesystem::path exec_dir(std::filesystem::path relative = "") {
  std::filesystem::path path = exec_path().parent_path();
  if (relative != "") {
    return std::filesystem::weakly_canonical(path / relative);
  } else {
    return std::filesystem::weakly_canonical(path);
  }
}

filesystem::path try_paths(vector<filesystem::path> paths,
                           filesystem::path file) {
  for (auto &path : paths) {
    if (!path.is_absolute()) {
      path = exec_dir(path);
    }
    if (filesystem::exists(path / file)) {
      return path / file;
    }
  }
  return file;
}

class LuaPlugin {

protected:
  void prepare_paths(json &params) {
    for (auto &path : params["search_paths"]) {
      _default_paths.push_back(filesystem::path(path.get<string>()));
    }

    _script_file = params["script_file"];
    _script_path = filesystem::path(_script_file);
    if (!_script_path.is_absolute()) {
      _script_file = MADS::try_paths(_default_paths, _script_path).string();
    }
  }

  void prepare_lua(string method = "") {
    _lua.open_libraries(sol::lib::base, sol::lib::package, sol::lib::string,
                        sol::lib::table, sol::lib::math, sol::lib::string,
                        sol::lib::os, sol::lib::io);
    // global `sig`, registered as the MADS dashboard does
    luaL_requiref(_lua.lua_state(), "sig", luaopen_siglua, 1);
    lua_pop(_lua.lua_state(), 1);
    for (auto &path : _default_paths) {
      if (!path.is_absolute()) {
        path = MADS::exec_dir() / path;
      }
      LUA_ADD_PATH(_lua, path.string() + "/?.lua");
    }
    _lua.script(R"END(
json = require("json")
MADS = {}
-- sample time of the current message in UTC seconds, like `t` in dashboard
-- scripts; nil when the message has no timestamp
function MADS:time()
  local ts = type(self.data) == "table" and self.data.timestamp
  return type(ts) == "table" and sig.time(ts["$date"]) or nil
end
function MADS.dump(o)
  if type(o) == 'table' then
     local s = '{'
     for k,v in pairs(o) do
        if type(k) == 'number' then 
          s = s .. k .. ", "
        else 
          s = s .. k .. ": " .. MADS.dump(v) .. ', '
        end
     end
     s = string.sub(s, 1, -3)
     return s .. '}'
  else
    if type(o) == "string" then
      return '"' .. o .. '"'
    else
      return tostring(o)
    end
  end
end
    )END");
    try {
      _lua.script_file(_script_file);
    } catch (sol::error &e) {
      cerr << "Error: " << e.what() << endl;
      exit(EXIT_FAILURE);
    }
    _self = _lua["MADS"];
    if (method != "" && !_self[method].valid()) {
      cerr << "Error: the script " << _script_file
           << " must define a function named MADS:" << method
           << "() that returns"
              " a valid JSON string"
           << endl;
      exit(EXIT_FAILURE);
    }
  }

  // a script's result: a JSON string, or a table encoded with json.encode
  json result_to_json(sol::object const &r) {
    if (r.get_type() == sol::type::table)
      return json::parse(_lua["json"]["encode"](r).get<string>());
    if (r.get_type() != sol::type::string)
      throw runtime_error("the script must return a JSON string, a table or nil");
    return json::parse(r.as<string>());
  }

  sol::state _lua;
  sol::table _self;
  string _script_file;
  filesystem::path _script_path;
  // those are the defauilt paths where the script can be found
  // RELATIVE to the current executable!
  // clang-format off
  vector<filesystem::path> _default_paths = {
      "./lua",      
      "./scripts",           
      "../lua",
      "../scripts", 
      "../../lua",
      "../../scripts", 
      INSTALL_PREFIX "/lua", 
      INSTALL_PREFIX "/scripts"};
  // clang-format on
};

} // namespace MADS