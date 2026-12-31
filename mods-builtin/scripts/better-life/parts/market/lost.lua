-- Market apps, what can become of a car that is not beside you: where a bought one waits for you, thefts, and the recovery.
--   pick-up     a new car at a dealer's, an auction car beside a parking garage, one that was put right at a workshop, one the police found
--               at a police station: real places of the map (Map markers, "place_find"). Without that part, or with none known: at the
--               side of a road some hundred metres from you
--   a theft     seldom, and never beside you, never within 40 m of a home of yours, never one you have not fetched. By the hour, by what
--               it is worth, by how many people were about when you left it, and by gangs nearby. You find the empty place yourself, report
--               it, and the police find it or the insurance pays. Nobody insured it: it turns up later and in a worse state.
--               Police Supremacy decides when it is on ("car_theft" -> "car_theft_over"); without its answer it is decided here
--   a wreck     insured: a letter with a choice, repair with an excess or the payout, less what is open at the bank. And at the spot a tow truck
--               ("service_ask") and a cab home ("ride_ask")
--   recovery    a car you cannot reach comes to a workshop, for a fee. So there is always a way back

return function(vh, H)
  local L = {}
  local S, Y, C, B = H.S, H.yard, H.cars, H.book
  local APP = "Forecourt"
  local HOME, FOUND = 40, 30                     -- metres: safe around a home; near enough to see that the place is empty
  local ROLL, GAP = 600, 7200                    -- seconds played: how often it is looked whether one goes, and the least between two thefts
  local WANT = {dealer = {"dealer"}, auction = {"parking", "dealer"}, repair = {"repair"}, police = {"police"}}
  local homes, gangs = {}, {}
  local known, askedAt, answered = {}, -1e9, nil      -- kind -> list of {name, x, y, z}
  local rollAt = tonumber(vh.store.get("roll", nil)) or H.live() + ROLL
  local function note(text, kind) H.note(APP, text, kind) end

  -- ---------------------------------------------------------------- places
  vh.on("places", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" or v.from ~= "Homes" and v.from ~= "Gangs" then return end
    local list = {}
    for _, p in ipairs(v.list) do
      if type(p) == "table" and tonumber(p.x) and tonumber(p.y) and not tostring(p.name):find("^For sale") then list[#list + 1] = {x = p.x, y = p.y, z = tonumber(p.z) or 0, name = tostring(p.name or "Home"):sub(1, 40)} end
    end
    if v.from == "Homes" then homes = list else gangs = list end
  end)
  function L.atHome(at) for _, h in ipairs(homes) do if S.far(h, at) <= HOME then return true end end return false end
  local function ask()
    askedAt = vh.ticks()                         -- one question for each kind, so that the many of one do not hide the few of another
    for _, kind in ipairs({"dealer", "repair", "parking", "police"}) do vh.emit("place_find", {["for"] = "market", kinds = {kind}, from = 0, to = 20000, most = 40}) end
  end
  vh.on("place_found", function(_, v)
    if type(v) ~= "table" or v["for"] ~= "market" or type(v.list) ~= "table" then return end
    answered = vh.ticks()
    local new = {}
    for _, p in ipairs(v.list) do
      local kind = type(p) == "table" and (p.what or p.kind)
      if kind and tonumber(p.x) and tonumber(p.y) and not tostring(p.name):find("Yacht") then      -- boats are sold there
        new[kind] = new[kind] or {}
        table.insert(new[kind], {name = tostring(p.name or "A place"):sub(1, 40), x = p.x, y = p.y, z = tonumber(p.ground) or 0})
      end
    end
    for kind, list in pairs(new) do known[kind] = list end
  end)
  function L.near(kind, at)                      -- the nearest place of a kind that we know of
    local p = at or S.me() and S.pos(S.me())
    local best, far
    for _, k in ipairs(p and WANT[kind] or {}) do
      for _, x in ipairs(known[k] or {}) do local d = S.far(x, p) if not far or d < far then best, far = x, d end end
      if best then return best end
    end
  end
  function L.pick(kind, at) return {kind = kind, near = at and {x = at.x, y = at.y} or nil} end      -- found by L.tick, a moment later
  local roadAt = -1e9
  local function resolve(c, now)                 -- a car that waits needs a place
    local k = c.pick
    if k.kind ~= "road" and k.kind ~= "seller" then
      if not answered and vh.ticks() - askedAt < 8000 then return end
      local place = L.near(k.kind, k.near)
      if place then
        k.name, k.x, k.y, k.z, k.near = place.name, place.x, place.y, place.z, nil
        H.log("%s waits at %s (%s)", c.model, place.name, k.kind)
        return Y.save()
      end
    end
    if now - roadAt < 5000 then return end
    roadAt = now
    local at, h = Y.spot(S.pos(S.me()), 250, 450)      -- nobody knows such a place: beside a road, not far from you
    if not at then return end
    k.name, k.x, k.y, k.z, k.near = "beside the road", at.x, at.y, at.z, nil
    c.at = {x = at.x, y = at.y, z = at.z, h = h}
    H.log("%s waits beside a road, %.0f m from you", c.model, S.far(at, S.pos(S.me())))
    Y.save()
  end
  function L.guide(c)                            -- the button "Show me the way": only for one that waits for you
    local how, at = Y.lives(c)
    if how ~= "pickup" and not (how == "coming" and at) then return "Its place comes in a moment" end
    c.pick.show = true                           -- and a mark on the map until you sit in it, for whoever has no Map markers
    Y.save()
    vh.emit("guide_to", {from = "Forecourt", name = c.name, x = at.x, y = at.y, z = at.z})
  end

  -- ---------------------------------------------------------------- a theft
  -- How likely this one goes within ten minutes of play, 0 to about 0.1. Everything in it can be seen by whoever parks a car.
  function L.risk(c, hour)
    if c.pick or not c.at or c.lot or c.held or c.wreck or c.stolen or c.sunk or c.hot or Y.stands(c) or L.atHome(c.at) then return 0 end
    local value = H.clamp(C.worth(c) / 40000, 0.4, 2.5)
    local night = (hour >= 22 or hour < 5) and 2.5 or hour >= 18 and 1.3 or 0.6
    local eyes = 1 / (1 + (c.eyes or 0) / 4)
    local rough = 1
    for _, g in ipairs(gangs) do if S.far(g, c.at) < 300 then rough = 2 end end
    return 0.008 * value * night * eyes * rough
  end
  L.dice = math.random
  function L.steal(c)
    c.stolen = {day = S.day(), live = H.live()}
    H.tracker.taken(c, H.dice(c.id * 409 + S.day() * 53 + math.floor(H.live())))
    vh.store.set("stolen_at", H.live())
    H.log("%s stolen in %s, %s", c.model, S.area(c.at), Y.where(c))
    Y.save()
  end
  local function thieves()
    if H.live() < rollAt then return end
    rollAt = H.live() + ROLL
    vh.store.set("roll", rollAt)
    vh.emit("places_ask", {from = "market"})      -- your homes may be others by now
    if not H.cfg.theft or H.live() - (tonumber(vh.store.get("stolen_at", -1e9)) or -1e9) < GAP then return end
    local list = {}
    for _, c in ipairs(Y.cars) do if c.stolen then return end if L.risk(c, S.hour()) > 0 then list[#list + 1] = c end end
    local c = list[1] and list[math.min(#list, 1 + math.floor(L.dice() * #list))]
    if c and L.dice() < L.risk(c, S.hour()) then L.steal(c) end
  end
  function L.missing(c)                          -- you, a buyer or a driver stands before the empty place. Answers what there is to do
    if not c.stolen.seen then
      c.stolen.seen = true
      Y.save()
      H.letter(APP, "Your " .. c.name .. " is gone", "It is not where you left it, in " .. S.area(c.at) .. ". Somebody must have taken it. Report it in the app: the police look for it, and the insurance pays when they do not find it.", "forecourt", "m:" .. c.id)
    end
    return c.stolen.told and "It was stolen. The police look for it" or "It was stolen. Report it first"
  end
  local function look(p)                         -- the empty place, seen with your own eyes
    for _, c in ipairs(Y.cars) do
      if c.stolen and not c.stolen.seen and c.at and S.far(c.at, p) < FOUND and math.abs(c.at.z - p.z) < 8 then
        L.missing(c)
        note("Your " .. c.name .. " is gone. You left it right here. Report it with the app.", "alarm")
      end
    end
  end
  -- Is this one covered? Economy's "papers" are about the car you sit in, and you stand beside an empty place: so by the policy and its cars.
  function L.insured(c)
    local e = H.economy()
    if not e then return true end
    local p = e.insured
    if type(p) ~= "table" then return type(e.papers) ~= "table" or e.papers.insured ~= false end
    if p.every == true then return true end
    local key = c and S.model(c.model)
    return p.car == true and (type(p.cars) ~= "table" or not key or p.cars[string.format("%X", key)] == true)
  end
  function L.pays(c)                             -- what the insurance gives: nine tenths of its worth, and first the bank gets what is still open
    local now = c.state
    if c.claim then c.state = c.claim.state end      -- a wreck: what it was worth a moment before
    local worth = C.worth(c)
    c.state = now
    return math.max(0, C.rounded(worth * 0.9) - H.forecourt.restOf(c))
  end
  function L.report(c)                           -- answers why not
    local t = c.stolen
    if not t or not t.seen then return "Nobody knows of a theft" end
    if t.told then return "The police look for it already" end
    if H.closed() then return H.closed() end
    local d = H.dice(c.id * 977 + S.day() * 31)
    t.told, t.insured = S.day(), L.insured(c)
    t.found = not t.insured or d() < 0.5         -- decided now, for when no police answer: a load does not roll again
    t.over = S.day() + (t.insured and 3 or 4)    -- the police of Police Supremacy need three days at most
    local sends = H.tracker.sends(c)             -- the police only have to follow the signal
    if sends then t.found, t.over = true, S.day() + 1 end
    t.id = "market:" .. c.id .. ":" .. t.told
    vh.emit("car_theft", {from = "market", id = t.id, name = c.name, area = S.area(sends and t.trace or c.at), signal = sends or nil})
    H.log("%s reported, %s, %s on day %d", c.model, t.insured and "insured" or "not insured", t.found and "found" or "paid", t.over)
    Y.save()
    note("Written down: " .. c.name .. ", last seen in " .. S.area(c.at) .. ". " .. (sends and "They follow the signal of its tracker." or t.insured and "They have three days, then the insurance pays." or "It was not insured. So it is up to them to find it."))
  end
  local function found(c)
    local d = H.dice(c.id * 131 + c.stolen.told)
    c.state = math.max(20, math.floor((c.state or 100) - 8 - d() * 20 - (c.stolen.insured and 0 or 15)))
    c.miles = (c.miles or 0) + math.floor(10 + d() * 60)
    local answered = c.stolen.answered           -- they have written already
    Y.move(c, L.pick("police", c.at))
    Y.passOn(c, "found", 0.05)
    if not answered then H.letter("Police", "Your " .. c.name .. " was found", "We found it with an empty tank and a few dents. It stands in front of a police station, and the key is with you. The app Forecourt says where. It costs you nothing.", "forecourt", "m:" .. c.id) end
    note("The police have found your " .. c.name)
  end
  local function paid(c, why)                    -- why: how the letter begins, when it was not a theft
    local sum = L.pays(c)
    B.forgive(function(o) return o.kind == "rate" and o.id == c.id end)
    Y.remove(c, why and "wreck" or "stolen")
    H.letter(APP, "The insurance pays", (why or "Your " .. c.name .. " was not found.") .. " " .. (sum > 0 and "You get " .. H.money(sum) .. ", nine tenths of its worth" .. (H.forecourt.restOf(c) > 0 and ", less what was still open at the bank" or "") .. "." or "What it was worth went to the bank. You owe nothing more for it."), "forecourt")
    if sum > 0 then B.give(sum, {app = APP, text = "Insurance: " .. c.name, free = true, sold = {kind = "sold", data = {car = c}, key = "car-" .. tostring(c.id)}}) end
  end

  -- ---------------------------------------------------------------- a wreck
  local after                                    -- {c, o, at, since, panel, id, work}: at the spot, right after it
  local function runs(id) return vh.better ~= nil and vh.better.running ~= nil and vh.better.running(id) == true end
  function L.excess(c) local all = C.repair(c) return math.min(all, math.max(250, C.rounded(all * 0.15))) end
  function L.forget()
    local a = after
    after = nil
    if not a then return end
    if a.panel then vh.note_close(a.panel) end
    if a.id then vh.emit("service_done", {id = a.id}) end
  end
  function L.holds(o)                            -- the wreck stays in the world for the truck
    if after and after.o == o and (H.closed() or not S.there(o.e)) then L.forget() end
    return after ~= nil and after.o == o
  end
  function L.wrecked(c, before, o)
    if not H.cfg.wreck then return end
    L.forget()
    if runs("city-services") or runs("rides") and #homes > 0 then after = {c = c, o = o, at = S.pos(o.e), since = vh.ticks()} end
    if not L.insured(c) then return end
    c.claim = {id = "wreck:" .. c.id .. ":" .. S.day(), state = before}
    local sum = L.pays(c)
    H.log("%s is a wreck, insured: %d to pay for the repair, %d paid out", c.model, L.excess(c), sum)
    vh.emit("mail", {from = "market", id = c.claim.id, sender = "Car insurance", subject = "Your " .. c.name .. " is a wreck", app = "market.forecourt", path = "m:" .. c.id,
      text = "We are glad that you can read this. You choose: we have it put right, and " .. H.money(L.excess(c)) .. " of that are yours. Or we pay it out: " .. (sum > 0 and H.money(sum) or "what it was worth goes to the bank")
        .. (H.forecourt.restOf(c) > 0 and sum > 0 and ", less what is still open for it" or "") .. ". The app Forecourt keeps the choice open. Either way your premium goes up.",
      replies = {{id = "repair", text = "Put it right, " .. H.money(L.excess(c))}, {id = "payout", text = "Pay it out" .. (sum > 0 and ", " .. H.money(sum) or "")}}})
  end
  function L.claim(c, how)                       -- the choice. Answers why not
    if not c.claim or not c.wreck then return "There is nothing left to decide" end
    if H.closed() then return H.closed() end
    if c.held then return "It is part of a deal" end
    if B.busy() then return "One moment, the bank is busy" end      -- a payment for this car may be on its way
    if how == "repair" then return B.why(L.excess(c)) or B.pay(L.excess(c), {kind = "fix", id = c.id, text = "Your share: " .. c.name, claim = true}) end
    vh.emit("car_claim", {from = "market", fault = "own", sum = L.pays(c)})
    paid(c, "Your " .. c.name .. " is written off.")
  end
  vh.on("mail_reply", function(_, v)
    if type(v) ~= "table" or v.from ~= "market" then return end
    for _, c in ipairs(Y.cars) do
      if c.claim and c.claim.id == v.id then
        local why = L.claim(c, v.reply == "repair" and "repair" or "payout")
        if why then note(why .. ". The app keeps the choice open", "error") end
        return
      end
    end
  end)
  vh.on("service_state", function(_, v)
    local a = after
    if not a or not a.id or type(v) ~= "table" or v.id ~= a.id then return end
    if v.state == "delivered" then              -- it went away at the hook (tow.lua of City services), and nobody sees it any more
      if S.there(a.o.e) then vh.delete(a.o.e) end
      a.id = nil
      H.log("the tow truck has %s", a.c.model)
      return L.forget()
    end
    if v.hook and v.state ~= "none" and v.state ~= "gone" then a.since = vh.ticks() return end      -- they are at it
    if v.state == "none" or v.state == "gone" then a.id = nil L.forget() elseif v.state == "working" then a.work = a.work or vh.ticks() end
  end)
  local function home()
    local p, best, far = S.pos(S.me()), nil, nil
    for _, h in ipairs(homes) do local d = S.far(h, p) if not far or d < far then best, far = h, d end end
    return far and far > 150 and best or nil
  end
  local function atTheWreck(p)                   -- once a second while there is one
    local a, now = after, vh.ticks()
    if not a then return end
    if a.id then
      if a.work and now - a.work > 8000 then
        if S.there(a.o.e) then vh.delete(a.o.e) end
        H.log("the tow truck has %s", a.c.model)
        return L.forget()
      end
      if now - a.since > 180000 or S.far(p, a.at) > 200 then L.forget() end      -- nobody comes: then it goes when nobody looks, as before
      return
    end
    if a.panel then return end
    if now - a.since > 60000 or S.far(p, a.at) > 80 then return L.forget() end
    if now - a.since < 4000 or S.car(S.me()) or not S.free() then return end
    local truck, to, options = runs("city-services") and S.there(a.o.e), runs("rides") and home() or nil, {}
    if truck then options[1] = {id = "tow", text = "Call a tow truck"} end
    if to then options[#options + 1] = {id = "cab", text = "Call a cab home", right = to.name} end
    if truck and to then options[3] = {id = "both", text = "Both of them"} end
    if #options == 0 or not vh.has("decide") then return L.forget() end
    local text = "Your " .. a.c.name .. " is a wreck. Shall we send somebody?"
    local function got(id)
      if after ~= a then return end
      a.panel = nil
      if id == "cab" or id == "both" then vh.emit("ride_ask", {name = to.name, x = to.x, y = to.y, z = to.z}) end
      if id ~= "tow" and id ~= "both" then return L.forget() end
      a.id, a.since = "market:tow:" .. a.c.id .. ":" .. now, vh.ticks()
      vh.emit("service_ask", {id = a.id, from = "market", kind = "tow", at = {x = a.at.x, y = a.at.y, z = a.at.z}, text = "A tow truck for your " .. a.c.name, car = tostring(a.o.e), lent = true, to = "asker"})
    end
    if vh.has("phone_call") then a.panel = vh.phone_call{name = APP, text = text, options = options, seconds = 40, on_answer = got} end      -- in the phone while it is in the hand
    a.panel = a.panel or vh.decide{title = APP, text = text, options = options, confirm = "Send them", cancel = "I manage", seconds = 40, on_answer = got}
    if not a.panel then a.since = a.since + 1000 end      -- something else is on the screen: a moment later
  end
  function L.gaveAway(c, to)                     -- lost in a race for cars
    local rest = H.forecourt.restOf(c)
    B.forgive(function(o) return o.kind == "rate" and o.id == c.id end)
    Y.remove(c, "lost")
    H.log("%s belongs to %s now, %d still open", c.model, to, rest)
    if rest > 0 then
      if H.economy() then vh.emit("bill", {from = APP, what = "Still open: " .. c.name, amount = rest, kind = "instalment", t = S.minute()})
      else B.owe(rest, {kind = "back", id = c.id, text = "Still open: " .. c.name, till = H.live() + 1800}) end
    end
    note("Your " .. c.name .. " belongs to " .. to .. " now" .. (rest > 0 and ". What was still open for it, " .. H.money(rest) .. ", stays yours to pay" or ""))
  end
  function L.day(day)
    for i = #Y.cars, 1, -1 do
      local c = Y.cars[i]
      if c.stolen and c.stolen.told and day >= c.stolen.over then if c.stolen.found then found(c) else paid(c) end end
    end
  end

  -- What the police say, kept until it can be used: they may answer in a mission, or while everything is locked.
  local answers = vh.store.get("theft_answers", nil)
  answers = type(answers) == "table" and answers or {}
  vh.on("car_theft_over", function(_, v)
    if type(v) ~= "table" or type(v.id) ~= "string" or v.id:sub(1, 7) ~= "market:" then return end
    for _, c in ipairs(Y.cars) do
      if c.stolen and c.stolen.id == v.id then answers[v.id] = v.found == true vh.store.set("theft_answers", answers) return end
    end
  end)
  local graceAt = {}                             -- id -> when its day had come: the police of today speak first
  local function searches()
    for i = #Y.cars, 1, -1 do
      local c = Y.cars[i]
      local t = c.stolen
      local said = t and t.id and answers[t.id]
      if said ~= nil and t then
        answers[t.id] = nil
        vh.store.set("theft_answers", answers)
        H.log("%s: the police say %s", c.model, said and "found" or "not found")
        if said then t.answered = true found(c)
        elseif t.insured then paid(c)
        else                                     -- there is always a way back
          t.found, t.over = true, S.day() + 2
          Y.save()
          note("The police gave up on your " .. c.name .. ". It was not insured, but such a car often turns up after all")
        end
      elseif t and t.told and S.day() >= t.over then
        graceAt[c.id] = graceAt[c.id] or H.live()
        if H.live() - graceAt[c.id] >= 15 then graceAt[c.id] = nil L.day(S.day()) return end
      end
    end
  end

  -- ---------------------------------------------------------------- a car you cannot reach
  function L.towFee(c) return S.cost(250) end
  function L.towWhy(c)
    local how = Y.lives(c)
    return H.closed() or how == "you" and "Get out of it first" or how ~= "parked" and "It is not standing anywhere" or c.held and "It is part of a deal" or B.why(L.towFee(c))
  end
  function L.tow(c)
    local why = L.towWhy(c)
    if why then return why end
    if c.stolen then return L.missing(c) end     -- they come to an empty place, and take no money
    return B.pay(L.towFee(c), {kind = "tow", id = c.id, text = "Recovery: " .. c.name})
  end
  B.DONE.tow = function(d, ok)
    local c = Y.byId(d.id)
    if not c or not ok then return end
    Y.move(c, L.pick("repair", c.at), 180)
    vh.note{kind = "receipt", title = APP, text = c.name .. " is brought to a workshop", amount = "- " .. H.money(d.sum)}
  end

  -- ---------------------------------------------------------------- once a second, not in a mission
  function L.tick(now)
    local p = S.pos(S.me())
    for _, c in ipairs(Y.cars) do
      if c.pick and not c.pick.x and not c.at and not c.lot and not c.held then
        if not next(known) and now - askedAt > 60000 then answered = nil ask() end
        resolve(c, now)
      end
    end
    look(p)
    atTheWreck(p)
    thieves()
    searches()
  end
  vh.after(6000, function() vh.emit("places_ask", {from = "market"}) ask() end)
  return L
end
