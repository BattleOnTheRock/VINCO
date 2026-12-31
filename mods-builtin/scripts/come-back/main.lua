-- Come back here: after a load you can go back to where you were - place, vehicle, weapon in hand, time and weather,
-- each with its own switch. The game itself puts you at a safehouse. Since 0.6.0 the menu does that itself, at once and at the very place of
-- the save (SETTINGS > System > Where you start after loading, also on the page of this mod); then this mod only adds the gun, the weather, the
-- waypoint and your company. Where the row says "Ask me", it asks as before (Numpad * within 25 s) unless you tell it
-- not to. The spot is kept per character. The vehicle is a copy (vh.spawn_vehicle and its parts), so it needs
-- SETTINGS > Labs > experimental spawning; it is not a car you own.
-- Three places: the last one, home (the mod Homes says where) and one of your own; and a list of the last ten.
-- After a load a card says what happened so far: place, money, who was with you, what was running, the next date.
-- Heard: "with", "event_running", "day_line", "places", "save_loaded", "start_place", "custody". Told: "came_back" {x, y, z, running, with} once you are
-- there; with: the kinds of company you had ("partner", "crew", "pet"), so that their mods bring them again.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing.

local old = vh.store.get("cfg", {})
local cfg                         -- the page's settings
local spot                        -- the last calm moment: {x, y, z, h, car = {model, parts}, weapon, hour, minute, weather, at}
local offer, offerTill = nil, 0
local settledAt, nextSave, died, busy = vh.ticks() + 45000, 0, false, false
local lastWho = nil
local firstRun = vh.store.get("session", 0) ~= vh.session()

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function who(ped) return string.format("%X", vh.model_key(ped) or 0) end      -- "0": the game does not say who you are just now; nothing is noted then
local function far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
local F = load(vh.read_file("free.lua"), "=free")()(vh, {me = me, pos = pos, far = far, there = there, car = function(p) return n("PED::GET_VEHICLE_PED_IS_USING", p, false) or nil end})
local BAY = 2.3                   -- metres to the next car that are enough where yours stood already
local copy                        -- the car this mod made last: {e, model}
local cell = false                -- you are in a cell: no way out of it from here
local function story() return vh.has("mission") and vh.mission() == true end
local function dark() return n("CAM::IS_SCREEN_FADED_OUT") or n("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") end

