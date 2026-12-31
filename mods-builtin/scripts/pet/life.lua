-- Pet dog, second file: what makes it more than a companion. Tricks that are learned, hunger, thirst and exercise, a nose that leads to
-- something, a watch over you and your home, an injury and the animal clinic, and a cat for the home.
--   local L = load(vh.read_file("life.lua"), "=pet-life")()(vh, S, C)          C: what main.lua hands over, see there
-- Events: "dog_home" {on}: the dog is at home and watches it. "dog_trail" {x, y, z, from}: another mod has a trail, the dog leads you
-- there -> "dog_trail_done" {from, ok}. A sealed packet it finds goes to Backroom as "loot" {id, what, value}; whoever takes it answers
-- "loot_taken" {id}. Without an answer there is money in it.
return function(vh, S, C)
  local isPolice = load(vh.read_file("police.lua"), "=police")()(vh)      -- by the model and by the group COP
  local V = load(vh.read_file("vouch.lua"), "=vouch")()(vh, "pet")      -- bookings of the account
  local L = {}
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log("pet: " .. string.format(...)) end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end

  -- ---------------------------------------------------------------- what it needs
  local need = vh.store.get("need", {})
  for _, k in ipairs({"food", "water", "walk"}) do need[k] = clamp(tonumber(need[k]) or 100, 0, 100) end
  need.portions, need.treats = math.max(0, tonumber(need.portions) or 3), math.max(0, tonumber(need.treats) or 5)
  local function save() vh.store.set("need", need) end
  function L.need() return need end
  -- A dog that is well looks after what you say. A hungry or bored one hears you when it likes you.
  function L.chance()
    local worst = math.min(need.food, need.water, need.walk)
    if worst >= 25 then return 100 end
    return math.floor(clamp(30 + C.bond() * 0.5 + worst, 30, 95))
  end
  function L.heeds()
    if L.chance() >= 100 or math.random(100) <= L.chance() then return true end
    C.say(C.name() .. " looks at you and does nothing. " .. (need.food < 25 and "It is hungry" or need.water < 25 and "It is thirsty" or "It wants to run"))
    return false
  end
  local lastPos
  local function wear(dog, me)                    -- once a second while it is with you
    need.food, need.water = clamp(need.food - 1 / 60, 0, 100), clamp(need.water - 1 / 45, 0, 100)      -- an hour and forty, an hour and a quarter
    local at = S.pos(dog)
    local went = lastPos and S.far(at, lastPos) or 0
    lastPos = at
    if S.car(me) or went < 0.5 then need.walk = clamp(need.walk - 1 / 50, 0, 100) elseif went < 15 then need.walk = clamp(need.walk + went / 12, 0, 100) end
  end
  local function atHome()                         -- at home there is a full bowl
    need.food, need.water = clamp(need.food + 1 / 6, 0, math.max(need.food, 90)), clamp(need.water + 1 / 6, 0, math.max(need.water, 90))
  end
  local receipts
  local function buy(what, sum, text)
    sum = S.cost(sum)
    local ok, why = vh.cash_take(sum)
    if not ok then return C.say("Pet: not paid: " .. tostring(why)) end
    vh.emit("expense", {from = "pet", what = what == "food" and "pet food" or "a bowl of water", sum = sum})
    need[what] = need[what] + 10
    receipts.bought("bag", sum, text, {what = what, count = 10})
    save(); C.build()
    C.say(text .. ", $" .. sum)
  end
  function L.buyFood() buy("portions", 30, "Ten portions of dog food") end
  function L.buyTreats() buy("treats", 20, "Ten treats") end
  local function meal(pose, prop, what, text)
    local dog = C.dog()
    if not dog then return C.say("Pet: no dog with you") end
    if C.busy() or S.car(dog) then return C.say("Pet: not now") end
    if what == "food" then
      if need.portions < 1 then return C.say("Pet: the dog food is gone, buy some on this page") end
      need.portions = need.portions - 1
    end
    need[what] = 100
    save(); C.closer(1)
    C.say(C.name() .. text)
    C.hold(9000)
    vh.after(0, function()
      if C.dog() ~= dog then return end
      local h, at = n("ENTITY::GET_ENTITY_HEADING", dog), S.pos(dog)
      local bowl = S.things({{model = prop, at = {x = at.x - math.sin(h) * 0.7, y = at.y + math.cos(h) * 0.7, z = at.z - 0.4}, heading = h}})
      if bowl and bowl[1] then n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", bowl[1], true, true) end
      if S.alive(dog) then S.pose(dog, pose) end
      vh.wait(8000)
      S.strike(bowl)
    end)
  end
  function L.feed() meal("dog_eat", {"prop_am_dog_bowl_01a", "prop_am_dog_bowl_02a"}, "food", " eats") end
  function L.water() meal("dog_drink", {"prop_am_dog_bowl_02a", "prop_am_dog_bowl_01a"}, "water", " drinks") end

  -- ---------------------------------------------------------------- tricks
  L.tricks = {{"sit", "Sit", "dog_sit"}, {"down", "Lie down", "dog_rest"}, {"beg", "Beg", "dog_beg"}, {"roll", "Roll over", "dog_roll"}, {"dead", "Play dead", "dog_sleep"},
              {"speak", "Speak", "dog_bark"}, {"growl", "Growl", "dog_growl"}, {"howl", "Howl", "dog_howl"}, {"dig", "Dig", "dog_dig"}, {"up", "Stand on two legs", "dog_hind"}}
  local skill = vh.store.get("tricks", {})        -- id -> 20 to 95
  function L.skill(t) return clamp(tonumber(skill[t[1]]) or 20, 20, 95) end
  function L.list()                               -- what this game can show
    local t = {}
    for _, k in ipairs(L.tricks) do if S.canPose(k[3]) then t[#t + 1] = k end end
    return t
  end
  function L.missing()
    local t = {}
    for _, k in ipairs(L.tricks) do if not S.canPose(k[3]) then t[#t + 1] = k[2] end end
    return t
  end
  local practised = -1e9
  function L.trick(t, treat)
    local dog, now = C.dog(), vh.ticks()
    if not dog then return C.say("Pet: no dog with you") end
    if C.busy() or S.car(dog) then return C.say("Pet: not now") end
    if now - practised < 3000 then return end
    if treat and need.treats < 1 then return C.say("Pet: the treats are gone, buy some on this page") end
    if not L.heeds() then return end
    practised = now
    local was = L.skill(t)
    local done = math.random(100) <= was
    if treat then need.treats = need.treats - 1; need.food = clamp(need.food + 2, 0, 100) end
    skill[t[1]] = clamp(was + (treat and 3.75 or 1), 20, 95)
    vh.store.set("tricks", skill)
    save()
    C.hold(8000)
    n("TASK::CLEAR_PED_TASKS", dog, false, false)
    if not done then
      n("TASK::TASK_STAND_STILL", dog, 4000)
      return C.say(C.name() .. " does not understand yet: " .. t[2])
    end
    C.say(C.name() .. ": " .. t[2]:lower() .. (treat and ". Good dog" or ""))
    S.pose(dog, t[3], function(_, ok)
      log("trick %s: %s", t[1], ok and "seen" or "not shown by the game")
      if ok then C.closer(1) return end
      skill[t[1]] = was                           -- not the dog's fault
      if treat then need.treats = need.treats + 1 end
      vh.store.set("tricks", skill); save()
      if not S.canPose(t[3]) then C.say("Pet: your game does not show the trick " .. t[2]:lower() .. ", it is off the list"); C.build() end
    end)
  end

  -- Somebody may pet it (People answer): it sits down, they kneel before it, and all three of you feel better.
  local pettedAt = -1e9
  vh.on("pet_asked", function(_, v)
    local dog = C.dog()
    if not dog or C.busy() or S.car(dog) or type(v) ~= "table" or vh.ticks() - pettedAt < 20000 then return end
    for _, p in ipairs(vh.nearby_people(12, 16)) do
      if tostring(p) == v.who and S.alive(p) then
        pettedAt = vh.ticks()
        C.hold(10000)
        S.pose(dog, "dog_sit")
        if not S.borrow(p, nil, 9000) then return end
        local at = S.pos(dog)
        n("TASK::TASK_GO_TO_COORD_ANY_MEANS", p, {x = at.x + 0.9, y = at.y, z = at.z}, 1.0, nil, false, 0, -1.0)
        vh.after(2500, function()
          if not S.alive(p) or not S.alive(dog) then return end
          n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", p, dog, 800, 0.0, 0.0, 0.0)
          vh.after(900, function() if S.alive(p) then S.pose(p, "inspect") end end)
          vh.emit("talk_say", {who = v.who, moment = "dog_yes"})
          vh.emit("calm", {by = 0.05})
          C.closer(1)
          log("somebody pets it")
        end)
        return
      end
    end
  end)

  -- ---------------------------------------------------------------- the nose: it goes ahead and waits for you
  local hunt, nextHunt = nil, 0                   -- hunt = {kind, at, till, from, sat}
  function L.hunt() return hunt end
  local function endHunt(ok, text)
    local h = hunt
    if not h then return end
    hunt = nil
    if h.kind == "trail" then vh.emit("dog_trail_done", {from = h.from, ok = ok == true}) end
    if h.mark then vh.marker_remove(h.mark) end
    if text then C.say(text) end
    if C.dog() then C.heel() end
  end
  L.endHunt = endHunt
  local function lead(h) h.sat, h.toldAt = false, vh.ticks(); n("TASK::TASK_GO_TO_COORD_ANY_MEANS", C.dog(), {x = h.at.x, y = h.at.y, z = h.at.z}, 2.4, nil, false, 0, -1.0) end
  local function aside(far)                       -- beside a road, so that it can be reached on foot
    local p = S.pos(S.me())
    for _ = 1, 10 do
      local a = math.random() * 2 * math.pi
      local r, h = vh.road_near({x = p.x + math.cos(a) * far, y = p.y + math.sin(a) * far, z = p.z})
      if r and S.far(r, p) > 35 and S.far(r, p) < far * 2 and math.abs(r.z - p.z) < 12 then
        return (S.beside(r, nil, h, 7))
      end
    end
  end
  L.KINDS = {"wallet", "packet", "person"}
  function L.search(kind)
    local dog, now = C.dog(), vh.ticks()
    if not dog then return C.say("Pet: no dog with you") end
    if hunt then return endHunt(false, C.name() .. " gives up the trail") end
    if S.car(S.me()) then return C.say("Pet: get out of the car first") end
    if C.busy() or not S.free() then return C.say("Pet: not now") end
    if now < nextHunt then return C.say(string.format("Pet: nothing in the air. Try again in %d min", math.ceil((nextHunt - now) / 60000))) end
    if not L.heeds() then return end
    if not kind then
      local r = math.random(100)
      kind = r <= 50 and "wallet" or r <= 80 and "packet" or "person"
      if kind == "person" and S.room() == 0 then kind = "wallet" end
    end
    vh.after(0, function()
      local at = aside(70 + math.random(0, 30))
      if not at then return C.say("Pet: nothing in the air here") end
      if not C.dog() then return end
      nextHunt = vh.ticks() + 900000
      C.setMode("hunt")
      hunt = {kind = kind, at = at, till = vh.ticks() + 420000}
      lead(hunt)
      log("a trail: %s, %.0f m away", kind, S.far(S.pos(S.me()), at))
      C.say(C.name() .. " has a trail. Follow it")
    end)
  end
  vh.on("dog_trail", function(_, v)
    if type(v) ~= "table" or not tonumber(v.x) or not tonumber(v.y) then return end
    if not C.dog() or hunt or S.car(S.me()) then return vh.emit("dog_trail_done", {from = v.from, ok = false}) end
    C.setMode("hunt")
    hunt = {kind = "trail", at = {x = v.x, y = v.y, z = tonumber(v.z) or S.pos(S.me()).z}, from = v.from, till = vh.ticks() + 600000}
    lead(hunt)
    C.say(C.name() .. " takes up the trail")
  end)
  local taken
  vh.on("loot_taken", function(_, v) if type(v) == "table" then taken = v.id end end)
  local function give(kind)
    if kind == "wallet" then
      local sum = math.random(4, 24) * 5
      if vh.cash_add(sum) then
        C.found(sum)
        vh.emit("income", {from = "pet", what = "a wallet your dog found", sum = sum, kind = "prize"})
        C.say(C.name() .. " found a wallet with $" .. sum .. " in it")
      else C.say(C.name() .. " found an empty wallet") end
      C.carry()
    elseif kind == "packet" then
      local value = math.random(6, 24) * 25
      local id = "pet" .. vh.ticks()
      taken = nil
      vh.emit("loot", {id = id, what = "a sealed packet", value = value, from = "pet"})
      vh.after(1500, function()
        if taken == id then return C.say(C.name() .. " found a sealed packet. Backroom knows who buys it") end
        local half = value // 2
        if vh.cash_add(half) or vh.bank_add(half) then vh.emit("income", {from = "pet", what = "a sealed packet", sum = half, kind = "dirty"}) end
        C.say(C.name() .. " found a sealed packet with $" .. half .. " in it")
      end)
      S.deed("packet_found", {points = -1})
    end
  end
  local function someone(at)                      -- a missing person sits there
    local q
    q = S.person{model = S.passer() or "a_m_y_aa_tourist_casual_mixed_mid_00", at = at, pose = "sit", name = "The missing person", text = "Are you all right?", stay = 300000, on_use = function(p)
      S.offer(p)
      S.deed("rescue", {points = 4, seen = "witness", who = "a missing person"})
      S.news("A dog finds a missing person", {kind = "people"})
      local sum = S.wage(150)
      if vh.cash_add(sum) or vh.bank_add(sum) then vh.emit("income", {from = "pet", what = "a finder's reward", sum = sum, kind = "prize"}) end
      C.say("The family thanks " .. C.name() .. " with $" .. sum)
      C.closer(3)
      vh.after(1500, function() S.leave(p, "done") end)
    end}
    return q
  end
  local function follow(now, dog, me)
    local h = hunt
    local d, mine = S.pos(dog), S.pos(me)
    if now > h.till then return endHunt(false, C.name() .. " has lost the trail") end
    if S.car(me) and S.far(d, mine) > 60 then return endHunt(false, C.name() .. " comes back, you drove away") end
    if S.far(d, h.at) < 5 then
      if not h.there then h.there = now; S.pose(dog, h.kind == "packet" and "dog_dig" or "dog_sniff"); return end
      if now - h.there < 4000 or S.far(d, mine) > 12 then return end
      C.closer(2)
      if h.kind == "person" then vh.after(0, function() if not someone(h.at) then give("wallet") end end) else give(h.kind) end
      log("the trail ended: %s", h.kind)
      return endHunt(true)
    end
    if S.far(d, mine) > 28 then                   -- it waits for you
      if not h.sat then h.sat = true; S.pose(dog, "dog_sit") end
    elseif h.sat or now - h.toldAt > 15000 then
      if h.sat then S.still(dog) end
      if now - h.toldAt > 90000 and S.far(d, h.at) < 40 then h.at.x, h.at.y, h.at.z = d.x, d.y, d.z end      -- cannot get there: what it looks for lies here
      local since = h.toldAt
      lead(h)
      if now - since > 15000 and h.last and S.far(h.last, d) < 2 then h.at.x, h.at.y, h.at.z = d.x, d.y, d.z end
      h.last = d
    end
  end

  -- ---------------------------------------------------------------- watching: a stranger with a gun, and your home
  local warned, warnedAt = {}, -1e9
  local UNARMED = {[0] = true, [0x5595784F] = true, [vh.joaat("weapon_unarmed")] = true}
  local function watch(now, dog, me)
    if C.cfg().watch == false or now - warnedAt < 30000 or S.car(me) then return end
    local group = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", me)
    local mine = S.pos(me)
    for _, p in ipairs(vh.nearby_people(22, 12)) do
      local key = tostring(p)
      if p ~= dog and not warned[key] and S.alive(p) then
        local gun = vh.weapon(p)
        local name = gun and not UNARMED[gun] and string.lower(vh.model_name(vh.model_key(p) or 0) or "")      -- only of somebody with a weapon: most have none
        if name and n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", p) ~= group and not vh.story_person(p) and not isPolice(p) and
          not name:find("police") and not name:find("cop") and not name:find("sheriff") and not name:find("security") and not name:find("guard") then
          warned[key], warnedAt = true, now
          C.say(C.name() .. string.format(vh.units() == "imperial" and " growls: somebody with a weapon, %d yd away" or " growls: somebody with a weapon, %d m away", math.floor(S.far(S.pos(p), mine) * (vh.units() == "imperial" and 1.0936 or 1))))
          if S.canPose("dog_growl") then C.hold(4000); S.pose(dog, "dog_growl") end
          return
        end
      end
    end
  end
  local homeOn, homeAt = nil, -1e9
  local function guardHome(now)
    local on = C.cfg().home ~= false and C.dog() == nil and not L.hurt()
    if on ~= homeOn or now - homeAt > 60000 then homeOn, homeAt = on, now; vh.emit("dog_home", {on = on}) end
  end

  -- ---------------------------------------------------------------- hurt, and the animal clinic
  local CLINIC = {x = -3048.5, y = -6584.6, z = 3, name = "Animal Hospital"}      -- as Map markers has it
  local hurtTill = tonumber(vh.store.get("hurt", 0)) or 0
  function L.hurt() return hurtTill > S.minute() end
  function L.injure()
    if C.cfg().injury == false then return false end
    hurtTill = S.minute() + 1440
    vh.store.set("hurt", hurtTill)
    log("hurt until minute %d", hurtTill)
    return true
  end
  vh.on("place_found", function(_, v)
    if type(v) == "table" and v["for"] == "pet" and type(v.list) == "table" and v.list[1] then CLINIC = v.list[1] end
  end)
  function L.clinic()
    if not L.hurt() then return C.say("Pet: " .. C.name() .. " is well") end
    local here = S.pos(S.me())
    if S.far(here, CLINIC) > 40 then
      vh.emit("guide_to", {name = CLINIC.name or "Animal Hospital", x = CLINIC.x, y = CLINIC.y, z = CLINIC.z or CLINIC.ground or here.z, from = "pet"})
      return C.say("Pet: the animal clinic is on your map. Press this again there")
    end
    local sum = S.cost(250)
    local ok, why
    if (vh.cash() or 0) >= sum then ok, why = vh.cash_take(sum) else ok, why = V.take(sum, "the animal clinic") end
    if not ok then return C.say("Pet: not paid: " .. tostring(why)) end
    vh.emit("expense", {from = "pet", what = "the animal clinic", sum = sum})
    hurtTill = 0
    vh.store.set("hurt", 0)
    C.closer(3)
    C.say(C.name() .. " is well again, $" .. sum)
  end

  -- ---------------------------------------------------------------- the cat: it lives at your home and nowhere else
  local CATS = {"crm_cat_domestic_m_00", "crm_cat_shorthairamerican_m_00"}
  local cat = vh.store.get("cat", nil)            -- {name, model, at = {x, y, z}}
  local homes, puss, pussAt = {}, nil, -1e9
  function L.cat() return cat end
  function L.puss() return puss end
  vh.on("places", function(_, v)
    if type(v) ~= "table" or v.from ~= "Homes" or type(v.list) ~= "table" then return end
    homes = {}
    for _, h in ipairs(v.list) do if type(h) == "table" and tonumber(h.x) and tonumber(h.y) and not tostring(h.name):find("^For sale") then homes[#homes + 1] = h end end
  end)
  local function homeNear(p, far) for _, h in ipairs(homes) do if S.far(p, h) < far then return h end end end
  L.homeNear = homeNear
  function L.adoptCat()
    if cat then return C.say("Pet: you have a cat already") end
    if not homeNear(S.pos(S.me()), 30) then return C.say("Pet: a cat needs a home. Stand at the door of a home of yours (Better Life > Home and sleep)") end
    local sum = S.cost(180)
    local ok, why = vh.cash_take(sum)
    if not ok then return C.say("Pet: not paid: " .. tostring(why)) end
    vh.emit("expense", {from = "pet", what = "a cat", sum = sum})
    cat = {name = "Mimi", model = CATS[math.random(#CATS)]}
    vh.store.set("cat", cat)
    receipts.bought("cat", sum, "A cat")
    C.build()
    C.say("A cat lives with you now, $" .. sum)
  end
  function L.nameCat()
    if not cat then return end
    vh.ask_text("Your cat's name", cat.name, function(text) if text and #text > 0 then cat.name = text:sub(1, 24); vh.store.set("cat", cat) end end)
  end
  local function noCat()
    cat = nil
    vh.store.set("cat", nil)
    if puss then S.leave(puss, "given away", "now"); puss = nil end
    C.build()
  end
  receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, "pet", S, {      -- an older save gives the money back
    bag = {has = function(d) return (need[d.what] or 0) > 0 end, undo = function(d) need[d.what] = math.max(0, (need[d.what] or 0) - (tonumber(d.count) or 0)); save(); C.build() end},
    cat = {has = function() return cat ~= nil end, undo = noCat},
  })
  L.receipts = receipts
  function L.giveCat()
    noCat()
    C.say("Pet: the cat has a new home")
  end
  local function catStep(now, me)
    if puss and (puss.over or not S.alive(puss.ped)) then puss = nil end
    if not cat then return end
    local p = S.pos(me)
    if puss then
      if now - pussAt > 60000 then pussAt = now; S.pose(puss.ped, ({"cat_sleep", "cat_sit", "cat_groom"})[math.random(3)]) end
      if S.far(p, puss.at) > 60 then S.leave(puss, "you left", "now"); puss = nil end
      return
    end
    if now - pussAt < 20000 or S.car(me) or not homeNear(p, 12) or not S.free() then return end
    pussAt = now
    vh.after(0, function()
      local h = n("ENTITY::GET_ENTITY_HEADING", me)
      local q = S.person{model = {cat.model, CATS[1]}, at = {x = p.x + math.sin(h) * 2.2, y = p.y - math.cos(h) * 2.2, z = p.z}, heading = h, pose = "cat_sit", guest = true, name = cat.name, text = "Stroke the cat", on_use = function()
        if vh.ticks() - (puss and puss.stroked or -1e9) < 60000 then return end      -- once a minute (it was the time the cat came, so once for good)
        if puss then puss.stroked = vh.ticks() end
        vh.emit("calm", {by = 0.1})
        C.say(cat.name .. " purrs")
      end}
      puss = q
      log("the cat: %s", q and "there" or "could not come")
    end)
  end

  -- ---------------------------------------------------------------- once a second, from main.lua
  local savedAt, askedAt, kept = 0, -1e9, nil
  function L.step(now)
    local me = S.me()
    if not me or not S.alive(me) then return end
    if now - askedAt > 60000 then
      askedAt = now
      vh.emit("places_ask", {})
      vh.emit("place_find", {["for"] = "pet", kinds = {"service"}, from = 0, to = 20000, most = 1, words = {"animal"}})
    end
    local dog = C.dog()
    if dog then
      if C.cfg().needs ~= false then wear(dog, me) end
      if hunt then follow(now, dog, me) elseif C.mode() == "follow" and not C.busy() then watch(now, dog, me) end
    else
      lastPos = nil
      atHome()
      if hunt then endHunt(false) end
    end
    guardHome(now)
    catStep(now, me)
    if now - savedAt > 30000 then                 -- only what has changed: at home with a full bowl nothing does
      savedAt = now
      local is = string.format("%.0f %.0f %.0f", need.food, need.water, need.walk)
      if is ~= kept then kept = is; save() end
    end
  end
  -- A trail ends as every other does: main.lua leaves the mode "hunt", and whoever asked for it hears that it is over. Until 2026-12-26 the
  -- trail was only forgotten here, and after a death the dog stood there for good, "leading you to something".
  vh.on("player_spawned", function() endHunt(false); puss = nil; homeOn = nil end)
  vh.on("day_ask", function() if L.hurt() then vh.emit("day_line", {from = "Pet", text = C.name() .. " is hurt"}) end end)
  function L.stop() endHunt(false); vh.emit("dog_home", {on = false}); save() end
  return L
end
