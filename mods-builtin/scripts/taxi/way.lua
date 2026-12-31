-- What happens on the way, for Taxi fares. In testing: not yet seen in the game.
--   police    "stop_state" of Traffic stop: while the officer talks your time stands still, and the passenger has something to say. A ticket costs
--             comfort. An arrest: they get out, and most of them pay for the part they rode
--   a road    "road_closed" near you: the police have closed it, and they wait a minute longer, once in a ride
--   a crash   a heavy hit: they want to stop. Stand within twenty seconds, then calm them, let them go or pay for the fright. A very heavy one:
--             they are hurt, "hospital_ask" brings an ambulance, and the rating is one star
--   the car   it does not drive any more, or the tank is empty ("car_state" of Car care): after half a minute they pay their part and take another
--   licence   gone during a shift: the taxi office rings once, and the shift is over
--   a storm   "storm_state": more fares, better pay, and somebody who asks you to drive slowly. Over: everything as before
-- Told to the others: "with" {kind = "fare", n, seats} while somebody rides along.
--   W.tick(now, car, here)   three times a second while they sit in your car        W.hit(loss)   the body lost that much, in thousandths
--   W.pause(), W.more()      what a storm does to the break between two fares and to the fare       W.told()   somebody got in or out
-- H: ID, J, cfg(), ride(), shift(), stopShift(), name(), part(share, text, stars, fault), share(here)

