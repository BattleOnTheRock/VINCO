-- Car dealers: the dealers of the map with somebody in front of the house. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until
-- you switch it on. In testing: nothing of it has been seen in the game yet.
--   folk.lua    ten houses, their people with a temper and a memory, and Rudy, who has a back yard and no receipts
--   deal.lua    what stands there, prices, bargaining, part exchange, advice, the contract, and what breaks afterwards. No game, no money
--   desk.lua    the pages: as a screen in the house, and the same ones as the app Showroom on the phone
--   floor.lua   the person at the road, the talks, a car brought out and driven for three minutes
--   after.lua   the contract: temporary plate, warranty, recall, a hidden fault and who pays for it
-- THE CAR AND THE MONEY ARE MARKET'S. This part never takes the price of a car and keeps no car: it asks the part Market apps ("garage_ask",
-- "garage_show", "garage_buy", "garage_do", see garage.lua there). So your cars are kept in one place, and a payment that a load
-- or a crash cannot double. Every deal has a ref; Market sells a ref once, and a contract is written for a car that carries the ref.
-- Without Market apps they talk and advise, and sell nothing. Without Map markers, or without spawning, all of it goes through the app.

local ID = "car-dealer"
local function part(file) return load(assert(vh.read_file(file), file), "=" .. file:gsub("%.lua$", ""))() end
local S = part("stage.lua")(vh, ID)
local H = {S = S, ID = ID, n = vh.native, cfg = {}}

