-- Friends, fourth file: what comes in between, and what you do for them. main.lua loads it after talks.lua.
--   in between     you go home or to bed ("going_home"), a cab leaves without them ("ride"), you are taken to hospital or locked up, the other one
--                  of the two is played, a storm begins ("storm_state"): a meeting ends with a word, and nobody was "left standing"
--   stood up       you slept while they waited: that is your fault, and they tell you when you talk the next time (f.waited, talks.lua)
--   for them       a cab home ("ride_for"), a warm meal ("cooked"), a job you lost although they had vouched for you ("vouch_broken")
-- C: what main.lua hands over; W: who.lua; K: talks.lua.
return function(vh, S, C, W, K)
  local B = {}
  local say = C.say
  local function log(...) vh.log("friends: " .. string.format(...)) end
  local function on(k) return C.cfg()[k] ~= false end
  local function named(name) for _, f in ipairs(C.friends()) do if f.name == name then return f end end end

  -- ---------------------------------------------------------------- the end of a meeting that is nobody's fault
  local function together(m) return m.met and vh.ticks() - (m.since or 0) >= 60000 end      -- long enough to count as a meeting
  local function goodbye(m, text, memory, by)
    local f = m.f
    if together(m) then
      f.day, f.times = C.day(), (f.times or 0) + 1
      W.remember(f, memory)
      by = (by or 0) + 2
    end
    log("%s goes, nobody's fault: %s", f.name, memory)
    C.part(f.name .. ": \"" .. text .. "\"")
    if (by or 0) ~= 0 then C.grow(f, by) else C.save() end
  end
  local function excused(why, text)               -- they hear why you are not there
    local m = C.meet()
    if not m or not on("between") then return end
    log("%s knows why: %s", m.f.name, why)
    C.part(m.f.name .. ": \"" .. text .. "\"")
  end

  -- ---------------------------------------------------------------- you go home, or to bed
  vh.on("going_home", function(_, v)
    local m = C.meet()
    if type(v) ~= "table" or not m or not m.met or not on("between") then return end
    if m.errand then return goodbye(m, "You go home? Then I take the bus", "you went home before we were there") end
    goodbye(m, v.how == "sleep" and "You can hardly keep your eyes open. Sleep well" or "Get home safe. Same again soon?", "we said good night at your door")
  end)
  vh.on("slept", function(_, v)                    -- whoever waited for you all that time did it for nothing
    local m = C.meet()
    if type(v) ~= "table" or v.place == "hospital" or (tonumber(v.hours) or 0) < 2 or not m or m.met or not on("between") then return end
    C.stood(m)
  end)

  -- ---------------------------------------------------------------- a cab, an ambulance, a cell, the other one of the two
  local cab, cabAt = false, -1e9
  vh.on("ride", function(_, v)
    if type(v) ~= "table" then return end
    if v.state == "riding" then cab = true elseif v.state == "done" or v.state == "off" then if cab then cabAt = vh.ticks() end cab = false end
  end)
  function B.left(m)                              -- they are far away: true when a cab is the reason
    if not on("between") or not (cab or vh.ticks() - cabAt < 60000) then return false end
    goodbye(m, "The cab was quicker than I was. I take the next one home", "your cab left without me")
    return true
  end
  vh.on("hospital_state", function(_, v)
    if type(v) == "table" and v.who == "player" and (v.state == "driving" or v.state == "dark" or v.state == "arrived") then excused("hospital", "They told me where you are. Get well, I'll call") end
  end)
  vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then excused("custody", "They told me. Keep your head up") end end)
  local last                                      -- "jason" or "lucia"
  local function one() local w = S.who() return (w == "jason" or w == "lucia") and w or nil end      -- stage.lua knows who is played; somebody else is nobody here
  function B.step()                               -- once a second
    local now = S.me() and one()
    if now and last and now ~= last then excused("somebody else is played", "I was told you can't make it. Another time") end
    last = now or last
  end

  -- ---------------------------------------------------------------- a storm
  local storm                                     -- {at, with}; over with "over", when Storm season is switched off, and an hour after its last word at the latest
  local later                                     -- the one whose meeting was put off
  function B.storm()
    if storm and (vh.ticks() - storm.at > 3600000 or storm.with and not vh.better.running("storm")) then storm = nil end
    return storm ~= nil and on("storm")
  end
  function B.later() local f = later; later = nil; return f and C.index(f) and f or nil end      -- who calls first when it is over
  vh.on("storm_state", function(_, v)
    if type(v) ~= "table" then return end
    if v.state ~= "on" then
      storm = nil
      if v.state == "over" and later then C.soon() end
      return
    end
    storm = {at = vh.ticks(), with = vh.better ~= nil and vh.better.running("storm")}
    local m = C.meet()
    if not m or not B.storm() then return end
    if m.met then return goodbye(m, "It is starting. I'm getting home, and so should you", "the storm sent us home") end
    later = m.f
    log("%s: put off by the storm", m.f.name)
    C.part(m.f.name .. ": \"Not in this weather. I'll call you when it is over\"")
  end)

  -- ---------------------------------------------------------------- what you do for them
  vh.on("ride_for", function(_, v)
    local f = type(v) == "table" and named(v.name)
    if not f or f.rode == S.day() or not on("deeds") then return end
    f.rode, f.day = S.day(), C.day()
    W.remember(f, "you paid for my cab")
    C.grow(f, 3)
  end)
  vh.on("cooked", function(_, v)                  -- whoever is beside you eats, too
    local m, me = C.meet(), S.me()
    if type(v) ~= "table" or not on("deeds") or not m or not m.met or m.ate or not me or not S.alive(m.ped) or S.far(S.pos(m.ped), S.pos(me)) > 15 then return end
    m.ate = true
    local what = type(v.what) == "string" and v.what ~= "" and v.what:sub(1, 40):lower() or "something warm"
    W.remember(m.f, "you cooked for me: " .. what)
    if S.canPose("eat") and not S.car(m.ped) then m.posing = vh.ticks() + 12000 m.task = m.posing S.pose(m.ped, "eat") end
    say(m.f.name .. ": \"You made that yourself? I'm coming more often\"")
    C.grow(m.f, 3)
  end)

  -- ---------------------------------------------------------------- they gave their word for a job, and you lost it
  local angry                                     -- {f, till}: rings as soon as it fits
  vh.on("vouch_broken", function(_, v)
    local f = type(v) == "table" and v.from == "friends" and named(v.name)
    if not f or not on("deeds") then return end
    f.vouched, f.burnt = nil, S.day() + 14
    W.remember(f, "I put in a word for you, and you lost the job")
    log("%s vouched for a job you lost", f.name)
    angry = {f = f, till = vh.ticks() + 1200000}
    C.grow(f, -12)
  end)
  function B.look()                               -- once a minute
    local a = angry
    if not a then return end
    if vh.ticks() > a.till or not C.index(a.f) then angry = nil return end
    if C.meet() or C.calling() or S.hour() < 9 or not S.mayCall() then return end
    angry = nil
    S.called()
    local f = a.f
    vh.call{name = f.name, text = "I put in a word for you, and now you have lost that job. They asked me about it.", yes = "I'm sorry", no = "Not now", seconds = 25, on_answer = function(id)
      if id ~= "yes" or not C.index(f) then return end
      say(f.name .. ": \"All right. But don't ask me again too soon\"")
      C.grow(f, 4)
    end}
  end
  vh.on("player_spawned", function()               -- a load, a death, or the other one of the two: the menu tells the last with this very word,
    local now = S.me() and one()                   -- so it is looked at here. (It used to forget who was played, and step() never saw the change)
    if now and last and now ~= last then excused("somebody else is played", "I was told you can't make it. Another time") end
    last, cab, cabAt = now or last, false, -1e9
  end)
  return B
end
