--   ____  _       _                    _       _   
--  / ___|(_)_ __ | | __  ___  ___ _ __(_)_ __ | |_ 
--  \___ \| | '_ \| |/ / / __|/ __| '__| | '_ \| __|
--   ___) | | | | |   <  \__ \ (__| |  | | |_) | |_ 
--  |____/|_|_| |_|_|\_\ |___/\___|_|  |_| .__/ \__|
--                                       |_|        
-- Sample script for `mads sink lua.plugin`: prints each message, colored.
-- Globals available to every script:
-- - json: the JSON library (json.encode, json.decode), built into the plugin
-- - sig:  the siglua signal-processing library
-- - MADS: this script's interface table; the plugin calls its methods,
--   which receive it as `self`
-- require("ansicolors") also works with no file installed: it is built in.
-- With `hot_reload = true` in the agent's section, saving this file reloads it
-- in a fresh Lua state: local variables start over and set_params() runs again.
-- Before each call of MADS:deal_with_data(), the plugin sets:
-- - self.data:  the incoming message as a table
-- - self.topic: the topic it arrived on
-- and self:time() returns its timestamp in UTC seconds, or nil.

local col = require("ansicolors") -- built into the plugin

-- Settings, with their defaults: MADS:set_params() can override them
local color = "red"  -- an ansicolors color name

-- Optional: called once the script is loaded, before the first message,
-- with the agent's settings: the keys of its INI section (custom ones too),
-- plus agent_name, prefix, script_file, search_paths. An error raised here
-- stops the agent (or, on a hot reload, keeps the previous script).
function MADS:set_params(params)
  color = params.color or color
end

-- Mandatory: called for each incoming message; the return value is ignored.
-- A sink has no pacing: it runs whenever a message arrives.
-- An error raised here is reported by the agent, which keeps running.
function MADS:deal_with_data()
  print(col("%{" .. color .. " bright}" .. self.topic) .. " " .. json.encode(self.data))
end
