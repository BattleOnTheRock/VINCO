-- Test of Shops and counters (docs/mod-tests.md). Every counter is walked through as a player would: open it, look at the page, choose, pay,
-- and the money before and after. Where the menu has screens (vh.screen), the real one opens and a picture is taken of each; without them
-- the test stands in. Places are made up around the player, nobody is spawned but the hire car's case, and there a stand-in is used.
local H = T.need("H")
local S, my, cfg = H.S, H.my, H.cfg
local host = T.need("_ENV").vh
local real = host.has("screen_open") == true
local G = {keys = {}, n = 0, shut = 0, fresh = 0}
local at = S.pos(S.me())

local function screens()                          -- a stand-in for the engine's screens, as the contract has them
  if real then return end
  local has = host.has
  T.fakeVh("has", function(name) if name:sub(1, 6) == "screen" then return true end return has(name) end)
  T.fakeVh("screen", function(spec) G.n = G.n + 1 G.keys[G.n] = spec return G.n end)
  T.fakeVh("screen_open", function(key, path) if G.no then return false, G.no end G.open, G.path = key, path G.keys[key].view(path) return true end)
  T.fakeVh("screen_close", function(key) if G.open == key then G.open = nil G.shut = G.shut + 1 G.keys[key].on_close("closed") end end)
  T.fakeVh("screen_refresh", function() G.fresh = G.fresh + 1 end)
end
local function place(kind, name, off, open) return {kind = kind, what = kind, name = name or kind == "shop" and "Test Market" or ("Test " .. kind), x = at.x + (off or 0), y = at.y, ground = at.z, open = open} end
local function around(list) T.emit("place_found", {["for"] = "shops", list = list}) T.wait(50) end
local function till(kind, name)                   -- you stand at a counter we know, or at none
  local spot = H.real.spot
  if not G.spot then G.spot = spot T.later(function() H.real.spot, G.spot = G.spot, nil end) end
  H.real.spot = function() if kind then local s = {x = at.x, y = at.y, z = at.z, place = H.place(kind, name, at.x, at.y, at.z)} return {use = kind, name = name, spots = {s}}, s, {} end end
end
local atCounter = H.atCounter
local function start(hour)
  screens()
  G.staff = true H.atCounter = function() return G.staff end      -- somebody stands behind the till; "at the counter only" asks the real one
  T.later(function() H.atCounter = atCounter end)
  T.keep(cfg) T.keep(my)
  for k in pairs(my) do if k ~= "known" and k ~= "seen" then my[k] = nil end end
  my.shops, my.gadgets, my.owed, my.book, my.pledges, my.hold, my.plug, my.known, my.seen, my.cardAt, my.no, my.cans = {}, {}, {}, {}, {}, {}, {}, {}, {}, 1, 0, 0
  cfg.soldout, cfg.specials, cfg.price, cfg.beside = false, false, 2, true
  T.fakeVh("mission", function() return false end)
  T.fakeVh("street", function() return nil, nil, "Nowhere", "Nowhere" end)      -- no dear part of town
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return G.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)      -- the hour stands still: minutes going from 59 to 0 would run backwards
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return G.stars or 0 end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return G.speed or 0 end)
  G.hour, G.stars, G.speed, G.no = hour or 12, nil, nil, nil
  H.over, H.leftAt, H.leftOver, H.stuck = {}, nil, nil, nil
  T.purse(1000, 5000)
  T.later(function() if real and H.visit then T.shot("after-" .. H.visit.k.id) end T.value("money at the end", select(1, T.purse()) .. " and " .. select(2, T.purse())) H.leave() H.over = {} around({}) end)
  T.mark()
