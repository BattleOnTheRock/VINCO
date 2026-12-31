-- Homes with rooms to walk into: rooms.txt. Part of parts/home (main.lua loads it).
-- VINCO (PolyForm Noncommercial 1.0.0), own work.
--   offer    those with "open" were walked into in the game and are for sale like any other home. The others stand in the agency's list
--            only while "Homes with rooms, in testing" is on. Switched off they are gone at once, the
--            viewing with them. What is yours stays yours, and so does one with a price you agreed on or a deposit on it
--   story    before a home is offered the game is asked whether the story keeps a place there shut (vh.places_near). Shut, or no answer:
--            not offered. A line with "story", "guarded" or "look" in rooms.txt is never offered at all
--   doors    estate.lua opens them as at every home, but never in a mission. A door that stays shut: "Go inside" at the key
-- The tour (rooms_test.lua) stood in most of them on 2026-12-27; buying and living there was not seen in the game yet.
return function(vh, LIST, taken)
  local R = {rows = {}, all = {}, ready = {}}     -- rows: those that can be for sale; ready: those of them that need no switch; all: every line, for the tour
  local STATES = {open = true, testing = true, dark = true, look = true, guarded = true, story = true}
  local KINDS = {room = true, trailer = true, house = true, flat = true, villa = true}
  for line in ((vh.has("read_file") and vh.read_file("rooms.txt")) or ""):gmatch("[^\r\n]+") do
    local f = {}
    for v in (line .. "|"):gmatch("([^|]*)|") do f[#f + 1] = v end
    local v, whole = {}, #f == 15 and line:sub(1, 1) ~= "#" and KINDS[f[2]] ~= nil and STATES[f[11]] ~= nil and not taken[f[1]]
    for i = 4, 15 do if whole and i ~= 10 and i ~= 11 then v[i] = tonumber(f[i]); whole = v[i] ~= nil end end
    if whole then
      taken[f[1]] = true
      local h = {id = f[1], kind = f[2], name = f[3], x = v[4], y = v[5], z = v[6], size = math.floor(v[7]), rooms = math.floor(v[8]), price = math.floor(v[9]), area = f[10],
        state = f[11], inside = {x = v[12], y = v[13], z = v[14]}, reach = v[15], testing = true, open = f[11] == "open", dark = f[11] == "dark"}
      R.all[#R.all + 1] = h
      if (h.state == "testing" or h.dark or h.open) and h.price > 0 then R.rows[#R.rows + 1] = h end
      if h.open and h.price > 0 then R.ready[#R.ready + 1] = h end
    end
  end

  local on, estate, H, owned = false, nil, nil, {}
  local free, at = {}, 0                          -- home id -> true: the story keeps nothing shut there; whose turn it is
  local function quiet() return not vh.has("mission") or vh.mission() == false end
  local function ask(h)
    local list = vh.has("places_near") and vh.places_near(h.x, h.y, h.z, 25)
    if type(list) ~= "table" then return false end
    for _, p in ipairs(list) do if p.shut then return false end end
    return true
  end
  local function bound(h)                         -- a price or a deposit: it stays until that is over
    local A = estate and estate.more
    return A and A.talks and A.talks.state(h) ~= nil
  end
  local function place(h) for i, o in ipairs(LIST) do if o == h then return i end end end
  local function sync()                           -- -> true: the list is another one now
    local changed = false
    for _, h in ipairs(R.rows) do
      local i, want = place(h), owned[h.id] ~= nil or (on or h.open) and free[h.id] == true or bound(h)
      if want and not i then LIST[#LIST + 1] = h; changed = true
      elseif i and not want then
        if estate then
          if estate.viewing and estate.viewing.h == h then estate.stopViewing() end
          if estate.seeing and estate.seeing.h == h then estate.seeing = nil end
          estate.close()
        end
        table.remove(LIST, i)
        changed = true
      end
    end
    return changed
  end
  function R.mine(t) owned = t; sync() end
  function R.begin(e, h) estate, H = e, h end
  function R.areas(add)                           -- decor.lua: how far each of them goes, a step past the farthest door
    for _, h in ipairs(R.all) do add(h.id, {x = h.inside.x, y = h.inside.y, z = h.inside.z, r = math.max(8, math.min(60, h.reach + 3))}) end
  end
  function R.set(v)                               -- the switch
    on = v == true
    if not on then for _, h in ipairs(R.rows) do if not h.open then free[h.id] = nil end end at = 0 end
    if sync() then H.placeMarks() end
  end
  function R.tick()                               -- once a second one of them is asked for, so all of them within half a minute, and again and again
    local list = on and R.rows or R.ready
    if #list > 0 and quiet() then
      at = at % #list + 1
      local h = list[at]
      free[h.id] = ask(h)
    end
    if sync() then H.placeMarks() end
  end

  function R.mayOpen(h) return not h.testing or quiet() end
  function R.way(h)                               -- at the key: nil, "Go inside" or "Go outside"
    if not h.testing or not h.inside or not H.owned()[h.id] or not quiet() or not vh.has("doors_near") then return nil end
    local shut = false
    for _, d in ipairs(vh.doors_near(h.x, h.y, h.z, 3) or {}) do if d.locked and math.abs(d.z - h.z) < 3 then shut = true end end
    if not shut then return nil end
    return (vh.native("INTERIOR::GET_INTERIOR_FROM_ENTITY", vh.native("PLAYER::PLAYER_PED_ID")) or 0) ~= 0 and "Go outside" or "Go inside"
  end
  function R.through(h)
    local way = R.way(h)
    if not way or H.busy() then return end
    local to = way == "Go inside" and h.inside or {x = h.x, y = h.y, z = h.z}
    H.labour(way == "Go inside" and "Going in ..." or "Going out ...", 0, function()
      H.putAt(to)
      local ped = vh.native("PLAYER::PLAYER_PED_ID")      -- the push brings somebody down who was let go over the floor
      if ped then vh.native("PHYSICS::ACTIVATE_PHYSICS", ped); vh.native("ENTITY::SET_ENTITY_VELOCITY", ped, {x = 0.0, y = 0.0, z = -0.5}) end
    end)
  end
  return R
end
