-- Police duty: "Check vehicle" (in testing). The car you look at, up to 40 metres away: two to four seconds later the radio says what it is, its model,
-- its colour and the look of its plate, and whether something is on file. There is no number of a plate anywhere: the game keeps none that a mod
-- could read, and a made-up one would be another one than you see.
--   the same answer    belongs to exactly this car and stays as long as the car is there. A traffic stop afterwards finds the same (M.fault)
--   a wanted one       "matches the description", never more: there are several of the same. Certain only after the stop
--   no plate           said for cars and not for motorcycles, and worth a look
-- Only the one car is read closely. Nothing is touched: no driver, no car. In testing.
return function(vh, H, S, U)
  local M = {}
  local FAR, WAIT, SPREAD = 40.0, 2000, 2000      -- metres; ms until the radio answers, and as much more at the most
  local CENTRE = 0.22                             -- of the picture: so far beside its middle you still look at it
  local D = H.lookout.D
  local kept, busy = {}, nil                      -- tostring(car) -> {car, key, d, file}; the one asked about now
  local function n(name, ...) return vh.native(name, ...) end
  local function log(text, ...) vh.log("police-duty: check: " .. string.format(text, ...)) end
  -- What may be on file, thrown once for each car. Mostly nothing: the radio would say too much otherwise.
  local FILE = {{"licence", 8}, {"papers", 5}, {"warrant", 5}}
  local WORDS = {none = "Nothing on file.", licence = "The licence of the owner has run out.", papers = "Its papers belong to another car.", warrant = "The owner is wanted.",
    stolen = "It was reported stolen.", matches = "It matches the description. Stop it to be sure.", chase = "That is the one you are after.", police = "That is one of ours."}
  local FAULT = {licence = "expired", papers = "car", warrant = "warrant", none = "none"}
  local function story(who) return who ~= nil and who ~= 0 and vh.has("story_person") and vh.story_person(who) == true end
  function M.target()                             -- the car you look at: nearest to the middle of the picture, with nothing in between
    local me = S.me()
    local mine, p = me and S.car(me), me and S.pos(me)
    if not me then return nil end
    local list, best = {}, nil
    for _, c in ipairs(vh.nearby_vehicles(FAR + 5, 32)) do
      if c ~= mine and S.there(c) then
        local q = S.pos(c)
        if S.far(p, q) <= FAR then
          local x, y = vh.world_to_screen(q.x, q.y, q.z + 0.4)
          local d = x and math.max(math.abs(x - 0.5), math.abs(y - 0.5) * 0.6)
          if d and d < CENTRE then list[#list + 1] = {car = c, off = d, at = q} end
        end
      end
    end
    table.sort(list, function(a, b) return a.off < b.off end)
    for i = 1, math.min(3, #list) do              -- a wall between you and it: you do not see it
      local q = list[i].at
      if vh.ray({x = p.x, y = p.y, z = p.z + 0.8}, {x = q.x, y = q.y, z = q.z + 0.6}, {ignore = mine or me, what = "world"}) == nil then best = list[i].car break end
    end
    if not best then local a = U.ahead() best = a and a.car end      -- at the wheel with the view elsewhere: the one ahead of you
    if not best or story(n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", best, -1)) then return nil end
    return best
  end
  local function roll()
    local dice = math.random(100)
    for _, f in ipairs(FILE) do if dice <= f[2] then return f[1] end dice = dice - f[2] end
    return "none"
  end
  local function known(car)
    local k = kept[tostring(car)]
    return k and k.key == tostring(vh.model_key(car)) and k or nil
  end
  function M.of(car)                              -- everything about this car; what is on file is thrown the first time only
    for key, k in pairs(kept) do if not S.there(k.car) then kept[key] = nil end end
    local k = known(car)
    if k then return k end
    local d = D.of(car)
    if not d then return nil end
    k = {car = car, key = tostring(vh.model_key(car)), d = d, file = roll()}
    kept[tostring(car)] = k
    return k
  end
  function M.fault(car) local k = known(car) return k and FAULT[k.file] or nil end      -- duty.lua, a stop begins: what the radio said is what they find
  function M.found(car, fault)                    -- and the other way round: what a stop finds is what the radio says of this car from now on
    local k = M.of(car)
    if k then k.file = fault == "expired" and "licence" or fault == "car" and "papers" or fault == "warrant" and "warrant" or "none" end
  end
  function M.file(k)                              -- what the radio says now; what can change is asked anew
    local c = H.call()
    if c and c.car and tostring(c.car) == tostring(k.car) then return "chase" end
    if n("VEHICLE::IS_VEHICLE_SIREN_ON", k.car) == true or H.isOfficer(n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", k.car, -1)) then return "police" end
    if n("VEHICLE::IS_VEHICLE_STOLEN", k.car) == true then return "stolen" end
    local at = H.lookout.on()
    if at and not at.seen[tostring(k.car)] and D.matches(at.d, k.d) then return "matches" end
    return k.file
  end
  function M.text(k)
    local file, d = M.file(k), k.d
    local text = D.say(d) .. ". " .. vh.translate(WORDS[file])
    if d.bare and d.kind ~= "motorcycle" and file ~= "police" then text = text .. " " .. vh.translate("A car without a plate is worth a look.") end
    return text, file
  end
  function M.why()
    if H.cfg.check == false then return "switched off" end
    if not H.onDuty() then return "only on duty" end
  end
  function M.begin()                              -- the row and the key
    local why = M.why()
    if why then return vh.notify("Police duty: no vehicle check: " .. vh.translate(why)) end
    local me = S.me()
    if not me or not S.alive(me) or vh.mission() == true or vh.paused() then return end
    if busy then return vh.notify("Dispatch: one after the other") end
    local car = M.target()
    if not car then return vh.notify("Police duty: look at a car, no more than 40 m away") end
    local mine = {car = car}
    busy = mine
    vh.notify("Police duty: dispatch, a vehicle check, please")
    vh.after(WAIT + math.random(0, SPREAD), function()
      if busy ~= mine then return end
      busy = nil
      if vh.mission() == true or not S.me() or not S.alive(S.me()) then return end
      if not H.onDuty() or not S.there(car) then return vh.notify("Dispatch: that car is gone") end
      local k = M.of(car)
      if not k then return vh.notify("Dispatch: we have nothing about that one") end
      local text, file = M.text(k)
      log("%s", text)
      vh.note{kind = (file == "none" or file == "police") and "info" or "alarm", title = "Dispatch", text = text, seconds = 8}
    end)
  end
  function M.over() busy = nil end
  vh.on("player_spawned", function() busy, kept = nil, {} end)
  return M
end
