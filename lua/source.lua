--   ____                                           _       _   
--  / ___|  ___  _   _ _ __ ___ ___   ___  ___ _ __(_)_ __ | |_ 
--  \___ \ / _ \| | | | '__/ __/ _ \ / __|/ __| '__| | '_ \| __|
--   ___) | (_) | |_| | | | (_|  __/ \__ \ (__| |  | | |_) | |_ 
--  |____/ \___/ \__,_|_|  \___\___| |___/\___|_|  |_| .__/ \__|
--                                                   |_|        
-- Sample script for `mads source lua.plugin`.
-- Globals available to every script:
-- - json: the JSON library (json.encode, json.decode), built into the plugin
-- - sig:  the siglua signal-processing library
-- - MADS: this script's interface table; the plugin calls its methods,
--   which receive it as `self`
-- require("ansicolors") also works with no file installed: it is built in.
-- With `hot_reload = true` in the agent's section, saving this file reloads it
-- in a fresh Lua state: local variables start over and set_params() runs again.

-- Settings, with their defaults: MADS:set_params() can override them
local slow_every = 10   -- every slow_every messages, wait slow_ms instead...
local slow_ms = 1000    -- ...of the agent's period (`period` setting or -p)
local count = 0

-- Optional: called once the script is loaded, before the first get_output(),
-- with the agent's settings: the keys of its INI section (custom ones too),
-- plus agent_name, prefix, script_file, search_paths. An error raised here
-- stops the agent (or, on a hot reload, keeps the previous script).
function MADS:set_params(params)
  slow_every = params.slow_every or slow_every
  slow_ms = params.slow_ms or slow_ms
  -- agent_name is set by the MADS agent, not by the test mode (lua.plugin source)
  print("Source script ready for agent " .. (params.agent_name or "<test>"))
end

-- Mandatory: called by the agent at every loop iteration. Return a table
-- (encoded with json.encode), a JSON string, or nil to publish nothing this
-- time. Whatever is returned is published under the `payload` key.
function MADS:get_output()
  count = count + 1
  -- Optional pacing, as the C++ next_loop_duration: milliseconds to wait
  -- before the next call. It stays in effect until changed; 0 or nil means the
  -- configured period. It is ignored when this function returns nil.
  self.next_loop_duration = (count % slow_every == 0) and slow_ms or 0
  return {count = count, string = "test_string", myary = {1, 2.3, 3, 4, 5}}
end
