# Lua plugin for MADS

This is a plugin for [MADS](https://github.com/MADS-NET/MADS). The project creates a single multi-kind plugin, `lua.plugin`, that works as a source, a filter or a sink depending on the MADS agent that loads it:

```bash
mads source lua.plugin -n lua_source
mads filter lua.plugin -n lua_filter
mads sink   lua.plugin -n lua_sink
```

The agent name (`-n`) selects the INI section; without it, every kind would read the same `[lua]` section.

The plugin provides an interface to [Lua](https://lua.org) scripts, allowing you to run Lua scripts from MADS.

> This plugin has been updated for MADS v3


## Supported platforms

Currently, the supported platforms are:

* **Linux** 
* **MacOS**
* **Windows**


## Installation

Linux and MacOS:

```bash
cmake -Bbuild -DCMAKE_INSTALL_PREFIX="$(mads -p)"
cmake --build build -j4
sudo cmake --install build
```

Windows:

```powershell
cmake -Bbuild -DCMAKE_INSTALL_PREFIX="$(mads -p)"
cmake --build build --config Release
cmake --install build --config Release
```


## INI settings

The plugin supports the following settings in the INI file, in the section named after the agent (the examples use the names given above):

```ini
[lua_source]
script_file = "source.lua"
search_paths = []

[lua_filter]
script_file = "filter.lua"
search_paths = []

[lua_sink]
script_file = "sink.lua"
search_paths = []
```

The `script_file` is Lua script file to run. The path can be:

* an absolute file path (e.g., `/path/to/script.lua`)
* a relative file path (e.g., `./script.lua`)
* a file name (e.g., `script.lua`)

In the last two cases, the script is searched in the following directories, in this order:

1. the folder `./lua` relative to the folder containing the current executable file
2. the folder `./scripts` relative to the folder containing the current executable file
3. the folder `../lua` relative to the folder containing the current executable file
4. the folder `../scripts` relative to the folder containing the current executable file
5. the absolute path `<INSTALL_PREFIX>/lua`
6. the absolute path `<INSTALL_PREFIX>/scripts`
7. any other path in the `search_path` list, which bust be either absolute or relative to the executable file

Note that the **executable file is typically the MADS plugin loader**.

With `hot_reload = true` (default `false`), the plugin checks the script's modification time at each call and, when it changed, reloads it: the new script runs in a fresh Lua state (all Lua variables are reset) and replaces the running one only if it loads without errors and defines the function required by the plugin kind (see below). Otherwise the error is printed and the previous script keeps running, until the next save.

All settings are optional; if omitted, the default values are used. The defaults for `script_file` are `source.lua`, `filter.lua` and `sink.lua`, respectively, depending on the kind. Note, however, that the agent section is mandatory (and can be empty).


## Testing

The plugin file can be run directly (on Linux and Windows, run the `lua` executable built alongside it), choosing the kind to test and optionally a script:

```bash
./build/lua.plugin source|filter|sink [script_file]
./build/lua.plugin reload   # hot reload self-check
```

## Lua details

The lua script has the package search list set to the same directories above detailed, where lua scripts are loaded. If you need an additional library or scripts, just put it in one of those dirs and require it.

The Lua script has available the [JSON library](https://github.com/rxi/json.lua), loaded as `json`. It is built into the plugin, together with ansicolors (below), so neither needs to be installed; a file with the same name in the search paths is ignored. NaN and infinite numbers are encoded as `null`.

The Lua script also has the global `sig`, the [siglua](https://github.com/pbosetti/siglua) signal-processing library (statistics, drift and change detection, IIR/FIR filters, FFT, STFT, Welch PSD, event detection, three-phase analysis). See the siglua README for the API.

The Lua script defines the table `MADS` with the fields `data` and `topic`. These fields are automatically updated by the plugin upon receiving a new payload. JSON arrays become Lua sequences (1-based), and arrays of arrays become matrices, as siglua expects them.

`MADS:time()` returns the time of the current message in UTC seconds since the epoch, parsed from its `timestamp` field, or `nil` if the message has none.

If the script defines the optional function `MADS:set_params(params)`, the plugin calls it once the script is loaded (and again after each hot reload), with the agent's settings as a table: the keys of its INI section, plus `agent_name`, `prefix` and the defaults above. An error raised in it is fatal at startup, and rejects the new script on a hot reload.

In a source or a filter, the script can set `self.next_loop_duration` (milliseconds) to change the duration of the next loop iterations, as the C++ member `next_loop_duration`: it stays in effect until changed, and 0 or `nil` means the configured period. As for C++ plugins, it is ignored after a tick that returns `nil` (`retry`).

### Source (`mads source lua.plugin`)

The Lua script **must implement** the function `MADS:get_output()`, which is called by the plugin obtaining a new payload. The function must return a JSON-formatted string (use `json.encode(self.data)`), a table (encoded with `json.encode`), or `nil` to publish nothing in this tick.

### Filter (`mads filter lua.plugin`)

The Lua script **must implement** the function `MADS:process()`, which is called by the plugin for each payload. The function must return a JSON-formatted string (use `json.encode(self.data)`), a table (encoded with `json.encode`), or `nil` to publish nothing for this payload (e.g. to decimate).

### Sink (`mads sink lua.plugin`)

The Lua script **must implement** the function `MADS:deal_with_data()`, which is called by the plugin for each payload. The function must return nothing.

Note that the library [ansicolors](https://github.com/kikito/ansicolors.lua) is built in (but not loaded by default). If you need it, just require it in your script as `local col = require("ansicolors")`.


## From a MADS dashboard script to a filter

The [MADS dashboard](https://github.com/mads-net/mads_dashboard) runs Lua scripts with the same `sig` library, so a signal-processing step can be prototyped there on live data and then moved into a `lua.plugin` filter. A dashboard script runs on one field and defines `process(x, t)`; keep it as it is and add a `MADS:process()` that feeds it the field and returns its result:

```lua
-- the dashboard script, unchanged
accepts = {"number", "array"}            -- ignored here

local fs = 100
local lp = sig.butter{type = "lp", order = 4, fc = 2, fs = fs}
local dr = sig.drift{bufpow = 4, alpha = 0.01}

function process(x, t)
  dr:push(x)
  return {lp = lp:push(x), p = dr:p(), drifted = dr:drifted()}
end

-- the plugin callback: run it on the field `accel` of the incoming payload
function MADS:process()
  local x = self.data.accel
  if x == nil then return nil end        -- the dashboard only calls process() when the field exists
  local out = process(x, self:time())    -- nil (decimation) publishes nothing
  if out ~= nil and (type(out) ~= "table" or out[1] ~= nil) then
    out = {value = out}                  -- as the dashboard does for non-tables
  end
  return out
end
```

Differences to keep in mind:

* `t` is the message `timestamp`, while the dashboard uses its own time base (by default derived from the MADS `timecode`); both are UTC seconds since the epoch.
* The dashboard's `dash` library is not available. Use `sig.amp` for `dash.fft`, `sig.acf` for `dash.acf` and `sig.time` for `dash.parse_iso_date`.
* Buffered fields (one `process` call per sample of a chunk) are a dashboard feature: here `MADS:process()` is called once per message, so loop over the chunk yourself, or pass it to siglua objects that accept matrices.
* There is no instruction budget, but the plugin is in the agent's loop: a slow script slows the agent down.


---