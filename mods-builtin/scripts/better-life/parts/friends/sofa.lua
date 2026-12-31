-- Friends, fifth file: the bank has taken your last home ("home_lost" of Home and sleep). main.lua loads it after between.lua.
--   the offer      your best friend, 50 of 100 at least, rings: their sofa for three nights. It stands at a road near you, as every place of theirs
--   the nights     Home and sleep hears "sofa" {on, name, x, y, z, till} every ten seconds: you can sleep there, and "Go home" leads there
--   after that     they ask gently, once. "A little longer" costs 2 a night, only for nights you sleep there; after a week it is over
--   the end        a home of your own ("homes"), you give the sofa back, or nobody slept there for three days
-- C: what main.lua hands over; W: who.lua. Kept in the store as "sofa".
return function(vh, S, C, W)
  local F = {}
  local say = C.say
  local FREE, MOST = 3, 7                         -- nights without a word, and nights at all
  local my = vh.store.get("sofa", {})             -- {name, day, last = the last day you slept there, asked, longer, x, y, z}
  if type(my) ~= "table" then my = {} end
  local offer                                     -- {till}: somebody wants to ring
  local function log(...) vh.log("friends: " .. string.format(...)) end
  local function on() return C.cfg().sofa ~= false end
  local function host() for _, f in ipairs(C.friends()) do if f.name == my.name then return f end end end
  local function keep() vh.store.set("sofa", my) end
  local function tell()
    if my.name then vh.emit("sofa", {from = "friends", on = true, name = my.name, x = my.x, y = my.y, z = my.z, till = my.day + FREE})
    else vh.emit("sofa", {from = "friends", on = false}) end
  end
  function F.over(why, text)
    if not my.name then return end
    log("the sofa of %s is free again: %s", my.name, why)
    if text then say(my.name .. ": \"" .. text .. "\"") end
    vh.emit("guide_off", {from = "friends-sofa"})
    my = {}
    keep()
    tell()
    C.build()
  end
  function F.lead()
    if my.name then vh.emit("guide_to", {name = my.name .. "'s sofa", x = my.x, y = my.y, z = my.z, from = "friends-sofa"}) end
  end
  local function best()
    local b
    for _, f in ipairs(C.friends()) do if f.v >= 50 and not C.sore(f) and (not b or f.v > b.v) then b = f end end
    return b
  end
  vh.on("home_lost", function(_, v)
    if type(v) == "table" and v.last == true and on() and not my.name and best() then offer = {till = vh.ticks() + 1500000} end
  end)
  vh.on("homes", function(_, v)
    if type(v) ~= "table" or (tonumber(v.count) or 0) < 1 then return end
    offer = nil
    if not my.name then return end
    local f = host()
    F.over("a home of your own", "Your own door again. I'm glad for you")
    if f then C.grow(f, 2) end
  end)
  vh.on("slept", function(_, v)
    local f = my.name and type(v) == "table" and v.place == "sofa" and (tonumber(v.hours) or 0) >= 3 and host()
    if not f or my.last == S.day() then return end
    if not my.last then W.remember(f, "you slept on my sofa") end
    my.last, f.day = S.day(), C.day()             -- who lives together sees each other: nothing fades
    if S.day() - my.day > FREE then C.grow(f, -2) end      -- by now it is a favour every night
    keep()
  end)
  local function move(f)                          -- you said yes
    local me = S.me()
    local spot = me and (W.road(S.pos(me), 350) or W.road(S.pos(me), 250))
    if not spot then return say("no road to it from here") end
    f.day = C.day()
    my = {name = f.name, day = S.day(), x = spot.x, y = spot.y, z = spot.z}
    keep()
    log("the sofa of %s, from day %d on", f.name, my.day)
    say(f.name .. ": \"The key is under the flowerpot. Three nights, and then we see\"")
    tell()
    C.build()
    F.lead()
  end
  local function ring(f, text, yes, no, fn, missed)
    S.called()
    vh.call{name = f.name, text = text, yes = yes, no = no, seconds = 25, on_answer = function(id) if id and C.index(f) then fn(id == "yes") elseif not id and missed then missed() end end}
  end
  function F.look()                               -- once a minute
    if offer and (vh.ticks() > offer.till or not on()) then offer = nil end
    if my.name then
      local days, f = S.day() - my.day, host()
      if not f or days < 0 then return F.over("no host, or an older save") end
      if not on() then return F.over("switched off") end
      if days > MOST then return F.over("a week", "I need my sofa back. No hard feelings") end
      if days > FREE and S.day() - (my.last or my.day) >= 3 then return F.over("nobody slept there") end
    end
    if not (offer or my.name) or C.meet() or C.calling() or C.storm() or S.hour() < 9 or not S.mayCall() then return end
    if offer and not my.name then
      local f, was = best(), offer
      offer = nil
      if not f then return end
      return ring(f, "I heard about your home. Take my sofa for a few nights, until you have something.", "That helps a lot", "I'll manage", function(yes) if yes then move(f) else say(f.name .. ": \"All right. Take care of yourself\"") end end,
        function() if not was.again and not my.name then offer = {till = was.till, again = true} end end)      -- you did not hear it: they try once more
    end
    if my.name and not my.asked and S.day() - my.day >= FREE then
      my.asked = true
      keep()
      local f = host()
      ring(f, "I like having you here. But have you found something of your own?", "I'm out today", "A little longer", function(yes)
        if yes then F.over("you moved out", "You know where the key is") else say(f.name .. ": \"All right. A few more days\"") end
      end)
    end
  end
  function F.step() if my.name then tell() end end      -- every ten seconds
  function F.host() return my.name end
  vh.on("places_ask", function() if my.name then vh.emit("places", {from = "Friends", list = {{name = my.name .. "'s sofa", x = my.x, y = my.y, z = my.z}}}) end end)
  return F
end
