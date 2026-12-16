/*
  _                        _             _
 | |   _   _  __ _   _ __ | |_   _  __ _(_)_ __
 | |  | | | |/ _` | | '_ \| | | | |/ _` | | '_ \
 | |__| |_| | (_| | | |_) | | |_| | (_| | | | | |
 |_____\__,_|\__,_| | .__/|_|\__,_|\__, |_|_| |_|
                    |_|            |___/
# Multi-kind Lua plugin: the same lua.plugin file provides a source, a filter
# and a sink driver; each MADS host picks the one matching its own type.
*/
// Mandatory included headers
#include <source.hpp>
#include <filter.hpp>
#include <sink.hpp>
#include <nlohmann/json.hpp>
#include <pugg/Kernel.h>
// other includes as needed here
// clang-format off
#include <fstream>
#include <filesystem>
#include "utils.hpp"
// clang-format on

// Define the name of the plugin
#ifndef PLUGIN_NAME
#define PLUGIN_NAME "lua"
#endif

// Load the namespaces
using namespace std;
using json = nlohmann::json;

/*
  ____
 / ___|  ___  _   _ _ __ ___ ___
 \___ \ / _ \| | | | '__/ __/ _ \
  ___) | (_) | |_| | | | (_|  __/
 |____/ \___/ \__,_|_|  \___\___|
*/
class LuaSourcePlugin : public Source<json>, public MADS::LuaPlugin {

public:
  string kind() override { return PLUGIN_NAME; }

  return_type get_output(json &out,
                         vector<unsigned char> *blob = nullptr) override {
    out.clear();

    if (!_agent_id.empty())
      out["agent_id"] = _agent_id;

    try {
      sol::object r = _get_output(_self);
      if (r.get_type() == sol::type::lua_nil) // nothing to publish this tick
        return return_type::retry;
      out["payload"] = result_to_json(r);
    } catch (exception &e) {
      cerr << "Error: " << e.what() << endl;
      return return_type::error;
    }

    return return_type::success;
  }

  void set_params(const json &params) override {
    Source::set_params(params);
    _params["script_file"] = "source.lua";
    _params["search_paths"] = json::array();
    _params.merge_patch(params);

    prepare_paths(_params);
    prepare_lua("get_output");
    _get_output = _self["get_output"];
  }

  map<string, string> info() override {
    return {{"script_file", _script_file}};
  };

private:
  function<sol::object(sol::table)> _get_output;
};

/*
  _____ _ _ _
 |  ___(_) | |_ ___ _ __
 | |_  | | | __/ _ \ '__|
 |  _| | | | ||  __/ |
 |_|   |_|_|\__\___|_|
*/
class LuaFilterPlugin : public Filter<json, json>, public MADS::LuaPlugin {

public:
  string kind() override { return PLUGIN_NAME; }

  return_type load_data(json const &input, string topic = "",
                        vector<unsigned char> const *blob = nullptr) override {
    _lua["MADS"]["topic"] = topic;
    try {
      _lua["MADS"]["data"] = MADS::to_lua(_lua, input);
    } catch (exception &e) {
      cerr << "Error: " << e.what() << endl;
      return return_type::error;
    }
    return return_type::success;
  }

  return_type process(json &out,
                      vector<unsigned char> *blob = nullptr) override {
    out.clear();

    if (!_agent_id.empty())
      out["agent_id"] = _agent_id;

    try {
      sol::object r = _process(_self);
      if (r.get_type() == sol::type::lua_nil) // nothing to publish for this input
        return return_type::retry;
      out["payload"] = result_to_json(r);
    } catch (exception &e) {
      cerr << "Error: " << e.what() << endl;
      return return_type::error;
    }

    return return_type::success;
  }

  void set_params(const json &params) override {
    Filter::set_params(params);
    _params["script_file"] = "filter.lua";
    _params["search_paths"] = json::array();
    _params.merge_patch(params);

    prepare_paths(_params);
    prepare_lua("process");
    _process = _self["process"];
  }

  map<string, string> info() override {
    return {{"script_file", _script_file}};
  };

private:
  function<sol::object(sol::table)> _process;
};

