-- What happens on the way, for Courier jobs. In testing: not yet seen in the game.
--   police    "stop_state" of Traffic stop: while the officer talks your time stands still. An arrest or a cell: the parcel stays with the police
--   a search  "search_ask": with hot goods in the car we answer "search_find", the parcel is gone, and the client writes. Pay for it, or the next
--             one who gives you hot goods keeps a third of your pay
--   licence   a car, van or motorcycle asks for one. A bicycle and your own feet do not. Gone on the way: the firm rings once, and the run is over
--   a road    "road_closed" near you: the police have closed it, and the client waits a minute longer, once for each parcel
--   a storm   "storm_state": half as much time again and a quarter more pay. Over: everything as before
--   W.may()   may you drive what you sit in: true, or false and why      W.tick(now, me)   twice a second with a parcel
--   W.time(), W.pay()         what the storm does to the time and the pay      W.hot(j)   a parcel of hot goods begins
-- H: ID, J, cfg(), job(), touring(), lost(text, left, why), drop(): the run is over without anybody's fault

return function(vh, S, H)
  local W = {}
  local J = H.J
  local BICYCLES = {bmx = true, crusher = true, cruiser = true, lombike = true, scorcher = true, tribike = true}
  local CLIENT = "A friend of the goods"
  local function log(...) vh.log("courier: " .. string.format(...)) end
  local function on() return H.cfg() ~= nil and H.cfg().way ~= false end
  local function busy() return H.job() ~= nil or H.touring() end

  -- ---------------------------------------------------------------- the licence
  local paper, paperAt = nil, -1e9
  vh.on("licence", function(_, v) if type(v) == "table" then paper, paperAt = v, vh.ticks() end end)
  function W.may()
    local me = S.me()
    local car = on() and me and S.car(me)
    if not car then return true end
    local name = string.lower(vh.model_name(vh.model_key(car) or 0) or "")
    if BICYCLES[name:match("%((.-)%)$") or name] then return true end
    if vh.ticks() - paperAt < 60000 and paper.allowed == true and paper.need then return true end      -- it knows what you sit in
    return J.may("car")
  end
  vh.every(2000, function()
    if not busy() or vh.has("mission") and vh.mission() or W.stopped() then return end
    local may, why = W.may()
    if may then return end
    log("no licence any more (%s): the run ends", why)
    H.drop()
    vh.call{name = "Quick Parcel", text = why .. ", they tell me. Somebody else takes the parcel. Come back when you have your licence, or come by bicycle.", yes = "I understand", no = "It is a mistake", seconds = 20}
  end)

  -- ---------------------------------------------------------------- the police
  local stop                                      -- since when the officer talks
  function W.stopped() return stop ~= nil end
  local function arrested()
    stop = nil
    if busy() then H.lost("Courier: the police have you, and the parcel, too", nil, "arrested") end
  end
  vh.on("stop_state", function(_, v)
    if type(v) ~= "table" or not on() then return end
    if v.state == "talk" then stop = stop or vh.ticks()
    elseif v.state == "over" or v.state == "none" then
      stop = nil
      if v.result == "arrest" then arrested() end
    end
  end)
  vh.on("own_arrest", function() if on() then arrested() end end)
  vh.on("custody", function(_, v) if type(v) == "table" and v.on == true and on() then arrested() end end)

  vh.on("road_closed", function(_, v)
    local j, me = H.job(), S.me()
    if type(v) ~= "table" or v.on ~= true or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) or not on() or not j or not j.due or j.closed or not me or S.far(S.pos(me), v.at) > 400 then return end
    j.closed, j.due = true, j.due + 60000
    vh.notify("Courier: the police have closed a road here. You have one minute more")
  end)

  -- ---------------------------------------------------------------- they look into the car
  local owed = vh.store.get("client", nil)        -- true: you did not pay for the last one
  local letters = 0
  local function grudge() owed = true vh.store.set("client", true) end
  vh.on("search_ask", function(_, v)
    local j = H.job()
    if type(v) ~= "table" or v.id == nil or not on() or not j or not j.kind.hot or j.from then return end
    vh.emit("search_find", {id = v.id, from = H.ID, what = "hot goods", grade = 2})
    log("the police found the hot goods")
    local sum = S.cost(math.floor(math.min(900, j.pay * 0.6)))
    vh.after(2500, function()
      if H.job() == j then H.lost("Courier: the police take the parcel out of your car") end
      letters = letters + 1
      grudge()                                    -- until it is paid: a letter without an answer is a no
      vh.emit("mail", {from = H.ID, id = string.format("goods:%d:%d:%d", S.day(), letters, sum), sender = CLIENT, subject = "My parcel", text = string.format("I hear that my parcel has a new home, at the police. It was worth something to me. $%d, and we never talk about it again.", sum),
        replies = {{id = "pay", text = "I pay for it, $" .. sum}, {id = "no", text = "The police have it. Ask them"}}})
    end)
  end)
  vh.on("mail_reply", function(_, v)
    if type(v) ~= "table" or v.from ~= H.ID or type(v.id) ~= "string" or not v.id:find("^goods:") then return end
    local sum = tonumber(v.id:match(":(%d+)$"))
    if v.reply == "pay" and not owed then return vh.notify("Courier: the two of you are even already") end
    if v.reply == "pay" and sum and vh.cash_take(sum) then
      owed = nil
      vh.store.delete("client")
      vh.emit("expense", {from = H.ID, what = "a parcel that was lost", sum = sum, kind = "dark", t = S.minute()})
      return vh.notify("Courier: paid. They never mention it again")
    end
    vh.notify(v.reply == "pay" and "Courier: not enough in your wallet. They will take it off your next hot parcel" or "Courier: they will take it off your next hot parcel")
  end)
  function W.hot(j)
    if not owed or not j.kind.hot then return end
    owed = nil
    vh.store.delete("client")
    j.pay = math.floor(j.pay * 0.67)
    vh.after(2500, function() if H.job() == j then vh.note{kind = "info", title = CLIENT, text = "A third of it stays with me, for the parcel the police have. Now we are even.", seconds = 9} end end)
  end

  -- ---------------------------------------------------------------- the storm
  local storm, stormAt = nil, -1e9
  function W.storm() return on() and vh.ticks() - stormAt < 3600000 and storm or nil end
  function W.time() return W.storm() == "on" and 1.5 or 1 end
  function W.pay() return W.storm() == "on" and 1.25 or 1 end
  vh.on("storm_state", function(_, v)
    if type(v) ~= "table" then return end
    local was, j = W.storm(), H.job()
    storm, stormAt = (v.state == "warning" or v.state == "on") and v.state or nil, vh.ticks()
    if W.storm() == "on" and was ~= "on" and j and not j.storm then      -- caught by it on the way
      j.storm = true
      j.due = j.due + math.max(30000, (j.due - vh.ticks()) // 2)
      j.pay = math.min(5000, math.floor(j.pay * 1.25))
      vh.note{kind = "info", title = "Quick Parcel", text = "Have you seen the sky? Take your time, everybody understands. A quarter more for you.", seconds = 9}
    end
  end)

  local last = 0
  function W.tick(now)
    local passed = math.min(1000, now - last)
    last = now
    if stop and now - stop > 600000 then stop = nil end      -- nobody said that it is over
    if stop then H.job().due = H.job().due + passed end
  end
  vh.on("player_spawned", function() stop, storm = nil, nil end)
  return W
end
