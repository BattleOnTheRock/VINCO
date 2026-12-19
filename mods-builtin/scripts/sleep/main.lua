-- Sleep: skip a few hours anywhere (also in the car). The screen goes dark, the clock moves on and you wake up
-- rested (full health). Not while the police are after you. Built-in mod of VINCO (MIT), off until you switch it on
-- in MODS > Built-in. Idea from the GTA V mod "Sleep In Car"; no code taken from it.
-- The game's own screen fade needs arguments nobody has documented yet, so the menu darkens the screen (vh.dim).

local HOURS = {2, 4, 8, 12}
local choice = vh.store.get("hours", 3)
if math.type(choice) ~= "integer" or not HOURS[choice] then choice = 3 end
local busy = false

local function n(name, ...) return vh.native(name, ...) end

local function sleep()
  if busy then return end
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return end
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then return vh.notify("Sleep: not while the police are after you") end
  busy = true
  local hours = HOURS[choice]
  vh.after(0, function()
    vh.dim(1, 1500, "Sleeping " .. hours .. " hours ...")
    vh.wait(2500)
    local h = (n("CLOCK::GET_CLOCK_HOURS") + hours) % 24
    n("CLOCK::SET_CLOCK_TIME", h, n("CLOCK::GET_CLOCK_MINUTES"), 0, false)
    me = n("PLAYER::PLAYER_PED_ID")
    if me and not n("ENTITY::IS_ENTITY_DEAD", me) then
      n("ENTITY::SET_ENTITY_HEALTH", me, n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false), nil, false, false)
    end
    vh.wait(1200)
    vh.dim(0, 1500)
    busy = false
    vh.notify(string.format("Slept %d hours: it is %02d:%02d", hours, h, n("CLOCK::GET_CLOCK_MINUTES")))
  end)
end

local page = vh.page("Sleep")
local names = {}
for i, h in ipairs(HOURS) do names[i] = h .. " hours" end
page:choice("How long", names, choice, function(i)
  choice = i
  vh.store.set("hours", i)
end)
page:action("Sleep now", sleep)
vh.hotkey("NUMPAD7", sleep)
page:info("Key (menu closed): numpad 7. Not while you are wanted. You wake up with full health.")
page:info("Untested in game: tell us what works.")
