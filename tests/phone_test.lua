-- The apps on the phone together, outside the game: Better Life with Phone apps, Economy, Car care, Friends, Home, Injuries,
-- Small businesses, Police Supremacy, Map markers and City services on, and events that really arrive (plain Lua 5.4). Run: runner.exe tests/phone_test.lua <the better-life folder>
local folder = arg[1]
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
local ON = {"phone", "economy", "car-care", "friends", "home", "injuries", "business", "police-supremacy", "backroom", "rides", "map-markers", "city-services"}
local function host(saved, plain)
  local h = {now = 1000, store = saved or {}, timers = {}, last = 0, frames = {}, on = {}, queue = {}, sent = {}, logs = {}, stops = {}, cash = 3000, bank = 9000, clock = 600, pages = {}, car = 0, speed = 0}
  for _, id in ipairs(ON) do if h.store["on." .. id] == nil then h.store["on." .. id] = true end end
  local vh = {}
  h.vh = vh
  vh.log = function(...) h.logs[#h.logs + 1] = table.concat({...}, " ") end
  vh.notify = function(t) assert(type(t) == "string", "notify " .. tostring(t)); h.logs[#h.logs + 1] = "notify: " .. t end
  vh.ticks = function() return h.now end
  vh.read_file = function(name) local f = io.open(folder .. "/" .. name, "rb"); if not f then return nil end local t = f:read("a"); f:close(); return t end
  vh.store = {get = function(k, d) if h.store[k] == nil then return d end return h.store[k] end, set = function(k, v) h.store[k] = v end, delete = function(k) h.store[k] = nil end,
              keys = function() local o = {}; for k in pairs(h.store) do o[#o + 1] = k end return o end}
  local function id() h.last = h.last + 1 return h.last end
  vh.every = function(ms, fn) local i = id(); h.timers[i] = {fn = fn, every = ms, at = h.now + ms}; return i end
  vh.after = function(ms, fn) local i = id(); h.timers[i] = {fn = fn, at = h.now + ms}; return i end
  vh.cancel = function(i) local was = h.timers[i]; h.timers[i] = nil; return was ~= nil end
  vh.wait = function() end
  vh.on = function(name, fn) local i = id(); h.on[i] = {name, fn}; return i end
  vh.off = function(i) h.on[i] = nil end
  vh.emit = function(name, v) h.queue[#h.queue + 1] = {name, v}; h.sent[#h.sent + 1] = {name, v}; return true end
  vh.on_frame = function(fn) h.frames[#h.frames + 1] = fn end
  vh.on_stop = function(fn) h.stops[#h.stops + 1] = fn end
  vh.native = function(name)
    if name == "PLAYER::PLAYER_PED_ID" then return 7 end
    if name == "CAM::GET_GAMEPLAY_CAM_ROT" or name == "ENTITY::GET_ENTITY_COORDS" or name:find("COORD") then return {x = 0.0, y = 0.0, z = 5.0} end
    if name == "CLOCK::GET_CLOCK_DAY_OF_MONTH" then return h.clock // 1440 + 1 end
    if name == "CLOCK::GET_CLOCK_HOURS" then return h.clock // 60 % 24 end
    if name == "CLOCK::GET_CLOCK_MINUTES" then return h.clock % 60 end
    if name == "PED::GET_VEHICLE_PED_IS_USING" then return h.car end
    if name == "ENTITY::GET_ENTITY_SPEED" then return h.speed end
    if name == "PED::IS_PED_ON_FOOT" then return h.car == 0 end
    if name:find("::IS_") or name:find("::HAS_") then return false end
    if name:find("DOES_ENTITY_EXIST") then return true end
    if name:find("HEALTH") then return 100 end
    return 0
  end
  vh.model_name = function() return "Lucia", "ped" end
  vh.model_key = function(e) return e == 7 and 0xAB or 0x55 end
  vh.key_code = function() return 65 end
  vh.joaat = function(t) local x = 0; for i = 1, #t do x = (x * 33 + t:byte(i)) & 0xFFFFFFFF end return x end
  vh.key_down = function() return false end
  vh.cash, vh.bank = function() return h.cash end, function() return h.bank end
  vh.cash_take = function(a) if h.cash < a then return false, "not enough" end h.cash = h.cash - a return true end
  vh.cash_add = function(a) h.cash = h.cash + a return true end
  vh.bank_take = function(a) h.bank = h.bank - a return true, "moved" end
  vh.bank_add = function(a) h.bank = h.bank + a return true, "moved" end
  vh.nearby_people, vh.nearby_vehicles = function() return {} end, function() return {} end
  vh.marker_add = function() return id() end
  dofile((arg[0]:match("^(.*[/\\])") or "") .. "panels_stub.lua")(vh, h)
  if plain then vh.phone_app, vh.phone_remove, vh.phone_badge, vh.phone_open = nil, nil, nil, nil end
  vh.has = function(path) local t = vh; for part in path:gmatch("[^.]+") do t = type(t) == "table" and rawget(t, part) or nil end return t ~= nil end
  setmetatable(vh, {__index = function(_, name) if name == "better" then return nil end return function() return nil end end})
  vh.page = function(title)
    local p = {action_ = {}, status_ = {}}
    h.pages[title] = p
    for _, k in ipairs({"info", "section", "help", "link", "slider", "set", "open", "clear", "title", "toggle", "choice", "key"}) do p[k] = function() end end
    p.action = function(_, l, fn) p.action_[l] = fn end
    p.status = function(_, l, fn) p.status_[l] = fn end
    p.settings = function(_, list) local v = {}; for _, e in ipairs(list) do v[e.id] = e.default end return v end
    return p
  end
  function h.tick(seconds)
    for _ = 1, seconds * 2 do
      h.now = h.now + 500
      local q = h.queue; h.queue = {}
      for _, e in ipairs(q) do for _, o in pairs(h.on) do if o[1] == e[1] then o[2](e[1], e[2]) end end end
      local due = {}      -- first which, then each: a timer may start another one
      for i, t in pairs(h.timers) do if t.at <= h.now then due[#due + 1] = {i, t} end end
      table.sort(due, function(a, b) return a[1] < b[1] end)
      for _, d in ipairs(due) do local i, t = d[1], d[2]; if h.timers[i] == t then if t.every then t.at = h.now + t.every else h.timers[i] = nil end; t.fn() end end
      for _, fn in ipairs(h.frames) do fn() end
    end
  end
  function h.bad() for _, l in ipairs(h.logs) do if l:find("error") or l:find("did not start") then return l end end end
  function h.view(app, path) h.page(app, path); h.tick(1); return h.page(app, path) end     -- the first look asks, the second has the answers
  local env = setmetatable({vh = vh}, {__index = _G})
  local f = assert(io.open(folder .. "/main.lua", "rb")); local text = f:read("a"); f:close()
  assert(load(text, "=main.lua", "t", env))()
  h.tick(2)
  return h
end
-- (economy.who_AB: the flat is rented already, so that no letter about a new contract comes while the pages are looked at)
local saved = {["economy.who_AB"] = {signed = {lease = 0}}, ["friends.friends"] = {{name = "Kim", model = 1, v = 70, day = 1, times = 2}}, ["business.shops"] = {{kind = "snack", name = "Kim's Corner", x = 10, y = 20, z = 3, stock = 0.5, till = 40, level = 0}}}
do                                                -- the kinds of shops are the mod's: take the first there is
  local f = assert(io.open(folder .. "/parts/business/main.lua", "rb")); local t = f:read("a"); f:close()
  saved["business.shops"][1].kind = t:match('{id = "([%w_%-]+)"') or t:match('{"([%w_%-]+)"') or "snack"
end
local h = host(saved)
expect(h.bad() == nil, "the parts start" .. (h.bad() and ": " .. h.bad() or ""))
for _, id in ipairs({"phone.mail", "phone.contacts", "phone.web", "economy.bank", "economy.invest", "economy.taxes", "economy.papers", "backroom.market", "phone.docs", "city-services.city"}) do expect(h.apps[id] ~= nil, "app " .. id) end
local function walk(when, only)                   -- every page that can be reached; only: of this app
  for id in pairs(only and {[only] = true} or h.apps) do
    local seen, list, count = {[""] = true}, {""}, 0
    while #list > 0 do
      local path = table.remove(list)
      count = count + 1
      local ok, p = pcall(h.view, id, path)
      if not ok or not p then expect(false, id .. " " .. path .. " (" .. when .. "): " .. tostring(p)) end
      for _, it in ipairs(ok and p or {}) do if type(it) == "table" and it.open and not seen[it.open] then seen[it.open] = true; list[#list + 1] = it.open end end
    end
    expect(count > 0, id .. ": " .. count .. " pages (" .. when .. ")")
  end
end
walk("on foot")
do                                                -- land, docks and airfields of yours: their pages are others than those of a home
  local first, own, state = h, {}, {}
  for _, id in ipairs({"sundown", "padcrystal", "leonardfield", "lummoxfield", "baysideberth", "overkeelhouse", "unitnewquay", "creekland"}) do own[id] = true end
  state.sundown = {ask = {i = 4, sum = 2500, days = 1, till = 1e9, limit = 1.3, told = true}, ext = {second = true}, wear = 44, police = 1}
  state.baysideberth = {guest = {i = 3, sum = 1750, days = 2, left = 2}, up = 1, walked = 1} state.creekland = {ext = {jetty = true, gate = true}, build = {what = "up", firm = 1, till = 1e9, days = 3}}
  h = host({["home.owned"] = own, ["home.empty"] = {padcrystal = true, sundown = true, creekland = true}, ["home.state"] = state})
  h.vh.emit("estate_guests", {from = "my-plane", list = {{place = "sundown", name = "Second Wind", x = 1, y = 1}}}) h.tick(2)
  walk("with land of your own", "home.estate")
  expect(h.bad() == nil and h.item("home.estate", "my:sundown", "Second Wind") ~= nil and h.item("home.estate", "ask:sundown", "Flowers") ~= nil, "land of your own has its pages" .. (h.bad() and ": " .. h.bad() or ""))
  h = first
end
h.car = 50; h.tick(3); walk("in a car"); h.car = 0
expect(h.bad() == nil, "nothing broke" .. (h.bad() and ": " .. h.bad() or ""))
-- mail
expect(h.item("phone.mail", "", "No letters") ~= nil, "no letters yet")
h.vh.emit("bill", {from = "Police", what = "speeding", amount = 150}); h.tick(2)
expect(h.badges["phone.mail"] == 1 and h.item("phone.mail", "", "Police").right == "new", "a bill comes as a letter")
h.press("phone.mail", "letter:1", "Open the app"); expect(h.opened[1] == "economy.bank" and h.opened[2] == "bills", "which leads to the bank")
expect(h.badges["phone.mail"] == 0, "read")
h.press("phone.mail", "letter:1", "Delete this letter"); expect(h.item("phone.mail", "", "No letters") ~= nil, "deleted")
expect(h.item("phone.mail", "letter:1", "This letter is gone") ~= nil, "and its page never becomes another one")
for i = 1, 3 do h.vh.emit("mail", {sender = "T" .. i, subject = "One of three"}) end; h.tick(1); h.page("phone.mail", "letter:4"); h.press("phone.mail", "letter:4", "Delete this letter"); h.page("phone.mail", "letter:4"); h.tick(1)
expect(h.badges["phone.mail"] == 2 and h.item("phone.mail", "letter:4", "Delete") == nil, "one read and deleted, two still new"); h.press("phone.mail", "", "Delete all")
for _, bad in ipairs({5, {}, {subject = 5}, {subject = "x", text = {}, app = 7}, {subject = ("y"):rep(500)}}) do h.vh.emit("mail", bad) end
for i = 1, 40 do h.vh.emit("mail", {sender = "S" .. i, subject = "Letter " .. i}) end
h.tick(2); expect(#h.page("phone.mail", "") == 31 and h.bad() == nil, "thirty letters are kept, nonsense breaks nothing")
-- contacts
local names = {}
for _, it in ipairs(h.view("phone.contacts", "")) do names[#names + 1] = it.text end
expect(table.concat(names, ", "):find("Kim") and table.concat(names, ", "):find("Roadside service"), "contacts: " .. table.concat(names, ", "))
local function open(app, name) for _, it in ipairs(h.view(app, "")) do if it.text and it.text:find(name, 1, true) then return it.open end end end
expect((h.press("phone.contacts", open("phone.contacts", "Roadside service"), "Send somebody") or ""):find("^off"), "no roadside service on foot")
local cash = h.cash
h.press("phone.contacts", open("phone.contacts", "Kim"), "Send a present"); h.tick(1)
local sent; for _, l in ipairs(h.logs) do if l:find("likes the present") then sent = true end end
expect(sent and h.cash <= cash - 50, "a present by phone: " .. cash - h.cash)
h.vh.emit("contacts", {from = "x", list = {{id = "a"}, 5, {id = "b", name = "Odd", acts = {5, {}, {text = "Go", act = 1}}}}}); h.tick(1)
expect(#h.page("phone.contacts", "c:x|b") == 1, "nonsense in a contact is left out")
h.tick(40); expect(h.item("phone.contacts", "", "Odd") == nil, "who does not answer is gone")
-- the browser
expect(open("phone.web", "Motor vehicle office") and open("phone.web", "Homes for sale") and open("phone.web", "Clinics"), "three sites")
cash = h.cash; local bank = h.bank
for _, name in ipairs({"Driving", "Boating", "Pilot", "Car registration", "Gun permit"}) do h.press("phone.web", open("phone.web", "Motor vehicle office"), name) end; h.tick(1)
expect(h.opened[1] == "economy.papers" and h.opened[2] == "licence:gun", "a site leads to an app")
h.press("phone.web", open("phone.web", "Homes for sale"), "Arcadia"); h.tick(1)
expect(h.cash == cash and h.bank == bank, "a price on a site only leads there: nothing is paid")
local led; for _, e in ipairs(h.sent) do if e[1] == "guide_to" and e[2].name:find("Arcadia") then led = true end end
expect(led, "a home for sale leads the way")
expect(h.view("phone.web", "news")[1].sub ~= nil, "my day has lines")
-- the back room: papers that are none, through the real parts
local mine = h.store["backroom.who_AB"]
expect(h.item("backroom.market", "", "They are looking for") ~= nil and h.item("backroom.market", "", "Heat").kind == "bar", "the back room has its page")
h.cash = 3000; mine.offers = {{id = "pistol", seller = 1, trust = 100, price = 100}}; h.press("backroom.market", "offer:pistol", "Pay")
expect(h.cash == 3000 and h.item("backroom.market", "job", "Nothing is running") ~= nil, "no road here: no deal, nothing paid")
h.vh.emit("forged", {what = "car"}); h.tick(4)
expect(h.store["economy.who_AB"].fake.car == true and h.item("economy.papers", "licence:car", "forged") ~= nil, "a forged licence arrives in Economy")
mine.offers = {{id = "licence", seller = 1, trust = 100, price = 100}}; expect((h.press("backroom.market", "offer:licence", "Pay") or ""):find("need one now"), "and the back room knows that you have one")
h.vh.emit("points", {points = 7}); h.tick(4); h.pages["Backroom"].status_["Heat"]()
mine.offers = {{id = "points", seller = 1, trust = 100, price = 100}}; mine.sold = {}
expect(h.press("backroom.market", "offer:points", "Pay") == nil and h.cash == 2900, "points gone: paid"); h.tick(50)
expect(h.store["economy.who_AB"].points <= 1, "and gone: " .. h.store["economy.who_AB"].points .. " left")
h.vh.emit("forged_found", {what = "car"}); h.tick(2); expect(h.store["economy.who_AB"].licence == false, "found out: gone")
-- Rides with the other parts: their places, and a number in Contacts
expect(h.apps["rides.app"] ~= nil and h.item("rides.app", "", "Your waypoint").why, "app rides.app")
local rp, texts = h.view("rides.app", "places"), {}
for _, it in ipairs(rp) do texts[#texts + 1] = it.text end
texts = table.concat(texts, ", ")
expect(texts:find("Homes") and texts:find("Arcadia") and texts:find("Clinics"), "Rides knows homes and clinics: " .. texts:sub(1, 80))
expect(open("rides.app", "Shops") == "k:shop" and h.view("rides.app", "k:shop")[1].open, "and the nearest shops of Map markers: " .. h.view("rides.app", "k:shop")[1].text)
expect(h.item("rides.app", h.view("rides.app", "k:shop")[1].open, "Luxury").confirm, "a place has its three cars")
expect(h.item("phone.contacts", open("phone.contacts", "Rides"), "A cab to my waypoint").why, "Rides is in Contacts")
-- documents: every part's papers in one place
local groups = {}
for _, it in ipairs(h.view("phone.docs", "")) do if it.kind == "section" then groups[#groups + 1] = it.text end end
expect(table.concat(groups, ", ") == "Home, Money, Vehicles, Health, Work, Police", "documents: " .. table.concat(groups, ", "))
expect(h.item("phone.docs", "", "Rental contract") and h.item("phone.docs", "", "Police record") and h.item("phone.docs", "", "Licence: Kim's Corner"), "a contract, a record and a trade licence")
h.press("phone.docs", "d:economy|lease", "End this contract"); h.view("phone.docs", "")
expect(h.item("phone.docs", "", "Rental contract") == nil and h.item("phone.docs", "", "A flat to rent"), "a contract ended on the phone")
h.view("phone.docs", "d:economy|lease"); h.tick(4); expect(h.item("phone.docs", "d:economy|lease", "not valid any more"), "a letter to an ended contract says so")
h.press("phone.docs", "d:economy|flat", "Accept the contract"); h.tick(4)
expect(h.view("phone.docs", "d:economy|lease")[1].kind == "card", "signed again")
local lease
for _, row in ipairs(h.view("phone.mail", "")) do
  for _, it in ipairs(row.open and h.page("phone.mail", row.open) or {}) do if type(it) == "table" and it.text and it.text:find("in your Documents", 1, true) then lease = lease or row.open end end
end
expect(lease ~= nil, "the new contract comes with a letter")
if lease then h.press("phone.mail", lease, "Open the app"); expect(h.opened[1] == "phone.docs" and h.opened[2] == "d:economy|lease", "which leads to the paper") end
h.press("phone.docs", "d:economy|account", "Open the app"); expect(h.opened[1] == "economy.bank", "a paper leads to its app")
for _, bad in ipairs({5, {}, {from = "x"}, {from = "x", list = {5, {}, {id = "a"}, {id = {}, name = "b"}, {id = "odd", name = "Odd", items = {5, {}, {kind = "card", text = "c", fields = {5, {}, {"a"}, {"a", {}}, {"a", "b"}}}, {kind = "button", text = "does nothing"}}}}}}) do h.vh.emit("docs", bad) end
h.tick(1); expect(#h.page("phone.docs", "d:x|odd") == 2 and h.item("phone.docs", "", "Odd"), "nonsense in a paper is left out"); h.tick(40); h.view("phone.docs", ""); expect(h.item("phone.docs", "", "Odd") == nil, "who does not answer has no papers")
local asked = 0; h.tick(10); for _, e in ipairs(h.sent) do if e[1] == "docs_ask" then asked = asked + 1 end end; h.tick(20)
local after = 0; for _, e in ipairs(h.sent) do if e[1] == "docs_ask" then after = after + 1 end end; expect(asked == after, "nobody looks: nobody is asked")
-- the city, with the other parts beside it
local stations, places = #h.view("city-services.city", "rail"), io.open(folder .. "/parts/map-markers/places.txt", "rb")
local whole = places and not places:read("a"):find("# NOT COMPLETE", 1, true)
if places then places:close() end
if stations > 5 or whole then expect(stations > 5, "stations of Map markers in the City app")
else print("open  stations of Map markers in the City app: places.txt says that it is not complete") end  -- tests/open_data_test.py fails for that reason: one fault, one alarm
h.press("city-services.city", "office:police", "My police record")
expect(h.opened[1] == "phone.docs" and h.opened[2] == "d:police-supremacy|record" and h.view("phone.docs", h.opened[2])[1].kind == "card", "the police station leads to the record, and it is there")
h.press("city-services.city", "office:mvo", "Licences and papers"); expect(h.opened[1] == "economy.papers" and h.apps[h.opened[1]] ~= nil, "a link from one part to the app of another keeps its name")
expect(open("phone.contacts", "Ambulance") ~= nil, "an ambulance among the contacts")
expect(h.bad() == nil, "nothing broke here either" .. (h.bad() and ": " .. h.bad() or ""))
-- an error in an app stays with its part, and apps go with it
for _, fn in ipairs(h.stops) do fn() end
expect(next(h.apps) == nil, "switched off: no app is left")
expect(h.bad() == nil, "and nothing broke" .. (h.bad() and ": " .. h.bad() or ""))
local old = host(nil, true)
expect(old.bad() == nil, "an older menu without phone apps: everything else runs" .. (old.bad() and ": " .. old.bad() or ""))
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("phone_test failed") end
