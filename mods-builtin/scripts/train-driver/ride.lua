-- Train driver, the other seat: ride along as a passenger. You choose how many stations, buy a ticket (or not), and the train is the game's:
-- its speed is never touched while you ride. On the way somebody may speak to you, and somebody may want to see your ticket.
--   a stop    the train stands within 150 m of a real station that is not the one before
--   the seat  the first free one that is not the driver's; when the game knows none, any seat (-2). The log says which it was
--   talk      once between two stations at most, in text; what you answer changes nothing but the evening
-- In testing: which seats these trains have, and whether they stop at the places of stations.txt while the game drives, is for the test to tell.
return function(vh, R)                            -- R: S, n, train() the train you sit in, stations, short(name), say(text)
  local M, S, n = {}, R.S, R.n
  local BASE, EACH, FINE, NEAR = 3, 2, 80, 150
  local ride                                      -- {want, stops, ticket, from, since, talkAt, talked, panel, metres, last}
  local my = vh.store.get("rides", {})
  if type(my) ~= "table" then my = {} end
  my.count, my.stops, my.metres, my.fines = tonumber(my.count) or 0, tonumber(my.stops) or 0, tonumber(my.metres) or 0, tonumber(my.fines) or 0
  my.next = tonumber(my.next) or 1
  local function log(...) vh.log("train driver: " .. string.format(...)) end
  M.PEOPLE = {
    {who = "An old man with a fishing rod", text = "I ride to the end and back. It is cheaper than a boat, and the view is the same.", a = {"And the fish?", "\"They know me. We have an agreement.\""}, b = {"Just nod", "He nods as well. You understand each other."}},
    {who = "A woman with a paint box", text = "Would you hold still until the next station? Your chin is very good. The rest I can invent.", a = {"Hold still", "She shows you the sheet. The chin really is good."}, b = {"Better not", "\"Then I take the window. It never complains.\""}},
    {who = "A boy with a schoolbag", text = "If the train and a car start together, who wins? My brother says the car. My brother is stupid.", a = {"The train, in the end", "\"I knew it!\" He writes it down, with the date."}, b = {"The car", "He looks at you as if you were his brother."}},
    {who = "A tired nurse", text = "Wake me at the next stop, please. Or the one after. I am not picky today.", a = {"I will wake you", "At the next stop you touch her arm. \"Best sleep this week\", she says."}, b = {"I may forget", "\"Then we both see where this goes.\" She sleeps already."}},
    {who = "A man in a very good suit", text = "I own four cars. Do you know what none of them has? A window I may look out of.", a = {"Sell one", "\"Which one?\" He thinks about it for two stations."}, b = {"Enjoy the view", "He does. Nobody calls him the whole way."}},
    {who = "Somebody with a guitar case", text = "There is no guitar in it. It is sandwiches. Nobody asks for sandwiches when they see a guitar.", a = {"Ask for a sandwich", "You get one. Cheese. It was worth the risk."}, b = {"Keep the secret", "\"You are all right\", they say, and lock the case."}},
    {who = "An off-duty driver", text = "You hear that rattle? Third axle. I have reported it for six years. By now I would miss it.", a = {"Listen", "Now you hear it, too. You will hear it for ever."}, b = {"I hear nothing", "\"Lucky you.\""}},
    {who = "A woman with a cat in a basket", text = "He is going to the vet. He thinks we are going to the beach. Please say nothing.", a = {"Nice weather for the beach", "The cat closes its eyes, content. She mouths a thank you."}, b = {"Look out of the window", "The cat looks at you the whole time. It suspects something."}},
  }
  function M.on() return ride ~= nil end
  function M.ride() return ride end
  local function save() vh.store.set("rides", my) end
  local function drop() if ride and ride.panel then vh.note_close(ride.panel); ride.panel = nil end end
  function M.price(stops) return S.cost(BASE + EACH * stops) end
  local function pay(sum, what)
    local ok, why = vh.cash_take(sum)
    if ok then vh.emit("expense", {from = "train-driver", what = what, sum = sum, kind = "way"}) end
    return ok, why
  end
  function M.over(why)
    local r = ride
    if not r then return end
    drop()
    ride = nil
    vh.task_line("train")
    if why == "loaded" then return end           -- this ride belongs to another save: not counted, and nobody hears of it
    my.count, my.stops, my.metres = my.count + 1, my.stops + #r.stops, my.metres + math.floor(r.metres)
    save()
    log("ride over: %s, %d of %d stops, %.0f m, %d s", why, #r.stops, r.want, r.metres, (vh.ticks() - r.since) // 1000)
    if why == "there" then vh.note{kind = "info", title = "You have arrived", text = R.short(r.stops[#r.stops]) .. ". Mind the gap.", seconds = 10}
    elseif why ~= "off" then R.say("the ride is over") end
    if #r.stops > 0 then vh.emit("train_ride", {stops = #r.stops, to = r.stops[#r.stops], metres = math.floor(r.metres)}) end
  end
  function M.start(stops, ticket)
    if ride then return R.say("you are riding already") end
    local t = R.train()
    if not t then return R.say("get on a train first") end
    if vh.has("mission") and vh.mission() == true then return R.say("not during a mission") end
    if R.driving() then return R.say("end the run first") end
    if ticket then
      local ok, why = pay(M.price(stops), "a train ticket")
      if not ok then return R.say("no ticket: " .. tostring(why)) end
    end
    local me, seat = S.me(), nil
    for s = 0, 7 do if n("VEHICLE::IS_VEHICLE_SEAT_FREE", t, s) == true then seat = s break end end
    if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", t, -1) == me then n("PED::SET_PED_INTO_VEHICLE", me, t, seat or -2) end
    log("rides along, seat %s", tostring(seat))
    local here = R.nearest(S.pos(t), NEAR)
    ride = {want = stops, stops = {}, ticket = ticket == true, from = here, since = vh.ticks(), metres = 0, train = t, at = vh.ticks(), legAt = vh.ticks()}
    R.giveBack()
    R.say(string.format(ticket and "ticket for %d stations. Sit back" or "%d stations, without a ticket. Sit back", stops))
    return true
  end
  local function inspector()
    local r = ride
    r.checked = true
    if r.ticket then
      r.panel = vh.talk{name = "The inspector", text = "Tickets, please.", seconds = 20, options = {{id = "show", text = "Show the ticket"}}, on_answer = function() if ride == r then r.panel = nil; R.say("\"Thank you. Have a good trip.\"") end end}
      return
    end
    r.panel = vh.talk{name = "The inspector", text = "Tickets, please.", seconds = 25, options = {{id = "pay", text = "Pay the fine", right = "$" .. S.cost(FINE)}, {id = "lost", text = "I must have lost it"}}, on_answer = function(id)
      if ride ~= r then return end
      r.panel = nil
      if id ~= "pay" and math.random(100) <= 30 then r.ticket = true; return R.say("\"Again? Every day the same story. Next time, then.\"") end
      local sum = S.cost(FINE)
      if pay(sum, "a fine on the train") then
        my.fines, r.ticket = my.fines + 1, true
        save()
        return R.say(string.format("a fine of $%d", sum))
      end
      R.say("you cannot pay: out at the next station")
      r.want = #r.stops + 1
    end}
  end
  local function meet()
    local r = ride
    local p = M.PEOPLE[(my.next - 1) % #M.PEOPLE + 1]
    my.next = my.next % #M.PEOPLE + 1
    save()
    r.panel = vh.talk{name = p.who, text = p.text, seconds = 40, options = {{id = "a", text = p.a[1]}, {id = "b", text = p.b[1]}}, on_answer = function(id)
      if ride == r then r.panel = nil end
      local l = p[id]
      if l then vh.note{kind = "info", title = p.who, text = l[2], seconds = 10}; vh.emit("diary_line", {from = "train-driver", text = l[2]}) end
    end}
  end
  function M.tick(now)                            -- twice a second
    local r = ride
    if not r then return end
    local t = R.train()
    if not t then return M.over(#r.stops > 0 and "got off" or "off") end
    if vh.has("mission") and vh.mission() == true then return M.over("mission") end
    local v, p = n("ENTITY::GET_ENTITY_SPEED", t) or 0, S.pos(t)
    r.metres = r.metres + v * math.min(1, (now - r.at) / 1000)
    r.at = now
    local s, far = R.nearest(p)
    if v < 0.5 and s and far < NEAR and s ~= r.from then
      r.from, r.legAt, r.talked = s, now, nil
      r.stops[#r.stops + 1] = s.name
      log("ride: stop %d at %s, %.0f m from its place", #r.stops, s.name, far)
      if #r.stops >= r.want then return M.over("there") end
      R.announce(string.format("%s. Still %d to go", s.name, r.want - #r.stops))
    end
    if v > 3 and not r.panel and not r.talked and now - r.legAt > 25000 then
      r.talked = true
      if not r.checked and math.random(100) <= (r.ticket and 25 or 45) then inspector() elseif R.talk() then meet() end
    end
    vh.task_line("train", {left = "On the train", mid = s and R.short(s.name) or nil, right = string.format("%d of %d", #r.stops, r.want), progress = #r.stops / r.want})
  end
  function M.page(page)
    local stops = math.max(1, math.min(6, tonumber(my.want) or 2))
    page:section("Ride along (in testing)")
    page:status("Your ride", function() return ride and string.format("%d of %d", #ride.stops, ride.want) or "none" end)
    page:choice("Stations to ride", {"1", "2", "3", "4", "5", "6"}, stops, function(i) stops = i; my.want = i; save() end)
    page:action("Buy a ticket and ride", function() M.start(stops, true) end)
    page:help("Get on a train first. The game drives, you sit. $5 for one station, $2 for each further one. Now and then somebody talks to you.")
    page:action("Ride without a ticket", function() M.start(stops, false) end)
    page:help("It is free until somebody asks. A fine is $80.")
    page:action("End the ride", function() if ride then M.over("ended") else R.say("you are not riding") end end)
    page:status("Rides so far", function() return string.format("%d, %d stations", my.count, my.stops) end)
  end
  return M
end
