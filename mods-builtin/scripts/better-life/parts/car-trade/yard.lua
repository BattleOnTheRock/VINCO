-- Car trade, second file: what stands in the world. A viewing (their car, the seller, five checks, a test drive, the price), your own
-- car brought to you, washing it, and a buyer who comes. One car and one person at a time.
-- Without experimental spawning, or with "Sellers and buyers in person" off, the marker stays and the talk is the same.
-- Headings: vh.road_near gives degrees, everything else in the game is in radians.

return function(vh, S, H)
  local Y = {}
  local n = vh.native
  local FAULTS, ORDER, say, log, money, clamp = H.FAULTS, H.ORDER, H.say, H.log, H.money, H.clamp
  local ANY_LOOK = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_f_x_aa_genpop_casual_mixed_mid_00"}
  local ROUND = 500                               -- metres of a test drive
  local W                                         -- the car in the world: {e, car = id of yours, or ad = id, ready, body, engine, state, mark}
  local V                                         -- what goes on: {kind = "view" / "sale" / "wash", at, road, r, ...}

  function Y.busy() return V and (V.car or true) or nil end
  function Y.what() return V and (V.kind == "view" and "looking at the " .. H.name(V.ad) or V.kind == "sale" and "a buyer for the " .. H.name(V.c) or "washing") or nil end
  function Y.why() if V then return "One thing at a time" end if not S.free() then return "Not now" end end

  -- ---------------------------------------------------------------- places and the car
  local function beside(at, r, d) return {x = at.x + math.cos(r) * d, y = at.y + math.sin(r) * d, z = at.z} end      -- to the right of the lane
  local function spot(from, to)                   -- a road that far from you: the place beside it, the lane's direction in radians, the point of the road
    local here = S.pos(S.me())
    for _ = 1, 14 do
      local a, d = math.random() * 2 * math.pi, from + math.random() * (to - from)
      local road, h = vh.road_near({x = here.x + math.cos(a) * d, y = here.y + math.sin(a) * d, z = here.z})
      if road and S.far(road, here) >= from * 0.7 and S.far(road, here) <= to * 1.3 then
        local r = math.rad(h or 0)
        return beside(road, r, 5), r, road
      end
    end
  end
  local function body(e) return tonumber((n("VEHICLE::GET_VEHICLE_BODY_HEALTH", e))) or 1 end
  local function engine(e) return tonumber((n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", e))) or 1 end
  local function speed() return tonumber((n("ENTITY::GET_ENTITY_SPEED", W.e))) or 0 end
  local function make(model, at, road, r, state, clean)      -- from a timer only
    local key = S.model(model)
    local e = key and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.5}, r)
    if not e or e == 0 then log("%s could not be made", model) return end
    n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", e, clean and 0.0 or (1 - state) * 0.9)
    local w = {e = e, state = state}
    H.stand(e, road, r, function(ok)              -- the state is given when it stands, so that setting it down costs nothing
      if not ok then return end
      if state < 0.95 then
        n("VEHICLE::SET_VEHICLE_BODY_HEALTH", e, body(e) * math.max(0.4, state))
        n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", e, engine(e) * math.max(0.6, state))
      end
      w.body, w.engine, w.ready = math.max(0.001, body(e)), math.max(0.001, engine(e)), true
      log("%s stands there, state %.2f", model, state)
    end)
    return w
  end
  local function there() return W ~= nil and S.there(W.e) end
  local function kept()                           -- the share of its state that is left since it stood there
    if not W.ready then return 1 end
    return clamp(body(W.e) / W.body, 0, 1) * 0.6 + clamp(engine(W.e) / W.engine, 0, 1) * 0.4
  end
  local function drop(delete)                     -- out of our hands: the game has it, or it is gone
    local w = W
    W = nil
    if not w then return end
    if w.mark then vh.marker_remove(w.mark) end
    if S.there(w.e) then if delete and S.car(S.me()) ~= w.e then vh.delete(w.e) else vh.release(w.e) end end
  end
  local function store()                          -- yours goes back to the yard, with every dent it has now
    local c = W and W.car and H.carOf(W.car)
    if c and there() then c.state = math.min(c.state, W.state * kept()); H.save() end
    drop(true)
  end

  -- ---------------------------------------------------------------- the end of it
  local function mark(at, name)
    V.mark = vh.marker_add(at, "objective")
    if V.mark and vh.has("marker_colour") then vh.marker_colour(V.mark, "light_blue") end
    if V.mark and vh.has("marker_name") then vh.marker_name(V.mark, name) end
    vh.emit("guide_to", {name = name, x = at.x, y = at.y, z = at.z, from = "Car trade"})
  end
  local function close()                          -- the person goes; the car stays with whoever it belongs to
    local v = V
    if not v then return nil end
    V = nil
    if v.prompt then vh.note_close(v.prompt) end
    if v.panel then vh.note_close(v.panel) end
    if v.mark then vh.marker_remove(v.mark) end
    if v.busy then S.still(S.me()) end
    vh.task_line("trade")
    vh.emit("guide_off", {from = "Car trade"})
    if v.q then local q = v.q; v.q = nil; S.leave(q, "over") end
    if v.kind == "view" and W and W.ad then drop() end
    return v
  end
  function Y.stop(why)
    local v = close()
    if v then
      log("%s: %s", v.kind, why)
      local c = v.kind == "sale" and H.carOf(v.car)
      if c then H.afterBuyer(c) end
      if why == "called off" then say("called off") end
    end
    if why == "switched off" then store() elseif why == "the game was loaded" then drop() end
  end
  function Y.taken(id) if V and V.kind == "view" and V.ad.id == id then close(); say("somebody else has bought it") end end
  function Y.bought(c)                            -- the money is there: the seller goes, the car stays
    if V and V.kind == "view" and V.ad.id == c.id then
      if W then W.ad, W.car = nil, c.id; n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", W.e, 1) end
      close()
    end
    say(W and W.car == c.id and "the keys are yours. Drive it, or leave it: it finds its way to your yard" or "it stands in your yard. Have it brought to you")
  end
  local function driveHome(q, e)                  -- the buyer, in what is theirs now
    S.still(q.ped)
    if S.car(q.ped) ~= e then n("TASK::TASK_ENTER_VEHICLE", q.ped, e, 15000, -1, 1.0, 1) end
    vh.after(9000, function()
      local sits = S.alive(q.ped) and S.there(e) and S.car(q.ped) == e
      if sits then n("TASK::TASK_VEHICLE_DRIVE_WANDER", q.ped, e, 14.0, 786603, false) end
      log("the buyer sits in it: %s", tostring(sits))
      S.leave(q, "over", sits and "stay" or "walk")
      if S.there(e) then vh.release(e) end
    end)
  end
  function Y.away(c, sold)                        -- to the workshop, sold, or fetched by the police
    if V and V.car == c.id then
      local q, w = V.q, W
      if sold and q and w and w.car == c.id and S.alive(q.ped) and S.there(w.e) and S.car(S.me()) ~= w.e then
        V.q, W = nil, nil
        close()
        return driveHome(q, w.e)
      end
      close()
    end
    if W and W.car == c.id then drop(not S.seen(S.pos(W.e))) end
  end

  -- ---------------------------------------------------------------- somebody to talk to
  local function person(name)
    local v = V
    vh.after(0, function()
      if V ~= v then return end
      local q, why = S.person{model = S.passer(90) or ANY_LOOK, at = beside(v.at, v.r, 2.2), heading = v.r + math.pi / 2, pose = "arms", name = name,
        gone = function(how) if V == v and v.q then v.q = nil; if how == "dead" then v.scared = true else v.place = true end end end}
      log("%s: %s", v.kind, q and "somebody is there" or "nobody could come: " .. tostring(why))
      if q then v.q = q else v.place = true end
    end)
  end
  local function ask(v, o)                        -- a talk; the prompt comes back when there was no answer
    v.panel = vh.talk{name = o.name, ped = v.q and v.q.ped, text = o.text, seconds = 90, options = o.options, on_answer = function(id)
      v.panel = nil
      if V ~= v then return end
      v.quiet = vh.ticks() + 800
      if id then o.on(id) end
    end}
    if not v.panel then v.quiet = vh.ticks() + 3000 end
  end
  local function work(pose, ms, done)
    V.busy = {till = vh.ticks() + ms, from = S.pos(S.me()), done = done}
    if pose then S.pose(S.me(), pose) end
  end

  -- ---------------------------------------------------------------- the test drive, with them beside you
  local function drive(done)
    V.drive = {since = vh.ticks(), gone = 0, last = S.pos(S.me()), from = kept(), top = 0, done = done}
    n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", W.e, 1)
    if V.q then S.still(V.q.ped); n("TASK::TASK_ENTER_VEHICLE", V.q.ped, W.e, 15000, 0, 1.0, 1) end
    say("take the wheel. Half " .. (vh.has("units") and vh.units() == "imperial" and "a mile" or "a kilometre") .. ", then stop")
  end
  local function tookIt(v)                        -- it was only to be tested
    v.drive = nil
    H.setGone(v.ad, true)
    n("VEHICLE::SET_VEHICLE_IS_STOLEN", W.e, true)
    S.deed("theft", {points = -5, seen = "witness", who = v.ad.seller})
    vh.emit("offence", {id = H.ID .. ":" .. S.minute(), from = H.ID, what = "driving off in a car you were to test", grade = 2, seen = "witness", evidence = 60, who = v.ad.seller, fine = 800, area = S.area(), day = S.day()})
    close()
    say("that was no test drive any more. The seller calls the police")
  end
  local function driveTick(v, now, here)
    local d = v.drive
    if not there() then v.drive = nil; close(); return say("the car is gone") end
    local ped = v.q and v.q.ped
    if ped and not d.put and now - d.since > 12000 and speed() < 1 and S.car(ped) ~= W.e then      -- they did not find the door
      d.put = true
      if n("VEHICLE::IS_VEHICLE_SEAT_FREE", W.e, 0) then n("PED::SET_PED_INTO_VEHICLE", ped, W.e, 0) end
    end
    if S.car(S.me()) == W.e then
      d.out, d.inside = nil, true
      d.gone, d.top = d.gone + math.min(60, S.far(here, d.last)), math.max(d.top, speed())
      if d.gone >= ROUND and not d.said then d.said = true; say(v.kind == "view" and "that is enough. Bring it back to where it stood" or "that is enough. Stop somewhere") end
      if v.kind == "view" and S.far(here, v.at) > 1000 then return tookIt(v) end
    else d.out = d.out or now end
    d.last = here
    local home = v.kind == "sale" or S.far(S.pos(W.e), v.at) < 30
    if speed() < 1 and (d.gone >= ROUND and home or d.out and now - d.out > (d.inside and 20000 or 45000)) then
      v.drive = nil
      if ped and S.car(ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", ped, 0, 0) end
      v.at = S.pos(W.e)
      log("test drive: %d m, %.1f m/s at most, %.2f of the state lost", math.floor(d.gone), d.top, d.from - kept())
      d.done(d.gone >= ROUND, d.from - kept(), d.top)
    end
  end

  -- ---------------------------------------------------------------- a viewing
  local CHECKS = {{"engine", "Look at the engine", "hood"}, {"tyres", "Look at the tyres", "rims"}, {"paint", "Look at the paint", "inspect"}, {"papers", "Read the papers", "notes"}, {"drive", "Drive it once round the block"}}
  local function learn(a, check)                  -- what shows there
    a.checked[check] = true
    for _, id in ipairs(ORDER) do
      if FAULTS[id].check == check then
        if a.faults[id] then a.known[id] = true end
        log("check %s: %s", check, a.faults[id] and "a fault" or "fine")
        H.save()
        return a.faults[id] and FAULTS[id].text or FAULTS[id].fine
      end
    end
  end
  function Y.odds(a, percent)                     -- how likely they come down so far: every fault you have found speaks for you
    local found = 0
    for id in pairs(a.known) do if a.faults[id] then found = found + 1 end end
    return clamp((percent == 10 and 55 or 22) + found * 20 + math.min(15, H.deals()), 5, 95)
  end
  local viewTalk
  local function check(v, k)
    v.patience = v.patience - 1
    local a = v.ad
    local function told(text) viewTalk(v, text .. (v.patience > 0 and ". One more, then I have to go." or ". So, what do you say? I have to go.")) end
    if k[1] ~= "drive" then return work(k[3], 3500, function() told(learn(a, k[1])) end) end
    if not there() then return work(nil, 4000, function() told("They drive it round the block and back. " .. learn(a, "drive")) end) end
    drive(function(all, lost)
      v.next = all and learn(a, "drive") .. "." or "That was too short to say anything."
      if lost > 0.05 then a.asked = 2; v.next = "You have dented it! The price stays as it is." end
    end)
  end
  function viewTalk(v, text)
    local a, tired, options = v.ad, v.patience <= 0 and "They look at their watch" or nil, {}
    for _, k in ipairs(CHECKS) do if not a.checked[k[1]] then options[#options + 1] = {id = k[1], text = k[2], why = tired} end end
    for _, less in ipairs({10, 20}) do options[#options + 1] = {id = "less" .. less, text = "Ask for " .. less .. " % less", right = Y.odds(a, less) .. " in 100", why = a.asked >= 2 and "The price stays now" or nil} end
    options[#options + 1] = {id = "buy", text = "Buy it", right = money(a.price), why = H.buyWhy(a)}
    options[#options + 1] = {id = "no", text = "Not for me"}
    local function again(words) vh.after(200, function() if V == v then viewTalk(v, words) end end) end
    ask(v, {name = a.seller, text = text or a.note, options = options, on = function(id)
      if id == "no" then close() return say("no deal. The ad stays until tonight") end
      if id == "buy" then if not H.buy(a) then v.paid = true end return end
      local less = tonumber(id:match("^less(%d+)$"))
      if less then
        a.asked = a.asked + 1
        local yes = math.random(100) <= Y.odds(a, less)
        log("bargain: %d %%, %s", less, yes and "yes" or "no")
        if yes then a.price, a.asked = H.round(a.price * (1 - less / 100)), 2; H.save(); return again("All right, " .. money(a.price) .. ". But then you take it now.") end
        H.save()
        if a.asked >= 2 then H.setGone(a, true); close() return say(a.seller .. " has had enough, and drives away with it") end
        return again("No. Do you know what these cost? Ask me that once more and I am gone.")
      end
      for _, k in ipairs(CHECKS) do if k[1] == id then return check(v, k) end end
    end})
  end
  function Y.view(a)
    local why = Y.why()
    if why then return why end
    local at, r, road = spot(200, 600)
    if not at then return "no road around here where they could wait" end
    if W then store() end
    V = {kind = "view", ad = a, at = at, r = r, road = road, patience = H.PATIENCE, till = vh.ticks() + 900000}
    for _ in pairs(a.checked) do V.patience = math.max(0, V.patience - 1) end      -- a second visit does not begin at the start
    mark(at, H.name(a))
    log("viewing: %s for %d at %.1f %.1f %.1f", a.model, a.price, at.x, at.y, at.z)
    say(a.seller .. " waits with the " .. H.name(a) .. ". It is on your map")
  end

  -- ---------------------------------------------------------------- your own car, here
  function Y.bring(c)
    if W and W.car == c.id and there() then return "it stands " .. math.floor(S.far(S.pos(W.e), S.pos(S.me()))) .. " m from you" end
    local why = Y.why()
    if why then return why end
    local at, r, road
    for _ = 1, 4 do                               -- better behind you than before your eyes
      at, r, road = spot(25, 90)
      if at and not S.seen(at) then break end
    end
    if not at then return "no road near you" end
    if W then store() end
    vh.after(0, function()
      if W or V then return end
      W = make(c.model, at, road, r, c.state, c.clean)
      if not W then return say("nobody can bring it. Is SETTINGS > Labs > experimental spawning ON?") end
      W.car = c.id
      n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", W.e, 1)
      W.mark = vh.marker_add(at, "objective")
      if W.mark and vh.has("marker_name") then vh.marker_name(W.mark, H.name(c)) end
      say("the " .. H.name(c) .. " stands by the road near you")
    end)
  end
  local WASH = {"rims", "windshield", "wipe"}
  function Y.wash(c)
    if c.clean then return "it shines already" end
    if not (W and W.car == c.id and there()) then return "have it brought to you first" end
    local why = Y.why()
    if why then return why end
    if S.car(S.me()) or S.far(S.pos(W.e), S.pos(S.me())) > 6 then return "stand beside it" end
    V = {kind = "wash", car = c.id, at = S.pos(W.e), r = 0}
    local step = 0
    local function next_()
      if step >= #WASH then
        c.clean = true
        if there() then n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", W.e, 0.0) end
        H.save()
        close()
        return say("the " .. H.name(c) .. " shines")
      end
      step = step + 1
      work(WASH[step], 10000, next_)
    end
    next_()
  end

  -- ---------------------------------------------------------------- a buyer
  local function wrongPapers(v)                   -- they have read them, or you have told them
    v.c.known.stolen, v.c.sale = true, nil
    vh.emit("offence", {id = H.ID .. ":" .. S.minute(), from = H.ID, what = "offering a stolen car", grade = 1, seen = "witness", evidence = 45, who = v.buyer.name, fine = 400, area = S.area(), day = S.day()})
    H.save()
    close()
    say("the papers are not in order. The buyer walks away with a phone at the ear")
  end
  local function saleTalk(v, text)
    local c, b = v.c, v.buyer
    if not v.sum then return wrongPapers(v) end
    local bad, hidden = {}, false
    for _, id in ipairs(ORDER) do if v.found[id] then bad[#bad + 1] = FAULTS[id].text end end
    for id in pairs(c.known) do if c.faults[id] and not v.found[id] then hidden = true end end
    local function again(words) vh.after(200, function() if V == v then saleTalk(v, words) end end) end
    ask(v, {name = b.name, text = text or (#bad > 0 and "I have looked at it. " .. table.concat(bad, ". ") .. ". " .. money(v.sum) .. "." or b.text .. (H.past(c) and " I asked around: " .. H.past(c) .. "." or "") .. " I would give you " .. money(v.sum) .. "."),
      options = {{id = "take", text = "It is yours", right = money(v.sum), why = H.sellWhy(c)}, {id = "more", text = "A little more", right = "one in two", why = v.more and "That was the last word" or nil},
        {id = "tell", text = "Say what is wrong with it", why = v.told and "You have said it" or not hidden and "You know of nothing they have not seen" or nil}, {id = "drive", text = "Drive a round together", why = v.driven and "You have done that" or not there() and "The car is not here" or nil}, {id = "no", text = "No deal"}},
      on = function(id)
        if id == "take" then
          if H.sell(c, v.sum, b.name) then return end
          v.paid = true
          if hidden and not v.told then S.deed("cheated", {points = -2, seen = "witness", who = b.name}) end
        elseif id == "more" then
          v.more = true
          local yes = math.random(100) <= 50
          if yes then v.sum = H.round(v.sum * 1.06) end
          again(yes and "All right. " .. money(v.sum) .. ", and that is all I have." or "No. " .. money(v.sum) .. ", or I look at the next one.")
        elseif id == "tell" then
          v.told, v.sum = true, H.offerFor(c, b, v, true)
          S.deed("honest", {points = 1, seen = "witness", who = b.name})
          again(v.sum and "Thank you for saying it. Then " .. money(v.sum) .. ".")
        elseif id == "drive" then
          v.driven = true
          drive(function(all, lost, top)
            local by = lost > 0.03 and 0.88 or top > 42 and 0.95 or all and 1.05 or 1
            v.sum = H.round(v.sum * by)
            v.next = (lost > 0.03 and "You have hit something with it! " or by < 1 and "You drive like a madman. " or by > 1 and "It drives beautifully. " or "That was short. ") .. money(v.sum) .. "."
          end)
        else
          close()
          H.afterBuyer(c)
          say("no deal")
        end
      end})
  end
  function Y.sale(c, buyer)
    local why = Y.why()
    if why then return why end
    local at, r, road
    if W and W.car == c.id and there() and S.far(S.pos(W.e), S.pos(S.me())) < 150 then at, r = S.pos(W.e), n("ENTITY::GET_ENTITY_HEADING", W.e) or 0      -- where it stands now
    else
      at, r, road = spot(60, 180)
      if at and W then store() end
    end
    if not at then return "no road around here where you could meet" end
    V = {kind = "sale", car = c.id, c = c, buyer = buyer, at = at, r = r, road = road, till = vh.ticks() + 600000}
    V.sum = H.offerFor(c, buyer, V, false)
    mark(at, "Your buyer")
    log("sale: %s, %s, offer %s", c.model, buyer.id, tostring(V.sum))
    say("they wait by the " .. H.name(c) .. ". It is on your map")
  end

  -- ---------------------------------------------------------------- four times a second
  local lineAt, lookAt = 0, 0
  local function ownCar(now, here)                -- yours, while it stands or drives about
    if now < lookAt or not W or not W.car or not W.ready then return end
    lookAt = now + 2000
    local c = H.carOf(W.car)
    if not c or not there() then return drop() end
    if n("ENTITY::IS_ENTITY_DEAD", W.e) then c.state = 0.05; H.save(); drop(); return say("the " .. H.name(c) .. " is a wreck. A dealer may still want the parts") end
    c.state = math.min(c.state, W.state * kept())
    local d = S.far(S.pos(W.e), here)
    if d < 12 and W.mark then vh.marker_remove(W.mark); W.mark = nil end
    if not V and d > 180 and not n("ENTITY::IS_ENTITY_ON_SCREEN", W.e) then store(); say("the " .. H.name(c) .. " is back in your yard") end
  end
  local function line(v, now, d)
    lineAt = now
    vh.task_line("trade", {left = v.kind == "view" and v.ad.seller .. ", " .. H.name(v.ad) or v.kind == "sale" and v.buyer.name or "Washing",
      mid = v.drive and math.floor(math.max(0, ROUND - v.drive.gone)) .. " m" or v.busy and math.max(0, math.ceil((v.busy.till - now) / 1000)) .. " s" or math.floor(d) .. " m",
      right = v.kind == "view" and money(v.ad.price) or v.sum and money(v.sum) or nil})
  end
  local function fair(at, d, from) return d < from and (d > from * 0.7 or d < from * 0.4 or not S.seen(at)) end      -- far off, out of sight, or too late to wait
  local function arrive(v, d)                     -- first the car, then whoever stands beside it
    if v.asked then return end
    if not H.cfg().people then v.asked, v.place = true, true return end
    if not v.carAsked and not W then
      if not fair(v.at, d, 200) then return end
      v.carAsked = true
      vh.after(0, function()
        if V ~= v or W then return end
        local c = v.kind == "view" and v.ad or v.c
        W = make(c.model, v.at, v.road, v.r, c.state, c.clean)
        if not W then v.noCar = true return end
        if v.kind == "view" then W.ad = c.id else W.car = c.id end
        n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", W.e, v.kind == "view" and 2 or 1)
      end)
    elseif (v.noCar or W and W.ready) and fair(v.at, d, 110) then
      v.asked = true
      if there() and v.road then v.at = S.pos(W.e) end      -- where it really stands
      person(v.kind == "view" and v.ad.seller or v.buyer.name)
    elseif W and not there() then drop(); v.noCar = true end
  end
  vh.every(250, function()
    if not V and not W then return end
    local me, now = S.me(), vh.ticks()
    if not me then return end
    local here, v = S.pos(me), V
    ownCar(now, here)
    if not v or V ~= v then return end
    if not S.alive(me) then return Y.stop("you are down") end
    if vh.has("mission") and vh.mission() then return Y.stop("a mission begins") end
    local d = S.far(here, v.at)
    if now - lineAt >= 500 then line(v, now, d) end
    if v.busy then
      local b, far = v.busy, S.far(here, v.busy.from) > 4
      if not far and now < b.till then return end
      S.still(me)
      v.busy = nil
      if not far then return b.done() end
      if v.kind == "wash" then close() end
      return say(v.kind == "wash" and "not finished. Stay beside it" or "that was too quick to see anything")
    end
    if v.kind == "wash" then return end
    if v.scared then
      Y.stop("somebody is hurt")
      return say("nobody wants to talk about cars any more")
    end
    if v.paid then                                -- the bank books it, or it did not
      if H.sellWhy({}) then return end
      v.paid = nil
    end
    if v.drive then return driveTick(v, now, here) end
    if now > v.till then Y.stop("time") return say("they have gone home") end
    arrive(v, d)
    if d < 40 then v.near = true
    elseif v.near and d > 200 then
      if v.kind == "view" and there() and S.car(me) == W.e then return tookIt(v) end
      local view = v.kind == "view"
      Y.stop("you left")
      return say(view and "you drove on. The ad stays until tonight" or "you left. They won't wait")
    end
    local ready = d < 14 and (v.q or v.place) and not v.panel and now >= (v.quiet or 0) and (v.next or not S.car(me)) and n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) == 0
    if ready and v.next then                      -- back from the test drive: they say something by themselves
      local text = v.next
      v.next = nil
      if v.prompt then vh.note_close(v.prompt); v.prompt = nil end
      if v.kind == "view" then viewTalk(v, text) else saleTalk(v, text) end
    elseif ready and not v.prompt then
      v.prompt = vh.prompt{text = "Talk to " .. (v.kind == "view" and v.ad.seller or v.buyer.name), entity = v.q and v.q.ped or nil, at = not v.q and v.at or nil, radius = v.q and 3 or 8, on_use = function()
        if V ~= v or v.panel or v.busy or v.drive or v.paid then return end
        if v.kind == "view" then viewTalk(v) else saleTalk(v) end
      end}
    elseif not ready and v.prompt then vh.note_close(v.prompt); v.prompt = nil end
  end)
  return Y
end