/*
  ____  _       _
 / ___|(_)_ __ | | __
 \___ \| | '_ \| |/ /
  ___) | | | | |   <
 |____/|_|_| |_|_|\_\
*/
class LuaSinkPlugin : public Sink<json>, public MADS::LuaPlugin {

public:
  string kind() override { return PLUGIN_NAME; }

  return_type load_data(json const &input, string topic = "",
                        vector<unsigned char> const *blob = nullptr) override {
    _lua["MADS"]["topic"] = topic;
    try {
      _lua["MADS"]["data"] = MADS::to_lua(_lua, input);
      _deal_with_data(_self);
    } catch (exception &e) {
      cerr << "Error: " << e.what() << endl;
      return return_type::error;
    }
    return return_type::success;
  }

  void set_params(const json &params) override {
    Sink::set_params(params);
    _params["script_file"] = "sink.lua";
    _params["search_paths"] = json::array();
    _params.merge_patch(params);

    prepare_paths(_params);
    prepare_lua("deal_with_data");
    _deal_with_data = _self["deal_with_data"];
  }

  map<string, string> info() override {
    return {{"script_file", _script_file}};
  };

private:
  function<void(sol::table)> _deal_with_data;
};

/*
  ____  _             _             _      _
 |  _ \| |_   _  __ _(_)_ __     __| |_ __(_)_   _____ _ __
 | |_) | | | | |/ _` | | '_ \   / _` | '__| \ \ / / _ \ '__|
 |  __/| | |_| | (_| | | | | | | (_| | |  | |\ V /  __/ |
 |_|   |_|\__,_|\__, |_|_| |_|  \__,_|_|  |_| \_/ \___|_|
                |___/
Enable the classes as plugins: one driver per host type, all named PLUGIN_NAME
*/
MADS_REGISTER_PLUGINS(LuaSourcePlugin, LuaFilterPlugin, LuaSinkPlugin)

/*
                  _
  _ __ ___   __ _(_)_ __
 | '_ ` _ \ / _` | | '_ \
 | | | | | | (_| | | | | |
 |_| |_| |_|\__,_|_|_| |_|

For testing purposes, when directly executing the plugin:
  lua.plugin <source|filter|sink> [script_file]
*/
int main(int argc, char const *argv[]) {
  string mode = argc > 1 ? argv[1] : "";
  json params = json::object(), input, output;
  if (argc > 2)
    params["script_file"] = argv[2];

  input = {{"AX", 1}, {"AY", 2}, {"AZ", 3}};
  input["ary"] = json::array({1, 2.7, 3});
  input["mat"] = json::array({json::array({1, 2}), json::array({3, 4})});
  input["timestamp"] = {{"$date", "2026-12-16T10:00:00.5Z"}};

  if (mode == "source") {
    LuaSourcePlugin plugin;
    plugin.set_params(params);
    if (plugin.get_output(output) != return_type::success)
      return 1;
  } else if (mode == "filter") {
    LuaFilterPlugin plugin;
    plugin.set_params(params);
    cout << "Input: " << input.dump(2) << endl;
    if (plugin.load_data(input, "test_topic") != return_type::success ||
        plugin.process(output) != return_type::success)
      return 1;
    // a script returning nil publishes nothing
    json out2;
    auto rt = plugin.load_data(input, "test_topic") == return_type::success
                  ? plugin.process(out2)
                  : return_type::error;
    if (rt != return_type::success && rt != return_type::retry)
      return 1;
    cout << "Second call: "
         << (rt == return_type::retry ? "retry (script returned nil)" : "success")
         << endl;
  } else if (mode == "sink") {
    LuaSinkPlugin plugin;
    plugin.set_params(params);
    return plugin.load_data(input, "test_topic") == return_type::success ? 0
                                                                         : 1;
  } else {
    cerr << "Usage: " << argv[0] << " <source|filter|sink> [script_file]"
         << endl;
    return 1;
  }
  cout << "Output: " << output.dump(2) << endl;
  return 0;
}
