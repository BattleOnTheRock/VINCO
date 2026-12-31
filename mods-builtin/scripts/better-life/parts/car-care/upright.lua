-- Car care, a car on its roof or its side: help at the car itself, so that nobody has to push it with another one or look for a button in the menu.
--   when      the car you drove last lies still, you stand beside it, nobody sits in it, and there is neither a mission nor the police after you. Not in
--             water, not while it burns, and no motorcycles, boats, planes or trailers
--   push      it rolls away from you, over its long side. Three heaves, then it goes over: the game's own physics turn it (ENTITY::SET_ENTITY_ANGULAR_
--             VELOCITY), so a wall or a tree simply holds it. Before and meanwhile it is looked whether a car or somebody is where it comes down
--   steps     when that function does nothing here, and for the roadside service: turned on the spot, a little in each picture, with ENTITY::SET_ENTITY_
--             ROTATION, which the menu's own row "Back on its wheels" uses. It needs a hand's breadth more room than the car has already
--   service   the roadside service of life.lua, with a tow truck of City services when that part runs. For what is too heavy, or has no room beside it.
--             Another car or a wall right beside it: it is set down at the road, where free.lua finds a place
-- In testing: only the turning by SET_ENTITY_ROTATION has been seen in the game.
-- H: {n, cfg, me, pos, parked, pay, helper, helping, free}
return function(vh, H)
  local n, cfg, M = H.n, H.cfg, {}
  local REACH, STILL, LIES, STANDS = 4.5, 1500, 0.35, 0.85      -- m; ms; the upright value: 1 on its wheels, 0 on its side, -1 on its roof
  local LINE = "car-care-upright"
  local PRICE, HEAVY_PRICE = 100, 250
  local function set(words) local t = {} for w in words:gmatch("%S+") do t[w] = true end return t end
  local OTHERS = set[[alvinov1 aphid avarus bmx carbonrs cliffhanger cruiser crusher double eboost enduro erode esskey fcr lectro lombike manchez mobilityscooter nightblade2 nimbe pulsebike
    ragno sanchez scorcher sfb1000 sovereign107 tribike wheelchair zombieb airgator azure blade500 bombora calder clarion cretacean dibnah dinghy flatdeck fortune hemming inflatableflamingo
    inflatabletowring kayak lurepredator marquis nepa pontoon rhode seacab seaenchantress seashark sedna shasa skivvy speeder700gt squalo tao torlan yakuruna coastguard 216cstreamer dodo
    duster duster2 dzy200 dzy80 jet jet2 lazer mallard mammatus nimbus shamal buzzard maverick seasparrow supervolito swift volatus polmav valkyrie cargobob airmule freight freightcar freightgrain
    freighttrailer metromule metrotrain2 quadtrailer tankercar train traincar2 baletrailer graintrailer]]
  local HEAVY = set[[airbus boxville bus2 bus2_dmg bus2_frag coach journey rentalbus shuttle taco benson biff bulldozer crane digger dump furrowtc2350 guardiantx2 hauler mb210 muckspreader mule
    packer phantom3 ripley rubble sprayer spreader telehandler tiptruck towtruck tractor2 ambulance ambulance2 apc brigade firetruk firetruk2 rhino riot stockade marshall]]
  local LARGE = set[[burrito minivan moocher rumpo speedo spritz trotter vivanite voyager youga2 yougaxl bison bison1800 bison3800 contender sandking_4dr sandkingxt granger granger3600lx cavalcade3
    landstalker2 patriot3 wastelander kamacho caracara4x4]]
  local prompt, question, since, saw, job        -- the key at the car, and what it asks; since when it lies still; which one the log knows; {car, mode, ...}: what is being done
  local function call(name, ...) local ok, v = pcall(n, name, ...) if ok then return v end end
  local function there(e) return e ~= nil and e ~= 0 and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function up(car) return tonumber((call("ENTITY::GET_ENTITY_UPRIGHT_VALUE", car))) or 1 end
  local function log(...) vh.log("car-care: " .. string.format(...)) end
  local function same(a, b) return tostring(a) == tostring(b) end

  function M.weight(car)                          -- "light", "large", "heavy", or nil: none of ours
    local name = tostring(vh.model_name(vh.model_key(car)) or ""):lower()
    local file = name:match("%(([%w_]+)%)%s*$")
    name = file or name
    if OTHERS[name] or name:find("^trailer") then return nil end
    if HEAVY[name] then return "heavy" end
    -- The seats only for a model whose name says nothing: on 2026-12-26 they made an ordinary saloon "too heavy" in the game.
    if not file and (tonumber((call("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car))) or 0) >= 9 then return "heavy" end
    return LARGE[name] and "large" or "light"
  end
  function M.lies(car)                            -- "roof", "side", or nil: it stands
    local u = up(car)
    return u < LIES and (u < -0.5 and "roof" or "side") or nil
  end
  local function empty(car) for seat = -1, 2 do if there(call("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, seat)) then return false end end return true end
  local function quiet(p) return not n("ENTITY::IS_ENTITY_DEAD", p) and (not vh.has("mission") or vh.mission() == false) and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) == 0 end
  local function dry(car) return n("ENTITY::IS_ENTITY_IN_WATER", car) ~= true and n("FIRE::IS_ENTITY_ON_FIRE", car) ~= true and n("ENTITY::IS_ENTITY_DEAD", car) ~= true end

  -- ---------------------------------------------------------------- which way it goes, and what is there
  -- Turning about the long axis F with the sign s, the car comes down on the side s * (F.y, -F.x). On its side only one way is right: the one that lifts its
  -- roof, away from whoever stands at the roof. On its roof both are, so it goes away from you.
  function M.plan(car, lies)                      -- {s, at, fx, fy, dx, dy, need}, and why you cannot push it like that; the plan also then, for the roadside service
    local function to(x, y) return n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", car, {x = x, y = y, z = 0.0}) end
    local at, f, r, p = to(0.0, 0.0), to(0.0, 1.0), to(1.0, 0.0), H.pos(H.me())
    local fx, fy = f.x - at.x, f.y - at.y
    local long = math.sqrt(fx * fx + fy * fy)
    local why
    if long < 0.6 then
      local turn = n("ENTITY::GET_ENTITY_HEADING", car) or 0
      fx, fy, long, why = -math.sin(turn), math.cos(turn), 1, "It stands on its end. That is nothing for one person"
    end
    fx, fy = fx / long, fy / long
    local beside, side = (at.x - p.x) * fy - (at.y - p.y) * fx, r.z - at.z
    local s = lies == "side" and (side > 0 and 1 or -1) or beside >= 0 and 1 or -1
    if not why and beside * s < 0.6 then why = lies == "side" and beside * s < -0.6 and "It would come down on you. Go round to its roof" or "Stand at its long side to push" end
    return {s = s, at = at, fx = fx, fy = fy, dx = s * fy, dy = -s * fx, need = lies == "roof" and 3.6 or 2.4}, why
  end
  -- What stands within need metres of its middle, on the side where it comes down, or on both sides: "car", "somebody", "you", or nil
  function M.inTheWay(car, g, need, both)
    local function hits(p, wide, long)
      local x, y = p.x - g.at.x, p.y - g.at.y
      local t, along = x * g.dx + y * g.dy, math.abs(x * g.fx + y * g.fy)
      return math.abs(p.z - g.at.z) < 3 and along < long and t < need + wide and t > (both and -need - wide or -0.5)
    end
    for _, v in ipairs(vh.nearby_vehicles(14, 16)) do if not same(v, car) and there(v) and hits(H.pos(v), 1.1, 4.4) then return "car" end end
    for _, q in ipairs(vh.nearby_people(12, 16)) do if there(q) and hits(H.pos(q), 0.4, 2.9) then return "somebody" end end
    if hits(H.pos(H.me()), 0.4, 2.9) then return "you" end
  end
  -- Walls: the game's sight from the car. In our test runs it said no everywhere at first, so it is tried out: up into the open it has to be clear, into the
  -- ground not. true, false, or nil: its word is of no use here, and then only the physics know.
  function M.sight(car, g, need, both)
    local function clear(x, y, z) return call("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD", car, {x = x, y = y, z = z}, true, false) end
    local a = g.at
    if clear(a.x, a.y, a.z + 4) ~= true or clear(a.x, a.y, a.z - 4) ~= false then return nil end
    for _, side in ipairs(both and {1, -1} or {1}) do
      for _, along in ipairs({0, -1.7, 1.7}) do
        if clear(a.x + g.dx * need * side + g.fx * along, a.y + g.dy * need * side + g.fy * along, a.z + 0.6) ~= true then return false end
      end
    end
    return true
  end
  local BLOCKS = {car = "Another car stands where it would come down", somebody = "Somebody stands where it would come down", you = "It would come down on you"}
  local function mayPush(car, lies)               -- the plan, or nil and why not
    if M.weight(car) == "heavy" then return nil, "Too heavy for one person" end
    local g, why = M.plan(car, lies)
    if why then return nil, why end
    local what = M.inTheWay(car, g, g.need)
    if what then return nil, BLOCKS[what] end
    g.sight = M.sight(car, g, g.need)
    if g.sight == false then return nil, "There is no room beside it" end
    return g
  end

  -- ---------------------------------------------------------------- the work
  local function over(j, text)                    -- the end, good or bad: nothing is held any more
    if job ~= j then return end
    job, since = nil, nil
    vh.task_line(LINE)
    if j.held and there(j.car) then n("ENTITY::FREEZE_ENTITY_POSITION", j.car, false) end
    if text then vh.notify("Car care: " .. text) end
  end
  local function goOn(j)                          -- asked in each picture while you push
    if job ~= j then return false end
    local p, now = H.me(), vh.ticks()
    if not p or not there(j.car) then return over(j) end
    if not quiet(p) or n("PED::IS_PED_ON_FOOT", p) ~= true or flat(H.pos(p), j.stand) > 1.6 then return over(j, "you let go before it was over") end
    if now >= (j.look or 0) then
      j.look = now + 250
      if not empty(j.car) then return over(j, "somebody sits in it") end
      local what = M.inTheWay(j.car, j.g, j.g.need)
      if what then return over(j, what == "you" and "you stand where it comes down" or "you stop, something is in the way") end
    end
    return true
  end
  -- On the spot, a little in each picture, while its middle rises as far as its corners need. ms: how long it takes
  local function steps(j, ms)
    local car, at, r = j.car, H.pos(j.car), n("ENTITY::GET_ENTITY_ROTATION", j.car, 2)
    if not r then return over(j) end
    local size = j.weight == "heavy" and 1.5 or j.weight == "large" and 1.15 or 1
    local function low(pitch, roll) return size * (2.3 * math.abs(math.sin(pitch)) + math.abs(math.cos(pitch)) * (0.95 * math.abs(math.sin(roll)) + 0.75 * math.abs(math.cos(roll)))) end
    local roll = r.y % (2 * math.pi)              -- radians, as everywhere in this game
    local goal = roll > math.pi and 2 * math.pi or 0
    if math.abs(roll - math.pi) < 0.6 then goal = j.g.s > 0 and 2 * math.pi or 0 end      -- on its roof both ways are as long
    local ground, from = at.z - low(r.x, roll), vh.ticks()
    j.held = true
    n("ENTITY::FREEZE_ENTITY_POSITION", car, true)
    repeat
      if job ~= j then return end
      if not there(car) then return over(j) end
      local k = math.min(1, (vh.ticks() - from) / ms)
      local e = k * k * (3 - 2 * k)
      local pitch, now = r.x * (1 - e), roll + (goal - roll) * e
      n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", car, {x = at.x, y = at.y, z = ground + low(pitch, now) + 0.1 * math.min(1, k * 5)}, false, false, false, 0.0)
      n("ENTITY::SET_ENTITY_ROTATION", car, {x = pitch, y = now, z = r.z}, 2, true)
      vh.wait(0)
    until k >= 1
    if job ~= j then return end
    j.held = nil
    if not there(car) then return over(j) end
    n("ENTITY::FREEZE_ENTITY_POSITION", car, false)
    call("PHYSICS::ACTIVATE_PHYSICS", car)        -- it settles by itself, a hand's breadth down
    return true
  end
  local function settle(j)                        -- does it stand when it has come to rest?
    local from, t = vh.ticks(), 0
    repeat
      vh.wait(100)
      t = vh.ticks() - from
    until job ~= j or not there(j.car) or t > 2500 or t > 500 and (n("ENTITY::GET_ENTITY_SPEED", j.car) or 0) < 0.3
    if job ~= j or not there(j.car) then return over(j) end
    local u = up(j.car)
    log("back on its wheels, %s: %s, upright %.2f", j.mode, u > STANDS and "it stands" or "it does not stand", u)
    return u > STANDS
  end
  local function push(j)
    local car, g, p = j.car, j.g, H.me()
    if not p or job ~= j then return over(j) end
    local function spin(w) call("ENTITY::SET_ENTITY_ANGULAR_VELOCITY", car, {x = g.fx * g.s * w, y = g.fy * g.s * w, z = 0.0}) end      -- radians a second
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", p, car, 1500, 0.0, 0.0, 0.0)
    call("PHYSICS::ACTIVATE_PHYSICS", car)
    local from, first = vh.ticks(), up(car)
    while true do                                 -- one, two, three
      if not goOn(j) then return end
      local t = vh.ticks() - from
      if t >= j.ms then break end
      vh.task_line(LINE, {left = "You push", mid = "Stay at the car", right = math.floor(t / j.ms * 100) .. " %", progress = t / j.ms})
      if t % 1300 > 950 then spin(0.35 + 0.35 * t / j.ms) end
      vh.wait(0)
    end
    vh.task_line(LINE)
    local start, best = up(car), up(car)
    local t0, bestAt = vh.ticks(), vh.ticks()
    while best < 0.7 do                           -- from there on its own weight does the rest
      if not goOn(j) then return end
      local now, u = vh.ticks(), up(car)
      if u > best + 0.03 then best, bestAt = u, now end
      if now - bestAt > 900 or (n("ENTITY::GET_ENTITY_SPEED", car) or 0) > 6 then break end
      spin(math.min(1.7, 0.7 + (now - t0) / 700))
      vh.wait(0)
    end
    log("pushed from its %s: upright %.2f, after the heaves %.2f, turned to %.2f (ENTITY::SET_ENTITY_ANGULAR_VELOCITY), room beside it %s", j.lies, first, start, best, g.sight == nil and "not readable" or "seen")
    -- It did not even begin to move: not this way. Or it lies on its side now with nothing beside it: in the game the push alone brought a
    -- Sultan from -0.79 to -0.17 and no further (2026-12-26). The rest is turned in steps.
    if best < 0.7 and (best < start + 0.08 or g.sight == true) then
      j.mode = "pushed, in steps"
      if not steps(j, 2000) then return end
    elseif best < 0.7 then return over(j, "something holds it. The roadside service gets it up") end
    local ok = settle(j)
    if job == j then over(j, ok and "it stands on its wheels again" or "it fell back. Once more, or call the roadside service") end
  end
  function M.effort(weight, lies) return (weight == "large" and 6 or 4) + (lies == "roof" and 2 or 0) end      -- seconds
  function M.price(weight) return H.price(weight == "heavy" and HEAVY_PRICE or PRICE) end
  function M.push(car)
    local lies = M.lies(car)
    if job or not lies then return end
    local g, why = mayPush(car, lies)
    if not g then return vh.notify("Car care: " .. why) end
    local weight = M.weight(car)
    local j = {car = car, mode = "pushed", lies = lies, weight = weight, g = g, stand = H.pos(H.me()), ms = M.effort(weight, lies) * 1000}
    job = j
    M.shut()
    vh.after(0, function() push(j) end)
  end

  -- The roadside service: with somebody of City services, or at once. It turns the car on the spot; only right beside it nobody may be.
  local function lifted(c)
    local car = c.car
    local lies = there(car) and M.lies(car)
    if job or not lies or not H.me() then return end
    local weight = M.weight(car)
    local wide = weight == "heavy" and 2.0 or 1.5
    local j, asked, from = {car = car, mode = "roadside service", lies = lies, weight = weight, g = (M.plan(car, lies))}, false, vh.ticks()
    job = j
    vh.after(0, function()
      local what
      while true do
        if job ~= j then return end
        if not there(car) or not H.me() or vh.has("mission") and vh.mission() == true then return over(j) end
        what = empty(car) and M.inTheWay(car, j.g, wide, true) or not empty(car) and "you" or nil
        if what ~= "you" and (what ~= "somebody" or vh.ticks() - from > 20000) then break end
        if vh.ticks() - from > 60000 then return over(j, "nobody could get near your car. Nothing was paid") end
        if not asked then asked = true vh.notify("Car care: step back a little, please") end
        vh.wait(300)
      end
      if not what and M.sight(car, j.g, wide, true) == false then what = "wall" end
      local place, turn
      if what then                                -- no room here: at the road
        local road, degrees = vh.road_near(j.g.at)
        if road then place, turn = H.free.near(road, math.rad(degrees or 0), 3.0, 40) end
        if not place then return over(j, "there is no room for it, here or at the road. Nothing was paid") end
      end
      if not H.pay(M.price(weight), "getting your car back on its wheels") then return over(j) end
      j.paid = true
      if place then
        vh.dim(0.9, 400, "They pull it to the road")
        vh.wait(700)
        vh.dim(0, 600)
        if job ~= j or not there(car) then return over(j) end
        n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", car, {x = place.x, y = place.y, z = place.z + 0.8}, false, false, false, 0.0)
        n("ENTITY::SET_ENTITY_ROTATION", car, {x = 0.0, y = 0.0, z = turn}, 2, true)
      elseif not steps(j, 2600) then return end
      if not settle(j) then
        if job ~= j then return end
        local r = n("ENTITY::GET_ENTITY_ROTATION", car, 2)
        n("ENTITY::SET_ENTITY_ROTATION", car, {x = 0.0, y = 0.0, z = r and r.z or 0.0}, 2, true)
        n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
      end
      over(j, "your car stands on its wheels again ($" .. M.price(weight) .. ")")
    end)
  end
  function M.service(c)
    if job or not c or not there(c.car) or not M.lies(c.car) then return end
    M.shut()
    if not H.helper(lifted, {c = c, kind = "tow", price = M.price(M.weight(c.car)), coming = "A tow truck is on its way", here = "The tow truck is here", works = "They get your car up"}) then lifted(c) end
  end

  -- ---------------------------------------------------------------- the offer
  function M.down()                               -- the car you drove last, when help for it makes sense, and how far it is: for the key and for Contacts
    local c, p = H.parked(), H.me()
    if not cfg.upright or job or H.helping() or not c or not p or not there(c.car) then return nil end
    local a, b = H.pos(p), H.pos(c.car)
    if flat(a, b) > 60 or not M.lies(c.car) or not M.weight(c.car) or not quiet(p) or n("PED::IS_PED_ON_FOOT", p) ~= true then return nil end
    if (n("ENTITY::GET_ENTITY_SPEED", c.car) or 0) > 0.3 or not dry(c.car) or not empty(c.car) then return nil end
    return c, flat(a, b), math.abs(a.z - b.z)
  end
  local function ask()
    local c = M.down()
    if not c then return end
    local lies, weight = M.lies(c.car), M.weight(c.car)
    local _, why = mayPush(c.car, lies)
    question = H.W.decide{window = {icon = "car", facts = (c.model or "") ~= "" and {{"Your car", (c.model:gsub("^%l", string.upper))}} or nil}, title = lies == "roof" and "Your car lies on its roof" or "Your car lies on its side", text = "Pushing costs nothing but effort, and it needs room on the other side. The roadside service gets every car up.",
      options = {{id = "push", text = "Push it over yourself", right = M.effort(weight, lies) .. " s", why = why}, {id = "service", text = "Call the roadside service", right = "$" .. M.price(weight)}}, confirm = "Do it", cancel = "Leave it", seconds = 40,
      on_answer = function(id)
        question = nil
        local now = id and M.down()
        if not now or not same(now.car, c.car) then return end
        if id == "push" then M.push(c.car) else M.service(c) end
      end}
  end
  function M.shut()
    if prompt then vh.note_close(prompt) end
    if question then H.W.close(question) end
    prompt, question = nil, nil
  end
  function M.offered() return prompt ~= nil or job ~= nil end      -- the key under the bonnet stays away meanwhile
  function M.watch(now)                           -- twice a second
    local c, far, high = M.down()
    if not c then since = nil return M.shut() end
    since = since or now
    if now - since < STILL then return end
    if far > REACH + 1 or high > 3 then return M.shut() end
    if not prompt then
      prompt = vh.prompt{text = "Get the car back on its wheels", entity = c.car, radius = REACH, on_use = ask}
      if saw ~= tostring(c.car) then
        saw = tostring(c.car)
        log("your car lies on its %s, upright %.2f; in the air by the game's word: %s; %s", M.lies(c.car), up(c.car), tostring(call("ENTITY::IS_ENTITY_IN_AIR", c.car)), M.weight(c.car))
      end
    end
  end
  function M.stop()
    M.shut()
    local j = job
    if j then over(j) end
    if j and j.paid and there(j.car) then         -- broken off, but it is paid: at once
      local r = n("ENTITY::GET_ENTITY_ROTATION", j.car, 2)
      n("ENTITY::SET_ENTITY_ROTATION", j.car, {x = 0.0, y = 0.0, z = r and r.z or 0.0}, 2, true)
      n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", j.car, true, 0, false)
    end
    since = nil
  end
  return M
end
