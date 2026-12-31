-- Police duty, a shift with a beginning and an end (in testing):
--   at the desk    a word on what goes on round here, and it is true: more of the day's calls are of that kind. And one person to look for
--                  today, from the list of known.lua, or somebody new on it
--   on the way     now and then the radio has two calls at once. You take one, another unit the other, and you hear how that went. They have
--                  further to go: something grave left to them goes wrong more often
--   near the end   one last call, three minutes before the time is up
--   at the desk    what became of the people of today. The court's word on a report comes a day later (duty.lua, "verdicts")
-- Only while a shift runs. Without the rooms of the station the officer at the desk speaks outside, or by radio.
-- Tested outside the game only: nobody has worked such a shift in the game yet.
return function(vh, H, S, U)                      -- H: main.lua's table
  local cfg = H.cfg
  local A = {}
  local day                                       -- {word, today, told, two, others}: the shift that runs
  local LAST, TWICE = 12 * 60000, 30              -- ms after which the last call may come; how many of the calls are two, in percent
  local function log(text, ...) vh.log("police-duty: arc: " .. string.format(text, ...)) end
  A.WORDS = {
    {what = "bag", text = "The cafés round here lose a bag a day. Keep an eye on the tables."}, {what = "window", text = "Somebody goes round breaking car windows. Four since yesterday."},
    {what = "blow", text = "It is loud round here at the moment. People hit first and talk later."}, {what = "pockets", text = "Pockets are being emptied round here. Watch the places where people wait."},
    {what = "threat", text = "Two shops have seen a knife this week. Be careful, and speak first."},
  }
  local GRAVE = {threat = true, kiosk = true, blow = true}
  function A.on() return day ~= nil end
  -- From the desk, or when the shift begins outside. s: the station
  function A.begin(s)
    if not cfg.arc then return end
    if day and day.told and U.shift() == nil then day = nil end
    local d = {at = vh.ticks(), word = A.WORDS[math.random(#A.WORDS)], told = {}, two = 0}
    day = d
    if not cfg.known then return d end
    local e
    for _, x in ipairs(H.known.list) do if x.state ~= "caught" then e = x end end
    if not e and s then
      local a = math.random() * 2 * math.pi
      local at = vh.road_near({x = s.x + math.cos(a) * 260, y = s.y + math.sin(a) * 260, z = s.z}, 200)
      local look = H.scene.LOOKS[math.random(#H.scene.LOOKS)]
      if at then e = H.known.add{what = H.scene.WHAT[math.random(4)].text, look = look.model, nature = ({"runs", "hides", "afraid", "gives"})[math.random(4)], at = at, state = "warrant"} end
    end
    if e then e.today, e.tip = S.day(), true; d.today = e; H.known.save() end
    return d
  end
  -- The shift itself begins. true: nobody has said the word yet, so it is said outside
  function A.started(s)
    if day then day.begun = true return false end
    if not A.begin(s) then return false end
    day.begun = true
    return true
  end
  function A.word()                               -- what the desk says: one or two texts
    local d = day
    if not d then return {} end
    local out, e = {d.word.text}, d.today
    if e then
      local l = H.scene.look(e.look)
      out[2] = string.format("And one for today: %s, %s, %s. Seen last near %s.", e.name, H.scene.person(l), l.clothes, e.area)
    end
    return out
  end
  function A.what() return day and math.random(100) <= 45 and day.word.what or nil end      -- of what kind the next call is

  -- ---------------------------------------------------------------- two calls at once
  local function other(w)                         -- the other unit, and how it went
    local d = day
    local good = math.random(100) <= (GRAVE[w.id] and 45 or 80)
    vh.after(60000 + math.random(0, 50) * 1000, function()
      if day ~= d then return end
      vh.notify(good and "Dispatch: the other unit has them. All quiet over there" or GRAVE[w.id] and "Dispatch: the other unit came too late. Somebody is hurt over there" or "Dispatch: the other unit found nobody any more")
      if not good and GRAVE[w.id] then U.standing(-2) end
      A.told({what = w}, good and "other" or "late")
    end)
  end
  -- fn(what): the call you take. false: there is only one this time
  function A.two(fn)
    if not day or not cfg.scene or math.random(100) > TWICE then return false end
    local list = H.scene.WHAT
    local a = math.random(#list)
    local b = (a + math.random(#list - 1) - 1) % #list + 1
    a, b = list[a], list[b]
    local d = day
    d.ask = vh.call{name = "Dispatcher", text = string.format("Two calls at once. First: %s. Second: %s. Another unit takes the other one, but it is further away.", a.text, b.text), yes = "I take the first", no = "I take the second", seconds = 20, on_answer = function(id)
      d.ask = nil
      if day ~= d then return end
      if not id then log("two calls, no answer") return vh.notify("Dispatch: other units take both") end
      local mine, theirs = id == "yes" and a or b, id == "yes" and b or a
      d.two = d.two + 1
      other(theirs)
      fn(mine.id)
    end}
    return d.ask ~= nil
  end

  -- ---------------------------------------------------------------- what became of them
  local HOW = {
    arrest = "sits in a cell", innocent = "is free again. A complaint lies here", ["let go, and rightly"] = "called to say thank you", ["let go"] = "did it again an hour later", dead = "is dead", away = "got away",
    broke = "is out there, with a warrant", other = "the other unit has them", late = "the other unit came too late", off = "you have some days off for it", noted = "it is noted",
  }
  function A.told(c, how)
    local d = day
    if not d or not HOW[how] then return end
    d.told[#d.told + 1] = {text = c.name or c.what.text, how = how}
  end
  function A.sum(said)                            -- the texts at the end, two people in each, the last six at most; said: the desk says them now, and nobody a second time
    local d, out = day, {}
    if not d or d.said then return out end
    d.said = said
    local e = d.today
    if e and e.state ~= "caught" then d.told[#d.told + 1] = {text = e.name, how = "away"} end
    for i = math.max(1, #d.told - 5), #d.told do
      local t = d.told[i]
      local line = vh.translate(t.text) .. ": " .. vh.translate(HOW[t.how]) .. "."
      if #out > 0 and out.half then out[#out], out.half = out[#out] .. " " .. line, nil else out[#out + 1], out.half = line, true end
    end
    if #out == 0 then out[1] = "A quiet day. That is not the worst thing to say about one." end
    return out
  end
  function A.over()
    local d = day
    if not d then return end
    day = nil
    if d.ask then vh.note_close(d.ask) end
    if d.panel then vh.note_close(d.panel) end
  end
  function A.say(list, i)                         -- without the rooms: one after the other, and no answer is needed
    i = i or 1
    if not list[i] then return end
    local p
    p = vh.talk{name = "Desk officer", text = list[i], seconds = 15, options = {{id = "ok", text = list[i + 1] and "Go on" or "All right"}}, on_answer = function(id)
      if day then day.panel = nil end
      if id then A.say(list, i + 1) end
    end}
    if day then day.panel = p end
  end
  function A.tick(now)                            -- once a second
    local x = U.shift()
    if not day then return end
    if not x then if day.begun or now - day.at > 120000 then A.over() end return end
    if not x.last and now - x.since > LAST and U.free() and not x.told then
      x.last = true
      vh.notify("Dispatch: one more before you go in")
      H.radio()
    end
  end
  return A
end