-- ---------------------------------------------------------------- what was going on: heard from the other mods
local with, running, homeAt, lines = {}, nil, nil, nil
local withAt = -1e9
vh.on("with", function(_, v)
  if type(v) == "table" and v.kind then with[tostring(v.from or v.kind)] = {kind = v.kind, at = vh.ticks(), n = tonumber(v.n) or 0, names = type(v.names) == "table" and v.names or {}} end      -- not by kind: Friends said "nobody" over Night out
end)
vh.on("event_running", function(_, v) if type(v) == "table" and type(v.id) == "string" then running = {id = v.id, at = vh.ticks()} end end)
vh.on("places", function(_, v)
  if type(v) ~= "table" or v.from ~= "Homes" or type(v.list) ~= "table" then return end
  homeAt = nil
  for _, h in ipairs(v.list) do
    if type(h) == "table" and tonumber(h.x) and tonumber(h.y) and not tostring(h.name):find("^For sale") then homeAt = {x = h.x + 0.0, y = h.y + 0.0, z = (tonumber(h.z) or 0) + 0.0, name = tostring(h.name)} return end
  end
end)
vh.on("day_line", function(_, v) if lines and type(v) == "table" and v.from == "Planner" and type(v.text) == "string" and #lines < 2 then lines[#lines + 1] = v.text end end)
local function company()                         -- the names of who is with you, one line
  local out = {}
  for _, kind in ipairs({"partner", "crew", "friend", "pet"}) do
    for _, w in pairs(with) do
      if w.kind == kind and w.n > 0 and vh.ticks() - w.at < 90000 then for i = 1, math.min(3, #w.names) do if type(w.names[i]) == "string" then out[#out + 1] = w.names[i] end end end
    end
  end
  return #out > 0 and table.concat(out, ", ", 1, math.min(#out, 5)) or nil
end
local function kinds()                           -- who of them their own mods can call again: a list of kinds, or nil
  local out = {}
  for _, kind in ipairs({"partner", "crew", "pet"}) do
    local here = false
    for _, w in pairs(with) do here = here or w.kind == kind and w.n > 0 and vh.ticks() - w.at < 90000 end
    if here then out[#out + 1] = kind end
  end
  return #out > 0 and out or nil
end
local function called(id) return (id:gsub("%-", " "):gsub("^%l", string.upper)) end      -- "city-jobs" -> "City jobs", as its page is called
local function area(p)
  if not vh.has("street") then return nil end
  local _, _, a, b = vh.street(p)
  return a or b
end
local trailDirty = true
local function trail(ped) local t = vh.store.get("trail_" .. who(ped), {}) return type(t) == "table" and t or {} end
local function note10(ped, s)                    -- the last ten places, at least 250 m apart, the newest first
  local t = trail(ped)
  if t[1] and far(t[1], s) < 250 then return end
  table.insert(t, 1, {x = s.x, y = s.y, z = s.z, h = s.h, car = s.car, area = s.area, hour = s.hour, minute = s.minute})
  t[11] = nil
  vh.store.set("trail_" .. who(ped), t)
  trailDirty = true
end

local spotWho, writtenAt = nil, -1e9
local function remember(ped, force)      -- true: noted. force: written whatever was noted before (the row)
  if cell or not vh.model_key(ped) then return end
  if story() then return end      -- the place of a mission is no calm moment: the last one before it stays
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) > 0 then return end
  local car = n("PED::GET_VEHICLE_PED_IS_USING", ped, false)
  if n("ENTITY::IS_ENTITY_IN_WATER", ped) or n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", ped, true) > 4 then return end
  if car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) ~= ped then return end
  local p = pos(ped)
  local s = {x = p.x, y = p.y, z = p.z, h = n("ENTITY::GET_ENTITY_HEADING", car or ped), at = os.time(),
             hour = n("CLOCK::GET_CLOCK_HOURS"), minute = n("CLOCK::GET_CLOCK_MINUTES"),
             weather = (vh.has("weather") and vh.weather() or {}).hash or n("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME"), weapon = vh.weapon(ped)}
  if car then
    local parts, full = vh.vehicle_parts(car)
    s.car = {model = string.format("%d", vh.model_key(car)), parts = full and parts or nil}
  end
  s.area, s.cash, s.bank, s.with, s.who = area(p), vh.cash(), vh.bank(), company(), kinds()
  s.running = running and vh.ticks() - running.at < 15000 and running.id or nil
  if vh.native("HUD::IS_WAYPOINT_ACTIVE") == true then
    local w = n("MAP::_GET_WAYPOINT_COORDS")
    if type(w) == "table" and (w.x ~= 0 or w.y ~= 0) then s.way = {x = w.x, y = w.y, z = w.z} end
  end
  -- Each write of the store is a write to the disk. Where you stood with what you had, it is noted once a minute and not at every look.
  local was, w = spot, who(ped)
  local same = was and spotWho == w and far(was, s) < 3 and (was.car and was.car.model) == (s.car and s.car.model) and was.weapon == s.weapon and was.running == s.running
    and was.with == s.with and was.cash == s.cash and was.bank == s.bank and (was.way and was.way.x) == (s.way and s.way.x) and (was.way and was.way.y) == (s.way and s.way.y)
  if same and not force and vh.ticks() - writtenAt < 60000 then return true end
  spot, spotWho, writtenAt = s, w, vh.ticks()
  vh.store.set("spot_" .. w, s)
  note10(ped, s)
  if vh.ticks() - withAt > 30000 then withAt = vh.ticks(); vh.emit("with_ask", {}) end
  return true
end

-- Afterwards the copy has the wanted parts and no others. Gives back how many of them the game refused.
local function fit(car, wanted)
  local want, has, extra, missing, unknown = {}, {}, {}, {}, 0
  for _, id in ipairs(wanted) do want[id] = true end
  for _, id in ipairs((vh.vehicle_parts(car)) or {}) do
    has[id] = true
    if not want[id] then extra[#extra + 1] = id end
  end
  for _, id in ipairs(wanted) do if not has[id] then has[id] = true missing[#missing + 1] = id end end
  for _, id in ipairs(extra) do vh.remove_part(car, id) end       -- first these: parts can exclude each other
  for _, id in ipairs(missing) do if not vh.add_part(car, id) then unknown = unknown + 1 end end
  return unknown
end

local wayMark                                     -- the waypoint you had: a mark of the mod, since no way is known to set the game's own
local function unmark() if wayMark then vh.marker_remove(wayMark.id); wayMark = nil; vh.emit("guide_off", {from = "Come back here"}) end end
local function letCopy()                         -- the one before: the game may have it, unless you sit in it (vh.release sees to that)
  if copy and there(copy.e) then vh.release(copy.e) end
  copy = nil
end
local function room(s)                           -- where the car can stand -> place, direction; nil: nowhere round here
  local h = s.h or 0
  if F.at(s, false, BAY, true) then return {x = s.x, y = s.y, z = s.z}, h end
  local q = F.line(s, h, 21, nil, true)
  if q then return q, h end
  local road, degrees = vh.road_near({x = s.x, y = s.y, z = s.z})
  if road and far(road, s) < 60 then return F.near(road, math.rad(degrees or 0), 4.5, 40) end
end
local function gun(s, ped)
  if cfg.weapon and s.weapon and not s.only and n("WEAPON::HAS_PED_GOT_WEAPON", ped, s.weapon, 0, false) then
    n("WEAPON::SET_CURRENT_PED_WEAPON", ped, s.weapon, true, 0, false, false, 0)
  end
end
local function sky(s)
  if cfg.weather and s.weather and s.weather ~= 0 and not s.only then n("MISC::SET_WEATHER_TYPE", s.weather, true, false, false, 0.0, false, false) end      -- not "stay": the weather goes on from there by itself
end
local function arrived(s)                        -- you are there: the waypoint, and the others hear of it
  if cfg.way and s.way and not s.only then
    unmark()
    local w = {x = s.way.x + 0.0, y = s.way.y + 0.0, z = (tonumber(s.way.z) or 0) + 0.0}
    local id = vh.marker_add(w)
    if id then wayMark = {id = id, at = w}; vh.emit("guide_to", {name = "your waypoint", x = w.x, y = w.y, z = w.z, from = "Come back here"}) end
  end
  local who = cfg.company and not s.only and type(s.who) == "table" and s.who or nil      -- a spot of before 2026-12-26 has none
  vh.emit("came_back", {x = s.x, y = s.y, z = s.z, running = not s.only and s.running or nil, with = who})
end
local function goBack()                          -- a spot with only: the place and the vehicle, nothing else
  local s = offer
  offer = nil
  if not s or busy then return end
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me()) > 0 then return vh.notify("Come back here: not while the police are after you") end
  if vh.has("mission") and vh.mission() == true then return vh.notify("Come back here: not during a mission") end
  if cell then return vh.notify("Come back here: not out of a cell") end
  busy = true
  vh.after(0, function()
    vh.dim(1, 700, "Back to where you were ...")
    vh.wait(900)
    local ped = me()
    local old = n("PED::GET_VEHICLE_PED_IS_USING", ped, false)
    if old then n("PED::_WARP_PED_OUT_OF_VEHICLE", ped); vh.wait(300) end
    n("STREAMING::REQUEST_COLLISION_AT_COORD", {x = s.x, y = s.y, z = s.z})
    n("ENTITY::SET_ENTITY_COORDS", ped, {x = s.x, y = s.y, z = s.z}, false, false, false, false, -1.0)
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)       -- until the ground is there
    for _ = 1, 40 do
      vh.wait(200)
      if n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped) then break end
    end
    if s.h then n("ENTITY::SET_ENTITY_HEADING", ped, s.h) end
    if cfg.time and s.hour and not s.only then n("CLOCK::SET_CLOCK_TIME", s.hour, s.minute, 0, false) end
    sky(s)
    local carText = ""
    if cfg.car and s.car then
      local key = math.tointeger(tonumber(s.car.model))
      local mine = copy and copy.model == key and there(copy.e) and not n("ENTITY::IS_ENTITY_DEAD", copy.e) and far(pos(copy.e), s) < 8 and copy.e      -- it stands there still
      local at, h
      if key and not mine then
        letCopy()
        at, h = room(s)
        if at and far(at, s) > 1 then vh.log(string.format("come-back: the place of the car is taken, it goes %.0f m on", far(at, s))); carText = " - somebody parks there, so your car stands a little further on" end
      end
      local car = mine or at and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.4}, h) or nil
      if mine then n("PED::SET_PED_INTO_VEHICLE", ped, car, -1)
      elseif car then
        copy = {e = car, model = key}
        if s.car.parts then                                -- nil: the list was not complete then, the car stays as the game built it
          local unknown = fit(car, s.car.parts)
          if unknown > 0 then vh.log("come-back: this game does not know " .. unknown .. " parts of the car") end
        end
        n("PED::SET_PED_INTO_VEHICLE", ped, car, -1)
      elseif key and not at then carText = " - without the car: other cars take all the room there"
      else carText = " - without the car (experimental spawning is off)" end
    end
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
    gun(s, ped)
    vh.wait(600)
    vh.dim(0, 900)
    settledAt = vh.ticks() + 15000
    busy = false
    arrived(s)
    vh.notify("Come back here: " .. (s.only and "you are there" or "where you were") .. carText)
  end)