end
local function item(p, text) for _, i in ipairs(p) do if type(i) == "table" and i.kind ~= "text" and i.text and i.text:sub(1, #text) == text then return i end end end
local KINDS = {row = 70, head = 70, section = 70, text = 600, button = 70, step = 70, bar = 70, chart = 70, card = 70}
local function fits(p, path)                      -- what the menu refuses or cuts off
  local function cut(what, v, most) if v ~= nil and type(v) ~= "number" and #tostring(v) > most then error("page \"" .. path .. "\": " .. what .. " is longer than " .. most .. ": " .. tostring(v), 0) end end
  cut("the title", p.title, 40)
  if #p > 80 or #(p.groups or {}) > 24 then error("page \"" .. path .. "\": " .. #p .. " items", 0) end
  for _, g in ipairs(p.groups or {}) do cut("a group", g.text, 40) end
  for _, l in ipairs(p.basket and p.basket.lines or {}) do cut("a line", l.text, 60) cut("a line", l.sub, 40) end
  if p.person then cut("the name", p.person.name, 40) cut("what they say", p.person.says, 300) end
  for _, i in ipairs(p) do
    if type(i) == "table" then
      local most = KINDS[i.kind or "row"]
      if not most then error("page \"" .. path .. "\": there is no kind " .. tostring(i.kind), 0) end
      cut("a text", i.text, most) cut("a sub", i.sub, 90) cut("a right", i.right, 40) cut("a why", i.why, 90) cut("a lock", i.lock, 90) cut("a tag", i.tag, 20)
    end
  end
  return p
end
local function look(path)                         -- with the real screens the menu reads the page as well and refuses what it does not know
  H.view(path) T.wait(60)
  if real and T.screen and H.visit then T.screen(H.visit.screen, path) end
  return fits(H.view(path), path)
end      -- what other parts say comes a moment later
local function press(path, text)                  -- a button of the page as it is now
  local p = look(path)
  local i = item(p, text)
  if not i then local all = {} for _, x in ipairs(p) do all[#all + 1] = tostring(type(x) == "table" and x.text or x) end error("no \"" .. text .. "\" on the page \"" .. path .. "\": " .. table.concat(all, "; "), 2) end
  if i.why or i.lock then error("\"" .. text .. "\" is grey: " .. tostring(i.why or i.lock), 2) end
  i.on()
  T.wait(50)
end
local function open(kind, name, path)
  local s = H.BY[kind].room and H.place(kind, name or "Test " .. kind, at.x, at.y, at.z) or nil      -- these are no places of Map markers: rooms.lua opens them
  around({place(H.BY[kind].kinds[1] or "food", name)})
  for _, q in ipairs(H.places()) do if q.kind == kind then s = q end end
  local ok, why = H.enter(H.BY[kind], s, nil, path)
  T.wait(100)
  if real then T.shot(kind) end
  T.value("money at the start of " .. kind, select(1, T.purse()) .. " and " .. select(2, T.purse()))
  return ok, why, s
end
local function says() return H.visit and H.visit.says or "" end

T.case("without screens nothing opens", function()
  start()
  if real then return T.skip("the menu has screens", "this case is about one without") end
  T.fakeVh("has", function(name) return name:sub(1, 6) ~= "screen" and name ~= "nothing" end)
  local ok, why = open("market")
  T.ok("it says why", ok == false and why:find("no screens", 1, true) ~= nil and H.visit == nil, tostring(why))
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("the game's own menu stays, too", H.visit == nil)
  T.wait(1500)
  T.ok("and no prompt promises it", T.panel() == nil)
end)

T.case("a clothes shop of the game that is not on the map", function()
  start()
  around({place("bar", "Dunk's Bar", 25)})
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("a bar 25 m away is another house: the game's menu stays", H.visit == nil)
  T.emit("game_screen", {name = "shop_menu", open = false})
  around({place("bar", "Dunk's Bar", 6)})
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("and so is one next door, 6 m away", H.visit == nil)
  T.emit("game_screen", {name = "shop_menu", open = false})
  till("bar", "Dunk's Bar")
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("at its own counter it is taken for it", H.visit ~= nil and H.visit.k.id == "bar")
  T.emit("game_screen", {name = "shop_menu", open = false}) T.emit("game_screen", {name = "pause_menu", open = true}) T.wait(100)
  T.ok("Esc brought the pause menu: ours goes", H.visit == nil)
  T.emit("game_screen", {name = "pause_menu", open = false}) T.wait(1400)
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("the game's shop is there again: ours does not come back over it", H.visit == nil)
  T.emit("game_screen", {name = "shop_menu", open = false}) H.stuck.at = vh.ticks() - 121000
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("later it is tried once more", H.visit ~= nil)
end)

T.case("which shop is it", function()
  start()
  for _, q in ipairs({{"gun", "Gun case"}, {"pawn", "Pawnbroker"}, {"electronics", "Gadgets"}, {"pharmacy", "Pharmacy"}}) do
    around({place(q[1], q[2], 2)}) till(q[1], q[2])
    T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
    T.ok(q[2] .. ": no food and no drink, so the game's page stays", H.visit == nil, H.visit and H.visit.k.id)
    T.emit("game_screen", {name = "shop_menu", open = false}) T.wait(50)
  end
  around({place("clothes", "Tailor", 3), place("gun", "Gun case", 5)}) till("market", "Corner shop")
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("the counter you stand at decides", H.visit ~= nil and H.visit.k.id == "market" and H.visit.place.name == "Corner shop" and H.visit.over == "shop_menu", H.visit and H.visit.k.id or "nothing open")
  local p = H.view("")
  T.ok("somebody stands there and says hello", type(p.person) == "table" and #p.person.name > 1 and #p.person.says > 3, p.person and p.person.name .. ": " .. p.person.says)
  press("kind", "Bar")
  T.ok("this is not right: it is a bar, on the same screen", H.visit and H.visit.k.id == "bar", H.visit and H.visit.k.id)
  T.emit("game_screen", {name = "shop_menu", open = false}) T.wait(100)
  T.ok("the game closes its menu: ours goes", H.visit == nil)
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("next time it knows", H.visit and H.visit.k.id == "bar" and #my.known == 1, H.visit and H.visit.k.id)
  press("kind", "None of these")
  T.emit("game_screen", {name = "shop_menu", open = false}) T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("none of these: the game's menu stays from now on", H.visit == nil)
  T.press("Forget all I said about places") H.over = {}
  around({place("clothes", "Tailor", 5), place("shop", "Corner shop", 20)}) till(nil)
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("a tailor is nearest: the game's menu stays", H.visit == nil)
  T.ok("the page names the nearest counter and how far it is", T.says("The nearest counter"):find("Corner shop.*%d") ~= nil, T.says("The nearest counter"))
  till("market", "Corner shop") T.toggle("Supermarket", false)
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("switched off: the game's menu", H.visit == nil)
  T.toggle("Supermarket", true) T.fakeVh("mission", function() return true end)
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("in a mission: the game's menu", H.visit == nil)
  T.fakeVh("mission", function() return false end) G.stars = 2
  T.emit("game_screen", {name = "shop_menu", open = true}) T.wait(100)
  T.ok("with the police after you: nobody serves you", H.visit == nil)
end)

T.case("the prompt where you stand", function()
  start()
  T.toggle("Opening hours", true)
  around({place("hotel", "Test Inn", 3)}) T.wait(2000)
  local q = T.panel()
  T.ok("standing still: a prompt", q ~= nil and q.kind == "prompt" and q.text:find("desk", 1, true) ~= nil, q and q.text)
  G.speed = 3 T.wait(1000)
  T.ok("walking on: it goes", T.panel() == nil)
  G.speed = 0 T.wait(1800) T.answer("use") T.wait(100)
  T.ok("used: the desk", H.visit and H.visit.k.id == "hotel")
  H.leave() around({place("hotel", "Test Inn", 3, false)}) T.wait(3500)
  T.ok("closed at this hour: no prompt", T.panel() == nil)
  around({place("bank", "Test Bank", 3)}) T.wait(1500)
  T.ok("open: there it is", T.panel() ~= nil)
  T.toggle("A prompt where you stand", false) T.wait(700)
  T.ok("switched off: none", T.panel() == nil)
  T.toggle("A prompt where you stand", true) my.seen.food = true around({place("food", "Test Diner", 3)}) T.wait(1500)
  T.ok("where the game opens its own menu, no prompt is needed", T.panel() == nil)
end)

T.case("at the counter only", function()
  start()
  around({place("shop", "Petrol station", 8)}) G.staff = false T.wait(900)
  T.ok("on the grounds: no prompt", T.panel() == nil)
  G.staff = true T.wait(900)
  T.ok("at the till: there it is", T.panel() ~= nil)
  G.staff = false T.wait(900)
  T.ok("and away from it: gone", T.panel() == nil)
  if not T.rehearsal then return end
  local who = {}
  T.fakeVh("nearby_people", function() return {who} end) T.fakeVh("model_key", function() return 5 end)
  local name, room = "s_m_m_cashier_01", 0
  T.fakeVh("model_name", function() return name end) T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return room end)
  local alive, car, pos = S.alive, S.car, S.pos
  S.alive, S.car, S.pos = function() return true end, function() return false end, function(e) return e == who and {x = at.x + (G.far or 2), y = at.y, z = at.z} or pos(e) end
  local staff = atCounter(at, S.me())
  name = "a_m_y_beach_01" local guest = atCounter(at, S.me())
  name = "s_m_m_cashier_01" G.far = 6 local away = atCounter(at, S.me())
  S.alive, S.car, S.pos, G.far = alive, car, pos, nil
  T.ok("somebody at work within reach counts, a customer does not, and not from six metres", staff and not guest and not away)
end)

T.case("receptions of the game: only with somebody at the desk, in their hours", function()
  start()
  around({})
  local D, who, spot, room = H.real, {}, nil, H.rooms.KIND
  T.ok("five of them, each a kind of office with hours", #D.LIST == 5)
  for _, d in ipairs(D.LIST) do T.ok(d.name .. ": a kind with a name for the map", H.BY[d.use] ~= nil and room[d.use].open ~= nil and #d.name <= 40) end
  if not T.rehearsal then return end
  T.fakeVh("nearby_people", function() return spot and {who} or {} end)
  local alive, pos = S.alive, S.pos
  T.later(function() S.alive, S.pos = alive, pos end)
  S.alive = function(e) return e == who or alive(e) end
  local d = D.LIST[1]
  local you = {x = d.x + 3, y = d.y, z = d.z}
  S.pos = function(e) return e == who and spot or e == S.me() and you or pos(e) end
  cfg.rooms, cfg.hours = true, true
  T.ok("nobody there: no counter", D.at(you) == nil)
  spot = {x = d.x + 0.5, y = d.y, z = d.z}
  T.ok("somebody there: it serves you", D.at(you) == d)
  T.wait(1500) T.ok("and the prompt comes", T.panel() ~= nil)
  local ok = H.enter(H.BY[d.use], d.place)
  T.ok("the page of a city office opens", ok == true and H.visit ~= nil and H.visit.k.id == "town") H.leave()
  spot = {x = d.x + 4, y = d.y, z = d.z} T.ok("a guest in the hall is nobody at the desk", D.at(you) == nil)
  spot = {x = d.x, y = d.y, z = d.z}
  T.ok("too far, or a floor above", D.at({x = d.x + 6, y = d.y, z = d.z}) == nil and D.at({x = d.x + 3, y = d.y, z = d.z + 4}) == nil)
  G.hour = 22 T.ok("closed at night", D.at(you) == nil) G.hour = 12
  cfg.rooms = false T.ok("switched off with the rooms", D.at(you) == nil)
end)

local function indoors(what)                      -- the way into rooms of the game, for tests in the game: puts(p, h) or nil
  if T.rehearsal then return T.skip(what, "only in the game") end
  start()
  local n, me = host.native, S.me()
  if n("PED::IS_PED_ON_FOOT", me) ~= true then return T.skip(what, "you are not on foot") end
  local source = vh.read_file("parts/city-services/inside.lua")      -- the test's own vh: a part's reads its own folder only
  if not source then return T.skip(what, "the helper is not there") end
  local I = load(source, "=inside")()(host, {n = n, log = function(t) T.log("reception", t) end})
  local back, turn = n("ENTITY::GET_ENTITY_COORDS", me, true), n("ENTITY::GET_ENTITY_HEADING", me)
  n("PLAYER::SET_EVERYONE_IGNORE_PLAYER", me, true)      -- guards shot at whoever was put behind a desk, and in a fight nothing of ours opens (23:44 on 2026-12-30)
  T.later(function() n("PLAYER::SET_EVERYONE_IGNORE_PLAYER", me, false) I.leave(me, {x = back.x, y = back.y, z = back.z - 1.0, h = turn}, function(ms) host.wait(ms) return true end) n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end)
  return function(p, h)                           -- p: the floor. False: there is none
    n("ENTITY::FREEZE_ENTITY_POSITION", me, true) I.put(me, p, h)
    I.load(p, function(ms) T.wait(ms) return true end)
    local floor
    T.till(12000, function() floor = host.ray({x = p.x, y = p.y, z = p.z + 1.0}, {x = p.x, y = p.y, z = p.z - 1.5}, {what = "world"}) return floor ~= nil end)
    if floor then I.put(me, {x = p.x, y = p.y, z = floor.z}, h) end
    I.face(me, h) T.wait(1500) n("ENTITY::FREEZE_ENTITY_POSITION", me, false)
    return floor ~= nil
  end, n, me
end

-- The way in is on foot in play; here you are put before each desk. The clerks are the game's, they keep its hours: run it by day.
T.case("receptions of the game, for real", function()
  if T.rehearsal then return T.skip("receptions of the game", "only in the game") end
  start()
  local n, me = host.native, S.me()
  if n("PED::IS_PED_ON_FOOT", me) ~= true then return T.skip("receptions of the game", "you are not on foot") end
  local source = vh.read_file("parts/city-services/inside.lua")      -- the test's own vh: a part's reads its own folder only
  if not source then return T.skip("receptions of the game", "the helper is not there") end
  local I = load(source, "=inside")()(host, {n = n, log = function(t) T.log("reception", t) end})
  local back, turn = n("ENTITY::GET_ENTITY_COORDS", me, true), n("ENTITY::GET_ENTITY_HEADING", me)
  T.later(function() I.leave(me, {x = back.x, y = back.y, z = back.z - 1.0, h = turn}, function(ms) host.wait(ms) return true end) n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end)
  local BEFORE = {town = {-880.7, 307.3, 1.80}, law = {-1479.8, 888.9, -1.80}, insurance = {-887.4, -133.6, -1.57}, jobs = {-760.0, -173.0, 1.15}, homes = {-2594.2, -3175.9, 0.71}}
  cfg.rooms, cfg.prompts = true, true
  for _, d in ipairs(H.real.LIST) do
    local b = BEFORE[d.use]
    local p = {x = b[1], y = b[2], z = d.z - 1.0, h = b[3]}
    n("ENTITY::FREEZE_ENTITY_POSITION", me, true) I.put(me, p, p.h)
    I.load(p, function(ms) T.wait(ms) return true end)
    T.till(12000, function() return host.ray({x = p.x, y = p.y, z = p.z + 1.0}, {x = p.x, y = p.y, z = p.z - 1.5}, {what = "world"}) ~= nil end)
    I.put(me, p, p.h) I.face(me, p.h) T.wait(4500) n("ENTITY::FREEZE_ENTITY_POSITION", me, false)
    local manned = T.till(8000, function() return H.real.manned(d) end)
    T.value(d.name, string.format("%s at the desk, %.1f m from you, %d stars", manned and "somebody" or "nobody", S.far(S.pos(me), d), n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0))
    if manned then
      T.game(d.name .. ": the prompt comes", T.till(6000, function() return T.panel() ~= nil end)) T.shot("reception-" .. d.use)
      local ok, why = H.enter(H.BY[d.use], d.place) T.wait(1200)
      T.game(d.name .. ": the page opens", ok == true, tostring(why)) T.shot("reception-" .. d.use .. "-page") H.leave() T.wait(800)
    end
  end
  T.look("the five receptions", "pictures reception-...: do you stand before the desk, with somebody behind it, and does the page fit the place?")
end)

T.case("counters of real shops: the list, and who counts as working there", function()
  start()
  local D, bad, kinds, many = H.real, nil, {}, 0
  for _, c in ipairs(D.COUNTERS) do
    kinds[c.use] = (kinds[c.use] or 0) + 1
    if #c.name > 40 or #c.spots == 0 or c.far > 90 then bad = c.name end
    for _, s in ipairs(c.spots) do many = many + 1 if not (s.x and s.y and s.z and s.place.kind == c.use) then bad = c.name end end
  end
  T.ok("every line of counters.txt was read", bad == nil and #D.COUNTERS >= 150 and many >= #D.COUNTERS, tostring(bad) .. ", " .. #D.COUNTERS)
  T.ok("nine souvenir shops, and the four hotels where somebody stood", kinds.gifts == 9 and kinds.hotel == 5)
  local own = {} for _, c in ipairs(D.THEIRS) do own[c.use] = (own[c.use] or 0) + 1 end
  T.ok("tailors, hairdressers and tattoo studios are only known, never served", own.wear and own.salon and own.tattoo and D.spot({x = D.THEIRS[1].spots[1].x, y = D.THEIRS[1].spots[1].y, z = D.THEIRS[1].spots[1].z}) == nil)
  T.ok("banks, shops and food, and nothing the game serves by itself", (kinds.bank or 0) >= 20 and kinds.market and kinds.liquor and kinds.food and not kinds.wear and not kinds.salon and not kinds.tattoo)
  if not T.rehearsal then return end
  local who, spot, name, room = host.spawn_ped(host.find_model("s_f_x_aa_banktellermid_00"), {x = 4, y = 4, z = 5}, 0), nil, "s_f_x_aa_banktellermid_00", 7
  T.later(function() host.delete(who) end) T.fake("ENTITY::GET_ENTITY_SPEED", 0)
  T.fakeVh("nearby_people", function() return spot and {who} or {} end) T.fakeVh("model_key", function() return 5 end)
  T.fakeVh("model_name", function() return name end) T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return room end)
  local alive, car, pos = S.alive, S.car, S.pos
  T.later(function() S.alive, S.car, S.pos = alive, car, pos end)
  local c, jewel
  for _, o in ipairs(D.COUNTERS) do c = c or o.use == "bank" and o jewel = jewel or o.use == "jewel" and o end
  local s = c.spots[1]
  local you = {x = s.x + 1.5, y = s.y, z = s.z}
  S.alive = function(e) return e == who or alive(e) end S.car = function(e) if e ~= who then return car(e) end end
  S.pos = function(e) return e == who and spot or e == S.me() and you or pos(e) end
  cfg.on_bank, cfg.rooms, cfg.prompts, cfg.hours = true, true, true, true
  local function at() return D.counter(you, S.me()) end
  T.ok("nobody there: no counter", at() == nil)
  spot = {x = s.x - 1, y = s.y, z = s.z}
  local turned = 0.0
  T.fake("ENTITY::GET_ENTITY_HEADING", function() return math.atan(-(spot.x - you.x), spot.y - you.y) + turned end)
  T.ok("a teller behind the desk: it serves you", at() ~= nil and at().use == "bank")
  T.ok("in a bank only its own counters count, not the map", D.within(you) == c and D.within({x = s.x + 60, y = s.y, z = s.z}) ~= c)
  turned = math.pi T.ok("your back to the teller: no key in the hall of a bank", at() == nil)
  turned = math.pi / 2 T.ok("nor from the side", at() == nil) turned = 0.5 T.ok("roughly towards them is enough", at() ~= nil) turned = 0.0
  spot = {x = s.x + 1, y = s.y + 1, z = s.z} T.ok("whichever side they stand on", at() ~= nil)
  name = "s_m_x_aa_securityguard_00" T.ok("a guard serves nobody", at() == nil)
  name = "a_f_y_business_01" T.ok("nor does a customer", at() == nil)
  name = "cs_somebody" spot = {x = s.x - 1, y = s.y, z = s.z} T.ok("somebody of another kind, still and with the till between you, works there", at() ~= nil) spot = {x = s.x + 1, y = s.y + 1, z = s.z} T.ok("and not on your side of it", at() == nil) spot = {x = s.x - 1, y = s.y, z = s.z}
  name = "a_f_x_kl_genshopkeeper_00" T.ok("the keeper of a souvenir shop does, although the name begins like somebody from the street", at() ~= nil) spot = {x = s.x - 1, y = s.y, z = s.z}
  name = "" T.ok("somebody without a known name does, indoors", at() ~= nil) room = 0 T.ok("and not outside", at() == nil) room = 7
  name = "s_f_x_aa_banktellermid_00" spot = {x = s.x, y = s.y, z = s.z + 4} T.ok("nor one on the floor above", at() == nil)
  spot = {x = s.x - 1, y = s.y, z = s.z} G.hour = 22 T.ok("the game keeps the hours: somebody there at night sells", at() ~= nil) G.hour = 12
  cfg.on_bank = false T.ok("switched off", at() == nil) cfg.on_bank = true
  local two for _, o in ipairs(D.COUNTERS) do if o.use == "market" and #o.spots == 2 and o.far > 2.5 and o.far < 3 then two = two or o end end
  T.ok("there is a shop with two tills", two ~= nil)
  if two then
    local P, place, moods, switch = H.people, two.spots[2].place, cfg.moods, cfg.on_market cfg.moods, cfg.on_market = true, true
    T.ok("both tills are one shop: one card, one memory", two.spots[1].place.key == place.key)
    local m = P.of(place) m.angry = 0
    T.emit("deed", {what = "threat", from = "test", at = {x = two.spots[2].x, y = two.spots[2].y, z = two.spots[2].z}}) T.wait(60)
    T.ok("a threat there is remembered at the till that serves you", P.of(two.spots[1].place).angry == 2, tostring(m.angry)) m.angry, m.till = 0, nil cfg.moods, cfg.on_market = moods, switch
    local a, b = two.spots[1], two.spots[2]
    local was, there, seen = you, spot, my.seen.market
    my.seen.market = nil cfg.on_market = true
    local l = S.far(a, b) local ux, uy = (b.x - a.x) / l, (b.y - a.y) / l      -- you at the one, they at the far side of the other
    you, spot, name = {x = a.x + uy * 1.4, y = a.y - ux * 1.4, z = a.z}, {x = b.x - uy * 0.6, y = b.y + ux * 0.6, z = b.z}, "s_f_x_aa_shopkeeperconveniencestorefranchise_00"
    T.ok("somebody at the other till serves you, too", at() ~= nil and at().use == "market")
    you, spot, name, my.seen.market = was, there, "s_f_x_aa_banktellermid_00", seen
  end
  around({}) T.wait(1500) T.ok("the prompt comes without a marker on the map", T.panel() ~= nil)
  local e = H.real.counter(you, S.me()) T.ok("and the page of a bank opens", H.enter(H.BY.bank, e.place) == true and H.visit.k.id == "bank") H.leave()
  s = jewel.spots[1] you = {x = s.x + 1.5, y = s.y, z = s.z} spot = {x = s.x - 1, y = s.y, z = s.z} name = "s_f_x_aa_shopkeeperjewelrymid_00"
  local offered = nil
  local offer = H.offer T.later(function() H.offer = offer end)
  H.offer = function(p) offered = p end
  H.leftAt = nil around({{kind = "pawn", what = "pawn", name = "Jeweller on the map", x = you.x, y = you.y, ground = you.z}}) T.wait(1500)
  T.ok("the counter says more than the marker: a jeweller, no pawnbroker", offered ~= nil and offered.kind == "jewel", tostring(offered and offered.kind))
  local shop for _, o in ipairs(D.COUNTERS) do if o.use == "liquor" then shop = o break end end
  s = shop.spots[1] you = {x = s.x + 1, y = s.y, z = s.z} spot = {x = s.x - 1, y = s.y, z = s.z} name = "s_f_x_aa_shopliquor_00"
  T.ok("a liquor store", at() ~= nil)
  for _, o in ipairs(D.COUNTERS) do if o.use == "market" then shop = o break end end
  s = shop.spots[1] you = {x = s.x + 1, y = s.y, z = s.z} spot = {x = s.x - 1, y = s.y, z = s.z} name = "s_f_x_aa_shopkeeperbodega_00"
  my.seen.market = nil T.ok("a market", at() ~= nil) my.seen.market = true T.ok("where the game opens its own menu, that one stays alone", at() == nil)
end)

-- Put before real counters: how long until somebody is at work there, on which side of the till, and does the prompt come. When you were put
-- on their side of the counter, you are put across from them.
local REAL = {
  {"Lombank", -589.4, -306.0, 2.4, 0.77}, {"Fleeca Bank", 1505.0, 1822.5, 4.9, -1.55}, {"Fleeca Bank", -725.6, -164.4, 2.0, 0.6}, {"247", -2227.3, -3186.4, 9.0, 1.57},
  {"Vetiver Minimarket", -1009.8, 1537.4, 3.5, 3.14}, {"Uncle Jack's Liquor", -6365.0, 3864.8, 16.6, 0.0},
  {"Victoria Lee Jeweler", -6853.1, 228.3, 13.2, 2.94}, {"Easy Electronics", 1833.2, 1204.2, 3.5, 3.07}, {"Pollo Diablo", -626.8, 4847.2, 23.2, 1.77}, {"Buck's Pawn Shop", -6424.9, 3062.6, 4.7, 2.06},
  {"Tropik Haze", -1215.9, 81.6, 0.0, 1.57}, {"Grayson Motel", -4237.7, 7347.6, 49.6, 1.25},
}
-- Who is there, by model: metres to the till, on whose side of it, and whether they stand still.
local function whoIsThere(s, me)
  local out, p = {}, S.pos(me)
  for _, q in ipairs(host.nearby_people(14) or {}) do
    if #out < 6 and S.alive(q) and q ~= me then
      local a = S.pos(q)
      out[#out + 1] = string.format("%s %.1f m, %s, height %.1f%s", tostring(host.model_name(host.model_key(q) or 0) or "no known name"), S.far(a, s), (p.x - s.x) * (a.x - s.x) + (p.y - s.y) * (a.y - s.y) < 0 and "across" or "your side", a.z - s.z, (host.native("ENTITY::GET_ENTITY_SPEED", q) or 0) < 0.3 and "" or ", moving")
    end
  end
  return #out > 0 and table.concat(out, "; ") or "nobody"
end
local function realCounters(from, to)
  local put, n, me = indoors("counters of real shops")
  if not put then return end
  cfg.rooms, cfg.prompts = true, true
  for _, k in ipairs(H.KINDS) do if not k.room then cfg["on_" .. k.id] = true end end
  local D = H.real
  for i = from, to do
    local r = REAL[i]
    local tag = "real-counter-" .. i
    if not put({x = r[2], y = r[3], z = r[4]}, r[5]) then T.value(tag .. " " .. r[1], "no floor") else
      local c, s = D.spot(S.pos(me))
      if not c then T.value(tag .. " " .. r[1], "no counter of the list within reach") T.shot(tag) else
        local from_, who = host.ticks(), nil
        T.till(15000, function() for _, o in ipairs(c.spots) do who = D.worker(o, H.indoors(me)) if who then s = o return true end end return false end)
        local waited, side = (host.ticks() - from_) / 1000, "-"
        if who then
          local a, b, p = S.pos(who), s, S.pos(me)
          local dx, dy = b.x - a.x, b.y - a.y
          local l = math.sqrt(dx * dx + dy * dy)
          side = (p.x - b.x) * (a.x - b.x) + (p.y - b.y) * (a.y - b.y) > 0 and "the same side as you" or "across from you"
          if side ~= "across from you" and l > 0.3 then
            local over = c.use == "bank" and 1.8 or 1.4
            put({x = b.x + dx / l * over, y = b.y + dy / l * over, z = r[4]}, math.atan(dx, -dy)) T.wait(1500)
          end
        end
        local model = who and S.alive(who) and tostring(host.model_name(host.model_key(who) or 0) or "no known name") or "-"
        local words = T.hints() or {}
        T.value(tag .. " " .. r[1], string.format("%s: %s after %.1f s, model %s, %s, %.1f m from the till; %d people within 12 m; the game's own keys: %s; its menu was seen: %s", c.use, who and "somebody" or "nobody", waited, model, side,
          who and S.alive(who) and S.far(S.pos(who), s) or -1, #(host.nearby_people(12) or {}), #words > 0 and table.concat(words, ", ") or "none", tostring(my.seen[c.use] == true)))
        T.value(tag .. " people", whoIsThere(s, me))
        if who then
          local came = T.till(5000, function() return D.counter(S.pos(me), me) ~= nil and T.panel() ~= nil end)
          T.value(tag .. " prompt", came and "comes" or "does not come") T.shot(tag)
          if came and i % 3 == 1 then local e = D.counter(S.pos(me), me) if e then H.enter(H.BY[e.use], e.place) T.wait(1000) T.shot(tag .. "-page") H.leave() T.wait(500) end end
        else T.shot(tag) end
      end
    end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) T.wait(500) end
  end
  T.look("counters of real shops", "pictures real-counter-...: do you stand before the counter as a customer, is somebody behind it, does the prompt fit the shop")
end
T.case("counters of real shops, for real: one to six", function() realCounters(1, 6) end)
T.case("counters of real shops, for real: seven to twelve", function() realCounters(7, 12) end)

-- Six shops where nobody was known to work on 2026-12-30, at three in the afternoon. You had been put straight inside then; now you wait before
-- the door first, as somebody who comes from the street: number in REAL, the door.
local EMPTY = {{5, -1013.4, 1536.6, 3.5}, {6, -6363.0, 3860.8, 16.6}, {7, -6858.0, 228.0, 13.3}, {8, 1840.4, 1201.4, 3.6}, {10, -6421.6, 3061.3, 4.8}, {11, -1213.2, 86.2, 0.3}, {12, -4238.1, 7356.1, 49.5}}
T.case("shops where nobody was, for real", function()
  local put, n, me = indoors("shops where nobody was")
  if not put then return end
  cfg.rooms, cfg.prompts = true, true
  for _, k in ipairs(H.KINDS) do if not k.room then cfg["on_" .. k.id] = true end end
  for _, e in ipairs(EMPTY) do
    local r = REAL[e[1]]
    local dx, dy = e[2] - r[2], e[3] - r[3]
    local l = math.sqrt(dx * dx + dy * dy)
    local out = put({x = e[2] + dx / l * 3, y = e[3] + dy / l * 3, z = e[4]}, math.atan(dx, -dy)) T.wait(8000)
    local floor = put({x = r[2], y = r[3], z = r[4]}, r[5])
    local c, s = H.real.spot(S.pos(me))
    if not floor or not c then T.value("empty-" .. r[1], floor and "no counter of the list within reach" or "no floor") else
      local since, served = host.ticks(), nil
      T.till(12000, function() served = H.real.counter(S.pos(me), me) return served ~= nil end)
      T.value("empty-" .. r[1], string.format("%s after %.1f s, before the door first: %s, at %d o'clock; there: %s; the game's own keys: %s", served and "served" or "nobody serves", (host.ticks() - since) / 1000, tostring(out), n("CLOCK::GET_CLOCK_HOURS") or -1, whoIsThere(s, me), table.concat(T.hints() or {}, ", ")))
      T.shot("empty-" .. r[1])
    end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) T.wait(500) end
  end
  T.look("shops where nobody was", "pictures empty-...: is somebody to be seen behind the counter who is not in the line of values")
end)

-- Nine souvenir shops and four receptions of hotels, seen on 2026-12-30 with somebody at work in each: name, where you stand before the till (x y z
-- heading), the door, and the way in. You wait before the door first; put straight inside there was nobody in some shops.
local STREET = {
  {"Leroy's", -3166.9, -6658.0, 2.3, -0.29, -3170.4, -6656.0, 2.3, -0.59, -0.81},
  {"Gifts A GoGo", 1687.1, 1251.3, 3.0, -0.04, 1686.9, 1245.1, 2.9, -0.04, 1.00},
  {"Little Cuba Souvenirs", -1215.7, 16.0, 0.1, -2.47, -1213.0, 17.5, 0.0, -1.00, 0.00},
  {"Lost Mines Souvenirs", -6260.5, -692.2, 6.8, -0.58, -6256.9, -686.6, 6.8, -0.57, -0.82},
  {"Billie's Gift Shop", -2386.7, -5862.7, 2.8, -3.00, -2387.4, -5857.7, 2.8, 0.98, 0.18},
  {"Coastal Souvenirs", 1807.7, 512.0, 2.6, -0.30, 1806.7, 508.8, 2.5, -0.13, 0.99},
  {"Washed Ashore", -208.4, -64.6, 2.4, -0.20, -212.4, -67.7, 2.3, -0.42, 0.91},
  {"Beach Please", 1568.5, 1302.4, 2.1, 2.82, 1570.0, 1306.9, 2.1, -0.14, -0.99},
  {"Key Lento Kahuna", -2166.4, -5769.1, 3.9, 2.77, -2173.8, -5766.8, 3.8, 0.94, -0.34},
  {"Hotel Sapphire", 1666.5, 1828.2, 5.4, -0.47, 1680.4, 1855.7, 3.3, -1.00, 0.00},
  {"The High Life Hotel", 1988.5, -301.1, 7.0, -1.55, 1994.9, -301.0, 7.0, -0.87, 0.50},
  {"High Tide Hotel", 1934.0, 1859.4, 6.1, -2.67, 1930.2, 1866.9, 6.1, 1.00, 0.00},
  {"Rico Huxley Hotel", -571.8, -577.2, 2.1, 0.84, -565.9, -582.5, 2.1, -0.17, 0.98},
}
local function fromTheStreet(from, to, what)
  local put, n, me = indoors(what)
  if not put then return end
  cfg.rooms, cfg.prompts, cfg.on_hotel = true, true, true
  for i = from, to do
    local r = STREET[i]
    local tag = r[1]:lower():gsub("[^%a]+", "-")
    put({x = r[6] - r[9] * 2.5, y = r[7] - r[10] * 2.5, z = r[8]}, math.atan(-r[9], r[10])) T.wait(6000)
    local at = {x = r[2], y = r[3], z = r[4]}
    local floor = put(at, r[5])
    for try = 1, 2 do                             -- a big hall comes slower than you are put into it (Hotel Sapphire, 2026-12-30): in by its door, then to the desk
      if floor then break end
      T.value(tag .. ", no floor yet", "try " .. try .. ", from behind the door once more")
      put({x = r[6] + r[9] * 2.3, y = r[7] + r[10] * 2.3, z = r[8]}, math.atan(-r[9], r[10])) T.wait(8000)
      floor = put(at, r[5])
    end
    local c, s = H.real.spot(S.pos(me))
    if not floor or not c then T.value(tag, floor and "no counter of the list within reach" or "no floor") else
      local served
      T.till(8000, function() served = H.real.counter(S.pos(me), me) return served ~= nil end)
      T.value(tag, string.format("%s, at %d o'clock; there: %s; the game's own keys: %s; its shop menu was open: %s", served and "served, " .. served.place.name or "nobody serves", n("CLOCK::GET_CLOCK_HOURS") or -1, whoIsThere(s, me), table.concat(T.hints() or {}, ", "), tostring(H.over.shop_menu ~= nil)))
      T.game(r[1] .. ": you are served", served ~= nil and served.use == (i <= 9 and "gifts" or "hotel"), served and served.use or "nobody")
      T.till(4000, function() return T.panel() ~= nil end) T.shot("street-" .. tag)
      if served and (i == from or i == to) then H.enter(H.BY[served.use], served.place) T.wait(1000) T.shot("street-" .. tag .. "-page") H.leave() T.wait(500) end
    end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then T.value(tag .. ", stars", n("PLAYER::GET_PLAYER_WANTED_LEVEL", me)) n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) T.wait(500) end
  end
  T.look(what, "pictures street-...: you stand on the customer's side, the prompt fits the place, and no key of the game lies under ours")
end
T.case("souvenir shops of the game, for real", function() fromTheStreet(1, 9, "souvenir shops of the game") end)
T.case("receptions of real hotels, for real", function() fromTheStreet(10, 13, "receptions of real hotels") end)

-- A shop of the game with two tills: a threat at the one is not forgotten at the other.
T.case("a shop with two tills, for real", function()
  local D, r = H.real, nil
  local on = cfg.on_market cfg.on_market = true
  for _, q in ipairs(REAL) do local c = not r and D.spot({x = q[2], y = q[3], z = q[4]}) if c and c.use == "market" and #c.spots == 2 then r = q end end
  cfg.on_market = on
  T.ok("one of the shops of the list has two tills", r ~= nil)
  local put, _, me = indoors("a shop with two tills")
  if not put or not r then return end
  cfg.rooms, cfg.prompts, cfg.on_market, cfg.moods = true, true, true, true
  if not put({x = r[2], y = r[3], z = r[4]}, r[5]) then return T.skip("a shop with two tills", "no floor") end
  local c, s = D.spot(S.pos(me)) if not c then return T.skip("a shop with two tills", "no counter within reach") end
  local other = c.spots[1] == s and c.spots[2] or c.spots[1]
  local served T.till(20000, function() served = D.counter(S.pos(me), me) return served ~= nil end)
  T.value("two tills", string.format("%s, %.1f m apart, %s", r[1], S.far(s, other), served and "served" or "nobody serves"))
  local m = H.people.of(s.place) local angry, till, on = m.angry, m.till, m.lost T.later(function() H.leave() m.angry, m.till, m.lost = angry, till, on end)
  m.angry = 0 T.emit("deed", {what = "threat", from = "test", at = {x = other.x, y = other.y, z = other.z}}) T.wait(300)
  T.game("a threat at the other till is remembered at this one", H.people.of(s.place).angry == 2, tostring(H.people.of(s.place).angry))
  if served then H.enter(H.BY[served.use], served.place) T.wait(1500) T.shot("two-tills-after-a-threat") T.look("two tills", "picture two-tills-after-a-threat: they are angry with you, and it shows on the page") end
end)

-- The game's own clothes shop, with real keys (2026-12-30: a player stood in it with our bar over it and could not leave). And its workshop.
do
  local function byKey(name, spot, h, ready)
    local put, n, me = indoors(name)
    if not put then return end
    if spot and not put(spot, h) then return T.skip(name, "no floor") end
    if ready and not ready(n, me) then return T.skip(name, "nothing could be made ready") end
    local up, seen = false, {}
    local id = vh.on("game_screen", function(_, v) if type(v) == "table" then seen[#seen + 1] = (v.open and "+" or "-") .. tostring(v.name) if v.name == "shop_menu" then up = v.open == true end end end)
    T.later(function() vh.off(id) end)
    T.wait(3000)
    local function key(k, want, times)
      for _ = 1, times do
        if up == want then break end
        T.value("before " .. k .. ", the game's hints", table.concat(T.hints() or {}, "; "))
        if not T.tap(k) then T.value(k, "not pressed: another window is in front") end
        T.till(6000, function() return up == want end)
      end
      return up == want
    end
    return key, seen, function() return up end, me
  end
  T.case("a clothes shop of the game, for real", function()
    start() H.atCounter = atCounter
    local name = "a clothes shop of the game"
    local key, seen, up, me = byKey(name, {x = -203.7, y = 400.5, z = 6.7}, 0.0)
    if not key then return end
    local bar = {kind = "bar", what = "bar", name = "Dunk's Bar", x = -201.6, y = 425.6, ground = 7}
    around({bar})
    if not key("F", true, 3) then T.value("parts of the screen", table.concat(seen, " ")) return T.skip(name, "its menu did not open with F here") end
    around({bar}) T.wait(2500)
    T.shot("clothes-shop-of-the-game")
    T.game("the game's own menu stays, ours keeps away", H.visit == nil and up(), H.visit and H.visit.place.name or "nothing of ours")
    T.game("E leaves it", key("E", false, 3), table.concat(seen, " "))
    -- a bar said to be right here: ours lies over it, Esc brings the pause menu, and afterwards ours must not come back
    till("bar", "Bar of the test")
    if key("F", true, 3) and T.till(3000, function() return H.visit ~= nil end) then
      T.wait(1500) local taps = 0                   -- pressed in the moment it opened, the key was not heard (23:03 on 2026-12-30)
      repeat taps = taps + 1 T.tap("ESCAPE") T.till(2500, function() return H.visit == nil end) until not H.visit or taps == 3
      T.value("Esc until ours was gone", H.visit and "never" or taps) T.wait(7000)
      T.game("after Esc ours is gone and stays away", H.visit == nil, "the game's menu is open: " .. tostring(up()) .. "; " .. table.concat(seen, " "))
      T.shot("clothes-shop-after-esc")
      if up() then T.game("and E leaves the shop", key("E", false, 3), table.concat(seen, " ")) end
    else T.value("ours over it", "it did not open") end
    T.look(name, "pictures clothes-shop-...: only the game's own menu")
  end)
  T.case("the workshop of the game, for real", function()
    start() H.atCounter = atCounter
    local name = "the workshop of the game"
    local key, seen, up = byKey(name, nil, 0.0,      -- the question puts you there
      function(n, me)
      local p, model = S.pos(me), vh.find_model("sultan")
      local road, way = vh.road_near(p)      -- the map's point of a workshop has no floor under it: the car stood below the world (2026-12-30)
      if not road or S.far(p, road) > 60 then return false end
      n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = road.x, y = road.y, z = road.z + 1.0}, false, false, false, 0.0) T.wait(2500)
      p = S.pos(me)
      if math.abs(p.z - road.z) > 3 then T.value("the road", string.format("%.1f m over it", p.z - road.z)) return false end
      local car = model and vh.spawn_vehicle(model, {x = road.x, y = road.y, z = road.z + 0.5}, math.rad(way or 0))
      if not car or car == 0 then return false end
      T.later(function() vh.delete(car) end)
      T.wait(900) n("PED::SET_PED_INTO_VEHICLE", me, car, -1) T.wait(1500)
      return S.car(me) ~= nil
    end)
    if not key then return end
    local open = key("E", true, 3)
    T.shot("workshop-of-the-game")
    T.value("parts of the screen", table.concat(seen, " "))
    if not open then return T.skip(name, "its menu did not open with E here") end
    T.game("ours keeps away", H.visit == nil)
    T.game("E or Backspace leaves it", key("E", false, 1) or key("BACK", false, 2), table.concat(seen, " "))
  end)
end

-- A round through the shops of the game (2026-12-30, asked for by a player who met a bar in a shoe shop): what does the game offer there, what do we,
-- what does each key open, and does each window close again? With the real places of the map around you, for without them nothing can be mistaken.
do
  local PLACES
  local function mapAround(p)
    if not PLACES then
      PLACES = {}
      for line in (vh.read_file("parts/map-markers/places.txt") or ""):gmatch("[^\r\n]+") do
        local kind, x, y, z, name = line:match("^(%l+)|(%-?[%d.]+)|(%-?[%d.]+)|([^|]+)|(.+)$")
        if kind then PLACES[#PLACES + 1] = {kind = kind, what = kind, name = name, x = tonumber(x), y = tonumber(y), ground = tonumber(z)} end
      end
    end
    local list = {}
    for _, q in ipairs(PLACES) do if S.far(p, q) <= 250 then list[#list + 1] = q end end
    table.sort(list, function(a, b) return S.far(p, a) < S.far(p, b) end)
    while #list > 40 do table.remove(list) end
    around(list)
    return list[1] and string.format("%s (%s) %.0f m", list[1].name, list[1].kind, S.far(p, list[1])) or "none"
  end
  local TOUR = {}
  for i, group in ipairs({
    {{"wear", "Suburban"}, {"wear", "Podium Sports"}, {"wear", "Callus"}, {"wear", "We Have Shoes"}, {"wear", "Moonstone Boutique"}, {"wear", "De'Luge Swimwear"}, {"tattoo", "Black Spot Tattoo"}},
    {{"wear", "Podium Sports", 2}, {"wear", "Callus", 2}, {"wear", "We Have Shoes", 3}, {"salon", "Salon Pérez"}, {"salon", "Hair By Clair"}, {"salon", "L. S. Hair & Beauty"}, {"jewel", "Victoria Lee Jeweler"}},
    {{"market", "247"}, {"market", "Vetiver Minimarket"}, {"market", "XYZ Market"}, {"market", "Rico's Convenience Store"}, {"liquor", "Ocean Beach Liquor"}, {"liquor", "Uncle Jack's Liquor"}, {"jewel", "Ayoka Jewelers"}},
    {{"pawn", "Buck's Pawn Shop"}, {"pawn", "Vice City Pawn"}, {"electronics", "Easy Electronics"}, {"electronics", "Cell Phone Zone"}, {"food", "Taco Bomb"}, {"food", "Hank's Waffles"}, {"gifts", "Gifts A GoGo"}},
    {{"@gun", "Prestige Firearms"}, {"@gun", "Barrage Gun Supply"}, {"@gun", "Vice City Gun & Pawn"}, {"@bar", "Dunk's Bar"}, {"@bar", "Bar, Vice Beach"}, {"@bar", "Bar, Vice City"}, {"@snack", "Chicha's Cuban Cafe"}},
  }) do TOUR[i] = group end
  local function where(entry)                     -- the till, or the point of the map
    if entry[1]:sub(1, 1) == "@" then
      mapAround({x = 0, y = 0})
      for _, q in ipairs(PLACES) do if q.kind == entry[1]:sub(2) and q.name == entry[2] then return {x = q.x, y = q.y, z = (q.ground or 3) + 1.0}, true end end
      return nil
    end
    local no = 0
    for _, list in ipairs({H.real.THEIRS, H.real.COUNTERS}) do
      for _, c in ipairs(list) do if c.use == entry[1] and c.name == entry[2] then no = no + 1 if no == (entry[3] or 1) then return c.spots[1] end end end
    end
  end
  local function free(p)                          -- a floor under it, and room on every side: nobody is to stand in a wall
    local floor = host.ray({x = p.x, y = p.y, z = p.z + 0.4}, {x = p.x, y = p.y, z = p.z - 1.8}, {what = "world"})
    if not floor then return nil end
    for i = 0, 7 do
      local a = i * math.pi / 4
      for _, up in ipairs({0.5, 1.4}) do
        if host.ray({x = p.x, y = p.y, z = floor.z + up}, {x = p.x + math.cos(a) * 0.45, y = p.y + math.sin(a) * 0.45, z = floor.z + up}, {ignore = S.me()}) then return nil end
      end
    end
    return {x = p.x, y = p.y, z = floor.z}
  end
  local function spots(from, wide)                -- free spots round a place, the near ones first
    local out = {}
    for _, d in ipairs(wide and {0, 1.5, 3, 5, 7, 9} or {1.2, 1.7, 2.4, 3.6, 5.0, 7.0}) do
      for i = 0, 7 do
        local a = i * math.pi / 4 + d
        local at_ = {x = from.x + math.cos(a) * d, y = from.y + math.sin(a) * d, z = from.z}
        local f = free(at_)
        if f and not host.ray({x = from.x, y = from.y, z = from.z + 0.6}, {x = f.x, y = f.y, z = f.z + 1.5}, {what = "world"}) then f.face = math.atan(-(from.x - f.x), from.y - f.y) out[#out + 1] = f end
        if d == 0 then break end
      end
    end
    return out
  end
  local function tour(no)
    local what = "a round through the shops " .. no
    local put, n, me = indoors(what)
    if not put then return end
    H.atCounter = atCounter
    cfg.prompts = true
    for _, k in ipairs(H.KINDS) do if not k.room then cfg["on_" .. k.id] = true end end
    local up = {}
    local id = vh.on("game_screen", function(_, v) if type(v) == "table" then up[tostring(v.name)] = v.open == true or nil end end)
    T.later(function() vh.off(id) end)
    local function parts() local l = {} for k in pairs(up) do l[#l + 1] = k end table.sort(l) return #l > 0 and table.concat(l, "+") or "nothing" end
    local bad = {}
    for i, entry in ipairs(TOUR[no]) do
      local tag, base, wide = string.format("tour-%d-%d", no, i), where(entry)
      local name = entry[1]:gsub("@", "") .. " " .. entry[2]
      if not base then T.value(tag .. " " .. name, "not in the lists") else
        local near = mapAround(base)
        put({x = base.x, y = base.y, z = base.z - 1.0}, 0.0) T.wait(2500)
        local all, hint, stood = spots(base, wide), nil, nil
        for k = 1, math.min(#all, 24), #all > 8 and 3 or 1 do          -- up to eight looks round the shop, until the game offers something
          local f = all[k]
          n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = f.x, y = f.y, z = f.z + 1.0}, false, false, false, 0.0) n("ENTITY::SET_ENTITY_HEADING", me, f.face)
          T.wait(900)
          stood = f
          local words = T.hints() or {}
          if #words > 0 then hint = table.concat(words, ", ") break end
        end
        if not stood then T.value(tag .. " " .. name, "no free spot found, near on the map: " .. near) T.shot(tag .. "-nowhere") else
          T.wait(1500)
          local panel = T.panel()
          local ours = type(panel) == "table" and tostring(panel.kind) .. " \"" .. tostring(panel.text) .. "\"" or "none"
          T.shot(tag .. "-there")
          -- the game's own key
          local game, over, left = "not pressed", "-", "-"
          if hint and not hint:lower():find("kauf") and not hint:find("%$") then
            T.tap("F") T.till(4500, function() return up.shop_menu == true end) T.wait(1200)
            game, over = parts(), H.visit and "OURS: " .. H.visit.k.id .. " as " .. H.visit.place.name or "none of ours"
            if up.shop_menu then
              T.shot(tag .. "-F")
              left = "NO KEY"
              for _, key in ipairs({"E", "E", "BACK", "ESCAPE"}) do
                T.tap(key) T.till(3500, function() return not up.shop_menu end) T.wait(400)
                if not up.shop_menu then left = key break end
              end
            end
            if H.visit and not H.real.spot(S.pos(me)) and H.visit.k.id ~= "gun" then bad[#bad + 1] = name .. ": " .. over end
            if left == "NO KEY" then bad[#bad + 1] = name .. ": the game's menu stays open" end
            if H.visit then H.leave() end T.wait(700)
          end
          -- ours
          local own, back = "nothing", "-"
          if type(panel) == "table" then
            T.tap("U") T.till(2500, function() return H.visit ~= nil end)
            if not H.visit and panel.options and panel.options[1] then ours = ours .. " (taken by the test, not by the key)" pcall(T.answer, panel.options[1].id) T.wait(1500) end
            T.wait(700)
            if H.visit then
              own = H.visit.k.id .. " as " .. H.visit.place.name
              T.shot(tag .. "-U")
              T.tap("ESCAPE") T.till(3000, function() return H.visit == nil end) T.wait(800)
              back = H.visit and "STAYS OPEN" or up.pause_menu and "gone, but the PAUSE MENU came" or "gone"
              if back ~= "gone" then bad[#bad + 1] = name .. ", ours after Esc: " .. back end
              if entry[1] == "wear" or entry[1] == "salon" or entry[1] == "tattoo" then bad[#bad + 1] = name .. ": ours offers " .. own end
              if H.visit then H.leave() end
            end
          end
          T.value(tag .. " " .. name, string.format("map: %s; game's hint: %s; F: %s, %s, left with %s; our hint: %s; U: %s, Esc: %s", near, hint or "none", game, over, left, ours, own, back))
        end
      end
      if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end
      H.stuck, H.leftOver, H.leftAt = nil, nil, nil
    end
    T.game("every window fits its shop and closes again", #bad == 0, table.concat(bad, "; "))
    T.look(what, "pictures tour-...")
  end
  T.case("a round through the shops, for real: clothes and shoes", function() tour(1) end)
  T.case("a round through the shops, for real: more clothes, hair, jewels", function() tour(2) end)
  T.case("a round through the shops, for real: markets and liquor", function() tour(3) end)
  T.case("a round through the shops, for real: pawn, electronics, food, gifts", function() tour(4) end)
  T.case("a round through the shops, for real: guns, bars, snacks", function() tour(5) end)
  -- In the hall of a bank: no key of ours but at a desk, looking at whoever serves there (the user, 2026-12-30: E everywhere).
  T.case("the hall of a bank, for real", function()
    local what = "the hall of a bank"
    local put, n, me = indoors(what)
    if not put then return end
    H.atCounter, cfg.prompts = atCounter, true
    for _, k in ipairs(H.KINDS) do if not k.room then cfg["on_" .. k.id] = true end end
    local served, opened, wrong = 0, 0, {}
    for i, entry in ipairs({{"bank", "Lombank"}, {"bank", "Fleeca Bank"}}) do
      local base = where(entry)
      if base then
        T.value(entry[2], "on the map: " .. mapAround(base))
        put({x = base.x, y = base.y, z = base.z - 1.0}, 0.0) T.wait(4000)
        local all, looks, keys, told = spots(base, true), 0, 0, {}
        for k = 1, #all, math.max(1, #all // 8) do
          local f = all[k]
          for turn = 0, 3 do
            H.leftAt = nil
            n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = f.x, y = f.y, z = f.z + 1.0}, false, false, false, 0.0) n("ENTITY::SET_ENTITY_HEADING", me, turn * math.pi / 2)
            T.wait(1700)
            local panel = T.panel()
            local text = type(panel) == "table" and tostring(panel.text) or nil
            looks = looks + 1
            if text then
              keys = keys + 1
              local _, s = H.real.spot(S.pos(me)) local who = s and H.real.worker(s, true)
              told[#told + 1] = text .. (who and string.format(" (%.1f m)", S.far(S.pos(who), S.pos(me))) or " (nobody)")
            end
            if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end
            if text and text:find("cash machine", 1, true) then wrong[#wrong + 1] = entry[2] .. ": " .. text end
          end
        end
        T.value(entry[2] .. ", a key of ours", string.format("%d of %d looks through the hall: %s", keys, looks, table.concat(told, ", ")))
        T.shot("bank-" .. i .. "-hall")
        -- to a desk somebody works at, looking at them
        for _, c in ipairs(H.real.COUNTERS) do if c.spots[1] == base then
          for _, s in ipairs(c.spots) do
            put({x = s.x, y = s.y, z = s.z - 1.0}, 0.0) T.wait(1200)
            local who = H.real.worker(s, true)
            if who then
              local q = S.pos(who)
              local dx, dy = s.x - q.x, s.y - q.y local l = math.max(0.1, math.sqrt(dx * dx + dy * dy))
              put({x = s.x + dx / l * 1.8, y = s.y + dy / l * 1.8, z = s.z - 1.0}, math.atan(dx, -dy)) T.wait(2500)
              local panel = T.panel()
              if type(panel) == "table" then
                served = served + 1
                T.shot("bank-" .. i .. "-desk") T.answer("use")      -- in a test the key itself reaches no prompt
                if T.till(3000, function() return H.visit ~= nil end) then
                  opened = opened + 1 T.wait(1500) T.shot("bank-" .. i .. "-page")
                  T.value(entry[2] .. ", the page", H.visit.k.id .. " as " .. H.visit.place.name) H.leave()      -- Esc is pressed in the round through the shops: guards aim at you here, and then the menu shows no page
                end
                break
              end
            end
          end
        end end
      end
    end
    T.game("no key of ours for a cash machine", #wrong == 0, table.concat(wrong, "; "))
    if served == 0 then T.value("the counter", "nobody was at work at a desk") else T.game("the counter opens", opened > 0, served .. " desks served, " .. opened .. " opened") end
    T.look(what, "pictures bank-...")
  end)
end

-- Beside a counter that was seen to serve, the small room of the same kind steps back; the switch brings all of them back.
T.case("a real shop near: the small room of that kind steps back", function()
  start()
  local D, R = H.real, H.rooms
  cfg.rooms, cfg.beside = true, false
  local kinds, spare, odd, theirs = {}, 0, nil, 0
  for _, c in ipairs(D.COUNTERS) do if c.seen then kinds[c.use] = true end end
  for _, r in ipairs(R.list) do
    if R.second(r) then
      spare, kinds[r.use] = spare + 1, "gone"
      local c = D.beside(r.use, r.door)
      if not c or S.far(c.spots[1], r.door) > 300 or r.house or not (c.use == r.use or c.use == "food" and (r.use == "cafe" or r.use == "fast") or c.use == "pawn" and r.use == "fence") then odd = r.id end
      if r.use == "wear" or r.use == "salon" or r.use == "tattoo" then theirs = theirs + 1 end
    end
  end
  T.value("rooms that step back", spare)
  T.ok("only beside a counter that was seen, and most of them stay", kinds.bank and kinds.market and kinds.food and spare > 10 and spare < #R.list / 4 and odd == nil, spare .. ", " .. tostring(odd))
  T.ok("small clothes shops, hairdressers and studios step back beside the game's own", theirs > 40, theirs)
  T.ok("Vetiver, where nobody serves, does not count", (function() for _, c in ipairs(D.COUNTERS) do if (c.name == "Vetiver Minimarket" or c.name == "Grayson Motel") and c.seen then return false end end return true end)())
  if not T.rehearsal then return end
  local r for _, q in ipairs(R.list) do if R.second(q) then r = q break end end
  local at = {x = r.door.x, y = r.door.y, z = r.door.z + 1}
  local got = R.nearest(at, 1) T.ok("no key at its front", got == nil or got.id ~= r.id)
  local all, emit = {}, host.emit
  T.fakeVh("emit", function(name, x) if name == "rooms" then for _, p in ipairs(x.list) do all[p.id] = true end end return emit(name, x) end)
  R.tell() T.wait(1800) T.ok("and not on the map", next(all) ~= nil and not all[r.id])
  T.toggle("Also beside a real shop of that kind", true) T.wait(1800)
  T.ok("the switch brings it back, on the map as well", cfg.beside == true and R.nearest(at, 1) ~= nil and all[r.id] == true) cfg.beside = false
end)

T.case("the cash machine", function()
  start()
  T.emit("game_screen", {name = "atm", open = true}) T.wait(150)
  T.ok("it opens over the game's", H.visit and H.visit.k.id == "atm" and H.visit.over == "atm")
  if real then T.shot("atm") end
  local p = H.view("")
  T.ok("both balances", item(p, "Your account").right == "$5,000" and item(p, "In your wallet").right == "$1,000", item(p, "Your account").right)
  T.ok("no person at a machine", p.person == nil)
  T.ok("transfers need Economy, and it says so", item(p, "Loan").why == "Needs the Economy part", tostring(item(p, "Loan").why))
  press("out", "$200") T.till(6000, function() local w, b = T.purse() return w == 1200 and b == 4800 end) T.wait(100)
  local w, b = T.purse()
  T.ok("$200 out: from the account into the wallet", w == 1200 and b == 4800, w .. " and " .. b)
  T.ok("no spending: Economy hears that it is only moved", T.sent("untaxed") == 2 and T.sent("expense") == 0, T.sent("untaxed") .. " times")
  T.mark() press("in", "$500") T.till(6000, function() local w, b = T.purse() return w == 700 and b == 5300 end) T.wait(100)
  w, b = T.purse()
  T.ok("$500 in", w == 700 and b == 5300, w .. " and " .. b)
  T.ok("both are in the book", #my.book == 2 and item(H.view("book"), "Paid in").right == "$500" and item(H.view("book"), "Taken out").right == "-$200")
  local step = item(H.view("out"), "Amount")
  step.on(1) step.on(1)
  press("out", "Change the steps") item(H.view("out"), "Amount").on(-1)
  T.ok("any amount, in steps", H.visit.sum == 10 and item(H.view("out"), "Take out $10") ~= nil, tostring(H.visit.sum))
  T.purse(0, 30000) my.out = {day = S.day(), sum = 4900}
  T.ok("the card's daily limit, and the way out", (item(H.view("out"), "$200").why or ""):find("counter", 1, true) ~= nil, tostring(item(H.view("out"), "$200").why))
  T.toggle("The cash machine has a daily limit", false)
  T.ok("without the limit", item(H.view("out"), "$200").why == nil)
  T.purse(19950, 5000)
  T.ok("the wallet holds $20,000", (item(H.view("out"), "$100").why or ""):find("20,000", 1, true) ~= nil and item(H.view("out"), "$50").why == nil, tostring(item(H.view("out"), "$100").why))
  T.purse(10, 5000)
  T.ok("more than you have cannot be paid in", item(H.view("in"), "$20").why ~= nil)
  T.fakeVh("bank_take", function() return false, "no line" end) T.purse(0, 5000)
  press("out", "$50") T.wait(1200) w, b = T.purse()
  T.ok("the bank refuses: nothing moves, and it says so", w == 0 and b == 5000 and says() == "no line", says())
end)

T.case("a card that never answers, and a crash after paying", function()
  start()
  open("market")
  H.visit.how = "card"
  local bank = 5000
  T.fakeVh("bank", function() return bank end) T.fakeVh("bank_take", function() return true, "ok" end) T.fakeVh("bank_add", function(n) bank = bank + n return true end)
  local _, a = next(H.visit.stock or {})
  if not a then H.view("") a = H.visit.stock[1] end
  H.visit.basket[a.id] = 1 H.goods.pay(H.visit) T.wait(1500)
  T.ok("nothing is handed over while the bank thinks", T.sent("fed") == 0 and H.visit.paying == true and my.card ~= nil)
  T.need("H").till.loaded() bank = 5000 - my.card.sum      -- the game is loaded in the middle of it: booked, and nobody knows for what
  local sum = my.card.sum T.till(9000, function() return my.card == nil and select(1, T.purse()) == 1000 + sum end) T.wait(100)
  T.ok("it comes back to the dollar", my.card == nil and select(1, T.purse()) == 1000 + sum, "$" .. T.purse() .. ", " .. sum .. " paid")
  T.ok("and nothing was handed over", T.sent("fed") == 0)
  -- arrested between paying and getting: the screen closes, the card is still checked, and what was paid for is handed over
  open("market") H.visit.how = "card" H.view("") a = H.visit.stock[1] bank = 5000
  local seen = H.visit
  seen.basket[a.id] = 1 T.mark() H.goods.pay(seen) T.wait(600)
  local price = my.card and my.card.sum or -1
  T.emit("custody", {on = true}) H.leave() T.wait(60)
  T.ok("in a cell, the screen is shut, the card is still checked", H.visit == nil and my.card ~= nil and seen.paying == true and next(seen.basket) ~= nil, tostring(my.card))
  bank = 5000 - price T.till(4000, function() return my.card == nil end) T.wait(60)
  T.ok("the bank books it: handed over once, paid once, nothing owed", my.card == nil and next(seen.basket) == nil and seen.receipt ~= nil and bank == 5000 - price and H.till.owed() == 0 and T.told(a.name), T.notices())
  T.emit("custody", {on = false})
end)

T.case("the game saved right after the bank booked: what is not in that save comes back", function()
  start()
  local bank = 5000
  T.fakeVh("bank", function() return bank end) T.fakeVh("bank_take", function(n) bank = bank - n return true, "ok" end) T.fakeVh("bank_add", function(n) bank = bank + n return true end)
  open("bank", "Test Bank")
  local before = T.purse()
  H.teller.take(100, true) T.till(6000, function() return T.purse() == before + 100 and my.proof ~= nil end)
  T.ok("a withdrawal: the notes are there", T.purse() == before + 100 and bank == 4900 and my.proof ~= nil, "$" .. T.purse() .. ", account " .. bank)
  T.need("H").till.loaded() T.till(6000, function() return my.proof == nil end) T.wait(500)
  T.ok("loaded, and they are there too: nothing more", T.purse() == before + 100 and my.proof == nil, "$" .. T.purse())
  H.teller.take(100, true) T.wait(3000)
  T.purse(before + 100)                            -- the save holds the booking and not the notes
  T.need("H").till.loaded() T.till(9000, function() return T.purse() == before + 200 and my.proof == nil end)
  T.ok("loaded, and they are missing: they come back once", T.purse() == before + 200 and my.proof == nil, "$" .. T.purse())
  T.wait(3000) T.ok("and only once", T.purse() == before + 200, "$" .. T.purse())
end)

T.case("supermarket: shelves, basket, till", function()
  start()
  local ok, why = open("market", "Test Market")
  T.ok("open", ok, tostring(why))
  local p = H.view("")
  T.ok("shelves by group", #p.groups >= 3, #p.groups .. " groups")
  local apple = vh.joaat("sample_apple")
  local line, path
  for i in ipairs(p.groups) do for _, x in ipairs(H.view("g" .. i)) do if type(x) == "table" and x.picture == apple then line, path = x, "g" .. i end end end
  if not line then for i in ipairs(p.groups) do for _, x in ipairs(H.view("g" .. i)) do if not line and type(x) == "table" and x.picture then line, path = x, "g" .. i end end end end
  T.ok("the game's goods with name and price", line ~= nil and line.text ~= "" and line.price >= 1, line and line.text .. " $" .. line.price)
  local hash, had = line.picture, T.bag(line.picture) or 0
  line.on_count(3)
  press("g1", "Sandwich")
  p = H.view("")
  T.ok("the basket", #p.basket.lines == 2 and p.basket.total == H.money(line.price * 3 + 5), p.basket.total)
  p.basket.pay() T.wait(200)
  T.ok("paid to the dollar", select(1, T.purse()) == 1000 - line.price * 3 - 5, "$" .. T.purse())
  T.ok("three in the bag", (T.bag(hash) or 0) - had == 3, tostring(T.bag(hash)))
  local k, f = T.sent("fed")
  T.ok("the sandwich is eaten here: Needs hears it", k == 1 and math.abs(f.food - .3) < .01 and f.kind == "snack", k .. " times")
  local e, x = T.sent("expense")
  T.ok("Economy hears of it once, without tax", e == 1 and x.sum == line.price * 3 + 5 and x.from == "shops", e .. " times")
  T.ok("a receipt", type(H.view("").receipt) == "table" and #H.view("").receipt.lines == 2)
  T.purse(2, 0)
  item(H.view("g1"), "Sandwich").on()
  T.ok("not enough money: the till says it before", H.view("").basket.why == "Not enough money", tostring(H.view("").basket.why))
  H.view("").basket.pay() T.wait(100)
  T.ok("and nothing is given", select(1, T.purse()) == 2 and T.sent("fed") == 1 and says() ~= "", says())
end)

T.case("what cannot be given is paid back", function()
  start()
  open("market") H.view("")
  local a
  for _, x in ipairs(H.visit.stock) do if x.hash and not a then a = x end end
  T.fakeVh("give_item", function() return false, "the bag is full" end)
  H.visit.basket[a.id] = 2 H.goods.pay(H.visit) T.wait(3000)
  T.ok("the bag refuses: the money is back", select(1, T.purse()) == 1000, "$" .. T.purse())
  local count = 4
  T.fakeVh("give_item", function() return true end)
  T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 7) T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", function() return count end)
  H.visit.basket[a.id] = 2 H.pace = 300 T.later(function() H.pace = 4000 end) H.goods.pay(H.visit) T.wait(200) count = 5 T.till(7000, function() return select(1, T.purse()) == 1000 - a.price end)
  T.ok("one of two came: one is paid back", select(1, T.purse()) == 1000 - a.price, "$" .. T.purse() .. ", one costs $" .. a.price)
  T.toggle("Things can be sold out", true)
  H.visit.stock[1].gone = true
  T.ok("sold out says so", H.goods.lock(H.visit, H.visit.stock[1]) == "Sold out today")
end)

T.case("restaurant, snack bar and bar", function()
  start(20)
  open("food", "Test Diner")
  press("g2", "Steak") press("g4", "Glass of wine") H.view("").basket.pay() T.wait(100)
  local k, f = T.sent("fed")
  T.ok("a meal with wine", k == 1 and f.food == .8 and math.abs(f.alcohol - .1) < .01 and f.kind == "meal" and select(1, T.purse()) == 1000 - 41, "$" .. T.purse())
  T.ok("good for the nerves", T.sent("calm") == 1)
  open("snack", "Test Stand") T.mark() press("g1", "Hot dog") H.view("").basket.pay() T.wait(100)
  T.ok("a hot dog is fast food", select(2, T.sent("fed")).kind == "fast")
  open("bar", "Test Bar") T.mark()
  T.emit("body", {on = true, drunk = 30, blood = 0, dirt = 5}) T.wait(50)      -- as Needs sends it: 0 to 100
  T.ok("one beer earlier is no reason", item(H.view("g2"), "Draught beer").lock == nil, tostring(item(H.view("g2"), "Draught beer").lock))
  T.emit("body", {on = true, drunk = 70}) T.wait(50)
  local beer = item(H.view("g2"), "Draught beer")
  T.ok("very drunk: no beer, but water", beer.lock ~= nil and beer.lock:find("enough", 1, true) ~= nil and item(H.view("g1"), "Water").lock == nil, tostring(beer.lock))
  T.toggle("Nobody serves the very drunk", false)
  T.ok("the rule can be switched off", item(H.view("g2"), "Draught beer").lock == nil)
  T.emit("body", {on = true, drunk = 0}) T.wait(50)
  T.toggle("Nobody serves the very drunk", true)
  item(H.view("g3"), "Whisky").on_count(3) H.view("").basket.pay() T.wait(100)
  T.ok("three whiskies at once are refused", T.sent("fed") == 0 and says():find("too much", 1, true) ~= nil, says())
  T.toggle("Alcohol is sold", false) open("bar", "Test Bar")
  local any = false
  H.view("") for _, a in ipairs(H.visit.stock) do any = any or a.alcohol ~= nil end
  T.ok("no alcohol at all with the switch off", not any and #H.visit.stock > 3, #H.visit.stock .. " things")
end)

T.case("pharmacy", function()
  start()
  open("pharmacy", "Test Pharmacy") H.view("")
  press("g1", "Cold medicine") H.view("").basket.pay() T.wait(100)
  local k, m = T.sent("medicine")
  T.ok("cold medicine helps at once", k == 1 and m.cold == 24 and select(1, T.purse()) == 975, k .. " times")
  local pills = {id = "3ADCAB33", hash = 0x3ADCAB33, name = "Painkillers", price = 12, group = "Health"}
  for i = #H.visit.stock, 1, -1 do if H.visit.stock[i].hash == pills.hash then table.remove(H.visit.stock, i) end end table.insert(H.visit.stock, pills)
  H.visit.basket[pills.id] = 2 H.goods.pay(H.visit) T.wait(200)
  T.ok("two packs a day, not more", T.bag(0x3ADCAB33) == 2 and (H.goods.lock(H.visit, pills) or ""):find("tomorrow", 1, true) ~= nil, tostring(H.goods.lock(H.visit, pills)))
  T.toggle("Medicine only in small amounts", false)
  T.ok("the rule can be switched off", H.goods.lock(H.visit, pills) == nil)
  -- in the game the money for what never came is on its way for some seconds: it must not arrive in the case after this one (seen 2026-12-25)
  T.till(30000, function() return H.goods.waiting() == 0 and #my.owed == 0 end)
end)

T.case("electronics and the bargain finder", function()
  start()
  open("electronics", "Test Gadgets")
  press("g1", "Bargain finder") H.view("").basket.pay() T.wait(100)
  T.ok("bought once, and yours", my.gadgets.finder == true and select(1, T.purse()) == 940 and item(H.view("g1"), "Bargain finder").lock == "You have it already", "$" .. T.purse())
  T.ok("written down for an older save", #H.receipts.list >= 1 and H.receipts.list[#H.receipts.list].kind == "gadget")
  H.leave() T.toggle("Specials of the day", true)
  local list = {} for i = 1, 60 do list[i] = place("food", "Diner " .. i, i * 1.5) end around(list) T.wait(100)
  local text = T.says("Specials around you")
  T.ok("the specials around you", text:find("$", 1, true) ~= nil and text:find("Diner", 1, true) ~= nil, text)
end)

T.case("the people remember", function()
  start()
  local _, _, s = open("food", "Test Diner")
  local m = H.people.of(s)
  T.ok("the first visit", m.visits == 1 and m.angry == 0)
  local before = m.like
  press("talk", "How is your day?") T.ok("a word is liked", m.like == before + 2 and #says() > 5, says())
  press("talk", "How is your day?") T.ok("once a visit", m.like == before + 2)
  press("talk", "Leave a tip") T.ok("a tip", select(1, T.purse()) == 995 and m.like == before + 6)
  m.visits, m.like, m.usual = 9, 80, "Steak" open("food", "Test Diner")
  T.ok("regulars pay a little less", H.people.factor(H.visit) == .95 and item(H.view("g2"), "Steak").price == 30, tostring(item(H.view("g2"), "Steak").price))
  m.stamps = 10 press("g2", "Steak") H.view("").basket.pay() T.wait(100)
  T.ok("a full stamp card: $10 off, and a new one", select(1, T.purse()) == 995 - 20 and m.stamps <= 1, "$" .. T.purse() .. ", " .. m.stamps .. " stamps")
  T.ok("what you spent here is on the page", item(H.view("talk"), "Spent here so far") ~= nil and item(H.view("talk"), "Spent here so far").right == H.money(m.spent) and m.spent == 20 and item(H.view("talk"), "Spent here so far").sub == "Visits: 9", tostring(m.spent))
  press("talk", "Tell them what you think")
  T.ok("an insult: angry", m.angry == 1 and H.people.factor(H.visit) == 1.15, tostring(m.angry))
  H.leave() T.emit("deed", {what = "shooting", points = -6, from = "tests", at = {x = at.x, y = at.y, z = at.z}}) T.wait(100)
  T.ok("a shooting at the shop: nobody serves you", m.angry == 3)
  open("food", "Test Diner")
  local p = H.view("")
  T.ok("the page says so, and how to put it right", p[1].text == "You are not served here" and item(p, "Say sorry").right == "$540" and p.basket == nil, p[1].text)
  press("", "Say sorry") T.wait(50)
  T.ok("paid and forgotten", m.angry == 0 and select(1, T.purse()) == 975 - 540 and H.view("").basket ~= nil, "$" .. T.purse())
  m.angry, m.till = 2, S.day() H.people.of(s)
  T.ok("time heals as well", m.angry == 1 and m.till > S.day())
  T.fakeVh("aimed_entity", function() return S.me() end) T.fake("WEAPON::IS_PED_ARMED", true) m.angry = 0 T.mark()
  H.people.left(H.visit, "danger")
  T.ok("a weapon at the counter is not forgotten", m.angry == 3 and select(2, T.sent("deed")).what == "threat" and T.sent("news") == 1)
  m.angry, m.why = 0, nil T.emit("deed", {what = "murder", from = "test", at = {x = at.x, y = at.y, z = at.z}}) T.wait(60) p = H.view("")
  T.ok("somebody killed at the counter is remembered, in words of ours", m.angry == 3 and p[1].sub == "They remember: somebody was killed", tostring(m.why) .. ", " .. tostring(p[1].sub))
  T.toggle("People remember you", false)
  T.ok("switched off: everybody is served the same", H.people.factor(H.visit) == 1 and H.view("").basket ~= nil)
end)

T.case("how you look, as Needs tells it", function()
  start()
  local function hello(b) T.emit("body", b) T.wait(50) open("market", "Test Market") return says() end
  local function rough(text) return text:find("dripping", 1, true) ~= nil or text:find("tap out the back", 1, true) ~= nil end
  local function tipsy(text) return text:find("Mind the shelf", 1, true) ~= nil or text:find("Hold on to the counter", 1, true) ~= nil end
  local text = hello({drunk = 3, blood = 5, dirt = 10}) T.ok("almost clean and sober: a plain hello", not rough(text) and not tipsy(text), text)
  text = hello({drunk = 39, blood = 40, dirt = 70}) T.ok("just below: still plain", not rough(text) and not tipsy(text), text)
  text = hello({drunk = 0, blood = 41, dirt = 0}) T.ok("bleeding", rough(text), text)
  text = hello({drunk = 0, blood = 0, dirt = 71}) T.ok("filthy", rough(text), text)
  text = hello({drunk = 40, blood = 80, dirt = 80}) T.ok("drunk is seen first", tipsy(text), text)
  T.emit("body", {drunk = 0, blood = 0, dirt = 0}) T.wait(50)
end)

T.case("what the map calls a shop: only food and drink is ours", function()
  for _, s in ipairs{"247 - Hamlet", "XYZ Market", "Vetiver Minimarket", "Rico's Convenience Store", "Uncle Jack's Liquor", "LTD Food Mart", "RON Stop'N'Snack", "Huck's Pump N Go", "Morales Grocery", "Corner shop"} do
    T.ok(s, H.feeds(s) == true) end
  for _, s in ipairs{"Arts & Antiques", "A&L Surf Mart", "Mart Nouveau", "Creative Market", "Podium Sports", "Mary's Books", "Kanu Kanu Furniture", "Marie Jewelry Shop", "Evergreen Mall", "Smoke Records"} do
    T.ok(s .. ": none of ours", H.feeds(s) == false) end
end)

T.case("a storm", function()
  start()
  T.later(function() T.emit("storm_state", {state = "over", name = "storm", level = 2}) T.wait(50) end)
  local function closed(kind) local ok, why = open(kind, "Test " .. kind) return ok ~= true and tostring(why):lower():find("closed", 1, true) ~= nil, tostring(why) end
  T.emit("storm_state", {state = "warning", name = "storm", level = 2}) T.wait(50)
  T.ok("a warning: they serve you and say so", open("market", "Test Market") == true and (says():find("storm", 1, true) or says():find("get home", 1, true)) ~= nil, says())
  T.emit("storm_state", {state = "on", name = "storm", level = 2}) T.wait(50)
  T.ok("it begins while you stand there: finish and go", H.visit ~= nil and says():find("lock up", 1, true) ~= nil, says()) H.leave()
  T.ok("the market is shut", closed("market")) T.ok("the bank, too", closed("bank"))
  T.ok("the pharmacy is not", open("pharmacy", "Test Pharmacy") == true, says()) T.ok("nor the machine in the wall", open("atm", "Test Machine") == true)
  local s around({place("shop", "Test Market")}) for _, q in ipairs(H.places()) do if q.kind == "market" then s = q end end
  T.ok("in the game's own shop you are inside already", H.enter(H.BY.market, s, "shop_menu") == true, says()) H.leave()
  T.toggle("They close in a storm", false) T.ok("switched off: open as ever", not closed("market")) T.toggle("They close in a storm", true) H.leave()
  T.ok("and shut again", closed("market"))
  T.emit("storm_state", {state = "over", name = "storm", level = 2}) T.wait(50) T.ok("over: open", open("market", "Test Market") == true and says():find("storm", 1, true) == nil, says())
  T.part("storm") T.wait(100) T.emit("storm_state", {state = "on", name = "storm", level = 2}) T.wait(50) T.ok("told while Storm season runs", closed("market"))
  T.need("switchPart", "@better-life/main.lua")("storm", false) T.wait(300) T.ok("Storm season is switched off in the middle: open again", not closed("market"), says())
end)

T.case("the gun shop", function()
  start()
  T.purse(8000, 0)
  local owned, ammo, given = {}, 10, 0
  T.fakeVh("give_weapon", function(_, key) given = given + 1 owned[key] = not G.lost return true end)
  T.fake("WEAPON::HAS_PED_GOT_WEAPON", function(_, key) return owned[key] == true end)
  T.fake("WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON", 77) T.fake("WEAPON::GET_PED_AMMO_BY_TYPE", function() return ammo end)
  T.fake("WEAPON::SET_PED_AMMO_BY_TYPE", function(_, _, n, why) if not G.full and why == 0xBC9403C8 then ammo = math.min(n, G.most or 9999) end end) T.fake("WEAPON::GET_MAX_AMMO_IN_CLIP", 15)
  open("gun", "Test Guns") H.visit.place.key = "gun@test"
  local p = H.view("g1")
  local gun = item(p, "Klose K17")
  T.ok("the case: a picture, a price, what the magazine holds", gun.picture == 0x5875B5DC and gun.price >= 330 and gun.bars[1][1] == "Magazine", "$" .. gun.price)
  gun.on() T.wait(300)
  local k, q = T.sent("gun_buy")
  T.ok("the law is asked first", k == 1 and q.key == 0x5875B5DC and q.class == "Pistol" and given == 0 and select(1, T.purse()) == 8000, k .. " times")
  T.emit("gun_buy_answer", {key = q.key, ok = false, why = "No gun card"}) T.wait(100)
  T.ok("refused: the reason, no money", says() == "No gun card" and select(1, T.purse()) == 8000 and item(H.view("g1"), "Klose K17").lock == "No gun card", says())
  item(H.view("g1"), "Girardi ES9").on() T.emit("gun_buy_answer", {key = 0x362C337E, ok = false, why = "First gun", wait = 3}) T.wait(100)
  T.ok("a waiting time: put aside, with a date", says():find("3 days", 1, true) ~= nil and (item(H.view("g1"), "Girardi ES9").lock or ""):find("put aside", 1, true) ~= nil and T.sent("date_add") == 1, says())
  my.hold = {} H.visit.no = {} T.mark()
  item(H.view("g1"), "Klose K17").on() T.emit("gun_buy_answer", {key = 0x5875B5DC, ok = true}) T.wait(200)
  T.ok("allowed: paid and handed over", given == 1 and select(1, T.purse()) == 8000 - gun.price and item(H.view("g1"), "Klose K17").lock == "You have one already", "$" .. T.purse())
  local left = T.purse() G.lost = true
  item(H.view("g1"), "Girardi ES18").on() T.wait(1300)
  T.ok("nobody answers: allowed after a second", given == 2 and select(1, T.purse()) < left, given .. " given")
  T.till(9000, function() return select(1, T.purse()) == left end)
  T.ok("it never arrived: the money is back", select(1, T.purse()) == left, "$" .. T.purse())
  G.lost = nil
  press("ammo", "For the Klose K17") T.wait(1000)
  T.ok("a box of ammunition: 50 more", ammo == 60 and select(1, T.purse()) == left - 12, ammo .. " rounds, $" .. T.purse())
  T.ok("never into the magazine", T.called("WEAPON::SET_AMMO_IN_CLIP") == 0)
  G.full = true T.mark() press("ammo", "For the Klose K17") T.till(6000, function() return says():find("carry more", 1, true) ~= nil and select(1, T.purse()) == left - 12 end) G.full = nil
  T.ok("full pockets: paid back", ammo == 60 and select(1, T.purse()) == left - 12, "$" .. T.purse() .. ", " .. says())
  G.most = 85 press("ammo", "For the Klose K17") T.till(6000, function() return ammo == 85 and select(1, T.purse()) == left - 18 end) G.most = nil
  T.ok("half of the box fits: half of it is paid back", ammo == 85 and select(1, T.purse()) == left - 18, ammo .. " rounds, $" .. T.purse())
  T.emit("gun_law", {classes = {own = "none"}, ban = {left = 9, why = "a verdict"}}) T.wait(50)
  T.ok("a ban: every gun is locked with its reason, a knife is not", (item(H.view("g1"), "Girardi ES18").lock or ""):find("a verdict", 1, true) ~= nil and item(H.view("g" .. #H.view("").groups - 1), "Hunting Knife").lock == nil)
  T.emit("gun_law", {classes = {}})
end)

T.case("the pawn shop", function()
  start()
  local bag = {}
  local list = {{hash = 11, name = "Gold ring"}, {hash = 12, name = "Radio"}}
  bag[11], bag[12] = 2, 1
  T.fakeVh("goods", function(g) return g == "valuables" and {list[1]} or g == "loot" and {list[2]} or {} end)
  T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 7) T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", function(_, id) return bag[id] or 0 end)
  T.fakeVh("take_item", function(id, c) if not G.keeps then bag[id] = bag[id] - c end return true end) T.fakeVh("give_item", function(id, c) bag[id] = bag[id] + c return true end)
  open("pawn", "Test Pawn")
  local ring = item(H.view(""), "Gold ring")
  T.ok("what is in the bag, with an offer", ring ~= nil and ring.right:sub(1, 1) == "$" and item(H.view(""), "Radio").tag == "Hm", ring and ring.right)
  local offer = tonumber((ring.right:gsub("[$,]", "")))
  press("t11", "Sell it") T.till(6000, function() return bag[11] == 1 and select(1, T.purse()) == 1000 + offer end) T.wait(100)
  T.ok("sold: out of the bag, into the wallet", bag[11] == 1 and select(1, T.purse()) == 1000 + offer, "$" .. T.purse())
  local k, inc = T.sent("income") T.ok("income for Economy", k == 1 and inc.kind == "sale" and inc.sum == offer, k .. " times")
  T.ok("kept for five days, as it always was", item(H.view("t11"), "Pawn it for five days") ~= nil and H.cfg.keep == 5 and H.cfg.trouble == 25 and H.cfg.fuelbill == true, tostring(H.cfg.keep))
  T.slide("A pawnbroker keeps a thing for", 9) T.mark()
  local had = T.purse() press("t11", "Pawn it for 9 days") T.till(6000, function() return #my.pledges == 1 and T.sent("date_add") == 1 and select(1, T.purse()) > had end) T.wait(100)
  local loan = select(1, T.purse()) - had
  T.ok("pawned: money now, the ring later", bag[11] == 0 and loan > 0 and #my.pledges == 1 and T.sent("date_add") == 1, "$" .. loan)
  T.ok("the setting says nine days: kept for nine, and they say so", #my.pledges == 1 and my.pledges[1].till == S.day() + 9 and says():find("keep it for 9 days", 1, true) ~= nil, says())
  T.slide("A pawnbroker keeps a thing for", 5)
  T.ok("the setting back at five: what is kept already keeps its day", #my.pledges == 1 and my.pledges[1].till == S.day() + 9)
  press("", "Fetch: Gold ring") T.wait(300)
  T.ok("fetched for 15 % more", bag[11] == 1 and #my.pledges == 0 and select(1, T.purse()) == had + loan - math.floor(loan * 1.15 + .5), "$" .. T.purse())
  T.ok("what looks stolen brings a question", item(H.view("t12"), "Sell it") == nil and item(H.view("t12"), "I found it") ~= nil)
  T.mark() press("t12", "That is my business") press("t12", "Sell it") T.till(6000, function() return T.sent("offence") == 1 and T.sent("income") > 0 end)
  T.ok("written into the book: an offence", T.sent("offence") == 1 and select(2, T.sent("offence")).grade == 1 and select(2, T.sent("income")).kind == "dirty")
  bag[12] = 1 H.visit.bag, H.visit.story = nil, "true" T.mark() press("t12", "Sell it") T.till(6000, function() return bag[12] == 0 and T.sent("income") > 0 end) T.wait(100)
  T.ok("the truth: no offence", T.sent("offence") == 0 and bag[12] == 0)
  G.keeps = true local money = T.purse() H.visit.bag = nil press("t11", "Sell it") T.till(15000, function() return says():find("did not come out", 1, true) end) G.keeps = nil
  T.ok("the game keeps it: nothing is paid", bag[11] == 1 and T.purse() == money and says():find("did not come out", 1, true) ~= nil, says())
  my.pledges = {{no = 9, hash = 11, name = "Gold ring", sum = 5, till = S.day() - 1, key = "x"}} T.till(6000, function() return #my.pledges == 0 end) T.wait(60)
  T.ok("not fetched in time: gone, and it says so", #my.pledges == 0 and T.told("not fetched in time"))
end)

T.case("the bank counter with Economy", function()
  start()
  open("bank", "Test Bank")
  T.ok("without Economy: grey, with the reason", item(H.view(""), "Loan").why == "Needs the Economy part" and H.view("loan")[1].text == "Needs the Economy part.")
  T.ok("cash at the counter works all the same", item(H.view("cash"), "Take out $100").why == nil)
  T.mark() T.wait(4200) H.view("") local asked = T.sent("bank_ask") T.ok("it asks, once in four seconds", asked == 1 or asked == 2, asked .. " times")
  local info = {loan = nil, limit = 1000, rate = .02, offers = {500, 1000, 2500}, savings = {id = "savings", sum = 300}, bills = {{id = 4, from = "County", what = "Property tax", left = 80, tax = true}}, frozen = 0, score = 600}
  T.emit("bank", info) T.wait(50)
  T.ok("above the score: a reason", (item(H.view("loan"), "Borrow $2,500").why or ""):find("score", 1, true) ~= nil)
  press("loan", "Borrow $500")
  local k, d = T.sent("bank_do") T.ok("the loan is Economy's to give", k == 1 and d.act == "borrow" and d.sum == 500 and select(2, T.purse()) == 5000)
  T.emit("bank_done", {id = d.id, ok = true}) T.wait(50) T.ok("done, and in the book", #my.book == 1 and says():find("Sign here", 1, true) ~= nil, says())
  press("bills", "Property tax") k, d = T.sent("bank_do") T.ok("a tax bill", d.act == "pay" and d.of == 4 and d.sum == 80)
  T.emit("bank_done", {id = d.id, ok = false, why = "Not now"}) T.wait(50) T.ok("a no has its reason", says() == "Not now")
  press("save", "Put $100 aside") T.ok("savings", select(2, T.sent("bank_do")).act == "save") T.wait(3200)
  T.ok("no answer: it says so", says():find("does not answer", 1, true) ~= nil, says())
  info.loan = {left = 420, days = 6} T.emit("bank", info) T.wait(50) press("loan", "Pay all of it back") T.ok("pay it back", select(2, T.sent("bank_do")).act == "repay" and select(2, T.sent("bank_do")).sum == 420)
  press("card", "Silver card") T.wait(100) T.ok("a better card: more a day at the machine", my.cardAt == 2 and select(1, T.purse()) == 950, "$" .. T.purse())
  T.toggle("The cash machine has a daily limit", true) my.out = nil T.ok("ten thousand", item(H.view("card"), "Silver card").right == "$10,000")
  info.frozen = 2 T.emit("bank", info) T.wait(50) T.ok("a frozen account gives nothing", (item(H.view("cash"), "Take out $100").why or ""):find("frozen", 1, true) ~= nil)
  T.emit("bank", {frozen = 0})
end)

T.case("the bank counter and the real Economy", function()
  start()
  T.purse(1000, 5000)
  T.part("economy") T.wait(1500)
  open("bank", "Test Bank") T.wait(300)
  H.teller.again() T.wait(300)
  -- What the counter shows comes from Economy, and Economy books a moment after the money has moved.
  local function shows(page, name, right)
    return T.till(9000, function() H.teller.again() T.wait(300) local x = item(look(page), name) return (x and (right == nil or x.right == right)) or (not x and right == false) end)
  end
  if not H.teller.known() then return T.skip("Economy answers", "Economy does not know \"bank_ask\" yet") end
  press("loan", "Borrow $500") T.wait(500)
  T.ok("a loan: cash in the wallet, and the debt", select(1, T.purse()) == 1500 and item(look("loan"), "Still to pay back").right == "$500", "$" .. T.purse() .. ", " .. says())
  press("loan", "Pay all of it back") T.wait(500)
  T.ok("paid back", select(1, T.purse()) == 1000 and item(look("loan"), "Borrow $500") ~= nil, "$" .. T.purse())
  T.emit("bill", {from = "County", what = "Test bill", amount = 80}) shows("bills", "Test bill")
  press("bills", "Test bill") T.till(6000, function() return select(2, T.purse()) == 4920 and says():find("Paid", 1, true) end)
  T.ok("a bill, from the account", select(2, T.purse()) == 4920 and says():find("Paid", 1, true) ~= nil, "$" .. select(2, T.purse()) .. ", " .. says())
  -- Until the bill is off the list, savings wait.
  shows("bills", "Test bill", false) press("save", "Put $100 aside") T.till(6000, function() return select(2, T.purse()) == 4820 end) shows("save", "Savings account", "$100")
  T.ok("into savings", select(2, T.purse()) == 4820 and item(look("save"), "Savings account").right == "$100", "$" .. select(2, T.purse()) .. ", " .. says())
  press("save", "Take $100 back") T.till(6000, function() return select(2, T.purse()) == 4920 end) shows("save", "Savings account", "$0")
  T.ok("and out again", select(2, T.purse()) == 4920 and item(look("save"), "Savings account").right == "$0", "$" .. select(2, T.purse()) .. ", " .. says())
end)

T.case("every page of every counter fits the screen", function()
  start()
  local n, signs, told, tell, made = 0, {}, {}, host.screen, T.need("screens")
  for id in pairs(made) do made[id] = nil end      -- every window is told to the menu again, with the symbol it has from now on
  T.fakeVh("screen", function(spec) local key = tell(spec) if key then told[key] = spec.icon end return key end)
  for _, k in ipairs(H.KINDS) do if not k.shut then
    open(k.id, "Test " .. k.id) T.wait(100)
    local sign = H.visit and told[H.visit.screen] if sign ~= k.icon then signs[#signs + 1] = k.id .. " with " .. tostring(sign) end
    local seen, todo = {}, {""}
    while #todo > 0 do
      local path = table.remove(todo)
      if not seen[path] then
        seen[path] = true n = n + 1
        local p = look(path)
        for _, i in ipairs(p) do if type(i) == "table" and i.open then todo[#todo + 1] = i.open end end
        for _, g in ipairs(p.groups or {}) do if g.open then todo[#todo + 1] = g.open end end
      end
    end
    H.leave() T.wait(50)
  end end
  T.ok("each kind has its own symbol", #signs == 0, table.concat(signs, ", "))
  T.ok("nothing is refused or cut off", n > 40, n .. " pages")
end)

T.case("the hotel", function()
  start(21)
  T.fakeVh("dim", function() end)
  local _, _, s = open("hotel", "Test Palace")
  item(H.view(""), "Nights").on(1)
  local row = item(H.view(""), "Small room")
  T.ok("two nights", item(H.view(""), "Nights").right == "2" and row.right == H.money(H.desks.night(s, {factor = 1}) * 2), row.right)
  row.on() T.wait(100)
  T.ok("paid, and a key", my.room ~= nil and my.room.till == S.day() + 2 and select(1, T.purse()) == 1000 - H.desks.night(s, {factor = 1}) * 2, "$" .. T.purse())
  T.ok("breakfast is in the morning", (item(H.view(""), "Breakfast").why or "") ~= "")
  press("", "Have a shower") T.ok("a shower", T.sent("washed") == 1)
  T.mark() T.fake("CLOCK::ADD_TO_CLOCK_TIME", function(h) G.hour = (G.hour + h) % 24 end) T.fake("CLOCK::SET_CLOCK_TIME", function() end)
  press("", "Sleep until the morning") T.till(10000, function() return T.sent("slept") == 1 and G.hour == 7 and H.visit == nil end)
  local k, z = T.sent("slept")
  T.ok("whoever is with you hears it before the dark", T.sent("going_home") == 1 and select(2, T.sent("going_home")).how == "sleep")
  T.ok("ten hours of sleep", k == 1 and math.abs(z.hours - 8.5) < .01 and z.place == "bed" and G.hour == 7 and H.visit == nil, k .. " times, now " .. G.hour)
  my.room.fed = S.day() - 1 open("hotel", "Test Palace") T.mark() press("", "Breakfast")
  T.ok("breakfast, once", T.sent("fed") == 1 and item(H.view(""), "Breakfast").why == "You had yours already")
  H.leave() my.room.till = S.day() - 1 T.till(6000, function() return my.room == nil end) T.wait(60)
  T.ok("the time is over: it says so", my.room == nil and T.told("is over"))
end)

T.case("a hire car", function()
  start()
  local car, body, gone = S.me(), 1, false
  local spot = {x = at.x, y = at.y, z = at.z}
  T.fakeVh("road_near", function(p) return {x = p.x + 12, y = p.y, z = p.z}, 0 end) T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("nearby_people", function() return {} end)
  T.fakeVh("find_model", function(name) return #name + 1000 end) T.fakeVh("spawn_vehicle", function(key) G.model = key return not G.none and car or nil end)
  T.fakeVh("marker_add_for", function() return 5 end) T.fakeVh("marker_remove", function() end) T.fakeVh("marker_name", function() end) T.fakeVh("marker_colour", function() end)
  T.fakeVh("delete", function() gone = true end) T.fakeVh("release", function() gone = true end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return body end) T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", 1.0) T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return nil end) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  for _, f in ipairs({"ENTITY::SET_ENTITY_COORDS", "ENTITY::SET_ENTITY_HEADING", "VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", "ENTITY::FREEZE_ENTITY_POSITION"}) do T.fake(f, function() end) end
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return spot end)
  T.fake("PATHFIND::IS_POINT_ON_ROAD", false)
  open("rental", "Test Hire")
  T.emit("licence", {kinds = {car = "none"}}) T.wait(50)
  T.ok("no licence: a reason and where to go", (item(H.view(""), "'85 Blista").why or ""):find("driving school", 1, true) ~= nil, tostring(item(H.view(""), "'85 Blista").why))
  T.emit("licence", {kinds = {car = "valid"}}) T.wait(50)
  local row = item(H.view(""), "'85 Blista") T.ok("a price and a deposit", row.price == 35 and row.sub:find("$250", 1, true) ~= nil and row.why == nil, tostring(row.price))
  G.none = true row.on() T.till(6000, function() return says():find("no room for the car", 1, true) ~= nil and select(1, T.purse()) == 1000 end)
  T.ok("no car can be brought: all of it comes back", my.rent == nil and select(1, T.purse()) == 1000, "$" .. T.purse())
  G.none = nil row.on() T.till(9000, function() return my.rent ~= nil and T.sent("date_add") == 1 end)
  T.ok("it stands at the road", my.rent ~= nil and select(1, T.purse()) == 1000 - 35 - 250 and T.sent("date_add") == 1, "$" .. T.purse() .. ", " .. T.says("Your hire car"))
  T.ok("one at a time", item(H.view(""), "Give it back") ~= nil)
  body = .8 T.ok("damage counts", H.desks.bill(my.rent, car) == 75, tostring(H.desks.bill(my.rent, car)))
  my.rent.due = S.day() - 1 T.ok("a late day costs double", select(2, H.desks.bill(my.rent, car)) == 70)
  T.mark() press("", "Give it back") T.till(6000, function() return my.rent == nil and gone and select(1, T.purse()) == 1000 - 35 - 250 + 105 end)
  T.ok("the rest of the deposit is back", my.rent == nil and gone and select(1, T.purse()) == 1000 - 35 - 250 + 105, "$" .. T.purse())
  body, gone = 1, false T.purse(1000) item(H.view(""), "'85 Blista").on() T.till(9000, function() return my.rent ~= nil end) T.wait(300)
  my.rent.due = S.day() - 3 T.mark() T.wait(2600)
  T.ok("three days late: reported, and it says so", my.rent == nil and T.sent("offence") == 1 and T.told("reported the car"), T.notices())
  T.ok("and they do not forget", (item(H.view(""), "'85 Blista") and item(H.view(""), "'85 Blista").why or H.view("")[1].text) ~= nil and H.people.of(H.visit.place).lost > S.day())
  T.purse(1000) H.people.of(H.visit.place).lost, H.people.of(H.visit.place).angry = nil, 0 item(H.view(""), "'85 Blista").on() T.till(9000, function() return my.rent ~= nil end) T.wait(300)
  local hired = my.rent.at G.hour = G.hour - 3 T.till(7000, function() return my.rent.at < hired end)
  T.ok("the clock set back by hand, the car still there: the hire moves along", my.rent ~= nil and my.rent.at == hired - 180, tostring(my.rent and my.rent.at - hired))
  T.fake("ENTITY::DOES_ENTITY_EXIST", false) T.till(30000, function() return my.rent == nil and select(1, T.purse()) == 965 end)
  T.ok("the car is gone after a load: the deposit comes back, nobody is punished", my.rent == nil and select(1, T.purse()) == 965, "$" .. T.purse())
  my.rent = {no = 1, model = "blista", name = "'85 Blista", day = 35, deposit = 250, due = S.day() + 1, at = S.minute() + 60} T.mark()
  T.till(14000, function() return my.rent == nil end) T.wait(1200)
  T.ok("an older save, from before the hire: no money, and nobody says so", my.rent == nil and T.purse() == 965 and not T.told("Your deposit is back"), "$" .. T.purse())
  -- the deposit belongs to the one who paid it, whoever brings the car back
  local settle, owed = T.need("settle", "=desks"), my.owed
  my.rent = {no = 1, model = "blista", name = "'85 Blista", day = 35, deposit = 250, due = S.day() + 1, who = "0THER"} T.purse(100)
  settle(0, "the test")
  T.ok("brought back by the other one: the deposit waits for the one who paid it", T.purse() == 100 and #owed > 0 and owed[#owed].who == "0THER" and owed[#owed].sum == 250, "$" .. T.purse() .. ", owed " .. #owed)
  if #owed > 0 and owed[#owed].who == "0THER" then owed[#owed] = nil end
  my.rent = {no = 1, model = "blista", name = "'85 Blista", day = 35, deposit = 250, due = S.day() + 1} T.purse(100)      -- as 1.0.0 wrote it
  settle(0, "the test") T.till(3000, function() return T.purse() == 350 end)
  T.ok("a hire from before 1.1 has no name on it: back to whoever is played, as it was", T.purse() == 350, "$" .. T.purse())
end)

T.case("the pump", function()
  start()
  local v = {key = "0xCAFE", model = "test", wheel = true, still = true, far = 0, fuel = .5, dirt = .6, wax = 0, fuels = true, dirts = true}
  local got = 0
  local emit = host.emit
  T.fakeVh("emit", function(name, x)
    if name == "car_ask" then emit(name, x) return emit("car_state", v) end
    if name == "car_fill" then got = got + x.share v.fuel = math.min(1, v.fuel + x.share) end
    if name == "car_clean" then v.dirt = x.to v.wax = x.wax or 0 end
    return emit(name, x)
  end)
  T.fakeVh("units", function() return "metric" end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return G.car and S.me() or nil end)
  G.car = true T.later(function() G.car = nil end)
  local _, _, s = open("pump", "Test Fuel")
  local p = look("")
  T.ok("three grades with the price of a litre", item(p, "Regular fuel").sub == "$1.50 a litre" and item(p, "Regular fuel").right == "full: $45" and item(p, "Premium fuel") ~= nil, item(p, "Regular fuel").sub)
  press("", "Regular fuel") T.wait(3000)
  p = look("")
  T.ok("litres and sum run", item(p, "").right:match("^%$%d+%.%d%d$") ~= nil and item(p, "").text:find(" l", 1, true) ~= nil and item(p, "Stop") ~= nil, item(p, "").text .. ", " .. item(p, "").right)
  if real then T.shot("pump-running") end
  press("", "Stop")
  local d = my.debt
  T.ok("stopped: to pay what ran, not more", d ~= nil and math.abs(d.sum - got * 90) <= 1 and select(1, T.purse()) == 1000, d and "$" .. d.sum)
  T.ok("no second filling before it is paid", H.pump.fillWhy() == "Pay for the last one first")
  press("", "Pay now") T.wait(50)
  T.ok("paid at the pump", my.debt == nil and select(1, T.purse()) == 1000 - d.sum and select(2, T.sent("expense")).kind == "car", "$" .. T.purse())
  v.fuel = .93 press("", "Premium fuel") T.till(6500, function() return my.debt ~= nil and v.fuel >= .99 end) T.wait(100)
  T.ok("it stops by itself when it is full", my.debt ~= nil and v.fuel >= .99 and says():find("full", 1, true) ~= nil, says())
  H.leave() T.mark()
  local far = 0
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = at.x + far, y = at.y, z = at.z} end)
  far = 100 T.wait(1200)
  T.ok("driving off: a warning first", T.told("not paid") and T.sent("offence") == 0 and my.debt.warned == true, T.notices())
  far = 250 T.wait(1200)
  T.ok("then it is a deed: camera, offence, report", T.sent("offence") == 1 and select(2, T.sent("deed")).what == "theft" and T.sent("news") == 1 and my.debt.ran == true)
  T.wait(1500) T.ok("told once", T.sent("offence") == 1)
  far = 0 T.purse(1000) around({place("gas", "Test Fuel")}) T.till(3500, function() return T.panel() ~= nil end)
  local q = T.panel() T.ok("back at the station: settle it", q ~= nil and q.text == "Settle the fuel", q and q.text)
  open("pump", "Test Fuel") local due = H.pump.debtSum() T.ok("with something for the trouble", due == my.debt.sum + 25)
  T.slide("For the trouble, when you come back to pay", 40) T.ok("the setting says $40: that is what is asked", H.pump.debtSum() == my.debt.sum + 40, "$" .. H.pump.debtSum())
  T.slide("For the trouble, when you come back to pay", 25)
  press("", "Pay now") T.ok("settled", my.debt == nil and select(1, T.purse()) == 1000 - due and select(2, T.sent("deed")).what == "honest", "$" .. T.purse())
  v.fuel = .2 press("", "Regular fuel") T.wait(1500) v.still = false T.wait(1300)
  T.ok("the car rolls: it stops", H.pump.state() == nil and says():find("drove off", 1, true) ~= nil, says())
  v.still = true T.fakeVh("mission", function() return true end) T.wait(700)
  T.ok("a mission begins: forgotten, no thief", my.debt == nil) T.fakeVh("mission", function() return false end)
  T.toggle("Driving off without paying is a crime", false) open("pump", "Test Fuel") press("", "Regular fuel") T.wait(1500) press("", "Stop") local bill = my.debt.sum H.leave() T.mark() local w = select(2, T.purse())
  far = 250 T.wait(2500) T.ok("switched off: the card is charged, that is all", my.debt == nil and T.sent("offence") == 0 and select(2, T.purse()) == w - bill, "$" .. select(2, T.purse())) far = 0
  T.toggle("Driving off without paying is a crime", true) bill = 20 my.debt = {sum = bill, what = "x", place = {kind = "pump", name = "Test Fuel", x = 0, y = 0, z = 0, key = "elsewhere"}, at = 0} T.mark() w = select(2, T.purse())
  H.BY.pump.loaded() far = 250 T.wait(1000) T.ok("you died before you paid: the card, and no thief", my.debt == nil and T.sent("offence") == 0 and select(2, T.purse()) == w - bill, "$" .. select(2, T.purse())) far = 0
  my.debt = {sum = 20, what = "x", place = {kind = "pump", name = "Test Fuel", x = 0, y = 0, z = 0, key = "elsewhere"}, at = 0, ran = true, warned = true} H.BY.pump.loaded() T.ok("what you ran away from stays open", my.debt ~= nil and my.debt.ran) my.debt = nil T.toggle("Driving off without paying is a crime", false)
  T.purse(1000, 0) v.fuel = .3 open("pump", "Test Fuel") T.purse(10, 0) press("", "Regular fuel") T.wait(6000)
  T.ok("no more than your money is good for", my.debt.sum <= 10 and H.pump.state() == nil, "$" .. my.debt.sum) my.debt = nil
  T.purse(1000, 0) press("", "A can of fuel") T.ok("a can", my.cans == 1 and select(1, T.purse()) == 940) local f = v.fuel T.press("Fill the car from a can")
  T.ok("used: half a tank", my.cans == 0 and math.abs(v.fuel - f - .5) < .01, tostring(v.fuel))
  T.ok("snacks inside", #look("shop").groups >= 2 and item(look("g1"), "Hot dog") ~= nil)
  open("charge", "Test Charger") v.fuel = .4
  T.ok("a car without a plug", item(look(""), "Plug in").why == "This car has no plug") press("", "This car is electric")
  press("", "Plug in") T.wait(2000) H.leave() T.wait(2000)
  T.ok("it goes on while you walk away", H.pump.state() ~= nil and v.fuel > .43, string.format("%.2f", v.fuel)) H.pump.stop("Stopped")
  T.ok("kilowatt hours", my.debt.what:find("kWh", 1, true) ~= nil, my.debt.what) my.debt = nil
end)

T.case("the car wash", function()
  start()
  local v = {key = "0xCAFE", still = true, far = 0, fuel = .5, dirt = .6, wax = 0, fuels = true, dirts = true}
  local emit = host.emit
  T.fakeVh("emit", function(name, x) if name == "car_ask" then return emit("car_state", v) end if name == "car_clean" then v.dirt = x.to v.wax = x.wax or 0 end return emit(name, x) end)
  open("wash", "Test Wash")
  press("", "Foam, underbody and wax") T.wait(2000)
  T.ok("it takes its time", item(look(""), "Washing").kind == "bar" and v.dirt == .6 and select(1, T.purse()) == 955, "$" .. T.purse()) T.till(11500, function() return v.dirt == 0 and says():find("Done", 1, true) ~= nil end)
  T.ok("clean and waxed", v.dirt == 0 and v.wax == 60 and says():find("Done", 1, true) ~= nil, says())
  T.ok("a clean car is not washed", item(look(""), "Quick rinse").why == "The car is clean")
  v.dirt = .5 press("", "Foam and brushes") T.wait(1500) v.still = false T.wait(3000)
  T.ok("driven out of it: half of it back", v.dirt == .5 and select(1, T.purse()) == 955 - 25 + 13, "$" .. T.purse())
end)

T.case("switched off in the middle: what was paid and not handed over comes back", function()
  start()
  local function off() for _, k in ipairs(H.KINDS) do if k.stopped then k.stopped() end end end
  local v = {key = "0xCAFE", still = true, far = 0, fuel = .5, dirt = .6, wax = 0, fuels = true, dirts = true}
  local emit = host.emit
  T.fakeVh("emit", function(name, x) if name == "car_ask" then return emit("car_state", v) end return emit(name, x) end)
  open("wash", "Test Wash")
  press("", "Foam and brushes") T.wait(1500) off()
  T.ok("the wash", H.till.owed() == 25, H.till.owed())
  T.wait(3000) press("", "Foam and brushes") T.wait(1500) T.emit("player_spawned", {}) T.till(6500, function() return select(1, T.purse()) == 1000 end)
  T.ok("and when somebody else is played in the middle of it", select(1, T.purse()) == 1000, "$" .. T.purse())
  local spot, gone = {x = at.x, y = at.y, z = at.z}, nil
  T.fakeVh("road_near", function(p) return {x = p.x + 12, y = p.y, z = p.z}, 0 end) T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("nearby_people", function() return {} end)
  T.fakeVh("find_model", function(name) return #name + 1000 end)
  T.fakeVh("spawn_vehicle", function() vh.wait(4000) return S.me() end) T.fakeVh("delete", function() gone = "deleted" end) T.fakeVh("release", function() gone = "released" end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return nil end) T.fake("PATHFIND::IS_POINT_ON_ROAD", false)
  T.emit("licence", {kinds = {car = "valid"}})
  open("rental", "Test Hire") T.purse(1000)
  item(H.view(""), "'85 Blista").on() T.wait(1500)
  T.ok("the hire car is on its way", select(1, T.purse()) == 1000 - 285 and my.rent == nil, "$" .. T.purse())
  off() T.ok("fee and deposit", H.till.owed() == 285, H.till.owed())
  T.till(6500, function() return my.rent == nil and gone and select(1, T.purse()) == 1000 end) T.ok("and no car stays behind", my.rent == nil and select(1, T.purse()) == 1000, "$" .. T.purse())
end)

T.case("pump and wash with the real Car care", function()
  start()
  local me = S.me()
  T.fakeVh("units", function() return "metric" end)
  T.part("car-care")
  open("pump", "Test Fuel")
  local c = H.pump.car()
  T.ok("Car care answers", c ~= nil, c and "from " .. tostring(c.from))
  T.ok("without a car: a reason", c ~= nil and (c.key ~= nil or H.pump.fillWhy() == "Drive a car to it first"), tostring((H.pump.fillWhy())))
  T.ok("our prompt keeps Car care's away", me ~= nil and (T.wait(3500) or true) and T.sent("pump_here") >= 1)
end)

-- ---------------------------------------------------------------- rooms you walk into (rooms.lua)
local R = H.rooms
local function plain(p, q, most) return math.abs(p.x - q.x) + math.abs(p.y - q.y) + math.abs(p.z - q.z) < (most or 0.6) end
local function roomOf(use, plan) for _, r in ipairs(R.list) do if r.use == use and (not plan or r.plan.id == plan) then return r end end error("no room for " .. use, 2) end
-- A stand-in for the street and the room: you, the blocks, the people, the picture. What is made is a number here, and its natives are answered below
local function street()
  start()
  local w = {e = {}, n = 900000, dims = {}, look = -1, hour = 12, rain = 0, notes = {}, key = {}, note = 0, floor = true, dry = 0, me = {x = 0, y = 0, z = 0}}
  local me, own, native, has = S.me(), {}, host.native, host.has
  R.loaded() T.keep(R) R.pace, R.EYE, R.SEEN = 0, 1, 0
  own["ENTITY::GET_ENTITY_COORDS"] = function(o) return {x = o.at.x, y = o.at.y, z = o.at.z} end
  own["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"] = function(o, p) o.at = p end
  own["ENTITY::SET_ENTITY_ROTATION"] = function(o, r) o.turned = (o.turned or 0) + 1 if o.turned > (o.stiff or 0) then o.up = math.cos(r.x) end end
  own["ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS"] = function(o, p) return {x = o.at.x + p.x, y = o.at.y + p.y, z = o.at.z + p.z * (o.up or 1)} end
  own["ENTITY::SET_ENTITY_VISIBLE"] = function(o, on) o.hidden = not on end
  own["ENTITY::FREEZE_ENTITY_POSITION"] = function(o, on) o.held = on end
  own["ENTITY::DOES_ENTITY_EXIST"] = function() return true end
  own["ENTITY::IS_ENTITY_DEAD"] = function(o) return o.dead == true end
  own["PED::IS_PED_USING_SCENARIO_HASH"] = function() return true end
  T.fakeVh("native", function(name, ...)
    local e, f = (...), own[name]
    if math.type(e) ~= "integer" or e <= 900000 or e > w.n then return native(name, ...) end
    if w.e[e] and f then return f(w.e[e], select(2, ...)) end
    return nil
  end)
  T.fakeVh("has", function(name) if name == "hold_lights" then return w.lights ~= nil end return has(name) end)
  T.fakeVh("hold_lights", function(list, ms)
    if type(list) ~= "table" or #list > 16 or ms ~= nil and (ms < 1 or ms > 1000) then error("hold_lights: at most 16 lights, 1 to 1000 ms, as the menu wants it") end
    if not w.lights then return nil, "no lights" end w.lights, w.lightsFor = list, ms return true, 100, 2 end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = w.me.x, y = w.me.y, z = w.me.z} end)
  T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(_, p)
    w.me = {x = p.x, y = p.y, z = p.z - 0.1}
    if not w.floor and w.room and select(2, R.within(w.room, p)) > 0 then w.me.z = p.z - 2.5 end
  end)
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) w.held = on end)
  -- the real camera is with the real you, not with this one: then every way in tried all the other ways to look, six seconds long
  T.fake("CAM::GET_GAMEPLAY_CAM_COORD", function() return {x = w.me.x, y = w.me.y - 2, z = w.me.z + 0.5} end) T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = 0} end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function() return w.dead == true end)
  T.fake("ENTITY::GET_ENTITY_HEADING", 0.0) T.fake("ENTITY::SET_ENTITY_HEADING", function(_, h) w.way = h end) T.fake("PED::CLEAR_PED_WETNESS", function() w.dry = w.dry + 1 end)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("STREAMING::REQUEST_COLLISION_AT_COORD", nil) T.fake("PHYSICS::ACTIVATE_PHYSICS", nil) T.fake("ENTITY::SET_ENTITY_VELOCITY", nil)
  T.fake("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", nil) T.fake("PED::IS_PED_ON_FOOT", function() return w.car ~= true end) T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car and me or 0 end) T.fake("PED::IS_PED_HUMAN", true)
  T.fake("MISC::GET_RAIN_LEVEL", function() return w.rain end) T.fake("GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX", function() return w.look end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end)
  T.fake("GRAPHICS::_0xDF6B189FEBC2F881", function() w.look, w.set = w.number or 41, (w.set or 0) + 1 end) T.fake("GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH", function(s) w.strong = s end)
  T.fake("GRAPHICS::CLEAR_TIMECYCLE_MODIFIER", function() w.look = -1 end)
  T.fakeVh("find_model", function(name) return vh.joaat(name) end)
  local function make(key, p, ped) w.n = w.n + 1 w.e[w.n] = {key = key, at = p, ped = ped} w.key[key] = (w.key[key] or 0) + 1 return w.n end
  T.fakeVh("spawn_object", function(key, p) w.asks = (w.asks or 0) + 1 if not w.none then return make(key, p) end end) T.fakeVh("spawn_ped", function(key, p) return make(key, {x = p.x, y = p.y, z = p.z + 0.65}, true) end)
  T.fakeVh("delete", function(e) w.e[e] = nil return true end) T.fakeVh("release", function(e) w.e[e] = nil return true end)
  T.fakeVh("nearby_people", function() return {me} end) T.fakeVh("model_key", function() return 77 end) T.fakeVh("model_name", function() return w.who or "a_m_y_somebody_casual_00" end) T.fakeVh("story_person", function() return false end)
  T.fakeVh("dim", function(a) w.dims[#w.dims + 1] = a end)
  T.fakeVh("prompt", function(o) w.note = w.note + 1 w.notes[w.note] = o return w.note end) T.fakeVh("note_close", function(id) w.notes[id] = nil end)
  T.fakeVh("mission", function() return w.mission == true end) T.fakeVh("paused", function() return false end)
  local talk = host.talk T.fakeVh("talk", function(o) if math.type(o.ped) == "integer" then o.ped = nil end return talk(o) end)      -- somebody who is only a number here
  T.later(function() R.loaded() end)
  function w.at(r, x, y, z) w.room = r w.me = R.world(r, x, y, (z or 0) + 1) end
  function w.front(r, off) w.room = r w.me = {x = r.door.x + (off or 0), y = r.door.y, z = r.door.z + 1} end
  function w.text(what) for _, o in pairs(w.notes) do if o.text:find(what, 1, true) then return o end end end
  function w.count() local c, p = 0, 0 for _, o in pairs(w.e) do if o.ped then p = p + 1 else c = c + 1 end end return c, p end
  function w.tick() R.tick(vh.ticks()) end
  function w.till(fn, ms) return T.till(ms or 6000, function() w.tick() return fn() end) == true end
  function w.ready() return w.till(function() local a = R.now() return a ~= nil and a.ready == true end, 20000) end
  function w.isIn() local _, i, m = R.now() return i ~= nil and not m end
  function w.isOut() local _, i, m = R.now() return i == nil and not m end
  function w.use(what) local o = w.text(what) if not o then error("no prompt \"" .. what .. "\"", 2) end o.on_use() end
  function w.into(r) w.front(r) if not w.ready() then error(r.id .. ": not ready", 2) end w.use("Go in: ") if not w.till(w.isIn) then error(r.id .. ": not in", 2) end end
  return w
end

T.case("you arrive behind the door you came through", function()
  local w, r = street(), nil
  for _, q in ipairs(R.list) do local x = R.within(q, q.door) if not r and (q.use == "cafe" or q.use == "wear") and #q.plan.ways > 2 and x < -1.2 and math.abs(R.entry(q)[1] - x) < 1.2 and R.entry(q)[1] ~= q.plan.enter[1] then r = q end end      -- a door at the side
  local e, x = R.entry(r), R.within(r, r.door)
  local most = 0 for _, q in ipairs(r.plan.ways) do most = math.max(most, math.abs(e[1] - x) - math.abs(q[1] - x)) end
  T.ok("the nearest of its places", #r.plan.ways > 2 and most <= 0.05 and math.abs(e[1] - x) < 1.2, string.format("door %.2f, place %.2f", x, e[1]))
  w.into(r)
  T.ok("there you stand", plain(w.me, R.world(r, e[1], e[2], 1), 0.3))
  T.ok("and there you go out again", plain(w.text("Go outside").at, R.world(r, e[1], 1.2, 1), 0.3))
  T.ok("a door in the middle: the first place", (function() for _, q in ipairs(R.list) do if q.plan == r.plan and math.abs(R.within(q, q.door)) < 0.3 then return R.entry(q)[1] == q.plan.enter[1] end end return true end)())
end)

-- Where the camera of the real walks stands. Before 2026-12-26 it stood 0.9 m behind the front of every room: in the church that is the dark, shut
-- room before it, and the picture was white all over. And it looked for the door of the classroom at the front, but that one is at the side.
local function eye(e) return e[2] > 3 and e[2] - 0.6 or 0.9 end
local function outside(r)                        -- two places in metres of the room: the camera, and what it looks at
  local x, y = R.within(r, r.door)
  if x > r.plan.size[2] and y > 1 then return {x + 4.2, y - 1.6, 1.7}, {x - 1, y, 1.2} end
  return {x - 0.9, -4.6, 1.7}, {x, 0, 1.2}
end
T.case("the pictures are taken from where you are", function()
  R.loaded()
  local doors = 0
  for id, r in pairs(R.houses) do
    T.ok(id .. ": in the same room as you", math.abs(eye(r.plan.enter) - r.plan.enter[2]) < 0.7)
    if r.door then                                 -- court and prison bring you in themselves
      local a, b = outside(r)
      local x, y = R.within(r, r.door)
      doors = doors + 1
      T.ok(id .. ": before its door", math.sqrt((a[1] - x) ^ 2 + (a[2] - y) ^ 2) < 6 and math.sqrt((b[1] - x) ^ 2 + (b[2] - y) ^ 2) < 2, string.format("%.1f %.1f, door %.1f %.1f", a[1], a[2], x, y))
    end
  end
  T.ok("church and classroom have one", doors == 2, tostring(doors))
end)

-- Seen in the game on 2026-12-26 (question 363): three lobbies showed the lifts and a corner, and whoever works there stood with their back to you.
T.case("you see the counter, and whoever works there looks at you", function()
  local function off(a, b) return math.abs((a - b + math.pi) % (2 * math.pi) - math.pi) end
  local w, r = street(), nil
  for _, q in ipairs(R.list) do if q.plan.id == "lobby1" and R.first(q) ~= 0 then r = q break end end
  -- As measured: the view that is brought round in the same moment as you goes by where you looked before; 60 ms later it goes along.
  local mine, before, since, view = r.way, r.way, -1000, nil
  T.fake("ENTITY::GET_ENTITY_HEADING", function(e) local o = w.e[e] if o then return o.way or 0.0 end return mine end)
  T.fake("ENTITY::SET_ENTITY_HEADING", function(e, h) local o = w.e[e] if o then if not o.stuck then o.way = h end return end if off(h, mine) > 0.001 then before, since = mine, vh.ticks() end mine = h end)
  T.fake("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", function(turn) view = (vh.ticks() - since < 60 and before or mine) + turn end)
  local native = host.native
  local turned, soonest, taken = {}, nil, 0
  T.fakeVh("native", function(name, ...)
    local e = (...)
    if name == "ENTITY::SET_ENTITY_HEADING" then turned[e] = vh.ticks()
    elseif name == "TASK::TASK_START_SCENARIO_IN_PLACE_HASH" and w.e[e] then soonest = math.min(soonest or 1e9, turned[e] and vh.ticks() - turned[e] or 0)
    elseif name == "TASK::CLEAR_PED_TASKS_IMMEDIATELY" and w.e[e] then taken = taken + 1 end
    if name == "ENTITY::GET_ENTITY_HEADING" and w.e[e] then return w.e[e].way or 0.0 end      -- the posture turns everybody to the north
    if name == "ENTITY::SET_ENTITY_HEADING" and w.e[e] then if w.e[e].ped then w.e[e].sets = (w.e[e].sets or 0) + 1 end if not w.e[e].stuck then w.e[e].way = select(2, ...) end return end
    return native(name, ...)
  end)
  R.FACE = {900, 1000, 1100}
  w.into(r)
  local want = r.way + math.rad(R.first(r))
  T.ok("you look at the counter", off(mine, want) < 0.01, string.format("%.0f degrees off", math.deg(off(mine, want))))
  T.ok("and the view with you", view ~= nil and off(view, want) < 0.3, view and string.format("%.0f degrees off", math.deg(off(view, want))) or "never brought round")
  T.wait(1500)
  local o = w.e[R.now().staff.ped]
  local to = r.way + math.rad(r.plan.staff[3])
  T.ok("whoever works there looks at you", off(o.way or 0, to) < 0.05, string.format("%.0f degrees off", math.deg(off(o.way or 0, to))))
  T.ok("turned once, then left alone", o.sets == 1 and taken == 0, tostring(o.sets))
  T.ok("the posture begins when they stand the right way, not sooner", soonest ~= nil and soonest >= 500, tostring(soonest))
end)

-- Three rooms gave a star some seconds after you came in, without a deed and without a witness (2026-12-26).
T.case("a room: whoever works there is dead", function()
  local w = street()
  local r = roomOf("cafe", "cafe1")
  w.into(r) w.tick() T.ok("the counter serves you", w.text("Order at the counter") ~= nil) w.use("Order at the counter") T.wait(100) T.ok("a page", H.visit ~= nil)
  w.e[R.now().staff.ped].dead = true T.mark() w.tick()
  T.ok("nobody serves you any more: the page and its key are gone, and you are told", H.visit == nil and w.text("Order at the counter") == nil and w.text("Go outside") ~= nil and T.told("nobody serves you here"), T.notices())
  T.mark() w.tick() T.ok("told once", not T.told("nobody serves you here")) R.again() T.ok("and the key does not come back", w.text("Order at the counter") == nil)
end)

T.case("a house: a star for nothing, and the room stays shut for a week", function()
  local w, r = street(), nil
  for _, q in ipairs(R.list) do if q.plan.id == "cafe2" and not q.house then r = q break end end
  local real = H.my.watched                       -- in the game this is what the player's own save remembers
  T.later(function() H.my.watched = real H.save() end)
  local function star(armed, hurt, ms, many, called)
    H.my.watched = nil w.into(r) T.wait(ms or 3500)
    if called then T.emit("police_called", {from = "police-supremacy"}) T.wait(60) end
    T.fake("WEAPON::IS_PED_ARMED", armed == true) T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", hurt == true)
    G.stars = many or 1 local out = w.till(w.isOut) G.stars = 0
    return out, H.my.watched and H.my.watched[r.id]
  end
  local out, day = star(true) T.ok("a weapon in your hand: your own fault, the room stays open", out and day == nil, tostring(day))
  out, day = star(false, false, 0) T.ok("a star that comes in with you is from the street, the room stays open", out and day == nil, tostring(day))
  out, day = star(false, false, nil, 4) T.ok("four at once without a deed: closed ground, remembered as well", out and day == S.day(), tostring(day))
  out, day = star(false, false, nil, 2) T.ok("two: somebody looks for you, the room stays open", out and day == nil, tostring(day))
  out, day = star(false, false, nil, 1, true) T.ok("an officer who knows you gives the star: not the fault of the room", out and day == nil, tostring(day)) T.wait(15100)
  out, day = star(false) T.ok("no deed: out, and the room is remembered", out and day == S.day(), tostring(day))
  w.front(r) for _ = 1, 8 do w.tick() T.wait(150) end T.ok("no way in for now", w.text("Go in: ") == nil)
  H.my.watched[r.id] = S.day() - 7 T.ok("a week later it is tried again", w.ready() and w.text("Go in: ") ~= nil)
end)

T.case("walls that the menu knows no name of", function()
  local w = street()
  T.fakeVh("find_model", function(name) if name:find("partition", 1, true) then return nil end return vh.joaat(name) end)
  T.emit("inside_go", {from = "tester", id = "cell"})
  T.ok("brought in", w.till(w.isIn))
  T.ok("both walls stand", w.key[R.KEY.prefab_am_wall_partition_02a] == 2 and R.now().without == nil, tostring(R.now().without))
end)

-- Picture 074 of 2026-12-26: the cell stood open to the yard when the picture came, five seconds after its walls were made. A second later they were there.
T.case("a house: you see the cell only when its walls are there", function()
  local w, made = street(), nil
  R.SEEN = 900
  local spawn = host.spawn_object
  T.fakeVh("spawn_object", function(key, p) if key == R.KEY.prefab_am_wall_partition_02a then made = vh.ticks() end return spawn(key, p) end)
  T.emit("inside_go", {from = "tester", id = "cell"})
  T.ok("brought in", w.till(w.isIn))
  T.ok("not before", made ~= nil and vh.ticks() - made >= 900, made and (vh.ticks() - made) .. " ms after them")
  T.ok("these walls are made first", R.PLANS.cell.blocks[1][1] == "prefab_am_wall_partition_02a" and R.PLANS.cell.blocks[2][1] == "prefab_am_wall_partition_02a")
end)

T.case("the rooms: each has a wall towards the street", function()
  for name, o in pairs(R.PLANS) do
    if not R.houses[name] then
      local parts, wide = {}, {["01l"] = {2.6, 3.0}, ["01m"] = {2.47, 2.62}, ["04a"] = {4.0, 2.63}, ["05a"] = {2.74, 2.63}, ["06a"] = {2.48, 2.63}}
      for _, b in ipairs(o.blocks) do if R.isWall(b[1]) then parts[#parts + 1] = {b[2], b[4], wide[b[1]:sub(-3)], b[3], b[5]} end end
      local gap
      for x = o.size[1] + 0.05, o.size[2] - 0.05, 0.3 do for _, z in ipairs({0.05, 2.55, o.roof - 0.05}) do
        local shut = false
        for _, q in ipairs(parts) do shut = shut or math.abs(x - q[1]) <= q[3][1] / 2 + 0.001 and math.abs(z - q[2]) <= q[3][2] / 2 + 0.001 end
        if not shut then gap = gap or string.format("%.2f %.2f", x, z) end
      end end
      local near = true for _, q in ipairs(parts) do near = near and q[4] > 0.15 and q[4] < 0.25 and q[5] == 180 end
      T.ok(name .. ": closed from side to side, up to the ceiling", #parts > 0 and not gap and near and R.isWall(o.blocks[1][1]), gap or #parts .. " parts")
    end
  end
end)

T.case("a lobby: curtains, but none over the door", function()
  local w, r = street(), nil
  for _, q in ipairs(R.list) do if q.plan.id == "lobby1" then r = q break end end
  local all, over = 0, 0
  for _, b in ipairs(r.plan.blocks) do if b[1] == "mint_dd_curtain_01a" then all = all + 1 if R.overDoor(r, b) then over = over + 1 end end end
  w.front(r) T.ok("ready", w.ready())
  T.ok("the others hang there", all >= 4 and over >= 1 and over < all and #R.now().things == #r.plan.blocks - over, string.format("%d of %d over the door, %d things of %d", over, all, #R.now().things, #r.plan.blocks))
  local top = 0 for _, b in ipairs(r.plan.blocks) do if b[1]:find("slats_01m", 1, true) then top = math.max(top, b[4] + 1.31) elseif b[1]:find("slats_01l", 1, true) then top = math.max(top, b[4] + 1.5) end end
  T.ok("the wall reaches the ceiling where it is highest", top >= 3.11, top)
end)

T.case("a room: a camera in your neck, another way to look, or the counter", function()
  local w, r, me = street(), nil, nil
  for _, q in ipairs(R.list) do if q.plan.id == "salon1" then r = q break end end
  local mine, room = 0.0, 0.3
  local function there() return {x = 0, y = 0, z = math.pi / 2} end T.fake("CAM::GET_GAMEPLAY_CAM_ROT", there)      -- it hangs to the right of you and looks at you
  T.fake("ENTITY::SET_ENTITY_HEADING", function(e, h) if w.e[e] then w.e[e].way = h else mine = h end end)
  T.fake("ENTITY::GET_ENTITY_HEADING", function(e) return w.e[e] and w.e[e].way or mine end)
  T.fake("CAM::GET_GAMEPLAY_CAM_COORD", function()
    local d = type(room) == "function" and room(math.deg((mine - r.way + math.pi) % (2 * math.pi) - math.pi)) or room
    return {x = w.me.x + d, y = w.me.y, z = w.me.z + 0.6}
  end)
  local function go() w.front(r) w.ready() w.use("Go in: ") w.till(w.isIn, 15000) local _, i = R.now() local x, y = R.within(r, w.me) return i, x, y end
  local function out() local x, y = R.entry(r)[1], R.entry(r)[2] w.at(r, x, y) w.tick() w.use("Go outside") w.till(w.isOut) end
  local e, o, blocks, bare = R.entry(r), r.plan.order, nil, {}
  room = 2.0 local i, x, y = go()
  T.ok("room enough: nothing is tried", i and i.turn == nil and math.abs(x - e[1]) < 0.1, i and tostring(i.turn))
  r = i.r blocks = r.plan.blocks T.later(function() r.plan.blocks = blocks end)      -- the room at the door: not the one of the list, the list may have been read again
  for _, b in ipairs(blocks) do if b[1] ~= "T" then bare[#bare + 1] = b end end r.plan.blocks = bare      -- no furniture for now
  out()
  room = function(turn) return turn > R.first(r) + 60 and 1.8 or 0.3 end i, x, y = go()
  T.ok("another way to look is enough", i and i.turn == R.first(r) + 70 and not i.moved and math.abs(x - e[1]) < 0.1, i and tostring(i.turn))
  out()
  room = function() local _, q = R.within(r, w.me) return q > 3 and 2.0 or 0.3 end i, x, y = go()
  T.ok("none is: you begin at the counter", i and i.moved == true and math.abs(x - o[1]) < 0.1 and math.abs(y - o[2]) < 0.1, x and string.format("%.1f %.1f", x, y))
  out()
  room = function(turn) return turn > R.first(r) + 60 and 1.8 or 0.3 end
  T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = -math.pi / 2} end)      -- past you
  i, x, y = go()
  T.ok("far away, but looking past you, does not count", i and i.turn ~= R.first(r) + 70, i and tostring(i.turn))
  out() T.fake("CAM::GET_GAMEPLAY_CAM_ROT", there)
  room = function(turn) return turn > R.first(r) + 60 and 1.8 or 0.3 end
  local p = R.world(r, e[1], e[2]) p.x = p.x + 1.2
  local cx, cy = R.within(r, p)
  bare[#bare + 1] = {"T", "w", cx, cy, 0.95, 0}
  i, x, y = go()
  table.remove(bare)
  T.ok("far away, but behind a table, does not count", i and i.turn ~= R.first(r) + 70, i and tostring(i.turn))
  out()
  room = 0.3 i, x, y = go()
  T.ok("nothing helps: you stand where you came in", i and not i.moved and math.abs(x - e[1]) < 0.1 and math.abs(y - e[2]) < 0.1, x and string.format("%.1f %.1f", x, y))
end)

T.case("the rooms: every block, every place, every room", function()
  local plans = 0
  for name, o in pairs(R.PLANS) do
    plans = plans + 1
    local half, walls = {S = 2.5, T = 0.5}, {}
    for _, b in ipairs(o.blocks) do if (b[1] == "S" or b[1] == "T") and (b[2] == "w" or b[5] > 0.25 and b[5] < 2) then local a = math.rad(b[6]) walls[#walls + 1] = {b[3], b[4], math.cos(a), math.sin(a), half[b[1]], b[2] == "w" and -0.1 or -half[b[1]], b[2] == "w" and 0 or half[b[1]]} end end
    local function shut(x, y, wide)                -- does a block stand where somebody that wide goes?
      for i, b in ipairs(walls) do
        local dx, dy = x - b[1], y - b[2]
        local u, v = dx * b[3] + dy * b[4], dy * b[3] - dx * b[4]
        if u > -b[5] - wide and u < b[5] + wide and v > b[6] - wide and v < b[7] + wide then return i end
      end
    end
    local function held(x, y) for _, b in ipairs(o.blocks) do if b[2] == "f" and b[5] < 0.25 and math.abs(x - b[3]) <= 2.5 and math.abs(y - b[4]) <= 2.5 then return true end end return false end
    -- the one at that height, a big one or a step of one metre
    local function under(x, y, z) for _, b in ipairs(o.blocks) do local half = b[1] == "T" and 0.5 or 2.5 if b[2] == "f" and math.abs(b[5] - z) < 0.25 and math.abs(x - b[3]) <= half and math.abs(y - b[4]) <= half then return true end end return false end
    local blocked for _, w in ipairs(o.ways) do if #w < 2 or #w > 3 or shut(w[1], w[2], 0.2) or not held(w[1], w[2]) then blocked = string.format("%s %s", tostring(w[1]), tostring(w[2])) end end
    T.ok(name .. ": every way in is free", #o.ways >= 1 and blocked == nil, blocked)
    -- everywhere somebody can get to from there, in steps of 0.2 m
    local seen, open, been, out, thin = {[0] = true}, {{0, 0}}, {}, nil, nil
    while #open > 0 and not out do
      local c = table.remove(open)
      local q = {o.enter[1] + c[1] * 0.2, o.enter[2] + c[2] * 0.2}
      been[#been + 1] = q
      if q[1] < o.size[1] - 0.1 or q[1] > o.size[2] + 0.1 or q[2] < 0 or q[2] > o.size[3] + 0.1 then out = string.format("%.1f %.1f", q[1], q[2]) end
      if not held(q[1], q[2]) then thin = string.format("%.1f %.1f", q[1], q[2]) end
      for _, d in ipairs({{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) do
        local i, j = c[1] + d[1], c[2] + d[2]
        if not seen[i * 1000 + j] and not shut(o.enter[1] + i * 0.2, o.enter[2] + j * 0.2, 0.2) then seen[i * 1000 + j] = true open[#open + 1] = {i, j} end
      end
    end
    T.ok(name .. ": nobody gets out through a wall", out == nil, out)
    T.ok(name .. ": there is a floor everywhere", thin == nil, thin)
    if o.order then
      local near = 99 for _, q in ipairs(been) do near = math.min(near, math.sqrt((q[1] - o.order[1]) ^ 2 + (q[2] - o.order[2]) ^ 2)) end
      T.ok(name .. ": you get to the counter", near < 0.35, string.format("%.1f m", near))
    end
    for _, w in ipairs(o.ways) do                  -- wherever you arrive, you are in the same room
      local near = 99 for _, q in ipairs(been) do near = math.min(near, math.sqrt((q[1] - w[1]) ^ 2 + (q[2] - w[2]) ^ 2)) end
      T.ok(string.format("%s: from %.1f you get everywhere", name, w[1]), near < 0.35, string.format("%.1f m", near))
    end
    if o.staff and not R.houses[name] then
      local near = 99 for _, l in ipairs(o.lights) do near = math.min(near, math.sqrt((l[1] - o.staff[1]) ^ 2 + (l[2] - o.staff[2]) ^ 2)) end
      T.ok(name .. ": there is light at the counter", near < 2.2, string.format("%.1f m", near))
    end
    if o.staff then T.ok(name .. ": whoever works there has a floor", under(o.staff[1], o.staff[2], o.staff[4] or 0)) end
    for i, g in ipairs(o.guests) do T.ok(name .. ": guest " .. i .. " has a floor and a posture", held(g[1], g[2]) and type(g[4]) == "string") end
    T.ok(name .. ": lights under the ceiling", #o.lights >= 1 and #o.lights <= 16 and o.roof > 2.4 and o.roof < 6.5)
    for id, q in pairs(o.spots) do T.ok(name .. ": the place \"" .. id .. "\" has a floor and a posture", held(q.x, q.y) and type(q.turn) == "number" and type(q.pose) == "string" and q.z < 0.6) end
  end
  T.ok("51 kinds of rooms and six houses", plans == 57, tostring(plans)) T.keep(cfg) cfg.beside = true
  local ids, uses, odd = {}, {}, nil
  for _, r in ipairs(R.list) do
    uses[r.use] = (uses[r.use] or 0) + 1
    local p = R.world(r, 1.5, 4, 0.5)
    local x, y, z = R.within(r, p)
    if ids[r.id] or math.abs(x - 1.5) + math.abs(y - 4) + math.abs(z - 0.5) > 0.001 or math.abs(r.step) > (r.house and 1.2 or 0.6) or R.nearest({x = r.door.x, y = r.door.y, z = r.door.z + 1}, 1) == nil then odd = r.id end
    ids[r.id] = true
  end
  local above, wrong = 0, nil                     -- rooms on several floors of one house: each floor finds its own
  for _, r in ipairs(R.list) do local q = R.nearest({x = r.door.x, y = r.door.y, z = r.door.z + 1}, 1) if q.id ~= r.id then if math.abs(q.z - r.z) > 1 then wrong = r.id end above = above + 1 end end
  local story = nil                              -- five rooms of ours beside places the story keeps shut: they were taken out and stay out
  for _, id in ipairs({"rbec2612", "rbdc2606", "rbe725fa", "rbf22602", "r179db87"}) do for _, r in ipairs(R.list) do if r.id == id then story = id end end end
  T.ok("none at a place of the story", story == nil, story)
  local windows = nil                            -- two lobbies behind windows only, one of them on top of a wall (seen on 2026-12-26)
  for _, id in ipairs({"r190b1a6b", "r27de2254"}) do for _, r in ipairs(R.list) do if r.id == id then windows = id end end end
  T.ok("no way in through a window", windows == nil, windows)
  local lobby, straight = nil, 0                  -- the counter to the left behind a pillar: you look at it when you come in
  for _, r in ipairs(R.list) do
    local turn, e, o = R.first(r), R.entry(r), r.plan.order
    if turn == 0 then straight = straight + 1 elseif math.abs(turn) > 20 and not (o and math.abs(turn) <= 50 and (turn > 0) == (o[1] < e[1])) then lobby = r.id end
  end
  local odd2, tattoo = nil, nil                   -- the camera hangs two metres behind you: not in the side wall
  for id, p in pairs(R.PLANS) do
    for _, e in ipairs(p.ways) do
      local x = e[1] + 1.4 * math.sin(math.rad(e[3] or 0))
      if e[3] and e[3] ~= 0 and (x < p.size[1] + 0.3 or x > p.size[2] - 0.3) then odd2 = id .. " " .. e[1] end
      if id == "tattoo1" and e[1] == 1.3 then tattoo = e[3] end
    end
  end
  T.ok("turned to the counter, the camera is not in a wall", odd2 == nil and tattoo and tattoo < 20, tostring(odd2) .. ", " .. tostring(tattoo))
  T.ok("you look at the counter, or about straight ahead", lobby == nil and straight > 0 and straight < #R.list, tostring(lobby) .. ", " .. straight .. " straight ahead")
  T.ok("on every floor the room of that floor", wrong == nil, tostring(wrong) .. ", " .. above .. " share a door")
  T.ok("every room of the list is there, in its place, once", #R.list == 856 and odd == nil, #R.list .. ", " .. tostring(odd))
  for use, k in pairs(R.KIND) do
    local house = use == "church" or use == "court" or use == "cell"      -- no counter of this part: houses.lua, or another part, has what there is to do
    if house then uses[use] = R.houses[use].x and 1 end
    T.ok(use .. ": somewhere on the map, unless it is for later", uses[use] ~= nil or use == "permits", use)
    if not house then T.ok(use .. ": a counter", use == "permits" or type(H.BY[use].view) == "function", use) end
    if H.BY[use] and H.BY[use].staff ~= false then T.ok(use .. ": somebody works there", type(k.staff) == "table" and #k.staff > 0) end
  end
  for _, id in ipairs({"grinders", "diangelo", "poppy", "barilotti", "cow", "paradise", "temaki", "fish"}) do T.ok("the first cafés keep their names: " .. id, ids[id]) end
end)

T.case("a room: in, order, and out again", function()
  local w = street()
  local r = roomOf("cafe", "cafe1")
  local front = R.world(r, 0, -0.8)
  local function shop(open) around({{kind = "food", what = "food", name = "Test Beans", x = front.x + 2, y = front.y, ground = front.z, open = open}}) end
  shop()
  w.at(r, 0, -30) w.tick() T.ok("far away nothing is made", R.now() == nil and w.count() == 0)
  w.front(r, 1) w.car = true w.tick() T.ok("nor from the car", R.now() == nil) w.car = nil
  T.ok("on foot it is set up", w.ready())
  local things, folk = w.count()
  T.ok("all blocks and a door, somebody at the counter", things == #r.plan.blocks + 1 and folk >= 1, things .. " and " .. folk)
  local d = R.now().door local dx, dy if d then dx, dy = R.within(r, S.pos(d)) end
  T.ok("a door on the inside, where you came in", d ~= nil and math.abs(dx - 0.5 - R.entry(r)[1]) < 0.05 and math.abs(dy - 0.24) < 0.05, tostring(dx) .. " " .. tostring(dy))
  local bad = 0 for _, o in pairs(w.e) do if not o.ped and (not o.hidden or not o.held) then bad = bad + 1 end end
  local seen = 1 for _, b in ipairs(r.plan.blocks) do if R.isWall(b[1]) then seen = seen + 1 end end
  T.ok("you see none of the blocks, but the front wall and the door", bad == seen, bad .. " of " .. seen)
  local a = R.now() local q = S.pos(a.staff.ped) local x, y = R.within(r, q)
  T.ok("behind the counter", math.abs(x - r.plan.staff[1]) + math.abs(y - r.plan.staff[2]) < 0.1, string.format("%.1f %.1f", x, y))
  T.ok("a key at the door, with the name of the place", w.text("Go in: Test Beans") ~= nil)
  w.front(r) T.ok("the prompt of the street steps back", R.holds(w.me))
  local from = {x = w.me.x, y = w.me.y, z = w.me.z}
  w.use("Go in: ") T.ok("in", w.till(w.isIn))
  local e = R.entry(r)
  T.ok("well inside, looking inwards, free to walk", plain(w.me, R.world(r, e[1], e[2], 1.02), 0.2) and math.abs((w.way - r.way - math.rad(R.first(r)) + math.pi) % (2 * math.pi) - math.pi) < 0.01 and w.held == false)
  T.ok("the picture went dark and came back", #w.dims == 2 and w.dims[1] == 1 and w.dims[2] == 0, table.concat(w.dims, " "))
  w.tick() w.tick() T.ok("a brighter picture by day, set once", w.look == 41 and w.strong == R.LIGHT.look_day and w.set == 1, w.look .. " " .. tostring(w.strong) .. ", " .. tostring(w.set))
  T.ok("clothes dry in there", w.dry >= 2)
  w.hour = 22 w.tick() T.ok("less of it at night", w.strong == R.LIGHT.look_night, tostring(w.strong)) w.hour = 12 w.tick()
  for _ = 1, 9 do w.look = -1 w.tick() end T.ok("somebody clears it all the time: given up", w.look == -1 and w.set == 6, tostring(w.set))
  T.ok("two keys: the counter and the way out", w.text("Order at the counter") ~= nil and w.text("Go outside") ~= nil and w.text("Go in: ") == nil)
  w.at(r, r.plan.order[1], r.plan.order[2]) w.use("Order at the counter") T.wait(100)
  T.ok("the page of the café", H.visit ~= nil and H.visit.k.id == "cafe" and H.visit.place.name == "Test Beans" and H.visit.who ~= nil)
  T.mark() local p = look("") local i for _, g in ipairs(p.groups or {}) do if g.text == "Hot drinks" then i = g end end
  T.ok("coffee, cake and breakfast", i ~= nil and #(p.groups or {}) == 4, tostring(#(p.groups or {})))
  press(i.open, "Cafecito") T.ok("a coffee lies in the basket", H.visit.basket ~= nil and next(H.visit.basket) ~= nil) H.leave() T.wait(100)
  w.use("Go outside") T.ok("out", w.till(w.isOut)) T.ok("where you came from, facing the street", plain(w.me, from, 0.1) and math.abs(math.cos(w.way - r.way) + 1) < 0.01, string.format("%.1f %.1f", w.me.x - from.x, w.me.y - from.y))
  T.ok("and the picture of the street", w.look == -1, tostring(w.look))
  w.into(r) w.tick() T.ok("brighter again on the next visit", w.look == 41, tostring(w.look))
  w.look = 7 w.tick() w.use("Go outside") w.till(w.isOut) T.ok("another picture laid over it meanwhile stays", w.look == 7, tostring(w.look)) w.look = -1
  w.lights = {} w.into(r) w.tick() T.ok("with a menu that holds lights: these, and the picture stays as it is", #w.lights == #r.plan.lights and w.look == -1 and w.lightsFor >= 600, #w.lights .. ", " .. w.look)
  local l = w.lights[1] local as = ((r.plan.lights[1][3] or R.LIGHT.range) / R.LIGHT.range) ^ 2 local lx, ly, lz = R.within(r, l) T.ok("they hang in the room", lx > r.plan.size[1] and lx < r.plan.size[2] and ly > 0 and ly < r.plan.size[3] and lz > 2 and lz < r.plan.roof and math.abs(l.intensity - R.LIGHT.day * as) < 1)
  w.hour = 22 w.tick() T.ok("weaker at night", math.abs(w.lights[1].intensity - R.LIGHT.night * as) < 1) w.hour = 12
  w.use("Go outside") w.till(w.isOut) T.ok("out they go", #w.lights == 0) w.lights = nil
  shop(false) w.tick() T.ok("closed at this hour: the key says so and lets nobody in", w.text("Go in: ") == nil and w.text("Test Beans: closed, opens at 7:00") ~= nil) w.use("closed") T.wait(600) T.ok("still outside", w.isOut())
  shop() w.tick() T.ok("open again", w.text("Go in: ") ~= nil)
  T.emit("storm_state", {state = "on"}) T.wait(50) w.tick() T.ok("a storm over the city: shut", w.text("closed until the storm is over") ~= nil) T.emit("storm_state", {state = "none"}) T.wait(50) w.tick() T.ok("and open when it is over", w.text("Go in: ") ~= nil)
  w.at(r, 0, -75) w.tick() T.ok("away: everything is gone", R.now() == nil and w.count() == 0 and next(w.notes) == nil, tostring(w.count()))
end)

T.case("a room: no block comes up through you, and none stays flat", function()
  local w = street()
  local r for _, q in ipairs(R.list) do if q.plan.id == "wear1" then r = q break end end
  local spawn, low, n = host.spawn_object, true, 0
  local first = 0 for _, b in ipairs(r.plan.blocks) do if R.isWall(b[1]) then first = first + 1 end end
  T.fakeVh("spawn_object", function(key, p) n = n + 1 low = low and p.z < r.z - 10 local e = spawn(key, p) if n == first + 6 then w.e[e].stiff = 2 end return e end)
  w.front(r)
  T.ok("the room is ready", w.ready())
  local a = R.now()
  local flat, off, walls = 0, 0, 0
  for i, o in ipairs(a.set) do
    local e = w.e[o.e]
    if o.stands then walls = walls + 1 end
    if math.abs((e.up or 1) - (o.stands and 0 or 1)) > 0.01 then flat = flat + 1 end
    if math.abs(e.at.z - o.p.z) + math.abs(e.at.x - o.p.x) > 0.01 then off = off + 1 end
  end
  T.ok("each is made far under the floor", low and n == #r.plan.blocks + 1, n)
  T.ok("and stands in its place", off == 0 and #a.set == n - 1, off)
  T.ok("the walls are upright, also the one that stayed flat twice", flat == 0 and walls > 4 and a.again == 2, string.format("%d flat, %d walls, %s set again", flat, walls, tostring(a.again)))
end)
T.case("a room: who is there", function()
  local w = street()
  local r = roomOf("cafe", "cafe1")
  local near, called = {}, {}
  for i, name in ipairs({"s_m_x_aa_securityguard_00", "a_f_y_aa_beach_swim_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00"}) do called[vh.joaat(name)] = name near[i] = host.spawn_ped(vh.joaat(name), {x = r.x, y = r.y - 20, z = r.z}, 0) end
  local nobody = false
  T.fakeVh("nearby_people", function() return nobody and {} or near end) T.fakeVh("model_key", function(p) return w.e[p] and w.e[p].key end) T.fakeVh("model_name", function(k) return called[k] end)
  local function guests(many)                      -- the hour decides how many come
    for h = 7, 20 do w.hour = h if H.mix(r.id, S.day(), h) % 3 == many then break end end
    R.loaded() T.wait(50) w.front(r)
    if not w.ready() then error("not ready", 2) end
    local p = R.now().people
    return p[2] and w.e[p[2].ped].key, p[3] and w.e[p[3].ped].key, #p - 1
  end
  local casual = {} for _, name in ipairs({"a_f_x_aa_genpop", "a_m_y_aa_genpop", "a_f_x_aa_genpopcuban", "a_m_x_aa_genpopcuban", "a_f_y_aa_streetwear", "a_m_y_aa_tourist"}) do casual[vh.joaat(name .. "_casual_mixed_mid_00")] = name end
  local one, two = guests(2)
  T.ok("first somebody of the street in their own clothes, no guard and nobody in swimwear", called[one] == "a_m_y_aa_genpop_casual_mixed_mid_00", tostring(called[one] or one))
  T.ok("then somebody else, not the same again", casual[two] ~= nil and casual[two] ~= "a_m_y_aa_genpop", tostring(casual[two] or two))
  nobody = true one, two = guests(2)
  T.ok("an empty street: two of our own, different ones", casual[one] ~= nil and casual[two] ~= nil and one ~= two, tostring(casual[one]) .. ", " .. tostring(casual[two]))
  cfg.guests = false T.ok("switched off: only the counter", select(3, guests(2)) == 0)
end)

T.case("a room: nobody is ever stuck in there", function()
  local w = street()
  local r = roomOf("cafe", "cafe2")
  local function into() w.into(r) end
  local function outside() local _, y = R.within(r, w.me) return y < -0.8 end
  into() T.ok("without a name of Map markers", R.now().name == "Café")
  G.stars = 2 T.ok("stars: thrown out", w.till(w.isOut) and outside()) T.ok("and nobody goes in with them", (function() w.use("Go in: ") T.wait(600) return w.isOut() end)()) G.stars = 0
  into() w.mission = true T.ok("a mission: out", w.till(w.isOut) and outside()) w.mission = false
  into() w.at(r, 0, 3, -2) T.ok("fallen through the floor: out", w.till(w.isOut) and outside())
  into() w.me = {x = r.x + 500, y = r.y, z = r.z + 300} T.ok("taken away by something else: you stay there", w.till(w.isOut) and w.me.x == r.x + 500) w.tick() T.ok("and the room goes", w.count() == 0)
  into() w.dead = true T.ok("dead: it lets go of you", w.till(w.isOut)) w.dead = nil
  into() T.emit("player_spawned", {}) T.till(900, function() return outside() and w.held == false and w.isOut() end) T.ok("a save loaded in there: in front of the door", outside() and w.held == false and w.isOut())
  local far = {x = r.x + 500, y = r.y, z = r.z + 300}
  w.front(r) w.ready() w.use("Go in: ") w.me = far R.loaded() T.wait(900) T.ok("a save loaded on the way in: you stay where it put you", w.me == far and w.isOut())
  into() w.use("Go outside") w.me = far R.loaded() T.till(900, w.isOut) T.wait(400) T.ok("and on the way out", w.me == far and w.isOut())
  w.front(r) local built = w.ready() and w.count() > 0      -- something has to stand there, or the next check proves nothing
  w.at(r, 0, 3) R.stopped() T.ok("stopped, and you were in there unnoticed: nothing of ours is left", built and w.count() == 0, tostring(built))
  into() R.stopped() T.ok("switched off with you inside: out at once", outside() and w.isOut() and w.count() == 0 and next(w.notes) == nil)
  w.floor = false w.front(r) w.ready() w.use("Go in: ") T.wait(300) w.till(w.isOut, 9000)
  T.ok("a floor that does not hold: back in front, and it stays shut", outside() and w.count() == 0 and T.told("stays shut today"), T.notices()) w.tick() T.ok("it is not tried again", R.now() == nil)
  w.floor = true R.loaded() w.none = true w.front(r) local asks = w.asks or 0
  T.ok("the game makes nothing: asked for, and given up", w.till(function() return (w.asks or 0) > asks and R.now() == nil and w.count() == 0 end, 9000), (w.asks or 0) - asks .. " asked for")
  asks = w.asks w.tick() w.tick() T.ok("without a second try", R.now() == nil and w.asks == asks, tostring(w.asks - asks))
  w.none = nil R.loaded() w.front(r) built = w.ready() and w.count() > 0 cfg.rooms = false w.tick() T.ok("the switch takes it away", built and R.now() == nil and w.count() == 0, tostring(built))
end)

T.case("every kind of counter in there has its page", function()
  start()
  local kinds = {} for use in pairs(R.KIND) do if use ~= "permits" and H.BY[use] and not H.BY[use].shut then kinds[#kinds + 1] = use end end table.sort(kinds)
  T.ok("a clothes shop sells nothing yet: the game's own are the right ones", H.enter(H.BY.wear, H.place("wear", "Test wear", at.x, at.y, at.z)) == false and H.visit == nil)
  for _, use in ipairs(kinds) do
    H.enter(H.BY[use], H.place(use, "Test " .. use, at.x, at.y, at.z))
    local p = fits(H.view(""), "") T.ok(use .. ": something on it", H.visit ~= nil and H.visit.k.id == use and #p + #(p.groups or {}) >= 1)
    for _, g in ipairs(p.groups or {}) do fits(H.view(g.open), g.open) end
    H.leave()
  end
end)

-- ---------------------------------------------------------------- the houses: church, court room, classroom, prison (houses.txt, houses.lua)
local M = H.houses
T.case("a house: the church", function()
  local w = street()
  local r = R.houses.church
  local calm, deeds = 0, {}
  local emit = host.emit T.fakeVh("emit", function(name, v) if name == "calm" then calm = calm + v.by elseif name == "deed" then deeds[#deeds + 1] = v.kind or v.what or v.id end return emit(name, v) end)
  T.fake("CLOCK::GET_CLOCK_MINUTES", 0)            -- the hour stands still here: minutes going from 59 to 0 would run backwards
  local day = 3 T.fake("CLOCK::GET_CLOCK_DAY_OF_WEEK", function() return day end)
  my.prayed, my.gave, my.mopped, my.confessed, my.helped = nil, nil, nil, nil, nil
  T.later(function() my.prayed, my.gave, my.mopped, my.confessed, my.helped = nil, nil, nil, nil, nil end)
  T.purse(100, 0) T.mark()
  w.front(r) T.ok("set up at its door", w.ready()) local things = w.count()
  T.ok("everything stands, and what holds you is not seen", things == #r.plan.blocks and R.now().without == nil, things .. " of " .. #r.plan.blocks)
  T.ok("its name on the key", w.text("Go in: Church") ~= nil)
  T.emit("storm_state", {state = "on"}) T.wait(50) w.tick() T.ok("open in a storm, too", w.text("Go in: ") ~= nil) T.emit("storm_state", {state = "none"}) T.wait(50) w.tick()
  w.into(r) w.tick()
  T.ok("pray, give, talk, go", w.text("Kneel and pray") ~= nil and w.text("Put something") ~= nil and w.text("Talk to the pastor") ~= nil and w.text("Go outside") ~= nil and w.text("Mop") == nil)
  w.lights = {} w.tick() T.ok("lamps that reach further are stronger", #w.lights == 8 and w.lights[1].range == 10 and w.lights[1].intensity > R.LIGHT.day, #w.lights .. ", " .. tostring(w.lights[1] and w.lights[1].intensity)) w.lights = nil
  local function kneel(ms) w.use("Kneel and pray") T.ok("on your knees", M.busy()) T.till(ms or 11000, function() return not M.busy() end) end
  w.at(r, 0, 14) kneel() T.ok("praying calms you", calm > 0.19 and T.told("it is quiet here, and so are you"), T.notices())
  local had = calm T.mark() w.at(r, 0, 14) kneel() T.ok("a second time the same day it does not", calm == had and T.told("it is quiet here"), tostring(calm))
  w.at(r, 0, 14) w.use("Kneel and pray") T.wait(400) w.at(r, 0, 8) T.wait(700) T.ok("you get up when you walk away", not M.busy() and T.told("you got up too early"), T.notices())
  w.at(r, 3.4, 6.4) local cash = vh.cash() w.use("Put something") T.ok("money in the box", vh.cash() < cash and #deeds == 1, vh.cash() .. " of " .. cash)
  w.use("Put something") T.ok("the city hears of it once a day", #deeds == 1 and vh.cash() < cash - 1) while (vh.cash() or 0) > 0 do vh.cash_take(vh.cash()) end
  T.mark() w.use("Put something") T.ok("an empty wallet: nothing", T.told("you do not have"), T.notices())
  w.use("Talk to the pastor") T.wait(60) local p = T.panel() T.ok("the pastor talks", p ~= nil and p.kind == "talk" and #p.options == 3)
  had = calm T.answer("confess") T.wait(60) T.ok("you say what weighs on you", calm > had)
  w.use("Talk to the pastor") T.wait(60) T.answer("help") T.wait(60) T.ok("the floor is to be mopped", M.job == 1 and w.text("Mop the floor") ~= nil)
  for i = 1, 2 do local q = M.MOP[i] w.at(r, q[1], q[2]) w.use("Mop the floor") T.till(10000, function() return not M.busy() end) T.wait(60) end
  T.ok("two places, then it is done and told", M.job == nil and my.helped == 1 and T.sent("volunteered") == 1 and select(2, T.sent("volunteered")).kind == "church" and #deeds == 2, tostring(my.helped))
  T.ok("and the page counts it", T.says("Times you helped at a church") == "1", tostring(T.says("Times you helped at a church")))
  w.use("Talk to the pastor") T.wait(60) p = T.panel() local no for _, o in ipairs(p and p.options or {}) do if o.id == "help" then no = o end end T.ok("once a day", no ~= nil and (no.why or no.disabled or "") ~= "") T.answer("bye") T.wait(60)
  w.use("Go outside") T.ok("out at the door", w.till(w.isOut) and S.far(w.me, r.door) < 1.5)
  day, w.hour = 0, 10 T.ok("Sunday at ten: a service", M.service()) R.loaded() T.wait(50) w.into(r) w.tick()
  local a = R.now() T.ok("people between the pews", a.service == true and select(2, w.count()) >= 1 + #M.PEWS and w.text("Join the service") ~= nil, tostring(select(2, w.count())))
  w.use("Talk to the pastor") T.wait(60) T.ok("nobody mops now", M.panel ~= nil) T.answer(nil, "timeout") T.wait(60) T.ok("no answer: nothing", M.panel == nil and M.job == nil)
  w.at(r, 0, 14) w.use("Join the service") local knelt = M.busy() R.stopped() T.ok("switched off on your knees: out, and up", knelt and not M.busy() and w.isOut() and w.count() == 0, tostring(knelt))
end)

T.case("a house: a door far away leads into it", function()
  local w = street()
  local before = #R.list
  T.keep(R) R.far = nil
  T.later(function() for i = #R.list, before + 1, -1 do R.list[i] = nil end end)
  local at_ = {x = 5210.0, y = -1830.0, ground = 7.0}
  T.emit("place_found", {["for"] = "shops.rooms", list = {{what = "church", name = "St. Test", x = at_.x, y = at_.y, ground = at_.ground}, {what = "church", name = "Abandoned Church", x = 5310, y = -1830, ground = 7}, {what = "school", name = "Test Library", x = 5410, y = -1830, ground = 7},
    {what = "school", name = "Test High", x = 5510, y = -1830, ground = 7}, {what = "court", name = "Test Court", x = 5610, y = -1830, ground = 7}, {what = "food", name = "Test Diner", x = 5710, y = -1830, ground = 7}}}) T.wait(60)
  T.ok("three doors: a ruin, a library and a diner are none", R.far ~= nil and #R.far == 3 and #R.list == before + 3, tostring(R.far and #R.far))
  local r = R.far[1]
  w.me = {x = at_.x + 9, y = at_.y, z = at_.ground + 1} w.tick() T.ok("a key at the church, nothing built yet", w.text("Go in: St. Test") ~= nil and w.count() == 0, tostring(w.count()))
  w.tick() T.wait(700) w.tick() T.ok("still nothing", R.now() == nil and w.count() == 0)
  w.use("Go in: ") T.ok("in, behind the dark picture", w.till(w.isIn, 20000)) local _, i = R.now()
  T.ok("it is the one church there is", i ~= nil and select(2, R.within(R.houses.church, w.me)) > 0 and S.far(w.me, R.houses.church) < 30) w.tick()
  T.ok("the keys of the church", w.text("Kneel and pray") ~= nil) w.use("Go outside") T.ok("back at your own church", w.till(w.isOut, 20000) and S.far(w.me, {x = at_.x + 9, y = at_.y}) < 1, string.format("%.0f %.0f", w.me.x, w.me.y))
  w.me = {x = 5610 + 5, y = -1830, z = 8} R.loaded() w.tick() T.ok("the court: visitors go in", w.text("Go in: Test Court") ~= nil)
  T.emit("court_state", {from = "court", due = true}) T.wait(50) w.tick() T.ok("a hearing is due: the key is that of the court", w.text("Go in: ") == nil)
  T.emit("court_state", {from = "court", due = false}) T.wait(50) w.tick() T.ok("and afterwards yours again", w.text("Go in: Test Court") ~= nil)
  w.car = true w.tick() T.ok("not from the car", w.text("Go in: ") == nil) w.car = nil
end)

T.case("a house: another part brings you in", function()
  local w = street()
  local mine = {x = 900.0, y = 800.0, z = 31.0}
  w.me = {x = mine.x, y = mine.y, z = mine.z}
  local got, left, list
  local emit = host.emit T.fakeVh("emit", function(name, v) if name == "inside_ready" then got = v elseif name == "inside_left" then left = v elseif name == "inside_state" then list = v.list end return emit(name, v) end)
  T.emit("inside_ask", {}) T.wait(50) T.ok("six rooms to ask for", list ~= nil and #list == 6, list and #list)
  T.emit("inside_go", {from = "tester", id = "court", spot = "stand", people = {"clerk", "other", "nobody"}, text = "The hearing"}) T.ok("in the court room", w.till(function() return got ~= nil end, 20000) and got.ok == true, got and tostring(got.why))
  local r = R.houses.court local s = got.spots.stand
  T.ok("where you stand is told, in metres of the world", s ~= nil and S.far(w.me, s) < 0.6 and got.spots.clerk ~= nil and math.abs(w.way - s.h) < 0.01, tostring(s and S.far(w.me, s)))
  w.till(w.isIn) w.tick() T.ok("the judge, the clerk and the other side", select(2, w.count()) == 3, tostring(select(2, w.count()))) T.ok("no key to leave", w.text("Go outside") == nil)
  G.stars = 1 w.tick() T.ok("stars: the part sees to them", w.isIn()) G.stars = 0
  T.emit("inside_go", {from = "other", id = "cell"}) T.wait(60) T.ok("nobody else takes you away", got["for"] == "other" and got.ok == false and got.why == "busy", tostring(got.why))
  T.emit("inside_leave", {from = "other"}) T.wait(60) w.tick() T.ok("nor lets you go", w.isIn())
  got = nil T.emit("inside_go", {from = "tester", id = "cell", spot = "bed"}) T.ok("from one room into the next", w.till(function() return got ~= nil end, 20000) and got.ok and got.id == "cell" and S.far(w.me, got.spots.bed) < 0.6) w.till(w.isIn)
  T.emit("inside_leave", {from = "tester"}) T.ok("let go: back where you came from", w.till(w.isOut, 20000) and S.far(w.me, mine) < 1 and left ~= nil and left["for"] == "tester" and left.why == "done", left and tostring(left.why) or "not told")
  got, left = nil, nil T.emit("inside_go", {from = "tester", id = "canteen", spot = "table"}) w.till(function() return got ~= nil end, 20000) w.till(w.isIn)
  T.emit("inside_leave", {from = "tester", to = {x = 700, y = 600, z = 20, h = 1}}) T.ok("or to another place", w.till(w.isOut, 20000) and S.far(w.me, {x = 700, y = 600}) < 1)
  got, left = nil, nil T.emit("inside_go", {from = "tester", id = "work", spot = "boxes"}) w.till(function() return got ~= nil end, 20000) w.till(w.isIn)
  local at_ = S.pos(S.me()) T.emit("inside_leave", {from = "tester", here = true}) T.wait(60) T.ok("let go on the spot: nobody moves you", w.isOut() and plain(w.me, at_, 0.01) and left ~= nil)
  got, left = nil, nil T.emit("inside_go", {from = "tester", id = "class", spot = "row"}) w.till(function() return got ~= nil end, 20000) w.till(w.isIn)
  local now = vh.ticks() T.wait(900) T.emit("inside_hold", {from = "tester"}) T.wait(60) R.tick(now + 20500) T.ok("held as long as the part says so", w.text("Go outside") == nil)
  R.tick(now + 22500) T.ok("nothing more from it: the door opens", w.text("Go outside") ~= nil) w.use("Go outside") T.ok("and you walk out", w.till(w.isOut, 20000))
  got = nil T.emit("inside_go", {from = "tester", id = "kitchen"}) T.wait(60) T.ok("a room there is not", got.ok == false and got.why == "no such room")
  cfg.rooms = false got = nil T.emit("inside_go", {from = "tester", id = "court"}) T.wait(60) T.ok("switched off", got.ok == false) list = nil T.emit("inside_ask", {}) T.wait(50) T.ok("none to ask for", list ~= nil and #list == 0) cfg.rooms = true
  w.floor, w.room = false, r got = nil w.me = {x = mine.x, y = mine.y, z = mine.z} T.emit("inside_go", {from = "tester", id = "court"}) w.till(function() return got ~= nil end, 30000) w.till(w.isOut, 9000) T.ok("no floor: told, and you stand where you stood", got and got.ok == false and got.why == "floor" and S.far(w.me, mine) < 1, got and tostring(got.why))
  w.floor = true R.loaded() got, left = nil, nil w.me = {x = mine.x, y = mine.y, z = mine.z} T.emit("inside_go", {from = "tester", id = "court"}) w.till(function() return got ~= nil end, 20000) w.till(w.isIn) R.loaded() T.wait(60) T.ok("a save loaded in there: the part hears of it", left ~= nil and left.why == "load")
end)

T.case("a mode of its own: the rooms are empty and open for it only", function()
  local w = street()
  local r for _, q in ipairs(R.list) do if q.use == "pharmacy" then r = q break end end
  local got, left
  local emit = host.emit T.fakeVh("emit", function(name, v) if name == "inside_ready" then got = v elseif name == "inside_left" then left = v end return emit(name, v) end)
  T.later(function() T.emit("mode_on", {from = "tester", on = false}) end)
  T.emit("mode_on", {from = "tester", on = true}) w.hour = 3 w.front(r) for _ = 1, 8 do w.tick() T.wait(100) end
  T.ok("no key of ours at the door, and nothing is set up", w.text("Go in: ") == nil and R.now() == nil)
  T.ok("no counter opens", H.why(H.BY.pharmacy) == "Nobody is there", tostring(H.why(H.BY.pharmacy)))
  local mine = {x = w.me.x, y = w.me.y, z = w.me.z}
  T.emit("inside_go", {from = "tester", room = r.id, wait = 300, text = "Going in ..."})
  T.ok("the mode goes in at night", w.till(function() return got ~= nil end, 20000) and got.ok == true and got.id == r.id and got.use == "pharmacy", got and tostring(got.why))
  w.till(w.isIn)
  T.ok("nobody is there", select(2, w.count()) == 0, tostring(select(2, w.count())))
  local fits = got ~= nil and got.ok
  for _, name in ipairs({"door", "back", "left", "right"}) do local s = fits and got.spots[name] local x, y = 0, -1 if s then x, y = R.within(r, s) end local b = r.plan.box fits = fits and x >= b[1] and x <= b[2] and y >= b[3] and y <= b[4] end
  T.ok("its corners are where you can stand", fits)
  T.emit("inside_leave", {from = "tester"}) T.ok("and out again", w.till(w.isOut, 20000) and S.far(w.me, mine) < 1 and left ~= nil and left.why == "done")
  got = nil T.emit("inside_go", {from = "tester", room = "no such one"}) T.wait(60) T.ok("a room there is not", got ~= nil and got.ok == false and got.why == "no such room")
  T.emit("mode_on", {from = "tester", on = false}) w.hour = 12 w.front(r)
  T.ok("afterwards the shop is as before", w.ready() and w.text("Go in: ") ~= nil and select(2, w.count()) > 0, tostring(select(2, w.count())))
end)

-- The same in the game: one room of each of the 51 kinds. You stand before it, go in, push against it in all four directions, look at it and go out.
local GROUPS = {
  {"food and drink", {"cafe1", "cafe2", "fast1", "liquor1", "vape1", "market1", "market2"}},
  {"electronics, pharmacy, pawn", {"tech1", "phones1", "phones2", "pharmacy1", "pawn1"}},
  {"jeweller, print, gifts, bank", {"jewel1", "print1", "gifts1", "bank1", "empty1"}},
  {"clothes and mixed shops", {"wear1", "wear2", "wear3", "shop4"}},
  {"hair, nails and tattoos", {"barber1", "salon1", "nails1", "tattoo1"}},
  {"offices and waiting rooms", {"desk2", "desk3", "desk4", "wait1", "wait2", "wait3"}},
  {"hotels and motels", {"lobby1", "lobby2", "lobby3", "motel1", "motel2"}},
  {"stores", {"store1", "store2"}},
  {"flats one to six", {"flat1", "flat2", "flat3", "flat4", "flat6"}},
  {"flats seven to eleven", {"flat7", "flat9", "flat10", "flat11"}},
}
do
  local all, twice, used = {}, nil, {} for _, r in ipairs(R.list) do used[r.plan.id] = true end
  for _, g in ipairs(GROUPS) do for _, id in ipairs(g[2]) do if all[id] or not used[id] then twice = id end all[id] = true end end
  for id in pairs(R.PLANS) do if used[id] and not all[id] and not R.houses[id] then twice = id end end      -- the houses have a case of their own
  T.case("every kind of room is looked at in the game", function() T.ok("each once", twice == nil, twice) end)
end
-- Does who works there look the way that was planned? Many had their back to you on 2026-12-26 (an angle over a full turn).
local function faces(id, r, q)
  if not (q and S.there(q) and r.plan.staff) then return end
  local off = (math.deg((host.native("ENTITY::GET_ENTITY_HEADING", q) or 0) - r.way) - r.plan.staff[3] + 180) % 360 - 180
  T.game(id .. ": and faces the way planned", math.abs(off) < 50, string.format("%.0f degrees off", off))
end
local function walkThrough(plans, lights)        -- lights: in the first room several strengths, by day and at night
  local function N(name, ...) return host.native(name, ...) end
  local me = S.me()
  if not me or not T.rehearsal and N("PED::IS_PED_ON_FOOT", me) ~= true then return T.skip("rooms", "you are not on foot") end
  local w
  if T.rehearsal then
    w = street() plans = {"motel1"}
    T.fake("CAM::GET_GAMEPLAY_CAM_COORD", function() return w.me end)
    T.fake("PAD::SET_CONTROL_VALUE_NEXT_FRAME", nil)
  else T.keep(cfg) end
  for k, v in pairs({rooms = true, guests = true, hours = false, storm = false}) do cfg[k] = v end
  local day, night = R.LIGHT.day, R.LIGHT.night
  T.later(function() R.LIGHT.day, R.LIGHT.night = day, night end)
  local from, way, hour, minute, cam = S.pos(me), N("ENTITY::GET_ENTITY_HEADING", me), N("CLOCK::GET_CLOCK_HOURS") or 12, N("CLOCK::GET_CLOCK_MINUTES") or 0, nil
  local function noCam() if cam then N("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) N("CAM::DESTROY_CAM", cam, false) cam = nil end end
  local function clock(h, m) N("CLOCK::SET_CLOCK_TIME", h, m, 0, false) end
  local function pause(ms) if not T.rehearsal then T.wait(ms) end end
  T.later(function()
    noCam() H.leave() R.stopped() clock(hour, minute)
    N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, from, false, false, false, 0.0) N("ENTITY::SET_ENTITY_HEADING", me, way) N("ENTITY::FREEZE_ENTITY_POSITION", me, false)
  end)
  local function view(r, name, a, b)                -- through a camera of our own; a and b in metres of the room
    if T.rehearsal then return end
    -- you stand where the last walk left you: right before the camera there is only your face in the picture (motel1, 2026-12-27)
    local x, y = R.within(r, S.pos(me)) N("ENTITY::SET_ENTITY_VISIBLE", me, (x - a[1]) ^ 2 + (y - a[2]) ^ 2 > 1.4 ^ 2)
    cam = N("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    N("CAM::SET_CAM_ACTIVE", cam, true) N("CAM::SET_CAM_FOV", cam, 75.0) N("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    N("CAM::SET_CAM_COORD", cam, R.world(r, a[1], a[2], a[3]), false) N("CAM::POINT_CAM_AT_COORD", cam, R.world(r, b[1], b[2], b[3]))
    T.wait(400) T.shot(name) noCam() N("ENTITY::SET_ENTITY_VISIBLE", me, true)
  end
  local function push(control, value, ms)
    if T.rehearsal then return end
    local to = vh.ticks() + ms
    repeat N("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, vh.joaat(control), value) vh.wait(1) until vh.ticks() >= to
  end
  local before = N("GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX") or -1
  clock(13, 0)
  for _, id in ipairs(plans) do
    local r for _, x in ipairs(R.list) do if x.plan.id == id and (not r or math.abs(x.step) < math.abs(r.step)) then r = x end end
    local o, e = r.plan, R.entry(r)
    N("ENTITY::FREEZE_ENTITY_POSITION", me, true)
    N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = r.door.x, y = r.door.y, z = r.door.z + 1.1}, false, false, false, 0.0) N("ENTITY::SET_ENTITY_HEADING", me, r.way)
    if w then w.front(r) end
    pause(400) T.till(9000, function() return N("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", me) == true end) N("ENTITY::FREEZE_ENTITY_POSITION", me, false)
    local t = vh.ticks()
    local ready = T.till(25000, function() local a = R.now() return a ~= nil and a.r.id == r.id and a.ready == true end) == true
    local a = R.now()
    T.game(id .. ": made ready at the door", ready, ready and string.format("%s, %s, %d ms, %d things, %d people, %s", r.id, r.use, vh.ticks() - t, #a.things, #a.people, a.name) or r.id .. ": no")
    local p = S.pos(me)
    T.game(id .. ": nothing pushed you away while it was made", S.far(p, r.door) < 1 and math.abs(p.z - r.door.z - 1) < 0.5, string.format("%.1f m from the door, %.2f over the ground, %s times something had to be set again", S.far(p, r.door), p.z - r.door.z, tostring(a and a.again)))
    if ready then
      pause(1200) view(r, id .. "-street", outside(r))
      R.enter()
      T.till(12000, function() local _, i, m = R.now() return not m and i ~= nil end)
      local _, i = R.now()
      T.game(id .. ": you stand inside", i ~= nil and i.r.id == r.id, string.format("%.2f m over the floor, 1.0 reckoned", S.pos(me).z - r.z))
      if i then
        local mine = N("ENTITY::GET_ENTITY_HEADING", me)
        local d = (math.deg((mine or 0) - r.way) - (i.turn or R.first(r)) + 180) % 360 - 180
        T.game(id .. ": you look the way planned", mine ~= nil and math.abs(d) < 15, string.format("%.0f degrees off, %.0f from straight ahead", d, R.first(r)))
        pause(1000) T.shot(id .. "-inside")
        local cx, cy, cz = R.within(r, N("CAM::GET_GAMEPLAY_CAM_COORD"))
        T.game(id .. ": the camera is in the room, too", cx > o.size[1] - 0.2 and cx < o.size[2] + 0.2 and cy > -0.3 and cy < o.size[3] + 0.2 and cz < o.roof + 0.2, string.format("%.1f %.1f %.1f", cx, cy, cz))
        local held, path = true, ""
        for _, p in ipairs({{"INPUT_MOVE_UD", -1.0}, {"INPUT_MOVE_LR", 1.0}, {"INPUT_MOVE_UD", 1.0}, {"INPUT_MOVE_LR", -1.0}}) do
          push(p[1], p[2], 1300) pause(150)
          local x, y, z = R.within(r, S.pos(me))
          path = path .. string.format("%.1f %.1f %.2f, ", x, y, z)
          held = held and x > o.size[1] - 0.1 and x < o.size[2] + 0.1 and y > 0.1 and y < o.size[3] + 0.1 and math.abs(z - 1) < 0.35 and select(2, R.now()) ~= nil
        end
        T.game(id .. ": it holds you on all four sides", held, path)
        local k, q = H.BY[r.use], a.staff and a.staff.ped
        if k and k.staff ~= false then
          local sx, sy, sz = 0, 0, 0
          if q and S.there(q) then sx, sy, sz = R.within(r, S.pos(q)) end
          T.game(id .. ": somebody works there", q ~= nil and S.there(q) and math.abs(sz - 1) < 0.35, string.format("%.1f %.1f %.2f", sx, sy, sz))
          faces(id, r, q)
        end
        local to = o.staff or o.order or {(o.box[1] + o.box[2]) / 2, o.box[4]}
        T.value(id .. ": light", string.format("held %s, %s pictures, %s missed, look %s", tostring(i.held), tostring(i.frames), tostring(i.missed), tostring(i.lit)))
        if k and a.place then
          -- at the counter, as in the game: beside a pillar, where the walk above had left you, the camera stood in your face (lobby1, 2026-12-26)
          if o.order and to[2] and not T.rehearsal then
            N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, R.world(r, o.order[1], o.order[2], 1.05), false, false, false, 0.0)
            N("ENTITY::SET_ENTITY_HEADING", me, r.way + math.atan(o.order[1] - to[1], to[2] - o.order[2])) pause(300)
            N("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", 0.0, 0.0) pause(500)
          end
          local ok, no = H.enter(k, a.place) pause(1200)
          T.game(id .. ": its page opens", ok == true, ok and k.id or tostring(no))
          if ok and (id == plans[1] or id == plans[4]) then T.shot(id .. "-page") end
          H.leave() pause(300)
        end
        -- after the page: with a camera of our own in the picture the menu keeps every page shut, and for nearly two seconds after it
        view(r, id .. "-counter", {e[1], eye(e), 1.75}, {to[1], to[2], 1.0}) local c = o.order or {e[1], math.min(e[2] + 1, o.box[4] - 0.3)} view(r, id .. "-back", {c[1], c[2], 1.75}, {e[1], 0.5, 1.1})      -- from where you can stand: behind the counter, and at the back of two flats, the camera hung in a wall
        local function strengths(key, list)
          if not lights or not i.held or T.rehearsal then return end
          local was = R.LIGHT[key]
          for _, power in ipairs(list) do R.LIGHT[key] = power pause(700) view(r, id .. "-" .. key .. "-" .. power, {e[1], 0.9, 1.75}, {to[1], to[2], 1.0}) end
          R.LIGHT[key] = was
        end
        if id == plans[1] then
          strengths("day", {10000, 20000, 60000})
          clock(23, 30) pause(1200) view(r, id .. "-night", {e[1], eye(e), 1.75}, {to[1], to[2], 1.0})
          strengths("night", {3000, 30000})
          clock(13, 0)
        end
        T.game(id .. ": the lamps never went out", not i.held or (i.missed or 0) == 0, tostring(i.missed) .. " of " .. tostring(i.frames) .. " pictures without them")
        R.leave("the test") T.till(9000, function() local _, now, m = R.now() return now == nil and not m end)
        local p = S.pos(me) T.game(id .. ": outside again, where you came from", S.far(p, r.door) < 2.5 and math.abs(p.z - r.door.z - 1) < 0.7, string.format("%.1f m from the door, %.2f over the ground", S.far(p, r.door), p.z - r.door.z))
        if id == plans[1] then pause(500) T.game(id .. ": the street has its own picture again", (N("GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX") or -1) == before) end
      end
    end
    R.stopped()
  end
end
-- their names stand here in full: the round looks for them in this file
-- What the game holds for our shelves, with its keys, into the log: so that a pharmacy can be told what is not for it (prices.txt).
local function goodsList()
  for _, g in ipairs{"food", "health", "tools", "films", "reading"} do
    local list
    for _ = 1, 20 do list = vh.goods(g) if list then break end T.wait(500) end
    T.ok("the game's list of goods is there: " .. g, list and #list > 0)
    for i = 1, #(list or {}), 8 do
      local some = {}
      for n = i, math.min(i + 7, #list) do some[#some + 1] = string.format("0x%08X %s", list[n].hash, list[n].name or "-") end
      H.log("goods %s: %s", g, table.concat(some, " | "))
    end
  end
end
T.case("into real rooms, for real: food and drink", function() walkThrough(GROUPS[1][2], true) end)
T.case("into real rooms, for real: electronics, pharmacy, pawn", function() if T.rehearsal then return T.skip("electronics, pharmacy, pawn", "only in the game") end walkThrough(GROUPS[2][2]) end)
T.case("into real rooms, for real: jeweller, print, gifts, bank", function() if T.rehearsal then return T.skip("jeweller, print, gifts, bank", "only in the game") end walkThrough(GROUPS[3][2]) end)
T.case("into real rooms, for real: clothes and mixed shops", function() if T.rehearsal then return T.skip("clothes and mixed shops", "only in the game") end walkThrough(GROUPS[4][2]) end)
T.case("into real rooms, for real: hair, nails and tattoos", function() if T.rehearsal then return T.skip("hair, nails and tattoos", "only in the game") end walkThrough(GROUPS[5][2]) end)
T.case("into real rooms, for real: offices and waiting rooms", function() if T.rehearsal then return T.skip("offices and waiting rooms", "only in the game") end walkThrough(GROUPS[6][2]) goodsList() end)
T.case("into real rooms, for real: hotels and motels", function() if T.rehearsal then return T.skip("hotels and motels", "only in the game") end walkThrough(GROUPS[7][2]) end)
-- Doors found beside the middle of a front of glass, on drawings ten metres wide (2026-12-26). Only from outside: does the picture show a door before you?
local BESIDE = {"r1d741b69", "r27af22cd", "r27b527ac", "r27d027ab", "r1c1a1ac5", "r1c301abd", "r1ea61b80", "r1de0221c", "r1edf23d0"}
T.case("doors beside the windows: the table", function()
  local list = {}
  for _, id in ipairs(BESIDE) do for _, r in ipairs(R.list) do if r.id == id then list[#list + 1] = r end end end
  T.ok("all of them are in the list", #list == #BESIDE, #list .. " of " .. #BESIDE)
end)
T.case("doors beside the windows, for real", function()
  local function N(name, ...) return host.native(name, ...) end
  local me = S.me()
  if T.rehearsal then return T.skip("doors beside the windows", "only in the game") end
  if not me or N("PED::IS_PED_ON_FOOT", me) ~= true then return T.skip("doors beside the windows", "you are not on foot") end
  local from, way, cam = S.pos(me), N("ENTITY::GET_ENTITY_HEADING", me), nil
  local hour, minute = N("CLOCK::GET_CLOCK_HOURS") or 12, N("CLOCK::GET_CLOCK_MINUTES") or 0
  local function noCam() if cam then N("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) N("CAM::DESTROY_CAM", cam, false) cam = nil end end
  T.later(function()
    noCam() N("CLOCK::SET_CLOCK_TIME", hour, minute, 0, false)
    N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, from, false, false, false, 0.0) N("ENTITY::SET_ENTITY_HEADING", me, way) N("ENTITY::FREEZE_ENTITY_POSITION", me, false)
  end)
  N("CLOCK::SET_CLOCK_TIME", 13, 0, 0, false)
  for _, id in ipairs(BESIDE) do
    local r for _, q in ipairs(R.list) do if q.id == id then r = q end end
    if r then
      N("ENTITY::FREEZE_ENTITY_POSITION", me, true)
      N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = r.door.x, y = r.door.y, z = r.door.z + 1.1}, false, false, false, 0.0) N("ENTITY::SET_ENTITY_HEADING", me, r.way)
      T.wait(400) T.till(9000, function() return N("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", me) == true end) N("ENTITY::FREEZE_ENTITY_POSITION", me, false)
      T.wait(2500)                                 -- the house in full
      local p, x = S.pos(me), (R.within(r, r.door))
      T.game(id .. ": you stand before it", S.far(p, r.door) < 1 and math.abs(p.z - r.door.z - 1) < 0.5, string.format("%s, %.1f m off, %.2f over the ground", r.use, S.far(p, r.door), p.z - r.door.z))
      local a, b = R.world(r, x - 1.4, -5.2, 1.9), R.world(r, x, 0, 1.2)
      cam = N("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
      N("CAM::SET_CAM_ACTIVE", cam, true) N("CAM::SET_CAM_FOV", cam, 65.0) N("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
      N("CAM::SET_CAM_COORD", cam, a, false) N("CAM::POINT_CAM_AT_COORD", cam, b)
      T.wait(500) T.shot(id .. "-" .. r.use) noCam()
    end
  end
end)
T.case("into real rooms, for real: stores", function() if T.rehearsal then return T.skip("stores", "only in the game") end walkThrough(GROUPS[8][2]) end)
T.case("into real rooms, for real: flats one to six", function() if T.rehearsal then return T.skip("flats one to six", "only in the game") end walkThrough(GROUPS[9][2]) end)
T.case("into real rooms, for real: flats seven to eleven", function() if T.rehearsal then return T.skip("flats seven to eleven", "only in the game") end walkThrough(GROUPS[10][2]) end)

T.case("into real houses, for real: church and classroom", function() if T.rehearsal then return T.skip("church and classroom", "only in the game") end walkThrough({"church", "class"}) end)
-- The houses as the court, the prison and the school use them: brought in from where you stand, however far that is, held there, and back. With what is done in them.
local function houseThrough(list)
  if T.rehearsal then return T.skip("houses", "only in the game") end
  local function N(name, ...) return host.native(name, ...) end
  local me = S.me()
  if not me or N("PED::IS_PED_ON_FOOT", me) ~= true then return T.skip("houses", "you are not on foot") end
  T.keep(cfg) for k, v in pairs({rooms = true, guests = true, hours = false, storm = false}) do cfg[k] = v end
  local from, hour, minute, cam = S.pos(me), N("CLOCK::GET_CLOCK_HOURS") or 12, N("CLOCK::GET_CLOCK_MINUTES") or 0, nil
  local function noCam() if cam then N("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) N("CAM::DESTROY_CAM", cam, false) cam = nil end end
  -- The ground of the prison gives four stars after ten seconds, and with stars nobody is let in (2026-12-26: canteen and workshop were refused).
  N("PLAYER::SET_MAX_WANTED_LEVEL", 0) N("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me)
  T.later(function() N("PLAYER::SET_MAX_WANTED_LEVEL", 5) end)
  T.later(function() noCam() N("ENTITY::SET_ENTITY_VISIBLE", me, true) S.still(me) R.stopped() N("CLOCK::SET_CLOCK_TIME", hour, minute, 0, false) N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, from, false, false, false, 0.0) N("ENTITY::FREEZE_ENTITY_POSITION", me, false) end)
  local function view(r, name, a, b)
    cam = N("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    N("CAM::SET_CAM_ACTIVE", cam, true) N("CAM::SET_CAM_FOV", cam, 75.0) N("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    N("CAM::SET_CAM_COORD", cam, R.world(r, a[1], a[2], a[3]), false) N("CAM::POINT_CAM_AT_COORD", cam, R.world(r, b[1], b[2], b[3]))
    N("ENTITY::SET_ENTITY_VISIBLE", me, name:find("-in", 1, true) == nil)      -- there the camera stands where you stand: on 2026-12-26 it looked out of the head
    T.wait(400) T.shot(name) noCam() N("ENTITY::SET_ENTITY_VISIBLE", me, true)
  end
  N("CLOCK::SET_CLOCK_TIME", 12, 0, 0, false)
  local word = vh.every(4000, function() T.emit("inside_hold", {from = "shops-test"}) end) T.later(function() vh.cancel(word) end)
  for _, one in ipairs(list) do
    local id = one[1]
    local r = R.houses[id] local o, people = r.plan, {}
    for name in pairs(o.spots) do people[#people + 1] = name end
    T.mark() local t = vh.ticks()
    T.emit("inside_go", {from = "shops-test", id = id, people = people, text = id})
    T.till(45000, function() return T.sent("inside_ready") > 0 end)
    local _, v = T.sent("inside_ready")
    T.game(id .. ": brought in", v ~= nil and v.ok == true, v and string.format("%s, %d ms", tostring(v.why or "ready"), vh.ticks() - t) or "no answer in 45 s")
    if v and v.ok then
      T.till(5000, function() return not select(3, R.now()) end)
      local a, i = R.now()
      T.value(id .. ": made", string.format("%d of %d things, %d people, without %s, held %s", #a.things, #o.blocks, #a.people, tostring(a.without), tostring(i and i.held)))
      T.game(id .. ": nothing is missing", a.without == nil, tostring(a.without))
      faces(id, r, a.staff and a.staff.ped)
      T.wait(1500) T.shot(id .. "-inside")
      local w = (o.box[1] + o.box[2]) / 2
      view(r, id .. "-in", {o.enter[1], eye(o.enter), 1.75}, {w, o.box[4], 1.0}) local c = o.order or {w, o.box[4] - 0.3} view(r, id .. "-back", {c[1], c[2], 1.75}, {o.enter[1], 0.5, 1.1})
      local held, path = true, ""
      for _, q in ipairs({{"INPUT_MOVE_UD", -1.0}, {"INPUT_MOVE_LR", 1.0}, {"INPUT_MOVE_UD", 1.0}, {"INPUT_MOVE_LR", -1.0}}) do
        local to = vh.ticks() + 1300
        repeat N("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, vh.joaat(q[1]), q[2]) vh.wait(1) until vh.ticks() >= to
        T.wait(150)
        local x, y, z = R.within(r, S.pos(me))
        path = path .. string.format("%.1f %.1f %.2f, ", x, y, z)
        held = held and x > o.size[1] - 0.1 and x < o.size[2] + 0.1 and y > 0.1 and y < o.size[3] + 0.1 and math.abs(z - 1) < 0.35
      end
      T.game(id .. ": it holds you on all four sides", held, path)
      local crew = R.now() and R.now().people or {}
      if #crew > 0 then
        local wrong, list = 0, {}
        for _, q in ipairs(crew) do
          local d = S.there(q.ped) and (math.deg((N("ENTITY::GET_ENTITY_HEADING", q.ped) or 0) - (q.way or 0)) + 180) % 360 - 180 or 0
          list[#list + 1] = string.format("%s %.0f", tostring(q.pose), d) if math.abs(d) >= 50 then wrong = wrong + 1 end
        end
        T.game(id .. ": everybody faces the way planned", wrong == 0, table.concat(list, ", ") .. " degrees off")
      end
      for _, name in ipairs(one[2]) do                -- what you do there, seen from the side
        local q = o.spots[name]
        local pose = one[3] and one[3][name] or q.pose
        N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, R.world(r, q.x, q.y, 1.05), false, false, false, 0.0) N("ENTITY::SET_ENTITY_HEADING", me, r.way + math.rad(q.turn)) T.wait(500)
        S.pose(me, pose) T.wait(2500)
        local side = q.x > w and -1.9 or 1.9
        local at = one[4] and one[4][name] or {q.x + side, math.max(0.6, q.y - 1.2)}
        view(r, id .. "-" .. name, {at[1], at[2], 1.7}, {q.x, q.y, 0.9}) S.still(me) T.wait(600)
      end
      T.emit("inside_leave", {from = "shops-test"}) T.till(20000, function() return T.sent("inside_left") > 0 and not select(3, R.now()) end)
      local p = S.pos(me) T.game(id .. ": back where you came from", S.far(p, from) < 1.5 and math.abs(p.z - from.z) < 0.7, string.format("%.1f m, %.2f m", S.far(p, from), p.z - from.z))
    end
  end
end
T.case("into real houses, for real: church and court room", function() houseThrough({{"church", {"aisle", "box"}, {aisle = "inspect"}}, {"court", {"stand"}}}) end)
T.case("into real houses, for real: the rooms of the prison", function() houseThrough({{"cell", {"bed"}, nil, {bed = {0.1, 2.2}}}, {"canteen", {"table"}}, {"work", {"boxes", "mat"}}}) end)

-- Somebody set down with SET_ENTITY_COORDS_NO_OFFSET turns to the north by themselves one to four seconds later (turn-probe, 2026-12-26). Does it help to
-- turn them right after? Hospital, police stations and the infirmary do only that. Degrees off: right after, after 0.3, 1.5, 4 and 8 s.
T.case("setting somebody down, for real", function()
  local function N(name, ...) return host.native(name, ...) end
  local me, key = S.me(), vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00")
  if T.rehearsal then return T.skip("setting somebody down", "only in the game") end
  if not me or not key or vh.mission() then return T.skip("setting somebody down", "nobody there, no model, or a mission is running") end
  local WAYS = {"only set down", "then the heading", "then the heading and the wanted heading", "then only the wanted heading", "then the heading, frozen", "then the heading, a posture 0.6 s later"}
  local peds, off, way = {}, {}, 2.0              -- radians: 115 degrees, not north
  T.later(function() for _, p in pairs(peds) do if S.there(p) then vh.delete(p) end end end)
  local function look() for i = 1, #WAYS do
    local h = S.there(peds[i]) and N("ENTITY::GET_ENTITY_HEADING", peds[i])
    off[i][#off[i] + 1] = h and string.format("%.0f", (math.deg(h - way) + 180) % 360 - 180) or "gone"
  end end
  for i = 1, #WAYS do
    off[i] = {}
    local p = vh.spawn_ped(key, N("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me, {x = (i - 3.5) * 1.6, y = 5.0, z = 0.3}), way)
    if S.there(p) then
      peds[i] = p
      N("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
      N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", p, S.pos(p), false, false, false, 0.0)
      if i ~= 1 and i ~= 4 then N("ENTITY::SET_ENTITY_HEADING", p, way) end
      if i == 3 or i == 4 then N("PED::SET_PED_DESIRED_HEADING", p, way) end
      if i == 5 then N("ENTITY::FREEZE_ENTITY_POSITION", p, true) end
    end
  end
  look() T.wait(300) look() T.wait(300)
  if S.there(peds[6]) then S.pose(peds[6], "arms") end
  T.wait(900) look() T.wait(2500) look() T.wait(4000) look()
  T.shot("set-down")
  for i, w in ipairs(WAYS) do T.value(w, "off by " .. table.concat(off[i], ", ") .. " degrees") end
end)

-- How strong the light of a fire has to be that reaches 7 m (Outdoors asks): the same place at night without it, and with three strengths.
T.case("the light of a fire at night, for real", function()
  local function N(name, ...) return host.native(name, ...) end
  local me = S.me()
  if T.rehearsal then return T.skip("the light of a fire", "only in the game") end
  if not me or not vh.has("hold_lights") then return T.skip("the light of a fire", "nobody there, or this menu cannot hold a light") end
  local hour, minute = N("CLOCK::GET_CLOCK_HOURS") or 12, N("CLOCK::GET_CLOCK_MINUTES") or 0
  T.later(function() vh.hold_lights({}) N("CLOCK::SET_CLOCK_TIME", hour, minute, 0, false) end)
  N("CLOCK::SET_CLOCK_TIME", 1, 0, 0, false) T.wait(2500)
  local p, a = S.pos(me), N("ENTITY::GET_ENTITY_HEADING", me)
  local at = {x = p.x - math.sin(a) * 2.5, y = p.y + math.cos(a) * 2.5, z = p.z - 0.6}
  T.shot("fire-none")
  for _, power in ipairs({300, 3000, 30000}) do
    local frames, missed = 0, 0
    local id = vh.every(100, function() local ok, f, m = vh.hold_lights({{x = at.x, y = at.y, z = at.z, r = 255, g = 140, b = 50, range = 7.0, intensity = power}}, 600) if ok then frames, missed = f or 0, m or 0 end end)
    T.wait(900) T.shot("fire-" .. power)
    vh.cancel(id) vh.hold_lights({}) T.wait(700)
    T.value("fire, strength " .. power, string.format("%s pictures, %s missed", tostring(frames), tostring(missed)))
  end
  T.look("a fire's light", "fire-none, fire-300, fire-3000, fire-30000: which one looks like a fire with 7 m around it")
end)

T.case("Map markers asks for the rooms", function()
  start()
  local all, emit = {}, host.emit
  T.fakeVh("emit", function(name, x) if name == "rooms" then all[#all + 1] = x end return emit(name, x) end)
  T.emit("rooms_ask", {}) T.wait(1800)
  local ids, parts, bad, most, seen = {}, nil, nil, 0, 0
  for _, v in ipairs(all) do
    parts, most, seen = v.parts, math.max(most, #v.list), seen + 1
    for _, p in ipairs(v.list) do if ids[p.id] or type(p.name) ~= "string" or type(p.kind) ~= "string" or type(p.x) ~= "number" then bad = p.id end ids[p.id] = p end
  end
  local n = 0 for _ in pairs(ids) do n = n + 1 end
  T.ok("all of them, each once, in parts an event can carry", seen == parts and n == #R.list + #H.real.LIST and bad == nil and most <= 200, seen .. " parts, " .. n .. " rooms, " .. tostring(bad))
  cfg.rooms, all = false, {} T.emit("rooms_ask", {}) T.wait(200)
  T.ok("switched off: an empty list", #all == 1 and #all[1].list == 0)
end)

-- What the game says is there (question 362, 2026-12-26): "health" holds explosives, "reading" the notes and safe codes of the story.
T.case("goods: every shop has what belongs there", function()
  start()
  local ALL = {health = {[0x11B52F05] = "Adrenaline", [0xDBECA8C0] = "Vape", [0xD2801C3F] = "First aid kit", [0xBFD0C5C4] = "Ammo kit", [0x083E46A4] = "Explosives kit", [0xA1DE5A95] = "Joint", [0x3C9C3511] = "Cigarettes", [0x71368DCF] = "Energy bar"},
    reading = {[0x4AB597E2] = "Safe code", [0x0E53DEBA] = "Photo with a clue", [0x0B193C16] = "Note", [0xF3CD501D] = "Magazine", [0xC61F48CB] = "Comic", [0x65A6E76C] = "Parking ticket"},
    tools = {[0xDDFAAE18] = "USB stick", [0xEE916660] = "Pick gun", [0xAD4C3FAF] = "Cable ties", [0xCBBC1170] = "Police radio"},
    food = {[0xF7680B7A] = "Apple", [0x24EF3D35] = "Mutant strawberry", [0xD36B5C2B] = "Coffee grounds"}, films = {[0x51AAD076] = "Film"}}
  T.fakeVh("goods", function(g) local out = {} for h, name in pairs(ALL[g] or {}) do out[#out + 1] = {hash = h, name = name} end return out end)
  local function has(kind)
    local out = {} for _, a in ipairs((H.goods.stock(kind, {key = "t" .. kind, x = 0, y = 0, z = 0, factor = 1}))) do if a.hash then out[a.hash] = a end end
    return function(...) for _, h in ipairs({...}) do if not out[h] then return false end end return true end, function(...) for _, h in ipairs({...}) do if out[h] then return false end end return true end, out
  end
  local yes, no, all = has("pharmacy")
  T.ok("pharmacy: medicine", yes(0x11B52F05, 0xD2801C3F)) T.ok("no explosives, no smokes", no(0xBFD0C5C4, 0x083E46A4, 0xA1DE5A95, 0xDBECA8C0, 0x3C9C3511))
  T.ok("bandages and painkillers, which the game puts in no group", yes(0xA059B91C, 0x3ADCAB33) and all[0xA059B91C].price > 0 and all[0xA059B91C].name == "Gauze")
  for _, kind in ipairs({"market", "gifts", "books"}) do yes, no = has(kind) T.ok(kind .. ": magazines and comics", yes(0xF3CD501D, 0xC61F48CB)) T.ok(kind .. ": nothing of the story", no(0x4AB597E2, 0x0E53DEBA, 0x0B193C16, 0x65A6E76C)) end
  yes, no = has("market") T.ok("supermarket", yes(0xF7680B7A, 0x3C9C3511, 0xD2801C3F) and no(0xBFD0C5C4, 0x083E46A4, 0xA1DE5A95, 0x24EF3D35, 0xD36B5C2B))
  yes, no = has("electronics") T.ok("electronics", yes(0xDDFAAE18, 0xCBBC1170, 0x51AAD076) and no(0xEE916660, 0xAD4C3FAF))
  yes, no = has("tools") T.ok("hardware", yes(0xEE916660, 0xAD4C3FAF) and no(0xDDFAAE18, 0xCBBC1170))
  open("pawn", "Test Pawn")
  T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 7) T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", function(_, h) return ALL.reading[h] and 1 or 0 end)
  H.visit.bag = nil
  local took = {} for _, t in ipairs(H.desks.bag(H.visit)) do took[t.hash] = true end
  T.ok("pawn shop: takes a magazine, but no safe code and no clue", took[0xF3CD501D] and took[0xC61F48CB] and not took[0x4AB597E2] and not took[0x0E53DEBA] and not took[0x0B193C16])
  yes = has("vape") T.ok("vape shop", yes(0xDBECA8C0, 0xA1DE5A95, 0x3C9C3511))
end)

T.case("offices show what other parts have for them", function()
  start()
  local did, emit = {}, host.emit
  local TOLD = {web_do = true, contact_call = true, doc_do = true, counter_do = true, office_do = true}
  T.fakeVh("emit", function(name, v) if TOLD[name] then did[#did + 1] = name .. " " .. tostring(v.act) end return emit(name, v) end)
  local jobs = {from = "work", id = "jobs", name = "Job board", items = {{kind = "head", text = "Reliability", right = "50 of 100"}, {text = "Dish washer", right = "$80", open = "o1"}, {text = "Lead me there", act = "way"}, {kind = "button", text = "Break off", act = "stop"}}, pages = {o1 = {{kind = "head", text = "Dish washer"}, {kind = "button", text = "Take it", act = "take:x"}}}}
  open("jobs", "Test Jobs") T.emit("web_site", jobs) T.emit("web_site", {from = "news", id = "news", items = {{text = "Something else"}}}) T.wait(60)
  local p = look("") T.ok("the job board", item(p, "Dish washer") ~= nil and item(p, "Something else") == nil and item(p, "Lead me there") == nil and item(p, "Reliability").kind == "head")
  press(item(p, "Dish washer").open, "Take it") T.ok("a job taken: told to the part, and you leave the counter", did[#did] == "web_do take:x" and H.visit == nil, tostring(did[#did]))
  open("law", "Test Law") T.emit("docs", {from = "court", list = {{id = "matter", name = "Court", items = {{kind = "card", text = "Speeding", fields = {{"When", "tomorrow"}}}, {kind = "button", text = "Hire a good lawyer", right = "$500", act = "good"}}}, {id = "reg", items = {{text = "Other paper"}}}}})
  T.emit("office_case", {from = "court-office", id = "c1", office = "court", title = "Small claims: a fence", text = "Against Bob, $300.", acts = {{act = "go", text = "Settle it", right = "$100"}}, due = S.day()}) T.wait(60)
  p = look("") T.ok("your case at the lawyer, and the small claims", item(p, "Hire a good lawyer") ~= nil and item(p, "Small claims") ~= nil and item(p, "Small claims").right == "today" and item(p, "Other paper") == nil)
  press("", "Hire a good lawyer") T.ok("hired, and you stay at the counter", did[#did] == "doc_do good" and H.visit ~= nil, did[#did])
  press(item(look(""), "Small claims").open, "Settle it") T.ok("a matter of an office", did[#did] == "office_do go", did[#did]) T.emit("office_said", {from = "court-office", id = "c1", text = "Settled then.", ok = true}) T.wait(60) T.ok("and its answer", H.visit.says == "Settled then.", tostring(H.visit.says))
  T.emit("office_case_drop", {from = "court-office", id = "c1"}) T.wait(60) T.ok("gone", item(look(""), "Small claims") == nil)
  local function town(from, id, title) T.emit("office_case", {from = from, id = id, office = "town", title = title, text = title, acts = {{act = "x", text = "Do it"}}}) end
  local function order() local at = {} for i, r in ipairs(look("")) do at[tostring(r.text)] = i end return at end
  open("town", "Test Hall") town("city-services", "address", "An address") town("business", "reg:1", "Register a bar") town("city-services", "camp", "The camping permit") T.wait(60)
  local at = order() T.ok("a city office: by title, one heading", at["Your matters"] == 1 and at["Trade and permits"] == nil and at["An address"] == 2, tostring(at["An address"]))
  H.visit.place.trade = true at = order()
  T.ok("the authority of the state: trade and permits first", at["Trade and permits"] == 1 and at["Register a bar"] == 2 and at["The camping permit"] == 3 and at["Your matters"] == 4 and at["An address"] == 5, tostring(at["Your matters"]))
  T.emit("office_case_drop", {from = "city-services", id = "address"}) T.wait(60) at = order() T.ok("nothing else: no second heading", at["Trade and permits"] == 1 and at["Your matters"] == nil)
  T.emit("office_case_drop", {from = "business", id = "reg:1"}) T.emit("office_case_drop", {from = "city-services", id = "camp"}) town("city-services", "address", "An address") T.wait(60)
  at = order() T.ok("no trade: as in every city office", at["Your matters"] == 1 and at["Trade and permits"] == nil) T.emit("office_case_drop", {from = "city-services", id = "address"})
  T.ok("only the Harrelson Building is that authority", H.real.LIST[1].place.trade == true and H.real.LIST[2].place.trade == nil)
  open("insurance", "Test Insurance") T.wait(1700) T.ok("nobody answers: it says which part is missing", look("")[1].text:find("Economy", 1, true) ~= nil, look("")[1].text)
  T.emit("counter", {from = "economy", kind = "insurance", items = {{text = "Legal insurance", right = "off", confirm = "Take it out?", act = "row:Legal insurance"}}}) T.wait(60)
  press("", "Legal insurance") T.ok("a contract", did[#did] == "counter_do row:Legal insurance", did[#did]) T.emit("counter_said", {from = "economy", text = "Signed.", ok = true}) T.wait(60) T.ok("signed", H.visit.says == "Signed.")
end)

T.case("jeweller, fence and a flat", function()
  start()
  local bag = {[101] = 1, [202] = 1}
  T.fakeVh("goods", function(g) return g == "valuables" and {{hash = 101, name = "Gold ring"}} or g == "loot" and {{hash = 202, name = "Stolen watch"}} or {} end)
  T.keep(H.goods) H.goods.bagOf = function() return 7 end H.goods.count = function(_, h) return bag[h] or 0 end
  T.fakeVh("take_item", function(h) bag[h] = nil return true end)
  open("pawn", "Test Pawn") local usual = H.desks.offer(H.visit, H.desks.bag(H.visit)[1])
  open("jewel", "Test Jewels") local p = look("")
  T.ok("the jeweller takes the ring, pays better, and not the watch", item(p, "Gold ring") ~= nil and item(p, "Stolen watch") == nil and H.desks.offer(H.visit, H.desks.bag(H.visit)[1]) > usual)
  T.ok("and keeps nothing for you", item(look(item(p, "Gold ring").open), "Pawn it") == nil)
  open("fence", "Test Fence") p = look("") T.ok("the fence takes both", item(p, "Gold ring") ~= nil and item(p, "Stolen watch") ~= nil)
  T.mark() press(item(p, "Stolen watch").open, "Sell it") T.till(4000, function() return bag[202] == nil and select(1, T.purse()) > 1000 end) T.ok("sold without a question, and nobody writes it down", bag[202] == nil and T.sent("offence") == 0 and select(1, T.purse()) > 1000, "$" .. T.purse())
  open("flat", "Motel room") p = look("") T.ok("a flat: one room, nobody to talk to", item(p, "The room") ~= nil and item(p, "Suite") == nil and item(p, "Talk to") == nil)
  press("", "The room") T.till(1500, function() return my.room ~= nil end) T.ok("rented", my.room ~= nil and my.room.name == "Motel room") T.ok("sleep, shower, breakfast", item(look(""), "Lie down for a while") ~= nil and item(look(""), "Have a shower") ~= nil)
  T.mark() press("", "Have a shower") T.ok("clean", T.sent("washed") == 1) my.room = nil
end)

-- ---------------------------------------------------------------- the till, the pump, the bag
-- Every way a dollar takes through till.lua (a bank that never answers, a save, a load, a death, the two of them) is walked in
-- tests/till_test.lua, outside the game and without its clock: this file has 300 s for all counters. Here: that the real host fits to it.
T.case("the till: what a booking is for, and one that the game took back", function()
  start()
  local before, add, why = T.purse(), host.cash_add, nil
  T.fakeVh("cash_add", function(n, text) why = text return add(n, text) end)
  H.till.give(40, {what = "Test ring, sold", kind = "sale"}) T.till(3000, function() return T.purse() == before + 40 end)
  T.ok("the account book of the menu hears what it was for", T.purse() == before + 40 and why == "Test ring, sold", tostring(why))
  T.purse(before) T.emit("ledger_new", {id = 7, mod = "shops", pot = "cash", sum = -40, why = "did not go through"}) T.wait(100)
  T.ok("it says later that it did not go through: owed again", H.till.owed() == 40, "$" .. H.till.owed())
  T.till(4000, function() return T.purse() == before + 40 end)
  T.ok("and given again, told once", T.purse() == before + 40 and H.till.owed() == 0 and T.sent("income") == 1, "$" .. T.purse() .. ", told " .. T.sent("income") .. " times")
end)

T.case("the pump: taken away is not driven off, and each fills up for themselves", function()
  start()
  local far, who = 0, 0xA1
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = at.x + far, y = at.y, z = at.z} end)
  T.fakeVh("model_key", function() return who end)
  local function owe(sum) far = 0 my.debt = {sum = sum, what = "x", place = {kind = "pump", name = "Test Fuel", x = at.x, y = at.y, z = at.z, key = "elsewhere"}, at = 0, who = "A1"} T.mark() T.wait(600) end
  owe(20) local bank = select(2, T.purse())
  far = 900 T.wait(1600)
  T.ok("900 m away at once: nobody drove there. The card, and no thief", my.debt == nil and T.sent("offence") == 0 and T.sent("deed") == 0 and select(2, T.purse()) == bank - 20, T.sent("offence") .. " offences, account " .. select(2, T.purse()))
  T.ok("and it says so", T.told("charges your card"), T.notices())
  owe(20) who = 0xB2 far = 900 T.wait(1600)
  T.ok("the other one is played, far away: the debt waits for whoever filled up", my.debt ~= nil and not my.debt.ran and not my.debt.warned and T.sent("offence") == 0)
  who = 0xA1 T.purse(5, 0) T.fakeVh("better", {running = function(id) return id == "economy" end}) T.wait(1600)
  local n, b = T.sent("bill")
  T.ok("back, with no money on the card and none in the wallet: a bill, where Economy keeps them", my.debt == nil and n == 1 and b.amount == 20 and b.from == "Test Fuel" and b.kind == "car" and T.told("sends you a bill") and T.sent("offence") == 0, n .. " bills")
  -- the setting off: the station gets nothing, as before 1.1. The look at the debt is called here, the clock of the test is nearly used up
  T.toggle("Fuel that nobody could charge becomes a bill", false)
  far = 900 my.debt = {sum = 20, what = "x", place = {kind = "pump", name = "Test Fuel", x = at.x, y = at.y, z = at.z, key = "elsewhere"}, at = 0, who = "A1", card = true, warned = true}
  T.mark() T.need("runaway", "=pump")()
  T.ok("the setting off: no bill, the fuel is free as it was", my.debt == nil and T.sent("bill") == 0 and not T.told("sends you a bill") and T.sent("offence") == 0 and T.purse() == 5, T.sent("bill") .. " bills, $" .. T.purse())
  T.toggle("Fuel that nobody could charge becomes a bill", true)
end)

T.case("goods: what came and was eaten is not paid back", function()
  start()
  open("market") H.view("")
  local a
  for _, x in ipairs(H.visit.stock) do if x.hash and not a then a = x end end
  local count = 4
  T.fakeVh("give_item", function() return true end)
  T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 7) T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", function() return count end)
  H.visit.basket[a.id] = 2 H.pace = 100 T.later(function() H.pace = 4000 end) H.goods.pay(H.visit) T.wait(150) count = 5 T.wait(150) count = 4
  T.till(2000, function() return H.goods.waiting() == 0 end) T.till(1500, function() return H.till.owed() == 0 end)
  T.ok("one of two came and is eaten at once: one is paid back, not two", select(1, T.purse()) == 1000 - a.price and H.till.owed() == 0, "$" .. T.purse() .. ", one costs $" .. a.price)
end)

T.case("nothing here: one sentence under a sign", function()
  start()
  H.visit = nil local p = H.view("") T.ok("nobody at the counter", p.empty and p.empty.text == "Nobody is here." and #p == 1, p.empty and p.empty.text)
  open("market") local k = H.visit.k local real = k.view T.later(function() k.view = real end)
  local wrong = T.need("wrong") T.set("wrong", true) T.later(function() T.set("wrong", wrong) end)      -- it writes each fault to the log once
  k.view = function() error("broken for the test") end
  p = H.view("x") T.ok("out of order, in red", p.empty and p.empty.tone == "bad" and p.empty.text:find("out of order", 1, true), p.empty and p.empty.text)
  k.view = function() return {{kind = "text", text = "All cars are out today."}} end
  p = H.view("x") T.ok("a page of one sentence", p.empty and p.empty.text == "All cars are out today.", p.empty and p.empty.text)
  k.view = function() return {{kind = "text", text = "All cars are out today."}, {text = "Come back tomorrow", open = "y"}} end
  p = H.view("x") T.ok("with something to choose it stays a list", p.empty == nil)
end)

T.case("off: nothing is left", function()
  start()
  open("market") T.emit("place_found", {["for"] = "shops", list = {}}) T.wait(100)
  for _, k in ipairs(H.KINDS) do if not k.room then T.toggle(k.name, false) end end T.toggle("Rooms behind windows and doors", false) T.wait(700)
  T.ok("the open page closes with its switch", H.visit == nil)
  for _, k in ipairs(H.KINDS) do
    around({place(k.kinds[1] or "food")}) local ok, why = H.enter(k, H.places()[1]) if ok or not k.shut and not why:find("switched off", 1, true) then T.fail(k.name .. " opens although it is off", tostring(why)) end
  end
  T.wait(1500) local q = T.panel() T.ok("no prompt for any of them", q == nil or q.kind ~= "prompt", q and q.kind .. ": " .. tostring(q.text))
end)
