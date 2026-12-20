-- Taxi fares: in any car, ask for a fare. A passenger waits close by and gets in when you stop next to them; drive
-- them to the place they name (marked on the map) and stop there. The fare rises with the distance, plus a tip when
-- you are quick. Built-in mod of VINCO (MIT), off until you switch it on in MODS > Built-in. The passenger is spawned,
-- so SETTINGS > Labs > experimental spawning must be ON. Built on the courier mod's flow (after VISE's delivery_flow_demo, MIT).
-- Untested in game.

local MODELS = {
  "a_f_y_aa_nightlife_casual_mixed_mid_00", "a_m_y_aa_tourist_casual_mixed_mid_00",
  "a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_localnightlife_casual_mixed_mid_00",
}
local PLACES = {
  {"Bayside Apartments", -383.37, 1343.63, 5.45}, {"the Y Hotel, Ocean Beach", 1960.78, 1572.10, 4.50},
  {"Vice City downtown", -914.20, 90.51, 2.90}, {"Ocean Beach", 1916.43, 575.27, 3.50},
  {"Starfish Island", 590.47, 520.64, 3.00}, {"Little Cuba", -1211.92, -262.74, 14.90},
  {"the airport", -2336.67, -764.08, 10.10}, {"the casino", -107.99, 3137.20, 3.00},
  {"the NINE1NINE club", -668.68, 473.12, 4.50}, {"Port Gellhorn", -6359.52, 3589.42, 8.00},
  {"Ambrosia", -3297.92, 4247.76, 31.50}, {"the Ammu-Nation", -1790.53, -2473.66, 5.10},
  {"Muscle Sands beach", 2016.78, 404.53, 4.80}, {"Watson Bay", -4581.84, -2945.18, 2.40},
}
local fares = vh.store.get("fares", 0)
local earned = vh.store.get("earned", 0)
local ride        -- {passenger, mark, place, state, fare, due, started}
local nextTick = 0

local function n(name, ...) return vh.native(name, ...) end
-- Units as the menu shows them (vh.units, since 2026-12-20; older builds: metric).
local function imperial() return vh.has("units") and vh.units() == "imperial" end
local function distText(d) -- metres in the menu's units
  if imperial() then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end

local function finish(text)
  if ride.mark then vh.marker_remove(ride.mark) end
  local p = ride.passenger
  if p and n("ENTITY::DOES_ENTITY_EXIST", p) then
    if n("PED::GET_VEHICLE_PED_IS_USING", p, false) then n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
    n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
  end
  ride = nil
  if text then vh.notify(text) end
end

local function request()
  if ride then return vh.notify("Taxi: you have a fare already") end
  local me = myPed()
  local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car then return vh.notify("Taxi: get into a car first") end
  local p = posOf(me)
  local key = vh.find_model(MODELS[math.random(#MODELS)])
  local a = math.random() * 2 * math.pi
  local at = {x = p.x + math.cos(a) * 30, y = p.y + math.sin(a) * 30, z = p.z + 2.0}
  local who = key and vh.spawn_ped(key, at, 0)
  if not who then return vh.notify("Taxi: nobody could be placed - is SETTINGS > Labs > experimental spawning ON?") end
  n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", who, true)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", who, true, true)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who, true)
  n("TASK::TASK_STAND_STILL", who, -1)
  local place
  for _ = 1, 20 do
    place = PLACES[math.random(#PLACES)]
    if flat(p, {x = place[2], y = place[3]}) > 400 then break end
  end
  ride = {passenger = who, place = place, state = "pickup", started = vh.ticks()}
  ride.mark = vh.marker_add_for(who, "friendly")
  if ride.mark then vh.marker_colour(ride.mark, "yellow") end
  vh.notify("Taxi: a passenger is waiting 30 m from you - stop next to them")
end

vh.on_frame(function()
  local now = vh.ticks()
  if not ride or now < nextTick then return end
  nextTick = now + 300
  local me = myPed()
  local p = ride.passenger
  if not me or not n("ENTITY::DOES_ENTITY_EXIST", p) or n("ENTITY::IS_ENTITY_DEAD", p) then return finish("Taxi: the fare is off") end
  local car = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  local here = posOf(me)
  if ride.state == "pickup" then
    if now - ride.started > 180000 then return finish("Taxi: the passenger took another cab") end
    if car and flat(here, posOf(p)) < 10 and n("ENTITY::GET_ENTITY_SPEED", car) < 1.0 then
      for s = 2, 0, -1 do
        if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, s) then n("PED::SET_PED_INTO_VEHICLE", p, car, s); break end
      end
      if not n("PED::GET_VEHICLE_PED_IS_USING", p, false) then return vh.notify("Taxi: no free seat in this car") end
      local d = flat(here, {x = ride.place[2], y = ride.place[3]})
      ride.fare = math.min(1500, 50 + math.floor(d / 20))
      ride.due = now + math.floor(60 + d / 12) * 1000
      ride.state = "driving"
      if ride.mark then vh.marker_remove(ride.mark) end
      ride.mark = vh.marker_add({x = ride.place[2], y = ride.place[3], z = ride.place[4]}, "objective")
      if ride.mark then vh.marker_colour(ride.mark, "yellow") end
      vh.notify(string.format("Taxi: \"Take me to %s.\" %s, $%d", ride.place[1], distText(d), ride.fare))
    end
    return
  end
  if not n("PED::GET_VEHICLE_PED_IS_USING", p, false) then return finish("Taxi: the passenger got out - no fare") end
  if flat(here, {x = ride.place[2], y = ride.place[3]}) < 30 and car and n("ENTITY::GET_ENTITY_SPEED", car) < 1.0 then
    local tip = now <= ride.due and math.floor(ride.fare / 4) or 0
    local ok, why = vh.cash_add(ride.fare + tip)
    fares = fares + 1
    vh.store.set("fares", fares)
    if ok then earned = earned + ride.fare + tip; vh.store.set("earned", earned) end
    finish(ok and string.format("Taxi: $%d%s", ride.fare + tip, tip > 0 and (" (with a $" .. tip .. " tip)") or "")
      or ("Taxi: arrived, but not paid - " .. why))
  end
end)

local page = vh.page("Taxi fares")
page:action("Ask for a fare", request)
page:action("Cancel the fare", function() if ride then finish("Taxi: fare cancelled") else vh.notify("Taxi: no fare") end end)
page:action("My fares", function() vh.notify("Taxi: " .. fares .. " fares, $" .. earned .. " earned") end)
page:info("Sit in a car, ask for a fare, stop next to the passenger. Stop within 30 m of the place they name.")
page:info("$50 plus $1 per 20 m, at most $1,500; a quarter more as a tip when you are on time. Needs experimental spawning.")
