-- My plane: planes and helicopters of your own, for Jason and Lucia each. Bought in the app Hangar with a pilot licence, they stand on an
-- airfield, really in the world, and stay where you leave them: no garage, no calling, no mark on the map unless you want one. Built-in
-- mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing: not seen in the game yet.
--   main.lua    what you own, the money (buying, rent, repairs, insurance, selling), the days, the page
--   world.lua   the planes in the world: made unseen when you come near, kept where you left them; the school plane
--   gate.lua    the pass: shown at the gate, and what the police let go on the airfield from then on
--   exam.lua    a short examination of its own, for whoever plays without Licence and wallet and without Economy
--   app.lua     the app Hangar
--   level.txt   level ground measured in the game at ten airfields: the last place tried, there is room for sure
--   fields.txt  airfields, a strip on the water and helipads of the map, all real. Nobody has measured the stands: a place is tried when
--               you come near, and taken only when the plane stands on it, level and with room
-- A plane pays rent by the day on the stand you booked. On property of your own (event "estate_places") it stands free.
-- Told to others: "airside" {who, fields = {{id, name, pass, shown}}}, "estate_guests", "expense", "income", "mail".
-- Needs "experimental spawning" (SETTINGS > Labs).

local ID = "my-plane"
local function n(name, ...) return vh.native(name, ...) end
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local K = load(vh.read_file("sky.lua"), "=sky")()(vh)      -- is a storm coming, or on
local KINDS = {                                  -- the prices are ours. size: 1 to 3, for the rent and the room; floats: it may stand on the water
  {model = "duster", name = "Duster", price = 68000, size = 1},
  {model = "duster2", name = "300-H", price = 82000, size = 1},
  {model = "mammatus", name = "Mammatus", price = 95000, size = 1},
  {model = "dodo", name = "Dodo", price = 118000, size = 1, floats = true},
  {model = "dzy80", name = "DZY 80", price = 135000, size = 1},
  {model = "216cstreamer", name = "Streamer 216-C", price = 150000, size = 1},
  {model = "mallard", name = "Mallard", price = 165000, size = 1},
  {model = "dzy200", name = "DZY 200", price = 340000, size = 2},
  {model = "shamal", name = "Shamal", price = 620000, size = 2},
  {model = "nimbus", name = "Nimbus", price = 890000, size = 2},
  {model = "seasparrow", name = "Sea Sparrow", price = 140000, size = 1, heli = true, floats = true},
  {model = "maverick", name = "Maverick", price = 190000, size = 1, heli = true},
  {model = "supervolito", name = "SuperVolito", price = 480000, size = 2, heli = true},
  {model = "swift", name = "Swift", price = 540000, size = 2, heli = true},
  {model = "volatus", name = "Volatus", price = 760000, size = 2, heli = true},
}
local RENT = {35, 80, 180}                       -- dollars a day by size, times the factor of the field
local MOST, GRACE, OPEN, OWED = 4, 3, 7, 30      -- planes each; days behind until it is chained; days in the open until it is towed; days of rent it can owe at most
local FIELDS, APRONS = {}, {}
for line in (vh.read_file("fields.txt") or ""):gmatch("[^\r\n]+") do
  local kind, id, x, y, z, r, rent, name = line:match("^(%a+)|(%w+)|(-?[%d.]+)|(-?[%d.]+)|(-?[%d.]+)|([%d.]+)|([%d.]+)|(.+)$")
  if kind then
    local f = {kind = kind, id = id, x = tonumber(x), y = tonumber(y), z = tonumber(z), r = tonumber(r), rent = tonumber(rent), name = name}
    if kind == "apron" then APRONS[#APRONS + 1] = f else FIELDS[#FIELDS + 1] = f end
  end
end
for line in (vh.read_file("level.txt") or ""):gmatch("[^\r\n]+") do      -- measured in the game: there is room for sure
  local id, x, y, z, size = line:match("^(%w+)|(-?[%d.]+)|(-?[%d.]+)|(-?[%d.]+)|(%d)|")
  for _, f in ipairs(id and FIELDS or {}) do if f.id == id then f.level = {x = tonumber(x), y = tonumber(y), z = tonumber(z), size = tonumber(size)} end end
end
local cfg                                        -- filled below
local receipts, H

local function say(text) vh.notify("My plane: " .. text) end
local function log(...) vh.log(ID .. ": " .. string.format(...)) end
local function money(v) return (v < 0 and "-$" or "$") .. tostring(math.floor(math.abs(v))):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "") end
local function days(d) return d == 1 and "1 day" or d .. " days" end
local function kind(p) for _, k in ipairs(KINDS) do if k.model == p.model then return k end end end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function here() local p = S.me() return p and S.pos(p) end
local function able() local p = S.me() return p ~= nil and S.alive(p) and not vh.paused() and vh.mission() == false end
local function notNow(small)                     -- able() says only no: this says why. small: for the middle of a sentence
  local p = S.me()
  local why = p and S.alive(p) and not vh.paused() and vh.mission() == true and "Not during a mission" or "Not now"
  return small and why:sub(1, 1):lower() .. why:sub(2) or why
end
local function share(v) v = tonumber(v) or 1 return math.max(0, math.min(1, v)) end
local function whole(p) return math.min(share(p.body), share(p.engine)) end

