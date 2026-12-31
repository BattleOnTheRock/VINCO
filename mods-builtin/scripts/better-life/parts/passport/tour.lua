-- Stamp book, second file: a tour with guests. Up to three wait where you begin, get into your car, and are shown three or four sights of a trip
-- you know. R.start(trip), R.tick(now), R.stop(why); R.on is the tour that runs.
--   board   they walk to the car when it stands, and are put into it after 15 s, so that nobody is stuck at a door
--   way     speed and bumps for those who want it calm, a clock for whoever has a plane, a place to eat (Map markers) for the hungry
--   stop    the car stands near the sight: you tell them something, once a stop; a picture with whoever wants one
--   event   once a tour: a bag that was left behind, or a cousin's souvenir shop
--   end     each guest is content or not; stars, pay, a tip
return function(vh, S, J, W, H)                   -- H: log, say, done(stars, sum, tour), extra(sum, what) = money beside the pay, lost(tour) = every guest is gone
  local R = {}
  local function n(name, ...) return vh.native(name, ...) end
  local on
  local function metres(m) return vh.units() == "imperial" and (m < 300 and string.format("%d yd", math.floor(m * 1.0936)) or string.format("%.1f mi", m / 1609.344)) or m < 1000 and string.format("%d m", math.floor(m)) or string.format("%.1f km", m / 1000) end
  local food, foodAt = nil, -1e9
  vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == "passport" and type(v.list) == "table" then food, foodAt = v.list, vh.ticks() end end)
  local function guide(at, name) vh.emit("guide_to", {name = name, x = at.x, y = at.y, z = at.z, from = "passport"}) end
  local function drop(why, how)
    for _, g in ipairs(on and on.guests or {}) do if g.q then g.q.gone = nil; S.leave(g.q, why, how or "walk"); g.q = nil end end
  end
  function R.stop(why)
    if not on then return end
    if on.panel then vh.note_close(on.panel) end
    drop(why, why == "the game was loaded" and "stay" or "walk")
    vh.emit("guide_off", {from = "passport"})
    vh.task_line("tour")
    H.log("the tour stops: %s", why)
    on = nil
    R.on = nil
  end
  local function has(wish) for _, g in ipairs(on.guests) do if g.wish == wish and not g.lost then return g end end end
  local function leg()                            -- on to the next sight, or to the end
    on.at = on.at + 1
    local s = on.stops[on.at]
    on.told, on.phase = false, "way"
    guide(s, s.name)
  end
  function R.start(trip, sights, rank)            -- from a timer; -> true, or false and why
    if on then return false, "a tour is on its way" end
    local me = S.me()
    if not me then return false, "not now" end
    local here = S.pos(me)
    local r, deg = vh.road_near({x = here.x + math.random(-40, 40), y = here.y + math.random(-40, 40), z = here.z})
    if not r or S.far(r, here) > 150 then return false, "no road here. Begin in a street" end
    local list = {}
    for _, s in ipairs(sights) do list[#list + 1] = s end
    table.sort(list, function(a, b) return S.far(a, here) < S.far(b, here) end)
    local stops, last = {}, here                  -- the nearest first, then always the nearest to that one
    while #stops < math.min(rank >= 3 and 4 or 3, #sights) do
      local best
      for i, s in ipairs(list) do if not best or S.far(s, last) < S.far(list[best], last) then best = i end end
      last = table.remove(list, best)
      stops[#stops + 1] = last
    end
    local pool, guests = {}, {}
    for _, g in ipairs(W.GUESTS) do pool[#pool + 1] = g end
    for i = 1, math.min(rank >= 2 and 3 or 2, 3) do
      local g = table.remove(pool, math.random(#pool))
      guests[i] = {id = g.id, name = g.name, look = g.look, wish = g.wish, hint = g.hint, good = g.good, bad = g.bad, content = 0}
    end
    local way = S.far(here, stops[1])
    for i = 2, #stops do way = way + S.far(stops[i - 1], stops[i]) end
    on = {trip = trip, stops = stops, guests = guests, at = 0, phase = "meet", since = vh.ticks(), way = way, meet = {x = r.x, y = r.y, z = r.z, deg = deg}, nerve = 0, event = math.random(2), rank = rank, tries = 0}
    R.on = on
    on.seconds = math.floor(way * 1.35 / 14 + 60 * #stops + 150)      -- for whoever has a plane
    if has("food") then food = nil; vh.emit("place_find", {["for"] = "passport", kinds = {"food", "snack"}, from = 0, to = 6000, most = 60}) end
    H.log("tour %s: %d stops, %d guests, %.0f m", trip.id, #stops, #guests, way)
    return true
  end
  local function seats(car) local c = 0; for i = 0, 2 do if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, i) then c = c + 1 end end return c end
  local function meet(me, here, now)              -- they stand at the kerb, one after the other
    local wait = 0
    for i, g in ipairs(on.guests) do
      if not g.q and not g.lost and not g.none then
        if (g.tryAt or 0) > now then return end
        local r = on.meet
        local a, kerb = math.rad(r.deg or 0), S.beside(r, nil, r.deg, 5)      -- 1.6 m from one to the next, along the road
        local q, why = S.person{model = W.LOOKS[g.look], at = {x = kerb.x - math.sin(a) * i * 1.6, y = kerb.y + math.cos(a) * i * 1.6, z = kerb.z}, pose = i == 1 and "map" or "wait", name = g.name, far = 400, gone = function(_, x) if g.q == x then g.q = nil; g.lost = true end end}
        if q then g.q = q else
          g.tryAt, on.tries = now + 3000, on.tries + 1
          H.log("%s cannot come: %s", g.name, why)
          if on.tries >= 6 then g.none = true end
        end
        return
      end
      if g.q then wait = wait + 1 end
    end
    if wait == 0 then H.say("nobody has come. Try it in another street") return R.stop("no guests") end
    on.phase = "board"
    for i = #on.guests, 1, -1 do if on.guests[i].none then table.remove(on.guests, i) end end
    local hints = {}
    for _, g in ipairs(on.guests) do if g.q then hints[#hints + 1] = g end end
    on.hints = hints
    vh.note{kind = "info", title = on.trip.name, text = #hints .. (#hints == 1 and " guest waits." or " guests wait.") .. " Get a car with enough seats and stop beside them.", seconds = 12}
  end
  local function board(me, here, now)
    local car = S.car(me)
    local inside, all = 0, 0
    for _, g in ipairs(on.guests) do if g.q then all = all + 1; if car and S.car(g.q.ped) == car then inside = inside + 1 end end end
    if all == 0 then H.say("the guests are gone") return R.stop("nobody left") end
    if car and inside == all then
      on.car = car
      leg()
      for i, g in ipairs(on.hints) do vh.after(2000 + (i - 1) * 7000, function() if on and g.q then vh.note{kind = "info", title = g.name, text = g.hint, seconds = 7} end end) end
      return
    end
    local slow = car and (n("ENTITY::GET_ENTITY_SPEED", car) or 0) < 1.5
    local far = S.far(here, on.meet)
    if car and slow and far < 30 then
      if inside + seats(car) < all then on.small = true else
        on.small = nil
        for _, g in ipairs(on.guests) do
          if g.q and S.car(g.q.ped) ~= car then
            if not g.boardAt then
              for i = 0, 2 do
                local taken = false
                for _, o in ipairs(on.guests) do if o ~= g and o.seat == i and o.q then taken = true end end
                if not taken and n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, i) then g.seat = i break end
              end
              if g.seat then g.boardAt = now; S.still(g.q.ped); n("TASK::TASK_ENTER_VEHICLE", g.q.ped, car, 15000, g.seat, 1.5, 1) end
            elseif now - g.boardAt > 15000 then n("PED::SET_PED_INTO_VEHICLE", g.q.ped, car, g.seat); g.boardAt = now end
          end
        end
      end
    else for _, g in ipairs(on.guests) do g.boardAt, g.seat = nil, nil end end
    vh.task_line("tour", {left = on.small and "This car has not enough seats" or car and "Stop beside your guests" or "Get a car with enough seats", mid = inside .. " of " .. all, right = metres(far), warn = on.small})
  end
  local function words(kind)                      -- you say something at a stop
    on.told, on.panel = true, nil
    local g, h = has("truth"), has("story")
    if kind == "more" then if g then g.content = g.content - 1 end if h then h.content = h.content + 1 end
    else if g then g.content = g.content + 1 end if h then h.content = h.content - 0.5 end end
    on.words = (on.words or 0) + 1
  end
  local function event(s)                         -- once a tour, at the second stop
    on.event_ = true
    if on.event == 1 then
      local g = on.guests[1]
      on.panel = vh.decide{title = "A bag is missing", text = g.name .. " has left a bag at the last stop. It has the medicine in it, and a sandwich.", options = {{id = "back", text = "Drive back"}, {id = "send", text = "Have it sent by cab", right = "$" .. S.cost(35)}, {id = "no", text = "No time for that"}},
        on_answer = function(id)
          if not on then return end
          on.panel = nil
          if id == "back" then on.phase = "way"; on.fetch = on.stops[on.at - 1]; guide(on.fetch, on.fetch.name); H.say("back to " .. on.fetch.name)
          elseif id == "send" and vh.cash_take(S.cost(35)) then vh.emit("expense", {from = "passport", what = "a cab for a bag", sum = S.cost(35), kind = "way"}); on.kind = (on.kind or 0) + 1
          else
            if id == "send" then H.say("you cannot pay the cab. The bag stays where it is") end
            on.kind = (on.kind or 0) - 1
          end
        end}
    else
      on.panel = vh.decide{title = "Your cousin's shop", text = "Your cousin writes: \"Bring them past my souvenirs, and there are $80 for you. Do not tell them that we know each other.\"", options = {{id = "tell", text = "Bring them, and tell them"}, {id = "hide", text = "Bring them, and say nothing"}, {id = "no", text = "Leave it"}},
        on_answer = function(id)
          if not on then return end
          on.panel = nil
          if id == "tell" then on.shop = S.wage(40); on.kind = (on.kind or 0) + 0.5
          elseif id == "hide" then on.shop = S.wage(80); if has("truth") or math.random() < 0.4 then on.kind = (on.kind or 0) - 1.5; on.caught = true end end
        end}
    end
  end
  local function finish()
    local sum, lines = 0, {}
    for _, g in ipairs(on.guests) do
      if g.wish == "calm" then g.content = on.nerve < 0.5 and 1 or -1
      elseif g.wish == "time" then g.content = (vh.ticks() - on.since) / 1000 <= on.seconds and 1 or -1
      elseif g.wish == "photo" then g.content = on.photo and 1 or -1
      elseif g.wish == "food" then g.content = on.fed and 1 or on.noFood and 0 or -1 end
      if g.lost then g.content = -2 end
      sum = sum + (g.content > 0 and 1 or g.content < 0 and -1 or 0)
      lines[#lines + 1] = g.lost and g.name .. " has walked off." or g.content >= 0 and g.good or g.bad
    end
    local score = 3 + 2 * sum / #on.guests + (on.kind or 0)
    local stars = math.max(1, math.min(5, math.floor(score + 0.5)))
    local pay = (150 + 110 * #on.stops + 60 * #on.guests + math.min(350, on.way * 0.03)) * (0.6 + 0.1 * stars)
    local tour = on
    for i, l in ipairs(lines) do vh.after(i * 6000, function() vh.note{kind = "info", title = tour.trip.name, text = l, seconds = 7} end) end
    if on.caught then vh.after(26000, function() vh.note{kind = "info", title = tour.trip.name, text = "The souvenirs had your name on the back, says the letter. Your cousin sends greetings.", seconds = 9} end) end
    if on.shop then H.extra(on.shop, "souvenirs") end
    H.done(stars, pay, tour)
    R.stop("done")
  end
  local function way(me, here, now)
    local s = on.fetch or on.stops[on.at]
    local d = S.far(here, s)
    local car = S.car(me)
    local speed = car and n("ENTITY::GET_ENTITY_SPEED", car) or 0
    local left = 0
    for _, g in ipairs(on.guests) do if g.q then left = left + 1 end end
    if left == 0 then H.lost(on) return R.stop("nobody left") end      -- nobody pays for a tour without guests
    if car then
      if speed > 30 then on.nerve = on.nerve + 0.012 end
      if n("ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING", car) and now - (on.hitAt or -1e9) > 1500 then on.hitAt, on.nerve = now, on.nerve + 0.15 end
      if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then on.nerve = on.nerve + 0.01 end
    end
    if has("food") and not on.fed and car and speed < 1 and now - (on.foodLook or -1e9) > 2000 then
      on.foodLook = now
      if not food and now - on.since > 30000 then on.noFood = true end      -- nobody knows a place: nobody is to blame
      for _, f in ipairs(food or {}) do
        if type(f) == "table" and tonumber(f.x) and tonumber(f.y) and S.far(here, f) < 40 then
          on.fed = true
          vh.note{kind = "info", title = has("food").name, text = "Two of those, please. No, three. I share.", seconds = 7}
          break
        end
      end
    end
    if d < 60 and speed < 1 then
      if on.fetch then
        on.fetch, on.kind = nil, (on.kind or 0) + 1
        H.say("the bag is back, the sandwich as well")
        guide(on.stops[on.at], on.stops[on.at].name)
        return
      end
      on.phase = "stop"
      return
    end
    local clock = has("time") and on.seconds - (now - on.since) // 1000
    vh.task_line("tour", {left = s.name, mid = clock and (clock > 0 and string.format("plane in %d:%02d", clock // 60, clock % 60) or "the plane is gone") or on.nerve > 0.4 and has("calm") and "slower, please" or string.format("stop %d of %d", on.at, #on.stops),
      right = metres(d), warn = clock and clock < 60 or on.nerve > 0.4 and has("calm") ~= nil})
  end
  local function stop(me, here, now)
    local s = on.stops[on.at]
    vh.task_line("tour", {left = s.name, mid = "your turn", right = "stop " .. on.at .. " of " .. #on.stops})
    if on.panel then return end
    if not on.told then
      local options = {{id = "true", text = "Tell them what you know"}, {id = "more", text = "Tell them something better"}}
      if has("photo") and not on.photo then options[3] = {id = "photo", text = "Take a picture of everybody"} end
      options[#options + 1] = {id = "quiet", text = "Let them look"}
      on.panel = vh.decide{title = s.name, text = W.SAY[s.name] or "", options = options, on_answer = function(id)
        if not on then return end
        on.panel = nil
        if id == "photo" then on.photo = true; vh.note{kind = "info", title = has("photo") and has("photo").name or "Joy", text = "One more! And one with the sign! And now without the sign!", seconds = 7} return end
        words(id == "more" and "more" or "true")
        if id == "quiet" then on.words = on.words - 1 return end
        local list = id == "more" and W.MORE or W.TRUE
        if id then vh.note{kind = "info", title = "You", text = list[(on.at + #s.name) % #list + 1], seconds = 9} end
      end}
      if not on.panel then on.told = true end      -- no room for a question: it goes on without words
      return
    end
    if on.at == 2 and not on.event_ then return event(s) end
    if on.at >= #on.stops then return finish() end
    if on.phase == "stop" then leg() end
  end
  function R.tick(now)
    local me = S.me()
    if not on or not me then return end
    local here = S.pos(me);
    ({meet = meet, board = board, way = way, stop = stop})[on.phase](me, here, now)
  end
  return R
end
