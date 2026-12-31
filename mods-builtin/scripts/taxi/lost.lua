-- Something left on the back seat, for Taxi fares. In testing: not yet seen in the game.
--   now and then     after an ordinary fare, once in three game days at most, something lies on the back seat. You see it when they are gone
--   the next day     they ring, once: will you bring it? They wait where you set them down, and look the same
--   there            give it back and take what they offer, or ask what it is worth to them: more money, and they tell others about it
--   no, or too late  the lost property office gets it. Nobody is angry; until the end of the day after the call
-- Kept: "lost" = {thing (number), x, y, z, name, look, day, state = "seat" | "bring", till (day)}, "lost_day" = the day of the last one.
-- H: ID, J, cfg(), ride(), rate(stars)

return function(vh, S, H)
  local L = {}
  local J = H.J
  local function log(...) vh.log("taxi: " .. string.format(...)) end
  local THINGS = {
    {"a violin case", "I play tonight at eight. Without it I only stand there."}, {"a blue school bag", "It is my daughter's. She has not stopped crying since."},
    {"an envelope with photographs", "They are of my mother. There are no others."}, {"a stuffed rabbit with one ear", "I know how it sounds. But nobody sleeps at our place without him."},
    {"a folder full of sheet music", "Two years of work, and I left it in a taxi. You may laugh."}, {"a small box with a ring in it", "I wanted to ask her yesterday. It is a sign, or I am only stupid."},
    {"a lunch box with a name on it", "It is not about the sandwich. The box was my grandfather's."}, {"a single red shoe", "I walked home with the other one. Please do not ask."},
  }
  L.THINGS = THINGS
  local got = vh.store.get("lost", nil)
  if type(got) ~= "table" or not THINGS[tonumber(got.thing) or 0] or not tonumber(got.x) or not tonumber(got.y) or not tonumber(got.day) then got = nil end
  local q, coming, talking, askedNear                -- whoever waits there
  local function on() return H.cfg() ~= nil and H.cfg().lost ~= false end
  local function save() if got then vh.store.set("lost", got) else vh.store.delete("lost") end end
  local function forget(why)
    if not got then return end
    log("the thing on the seat: %s", why)
    if got.state == "bring" then vh.emit("guide_off", {from = H.ID .. " lost"}) end
    got, askedNear = nil, nil
    save()
    if q then local w = q q = nil S.leave(w, why) end
  end
  function L.has() return got end

  function L.after(ride, ped)                        -- a fare was paid; before they are let go
    if got or not on() or ride.regular or ride.second or ride.mood.hot or ride.mood.runs or not ride.goal then return end
    local day = S.day()
    local last = tonumber(vh.store.get("lost_day", nil))
    if last and day - last >= 0 and day - last < 3 or math.random(100) > 20 then return end
    got = {thing = math.random(#THINGS), x = ride.goal.x, y = ride.goal.y, z = tonumber(ride.goal.z) or 0.0, name = tostring(ride.place[1]):sub(1, 60), look = S.keep(ped), day = day, state = "seat"}
    vh.store.set("lost_day", day)
    save()
    log("%s stays on the seat", THINGS[got.thing][1])
    vh.after(20000, function() if got and got.state == "seat" and got.day == day and S.free() then vh.note{kind = "info", title = "On the back seat", text = "There is something: " .. THINGS[got.thing][1] .. ". The last one must have left it.", seconds = 9} end end)
  end

  local function call()
    local t = THINGS[got.thing]
    local mine = got
    S.called()
    vh.call{name = "Yesterday's passenger", text = "Is that the taxi from yesterday? I think I left something in your car, " .. t[1] .. ". " .. t[2] .. " Could you bring it to me?", yes = "I am on my way", no = "Ask the lost property office", seconds = 25, on_answer = function(a)
      if got ~= mine then return end
      if a ~= "yes" then return forget(a == "no" and "the lost property office has it" or "nobody answered") end
      got.state, got.till = "bring", S.day() + 1
      save()
      vh.emit("guide_to", {name = "Your passenger", x = got.x, y = got.y, z = got.z, from = H.ID .. " lost"})
      vh.notify("Taxi: they wait at " .. got.name .. ", until tomorrow evening")
    end}
  end
  local function thanks(sum, rate, text)
    local ok, why, real = J.book("something you brought back", sum)
    H.rate(rate)
    vh.notify("Taxi: \"" .. text .. "\"" .. (ok and " - $" .. real or " - not paid yet: " .. tostring(why)))
    forget("given back")
    if rate == 5 then S.deed("lost_property", {points = 1, seen = "witness", who = "a passenger"}) end
  end
  local function give(ped)                           -- they stand in front of you, or nobody could come: then a voice at the door
    if talking or not got then return end
    talking = true
    local mine = got
    local id = vh.talk{ped = ped, name = "Your passenger", text = "You really came. I had not believed it. What do I owe you?", seconds = 40, options = {
      {id = "gladly", text = "Whatever you like. I am glad it is back with you"}, {id = "price", text = "What is it worth to you?"}, {id = "nothing", text = "Nothing. It was on my way"}}, on_answer = function(a)
      talking = nil
      if got ~= mine or not a then return end
      if a == "gladly" then thanks(60, 5, "Take this, please. I tell everybody about you.")
      elseif a == "price" then thanks(150, 2, "Oh. I see. Here, that is all I have with me.")
      else
        H.rate(5)
        S.deed("lost_property", {points = 2, seen = "witness", who = "a passenger"})
        vh.notify("Taxi: \"There are still people like you. I will not forget the number of your car.\"")
        vh.store.set("lost_friend", S.day())
        forget("given back for nothing")
      end
    end}
    if not id then talking = nil end
  end
  local toldOn
  function L.board()                                 -- somebody gets in: once a day in that week they have heard of you
    if not L.friend() or toldOn == S.day() then return end
    toldOn = S.day()
    vh.note{kind = "info", title = "Passenger", text = "Somebody told me to look for this car. The one that brings things back.", seconds = 9}
  end
  function L.friend()                                -- somebody you brought it back to for nothing sends you people, for a week: a shorter wait
    local day = tonumber(vh.store.get("lost_friend", nil))
    return day ~= nil and on() and S.day() - day >= 0 and S.day() - day < 7
  end
  vh.every(1000, function()
    if not got then return end
    local day, hour = S.day(), S.hour()
    if not on() then return forget("switched off") end
    if day < got.day or day - got.day > 4 or got.state == "bring" and day > (tonumber(got.till) or 0) then
      if got.state == "bring" then vh.notify("Taxi: it was too late. The lost property office has it now") end
      return forget("too late")
    end
    if got.state == "seat" then
      if day > got.day and hour >= 9 and hour < 20 and not H.ride() and S.mayCall(5) then call() end
      return
    end
    local me = S.me()
    if not me or not S.free() then return end
    local here = S.pos(me)
    local d = math.sqrt((here.x - got.x) ^ 2 + (here.y - got.y) ^ 2)
    if d > 110 then return end
    if d > 40 then askedNear = nil end
    if not q and not coming and not askedNear and d > 12 then
      coming = true
      vh.after(0, function()
        coming = nil
        if not got or q then return end
        local at, road, r = J.kerb({x = got.x, y = got.y, z = here.z}, 5)
        if S.seen(at) and d < 45 then return end
        local why
        q, why = S.person{model = got.look, at = at, heading = r, pose = "wait", name = "Your passenger", text = "Give it back", radius = 3, far = 160, on_use = function(w) give(w.ped) end, gone = function() q = nil end}
        log("they wait at %s: %s%s", got.name, q and "there" or tostring(why), road and "" or ", no road known")
      end)
    elseif d < 12 and not q and not talking and not askedNear and not coming and S.car(me) == nil then
      askedNear = true                               -- nobody can stand here: once, without them
      give(nil)
    end
  end)
  vh.on("player_spawned", function() q, coming, talking, askedNear = nil, nil, nil, nil end)
  vh.on_stop(function() if got and got.state == "bring" then vh.emit("guide_off", {from = H.ID .. " lost"}) end end)
  return L
end
