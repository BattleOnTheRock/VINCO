-- Courier jobs: set a waypoint on the map and take a parcel there. The pay rises with the distance, and you have to
-- be on time. Near the drop the recipient steps out: walk up to them to hand it over. Built-in mod of VINCO (MIT), off
-- until you switch it on in MODS > Built-in. The recipient is spawned, so SETTINGS > Labs > experimental spawning must be
-- ON. The flow (marker, recipient, pay, tidy up) follows VISE's delivery_flow_demo (github.com/letilav0/VISE, MIT).
-- The pay goes into your wallet through the game's own pay-in (the save keeps it; the wallet holds up to $20,000).

local RECIPIENT_MODEL = "a_f_y_aa_nightlife_casual_mixed_mid_00"
local job                  -- {x, y, z, pay, due, mark, recipient}
local done = vh.store.get("done", 0)
local earned = vh.store.get("earned", 0)
local nextTick = 0

local function n(name, ...) return vh.native(name, ...) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end

local function finish(text)
  if job.mark then vh.marker_remove(job.mark) end
  if job.recipient and n("ENTITY::DOES_ENTITY_EXIST", job.recipient) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", job.recipient, false)
    n("TASK::TASK_WANDER_STANDARD", job.recipient, 10.0, 0)
  end
  job = nil
  vh.notify(text)
end

-- Units as the menu shows them (vh.units, since 2026-12-20; older builds: metric).
local function imperial() return vh.has("units") and vh.units() == "imperial" end
local function distText(d) -- metres in the menu's units
  if imperial() then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end

local function start()
  if job then return vh.notify("Courier: you already have a parcel - deliver it or give up") end
  local w = n("MAP::_GET_WAYPOINT_COORDS")
  if not w or (w.x == 0 and w.y == 0) then return vh.notify("Courier: set a waypoint on the map first") end
  local p = posOf(myPed())
  local d = flat(p, w)
  if d < 200 then return vh.notify("Courier: the waypoint is too close (at least " .. distText(200) .. ")") end
  local pay = math.min(2000, 100 + math.floor(d / 10))
  local seconds = math.floor(60 + d / 10)
  job = {x = w.x, y = w.y, z = w.z, pay = pay, due = vh.ticks() + seconds * 1000}
  job.mark = vh.marker_add({x = w.x, y = w.y, z = w.z}, "objective")
  if job.mark then vh.marker_colour(job.mark, "yellow") end
  vh.notify(string.format("Courier: parcel for %s away - $%d if you are there within %d:%02d",
    distText(d), pay, seconds // 60, seconds % 60))
end

local function giveUp()
  if not job then return vh.notify("Courier: no parcel") end
  finish("Courier: parcel given back")
end

vh.on_frame(function()
  local now = vh.ticks()
  if not job or now < nextTick then return end
  nextTick = now + 500
  local me = myPed()
  if not me then return end
  if now > job.due then return finish("Courier: too late - the customer cancelled") end
  local p = posOf(me)
  local d = flat(p, job)
  if job.recipient == nil and d < 60 then
    local key = vh.find_model(RECIPIENT_MODEL)
    job.recipient = key and vh.spawn_ped(key, {x = job.x, y = job.y, z = p.z + 1.0}, 0)
    if job.recipient then
      n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", job.recipient, true)  -- the waypoint has no height of its own
      n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", job.recipient, true, true)
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", job.recipient, true)
      n("TASK::TASK_STAND_STILL", job.recipient, -1)
      vh.notify("Courier: the customer is waiting - walk up to them")
    else
      job.recipient = false  -- no spawning: reaching the spot on foot is enough
    end
  end
  local handOver
  if job.recipient then
    handOver = flat(p, posOf(job.recipient)) < 3
  else
    handOver = d < 6
  end
  if handOver and n("PED::IS_PED_ON_FOOT", me) then
    local ok, why = vh.cash_add(job.pay)
    done = done + 1
    vh.store.set("done", done)
    if ok then
      earned = earned + job.pay
      vh.store.set("earned", earned)
    end
    finish(ok and ("Courier: delivered - $" .. job.pay .. " paid") or ("Courier: delivered, but not paid - " .. why))
  end
end)

local page = vh.page("Courier jobs")
page:action("Take a parcel to my waypoint", start)
page:action("Time left", function()
  if not job then return vh.notify("Courier: no parcel") end
  local s = math.max(0, (job.due - vh.ticks()) // 1000)
  vh.notify(string.format("Courier: %d:%02d left, $%d", s // 60, s % 60, job.pay))
end)
page:action("Give the parcel back", giveUp)
page:action("My deliveries", function() vh.notify("Courier: " .. done .. " delivered, $" .. earned .. " earned") end)
page:info("Set a waypoint at least 200 m away first. Pay: $100 plus $1 per 10 m, at most $2,000.")
page:info("Needs SETTINGS > Labs > experimental spawning ON for the customer. Untested in game.")