-- ---------------------------------------------------------------------------------------------------- what you own
-- {list = planes, no, day, exam = {theory, passed}, shown = {field = true}, refused = {field = minute}, spots = {field = {x, y, z, h}}}
-- plane {id, model, x, y, z, h, body, engine, field = the stand that is booked, waits = the place it is to be put on, new, owed, behind = days,
--        chained, wreck, own = the property it stands on, ins, open = days in the open, warned}
local function fresh() return {list = {}, no = 0, day = S.day()} end
local data, whom
local function get()                             -- the drawer of the one who is played
  local w = whose.now()
  if data and whom == w then return data end
  local d = whose.get("hangar", fresh)
  if type(d) ~= "table" or type(d.list) ~= "table" then d = fresh() end
  local list = {}
  for _, p in ipairs(d.list) do if type(p) == "table" and kind(p) and p.id and (p.waits or type(p.x) == "number" and type(p.y) == "number") then list[#list + 1] = p end end
  d.list, d.no, d.exam, d.shown, d.refused, d.spots = list, tonumber(d.no) or 0, d.exam or {}, d.shown or {}, d.refused or {}, d.spots or {}
  data, whom = d, w
  return d
end
local function save() if data and whom then whose.set("hangar", data, whom) end end
local toldKey                                    -- who has how many planes, for other mods (event "craft")
local function owners(always)
  local w, list = whose.now(), {}
  for _, who in ipairs(w == "you" and {"you"} or {"jason", "lucia"}) do
    local d
    if who == w then d = get() else d = vh.store.get("hangar_" .. who) end      -- the other one's is only looked at
    for _, p in ipairs(type(d) == "table" and type(d.list) == "table" and d.list or {}) do
      local k = type(p) == "table" and kind(p)
      if k and not p.wreck then list[#list + 1] = {name = k.name, who = who} end
    end
  end
  local key = #list .. tostring(w)
  if always or key ~= toldKey then toldKey = key vh.emit("craft", {from = ID, kind = "plane", list = list}) end
end
vh.on("craft_ask", function() owners(true) end)
local function plane(id) for _, p in ipairs(get().list) do if p.id == id then return p end end end

-- ---------------------------------------------------------------------------------------------------- places
local own, ownAt, askedAt = nil, nil, -1e9       -- the places on property of yours, as `home` tells them
local PLANES = {airstrip = true, hangar = true, helipad = true, dock = true}      -- where one is brought to; what you put on any other ground of yours stands free, too
local field
local function guests()
  if not ownAt then return end
  local list = {}
  for _, p in ipairs(get().list) do local f = p.own and not p.waits and own and field(p.own) if f then list[#list + 1] = {place = f.place, name = kind(p).name, x = p.x, y = p.y} end end
  vh.emit("estate_guests", {from = ID, list = list})
end
vh.on("estate_places", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" or v.who and v.who ~= "you" and v.who ~= whose.now() then return end
  own, ownAt = {}, vh.ticks()
  for _, e in ipairs(v.list) do
    if type(e) == "table" and e.id ~= nil and tonumber(e.x) and tonumber(e.y) then
      own[#own + 1] = {kind = "own", what = e.kind, id = "own:" .. tostring(e.id), place = e.id, name = tostring(e.name or "Your property"), x = e.x, y = e.y, z = tonumber(e.z) or 0, h = tonumber(e.h), r = tonumber(e.r) or 40, rent = 0,
                       spots = type(e.spots) == "table" and e.spots or {}}
    end
  end
  guests()
end)
local function owned()                           -- the list; nil: nobody has said anything yet, so nothing is decided
  if ownAt and vh.ticks() - ownAt < 200000 then return own end
  if askedAt > 0 and vh.ticks() - askedAt < 20000 then return nil end
  return {}
end
local function unheard() return ownAt == nil and (askedAt < 0 or vh.ticks() - askedAt < 65000) end      -- Home may still answer; it is asked once a minute
local function askOwn() if askedAt < 0 then askedAt = vh.ticks() end vh.emit("estate_places_ask", {}) end
local function takes(f, k) if f.kind == "own" and not PLANES[f.what] then return false end if f.what == "dock" then return k.floats == true end if f.kind == "sea" then return k.floats == true end if f.kind == "pad" or f.what == "helipad" then return k.heli == true end return true end
function field(id)
  for _, f in ipairs(FIELDS) do if f.id == id then return f end end
  for _, f in ipairs(own or {}) do if f.id == id then return f end end
end
local function fieldAt(at, more)                 -- the airfield, strip or helipad whose grounds these are
  local best, bestD
  for _, f in ipairs(FIELDS) do
    local d = flat(f, at)
    if d <= f.r + (more or 0) and (not bestD or d < bestD) then best, bestD = f, d end
  end
  return best, bestD
end
local function ownPlace(at)
  for _, f in ipairs(owned() or {}) do if flat(f, at) <= f.r then return f end end
end
local function nearest(at, k)
  local best, bestD
  for _, f in ipairs(FIELDS) do if f.kind == "air" and takes(f, k) then local d = flat(f, at) if not bestD or d < bestD then best, bestD = f, d end end end
  return best, bestD
end
local function rentOf(k, f) return f.rent > 0 and S.cost(math.max(10, math.floor(RENT[k.size] * f.rent * (k.heli and 0.8 or 1)))) or 0 end
local function insurance(k) return S.cost(math.max(15, math.floor(k.price * 0.0003))) end
local function where(p)                          -- "stand", "own", "field" (an airfield, but no stand), "open", "waits"; and the place
  if p.waits then return "waits", field(p.waits) end
  local k = kind(p)
  local f = p.field and field(p.field)
  if f and flat(f, p) <= f.r then return "stand", f end
  local o = ownPlace(p)
  if o then return "own", o end
  f = fieldAt(p)
  if f then return "field", f end
  return "open"
end

-- ---------------------------------------------------------------------------------------------------- money
-- purse.lua: the wallet first, then the account. The account books a moment later, and the game saves in between: what was paid for is only
-- yours when the account shows it. DONE[kind](d, ok) then does it; false: it never came, and nothing happens.
local DONE = {}
local booked = {}                                -- what purse.lua calls: each DONE.x below, and before it the expense is told - when the money is gone, not when it is asked for
setmetatable(DONE, {__newindex = function(_, kind, f)
  booked[kind] = function(d, ok)
    if ok and d.spent and (tonumber(d.sum) or 0) >= 1 then vh.emit("expense", {from = ID, what = d.spent, sum = d.sum, kind = "car", t = S.minute()}) end
    return f(d, ok)
  end
end})
local purse = load(vh.read_file("purse.lua"), "=purse")()(vh, ID, booked, function() return S.minute() end)
local BUSY = "Your last payment is still on its way"
local function pay(sum, what, kind, d)           -- true: paid, or on its way
  d = d or {}
  d.kind, d.text, d.spent = kind, what, what
  local why = purse.pay(sum, d)
  if why then say("not paid - " .. why) return false end
  purse.tick(vh.ticks())
  if purse.busy() then say("the account is booking it, one moment") end
  return true
end
local function back(sum, what)                   -- paid for something that is not there any more
  if sum > 0 and not purse.into(sum, {kind = "back", text = what, untaxed = true}) then say(money(sum) .. " are yours again") end
end
local function paidFor(d, ok)                    -- the plane it was for, or nil and the money comes back
  if not ok then say("not paid - the account did not book it") return end
  local p = plane(d.id)
  if not p then back(d.sum, d.text) end
  return p
end
local function letter(subject, text) vh.emit("mail", {from = ID, sender = "Airfield office", subject = subject, text = text}) end
local function told(subject, text)               -- a letter, and one line now
  letter(subject, text)
  vh.note{kind = "alarm", title = subject, text = text, seconds = 10}
end
local function chain(p, why)
  p.chained = why
  if H then H.world.lock(p) end
  log("%s chained: %s, %d open", p.id, why, p.owed or 0)
end
local function settle(p)                         -- what is owed; then the chain comes off
  local sum = p.owed or 0
  if sum <= 0 and not p.chained then return true end
  return pay(sum, "Airfield, " .. kind(p).name, "settle", {id = p.id})
end
function DONE.settle(d, ok)
  local p = paidFor(d, ok)
  if not p then return end
  p.owed, p.behind, p.chained, p.warned = nil, nil, nil, nil
  save()
  H.world.lock(p)
  log("%s: %d paid, free again", p.id, d.sum or 0)
  say(string.format("%s paid. The %s is free again", money(d.sum or 0), kind(p).name))
end

-- ---------------------------------------------------------------------------------------------------- the days
local function tow(p, k)                         -- out of the open to the nearest airfield; it stands there on a chain until the fee is paid
  local f = nearest(p, k)
  H.world.drop(p, true)
  local fee = S.cost(math.max(500, math.floor(k.price * 0.02)))
  p.waits, p.field, p.owed, p.open, p.warned, p.own = f.id, f.id, (p.owed or 0) + fee, 0, nil, nil
  chain(p, "towed")
  told("Your plane was towed", string.format("The %s stood in the open for a week. It is at %s now, on a chain. The tow costs %s.", k.name, f.name, money(fee)))
end
-- The rent and the premium of the days that went by: p.rent and p.prem say of how many. The account takes one booking at a time, so each
-- waits for its turn, a minute at most; only then, or without the money, it counts as not paid.
local TRIES = 60
local function unpaid(p, k, sum, gone, why)
  local at, f = where(p)
  local booked = p.field and field(p.field)
  p.owed, p.behind = sum, (p.behind or 0) + gone
  log("%s: rent not paid (%s), %d open for %d day(s)", p.id, tostring(why), sum, p.behind)
  if p.behind >= GRACE and not p.chained and at ~= "own" and at ~= "open" and not H.world.aboard(p) then
    chain(p, "rent")
    told("Your plane is chained", string.format("The stand at %s was not paid for %s. Pay %s in the app Hangar or at the plane, and it is free at once.", booked and booked.name or "the airfield", days(p.behind), money(sum)))
  elseif p.behind == gone then
    told("Your stand is not paid", string.format("%s for the %s could not be booked. After %s the plane is chained.", money(sum), k.name, days(GRACE)))
  end
end
local function bill(p, k, sum, what, d)          -- "paid" (or on its way), "wait", or why not
  d.id, d.text, d.account = p.id, what, true
  d.spent = d.kind == "rent" and "a stand for a plane" or "insurance for a plane"
  local why = purse.pay(sum, d)
  if not why then
    p.tries = nil
    purse.tick(vh.ticks())
    return "paid"
  end
  p.tries = (p.tries or 0) + 1
  if (vh.bank() or math.huge) > sum and p.tries < TRIES then return "wait" end
  p.tries = nil
  return why
end
local function due(p, k)                         -- true: something was booked or settled, look again
  if p.rent then
    local booked, gone = p.field and field(p.field), p.rent
    local each = booked and rentOf(k, booked) or 0
    local owed = p.owed or 0
    local sum = math.min(each * gone + owed, math.max(owed, each * OWED))
    if sum <= 0 or not p.field or p.wreck then p.rent = nil return true end
    local how = bill(p, k, sum, "Stand, " .. (booked and booked.name or "airfield"), {kind = "rent", days = gone})
    if how == "wait" then return false end
    if how ~= "paid" then p.rent = nil unpaid(p, k, sum, gone, how) end
    return true
  end
  if p.tows then
    p.tows = nil
    if cfg.tow and not H.world.is(p) and where(p) ~= "own" then H.tow(p, k) end
    return true
  end
  if p.prem then
    if not p.ins or p.chained or p.wreck then p.prem = nil return true end
    local how = bill(p, k, insurance(k) * p.prem, "Insurance, " .. k.name, {kind = "ins", days = p.prem})
    if how == "wait" then return false end
    if how ~= "paid" then p.prem, p.ins = nil, nil told("Your insurance has ended", "The premium for the " .. k.name .. " could not be booked. From today it is not insured.") end
    return true
  end
end
local function bills()
  local some
  for _, p in ipairs(get().list) do
    while not purse.busy() and due(p, kind(p)) do some = true end
  end
  if some then save() end
end
function DONE.rent(d, ok)
  local p = plane(d.id)
  if not p then if ok then back(d.sum, d.text) end return end
  if not ok then p.tries = (p.tries or 0) + 20 return end      -- the account never showed it: once more
  log("%s: %s for %d day(s) at %s", p.id, money(d.sum), d.days, tostring(p.field))
  local was = p.chained
  p.rent, p.owed, p.behind, p.chained = (p.rent or 0) > d.days and p.rent - d.days or nil, nil, nil, nil
  if was then H.world.lock(p) say(string.format("what was open is paid. The %s is free again", kind(p).name)) end
  save()
end
function DONE.ins(d, ok)
  local p = plane(d.id)
  if not p then if ok then back(d.sum, d.text) end return end
  if not ok then p.tries = (p.tries or 0) + 20 return end
  p.prem = (p.prem or 0) > d.days and p.prem - d.days or nil
  save()
end
local function night(p, k, gone, places)         -- GONE days went by for this one
  local at, f = where(p)
  local flying = H.world.aboard(p)
  if p.own and at ~= "own" and at ~= "waits" and places then
    if not field(p.own) then say(string.format("the ground under the %s is no longer yours. From now on it stands in the open", k.name)) end
    p.own = nil
  end
  if at == "own" then
    p.own, p.open, p.warned = f.id, 0, nil
    if p.field and not p.owed then say(string.format("the %s stands on your own ground. Its stand is given up", k.name)) p.field = nil end
  end
  if p.field and not p.wreck then                 -- the stand is booked, whether the plane is there or on its way
    p.rent = (p.rent or 0) + gone
  end
  if p.ins and not p.wreck then p.prem = (p.prem or 0) + gone end
  local open = at == "open" or at == "field" and p.field ~= f.id
  if not open or flying or p.wreck then p.open = 0 if at ~= "open" then p.warned = nil end return end
  if places == nil then return end                -- nobody has said yet whether this ground is yours
  p.open = (p.open or 0) + gone
  if cfg.wear and not H.world.is(p) then
    local knocks = 0
    for _ = 1, gone do if math.random(100) <= 12 then knocks = knocks + 1 end end
    if knocks > 0 then
      p.body = math.max(0.3, share(p.body) - knocks * 0.08)
      log("%s: %d day(s) in the open, %d knock(s)", p.id, gone, knocks)
      say(string.format("wind and people have left marks on the %s. On a stand it is safe", k.name))
    end
  end
  if cfg.tow and p.open >= OPEN and p.warned and not H.world.is(p) then p.tows = true return end      -- after the rent of its stand: due()
  if cfg.tow and p.open >= OPEN - 4 and not p.warned then
    p.warned, p.open = true, math.min(p.open, OPEN - 1)      -- never towed without a word before, however many days went by at once
    told("Your plane is in the way", string.format("The %s stands where nobody rents a stand. In %s it is towed to an airfield, at your cost.", k.name, days(OPEN - p.open)))
  end
end
local function newDay()
  local d, today = get(), S.day()
  if not d.day or today < d.day then d.day = today save() return end      -- an older save
  if today == d.day or not H then return end
  local gone, places = math.min(14, today - d.day), owned()
  d.day = today
  for _, p in ipairs(d.list) do night(p, kind(p), gone, places) end
  save()
  bills()
  guests()
end

-- ---------------------------------------------------------------------------------------------------- the licence
-- A mod can only open its own app. The other two open theirs when they hear that somebody chose it, as the Browser says it: "web_do".
-- Who says whether you may: Licence and wallet when it speaks, else Economy, else the examination of this mod.
local lic, licAt, econ, econAt = nil, -1e9, nil, -1e9
vh.on("licence", function(_, v) if type(v) == "table" and type(v.kinds) == "table" then lic, licAt = v, vh.ticks() end end)
vh.on("economy", function(_, v) if type(v) == "table" then econ, econAt = v, vh.ticks() end end)
local function licence()                         -- ok, why, {text, open()} the next step
  if vh.ticks() - licAt < 25000 then
    local s = lic.kinds.pilot
    if lic.classes and lic.classes.pilot then s = lic.classes.pilot end      -- the kinds bend for a lesson and in a mission, the classes do not
    if s == "valid" then return true end
    return false, s == "suspended" and "Your pilot licence is suspended" or s == "expired" and "Your pilot licence has run out" or "You need a pilot licence",
      {text = s == "expired" and "Renew it in the wallet" or s == "suspended" and "See it in the wallet" or "To the driving school", open = function() vh.emit("web_do", {from = "licence", id = "school", act = "class:pilot"}) end}
  end
  if vh.ticks() - econAt < 15000 and type(econ.licences) == "table" then
    if econ.licences.pilot then return true end
    return false, "You need a pilot licence", {text = "To the licence office", open = function() vh.emit("web_do", {from = "economy", id = "office", act = "pilot"}) end}
  end
  if get().exam.passed then return true end
  return false, get().exam.theory and "The flight test is still to come" or "You need a pilot licence", {text = "To the examination", path = "exam", own = true}
end

-- ---------------------------------------------------------------------------------------------------- buying and selling
local function whyNot(k, f)                      -- why this one cannot be bought now, or nil
  if not able() then return notNow() end
  if purse.busy() then return BUSY end
  local ok, why = licence()
  if not ok then return why end
  if #get().list >= MOST then return "You have " .. MOST .. " already" end
  local price = S.cost(k.price)
  if (vh.bank() or 0) <= price and not (price <= 20000 and (vh.cash() or 0) >= price) then return "Not enough on your account" end
  if f and not takes(f, k) then return (f.kind == "sea" or f.what == "dock") and "It cannot stand on the water" or "Only a helicopter fits there" end
end
local function buy(k, f)
  local why = whyNot(k, f)
  if why then say(why) return false end
  local price = S.cost(k.price)
  return pay(price, k.name, "buy", {model = k.model, to = f.id, name = f.name, x = f.x, y = f.y, z = f.z, h = f.h or 0, mine = f.kind == "own"})
end
function DONE.buy(o, ok)
  if not ok then return say("not bought - the account did not book it") end
  local d, k = get(), kind(o)
  if not k then return back(o.sum, o.text) end
  d.no = d.no + 1
  local p = {id = "p" .. d.no, model = k.model, x = o.x, y = o.y, z = o.z, h = o.h, body = 1, engine = 1, waits = o.to, field = not o.mine and o.to or nil, own = o.mine and o.to or nil, new = true, price = o.sum}
  d.list[#d.list + 1] = p
  save()
  receipts.bought("plane", o.sum, k.name, {id = p.id, who = whose.now()}, "plane-" .. whose.now() .. "-" .. p.id)
  log("bought: %s as %s for %d, it waits at %s", k.name, p.id, o.sum, o.to)
  say(string.format("the %s is yours. It waits at %s", k.name, o.name))
  guests()
end
local function worth(p) local k = kind(p) return p.new and (p.price or k.price) or math.floor(k.price * (p.wreck and 0.1 or 0.55 * (0.4 + 0.6 * whole(p)))) end
local function whyNotSell(p)
  if not able() then return notNow() end
  if H.world.aboard(p) then return "Get out first" end
  local at = where(p)
  if not p.wreck and at == "open" then return "Bring it to an airfield first" end
  if purse.busy() then return BUSY end
end
local function remove(p)
  H.world.drop(p)
  for i, x in ipairs(get().list) do if x == p then table.remove(get().list, i) break end end
  save()
  guests()
end
local function sell(p)
  local why = whyNotSell(p)
  if why then say(why) return false end
  local k, sum = kind(p), worth(p) - (p.owed or 0)
  local no = purse.into(math.max(0, sum), {kind = "sell", id = p.id, text = "Sold: " .. k.name, account = true})
  if no then say("not sold - " .. no) return false end
  if sum > 0 then vh.emit("income", {from = ID, what = "a plane", sum = sum, kind = "sale", cost = p.price, t = S.minute()}) end
  purse.tick(vh.ticks())
  return true
end
function DONE.sell(d, ok)                        -- the account has the money: only now it is gone
  local p = plane(d.id)
  if not p then return end
  if not ok then return say("not sold - the account did not book it") end
  local k, sum = kind(p), d.sum or 0
  local kept = {}
  for key, v in pairs(p) do kept[key] = v end
  if sum > 0 then receipts.sold("sold", sum, k.name, {plane = kept, who = whose.now()}, "plane-" .. whose.now() .. "-" .. p.id) end
  remove(p)
  log("sold: %s for %d", p.id, sum)
  say("sold for " .. money(sum))
end
local function repairCost(p) return S.cost(math.max(80, math.floor(kind(p).price * (p.ins and 0.04 or 0.2) * (1 - whole(p))))) end
local function whyNotRepair(p)
  if not able() then return notNow() end
  if p.wreck then return "Have it rebuilt" end
  if p.waits then return "It is not there yet" end
  if H.world.is(p) then H.world.note(p) end
  if whole(p) > 0.99 then return "Nothing is broken" end
  local f = fieldAt(p)
  if not f or f.kind == "pad" then return "Bring it to an airfield first" end
end
local function repair(p)
  local why = whyNotRepair(p)
  if why then say(why) return false end
  return pay(repairCost(p), "Repair, " .. kind(p).name, "repair", {id = p.id})
end
function DONE.repair(d, ok)
  local p = paidFor(d, ok)
  if not p then return end
  p.body, p.engine = 1, 1
  save()
  H.world.fixed(p)
  say("as good as new")
end
local F = load(vh.read_file("tank.lua"), "=tank")()(vh, S, say)      -- the tank (in testing)
local function tankOf(p) return kind(p).heli and "heli" or "plane" end
local function refuel()                          -- the one you sit in or stand beside: on an airfield, or a quarter brought to one that is empty
  if not cfg.fuel then return say("the fuel is not counted. The switch is under Settings") end
  if not able() then return say(notNow(true)) end
  local p
  for _, x in ipairs(get().list) do
    local e = H.world.is(x) and H.world.entity(x)
    if e and flat(S.pos(e), here()) < 15 then p = x break end
  end
  if not p then return say("go to your plane first") end
  if p.wreck then return say("it is a wreck - have it rebuilt first") end
  local e = H.world.entity(p)
  if (n("ENTITY::GET_ENTITY_SPEED", e) or 0) > 1 or n("ENTITY::IS_ENTITY_IN_AIR", e) == true then return say("stand still on the ground first") end
  local far = fieldAt(S.pos(e)) == nil
  if F.why(p, far) then return say(far and "only when the tank is empty. Else go to an airfield" or "the tank is full") end
  pay(F.price(p, tankOf(p), far), "Fuel, " .. kind(p).name, "fuel", {id = p.id, far = far or nil})
end
function DONE.fuel(d, ok)
  local p = paidFor(d, ok)
  if not p then return end
  F.fill(p, d.far)
  save()
  say(d.far and "somebody brought you a quarter of a tank" or "the tank is full")
end
local function burn()                            -- once a second
  local p, e = H.world.pilot()
  if not cfg.fuel or not p or p == "school" or vh.mission() == true then return F.rest() end      -- in a mission nobody runs dry
  if F.step(p, e, tankOf(p)) then save() end
end
local function rebuildCost(p) return S.cost(math.floor(kind(p).price * (p.ins and 0.05 or 0.3))) end
local function rebuild(p)
  if not p.wreck then return false end
  if not able() then say(notNow(true)) return false end
  return pay(rebuildCost(p), "Rebuilt, " .. kind(p).name, "rebuild", {id = p.id})
end
function DONE.rebuild(d, ok)
  local p = paidFor(d, ok)
  if not p then return end
  local k = kind(p)
  local f = p.field and field(p.field) or nearest(p, k)
  p.wreck, p.body, p.engine, p.waits, p.field, p.own, p.open, p.warned = nil, 1, 1, f.id, f.kind ~= "own" and f.id or nil, nil, 0, nil
  save()
  log("%s rebuilt, it waits at %s", p.id, f.id)
  say(string.format("the %s is rebuilt. It waits at %s", k.name, f.name))
end
local function whyNotBook(p, f)
  local k = kind(p)
  if not takes(f, k) then return (f.kind == "sea" or f.what == "dock") and "It cannot stand on the water" or "Only a helicopter fits there" end
  if p.field == f.id then return "This stand is yours already" end
  if p.owed then return "Pay what is open first" end
  if p.wreck then return "Have it rebuilt first" end
end
local function book(p, f)                        -- the stand at F; the one before is given up. The plane has to be flown there
  local why = whyNotBook(p, f)
  if why then say(why) return false end
  return pay(rentOf(kind(p), f), "Stand, " .. f.name, "stand", {id = p.id, to = f.id})
end
function DONE.stand(d, ok)
  local p, f = paidFor(d, ok), field(d.to)
  if not p or not f then return end
  local k = kind(p)
  p.field = f.id
  if p.waits and p.new then p.waits = f.id end    -- never delivered yet: then there
  p.open, p.warned = 0, nil
  save()
  log("%s: a stand at %s", p.id, f.id)
  say(string.format("a stand at %s is yours, %s a day", f.name, money(rentOf(k, f))))
end
function DONE.fee(d, ok) if ok then H.exam.paid(d.what) else say("not paid - the account did not book it") end end
local function giveUp(p)
  if not p.field then return false end
  if p.owed then say("pay what is open first") return false end
  if p.waits then say("it is not there yet") return false end
  say("the stand at " .. field(p.field).name .. " is given up")
  p.field = nil
  save()
  return true
end
local function insure(p, on)
  p.ins = on or nil
  save()
  say(on and string.format("insured, %s a day", money(insurance(kind(p)))) or "the insurance has ended")
end

H = {ID = ID, S = S, n = n, say = say, log = log, money = money, days = days, KINDS = KINDS, FIELDS = FIELDS, APRONS = APRONS, get = get, save = save, plane = plane, kind = kind, flat = flat, here = here, able = able, notNow = notNow, storm = function() return cfg ~= nil and cfg.storm and K.storm() or nil end,
     share = share, whole = whole, field = field, fieldAt = fieldAt, own = function() return owned() or {} end, unheard = unheard, takes = takes, rentOf = rentOf, insurance = insurance, where = where, nearest = nearest, pay = pay, told = told, chain = chain, settle = settle, tow = tow, busy = purse.busy,
     licence = licence, whyNot = whyNot, buy = buy, worth = worth, whyNotSell = whyNotSell, sell = sell, repairCost = repairCost, whyNotRepair = whyNotRepair, repair = repair, rebuildCost = rebuildCost,
     rebuild = rebuild, guests = guests, whyNotBook = whyNotBook, book = book, giveUp = giveUp, insure = insure, who = whose.now, OPEN = OPEN, MOST = MOST}
function H.far(d)
  if vh.units() == "imperial" then return d < 300 and string.format("%d yd", d * 1.0936 // 1) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", d // 1) or string.format("%.1f km", d / 1000)
end
H.free = load(vh.read_file("free.lua"), "=free")()(vh, S)
H.world = load(vh.read_file("world.lua"), "=world")()(vh, H)
H.gate = load(vh.read_file("gate.lua"), "=gate")()(vh, H)
H.exam = load(vh.read_file("exam.lua"), "=exam")()(vh, H)
H.app = load(vh.read_file("app.lua"), "=app")()(vh, H)
receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {
  plane = {has = function(d) return d.who ~= whose.now() or plane(d.id) ~= nil end, undo = function(d) local p = d.who == whose.now() and plane(d.id) if p then remove(p) end end},
  sold = {undo = function(d) if type(d.plane) == "table" and d.who == whose.now() and kind(d.plane) and not plane(d.plane.id) then d.plane.day = nil table.insert(get().list, d.plane) save() end end},
})

local started, askAgain = vh.ticks(), 0
local function tick()
  if vh.paused() or not here() then return end
  owners()
  if vh.ticks() >= askAgain then askAgain = vh.ticks() + 60000 askOwn() end
  purse.tick(vh.ticks())
  if vh.ticks() - started > 3000 then newDay() bills() end
  H.world.tick()
  H.gate.tick()
  burn()
  if H.storm() ~= "on" then H.stormSaid = nil      -- the next storm is said again
  elseif not H.stormSaid then
    local mine = H.world.pilot()
    if mine and mine ~= "school" then            -- said, not forbidden: it is your plane
      H.stormSaid = true
      say("a storm is on. The tower says: stay on the ground. It is your plane, and your choice")
    end
  end
end
vh.every(1000, tick)

-- ---------------------------------------------------------------------------------------------------- the page
local page, shop = vh.page("My plane"), vh.page("Buy a plane")
local pick = {plane = 1, field = 1}
local function chosen() return get().list[pick.plane] end
local function need() local p = chosen() if not p then say("there is no plane number " .. pick.plane) end return p end
local PLACE = {stand = "on its stand at %s", own = "on your ground, %s", field = "without a stand at %s", waits = "waits at %s"}
function H.place(p)
  if p.wreck then return "a wreck" end
  local at, f = where(p)
  if at ~= "open" and f then return string.format(PLACE[at], f.name) end
  return "left in " .. S.area({x = p.x, y = p.y, z = p.z or 0})
end
page:section("Your planes")
page:choice("Plane number", {"1", "2", "3", "4"}, 1, function(i) pick.plane = i end)
page:status("Plane", function() local p = chosen() return p and kind(p).name or "None" end)
page:status("It stands", function() local p = chosen() return p and H.place(p) or "-" end)
page:status("Condition", function() local p = chosen() return p and (p.wreck and "a wreck" or string.format("body %d %%, engine %d %%", share(p.body) * 100 // 1, share(p.engine) * 100 // 1)) or "-" end)
page:status("Fuel", function() local p = chosen() return p and (cfg.fuel and F.words(p) or "not counted") or "-" end)
page:status("Stand", function() local p = chosen() local f = p and p.field and field(p.field) return f and string.format("%s, %s a day", f.name, money(rentOf(kind(p), f))) or "None" end)
page:status("Open bills", function() local p = chosen() return p and (p.owed and money(p.owed) .. (p.chained and ", chained" or "") or "none") or "-" end)
page:action("Pay what is open", function() local p = need() if p then if p.owed or p.chained then settle(p) else say("nothing is open") end end end)
page:help("The stand rent is booked every day. After three days behind, the plane is chained until it is paid.")
page:action("Repair it", function() local p = need() if p then repair(p) end end)
page:action("Refuel", refuel)
page:help("The plane beside you, on an airfield, by what is missing: a helicopter up to $900, a plane up to $1,200. Anywhere else a quarter is brought to an empty one for twice the price.")
page:action("Have it rebuilt", function()
  local p = need()
  if not p then return end
  if not p.wreck then return say("it is no wreck") end
  vh.decide{title = "Rebuild the " .. kind(p).name, text = "It then waits on a stand.", confirm = "Pay " .. money(rebuildCost(p)), on_answer = function(id) if id and plane(p.id) == p then rebuild(p) end end}
end)
page:action("Lead me to it", function()
  local p = need()
  if not p then return end
  if p.wreck then return say("it is a wreck - have it rebuilt first") end      -- a wreck lies nowhere you could be led to
  local f = p.waits and field(p.waits) or p
  vh.emit("guide_to", {name = kind(p).name, x = f.x, y = f.y, z = f.z or 0, from = ID, kind = "airfield"})
  say(H.place(p))
end)
page:help("With the part Map markers.")
page:action("Sell it", function()
  local p = need()
  if not p then return end
  local why = whyNotSell(p)
  if why then return say(why) end
  vh.decide{title = "Sell the " .. kind(p).name, text = "The airfield takes it as it is.", confirm = "Take " .. money(math.max(0, worth(p) - (p.owed or 0))), on_answer = function(id) if id and plane(p.id) == p then sell(p) end end}
end)
page:section("A stand")
local NAMES = {}
for i, f in ipairs(FIELDS) do NAMES[i] = f.name end
page:choice("Airfield", NAMES, 1, function(i) pick.field = i end)
page:action("Book a stand there", function() local p = need() if p then book(p, FIELDS[pick.field]) end end)
page:help("For the plane chosen above, from today, booked every day. The one it had is given up. You fly it there yourself.")
page:action("Give the stand up", function() local p = need() if p and not giveUp(p) and not p.field then say("it has none") end end)
page:section("At the airfield")
page:status("Pass", function() return H.gate.says() end)
page:action("Show my pass at the gate", function() H.gate.call() end)
page:help("Stand at the edge of the airfield. Where a gate is found, a prompt offers the same. It lets you onto the grounds without the police, until you leave. It covers no crime.")
page:section("Pilot licence")
page:status("Licence", function() local ok, why = licence() return ok and "valid" or why end)
page:action("The next step", function()
  local ok, _, step = licence()
  if ok then return say("you have your pilot licence") end
  if step.own then return H.exam.go() end
  step.open()
  say("the pilot test is in the wallet or the licences on your phone")
end)
page:action("Bring out a school plane", function() H.world.school("mammatus") end)
page:action("Bring out a school helicopter", function() H.world.school("maverick") end)
page:help("At an airfield, for a lesson or the flight test. It stands on the grounds, with a pass for as long as you have it, half an hour at the most.")
page:action("Give the school plane back", function() if not H.world.back() then say("you have none") end end)
page:link("Buy a plane", shop)
cfg = page:settings({
  {id = "airside", label = "The pass keeps the police away", section = "Settings", default = true, help = "Only on the grounds where your plane stands on a paid stand, and only after you have shown the pass. Not proven in the game yet: whatever goes wrong, this switch gives everything back at once."},
  {id = "guard", label = "Somebody at the gate", default = true, help = "Else you show the pass at the intercom."},
  {id = "wear", label = "Marks in the open", default = true, help = "Now and then a knock while a plane stands anywhere but on a stand or on your own ground. It never breaks by that, and nobody takes it."},
  {id = "tow", label = "Towed after a week", default = true, help = "A plane in the open is towed to the nearest airfield after seven days. You are warned before."},
  {id = "fuel", label = "Fuel for my planes", default = false, help = "In testing. A full tank lasts 45 minutes in a plane and half an hour in a helicopter. The engine never stops in the air: with an empty tank you still land, and then it does not start again before you refuel."},
  {id = "mark", label = "Show my planes on the map", default = false},
  {id = "storm", label = "A word about storms (in testing)", default = true, help = "While a storm is on the school lends no plane and nobody is examined; a flight test that runs is broken off, and the next one is free. You are told once when you sit down at the controls of your own. The mod itself does nothing to your planes in a storm. With Storm season it is its storm, else the weather of the game."},
})
H.cfg = cfg
shop:info("The plane waits on a stand at the airfield you have chosen under My plane. The first day of rent comes with the price.")
shop:status("Airfield", function() return FIELDS[pick.field].name end)
for _, k in ipairs(KINDS) do
  shop:section(k.name)
  shop:status("Price of the " .. k.name, function() return money(S.cost(k.price)) .. ", stand " .. money(rentOf(k, FIELDS[pick.field])) .. " a day" end)
  shop:action("Buy the " .. k.name, function()
    local f = FIELDS[pick.field]
    local why = whyNot(k, f)
    if why then return say(why) end
    vh.decide{title = k.name, text = "It waits on a stand at " .. f.name .. ". The stand costs " .. money(rentOf(k, f)) .. " a day.", confirm = "Pay " .. money(S.cost(k.price)), on_answer = function(id) if id then buy(k, f) end end}
  end)
end

vh.on("airside_ask", function() H.gate.tell() end)
whose.turn(function(_, was) F.rest() H.world.keep() save() H.world.clear(was) H.gate.lift("another one is played") data, whom, own, ownAt, askedAt, askAgain = nil, nil, nil, nil, -1e9, 0 H.exam.stop() end)
vh.on("player_spawned", function()
  F.rest() H.world.forget() H.gate.lift("the game was loaded") H.exam.stop()
  data, whom, own, ownAt, askedAt, askAgain, started = nil, nil, nil, nil, -1e9, 0, vh.ticks()
end)
vh.on_stop(function() F.rest() H.gate.stop() H.exam.stop() H.world.stop() save() vh.emit("estate_guests", {from = ID, list = {}}) end)
