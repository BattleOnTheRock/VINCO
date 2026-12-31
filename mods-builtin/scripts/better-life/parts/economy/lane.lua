-- Do you really drive against the traffic? The game counts it by itself (PLAYER::_0x7BEA0023BBB4007C, the milliseconds since it last happened),
-- but that counter sometimes reads "just now" for somebody who drives as they should, or who stands. So there are two witnesses: the counter,
-- and this look at the road. Only when both say so it is an offence. The same file lies in Traffic rules, Licence and Economy
-- (tests/stage_copies_test.py keeps the copies equal). Needs the permissions files and natives.
--   local lane = load(vh.read_file("lane.lua"), "=lane")()(vh, "my-mod")
--   lane.look(car, now)       at every look at the wheel: it remembers when you last turned round
--   lane.against(car, now)    true: against the lane, and not on your own side of the road. false: no. Then why, in a word, for the log.
--                             Whatever is not clear is no offence: a crossing, no road near, another height, a car that hardly moves, a turn just made
--   lane.read(car, now)       the same, and nothing goes into the log; lane.calm(): the counter is quiet again
-- The words: with (or across it), own-side, crossing, no-lane, slow, turned, unknown, against; then the lane's way and yours in degrees, and how many
-- metres to the right of the lane's middle you are.
-- One point of a road can stand for both directions. There the direction alone says nothing, so the side counts, too: whoever is on the
-- right-hand side as they drive is where they belong, whatever way that point looks.
return function(vh, ID)
  local L = {}
  local function n(name, ...) return vh.native(name, ...) end
  local NEAR, LEVEL = 12, 4                        -- metres: a lane further off, or that much higher or lower, is another road
  local MOVES = 3                                  -- m/s: slower than that is standing or creeping round something
  local OWN = 1.0                                  -- metres to the right of the lane's middle: from here on it is your own side
  local STEP = 14                                  -- metres ahead and behind: does the road run on the same way there
  local TURN, GRACE = math.rad(50), 5000           -- so much off the way you held before is a turn; ms after it nothing counts
  local held, turned                               -- the way you hold (radians), and when you last turned
  local said                                       -- the last word in the log
  local function apart(a, b) return math.abs((a - b + math.pi) % (2 * math.pi) - math.pi) end

  function L.look(car, now)
    local h = car and tonumber((n("ENTITY::GET_ENTITY_HEADING", car)))
    if not h then held, turned = nil, nil return end
    if not held then held = h
    elseif apart(h, held) > TURN then held, turned = h, now end
  end
  local function judge(car, now)
    if not vh.has("road_near") then return false, "unknown" end
    if turned and now - turned < GRACE then return false, "turned" end
    if (tonumber((n("ENTITY::GET_ENTITY_SPEED", car))) or 0) < MOVES then return false, "slow" end
    local p, h = n("ENTITY::GET_ENTITY_COORDS", car, true), tonumber((n("ENTITY::GET_ENTITY_HEADING", car)))
    if not p or not h then return false, "unknown" end
    local r, deg = vh.road_near(p)
    if not r or not tonumber(deg) then return false, "no-lane" end
    if math.sqrt((r.x - p.x) ^ 2 + (r.y - p.y) ^ 2) > NEAR or math.abs((r.z or p.z) - p.z) > LEVEL then return false, "no-lane" end
    local way = math.rad(deg)
    local right = (p.x - r.x) * math.cos(h) + (p.y - r.y) * math.sin(h)
    local words = string.format(" lane=%.0f you=%.0f right=%.1f", deg % 360, math.deg(h) % 360, right)
    if apart(way, h) < math.rad(130) then return false, "with" .. words end
    if right >= OWN then return false, "own-side" .. words end
    for _, d in ipairs({STEP, -STEP}) do           -- a crossing: the road a few metres on runs another way
      local q, other = vh.road_near({x = p.x - math.sin(h) * d, y = p.y + math.cos(h) * d, z = p.z})
      if q and tonumber(other) and math.abs(math.cos(math.rad(other) - way)) < 0.8 then return false, "crossing" .. words end
    end
    return true, "against" .. words
  end
  function L.against(car, now)
    if not car then return false, "unknown" end
    local yes, why = judge(car, now)
    local word = why:match("^%S+")
    if word ~= said then                           -- one line for each new answer, not one a tick
      said = word
      vh.log(ID .. ": the game counts 'against the traffic', the look at the road says " .. (yes and "yes" or "no") .. ": " .. why)
    end
    return yes, why
  end
  L.read = judge                                   -- the same answer without a line in the log, for a measurement
  function L.calm() said = nil end                 -- the counter is quiet again: the next time is written down anew
  return L
end
