-- Work, second file: small jobs that need no other mod, three to four minutes each, and a firm with helpers.
--   crates   six boxes from here to there        sweep   five spots of a yard
--   guard    three minutes at a door, two noises to look after         wash   one dirty car, five things to do on it
--   escort   somebody rides with you, about six minutes; once on the way something happens, or nothing
-- The place is beside a road, 120 to 350 m away (vh.road_near). Without experimental spawning there are no boxes, no car to wash and
-- nobody to drive: crates, sweeping and keeping watch still work, by their markers.
-- Headings: vh.road_near gives degrees, everything else in the game is in radians.

return function(vh, S, E)
  local M = {}
  local V = E.vouch                                -- bookings of the account (vouch.lua)
  local n = vh.native
  local say, log, money, clamp = E.say, E.log, E.money, E.clamp
  local KINDS = {
    {id = "crates", title = "Carry crates", rank = 1, pay = 230, minutes = 4, about = "Six boxes from one side of a yard to the other. Lift with your knees."},
    {id = "sweep", title = "Sweep a yard", rank = 1, pay = 220, minutes = 3, about = "Five spots, a broom, and your thoughts."},
    {id = "guard", title = "Keep watch", rank = 2, pay = 240, minutes = 4, about = "From rank 2. Three minutes at a door. When you hear something, go and look."},
    {id = "wash", title = "Wash a car", rank = 2, pay = 240, minutes = 4, about = "From rank 2. Rims, windscreen, bonnet, back. Needs experimental spawning."},
    {id = "escort", title = "See somebody home", rank = 3, pay = 430, minutes = 6, about = "From rank 3. Pick somebody up with your car and bring them home in one piece. Needs experimental spawning."},
  }
  M.KINDS = KINDS
  local BY = {}
  for _, k in ipairs(KINDS) do BY[k.id] = k end
  local stand = load(vh.read_file("stand.lua"), "=stand")()(vh, S, function(text) log("%s", text) end)
  local free = load(vh.read_file("free.lua"), "=free")()(vh, S)
  local desk = E.desk
  local BOXES = {"prop_am_box_cardboard_01a", "prop_am_box_cardboard_02a", "prop_am_box_cardboard_03a", "prop_am_box_cardboard_05a", "prop_am_box_cardboard_07a", "prop_am_box_cardboard_09a"}
  local CARS = {"stanier", "primo", "emperor", "asterope2", "granger", "blista2"}
  local ANY_LOOK = {"a_f_x_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00"}
  local job
  local function large() return E.cfg().large and E.rank() >= 4 end
  local function payOf(k) return S.wage(k.pay * (large() and k.id ~= "escort" and 1.6 or 1) * (desk.makesGood(k.id) and 0.5 or 1)) end      -- half: to make good

  function M.running() return job and BY[job.id].title or nil end
  function M.why(k)                               -- what speaks against it now
    if E.rank() < k.rank then return "From rank " .. k.rank end
    if job or M.round and M.round() then return "You are working already" end
    if M.elsewhere and M.elsewhere() then return "First finish the job you are doing" end      -- a job of another mod runs ("job_on"): the same words everywhere
    if not S.free() then return E.notNow(true) end
    if k.id == "escort" and not S.car(S.me()) then return "Get into a car first" end
  end
  function M.offers()                             -- three of what you may do; a different three each day
    local open = {}
    for _, k in ipairs(KINDS) do if E.rank() >= k.rank then open[#open + 1] = k end end
    local out, from = {}, S.day() % #open
    for i, k in ipairs(open) do if desk.makesGood(k.id) then from = i - 1 end end      -- what has to be made good stands there today
    for i = 1, math.min(3, #open) do
      local k = open[(from + i - 1) % #open + 1]
      local why = M.why(k)
      out[i] = {from = E.ID, id = k.id, title = k.title, pay = payOf(k), minutes = large() and k.minutes * 1.5 // 1 or k.minutes, need = k.about, rank = E.rank(), ranks = E.names, ok = why == nil, why = why}
    end
    return out
  end

  -- ---------------------------------------------------------------- where
  local function spot(from, to, side)             -- beside a road; the heading comes back in radians
    local here = S.pos(S.me())
    for _ = 1, 14 do
      local a, d = math.random() * 2 * math.pi, from + math.random() * (to - from)
      local road, h = vh.road_near({x = here.x + math.cos(a) * d, y = here.y + math.sin(a) * d, z = here.z})
      if road and S.far(road, here) >= from * 0.7 and S.far(road, here) <= to * 1.3 then
        local r = math.rad(h or 0)
        return {x = road.x + math.cos(r) * side, y = road.y + math.sin(r) * side, z = road.z}, r
      end
    end
  end
  local function along(at, r, fwd, right) return {x = at.x - math.sin(r) * fwd + math.cos(r) * right, y = at.y + math.cos(r) * fwd + math.sin(r) * right, z = at.z} end
  local function mark(at, name, colour)
    if job.mark then vh.marker_remove(job.mark) end
    job.mark = at and vh.marker_add(at, "objective") or nil
    if job.mark and vh.has("marker_colour") then vh.marker_colour(job.mark, colour or "yellow") end
    if job.mark and vh.has("marker_name") then vh.marker_name(job.mark, name) end
  end
  local function guide(at, name) vh.emit("guide_to", {name = name, x = at.x, y = at.y, z = at.z, from = "Work"}) end
  local function unprompt() if job and job.prompt then vh.note_close(job.prompt); job.prompt = nil end end
  local function offerKey(at, text, fn)           -- one key at a place
    unprompt()
    job.prompt = vh.prompt{text = text, at = at, radius = 3, on_use = function() if job and not job.busy then fn() end end}
  end

  -- ---------------------------------------------------------------- the end of it
  local function clear()
    local j = job
    if not j then return end
    unprompt()
    job = nil
    vh.emit("job_on", {from = E.ID, id = j.id, on = false})
    if j.mark then vh.marker_remove(j.mark) end
    if j.busy or j.posed then S.still(S.me()) end
    vh.task_line("job")
    vh.emit("guide_off", {from = "Work"})
    if j.set then S.strike(j.set) end
    if j.car and S.there(j.car) then vh.release(j.car) end
    if j.q then S.leave(j.q, "over") end
    if j.fore then S.leave(j.fore, "over") end
    return j
  end
  local function finish(share, stars, text)       -- share: how much of it was done
    local j = clear()
    if not j then return end
    local k = BY[j.id]
    local sum, paid = math.floor(j.pay * share + (j.tip or 0) + 0.5), true
    if sum > 0 then
      local ok, why = E.pay(sum, k.title)
      if not ok then paid = false; say(string.format("%s are kept for you: %s", money(sum), tostring(why))) end
    end
    log("%s: %.2f done, %d stars, $%d, %d s", j.id, share, stars, sum, (vh.ticks() - j.since) // 1000)
    vh.note{kind = "receipt", title = k.title, text = text or stars .. " of 5 stars", amount = sum > 0 and paid and "+ " .. money(sum) or nil}
    vh.emit("job_over", {from = E.ID, id = j.id, title = k.title, pay = sum, good = share >= 0.8, stars = stars, minutes = math.floor((vh.ticks() - j.since) / 60000 + 0.5)})
  end
  local function off(text) clear() E.off() say(text) end      -- it could not take place: nobody blames you
  function M.again() if job then vh.emit("job_on", {from = E.ID, id = job.id, on = true}) end end      -- still at it, for those who would forget it after an hour
  function M.stop(why)                            -- broken off by you, or by the game
    local j = clear()
    if not j then return end
    log("%s: %s", j.id, why)
    if why == "arrested" and E.my() then          -- no points, but the work was left lying
      desk.change(0, BY[j.id].title .. ": you were arrested")
      desk.miss(j.id, BY[j.id].title)
      say("you were arrested, and somebody else had to finish it. You can make it good")
    end
    if why ~= "broken off" and why ~= "never came" and why ~= "drunk" then      -- a load, a death, a mission: not your fault, nobody holds it against you
      if why == "you are down" or why == "a mission begins" then say("the job is off. Nobody blames you") end
      return E.off()
    end
    say(why == "drunk" and "sent home. You can make it good for half the pay, sober" or why == "never came" and "you never came, and they waited. You can make it good for half the pay" or "broken off. Nothing is paid")
    vh.emit("job_over", {from = E.ID, id = j.id, title = BY[j.id].title, why = why, pay = 0, good = false, stars = 0, minutes = math.floor((vh.ticks() - j.since) / 60000 + 0.5)})
  end

  -- ---------------------------------------------------------------- something you do for some seconds
  local function act(pose, ms, done)
    unprompt()
    job.busy, job.posed = {till = vh.ticks() + ms, from = S.pos(S.me()), done = done}, true
    S.pose(S.me(), pose)
  end
  local function tickAct(now)
    local b = job.busy
    if S.far(S.pos(S.me()), b.from) > 2.5 then S.still(S.me()); job.busy = nil; job.again = true; return say("stay where you are while you work") end
    if now < b.till then return end
    S.still(S.me())
    job.busy = nil
    b.done()
  end

  -- ---------------------------------------------------------------- crates
  local RUN = {}
  local function ground(e) n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", e, true) end
  function RUN.crates(j)
    if not j.from then
      j.most = large() and 8 or 6
      j.from, j.to, j.done = {}, {}, 0
      for i = 1, j.most do
        j.from[i], j.to[i] = along(j.at, j.r, (i - 1) % 4 * 0.9, i > 4 and 1.1 or 0), along(j.at, j.r, 14 + (i - 1) % 4 * 0.9, i > 4 and 1.1 or 0)
      end
      local list = {}
      for i = 1, j.most do list[i] = {model = BOXES[(i - 1) % #BOXES + 1], at = j.from[i], heading = j.r} end
      vh.after(0, function()
        local set = S.things(list)
        if job ~= j then return S.strike(set) end
        j.set = set
        for _, e in ipairs(set or {}) do ground(e) end
        log("crates: %d of %d boxes stand there", set and #set or 0, j.most)
      end)
    end
    if j.busy or j.prompt and not j.again then return end
    j.again = nil
    local i = j.done + 1
    local e = j.set and j.set[i]
    if not j.carry then
      mark(j.from[i], "The crates")
      offerKey(j.from[i], "Pick up crate " .. i, function() act("box_up", 2200, function()
        j.carry = true
        if e and S.there(e) then n("ENTITY::SET_ENTITY_VISIBLE", e, false) end
      end) end)
    else
      mark(j.to[i], "Here")
      offerKey(j.to[i], "Put it down", function() act("box_down", 2000, function()
        j.carry, j.done = nil, i
        if e and S.there(e) then
          n("ENTITY::SET_ENTITY_COORDS", e, j.to[i], false, false, false, false, -1.0)
          n("ENTITY::SET_ENTITY_VISIBLE", e, true)
          ground(e)
        end
        if j.done >= j.most then
          local s = (vh.ticks() - j.began) / 1000 / j.most
          finish(1, s < 30 and 5 or s < 45 and 4 or 3)
        end
      end) end)
    end
  end
  local function some(j) return (j.done or 0) .. " of " .. (j.most or 0) end

  -- ---------------------------------------------------------------- sweeping
  function RUN.sweep(j)
    if not j.from then
      j.most, j.done, j.from = large() and 8 or 5, 0, {}
      for i = 1, j.most do local a = i * 2.4 j.from[i] = along(j.at, j.r, 3 + math.cos(a) * (2 + i * 1.1), math.sin(a) * (2 + i * 0.5)) end
    end
    if j.busy or j.prompt and not j.again then return end
    j.again = nil
    local i = j.done + 1
    mark(j.from[i], "Sweep here")
    offerKey(j.from[i], "Sweep here", function() act("sweep", 14000, function()
      j.done = i
      if i >= j.most then finish(1, (vh.ticks() - j.began) / 1000 / j.most < 32 and 5 or 4) end
    end) end)
  end

  -- ---------------------------------------------------------------- keeping watch
  local NOISE = {"Something falls over behind you", "Footsteps, and then nothing", "Somebody tries a door", "Glass, somewhere on the left", "A torch, for a second"}
  function RUN.guard(j, now, here)
    if not j.from then
      j.from, j.most, j.noises, j.seen_, j.away = j.at, (large() and 270 or 180) * 1000, large() and 3 or 2, 0, 0
      j.next, j.heard = now + 45000, 0
      j.lookedAt = now
      mark(j.at, "Your door")
      say("this is the door. Stay within ten metres, and look after every noise")
    end
    local step = math.min(2000, now - j.lookedAt)
    j.lookedAt = now
    if j.noise then
      if S.far(here, j.noise.at) < 4 then
        j.seen_ = j.seen_ + 1
        say(({"a cat. It looks at you as if you were in the wrong place", "nobody there, only the wind", "two kids, gone before you could say a word"})[math.random(3)])
        j.noise = nil
        j.next = now + 50000
        mark(j.at, "Your door")
      elseif now > j.noise.till then say("whoever it was is gone"); j.noise = nil; j.next = now + 50000; mark(j.at, "Your door") end
      return
    end
    if S.far(here, j.at) > 10 then
      j.away = j.away + step
      if not j.warned then j.warned = true; say("back to your door") end
      if j.away > 30000 then return finish(0, 0, "You left your post") end
    else j.warned = nil; j.stood = (j.stood or 0) + step end
    if j.heard < j.noises and now >= j.next then
      j.heard = j.heard + 1
      j.noise = {at = along(j.at, j.r, (j.heard % 2 == 0 and -1 or 1) * 18, 2), till = now + 25000}
      mark(j.noise.at, "The noise", "orange")
      return vh.note{kind = "info", title = "You hear something", text = NOISE[math.random(#NOISE)] .. ". Go and look."}
    end
    if (j.stood or 0) >= j.most - j.heard * 20000 and j.heard >= j.noises then finish(1, clamp(5 - (j.noises - j.seen_) * 2 - (j.away > 8000 and 1 or 0), 1, 5)) end
  end

  -- ---------------------------------------------------------------- washing a car
  local WASH = {{"rims", 1.4, -1.35, "The front rim"}, {"windshield", 0.9, -1.3, "The windscreen"}, {"hood", 2.7, 0, "The bonnet"}, {"rims", 1.4, 1.35, "The other rim"}, {"wipe", -2.7, 0, "The back"}}
  function RUN.wash(j)
    if not j.asked then
      j.asked, j.done, j.most = true, 0, #WASH
      vh.after(0, function()
        if job ~= j then return end
        local at, way, road, why = free.near(along(j.at, j.r, 0, -5), j.r, 5, 40)
        if not at then                             -- all taken: looked at again four times, eight seconds apart
          j.looks = (j.looks or 0) + 1
          log("wash: %s", tostring(why))
          if j.looks > 4 then return off("there is no room for a car here. Nobody blames you. Try it on an open road") end
          if j.looks == 1 then say("no room for the car yet. Wait a moment") end
          j.lookAt = vh.ticks() + 8000
          return
        end
        j.at, j.r = at, way
        mark(at, "The car")
        local key = S.model(CARS[math.random(#CARS)]) or S.model(CARS)
        local e = key and vh.spawn_vehicle(key, {x = j.at.x, y = j.at.y, z = j.at.z + 0.5}, j.r)
        if job ~= j then if e then vh.release(e) end return end
        if not e or e == 0 then return off("the car never came. Is SETTINGS > Labs > experimental spawning ON?") end
        n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", e, 2)
        stand(e, road, j.r, function(ok, crowded)      -- the work begins once it stands
          if job ~= j then if S.there(e) then vh.release(e) end return end
          if not ok or crowded then
            if crowded and S.there(e) then vh.release(e) end
            return off(ok and "there is no room for a car here. Nobody blames you. Try it on an open road" or "the car is gone. Nobody blames you")
          end
          j.car = e
        end, free)
        n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", e, 1.0)
        log("wash: the car stands there")
      end)
    end
    if j.lookAt and vh.ticks() >= j.lookAt then j.lookAt, j.asked = nil, nil return end
    if not j.car or j.busy or j.prompt and not j.again then return end
    if not S.there(j.car) then return off("the car is gone. Nobody blames you") end
    j.again = nil
    local at, h, i = S.pos(j.car), n("ENTITY::GET_ENTITY_HEADING", j.car) or j.r, j.done + 1
    local w = WASH[i]
    local to = along(at, h, w[2], w[3])
    mark(to, w[4])
    offerKey(to, "Wash: " .. w[4]:lower(), function() act(w[1], 11000, function()
      j.done = i
      if S.there(j.car) then n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", j.car, math.max(0.0, 1.0 - i / #WASH)) end
      if i >= #WASH then finish(1, (vh.ticks() - j.began) / 1000 < 110 and 5 or 4, "It shines like on the first day") end
    end) end)
  end

  -- ---------------------------------------------------------------- seeing somebody home
  local function part(v) v = tonumber(v) or 1 return clamp(v > 1.5 and v / 1000 or v, 0, 1) end
  local function body(car) return part(n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car)) end
  local function freeSeat(car) for _, seat in ipairs({0, 1, 2}) do if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, seat) then return seat end end end
  local function event(j, now)
    j.happened = true
    if j.event == "tail" then
      j.asking = vh.call{name = "Your passenger", ped = j.q and j.q.ped, text = "That car has been behind us for three corners. Can you lose it?", yes = "Hold on tight", no = "That is nothing", seconds = 15, on_answer = function(id)
        j.asking = nil
        if job ~= j then return end
        if id == "yes" then j.lose = {till = vh.ticks() + 45000, gone = 0}; say("half a kilometre in 45 seconds")
        else j.scared = math.random(100) <= 50; say(j.scared and "they don't believe you, and look back all the time" or "it turns off at the next corner") end
      end}
    elseif j.event == "stop" then
      j.asking = vh.call{name = "Your passenger", ped = j.q and j.q.ped, text = "Could you stop for a moment? I want to look whether my sister's light is on.", yes = "Of course", no = "Better not", seconds = 15, on_answer = function(id)
        j.asking = nil
        if job ~= j then return end
        if id == "yes" then j.halt = vh.ticks() + 30000; say("stop anywhere, within 30 seconds") else j.less = 1 end
      end}
    end
    if j.event and not j.asking then j.event = nil end
    log("escort: on the way: %s", tostring(j.event))
  end
  function RUN.escort(j, now, here)
    local me = S.me()
    local car = S.car(me)
    if not j.q and not j.riding then
      if not j.asked and S.far(here, j.at) < 90 and (S.far(here, j.at) < 60 or not S.seen(j.at)) then
        j.asked = true
        vh.after(0, function()
          if job ~= j then return end
          local q, why = S.person{model = S.passer(90) or ANY_LOOK, at = j.at, heading = j.r + math.pi / 2, pose = "wait", name = "Your passenger", gone = function(why) if job == j and not j.over_ then j.q = nil; j.lost = why end end}
          log("escort: %s", q and "somebody waits" or "nobody could come: " .. tostring(why))
          if job ~= j then return S.leave(q) end
          if q then j.q = q else off("nobody waits there. Try it again in a moment") end
        end)
      end
      if j.lost then return off("they are gone. Nobody blames you") end
      return
    end
    if j.lost or not j.q then return off("they are gone. Nobody blames you") end
    local ped = j.q.ped
    if not j.riding then
      if not car or S.far(here, j.at) > 12 or n("ENTITY::GET_ENTITY_SPEED", car) > 1 then return end
      if not j.boards then
        local seat = freeSeat(car)
        if not seat then if not j.full then j.full = true; say("there is no free seat in this car") end return end
        S.still(ped)
        j.boards = {at = now, car = car, seat = seat}
        n("TASK::TASK_ENTER_VEHICLE", ped, car, 12000, seat, 1.0, 1)
      elseif S.car(ped) == j.boards.car then
        j.riding, j.car_, j.body = true, car, body(car)
        local to, r = spot(1100, 1900, 4)
        if not to then to, r = spot(400, 1100, 4) end
        if not to then return off("no way from here. Nobody blames you") end
        j.to, j.r2, j.long = to, r, S.far(here, to)
        local roll = math.random(100)
        j.event = E.cfg().events and (roll <= 35 and "tail" or roll <= 70 and "stop") or nil
        j.last = here
        mark(to, "Their home")
        guide(to, "Their home")
        say("home, please. " .. "And not too fast")
      elseif now - j.boards.at > 12000 then n("PED::SET_PED_INTO_VEHICLE", ped, j.boards.car, j.boards.seat); j.boards.at = now end
      return
    end
    if car ~= j.car_ then
      if not S.there(j.car_) then return off("the car is gone. Nobody blames you") end      -- the game took it away
      j.out = j.out or now
      if now - j.out > 45000 then return finish(0, 0, "You left them alone in the car") end
      return
    end
    j.out = nil
    local left = S.far(here, j.to)
    local step = S.far(here, j.last)
    j.last = here
    if not j.happened and left < j.long * 0.65 then event(j, now) end
    if j.lose then
      j.lose.gone = j.lose.gone + step
      if j.lose.gone >= 500 then j.lose = nil; j.tip = 60; say("gone. That was good driving")
      elseif now > j.lose.till then j.lose = nil; j.scared = true; say("it is still there, and then it turns off") end
    end
    if j.halt then
      if n("ENTITY::GET_ENTITY_SPEED", car) < 0.5 then j.halt = nil; j.tip = 40; say("the light is on. Thank you, that means a lot")
      elseif now > j.halt then j.halt = nil; j.less = 1; say("never mind, it was too late anyway") end
    end
    if left < 16 and n("ENTITY::GET_ENTITY_SPEED", car) < 1 then
      local lost = math.max(0, j.body - body(car))
      j.over_ = true
      finish(1, clamp(5 - math.floor(lost * 12) - (j.scared and 2 or 0) - (j.less or 0), 1, 5), lost > 0.08 and "Home. They will not forget that drive" or "Home, safe and sound")
    end
  end

  -- ---------------------------------------------------------------- how you come to work
  local function says(j, text)                    -- the foreman to your face, or on the phone when nobody could come
    local name = desk.FOREMAN[j.id]
    if j.fore and S.alive(j.fore.ped) then vh.talk{name = name, ped = j.fore.ped, seconds = 9, text = text, options = {}}
    else vh.call{name = name, text = text, yes = "I am sorry", no = "All right", seconds = 12} end
  end
  local function fit(j)                           -- false: they send you home, or it is not known yet whether somebody stands there to say it
    local b = E.cfg().notice ~= false and desk.FOREMAN[j.id] and E.body()
    if not b then return true end
    local drunk, blood, look = tonumber(b.drunk) or 0, tonumber(b.blood) or 0, tonumber(b.look) or 100
    if (drunk >= 40 or blood >= 40 or look < 35) and j.foreAsked and not j.foreDone then return false end
    if drunk >= 40 then
      log("%s: drunk %d, sent home", j.id, drunk)
      says(j, "I can smell it from here. Go home, before something falls on you.")
      M.stop("drunk")
      return false
    end
    if blood >= 40 or look < 35 then
      log("%s: blood %d, look %d, a remark", j.id, blood, look)
      says(j, blood >= 40 and "Is that blood? The neighbours are watching. Wash it off, and it will cost you a little." or "You look as if you slept under the truck. Wash before you come here. It will cost you a little.")
      j.tip = -math.floor(j.pay * 0.1 + 0.5)
      E.sloppy(blood >= 40 and "blood on your clothes" or "filthy at work")
    end
    return true
  end

  -- ---------------------------------------------------------------- one of them begins
  function M.start(id)
    local k = BY[id]
    if not k then return end
    local why = M.why(k)
    if why then return say(why) end
    local at, r = spot(id == "escort" and 200 or 90, id == "escort" and 450 or 300, id == "wash" and 5 or 7)
    if not at then return say("nobody needs you around here. Try it somewhere else") end
    job = {id = id, at = at, r = r, pay = payOf(k), since = vh.ticks()}
    vh.emit("job_on", {from = E.ID, id = id, on = true})
    mark(at, k.title)
    guide(at, k.title)
    log("%s: begins at %.1f %.1f %.1f, $%d", id, at.x, at.y, at.z, job.pay)
    say(k.title .. ". It is on your map")
    return true
  end
  local lineAt = 0
  vh.every(250, function()
    local j = job
    if not j then return end
    local me, now = S.me(), vh.ticks()
    if not me or not S.alive(me) then return M.stop("you are down") end
    if vh.has("mission") and vh.mission() then return M.stop("a mission begins") end
    local arrest = n("TASK::IS_PED_BEING_ARRESTED", me)
    if arrest == true or type(arrest) == "number" and arrest ~= 0 then return M.stop("arrested") end
    local here = S.pos(me)
    local d = S.far(here, j.to and j.id == "escort" and j.to or j.at)
    if now - lineAt >= 500 then
      lineAt = now
      local mid = j.busy and math.max(0, math.ceil((j.busy.till - now) / 1000)) .. " s" or j.id == "guard" and j.began and math.max(0, math.ceil(((j.most or 0) - (j.stood or 0)) / 1000)) .. " s" or j.most and j.id ~= "guard" and some(j) or math.floor(d) .. " m"
      vh.task_line("job", {left = BY[j.id].title, mid = mid, right = money(j.pay)})
    end
    if j.busy then return tickAct(now) end
    if now - j.since > 900000 and not (j.began or j.riding or j.boards) then return M.stop("never came") end      -- whoever waits to be seen home does not wait for ever either
    if j.id ~= "escort" then
      if not j.foreAsked and d < 90 then            -- the foreman stands there before you come, eight metres from the work
        j.foreAsked = true
        vh.after(0, function()
          if job ~= j then return end
          local at = along(j.at, j.r, -8, 1)
          local q = free.at(at) and desk.foreman(j.id, at, j.r, BY[j.id].about)
          j.foreDone = true
          if q and job ~= j then return S.leave(q, "over") end
          j.fore = q or nil
        end)
      end
      if d > 150 and j.began then return finish(0, 0, "You walked away. Nothing is paid") end      -- giving up, as "Stop working" is
      if d > 25 and not j.began or S.car(me) then unprompt(); j.again = true return end
      if not j.began then
        if not fit(j) then return end
        j.began = now; vh.emit("guide_off", {from = "Work"})
      end
    end
    RUN[j.id](j, now, here)
  end)

  -- ---------------------------------------------------------------- a firm of your own, from rank 5
  -- Opened while Economy balances the money its helpers bring three times as much (firm.by): it pays for itself in about two weeks of
  -- the game. One from before stays as it was. A day's takings want 40 minutes of play, firm.lived counts them, three days at most.
  local PRICE, HIRE, TAKES, WAGE, MOST = 9000, 600, 420, 240, 3
  local shops = 1
  vh.on("economy", function(_, v) if type(v) == "table" then shops = tonumber(v.shops) or 1 end end)
  local function firm() local my = E.my() return my and my.firm end
  local function by() local f = firm() return f and (f.by or 1) or shops > 1 and 3 or 1 end
  function M.lived(seconds) local f = firm() if f then f.lived = clamp((f.lived or 3) + seconds / 2400, 0, 3) end end
  vh.every(20000, function() if firm() and not vh.paused() then M.lived(20) end end)
  local receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, E.ID, S, {      -- an older save gives the money back
    firm = {has = function() return firm() ~= nil end, undo = function() if not E.my() then return false end E.my().firm = nil; E.save() end},
    helper = {has = function() return firm() ~= nil and firm().helpers > 0 end, undo = function() local f = firm() if f then f.helpers = math.max(0, f.helpers - 1); E.save() end end},
  })
  M.receipts = receipts
  function M.found()
    if firm() then return say("you have your firm already") end
    if E.rank() < 5 then return say("from rank 5") end
    local sum = S.cost(PRICE)
    local ok, why
    if sum > (vh.cash() or 0) and vh.has("bank_take") then ok, why = V.take(sum, "a trade licence") else ok, why = vh.cash_take(sum) end
    if not ok then return say("not opened: " .. tostring(why)) end
    vh.emit("expense", {from = E.ID, what = "a trade licence", sum = sum, kind = "invest", t = S.minute()})
    E.my().firm = {helpers = 0, till = 0, day = S.day(), by = by()}
    receipts.bought("firm", sum, "Your firm")
    E.save()
    say("the firm is yours. Take somebody on")
  end
  function M.hire()
    local f = firm()
    if not f then return say("open the firm first") end
    if f.helpers >= MOST then return say("three helpers are the most") end
    local sum = S.cost(HIRE)
    local ok, why = vh.cash_take(sum)
    if not ok then return say("not taken on: " .. tostring(why)) end
    vh.emit("expense", {from = E.ID, what = "tools for a helper", sum = sum, kind = "invest", t = S.minute()})
    f.helpers = f.helpers + 1
    receipts.bought("helper", sum, "Tools for a helper")
    E.save()
    say("somebody starts tomorrow")
  end
  function M.fire()
    local f = firm()
    if not f or f.helpers < 1 then return say("nobody works for you") end
    f.helpers = f.helpers - 1
    E.save()
    say("they say goodbye")
  end
  function M.fetch()
    local f = firm()
    if not f or f.till < 1 then return say("there is nothing to fetch") end
    local sum = math.min(5000, f.till)
    local ok, why = vh.cash_add(sum)
    if not ok then return say("not paid: " .. tostring(why)) end
    f.till = f.till - sum
    vh.emit("income", {from = E.ID, what = "takings of your firm", sum = sum, kind = "shop", t = S.minute()})
    E.save()
    say(money(sum) .. " fetched")
  end
  function M.settle()                             -- once a game day, at most three days at once
    local f, today = firm(), S.day()
    if not f or f.day == today then return end
    local days, sum = today > f.day and math.min(3, today - f.day) or 0, 0
    local lived = math.min(days, f.lived or 3)
    f.day, f.lived = today, (f.lived or 3) - lived
    for i = 1, days do
      local one = 0
      for _ = 1, f.helpers do one = one + (math.random(100) <= 10 and 0 or math.floor(TAKES * (0.8 + math.random() * 0.4))) - WAGE end
      sum = sum + math.floor(one * by() * clamp(lived - i + 1, 0, 1) + 0.5)
    end
    f.till = clamp(math.floor(f.till + sum), 0, 9000)
    f.last = sum
    E.save()
    if days > 0 and f.helpers > 0 then log("firm: %d days, %d helpers, $%d", days, f.helpers, sum) end
  end
  local function firmText() local f = firm() return not f and "not open" or string.format("%d of %d helpers, %s in the office", f.helpers, MOST, money(f.till)) end
  function M.act(act) if act == "found" then M.found() elseif act == "hire" then M.hire() elseif act == "fire" then M.fire() elseif act == "fetch" then M.fetch() end end
  function M.site(items, pages)
    if E.rank() < 5 and not firm() then return end
    items[#items + 1] = {text = "Your firm", sub = firmText(), open = "firm"}
    local f = firm()
    pages.firm = {{kind = "head", text = "Your firm", sub = firmText()}, not f and {kind = "button", text = "Open it", right = money(S.cost(PRICE)), act = "found", confirm = "Pay " .. money(S.cost(PRICE)) .. "?"} or {kind = "button", text = "Fetch the takings", act = "fetch", why = f.till < 1 and "There is nothing to fetch" or nil}}
    if f then
      table.insert(pages.firm, {kind = "button", text = "Take a helper on", act = "hire", why = f.helpers >= MOST and "Three are the most" or nil, confirm = "Pay " .. money(S.cost(HIRE)) .. " for tools? They cost " .. money(WAGE * by()) .. " a day and bring about " .. money(TAKES * by()) .. "."})
      table.insert(pages.firm, {kind = "button", text = "Let a helper go", act = "fire", why = f.helpers < 1 and "Nobody works for you" or nil, confirm = "Let a helper go?"})
    end
  end
  function M.page(page)
    page:section("Your firm")
    page:status("The firm", firmText)
    page:action("Open the firm", M.found)
    page:help("From rank 5 with small jobs. Up to three helpers do them for you. A day's takings want 40 minutes of play: days you sleep through bring little.")
    page:status("A helper", function() return string.format("%s for tools, %s a day, brings about %s", money(S.cost(HIRE)), money(WAGE * by()), money(TAKES * by())) end)
    page:action("Take a helper on", M.hire)
    page:action("Let a helper go", M.fire)
    page:action("Fetch the takings", M.fetch)
  end
  return M
end
