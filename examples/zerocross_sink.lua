-- Print a line at each zero crossing of the filtered signal y
io.stdout:setvbuf("line") -- stdout is a pipe under the director
-- hysteresis rejects the residual noise around zero
local zc = sig.zerocross{hyst = 0.1, fs = 100}

function MADS:deal_with_data()
  local p = self.data.payload
  if type(p) ~= "table" or p.y == nil then return end
  zc:push(p.y, p.t)
  local edge = zc:edge()
  if edge ~= 0 then
    print(string.format("%s zero crossing at t = %.3f s",
      edge > 0 and "Rising" or "Falling", zc:t()))
  end
end