end

local panel                                      -- the question on the screen
local function drop() offer = nil; if panel then vh.note_close(panel); panel = nil end end
local function makeOffer(ped)
  local s = vh.store.get("spot_" .. who(ped), nil)
  if type(s) ~= "table" or not s.x then return end
  local p = pos(ped)
  if math.sqrt((p.x - s.x) ^ 2 + (p.y - s.y) ^ 2) < 40 then return end    -- already there
  offer, offerTill = s, vh.ticks() + cfg.wait * 1000 + 30000   -- the question itself ends earlier; it may have to wait for a scene
  if cfg.after == 1 then
    local text = s.car and "Back to where you were, with your car?" or "Back to where you were?"
    panel = vh.call{name = "Come back here", text = text, yes = "Take me back", no = "Stay here", seconds = cfg.wait, on_answer = function(id)
      panel = nil
      if id == "yes" and offer == s then goBack() else offer = nil end
    end}
    if panel then return end
    offerTill = vh.ticks() + cfg.wait * 1000
    text = string.format("Back to where you were%s? Press the key (Numpad * if you did not change it) within %d seconds.", s.car and " with your car" or "", cfg.wait)
    vh.note{title = "Come back here", text = text, seconds = 12}
  else goBack() end
end

-- ---------------------------------------------------------------- what happened so far: a card after a load
local soFar                                      -- {area, cash, bank, with, running, date, less}
local function money(v) return v and "$" .. math.floor(v) or "?" end
local function card()
  if not soFar then return end
  local out = {}
  if soFar.area then out[#out + 1] = string.format(vh.translate("You were at: %s."), vh.translate(soFar.area)) end
  out[#out + 1] = string.format(vh.translate("Wallet %s, bank %s."), money(soFar.cash), money(soFar.bank))
  if soFar.less then out[#out + 1] = string.format(vh.translate("That is %s less than when you left: an older save."), money(soFar.less)) end
  if soFar.with then out[#out + 1] = string.format(vh.translate("With you: %s."), soFar.with) end
  if soFar.running then out[#out + 1] = string.format(vh.translate("Still open: %s."), vh.translate(called(soFar.running))) end
  if soFar.date then out[#out + 1] = string.format(vh.translate("Next date: %s."), soFar.date) end
  vh.note{kind = "info", title = "What happened so far", text = table.concat(out, " "):sub(1, 300), seconds = 14}
end
local function tellSoFar(ped, quiet)             -- asks the others for a moment, then shows it; quiet: only for the page
  local s = vh.store.get("spot_" .. who(ped), nil)
  if type(s) ~= "table" or not s.x then return end
  lines = {}
  vh.emit("day_ask", {peek = true})
  vh.after(1500, function()
    local cash, bank = vh.cash(), vh.bank()
    local less = cash and bank and s.cash and s.bank and s.cash + s.bank - cash - bank or 0
    soFar = {area = s.area, cash = cash, bank = bank, with = s.with, running = s.running, date = lines and lines[1], less = less > 0 and less or nil}
    lines = nil
    vh.log("come-back: so far: " .. vh.json.encode(soFar))
    if cfg.card and not quiet then card() end
  end)
end

-- ---------------------------------------------------------------- the menu takes you back itself, the game does, or this mod asks
local STARTS = {"saved", "game", "ask"}          -- as the choices of the row
local function starts()                          -- a menu that does not know the row yet: this mod asks, as it always did
  local v = vh.has("save_state") and vh.save_state()
  return type(v) == "table" and v.start or "ask"
end
local unknown = false                            -- the menu has no place for this save: asked as before, with the place of this mod

local nextTick, darkAt, waitFrom = 0, -math.huge, firstRun and vh.ticks() or nil
local askedAt = -1e9                             -- when the card and the question came last
vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end
  nextTick = now + 500
  if offer and now > offerTill then drop() end
  local ped = me()
  if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) or busy then return end
  if wayMark and far(pos(ped), wayMark.at) < 25 then unmark() end
  if dark() then
    if n("CAM::IS_SCREEN_FADED_OUT") then darkAt = now end
    settledAt = math.max(settledAt, now + 20000)
    return
  end
  if waitFrom and now - waitFrom > 4000 then     -- loaded and playing: this is the moment
    waitFrom, askedAt = nil, now
    vh.store.set("session", vh.session())
    local quiet = story()                         -- a mission goes on after this load: nothing is asked, the card is on the page
    tellSoFar(ped, quiet)
    if not quiet and (starts() == "ask" or unknown) then makeOffer(ped) end
    unknown = false
    settledAt = now + 45000                       -- the safehouse must not overwrite the spot while you decide
    return
  end
  if now < settledAt or now < nextSave or offer then return end
  nextSave = now + cfg.every * 1000
  remember(ped)
end)
vh.on("player_died", function() died = true end)
vh.on("custody", function(_, v) if type(v) == "table" then cell = v.on == true; if cell then drop() end end end)
vh.on("player_spawned", function(_, v)
  local now, ped, why = vh.ticks(), me(), type(v) == "table" and v.why or nil      -- "load", "death" or "switch"; nil: the menu cannot say it, or does not know the word yet
  unmark()
  letCopy()
  cell = false
  drop()                                         -- another load, another character or a hospital: the old question is over
  if not ped then return end
  local w = who(ped)
  local switched = lastWho ~= nil and w ~= lastWho
  lastWho = w
  settledAt = now + 45000
  if why then                                    -- it is said: no guessing
    died = false
    if why == "load" then darkAt, waitFrom = -math.huge, now end
    return
  end
  if died then died = false; return end           -- the hospital is where the game wants you
  if switched and now - darkAt > 20000 then return end    -- a character switch: a load goes dark just before
  darkAt = -math.huge
  waitFrom = now
end)
-- The menu knows for certain that a save was loaded ("save_loaded", once at the start of the game as well). It counts where the mod's own
-- signs miss a load: the mod was started again with the stores of that save and never saw player_spawned, or you died just before you loaded.
vh.on("save_loaded", function()
  local now = vh.ticks()
  if waitFrom or busy or now - askedAt < 60000 then return end
  died = false
  drop()
  waitFrom, settledAt = now, now + 45000
end)
-- What the menu did after a load. It moves you and your car; the rest of what was noted comes from here.
vh.on("start_place", function(_, v)
  local ped = me()
  if type(v) ~= "table" or not ped or busy then return end
  if v.done then
    drop()
    settledAt = math.max(vh.ticks() + 15000, waitFrom and waitFrom + 15000 or 0)
    local s = vh.store.get("spot_" .. who(ped), nil)
    local at = {x = tonumber(v.x) or 0, y = tonumber(v.y) or 0, z = tonumber(v.z) or 0}
    if type(s) ~= "table" or not s.x or far(s, at) > 150 then s = {only = true} end      -- noted somewhere else: only the place counts
    local back = {}
    for k, one in pairs(s) do back[k] = one end
    back.x, back.y, back.z = at.x, at.y, at.z
    gun(back, ped) sky(back) arrived(back)
  elseif v.known == false and starts() == "saved" then
    if waitFrom then unknown = true elseif not story() then makeOffer(ped) end
  end
end)
local function yes() local s = offer; if s then drop(); offer = s; goBack() end end
vh.on_stop(function() unmark() letCopy() if busy then local p = me(); if p then n("ENTITY::FREEZE_ENTITY_POSITION", p, false) end end end)

local function noted() local p = me(); local s = p and vh.store.get("spot_" .. who(p), nil); return type(s) == "table" and s.x and s or nil end
local page, ten = vh.page("Come back here"), vh.page("The last ten places")
local function go(s)                             -- to one of the other places: only the place, and the vehicle if one was noted
  drop()
  offer = {x = s.x + 0.0, y = s.y + 0.0, z = (tonumber(s.z) or 0) + 0.0, h = s.h, car = s.car, only = true}
  goBack()
end
local function own() local p = me() local s = p and vh.store.get("own_" .. who(p), nil) return type(s) == "table" and tonumber(s.x) and tonumber(s.y) and s or nil end
local tenOf
local function fillTen(ped)
  ten:clear()
  local t = trail(ped)
  if #t == 0 then ten:info("No place yet. They are noted while you play, at least 250 metres apart.") end
  for i, s in ipairs(t) do ten:action(string.format("%d. %s - %02d:%02d", i, s.area or "?", s.hour or 0, s.minute or 0), function() go(s) end) end
end
vh.every(1000, function()
  local p = me()
  if p and (trailDirty or tenOf ~= who(p)) then trailDirty, tenOf = false, who(p); fillTen(p) end
end)
page:section("Status")
page:status("Remembered", function()
  local s = noted()
  if not s then return "no place yet" end
  local m = math.max(0, (os.time() - (s.at or os.time())) // 60)
  return m < 1 and "just now" or m < 120 and m .. " min ago" or m < 2880 and m // 60 .. " h ago" or m // 1440 .. " days ago"
end)
page:status("With", function()
  local s = noted()
  return s and string.format("%s, %02d:%02d", s.car and "your car" or "no car", s.hour or 0, s.minute or 0) or "-"
end)
page:status("Distance", function() local s = noted(); if not s then return "-" end; local p = pos(me()); if not p then return "-" end; local yards = vh.has("units") and vh.units() == "imperial" return string.format(yards and "%d yd" or "%d m", math.floor(math.sqrt((p.x - s.x) ^ 2 + (p.y - s.y) ^ 2) * (yards and 1.0936 or 1))) end)
local state = vh.has("save_state") and vh.save_state()
if type(state) == "table" and state.start then
  local function at() for i, one in ipairs(STARTS) do if one == starts() then return i end end return 3 end
  page:section("After a load")
  local shown = at()
  local row
  row = page:choice("Where you start", {"Where you saved, at once", "Where the game puts you", "Ask me (this mod)"}, shown, function(i)
    local ok, why = vh.row("System", "Where you start after loading", i)
    if not ok then vh.notify("Come back here: " .. tostring(why)) end
    shown = at()
    if shown ~= i then page:set(row, shown) end
  end)
  page:help("The same as SETTINGS > System > Where you start after loading. Where you saved: the menu takes you there by itself, without a key. Where the game puts you: nothing is changed. Ask me: this mod asks for its key.")
  page:no_profile()
  vh.every(1000, function() local now = at() if now ~= shown then shown = now; page:set(row, now) end end)
end
page:section("Now")
page:action("Remember this place now", function() local p = me(); if p then vh.notify(remember(p, true) and "Come back here: noted" or "Come back here: not now (water, air, a passenger seat, a mission or the police after you)") end end)
page:action("Go to the remembered place", function()
  local s = noted()
  if s then drop(); offer = s; goBack() else vh.notify("Come back here: no place noted yet") end
end)
page:section("Other places")
page:action("Remember this as my own place", function()
  local p = me()
  if not p or not vh.model_key(p) then return end
  local at = pos(p)
  vh.store.set("own_" .. who(p), {x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", p), area = area(at)})
  vh.notify("Come back here: this is your own place now")
end)
page:status("My own place", function() local s = own() return not s and "none yet" or s.area or "noted" end)
page:action("Go to my own place", function() local s = own() if s then go(s) else vh.notify("Come back here: no place of your own yet") end end)
page:action("Go home", function()
  homeAt = nil
  vh.emit("places_ask", {})
  vh.after(400, function() if homeAt then go(homeAt) else vh.notify("Come back here: no home is known. Homes in Better Life says where you live") end end)
end)
page:link("The last ten places", ten)
page:section("What happened so far")
page:status("Place", function() return soFar and soFar.area or "-" end)
page:status("Money", function() return soFar and money(soFar.cash) .. " and " .. money(soFar.bank) or "-" end)
page:status("With you", function() return soFar and soFar.with or "-" end)
page:status("Still open", function() return soFar and soFar.running and called(soFar.running) or "-" end)
page:status("Next date", function() return soFar and soFar.date or "-" end)
page:action("Show it again", function() if soFar then card() else vh.notify("Come back here: the card comes after a load") end end)
cfg = page:settings({
  {id = "after", label = "When this mod asks", section = "Settings", options = {"Ask me", "Without asking"}, default = 1, was = old.ask == false and 2 or nil},
  {id = "wait", label = "Time to answer", min = 10, max = 60, step = 5, default = 25, unit = "s"},
  {id = "every", label = "Remembers every", min = 5, max = 120, step = 5, default = 10, unit = "s", help = "Only calm moments: not while wanted, in the water, in the air or in a passenger seat. One place for each character."},
  {id = "card", label = "What happened so far, after a load", default = true, help = "A card with place, money, company, what was open and the next date."},
  {id = "car", label = "My vehicle (a copy)", section = "What comes back", default = true, was = old.car, help = "Needs SETTINGS > Labs > experimental spawning."},
  {id = "weapon", label = "The gun in my hand", default = true, was = old.weapon},
  {id = "time", label = "The time of day", default = true, was = old.time},
  {id = "weather", label = "The weather", default = true, was = old.weather},
  {id = "way", label = "My waypoint", default = true, help = "As a mark of the mod with the way there."},
  {id = "company", label = "Who was with me", default = true, help = "Partner, crew and dog come again a few seconds later, when their mods run. In testing."},
})
page:section("Keys")
page:key("yes", "Yes, take me back", "MULTIPLY", yes)
