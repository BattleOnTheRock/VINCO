-- Homes, the animals: small ones for every home, and larger ones for a home with a garden or a plot of land. All of it is ours.
--   the shelter   the app Homes, the page of a home: choose the kind, the look and the name; it is brought while you are away or there
--   living there  they exist only while you are near ("Animals: how far away I see them") and walk about a place you choose. They rest, keep to
--                 their place at night, come when you call, run from shots and come back. Nobody can hurt them; should one die all the same,
--                 it is at the vet's for a game day
--   you and them  the key beside one: look at it, stroke it ("calm" for Needs, once a minute), feed it, give it away. A hungry one lays no
--                 eggs and that is all: nothing bad ever happens
--   the yard      switched on, hens that were fed bring eggs at noon: event "groceries" {where = "home"}, for the kitchen of Needs
--   no show       one the game never made, on three days or for ten real minutes beside its place, goes back to the shelter and all of its price
--                 comes back. Without experimental spawning none is sold. One that was here once is not given up: it is tried again and again
-- Kept in the state of keep.lua (a sale and the receipts know it): pets = {{id, sp, look, name, trait, fed, vet, paid, came, miss}, ...}, petsAt = {pet, yard}
-- (the places you chose), petsDay (the last day with eggs). Heard: "home_things" {home, pets}: a bowl or a basket stands there.
-- The dog that goes with you is the mod Pet dog; a dog of the shelter stays at home.
--
-- The models: most stand in VINCO_BaseCatalog.tsv, so the menu has read them in the game. The others are known by name and key only
-- (VINCO_ModelNames.tsv) and nobody has seen one yet: cow, goat, sheep, pig, dodo, cockatoo, gopher tortoise, and as a look the second boar, the Leghorn cock,
-- the Pekin duck and the quarter horse. Whether they walk, stand and stay when WE put them somewhere was never watched but for dog and cat:
-- that is asked by the test "every kind of animal, at a home" (test.lua). A kind that passed goes into PROVEN, all others are "in testing".
-- No milk: the kitchen of Needs has no such thing.
return function(vh, A)
  local H, S, G = A.H, A.S, {}
  local add, money, say, short = A.add, A.money, A.say, A.short
  local MOST_YARD, MOST_AT_ONCE, VET, HUNGRY, STARVED = 6, 10, 1440, 1440, 2880      -- minutes of the game's clock
  local PATIENCE, DAYS = 600000, 3                -- ms beside its place, and days, on which an animal could not be made
  local ROOM = {pet = 8, yard = 14}               -- metres round their place
  local PROVEN = {dog = true, cat = true}
  G.PROVEN = PROVEN
  -- id, name, "pet" or "yard", price, a meal, looks {name, model}; rest and night: postures of stage.lua the game has shown; lays: what it brings
  local SPECIES = {
    {id = "dog", name = "Dog", kind = "pet", price = 220, meal = 5, rest = {"dog_sit", "dog_rest", "dog_sniff"}, night = "dog_sleep", eats = "dog_eat",
      looks = {{"Labrador", "crm_dog_retrieverlabrador_m_00"}, {"German shepherd", "crm_dog_shepherdgerman_m_00"}, {"French bulldog", "crm_dog_bulldogfrench_m_00"}, {"Chihuahua", "crm_dog_chihuahua_m_00"}, {"Yorkshire terrier", "crm_dog_terrieryorkshire_m_00"}}},
    {id = "cat", name = "Cat", kind = "pet", price = 180, meal = 4, rest = {"cat_sit", "cat_groom"}, night = "cat_sleep", eats = "cat_eat", looks = {{"Shorthair", "crm_cat_shorthairamerican_m_00"}, {"Former stray", "crm_cat_feral_m_00"}}},
    {id = "rabbit", name = "Rabbit", kind = "pet", price = 60, meal = 2, looks = {{"Cottontail", "crm_rabbit_cottontaileastern_m_00"}, {"Marsh rabbit", "crm_rabbit_marsh_m_00"}}},
    {id = "turtle", name = "Turtle", kind = "pet", price = 90, meal = 2, looks = {{"Box turtle", "crr_turtle_boxflorida_m_00"}, {"Softshell turtle", "crr_turtle_softshellflorida_m_00"}, {"Snapping turtle", "crr_turtle_snappingflorida_m_00"}}},
    {id = "tortoise", name = "Gopher tortoise", kind = "pet", price = 130, meal = 2, looks = {{"Gopher tortoise", "crr_tortoise_gopher_m_00"}}},
    {id = "iguana", name = "Iguana", kind = "pet", price = 120, meal = 3, looks = {{"Green", "crr_iguana_green_m_00"}, {"Green, another one", "crr_iguana_green_m_01"}}},
    {id = "parrot", name = "Parrot", kind = "pet", bird = true, price = 450, meal = 3, looks = {{"Blue and yellow macaw", "crb_parrot_macawblueyellow_m_00"}}},
    {id = "cockatoo", name = "Cockatoo", kind = "pet", bird = true, price = 480, meal = 3, looks = {{"Yellow-crested", "crb_cockatoo_crestedyellow_m_00"}}},
    {id = "parakeet", name = "Parakeet", kind = "pet", bird = true, price = 80, meal = 2, looks = {{"Monk parakeet", "crb_parakeet_monk_m_00"}}},
    {id = "snake", name = "Snake", kind = "pet", price = 110, meal = 4, looks = {{"Corn snake", "crr_snake_corn_m_00"}, {"Kingsnake", "crr_snake_kingflorida_m_00"}}},
    {id = "raccoon", name = "Raccoon", kind = "pet", price = 100, meal = 3, looks = {{"Raccoon", "crm_raccoon_northern_m_00"}}},
    {id = "opossum", name = "Opossum", kind = "pet", price = 70, meal = 3, looks = {{"Opossum", "crm_opossum_virginia_m_00"}}},
    {id = "skunk", name = "Skunk", kind = "pet", price = 90, meal = 3, looks = {{"Spotted skunk", "crm_skunk_spottedeastern_m_00"}}},
    {id = "otter", name = "Otter", kind = "pet", price = 300, meal = 6, looks = {{"River otter", "crm_otter_riveramericannorth_m_00"}}},
    {id = "squirrel", name = "Squirrel", kind = "pet", price = 50, meal = 2, looks = {{"Grey squirrel", "crm_squirrel_grayeastern_m_00"}}},
    {id = "rat", name = "Rat", kind = "pet", price = 20, meal = 1, looks = {{"Brown rat", "crm_rat_brown_m_00"}}},
    {id = "mouse", name = "Mouse", kind = "pet", price = 10, meal = 1, looks = {{"House mouse", "crm_mouse_house_m_00"}}},
    {id = "armadillo", name = "Armadillo", kind = "pet", price = 110, meal = 3, looks = {{"Nine-banded", "crm_armadillo_ninebanded_m_00"}}},
    {id = "hen", name = "Hen", kind = "yard", bird = true, price = 30, meal = 2, lays = {"eggs", "Eggs"}, looks = {{"Cubalaya", "crb_chicken_cubalaya_f_00"}, {"Leghorn", "crb_chicken_leghorn_f_00"}}},
    {id = "cock", name = "Cock", kind = "yard", bird = true, price = 35, meal = 2, looks = {{"Cubalaya", "crb_chicken_cubalaya_m_00"}, {"Leghorn", "crb_chicken_leghorn_m_00"}}},
    {id = "turkey", name = "Turkey", kind = "yard", bird = true, price = 70, meal = 3, looks = {{"Tom", "crb_turkey_wildflorida_m_00"}, {"Turkey hen", "crb_turkey_wildflorida_f_00"}}},
    {id = "peacock", name = "Peacock", kind = "yard", bird = true, price = 260, meal = 3, looks = {{"Indian peafowl", "crb_peafowl_indian_m_00"}}},
    {id = "duck", name = "Duck", kind = "yard", bird = true, price = 35, meal = 2, looks = {{"Mottled duck", "crb_duck_mottled_m_00"}, {"Pekin duck", "crb_duck_pekinamerican_m_00"}}},
    {id = "goose", name = "Goose", kind = "yard", bird = true, price = 60, meal = 3, looks = {{"Canada goose", "crb_goose_canada_m_00"}}},
    {id = "deer", name = "Deer", kind = "yard", price = 400, meal = 6, looks = {{"Doe", "crm_deer_whitetailed_f_00"}, {"Buck", "crm_deer_whitetailed_m_00"}}},
    {id = "horse", name = "Horse", kind = "yard", price = 2800, meal = 12, looks = {{"Horse", "crm_horse_generic_m_00"}, {"Quarter horse", "crm_horse_quarter_m_00"}}},
    {id = "cow", name = "Cow", kind = "yard", price = 1500, meal = 10, looks = {{"Holstein cow", "crm_cattle_holstein_f_00"}, {"Holstein bull", "crm_cattle_holstein_m_00"}}},
    {id = "goat", name = "Goat", kind = "yard", price = 160, meal = 4, looks = {{"Alpine, female", "crm_goat_alpine_f_00"}, {"Alpine, male", "crm_goat_alpine_m_00"}}},
    {id = "sheep", name = "Sheep", kind = "yard", price = 180, meal = 4, looks = {{"Ewe", "crm_sheep_coastgulf_f_00"}, {"Ram", "crm_sheep_coastgulf_m_00"}}},
    {id = "pig", name = "Pig", kind = "yard", price = 200, meal = 5, looks = {{"Yorkshire pig", "crm_pig_yorkshireamerican_m_00"}}},
    {id = "dodo", name = "Dodo", kind = "yard", bird = true, price = 5000, meal = 5, looks = {{"The first", "crb_dodo_generic_f_00"}, {"The second", "crb_dodo_generic_f_01"}, {"The third", "crb_dodo_generic_f_02"}}},
    {id = "boar", name = "Wild boar", kind = "yard", price = 250, meal = 6, wild = true, looks = {{"The first", "crm_boar_wild_m_00"}, {"The second", "crm_boar_wild_m_01"}}},      -- last: whether it stays peaceful is not known
  }
  G.SPECIES = SPECIES
  local BY = {}
  for _, s in ipairs(SPECIES) do BY[s.id] = s end
  local NAMES = {"Luna", "Milo", "Coco", "Biscuit", "Pepper", "Mango", "Olive", "Ziggy", "Hazel", "Peanut", "Maple", "Rocket", "Clover", "Domino", "Waffles", "Pearl"}
  local TRAITS = {calm = {"Calm", "Rests a lot and hardly minds noise"}, curious = {"Curious", "Comes to see you by itself"}, shy = {"Shy", "Keeps its distance: walk up to it slowly"}}
  local ORDER = {"calm", "curious", "shy"}
  local YARD = {house = true, villa = true, trailer = true, plot = true}
  local live, frightAt, things, offer = {}, -1e9, {}, {}      -- home key .. ":" .. id -> {q, k, a, state, till, goal}; home key -> what stands there; the shelter's animals today
  local dress                                     -- who strokes just now
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log("home: animals: " .. string.format(...)) end
  local function text(t, tone) return {kind = "text", text = t, tone = tone} end
  local function section(t) return {kind = "section", text = t} end
  local function button(t, on, o) o = o or {}; return {kind = "button", text = t, why = o.why, confirm = o.confirm, on = on} end
  local function on() return H.cfg().animals ~= false end

  -- ---------------------------------------------------------------- what is kept
  local function kept(k) local s = A.keep.noted(k); return type(s) == "table" and s or nil end
  local function list(k) local s = kept(k); return s and type(s.pets) == "table" and s.pets or {} end
  G.list = list
  local function save() A.keep.keepWorks() end
  local function byId(k, id) for i, a in ipairs(list(k)) do if a.id == id then return a, i end end end
  local function count(k, kind) local c = 0; for _, a in ipairs(list(k)) do if BY[a.sp] and BY[a.sp].kind == kind then c = c + 1 end end return c end
  local function most(kind) return kind == "yard" and MOST_YARD or math.max(1, math.min(3, math.floor(tonumber(H.cfg().animals_in) or 1))) end
  function G.may(h, kind)                         -- nil: this home can have such animals; else why not
    if kind == "yard" then return not YARD[h.kind] and "Only for a home with a garden, or a plot of land" or h.land and H.let(h) and "It is let out" or nil end
    return h.land and "Pets need a home" or nil
  end
  local function full(h, kind)
    return G.may(h, kind) or count(H.keyOf(h), kind) >= most(kind) and (kind == "yard" and "Six are the most" or "There is no room for another one. The number is in the settings of Homes") or nil
  end
  local function locked()                         -- the menu's own switch; only a clear "off" counts
    if not vh.has("row_state") then return false end
    local ok, yes = vh.row_state("Labs", "Enable experimental library spawning")
    return ok == true and yes == false
  end
  function G.whyNot(h, sp) return not on() and "Animals at my homes is switched off" or locked() and "First switch on SETTINGS > Labs > Enable experimental library spawning. Without it no animal can come" or not S.model(sp.looks[1][2]) and "This menu does not know its model" or full(h, sp.kind) or A.busy() or A.have() < sp.price and "Not enough money" or nil end
  -- a clock that went back (an older save) makes no wait longer and nobody hungry
  local function hunger(a)
    if not a.came then return 0 end               -- nobody has seen it yet: it is fed at the shelter
    local now = S.minute()
    if (tonumber(a.fed) or 0) > now then a.fed = now end
    return now - (tonumber(a.fed) or now)
  end
  local function atVet(a)
    if not a.vet then return false end
    local left = a.vet - S.minute()
    if left <= 0 or left > VET then a.vet = nil; save() return false end
    return true
  end
  local function mood(a) local m = hunger(a); return m < HUNGRY and "full" or m < STARVED and "could eat" or "hungry", m < HUNGRY and "good" or m >= STARVED and "warn" or nil end
  G.mood = mood

  -- ---------------------------------------------------------------- the shelter
  local function waiting(k, sp)                   -- the one that waits there for you: the same as long as you look
    local key = k .. ":" .. sp.id
    offer[key] = offer[key] or {look = 1, name = NAMES[math.random(#NAMES)], trait = ORDER[math.random(#ORDER)]}
    return offer[key]
  end
  local function clean(t) t = tostring(t or ""):gsub("[%c]", ""); return #t > 0 and utf8.len(t) and t:sub(1, (utf8.offset(t, 25) or #t + 1) - 1) or nil end
  function G.take(h, sp)
    local why, k = G.whyNot(h, sp), H.keyOf(h)
    local o = waiting(k, sp)
    why = why or A.pay(sp.price, {kind = "animal", k = k, sp = sp.id, look = o.look, name = o.name, trait = o.trait, text = "From the shelter: " .. sp.name})
    if why then return say("not taken in - " .. why) end
  end
  function A.DONE.animal(d, ok)
    local h, sp = A.byKey(d.k), BY[d.sp]
    if not h or not sp or ok and full(h, sp.kind) then return "back" end
    if not ok then return say("not taken in - the bank did not book the payment") end
    local s = A.keep.of(d.k)
    if type(s.pets) ~= "table" then s.pets = {} end
    local id = 0
    for _, a in ipairs(s.pets) do id = math.max(id, tonumber(a.id) or 0) end
    s.pets[#s.pets + 1] = {id = id + 1, sp = sp.id, look = sp.looks[d.look] and d.look or 1, name = clean(d.name) or sp.name, trait = TRAITS[d.trait] and d.trait or "calm", fed = S.minute(), paid = d.sum}
    offer[d.k .. ":" .. sp.id] = nil
    save()
    say(s.pets[#s.pets].name .. " lives at " .. short(h) .. " now")
    if sp.kind == "yard" and not (s.petsAt and s.petsAt.yard) then say("walk to the place in the yard where they should be, and choose it in the app") end
  end

  -- ---------------------------------------------------------------- their place
  local function centre(h, kind)                  -- nil: not known yet
    local s = kept(H.keyOf(h))
    local at = s and type(s.petsAt) == "table" and s.petsAt[kind]
    if type(at) == "table" and tonumber(at.x) and tonumber(at.y) and tonumber(at.z) then return at end
    return kind == "pet" and H.door(h) or nil
  end
  G.centre = centre
  function G.whyNoPlace(h, kind)
    local ped, p = A.me()
    if not p or S.car(ped) then return "Come on foot" end
    if A.flat(p, h) > (h.land and (h.r or 30) + 60 or 60) then return "Not at this place" end
    if n("ENTITY::IS_ENTITY_IN_WATER", ped) == true then return "Here is water" end
    if (n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", ped, false) or 0) > 3 then return "Not in the air" end
    if kind == "yard" and (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) ~= 0 then return "They belong outside" end
  end
  local function send(key, why)                   -- out of the picture; it is still yours
    local l = live[key]
    live[key] = nil
    if l and l.q then S.claim(l.q.ped, false) S.leave(l.q, why, "now") end
  end
  local function sendAll(why, k) for key, l in pairs(live) do if not k or l.k == k then send(key, why) end end end      -- a field may be emptied on the way
  G.sendAll = sendAll
  function G.place(h, kind)
    local why = G.whyNoPlace(h, kind)
    if why then return say(why:sub(1, 1):lower() .. why:sub(2)) end
    local _, p = A.me()
    local k = H.keyOf(h)
    local s = A.keep.of(k)
    if type(s.petsAt) ~= "table" then s.petsAt = {} end
    s.petsAt[kind] = {x = p.x, y = p.y, z = p.z}
    save()
    sendAll("another place", k)
    say(short(h) .. (kind == "yard" and " - the yard animals live here from now on" or " - your pets live here from now on"))
  end

  -- ---------------------------------------------------------------- what one of them does
  local function still(l) if l.posed then l.posed = nil; S.still(l.q.ped) end end
  local function walk(l, to, pace, state, ms)
    still(l)
    l.state, l.goal, l.till = state, to, vh.ticks() + ms
    n("TASK::TASK_GO_TO_COORD_ANY_MEANS", l.q.ped, {x = to.x, y = to.y, z = to.z}, pace, nil, false, 0, -1.0)
  end
  local function rest(l, ms, state, pose)
    l.state, l.goal, l.till = state or "rest", nil, vh.ticks() + ms
    if pose and S.canPose(pose) then
      if l.posed ~= pose or not S.runs(l.q.ped, pose) then S.pose(l.q.ped, pose); l.posed = pose end
    else still(l) n("TASK::TASK_STAND_STILL", l.q.ped, ms) end
  end
  local function one(t) return t and t[math.random(#t)] or nil end
  local function night() local h = S.hour(); return h >= 22 or h < 6 end
  local function basket(k) local t = things[k]; return t and t.at or nil end
  local function step(l, now, p, onFoot, pace)    -- once a second for each
    local ped, sp, a = l.q.ped, BY[l.a.sp], l.a
    if l.state == "hold" and now < l.till then return end      -- you have your hands on it
    local at, c, r = S.pos(ped), l.centre, ROOM[sp.kind]
    local off, you = S.far(at, c), S.far(at, p)
    if l.state == "flee" then if now < l.till then return end return walk(l, c, 1.0, "back", 25000) end
    if off > r + 40 or math.abs(at.z - c.z) > 25 and off > r then      -- it got away, or flew off: it is back at its place the next time
      if n("ENTITY::IS_ENTITY_ON_SCREEN", ped) == true and you < 60 then return end
      log("%s got %.0f m away, %.1f m higher", a.sp, off, at.z - c.z)
      l.lost(now)
      return
    end
    if l.state == "come" then
      if you <= l.stop then return rest(l, 20000, "by", nil) end
      if now >= l.till or S.far(p, c) > r + 30 then return rest(l, 4000) end
      if now >= l.again then l.again = now + 2000 n("TASK::TASK_GO_TO_COORD_ANY_MEANS", ped, {x = p.x, y = p.y, z = p.z}, 1.5, nil, false, 0, -1.0) end
      return
    end
    if l.state == "back" and off > r * 0.5 and now < l.till then return end
    if off > r + 4 then return walk(l, c, 1.0, "back", 25000) end
    if onFoot and you < 2.6 and l.state == "go" and pace < (a.trait == "shy" and 1.6 or 3.5) then return rest(l, 5000) end      -- it lets you come close
    if night() then
      local bed = sp.kind == "pet" and basket(l.k) or c
      if off > r then bed = c end
      if l.state == "sleep" and now < l.till then return end
      if l.state ~= "sleep" and S.far(at, bed) > 3 and not l.tired then l.tired = true return walk(l, bed, 1.0, "go", 15000) end
      if l.state == "go" and now < l.till and S.far(at, bed) > 1.2 then return end
      return rest(l, 21000, "sleep", sp.night)
    end
    l.tired = nil
    if l.state == "go" and l.goal and S.far(at, l.goal) < 1.2 then return rest(l, math.random(8, a.trait == "calm" and 40 or 20) * 1000, "rest", one(sp.rest)) end
    if now < l.till then return end
    if a.trait == "curious" and onFoot and you < 15 and you > 3 and math.random(100) <= 30 then l.stop, l.again = 1.6, 0 l.state, l.till = "come", now + 15000 still(l) return end
    if math.random(100) <= (a.trait == "calm" and 60 or 35) then return rest(l, math.random(8, 25) * 1000, "rest", one(sp.rest)) end
    local way, far = math.random() * 2 * math.pi, math.sqrt(math.random()) * r
    walk(l, {x = c.x + math.cos(way) * far, y = c.y + math.sin(way) * far, z = c.z}, 1.0, "go", 15000)
  end

  -- ---------------------------------------------------------------- you and them
  local function here(l) return l and l.q and not l.q.over and S.alive(l.q.ped) end
  local function letGo() local d = dress; dress = nil; if d and S.alive(d) then S.still(d) end end
  function G.stroke(l)
    local me = S.me()
    if not me or S.car(me) or not here(l) then return end
    local a, now = l.a, vh.ticks()
    rest(l, 5000, "hold")
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", l.q.ped, me, 1500, 0.0, 0.0, 0.0)
    if not dress and S.canPose("inspect") then dress = me S.pose(me, "inspect") vh.after(3500, function() if dress == me then letGo() end end) end
    if now - (l.stroked or -1e9) >= 60000 then l.stroked = now vh.emit("calm", {by = 0.1}) end      -- once a minute, as with the cat
    say(a.name .. (a.trait == "shy" and " holds still for a moment" or " likes that"))
  end
  local function meal(what, sum)
    local ok, why = vh.cash_take(sum)
    if not ok then say("no food - " .. tostring(why)) return false end
    vh.emit("expense", {from = "home", what = what, sum = sum})
    return true
  end
  function G.feed(k, a)
    local sp, l = BY[a.sp], live[k .. ":" .. a.id]
    if hunger(a) < 240 then return say(a.name .. " is not hungry") end
    if not meal("animal food", sp.meal) then return end
    a.fed = S.minute()
    save()
    if here(l) then rest(l, 8000, "hold", sp.eats) end
    say(a.name .. " eats, $" .. sp.meal)
  end
  local function bill(k) local sum, c = 0, 0; for _, a in ipairs(list(k)) do if BY[a.sp] and not atVet(a) and hunger(a) >= 240 then sum, c = sum + BY[a.sp].meal, c + 1 end end return sum, c end
  function G.feedAll(k)
    local sum = bill(k)
    if sum < 1 then return say("nobody is hungry") end
    if not meal("animal food", sum) then return end
    for _, a in ipairs(list(k)) do if not a.vet then a.fed = S.minute() end end
    save()
    for _, l in pairs(live) do if l.k == k and here(l) then rest(l, 8000, "hold", BY[l.a.sp].eats) end end
    say("all of them eat, $" .. sum)
  end
  function G.give(k, a)
    local _, i = byId(k, a.id)
    if not i then return end
    send(k .. ":" .. a.id, "given away")
    table.remove(list(k), i)
    save()
    say(a.name .. " has a new home")
  end
  function G.call()                               -- those around you come, as they are
    local me, c = S.me(), 0
    if not me or S.car(me) then return say("get out first, then call them") end
    local p, now = S.pos(me), vh.ticks()
    for _, l in pairs(live) do
      if here(l) and l.state ~= "flee" and l.state ~= "hold" and S.far(p, l.centre) <= ROOM[BY[l.a.sp].kind] + 25 then
        c = c + 1
        still(l)
        l.state, l.till, l.again, l.stop = "come", now + 20000, 0, l.a.trait == "shy" and 3.5 or l.a.trait == "calm" and 2.0 or 1.5
      end
    end
    say(c == 0 and "none of your animals is near" or c == 1 and "it heard you" or "they heard you")
  end
  local function facts(a)
    local sp, m, tone = BY[a.sp], mood(a)
    return {{"Kind", sp.looks[a.look] and sp.looks[a.look][1] ~= sp.name and sp.name .. ", " .. sp.looks[a.look][1] or sp.name}, {"Nature", TRAITS[a.trait][1], sub = TRAITS[a.trait][2]}, {"Hunger", m, tone = tone}}
  end
  function G.meet(l)                              -- the key beside one of them
    if not here(l) or l.state == "flee" then return end
    local a, k = l.a, l.k
    rest(l, 30000, "hold")
    H.W.decide{title = a.name, text = TRAITS[a.trait][2], confirm = "Do it", cancel = "Leave it alone", seconds = 30, window = {icon = "heart", facts = facts(a), says = false, sure = {give = "Give " .. a.name .. " to somebody else? It does not come back."}}, options = {
      {id = "stroke", text = "Stroke it"}, {id = "feed", text = "Feed it", right = "$" .. BY[a.sp].meal, why = hunger(a) < 240 and "It is not hungry" or nil}, {id = "give", text = "Give it away"}},
      on_answer = function(id)
        if l.state == "hold" then l.till = 0 end
        if not here(l) or not byId(k, a.id) then return end
        if id == "stroke" then G.stroke(l) elseif id == "feed" then G.feed(k, a) elseif id == "give" then G.give(k, a) end
      end}
  end

  -- ---------------------------------------------------------------- they come and go with you
  local nextAt = 0
  local triedAt = {}                              -- key -> when it last could not be made, in this game
  local function missed(k, a, key, why)           -- the game made none, although it may
    if a.came or locked() then return end
    local now, day = vh.ticks(), S.day()
    local m = type(a.miss) == "table" and a.miss or {days = 0, ms = 0}
    local gap = now - (triedAt[key] or -1e9)
    a.miss, triedAt[key] = m, now
    if gap <= 90000 then m.ms = (tonumber(m.ms) or 0) + gap end      -- longer: you were away in between
    if m.day ~= day then m.day, m.days = day, (tonumber(m.days) or 0) + 1 end
    if m.days < DAYS and m.ms < PATIENCE then return save() end
    local _, i = byId(k, a.id)
    if not i then return end
    local sum = tonumber(a.paid) or BY[a.sp].price
    table.remove(list(k), i)
    live[key], triedAt[key] = nil, nil
    save()
    log("%s never came (%s), %d days, %d s: $%d back", a.sp, tostring(why), m.days, m.ms // 1000, sum)
    say(a.name .. " could not come and is back at the shelter. You get all of your money back")
    A.owe(sum, "Money back: " .. a.name)
  end
  local function bring(h, k, a, c)
    local sp, key = BY[a.sp], k .. ":" .. a.id
    local l = {k = k, a = a, centre = c, state = "rest", till = vh.ticks() + 4000}
    live[key] = l
    function l.lost(now) send(key, "it got away") l.wait = now + 60000 live[key] = l l.q = nil end
    local i = select(2, byId(k, a.id)) or 1
    vh.after(0, function()                        -- the game stands still for a moment
      if live[key] ~= l then return end
      local way = i * 2.4
      local q, why = S.person{model = {sp.looks[a.look] and sp.looks[a.look][2] or sp.looks[1][2], sp.looks[1][2]}, at = {x = c.x + math.cos(way) * 1.5, y = c.y + math.sin(way) * 1.5, z = c.z}, heading = way % (2 * math.pi), guest = true, name = a.name,
        far = (tonumber(H.cfg().animals_far) or 60) + 80, text = a.name, on_use = function() G.meet(l) end, gone = function(how, who)
          if live[key] ~= l then return end
          live[key] = nil
          if how == "the game was loaded" and S.there(who.ped) then      -- a death or another character: the world went on, and beside this one the next would stand
            pcall(vh.take_back, who.ped) vh.delete(who.ped)
          elseif how == "dead" then
            a.vet = S.minute() + VET
            save()
            log("%s died, it is at the vet's", a.sp)
            say(a.name .. " is at the vet's and comes back tomorrow")
          end
        end}
      if not q then l.wait = vh.ticks() + 60000 log("%s could not come: %s", a.sp, tostring(why)) return missed(k, a, key, why) end
      if live[key] ~= l then return S.leave(q, "not wanted any more", "now") end      -- it was given away meanwhile
      l.q = q
      triedAt[key] = nil
      if not a.came or a.miss then a.came, a.miss, a.fed = true, nil, a.came and a.fed or S.minute() save() end
      S.claim(q.ped)                              -- no other mod takes it for a wild one
      local me = S.me()
      local group = me and n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", me)
      if group then n("PED::SET_PED_RELATIONSHIP_GROUP_HASH", q.ped, group) end
      n("ENTITY::SET_ENTITY_INVINCIBLE", q.ped, true)      -- nobody hunts it, and nobody runs it over
      log("%s is there", a.sp)
    end)
  end
  function G.tick(now)
    local me = S.me()
    local p = me and S.pos(me)
    if not p or not on() or S.engaged() == "custody" then if next(live) then sendAll("switched off") end return end
    local far, wants, c = tonumber(H.cfg().animals_far) or 60, {}, 0
    for _, h in ipairs(H.all()) do
      local k = H.keyOf(h)
      for _, a in ipairs(list(k)) do
        local sp = BY[a.sp]
        local at = sp and not G.may(h, sp.kind) and centre(h, sp.kind)
        if at and not atVet(a) then
          local key = k .. ":" .. a.id
          local d = math.abs(p.z - at.z) > 20 and 1e9 or S.far(p, at)
          if d <= far + (live[key] and 25 or 0) then wants[key] = {h, k, a, at} end
        end
      end
    end
    for key, l in pairs(live) do if not wants[key] or wants[key][3] ~= l.a then send(key, "you are far away") else c = c + 1 end end
    local car = S.car(me)
    local pace = n("ENTITY::GET_ENTITY_SPEED", car or me) or 0
    for _, l in pairs(live) do if here(l) then step(l, now, p, not car, pace) end end
    if now < nextAt or c >= MOST_AT_ONCE or not S.free() or H.busy() or pace > 14 or n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", me) == false then return end
    for key, w in pairs(wants) do
      local l = live[key]
      if not l or l.wait and now >= l.wait then nextAt = now + 1500 return bring(table.unpack(w)) end      -- one at a time
    end
  end
  function G.postpone() if next(live) then sendAll("a mission began") end letGo() end
  function G.again()                              -- a load, a moment later: whoever came since then stays, or it would stand there twice
    for key, l in pairs(live) do if not here(l) then send(key, "a load") end end
    dress = nil
  end
  function G.lost(k)                              -- the home is sold
    sendAll("the home is sold", k)
    local c = #list(k)
    if c > 0 then say(c == 1 and "the shelter has found a new place for your animal" or "the shelter has found new places for your animals") end
  end
  local function flee(from)
    local now = vh.ticks()
    if now - frightAt < 8000 then return end
    frightAt = now
    local c = 0
    for _, l in pairs(live) do
      if here(l) and l.a.trait ~= "calm" or here(l) and S.far(S.pos(l.q.ped), from) < 20 then
        local at = S.pos(l.q.ped)
        local d = S.far(at, from)
        local x, y = 1, 0
        if d > 0.5 then x, y = (at.x - from.x) / d, (at.y - from.y) / d end
        walk(l, {x = at.x + x * 12, y = at.y + y * 12, z = at.z}, 3.0, "flee", l.a.trait == "shy" and 20000 or 9000)
        c = c + 1
      end
    end
    if c > 0 then log("%d ran from shots", c) end
  end
  vh.every(250, function()                        -- a shot is over in a moment
    if not next(live) then return end
    local me = S.me()
    local p = me and S.pos(me)
    if not p then return end
    local shot = n("PED::IS_PED_SHOOTING", me) == true
    for _, l in pairs(live) do
      if here(l) then
        if shot and S.far(p, l.centre) < 60 then return flee(p) end
        if n("MISC::HAS_BULLET_IMPACTED_IN_AREA", l.centre, ROOM[BY[l.a.sp].kind], true, true) == true then return flee(l.centre) end
      end
    end
  end)
  vh.on("home_things", function(_, v)             -- the furniture of Homes: does a bowl or a basket stand there
    if type(v) ~= "table" or type(v.home) ~= "string" then return end
    local t = v.pets
    local first = type(t) == "table" and (t.x and t or t[1]) or nil
    local yes = t == true or type(t) == "number" and t > 0 or type(t) == "table" and next(t) ~= nil
    things[v.home] = yes and {at = type(first) == "table" and tonumber(first.x) and tonumber(first.y) and tonumber(first.z) and {x = first.x, y = first.y, z = first.z} or nil} or nil
  end)

  -- ---------------------------------------------------------------- the yard, at noon
  function G.noon()
    if not on() or H.cfg().animals_yard ~= true then return end
    local got, c = {}, 0
    for _, h in ipairs(H.all()) do
      local k = H.keyOf(h)
      local s = kept(k)
      if s and s.petsDay ~= S.day() and not G.may(h, "yard") then
        for _, a in ipairs(list(k)) do
          local lays = BY[a.sp] and BY[a.sp].lays
          if lays and a.came and not atVet(a) and hunger(a) < STARVED then
            got[lays[1]] = got[lays[1]] or {id = lays[1], name = lays[2], n = 0}
            got[lays[1]].n = got[lays[1]].n + 1
            s.petsDay, c = S.day(), c + 1
          end
        end
      end
    end
    if c == 0 then return end
    save()
    local all = {}
    for _, g in pairs(got) do all[#all + 1] = g end
    log("the yard brought %d", c)
    vh.emit("groceries", {from = "home", where = "home", list = all})
  end

  -- ---------------------------------------------------------------- the app
  function G.line(k) local c = #list(k); return c == 0 and "none" or tostring(c) end
  function G.row(page, k, h) if on() and (not G.may(h, "pet") or not G.may(h, "yard") or #list(k) > 0) then add(page, {text = "Animals", sub = "Pets, and more with a garden. In testing", right = G.line(k), tone = #list(k) == 0 and "quiet" or nil, open = "animals:" .. k}) end end
  local function where(k, a)
    local l, sp = live[k .. ":" .. a.id], BY[a.sp]
    if atVet(a) then return "At the vet's, back tomorrow" end
    if l and l.wait then return locked() and "Experimental spawning is off" or "Could not come just now" end
    if here(l) then return ({sleep = "Is resting for the night", flee = "Was frightened", come = "Is coming to you", by = "Is with you"})[l.state] or "Is there" end
    return not centre(A.byKey(k), sp.kind) and "Has no place yet" or "Is at home"
  end
  local function home(k, h)
    local page = {title = "Animals", {kind = "head", text = short(h), right = G.line(k), sub = "Dog and cat: as in Pet dog. Others: in testing"}}
    if not on() then return add(page, text("Animals at my homes is switched off in the settings of Homes.", "warn")) end
    for _, kind in ipairs({"pet", "yard"}) do
      if not G.may(h, kind) then
        add(page, section(kind == "pet" and "Pets" or "In the yard"))
        local c = 0
        for _, a in ipairs(list(k)) do
          local sp = BY[a.sp]
          if sp and sp.kind == kind then
            local m, tone = mood(a)
            c = c + 1
            add(page, {text = a.name, sub = sp.name .. " · " .. where(k, a), right = m, tone = tone, open = "animal:" .. a.id .. ":" .. k})
          end
        end
        if c == 0 then add(page, text(kind == "pet" and "Nobody yet." or "The yard is empty.")) end
        local at = kept(k) and type(kept(k).petsAt) == "table" and kept(k).petsAt[kind]
        add(page, {text = "Room for", right = c .. " of " .. most(kind), tone = "quiet"}, {text = "Visit the shelter", sub = full(h, kind), open = "shelter:" .. kind .. ":" .. k},
          {text = "Their place", sub = at and "Where you chose it" or kind == "pet" and "At the door" or "Not chosen yet: they come once you have", tone = not at and kind == "yard" and "warn" or "quiet"},
          button("Their place is here", function() G.place(h, kind) end, {why = G.whyNoPlace(h, kind)}))
      end
    end
    local sum, c = bill(k)
    local _, p = A.me()
    if #list(k) > 0 then
      add(page, section("All of them"), button(sum > 0 and "Feed them (" .. money(sum) .. ")" or "Feed them", function() G.feedAll(k) end, {why = c == 0 and "Nobody is hungry" or (not p or A.flat(p, h) > 80) and "Not at this place" or nil}), button("Call them", G.call),
        text("Hungry animals stay, and nothing happens to them. Hens lay only when they were fed."))
    end
    if things[k] then add(page, {text = "Bowl and basket", right = "there", tone = "good"}) end
    return add(page, text("They walk about while you are near. A dog that goes with you is the mod Pet dog."))
  end
  local function shelter(k, h, kind)
    local page = {title = "The shelter", {kind = "head", text = short(h), right = count(k, kind) .. " of " .. most(kind), sub = kind == "pet" and "Pets" or "For the yard"}}
    for _, sp in ipairs(SPECIES) do if sp.kind == kind then add(page, {text = sp.name, sub = PROVEN[sp.id] and "Food " .. money(sp.meal) or "Food " .. money(sp.meal) .. ". In testing", right = money(sp.price), open = "adopt:" .. sp.id .. ":" .. k}) end end
    return page
  end
  local function nameRow(a, done)                 -- written in the phone, or in the game's own field
    local function set(t) t = clean(t); if t then a.name = t; if done then done() end end end
    if vh.has("phone_call") then return {kind = "input", text = "Name", value = a.name, max = 24, on = set} end
    return {text = "Name", right = a.name, on = function() vh.ask_text("Name", a.name, set) end}
  end
  local function adopt(k, h, sp)
    local o, looks = waiting(k, sp), {}
    for i, l in ipairs(sp.looks) do looks[i] = l[1] end
    local page = {title = sp.name, {kind = "head", text = sp.name, right = money(sp.price), sub = "For " .. short(h)}}
    if #looks > 1 then add(page, A.step("Look", looks, o.look, function(v) o.look = v end)) end
    add(page, nameRow(o), {text = "Nature", sub = TRAITS[o.trait][2], right = TRAITS[o.trait][1]}, {text = "Food", sub = "Once a day is enough", right = money(sp.meal)})
    if sp.lays then add(page, {text = "Brings", sub = "At noon, when the yard is switched on in the settings", right = "one egg a day"}) end
    if not PROVEN[sp.id] then add(page, text(sp.bird and "In testing: nobody knows yet whether it stays or flies off. If it leaves, it is back a little later." or sp.wild and "In testing: it is told to be peaceful. Nobody knows yet whether it stays so." or "In testing: how it walks at a home has not been watched yet.", "warn")) end
    return add(page, button("Take it in", function() G.take(h, sp) end, {why = G.whyNot(h, sp), confirm = "Take " .. o.name .. " in for " .. money(sp.price) .. "?"}))
  end
  local function single(k, h, a)
    local page = {title = a.name, {kind = "head", text = a.name, sub = where(k, a), right = BY[a.sp].name}}
    for _, f in ipairs(facts(a)) do add(page, {text = f[1], right = f[2], sub = f.sub, tone = f.tone}) end
    local _, p = A.me()
    local away = (not p or A.flat(p, h) > 80) and "Not at this place" or atVet(a) and "It is at the vet's" or nil
    return add(page, nameRow(a, save), button("Feed it (" .. money(BY[a.sp].meal) .. ")", function() G.feed(k, a) end, {why = away or hunger(a) < 240 and "It is not hungry" or nil}),
      button("Give it away", function() G.give(k, a) end, {confirm = "Give " .. a.name .. " to somebody else? It does not come back."}))
  end
  function G.page(path)                           -- nil: not one of ours
    local kind, rest = path:match("^(%a+):(.+)$")
    if kind == "animals" then local h = A.byKey(rest) return h and home(rest, h) or {title = "Animals", text("This home is not yours any more.")} end
    if kind ~= "animal" and kind ~= "shelter" and kind ~= "adopt" then return end
    local what, k = rest:match("^(%w+):(.+)$")
    local h = k and A.byKey(k)
    if not h then return {title = "Animals", text("This home is not yours any more.")} end
    if kind == "shelter" and ROOM[what] then return shelter(k, h, what) end
    if kind == "adopt" and BY[what] then return adopt(k, h, BY[what]) end
    local a = kind == "animal" and byId(k, tonumber(what))
    return a and BY[a.sp] and single(k, h, a) or {title = "Animals", text("It does not live here any more.")}
  end
  function G.status()
    local c, there = 0, 0
    for _, h in ipairs(H.all()) do c = c + #list(H.keyOf(h)) end
    for _, l in pairs(live) do if here(l) then there = there + 1 end end
    return c == 0 and "none" or c .. ", " .. there .. " near you"
  end
  function G.live() return live end
  vh.on_stop(function() sendAll("stopped") letGo() end)
  return G
end
