--   _____ _ _ _                            _       _   
--  |  ___(_) | |_ ___ _ __   ___  ___ _ __(_)_ __ | |_ 
--  | |_  | | | __/ _ \ '__| / __|/ __| '__| | '_ \| __|
--  |  _| | | | ||  __/ |    \__ \ (__| |  | | |_) | |_ 
--  |_|   |_|_|\__\___|_|    |___/\___|_|  |_| .__/ \__|
--                                           |_|        
-- Sample script for `mads filter lua.plugin`: an exponentially weighted
-- moving average of one numeric field of the incoming messages.
-- Globals available to every script:
-- - json: the JSON library (json.encode, json.decode), built into the plugin
-- - sig:  the siglua signal-processing library
-- - MADS: this script's interface table; the plugin calls its methods,
--   which receive it as `self`
-- require("ansicolors") also works with no file installed: it is built in.
-- With `hot_reload = true` in the agent's section, saving this file reloads it
-- in a fresh Lua state: local variables start over and set_params() runs again.
-- Before each call of MADS:process(), the plugin sets:
-- - self.data:  the incoming message as a table (JSON arrays become 1-based
--               sequences, arrays of arrays become matrices)
-- - self.topic: the topic it arrived on
-- and self:time() returns its timestamp in UTC seconds, or nil.

-- Settings, with their defaults: MADS:set_params() can override them
local field = "AX"   -- name of the field to average
local decimate = 1   -- publish one result every `decimate` messages
local avg            -- siglua EWMA, created in set_params()
local count = 0

-- Optional: called once the script is loaded, before the first message,
-- with the agent's settings: the keys of its INI section (custom ones too),
-- plus agent_name, prefix, script_file, search_paths. An error raised here
-- stops the agent (or, on a hot reload, keeps the previous script).
function MADS:set_params(params)
  field = params.field or field
  decimate = params.decimate or decimate
  avg = sig.ewma{alpha = params.alpha or 0.1}
end

-- Mandatory: called for each incoming message. Return a table (encoded with
-- json.encode), a JSON string, or nil to publish nothing for this message.
-- Whatever is returned is published under the `payload` key.
function MADS:process()
  -- Messages from MADS agents carry their data under `payload`; the plugin's
  -- own test mode (lua.plugin filter) sends a flat table instead
  local data = self.data.payload or self.data
  local x = data[field]
  if type(x) ~= "number" then return nil end
  local mean = avg:push(x)
  count = count + 1
  if count % decimate ~= 0 then return nil end -- decimation
  -- Optional pacing, as the C++ next_loop_duration: milliseconds to wait
  -- before the next iteration, until changed; 0 or nil means the configured
  -- period. Ignored after a nil return. A filter normally waits for messages,
  -- so this matters mostly with `dont_block = true`. E.g.:
  -- self.next_loop_duration = 100
  return {[field] = x, mean = mean, topic = self.topic, time = self:time()}
end
