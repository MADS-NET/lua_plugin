-- 0.5 Hz unit sine plus white Gaussian noise, sampled at fs
local fs = 100   -- Hz: must match period in mads.ini
local f0 = 0.5   -- Hz, signal frequency
local sigma = 0.3 -- noise standard deviation
local n = 0

local function gauss() -- Box-Muller
  return math.sqrt(-2 * math.log(1 - math.random())) * math.cos(2 * math.pi * math.random())
end

function MADS:get_output()
  local t = n / fs
  n = n + 1
  return {t = t, x = math.sin(2 * math.pi * f0 * t) + sigma * gauss()}
end