function H.log(...) vh.log("car-dealer: " .. string.format(...)) end
function H.money(v)
  local s = tostring(math.floor(math.abs(v) + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "")
  return (v < -0.5 and "-$" or "$") .. s
end
function H.miles(v)
  local imperial = vh.has("units") and vh.units() == "imperial"
  return H.money(imperial and v or v * 1.609):sub(2) .. (imperial and " mi" or " km")
end
function H.speed(mph) if vh.has("units") and vh.units() == "imperial" then return math.floor(mph + 0.5) .. " mph" end return math.floor(mph * 1.609 / 5 + 0.5) * 5 .. " kph" end
function H.days(n) return n == 1 and "1 day" or n .. " days" end
function H.hour() return S.hour() end
function H.monthEnd() return (vh.native("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 1) >= 26 end      -- they are paid by the month
function H.letter(from, subject, text, path) vh.emit("mail", {from = ID, sender = from, subject = subject, text = text, app = ID .. ".showroom", path = path}) end
function H.note(who, text, kind) vh.note{kind = kind or "info", title = who, text = text} end

-- ---------------------------------------------------------------------------------------------------- who you are, and what is kept
local my, who                                    -- of the character you are: mem, deals {id -> deal}, no, owed
local contracts = vh.store.get("contracts", {})  -- of both: {ref, who, car, house, ...}, the newest last
if type(contracts) ~= "table" then contracts = {} end
local sold = vh.store.get("sold", {})            -- id of a car in a house -> the day it was bought
if type(sold) ~= "table" then sold = {} end
H.contracts, H.sold = contracts, sold
function H.save() if my then vh.store.set("who_" .. who, my) end vh.store.set("contracts", contracts) vh.store.set("sold", sold) end
local function wake()
  local p = S.me()
  local key = p and vh.model_key(p)
  if not key then return end
  key = string.format("%X", math.type(key) == "integer" and key or 0)
  if key == who then return end
  who = key
  my = vh.store.get("who_" .. who, nil)
  if type(my) ~= "table" then my = {} end
  for _, k in ipairs({"mem", "deals", "owed"}) do if type(my[k]) ~= "table" then my[k] = {} end end
  my.no = math.floor(tonumber(my.no) or 0)
  if H.floor then H.floor.leave() H.floor.turn() H.after.turn() end
  if H.folk then for _, h in pairs(H.folk.BY) do H.folk.of(h) end end      -- who stands there, for the one who is played
end
function H.my() if not my then wake() end return my or {mem = {}, deals = {}, owed = {}, no = 0} end
function H.who() return who end
function H.closed()
  if vh.has("mission") and vh.mission() ~= false then return "Not during a mission" end
  if H.locked then return "Not while you are locked up" end
  local p = S.me()
  if not p or not S.alive(p) then return "Not while you are down" end
end

-- ---------------------------------------------------------------------------------------------------- Market, who keeps the cars
-- Market is asked where its word is needed (the clock below): at a dealer, while a signed paper waits for the bank, while the app
-- Showroom is looked at, on a new day and after a load. Until 2026-12-26 it was asked every 25 seconds wherever you were, and built the
-- list of your cars each time. So its last word can be old: it counts for 40 seconds, and longer as long as no question of ours has
-- waited five seconds for nothing. That is how this part tells that Market is off.
local garage, garageAt, askedAt, shops = nil, -1e9, -1e9, {}      -- its last word; shops: what new cars there are, by class
local waitingSince, wantedAt = nil, -1e9          -- the first question it has not answered yet; when somebody last looked at the app
function H.garage()
  local now = vh.ticks()
  if now - garageAt < 40000 or not (waitingSince and now - waitingSince > 5000) then return garage end
  return nil
end
function H.fresh() return garage ~= nil and vh.ticks() - garageAt < 40000 end      -- new enough to change a paper by it
function H.want()                                -- somebody looks at what Market keeps: asked now when its word is old
  local now = vh.ticks()
  wantedAt = now
  if now - garageAt >= 40000 and now - askedAt > 3000 then H.ask() end
end
function H.ask(house)
  askedAt = vh.ticks()
  waitingSince = waitingSince or askedAt
  local want
  for _, c in ipairs(house and house.sells or {}) do if not shops[c] then want = want or {} want[#want + 1] = c end end
  vh.emit("garage_ask", {from = ID, classes = want})
end
function H.car(id) for _, c in ipairs(garage and garage.cars or {}) do if c.id == id then return c end end end
function H.byRef(ref) for _, c in ipairs(garage and garage.cars or {}) do if c.ref == ref then return c end end end
function H.sits(car) local v = S.car(S.me()) return v ~= nil and vh.model_key(v) == vh.find_model(car.model) end
function H.noMarket() return not H.garage() and "The papers of your cars are kept by Market apps. Switch that part on as well" or nil end
vh.on("garage", function(_, v)
  if type(v) ~= "table" or type(v.cars) ~= "table" or type(v.terms) ~= "table" then return end
  garage, garageAt, waitingSince = v, vh.ticks(), nil
  for _, r in ipairs(type(v.shop) == "table" and v.shop or {}) do local list = shops[r[3]] or {} shops[r[3]] = list local has for _, x in ipairs(list) do has = has or x[1] == r[1] end if not has then list[#list + 1] = r end end
  for _, r in ipairs(v.cars) do                  -- the class of a car of yours, as far as we have seen it
    for class, list in pairs(shops) do for _, x in ipairs(list) do if x[1] == r.model then r.class, r.mph = class, x[4] end end end
  end
  H.after.look(v)
end)

-- ---------------------------------------------------------------------------------------------------- the page
local page = vh.page("Car dealers")
local cfg = page:settings({
  {id = "people", section = "Settings", label = "Somebody stands in front of the house", default = true, help = "Off: a key at the place opens the same talk."},
  {id = "inside", label = "Inside, where the doors are open", default = true, help = "In testing. Go in: when there is a safe place to stand, they wait for you in there. Else they stay in front of the house."},
  {id = "hours", label = "Opening hours", default = true, help = "9 to 20 o'clock. Off: always open. The app Showroom never closes."},
  {id = "trouble", label = "Cars can break after you bought them", default = true, help = "Recalls and faults of cars from a dealer, with a warranty that pays or does not."},
  {id = "rudy", label = "Rudy's back yard", default = true, help = "Cheap cars with things he does not mention. Off: he does not write to you."},
})
H.cfg = cfg
H.folk = part("folk.lua")(vh, H)
H.deal = part("deal.lua")(vh, H)
H.after = part("after.lua")(vh, H)
H.desk = part("desk.lua")(vh, H)
local function logs(text) H.log("%s", text) end
H.indoors = part("indoors.lua")(vh, {S = H.S, log = logs, I = part("inside.lua")(vh, {n = H.n, log = logs})})
H.floor = part("floor.lua")(vh, H)
local P, D, after, desk, floor = H.folk, H.deal, H.after, H.desk, H.floor

function H.stock(house)                          -- what stands there and is not sold to you yet
  local shop, out = {}, {}
  for _, c in ipairs(house.sells) do for _, r in ipairs(shops[c] or {}) do shop[#shop + 1] = r end end
  for _, o in ipairs(D.stock(house, shop, S.day())) do if not sold[o.id] then out[#out + 1] = o end end
  return out
end
function H.dealOf(house, id)                     -- the talk about one car: bargaining is not forgotten when you look at another one
  local d = H.my().deals[id]
  if d then return d end
  for _, o in ipairs(H.stock(house)) do
    if o.id == id then
      my.no = my.no + 1
      d = {ref = ID .. ":" .. who .. ":" .. my.no, house = house.id, o = o, day = S.day(), how = "cash", asked = 0, less = 0, known = {}, extras = {}}
      my.deals[id] = d
      return d
    end
  end
end
function H.sign(house, deal)                     -- the pen on the paper. Answers why not
  local g = H.garage()
  local why = H.closed() or H.noMarket() or deal.signed and "The bank is booking your payment" or g.busy and "One moment, the bank is busy"
  if why then return why end
  if deal.swap then
    local row = H.car(deal.swap.id)
    local off, no = 0, "The car you give is not yours any more"
    if row then off, no = D.swapOff(house, row, D.price(house, deal)) end
    if no then return no end
    deal.swap.off = off
  end
  local s, o = D.sum(house, deal, g.terms), deal.o
  local hidden = {}
  for _, id in ipairs(o.hidden) do if not deal.known[id] then hidden[#hidden + 1] = id end end
  deal.signed, deal.why, deal.sum = vh.ticks(), nil, s
  H.save()
  H.log("signed %s: %s for %d, %s, now %d", deal.ref, o.model, s.price, deal.how, s.now)
  vh.emit("garage_buy", {id = deal.ref, from = ID, car = {model = o.model, name = o.name, state = o.state, miles = o.miles, faults = o.faults, hidden = hidden}, price = s.price, sum = s.now, each = s.each, days = s.days, lease = deal.how == "lease" or nil, at = floor.place(house) or "seller",
    swap = deal.swap and deal.swap.id or nil, off = deal.swap and s.off or nil})
end
vh.on("garage_state", function(_, v)
  if type(v) ~= "table" or not my then return end
  for id, d in pairs(my.deals) do
    if d.ref == v.id then
      if v.state == "yours" then after.conclude(id, d, math.tointeger(tonumber(v.car)))
      elseif v.state == "failed" then
        d.signed, d.why = nil, tostring(v.why or "The bank said no")
        H.save()
        H.note(P.BY[d.house].who, d.why, "error")
      end
      return
    end
  end
end)

page:section("The houses")
page:status("Nearest", function() return floor.line() end)
page:status("Contracts", function() return after.line() end)
page:action("Open the showroom", function() if vh.has("phone_open") and not vh.phone_open("showroom") then vh.notify("Car dealers: open the phone, the app is called Showroom") end end)
page:help("Needs the part Market apps: it keeps the papers of your cars and your money. With Map markers you find the houses, and somebody stands in front.")

-- ---------------------------------------------------------------------------------------------------- the clock
local lastDay
vh.every(1000, function()
  local now = vh.ticks()
  wake()
  if not my or vh.paused() then return end
  local every = floor.near() and 8000 or (askedAt < 0 or now - wantedAt < 60000) and 25000 or nil      -- askedAt < 0: never yet, the part has just started
  if not every then for _, d in pairs(my.deals) do if d.signed then every = 25000 break end end end      -- the bank's word about a signed paper
  if every and now - askedAt > every then H.ask() end
  local day = S.day()
  if day ~= lastDay then
    lastDay = day
    for id, d in pairs(my.deals) do if not d.signed and day - d.day > 6 then my.deals[id] = nil end end
    for id, d in pairs(sold) do if day - d > 30 then sold[id] = nil end end
    after.newDay(day)
    H.ask()
  end
  after.tick(now)
  if H.closed() then return floor.leave() end
  floor.tick(now)
end)
vh.on("custody", function(_, v) if type(v) == "table" then H.locked = v.on == true if H.locked then floor.leave() end end end)
vh.on("player_spawned", function() floor.leave() H.indoors.stop() garageAt, waitingSince = -1e9, -1e9 H.ask() end)      -- its word is of another life until it answers
-- A car that stands outside for a drive is Market's: it is told to take it in (until 2026-12-26 it stood there for its three minutes with nobody to talk to).
vh.on_stop(function() floor.hide() floor.leave() H.indoors.stop() end)
