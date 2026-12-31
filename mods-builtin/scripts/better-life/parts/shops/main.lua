-- Shops and counters: full screens of our own for cash machines, pumps, shops, the bank, hotels and hire cars, with somebody behind the
-- counter who remembers you. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), a part of Better Life, off until you switch it on. In
-- testing: nothing of it has been seen in the game yet.
--   how it opens   over the game's own menu (event "game_screen": "shop_menu", "atm"), or by a prompt where you stand still at a place
--   which shop     the game does not say it. The nearest place of Map markers ("place_find") decides, or what you said it was: "This is
--                  not right" on every page, remembered for that spot. A tailor, a barber or a workshop stays the game's
--   the screens    vh.screen, vh.screen_open, vh.screen_close, vh.screen_refresh: asked for by name each time. Without them nothing opens
--   till.lua       every payment, and the money back when something could not be given
--   people.lua     who stands there, what they remember, what they say
--   goods.lua      shelves: supermarket, snack bar, restaurant, café, bar, pharmacy, electronics. prices.txt has all prices and rules
--   rooms.lua      rooms you walk into, 1,360 of them: what stands behind the windows, made to hold you (plans.txt, rooms.txt)
--   houses.lua     church, court room, classroom, the rooms of the prison (houses.txt): what there is to do in a church
--   real.lua       receptions of the game in halls you walk into from the street: city office, lawyer, insurance, job centre, estate agent
--                  in Hamlet whose door we unlock, and
--                  the counters of real shops and banks (counters.txt), each only while somebody of the game is at work there
--   offices.lua    what an office is for: the matters and pages of other parts at a counter, insurance, a doctor's practice
--   teller.lua     cash machine and bank counter      pump.lua   fuel, charging, car wash
--   guns.lua       the gun shop (guns.txt)            desks.lua  pawn shop, hotel, hire cars (cars.txt)
-- During a mission nothing opens. Danger closes a page at once.

local ID = "shops"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local cfg = vh.store.get("cfg", {})
local my = vh.store.get("my", {})
local H = {ID = ID, S = S, cfg = cfg, my = my, tick = {}, over = {}, pace = 4000}      -- pace: ms between two looks into the bag
local page, build = vh.page("Shops and counters"), nil

