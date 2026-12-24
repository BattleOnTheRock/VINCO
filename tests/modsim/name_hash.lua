-- The number the game makes of a name (vh.joaat), for the tests that stand in for the host: Bob Jenkins' public "one at a time" hash
-- over the bytes of the name in small letters, in 32 bits. local hashOf = dofile("<this folder>/name_hash.lua")
local WORD = 0xFFFFFFFF
local function plusShifted(n, places) return (n + (n << places)) & WORD end
local function mixedDown(n, places) return n ~ (n >> places) end

return function(name)
  local small, sum = string.lower(name), 0
  for at = 1, #small do
    sum = plusShifted((sum + string.byte(small, at)) & WORD, 10)
    sum = mixedDown(sum, 6)
  end
  return plusShifted(mixedDown(plusShifted(sum, 3), 11), 15)
end