return function(vh, S, H)
  local W = {}
  local n = vh.native
  local J = H.J
  local HEAVY, WORST = 120, 350                   -- thousandths of the body, lost at once
  local STUCK, PATIENCE = 30000, 20000
  local WAITS = 300000                            -- ms: so long somebody who is hurt waits for an ambulance
  local function log(...) vh.log("taxi: " .. string.format(...)) end
  local function on() return H.cfg() ~= nil and H.cfg().way ~= false end
  local function say(text, seconds) vh.note{kind = "info", title = H.name(), text = text, seconds = seconds or 8} end
  local function one(list) return list[math.random(#list)] end
  local function less(r, by) r.comfort = math.max(0, math.min(100, r.comfort - by)) end
  local function driving() local r = H.ride() return r and r.state == "driving" and r or nil end

  -- ---------------------------------------------------------------- the storm
  local storm, stormAt = nil, -1e9
  vh.on("storm_state", function(_, v)
    if type(v) ~= "table" then return end
    local was = storm
    storm, stormAt = (v.state == "warning" or v.state == "on") and v.state or nil, vh.ticks()
    if not on() or not H.shift() or was == storm then return end
    if storm == "on" then vh.notify("Taxi: the phones do not stop. Everybody wants to get home before the roads are under water")
    elseif was == "on" and not storm then vh.notify("Taxi: the storm is over, and so is the rush") end
  end)
  function W.storm() return on() and vh.ticks() - stormAt < 3600000 and storm or nil end
  function W.pause() local s = W.storm() return s == "on" and 0.5 or s == "warning" and 0.7 or 1 end
  function W.more() local s = W.storm() return s == "on" and 1.4 or s == "warning" and 1.15 or 1 end

  -- ---------------------------------------------------------------- the police
  local stop                                      -- since when the officer talks
  local LINES = {"Did you do something? Please tell me that you did nothing.", "Officer, we were only talking about the weather.", "Is the meter running? I only ask."}
  local function arrested()
    stop = nil
    if not H.ride() and not H.shift() then return end
    H.stopShift()
    local r = driving()
    if not r then
      if H.ride() then return H.part(0, "Taxi: the shift is over") end
      return vh.notify("Taxi: the shift is over")      -- nobody in the car: it is said all the same
    end
    local pays = not r.mood.hot and (r.regular ~= nil or math.random(100) <= 60)
    log("arrested with somebody in the car, they %s", pays and "pay their part" or "pay nothing")
    say(pays and "I get out here. This is for the way so far. Good luck." or "I get out here. You do not expect money for this, do you?")
    H.part(pays and H.share() or 0, "Taxi: your passenger got out", 2, true)
  end
  vh.on("stop_state", function(_, v)
    if type(v) ~= "table" or not on() then return end
    local r = driving()
    if v.state == "talk" then
      stop = stop or vh.ticks()
      if r and not r.cops then r.cops = true say(r.mood.hot and "If they ask, you have never seen me." or one(LINES)) end
    elseif v.state == "over" or v.state == "none" then
      local talked = stop
      stop = nil
      if v.result == "arrest" then return arrested() end
      if not r or not talked then return end
      if v.fled == true or v.result == "fled" then less(r, 40) say("Are you mad? That was the police! I want to get out alive.")
      elseif v.result == "ticket" then less(r, 12) say("A ticket. That comes off your tip, I am afraid.")
      elseif v.result == "bribed" then less(r, 5) say("I was looking out of the window. I have seen nothing.")
      elseif v.result == "warning" then say("That went well. Shall we?") end
    end
  end)
  vh.on("own_arrest", function() if on() then arrested() end end)
  vh.on("custody", function(_, v) if type(v) == "table" and v.on == true and on() then arrested() end end)

  vh.on("road_closed", function(_, v)
    local r, me = driving(), S.me()
    if type(v) ~= "table" or v.on ~= true or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) or not on() or not r or not r.due or r.closed or not me or S.far(S.pos(me), v.at) > 400 then return end
    r.closed, r.due = true, r.due + 60000
    say("Look at that, they have closed the road. Then go round. I can wait a minute.")
  end)

  -- ---------------------------------------------------------------- hurt
  local hurt                                      -- {ped, id, at, state}: one at a time
  local function done()
    local h = hurt
    hurt = nil
    if h and S.there(h.ped) then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", h.ped, false)
      if h.walks and S.alive(h.ped) then n("TASK::TASK_WANDER_STANDARD", h.ped, 10.0, 0) end
      vh.release(h.ped)
    end
  end
  local function injured(r, loss)
    log("a very heavy hit, %d of 1000: the passenger is hurt", loss)
    done()
    local h = {ped = r.passenger, id = H.ID .. ":h" .. vh.ticks(), at = vh.ticks()}
    hurt = h
    say("My arm ... I cannot move my arm.", 10)
    r.passenger = nil                             -- not released with the ride: they wait for the ambulance
    H.part(0, "Taxi: your passenger is hurt. One star", 1, true)
    if S.car(h.ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", h.ped, 0, 0) end
    vh.after(3000, function()
      if hurt ~= h then return end
      if not S.alive(h.ped) then return done() end
      n("TASK::TASK_STAND_STILL", h.ped, -1)
      local at = S.pos(h.ped)
      vh.emit("hospital_ask", {id = h.id, from = H.ID, who = "person", ped = tostring(h.ped), ours = true, hurt = math.min(80, 30 + loss // 12), at = {x = at.x, y = at.y, z = at.z}})
      vh.after(WAITS, function()                  -- an ambulance that was promised and never came: nobody stands there for ever
        if hurt ~= h then return end
        h.walks = true
        log("no ambulance after %d s, they walk away", WAITS // 1000)
        done()
      end)
      vh.after(1500, function()
        if hurt ~= h or h.state then return end   -- nobody answered
        h.walks = true
        vh.notify("Taxi: they hold their arm and walk away to find a doctor")
        done()
      end)
    end)
  end
  vh.on("hospital_state", function(_, v)
    local h = hurt
    if type(v) ~= "table" or not h or v.id ~= h.id then return end
    h.state = v.state
    if v.state == "none" then h.walks = true vh.notify("Taxi: they hold their arm and walk away to find a doctor") done()
    elseif v.state == "driving" or v.state == "arrived" or v.state == "treated" or v.state == "over" then h.walks = v.state == "treated" done() end
  end)

  -- ---------------------------------------------------------------- a heavy hit
  local function calmed(r)
    r.scare.panel = nil
    r.scare = nil
  end
  local function talk(r)
    local sum = S.cost(50)
    r.scare.asked = true
    r.scare.panel = vh.talk{name = H.name(), ped = r.passenger, seconds = 25, text = "Stop, stop. My heart. I want to get out.", options = {
      {id = "calm", text = "Breathe. It is over, and nobody is hurt"}, {id = "pay", text = "This is for the fright. $" .. sum}, {id = "out", text = "Of course. You owe me nothing"}},
      on_answer = function(id)
        if H.ride() ~= r or not r.scare then return end
        calmed(r)
        if id == "out" then say("Thank you. I walk the rest.") return H.part(0, "Taxi: your passenger got out", 3) end
        if id == "pay" then
          local ok, why = vh.cash_take(sum)
          if ok then
            vh.emit("expense", {from = H.ID, what = "for a fright in the taxi", sum = sum, kind = "work", t = S.minute()})
            less(r, -25)
            return say("That is decent of you. Go on, but slowly.")
          end
          vh.notify("Taxi: you could not pay them - " .. tostring(why or "not enough money in your wallet"))
        end
        if id == "calm" and r.comfort >= 50 then less(r, -10) return say("All right. All right. But slowly now, please.") end
        say("No. Not one more metre with you.")
        H.part(0, "Taxi: your passenger got out", 2, true)
      end}
    if not r.scare.panel then calmed(r) end
  end
  function W.hit(loss)
    local r = driving()
    if not r or not on() or loss < HEAVY then return end
    if loss >= WORST then return injured(r, loss) end
    if r.scare or r.scaredAt and vh.ticks() - r.scaredAt < 60000 then return end
    r.scare, r.scaredAt = {till = vh.ticks() + PATIENCE}, vh.ticks()
    log("a heavy hit, %d of 1000", loss)
    say(one({"Stop the car. Please, stop the car!", "What was that? Pull over!", "I saw my whole life. Stop, please!"}))
  end

  -- ---------------------------------------------------------------- the car gives up
  local tank, tankAt = nil, -1e9
  vh.on("car_state", function(_, v) if type(v) == "table" then tank, tankAt = v, vh.ticks() end end)
  local function dead(car)                        -- "engine", "tank" or nil
    if n("VEHICLE::IS_VEHICLE_DRIVEABLE", car, false, false) == false then return "engine" end
    if vh.ticks() - tankAt < 15000 and tank.wheel == true and tank.fuels == true and (tonumber(tank.fuel) or 1) <= 0.002 then return "tank" end
  end

  local last, askedAt = 0, -1e9
  function W.tick(now, car, here)
    local r = driving()
    if not r or not on() then last = now return end
    local passed = math.min(1000, now - last)
    last = now
    if stop and now - stop > 600000 then stop = nil end      -- nobody said that it is over
    if stop or r.scare and r.scare.asked then r.due = r.due + passed end
    if not car then return end
    local speed = n("ENTITY::GET_ENTITY_SPEED", car) or 0
    if r.scare and not r.scare.asked then
      if speed < 1 then return talk(r) end
      if now > r.scare.till then calmed(r) less(r, 20) say("You just drive on? I will tell everybody about you.") end
    end
    if W.storm() == "on" and speed > 22 then less(r, 0.4) end      -- about 80 kph on wet roads
    if speed < 1 and now - askedAt > 5000 then askedAt = now vh.emit("car_ask", {}) end      -- how full is it
    local why = speed < 1 and dead(car) or nil
    if not why then r.stuck = nil return end
    if not r.stuck then r.stuck = now return end
    if now - r.stuck < STUCK then return end
    log("the car gives up (%s), they take another one", why)
    say(why == "tank" and "No petrol. In a taxi. I take another one." or "This car goes nowhere any more. I take another one.")
    H.part(H.share(), "Taxi: your passenger took another cab")
  end

  -- ---------------------------------------------------------------- the licence, and who rides along
  local toldWith = 0
  function W.told()
    local r = driving()
    local count = r and (r.second and 2 or 1) or 0
    if count == 0 and toldWith == 0 then return end
    toldWith = count
    vh.emit("with", {from = H.ID, kind = "fare", n = count, seats = count})
  end
  vh.on("with_ask", W.told)
  vh.every(10000, W.told)
  vh.every(2000, function()
    if stop or not on() or not H.shift() and not H.ride() or vh.has("mission") and vh.mission() then return end
    local may, why = J.may("car")
    if may then return end
    log("no licence any more (%s): the shift ends", why)
    H.stopShift()
    if H.ride() then
      if driving() then say("Then I pay for the way so far, and walk.") end
      H.part(driving() and H.share() or 0, "Taxi: the shift is over")
    end
    vh.call{name = "Taxi office", text = why .. ", they tell me. Park the car and give your passengers our number. Come back when you have your licence.", yes = "I understand", no = "It is a mistake", seconds = 20}
  end)
  vh.on("player_spawned", function() stop, storm = nil, nil done() end)
  vh.on_stop(function() done() if toldWith > 0 then vh.emit("with", {from = H.ID, kind = "fare", n = 0, seats = 0}) end end)
  return W
end