local function n(name, ...) return vh.native(name, ...) end
local function save() vh.store.set("my", my) end
H.n, H.save = n, save
function H.log(...) vh.log("shops: " .. string.format(...)) end
function H.say(text) vh.notify("Shops: " .. text) end
function H.money(v)
  local s = tostring(math.floor(math.abs(v) + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "")
  return (v < 0 and "-$" or "$") .. s
end
function H.clamp(v, a, b) return v < a and a or v > b and b or v end
function H.mix(...) return vh.joaat(table.concat({...}, "/")) end      -- the same words give the same number: what a shop has today
function H.inMission() return vh.has("mission") and vh.mission() ~= false end
function H.host(name) return vh.has(name) and vh[name] or nil end
function H.fresh(at, ms) return vh.ticks() - at < ms end

-- id, name, kinds of Map markers, look, window (nil: a card), the game's own menu it lies over, reach of the prompt, words of the prompt
local KINDS = {
  {id = "atm", name = "Cash machine", kinds = {"atm"}, look = "machine", over = "atm", ask = "Use the cash machine", icon = "card",
    reach = 0},                                   -- no prompt of ours: the game has one right in front of each machine, and our page lies over the one it opens. With 6 m it stood all over a bank (the user, 2026-12-30)
  {id = "pump", name = "Fuel station", kinds = {"gas"}, look = "machine", reach = 30, car = true, ask = "Use the pump", icon = "pump"},
  {id = "charge", name = "Charging point", kinds = {"charger"}, look = "machine", reach = 14, car = true, ask = "Plug in", icon = "bolt"},
  {id = "wash", name = "Car wash", kinds = {"wash"}, look = "machine", reach = 25, car = true, ask = "Choose a wash", icon = "drop"},
  {id = "market", name = "Supermarket", kinds = {"shop"}, look = "shelf", over = "shop_menu", reach = 14, ask = "Go shopping", icon = "bag"},
  {id = "snack", name = "Snack bar", kinds = {"snack"}, look = "shelf", over = "shop_menu", reach = 9, ask = "Get a snack", icon = "bag"},
  {id = "food", name = "Restaurant", kinds = {"food"}, look = "shelf", over = "shop_menu", reach = 14, ask = "Have something to eat", icon = "fork"},
  {id = "bar", name = "Bar", kinds = {"bar", "club"}, look = "shelf", over = "shop_menu", reach = 14, ask = "Sit down at the bar", icon = "glass"},
  {id = "pharmacy", name = "Pharmacy", kinds = {"pharmacy"}, look = "shelf", over = "shop_menu", reach = 14, ask = "Go to the pharmacist", icon = "pill"},
  {id = "electronics", name = "Electronics shop", kinds = {"electronics"}, look = "shelf", over = "shop_menu", reach = 14, ask = "Look at the electronics", icon = "screen"},
  {id = "gun", name = "Gun shop", kinds = {"gun"}, look = "case", over = "shop_menu", reach = 14, ask = "Look into the case", icon = "gun"},
  {id = "pawn", name = "Pawn shop", kinds = {"pawn"}, look = "counter", over = "shop_menu", reach = 14, ask = "Talk to the pawnbroker", icon = "card"},
  {id = "bank", name = "Bank counter", kinds = {"bank", "loan"}, look = "counter", window = "strip", reach = 16, ask = "Go to the counter", icon = "bank"},
  {id = "hotel", name = "Hotel desk", kinds = {"hotel"}, look = "counter", reach = 18, ask = "Go to the desk", icon = "bed"},
  {id = "rental", name = "Car rental", kinds = {"rental"}, look = "counter", reach = 20, ask = "Ask for a hire car", icon = "car"},
  -- Only in the rooms you walk into (rooms.lua), on one switch
  {id = "cafe", name = "Café", room = true, look = "shelf", ask = "Order at the counter", icon = "cup"},
  {id = "fast", name = "Fast food", room = true, look = "shelf", ask = "Order at the counter", icon = "fork"},
  {id = "liquor", name = "Liquor store", room = true, look = "shelf", ask = "Look at the shelves", icon = "glass"},
  {id = "vape", name = "Vape shop", room = true, look = "shelf", ask = "Look at the shelves", icon = "bag"},
  {id = "gifts", name = "Souvenir shop", room = true, look = "shelf", ask = "Look at the shelves", icon = "bag"},
  {id = "books", name = "Books and papers", room = true, look = "shelf", ask = "Look at the shelves", icon = "book"},
  {id = "tools", name = "Tools and parts", room = true, look = "shelf", ask = "Look at the shelves", icon = "wrench"},
  {id = "wear", name = "Clothes shop", room = true, shut = true,      -- nothing is sold here until there is something worth it: for clothes the game's own shops are the right ones (the user, 2026-12-30)
    look = "shelf", ask = "Ask somebody", icon = "shirt"},
  {id = "salon", name = "Hairdresser", room = true, look = "shelf", ask = "Ask for a chair", icon = "scissors"},
  {id = "tattoo", name = "Tattoo studio", room = true, look = "shelf", ask = "Ask for a drawing", icon = "needle"},
  {id = "jewel", name = "Jeweller", room = true, look = "counter", ask = "Talk to the jeweller", icon = "gem"},
  {id = "fence", name = "Empty shop", room = true, look = "counter", ask = "Talk to them", icon = "card"},
  {id = "flat", name = "Flat to let", room = true, look = "counter", ask = "See to the room", icon = "home", staff = false},
  {id = "town", name = "City office", room = true, look = "counter", ask = "Go to the counter", icon = "hall"},
  {id = "jobs", name = "Job centre", room = true, look = "counter", ask = "Go to the counter", icon = "home"},
  {id = "school", name = "Driving school", room = true, look = "counter", ask = "Go to the counter", icon = "car"},
  {id = "homes", name = "Estate agent", room = true, look = "counter", ask = "Go to the counter", icon = "home"},
  {id = "insurance", name = "Insurance office", room = true, look = "counter", ask = "Go to the counter", icon = "shield"},
  {id = "law", name = "Law office", room = true, look = "counter", ask = "Go to the counter", icon = "scales"},
  {id = "practice", name = "Doctor's practice", room = true, look = "counter", ask = "Ask for the doctor", icon = "cross"},
}
local BY, OF, ASK = {}, {}, {}
for _, k in ipairs(KINDS) do
  BY[k.id] = k
  k.kinds, k.reach = k.kinds or {}, k.reach or 0
  for _, m in ipairs(k.kinds) do OF[m] = k; ASK[#ASK + 1] = m end
end
H.KINDS, H.BY = KINDS, BY
-- Places with a menu of the game that is none of ours: when one of these is nearest, the game's stays.
local THEIRS = {clothes = true, hair = true, tattoo = true, repair = true, dealer = true}
for m in pairs(THEIRS) do ASK[#ASK + 1] = m end
for _, m in ipairs({"civic", "service", "school"}) do ASK[#ASK + 1] = m end      -- the names of rooms you walk into

local DEFAULT = {prompts = true, hours = true, soldout = true, moods = true, stamps = true, specials = true, alcohol = true, enough = true, medicine = true,
  limit = true, runaway = true, suspicion = true, paper = true, storm = true, guests = true, beside = false, price = 2, card = false, fuelbill = true, trouble = 25, keep = 5}
for _, k in ipairs(KINDS) do if not k.room then DEFAULT["on_" .. k.id] = true end end
if cfg.rooms == nil then cfg.rooms = cfg.on_cafe ~= false end      -- until 2026-12-25 there were eight cafés, on a switch of their own
local function switchedOn(k) return cfg[k.room and "rooms" or "on_" .. k.id] end
H.switchedOn = switchedOn
for k, v in pairs(DEFAULT) do if cfg[k] == nil then cfg[k] = v end end
my.known = type(my.known) == "table" and my.known or {}      -- {x, y, kind, name}: what you said a place is
my.seen = type(my.seen) == "table" and my.seen or {}         -- kinds whose own menu of the game was seen to open

-- ---------------------------------------------------------------------------------------------------- places
local places, placesAt, askedAt, askedFrom = {}, -1e9, -1e9, nil
H.places = function() return places end
local function keyOf(id, x, y) return string.format("%s@%d:%d", id, math.floor(x / 10 + 0.5), math.floor(y / 10 + 0.5)) end
local function place(kind, name, x, y, z, open) return {kind = kind, name = name, x = x, y = y, z = z, open = open, key = keyOf(kind, x, y)} end
H.place = place
-- The map calls everything "shop" that has no kind of its own: a gallery, a furniture store, a skate shop. Only where the name says food or drink is it
-- one of ours: "Go shopping" stood in a hairdresser's, for the gallery next door (2026-12-30).
local FOOD = {"market", "mart", "grocer", "food", "convenience", "corner shop", "general store", "country store", "bodega", "deli", "liquor", "gas", "petrol",
  "pump", "truck stop", "snack", "shopwell", "superprecios", "supermerc", "247", "24hr", "arrow", "ltd", "citrus", "wine", "grog"}
local NOFOOD = {"surf", "nouveau", "creative", "furniture", "thrift", "fashion", "antique", "hardware", "delgado"}
local function feeds(name)
  local s = " " .. tostring(name):lower()
  for _, w in ipairs(NOFOOD) do if s:find(w, 1, true) then return false end end
  for _, w in ipairs(FOOD) do if s:find("%f[%w]" .. w) or #w > 5 and s:find(w, 1, true) then return true end end
  return false
end
H.feeds = feeds
vh.on("place_found", function(_, v)
  if type(v) ~= "table" or v["for"] ~= ID or type(v.list) ~= "table" then return end
  places, placesAt = {}, vh.ticks()
  for _, s in ipairs(v.list) do
    if type(s) == "table" and type(s.x) == "number" and type(s.y) == "number" then
      local what = OF[s.what] and s.what or OF[s.kind] and s.kind or s.what or s.kind
      local k = OF[what]
      if k and k.id == "market" and s.name and not feeds(s.name) then k = nil end
      places[#places + 1] = place(k and k.id or "none", tostring(s.name or (k and k.name) or "Shop"), s.x, s.y, tonumber(s.ground), s.open)
      places[#places].loan, places[#places].what = what == "loan" or nil, s.what or s.kind
    end
  end
end)
local function findPlaces(now, p)
  if now - askedAt < 3000 or askedFrom and S.far(p, askedFrom) < 120 and now - askedAt < 30000 then return end      -- 250 m are known, and no counter reaches further than 30
  askedAt, askedFrom = now, {x = p.x, y = p.y}
  if not (vh.better and vh.better.running("map-markers")) and #places > 0 and now - placesAt > 60000 then places = {} end
  vh.emit("place_find", {["for"] = ID, kinds = ASK, from = 0, to = 250, most = 40})
end
local function known(p, within)                   -- what you said about the spot you stand at
  local best, far
  for _, k in ipairs(my.known) do
    local d = S.far(p, k)
    if d <= within and (not far or d < far) then best, far = k, d end
  end
  return best
end
local function ownPlace(k, p) return place(k.kind, k.name, k.x, k.y, p.z, nil) end
local function nearest(p, within, wanted)
  local best, far
  for _, s in ipairs(places) do
    local d = S.far(p, s)
    if d <= within and (not s.z or math.abs(s.z - p.z) < 25) and (not far or d < far) and (not wanted or wanted(s)) then best, far = s, d end
  end
  return best, far
end
H.nearest = nearest
-- Over a shop menu of the game ours only lies where food and drink are sold: everywhere else the game's own page is the fitting one (2026-12-30).
local FEEDS = {market = true, snack = true, food = true, bar = true}
-- Which shop is it whose menu the game has just opened? A place of ours, or nil and why the game's menu stays.
local function recognise(over, p)
  if over == "atm" then
    local s = nearest(p, 40, function(q) return q.kind == "atm" end)
    return s or place("atm", "Cash machine", p.x, p.y, p.z)
  end
  local said = known(p, 15)
  if said then
    if not BY[said.kind] then return nil, "you said it is none of ours" end
    if not FEEDS[said.kind] then return nil, "no food and no drink there" end
    return ownPlace(said, p)
  end
  -- The game shows the same menu in every clothes shop, and a shoe shop was taken for the bar 25 m away (2026-12-30). How near a point of the map is
  -- says too little. So only a counter whose place we know counts, with you standing at it.
  local c, till = H.real.spot(p)
  if not c then return nil, "you stand at no counter we know" end
  if not FEEDS[c.use] then return nil, c.name .. " sells no food and no drink" end
  local s, d = till.place, S.far(p, till)
  H.log("taken for %s (%s), %.0f m away", s.name, s.kind, d)
  return s
end
local function learn(kind, name)                  -- "This is a ...": remembered for where you stand
  local p = S.me() and S.pos(S.me())
  if not p then return end
  for i = #my.known, 1, -1 do if S.far(my.known[i], p) <= 15 then table.remove(my.known, i) end end
  my.known[#my.known + 1] = {x = math.floor(p.x * 10) / 10, y = math.floor(p.y * 10) / 10, kind = kind, name = name}
  while #my.known > 80 do table.remove(my.known, 1) end
  save()
  H.log("learned: %s at %.0f %.0f", kind, p.x, p.y)
end
H.learn = learn

-- ---------------------------------------------------------------------------------------------------- a storm
-- Storm season tells it. It ends with "over", when that part is switched off, and at the latest an hour after the last word of it.
local storm                                       -- {state = "warning" or "on", at, with}
local SHELTER = {hotel = true, pharmacy = true}   -- open in a storm, too
function H.storm()
  if storm and (not H.fresh(storm.at, 3600000) or storm.with and not vh.better.running("storm")) then storm = nil end
  return cfg.storm and storm and storm.state or nil
end
vh.on("storm_state", function(_, v)
  if type(v) ~= "table" then return end
  storm = (v.state == "warning" or v.state == "on") and {state = v.state, at = vh.ticks(), with = vh.better ~= nil and vh.better.running("storm")} or nil
  if v.state == "on" and H.storm() then H.people.stormNow() end
end)

-- ---------------------------------------------------------------------------------------------------- the screens
-- H.visit: {k = kind, place, over, screen = key, at, how = "cash" or "card", says, receipt, ...}. One at a time.
local screens = {}                                -- kind and what it lies over -> key of the screen
local wrong = false                               -- a page of ours broke; told once
-- A page that is one sentence and nothing else (sold out, closed, out of order) stands in the middle under a sign. An older menu does not
-- know the field and shows the sentence as before.
local function bare(p)
  local only = p[1]
  if not p.empty and #p == 1 and type(only) == "table" and only.kind == "text" and not p.basket and not (p.groups and #p.groups > 0) then
    p.empty = {text = only.text, tone = only.tone}
  end
  return p
end
local function pageFor(v, path)
  if path == "kind" then
    local p = {title = "What is this?", {kind = "text", text = "The game does not tell a mod which shop this is. Say it once, and it is remembered for this spot."}}
    for _, k in ipairs(KINDS) do
      if FEEDS[k.id] then
        p[#p + 1] = {kind = "button", text = k.name, right = v.k == k and "now" or nil, on = function()
          learn(k.id, v.place.kind == k.id and v.place.name or k.name)
          H.change(k)
        end}
      end
    end
    p[#p + 1] = {kind = "button", text = "None of these", sub = "The game's own menu stays here from now on", on = function() learn("none", "none"); H.leave() end}
    return p
  end
  local shut = H.people.shut(v)
  if shut then return shut end
  if path == "talk" then return H.people.page(v) end
  return v.k.view(v, path)
end
local function view(path)
  local v = H.visit
  if not v then return bare{title = "Closed", {kind = "text", text = "Nobody is here."}} end
  path = path or ""
  local ok, p = pcall(pageFor, v, path)
  if not ok then
    if not wrong then wrong = true; H.log("error on the page %s of %s: %s", path, v.k.id, tostring(p)) end
    return bare{title = v.place.name, {kind = "text", tone = "bad", text = "This counter is out of order. Leave it, and tell us what you did last."}}
  end
  if type(p) ~= "table" then return end
  p.title = p.title or v.place.name
  if not (path == "" and v.k.over == "shop_menu") then bare(p) end      -- there a row to say what shop this is follows
  if v.k.staff ~= false then p.person = p.person or H.people.card(v) elseif v.says then table.insert(p, 1, {kind = "text", tone = v.tone, text = v.says}) end
  p.receipt = p.receipt or v.receipt
  if path == "" and v.k.over == "shop_menu" then
    p[#p + 1] = {kind = "section", text = ""}
    p[#p + 1] = {text = "This is not right", sub = "Say what kind of shop this is", open = "kind"}
  end
  return p
end
H.view = view
local function closed(why)
  local v = H.visit
  if not v then return end
  H.visit, H.leftAt = nil, vh.ticks()
  H.leftOver = v.over == "shop_menu" and H.leftAt or nil
  H.log("%s closed: %s", v.k.id, tostring(why))
  H.people.left(v, why)
  if v.k.left then v.k.left(v, why) end
end
local signOf = {}
local function screenFor(k, over)
  local id = k.room and "room-" .. k.look or k.id .. (over and ".over" or "")      -- the rooms share two: a mod may have 48 in all
  if not screens[id] or signOf[id] ~= k.icon then   -- told again for another symbol: until 2026-12-27 every room kept that of the first one
    local make = H.host("screen")
    if not make then return screens[id] end
    signOf[id] = k.icon
    screens[id] = make{id = "shops." .. id, name = k.room and "Shop" or k.name, look = k.look, window = k.window, place = k.room and "cafe" or k.id, over = over, icon = k.icon, colour = 0x2F6F62, view = view,
      on_close = function(why) if H.visit and H.visit.screen == screens[id] then closed(why) end end}
  end
  return screens[id]
end
-- A mode with rules of its own runs (Outbreak): nobody serves anybody, and the rooms open for that mode only.
do
  local modeAt = -99999
  vh.on("mode_on", function(_, v) if type(v) == "table" then modeAt = v.on == true and vh.ticks() or -99999 end end)
  function H.inMode() return vh.ticks() - modeAt < 10000 end      -- said every three seconds
end
function H.why(k)                                 -- why a counter does not open now, or nil
  if H.inMode() then return "Nobody is there" end
  if not switchedOn(k) then return k.name .. ": switched off" end
  if not (vh.has("screen") and vh.has("screen_open")) then return "This version of VINCO has no screens for shops yet" end
  if H.inMission() then return "Not in a mission" end
  local p = S.me()
  if not p or not S.alive(p) then return "Not now" end
  if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) > 0 then return "Nobody serves you while the police are after you" end
end
function H.enter(k, s, over, path)
  local why = k.shut and "Nothing is sold here yet" or H.why(k)
  if why then return false, why end
  if not over and k.staff ~= false and not SHELTER[k.id] and not (k.id == "rental" and my.rent) and H.storm() == "on" then return false, H.people.stormShut(s) end      -- in the game's own shop you are inside already
  if H.visit then H.leave() end
  local key = screenFor(k, over)
  if not key then return false, "The screen could not be made" end
  local v = {k = k, place = s, over = over, screen = key, at = vh.ticks(), day = S.day(), how = cfg.card and "card" or "cash"}
  H.visit = v
  H.offer()                                       -- the prompt goes
  H.people.enter(v)
  if k.enter then k.enter(v) end
  local ok, no = H.host("screen_open")(key, path or "")
  if not ok then
    H.visit = nil
    H.log("%s did not open: %s", k.id, tostring(no))
    return false, tostring(no or "Not now")
  end
  H.log("%s open: %s%s", k.id, s.name, over and ", over the game's " .. over or "")
  return true
end
function H.leave()
  local v = H.visit
  if not v then return end
  local shut = H.host("screen_close")
  if shut then shut(v.screen) end
  if H.visit == v then closed("closed") end       -- the host tells it itself, or it does not
end
function H.refresh() local f = H.visit and H.host("screen_refresh") if f then f(H.visit.screen) end end
function H.change(k)                              -- the same screen, another shop: closing ours would close the game's menu too
  local v = H.visit
  if not v then return end
  if v.k.left then v.k.left(v, "closed") end
  v.k, v.place = k, place(k.id, k.name, v.place.x, v.place.y, v.place.z)
  v.says, v.receipt, v.stock, v.basket = nil, nil, nil, nil
  H.people.enter(v)
  if k.enter then k.enter(v) end
  local go = H.host("screen_open")
  if go then go(v.screen, "") end
end
function H.tell(text, tone)                       -- what the person or the machine answers; on the screen, or as a note when you have left
  local v = H.visit
  if v then v.says, v.tone = text, tone; H.refresh() else H.say(text) end
end

local function now_after(at) return vh.ticks() - at < 2500 end
-- In some shops of the game (clothes) the key for back opens the pause menu, and with that gone the shop is there again. Laid over it once more,
-- ours could never be left (2026-12-30): from then on the game's own menu has this place for itself.
vh.on("game_screen", function(_, v)
  if type(v) ~= "table" or v.name ~= "pause_menu" or v.open ~= true or not H.leftOver or not H.fresh(H.leftOver, 1500) then return end
  local me = S.me()
  local p = me and S.pos(me)
  if p then H.stuck = {x = p.x, y = p.y, z = p.z, at = vh.ticks()} end
end)
vh.on("game_screen", function(_, v)
  if type(v) ~= "table" or v.name ~= "shop_menu" and v.name ~= "atm" then return end
  H.over[v.name] = v.open == true and vh.ticks() or nil
  if not v.open then if H.visit and H.visit.over == v.name then H.leave() end return end
  if v.name == "atm" and H.leftAt and now_after(H.leftAt) then return H.log("%s of the game is still there: it stays", v.name) end      -- you have just left ours
  if H.inMission() then return H.log("%s of the game opened in a mission: it stays", v.name) end
  local me = S.me()
  local p = me and S.pos(me)
  if not p then return end
  if H.stuck and H.fresh(H.stuck.at, 120000) and S.far(H.stuck, p) < 12 then return H.log("%s of the game stays: it does not close with ours here", v.name) end
  local s, no = recognise(v.name, p)
  if not s then return H.log("%s of the game stays: %s", v.name, no) end
  if my.seen[s.kind] ~= true then my.seen[s.kind] = true; save() end
  local ok, why = H.enter(BY[s.kind], s, v.name)
  if not ok then H.log("%s of the game stays: %s", v.name, why) end
end)

-- ---------------------------------------------------------------------------------------------------- the prompt where you stand
local prompt, prompted                            -- its id; "key|text" of what it offers
function H.offer(s, k, text, price)
  local want = s and s.key .. "|" .. text .. "|" .. tostring(price) or nil
  if want == prompted then return end
  if prompt then vh.note_close(prompt) end
  prompt, prompted = nil, want
  if want and vh.has("prompt") then
    prompt = vh.prompt{text = text, price = price, on_use = function()
      local ok, why = H.enter(k, s)
      if not ok then H.say(why) end
    end}
  end
end
-- At the counter, not somewhere on the grounds (2026-12-29, a petrol station): the map only knows where the building is, but whoever sells there
-- stands behind the till. Staff have models that begin with "s_"; one without a known name counts inside a building. The keepers of four
-- souvenir shops are called "a_..._genshopkeeper", like somebody from the street (2026-12-30).
local AT_COUNTER = {market = true, snack = true, food = true, bar = true, pharmacy = true, electronics = true, gun = true, pawn = true, bank = true, hotel = true, rental = true}
local COUNTER = 3.5
-- A guard in the hall of a bank is at work as well and serves nobody (seen in two banks, 2026-12-30).
local function atWork(q, inside)
  local name = tostring(vh.model_name(vh.model_key(q) or 0) or ""):lower()
  if name:find("guard", 1, true) or name:find("security", 1, true) or name:find("cop", 1, true) or name:find("police", 1, true) then return false end
  return name:sub(1, 2) == "s_" or name:find("shopkeeper", 1, true) ~= nil or inside and (name == "" or name:sub(1, 2) == "0x")
end
local function indoors(me) return (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0) ~= 0 end
H.atWork, H.indoors = atWork, indoors
local function atCounter(p, me, kind)
  local inside = indoors(me)
  for _, q in ipairs(vh.nearby_people(COUNTER + 1, 12)) do
    if S.alive(q) and not S.car(q) and S.far(S.pos(q), p) <= COUNTER and math.abs(S.pos(q).z - p.z) < 1.6 then
      if atWork(q, inside) and (kind ~= "bank" or H.real.facing(me, p, q)) then return true end
    end
  end
  return false
end
H.atCounter = atCounter
local stillAt = 0
local function look(now)
  local me = S.me()
  if not me then return H.offer() end
  local p, car = S.pos(me), S.car(me)
  findPlaces(now, p)
  local v = H.visit
  if v then
    if H.inMission() then H.leave() elseif S.far(p, v.place) > 90 then H.leave() end
    return
  end
  local speed = n("ENTITY::GET_ENTITY_SPEED", car or me) or 0
  if speed > (car and 3 or 0.4) then stillAt = now end
  local quiet = cfg.prompts and not H.inMode() and next(H.over) == nil and now - stillAt >= 800 and not (H.leftAt and now - H.leftAt < 2500) and vh.has("screen_open") and S.free()
  if not quiet or H.rooms.holds(p) then return H.offer() end      -- in a café, or at the door of one: rooms.lua has its own prompts
  local best, far, text, price
  for _, s in ipairs(places) do
    local k = BY[s.kind]
    local d = k and S.far(p, s)
    if k and k.reach > 0 and cfg["on_" .. k.id] and d <= k.reach and (not s.z or math.abs(s.z - p.z) < 12) and (not far or d < far) then
      local t, c
      if k.offer then t, c = k.offer(s, car, d)
      elseif (car ~= nil) == (k.car == true) and not (my.seen[k.id] and k.over) and not (cfg.hours and s.open == false) then t = k.ask end
      if t then best, far, text, price = s, d, t, c end
    end
  end
  if best and AT_COUNTER[best.kind] and (H.real.within(p) or not H.atCounter(p, me, best.kind)) then best, text, price = nil, nil, nil end
  local till = not car and H.real.counter(p, me)      -- the counter you stand at says more than the nearest place of the map
  if till then best, text, price = till.place, BY[till.use].ask, nil end
  local desk = not best and not car and H.real.at(p)
  if desk then best, text = desk.place, BY[desk.use].ask end
  H.offer(best, best and BY[best.kind], text, price)
end

for _, name in ipairs({"till", "people", "goods", "teller", "pump", "guns", "desks", "offices", "rooms", "houses", "real"}) do
  local made, why = load(vh.read_file(name .. ".lua"), "=" .. name)
  if not made then vh.log("shops: error in " .. name .. ".lua: " .. tostring(why)) end
  H[name] = made()(vh, H) or {}
end
-- What an older save does not turn back: the thing stands in our store, the money in the game's save.
H.receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {
  gadget = {has = function(d) return (my.gadgets or {})[d.id] == true end, undo = function(d) my.gadgets[d.id] = nil; save() end},
  can = {has = function() return (my.cans or 0) > 0 end, undo = function() my.cans = math.max(0, (my.cans or 0) - 1); save() end},
  room = {has = function(d) return my.room ~= nil and my.room.no == d.no end, undo = function() my.room = nil; save() end},
  pledge = {undo = function(d) return H.desks.dropPledge(d.no) end},
})

vh.every(500, function()
  local now = vh.ticks()
  look(now)
  for _, fn in ipairs(H.tick) do fn(now) end
end)
vh.on("player_spawned", function()
  H.leave()
  H.over, H.leftAt, H.leftOver, H.stuck = {}, nil, nil, nil
  places, askedAt = {}, -1e9
  for _, k in ipairs(KINDS) do if k.loaded then k.loaded() end end
  H.rooms.loaded()
  H.till.loaded()
end)
vh.on_stop(function()
  H.leave()
  H.offer()
  for _, k in ipairs(KINDS) do if k.stopped then k.stopped() end end
  H.rooms.stopped()
  save()
end)

-- ---------------------------------------------------------------------------------------------------- the part's page
local pick = 1
local function set(k) return function(v) cfg[k] = v; vh.store.set("cfg", cfg); if H.visit and not switchedOn(H.visit.k) then H.leave() end if k == "rooms" or k == "beside" then H.rooms.tell() end build() end end
build = function()
  page:clear()
  page:section("Where you are")
  page:status("The nearest counter", function()
    local p = S.me() and S.pos(S.me())
    local s, d
    if p then s, d = nearest(p, 250, function(q) return q.kind ~= "none" end) end      -- "p and nearest(...)" hands on one value only
    if not s then return vh.better and vh.better.running("map-markers") and "none within 250 m" or "needs the Map markers part" end
    local imperial = vh.has("units") and vh.units() == "imperial"
    return string.format("%s (%s), %.0f %s%s", s.name, BY[s.kind].name, imperial and d * 1.0936 or d, imperial and "yd" or "m", s.open == false and ", closed now" or "")
  end)
  page:status("The screens", function() return vh.has("screen_open") and "ready" or "this version of VINCO has none yet: the game's own menus stay" end)
  page:status("Still open at a pump", function() return my.debt and H.money(my.debt.sum) .. ", " .. my.debt.place.name or "nothing" end)
  page:status("Your room", function() return my.room and my.room.name .. ", until day " .. my.room.till - S.day() .. " from now" or "none" end)
  page:status("Your hire car", function() return H.desks.rentText() end)
  page:status("Specials around you", function() return H.goods.bargains() end)
  page:status("The nearest room you can walk into", function() return H.rooms.text() end)
  page:status("Spare fuel cans", function() return tostring(my.cans or 0) end)
  page:status("Times you helped at a church", function() return tostring(my.helped or 0) end)
  page:action("Fill the car from a can", function() H.pump.useCan() end)
  page:help("A can is half a tank. Buy one at a fuel station and carry it with you. Needs Car care.")
  page:section("What gets a page of its own")
  page:help("Off: the game's own menu, or nothing, as it was before.")
  for _, k in ipairs(KINDS) do if not k.room then page:toggle(k.name, cfg["on_" .. k.id], set("on_" .. k.id)) end end
  page:toggle("A prompt where you stand", cfg.prompts, set("prompts"))
  page:help("Stand still in front of a place, or at the pump in your car. Where the game opens a menu of its own, ours comes with it and the prompt stays away.")
  page:section("Rooms you walk into")
  page:toggle("Rooms behind windows and doors", cfg.rooms, set("rooms"))
  page:help("In testing. More than 800 rooms that the game shows and lets nobody into: cafés, shops, offices, practices, hotels, flats to let. With a key at the front, a counter and people. Map markers shows them on the map.")
  page:toggle("Also beside a real shop of that kind", cfg.beside, set("beside"))
  page:help("In testing. Off: within 300 m of a real counter that serves you, the small room of the same kind steps back. On: all of them are there, as before.")
  page:toggle("Guests in there", cfg.guests, set("guests"))
  page:section("How it is there")
  page:toggle("People remember you", cfg.moods, set("moods"))
  page:help("Regulars pay a little less and get what is sold out. Whoever threatens or insults somebody is served coldly or not at all, until it is made up for.")
  page:toggle("Opening hours", cfg.hours, set("hours"))
  page:toggle("They close in a storm", cfg.storm, set("storm"))
  page:help("In testing. When Storm season has a storm over the city, the counters shut until it is over. Hotels, pharmacies and machines stay open.")
  page:toggle("Things can be sold out", cfg.soldout, set("soldout"))
  page:toggle("Specials of the day", cfg.specials, set("specials"))
  page:toggle("Stamp cards", cfg.stamps, set("stamps"))
  page:choice("Prices", {"Low", "Normal", "High"}, cfg.price, set("price"))
  page:help("Without tax: Economy adds that itself. Every price stands in prices.txt in the part's folder.")
  page:toggle("Pay by card first", cfg.card, set("card"))
  page:section("Rules")
  page:toggle("Alcohol is sold", cfg.alcohol, set("alcohol"))
  page:toggle("Nobody serves the very drunk", cfg.enough, set("enough"))
  page:toggle("Medicine only in small amounts", cfg.medicine, set("medicine"))
  page:toggle("The cash machine has a daily limit", cfg.limit, set("limit"))
  page:toggle("Driving off without paying is a crime", cfg.runaway, set("runaway"))
  page:help("Off: the station charges your card, and that is all.")
  page:slider("For the trouble, when you come back to pay", 0, 100, 5, cfg.trouble, set("trouble"), "$")
  page:toggle("Fuel that nobody could charge becomes a bill", cfg.fuelbill, set("fuelbill"))
  page:help("Needs Economy, which keeps the bill. Off: the station gets nothing, as it was before.")
  page:toggle("Pawnbrokers ask where it comes from", cfg.suspicion, set("suspicion"))
  page:slider("A pawnbroker keeps a thing for", 3, 14, 1, cfg.keep, set("keep"), "days")
  page:toggle("A hire car needs a licence", cfg.paper, set("paper"))
  page:help("Asks the Licence and wallet part or Economy. Without them nobody asks.")
  page:section("When it takes one shop for another")
  local names, ids = {}, {}
  for _, k in ipairs(KINDS) do if FEEDS[k.id] then names[#names + 1] = k.name; ids[#ids + 1] = k.id end end
  names[#names + 1], ids[#ids + 1] = "None of these", "none"
  page:choice("The shop I stand in is a", names, pick, function(v) pick = v end)
  page:action("Remember it", function()
    local k = BY[ids[pick]]
    learn(ids[pick], k and k.name or "none")
    H.say("remembered for this spot: " .. names[pick])
  end)
  page:action("Forget all I said about places", function() my.known = {}; save(); H.say("forgotten") end)
end
build()
H.build = build
