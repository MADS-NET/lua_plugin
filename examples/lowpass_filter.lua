-- Low-pass the source signal: adds y (filtered) next to t and x (raw)
local lp = sig.butter{type = "lp", order = 4, fc = 2, fs = 100}

function MADS:process()
  local p = self.data.payload
  if type(p) ~= "table" or p.x == nil then return nil end
  return {t = p.t, x = p.x, y = lp:push(p.x)}
end
