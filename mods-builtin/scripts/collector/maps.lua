-- Collector, treasure maps: an old map with three riddles, one after the other, and a find in the ground at the last place. maps.txt holds
-- them; the places are real ones of the map, the riddles our own. No arrow leads there: a hint is free, the answer costs half of the money.
-- Digging: from 60 m on the line at the top says cold, warm or hot. The hot spot grows with the time, so that a house or water on it is no end.
-- A find is a decision: give it back, to the museum, or sell it. Each map once; a new one two game days after the last.
return function(vh, S, H)                         -- H: log(...), build()
  local M = {}
  local MAPS = {}
  for line in (vh.read_file("maps.txt") or ""):gmatch("[^\r\n]+") do
    local id, title = line:match("^map|(%a+)|(.+)$")
    if id then MAPS[#MAPS + 1] = {id = id, title = title, steps = {}} end
    local x, y, z, name, riddle, hint = line:match("^step|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|([^|]+)|([^|]+)|([^|]+)$")
    local m = MAPS[#MAPS]
    if x and m then m.steps[#m.steps + 1] = {x = x + 0.0, y = y + 0.0, z = z + 0.0, name = name, riddle = riddle, hint = hint} end
    local key, what, text = line:match("^find|(%a+)|([^|]+)|(.+)$")
    if key and m then m.find = {key = key, name = what, text = text} end
  end
  M.MAPS = MAPS
  -- back: whom it belongs to, and what comes of it; sell: dollars
  local ENDS = {
    letters = {back = "Give the letters to her", backText = "She reads one, folds it, and says: \"He never could spell.\" Then she has to sit down.", sell = 180, museum = "Love letters from 1961 hang in the town museum. Two people have recognised each other"},
    watch = {back = "Look for Ruth's family", backText = "The granddaughter winds it up. It runs. For a moment nobody says anything.", sell = 420, museum = "The watch of a missing captain has been found in the keys"},
    painting = {back = "Give it to the painter's son", backText = "\"He always said that he had lost it\", says the son. \"He never lost anything.\"", sell = 900, museum = "A lost painting of the swamp is back. An unknown person handed it in"},
    coins = {back = "Buy the band a drink", backText = "Four old men play all three verses. The fourth one cries a little and says it is the smoke.", sell = 350, museum = "The money of a forgotten singer lies in a glass case now, beside his record"},
    class = {back = "Send the letters off", backText = "Weeks later somebody writes to you: they have met. Nobody recognised Dwight.", sell = 120, museum = "Thirty letters of a school class have turned up. Eleven writers have already come forward"},
  }
  M.ENDS = ENDS
  local COST, WAIT, NEAR, DIG = 40, 2, 45, 60
  local my, panel, prompt, still, since
  local askAt = 0                                 -- the question about a find: not before. Closed without an answer it came again every second
  local line                                      -- the line at the top as it was told last
  function M.fetch()
    my = vh.store.get("maps", nil)
    if type(my) ~= "table" then my = {} end
    if type(my.done) ~= "table" then my.done = {} end
    still, since, askAt = nil, nil, 0
  end
  M.fetch()
  local function save() vh.store.set("maps", my) H.build() end
  local function current() for _, m in ipairs(MAPS) do if m.id == my.id then return m, m.steps[my.step or 1] end end end
  M.current = current
  function M.my() return my end
  local function count() local c = 0; for _, m in ipairs(MAPS) do if my.done[m.id] then c = c + 1 end end return c end
  local function drop() if prompt then vh.note_close(prompt); prompt = nil end line = nil vh.task_line("treasure") end
  function M.again() if line then vh.task_line("treasure", line) end end      -- between two ticks: the menu takes a line away a second after it was told
  local function busy() return vh.has("mission") and vh.mission() == true end
  function M.close() drop() if panel then vh.note_close(panel); panel = nil end end
  function M.read()
    local m, s = current()
    if not m then return vh.notify("Collector: you have no map. Buy one first") end
    vh.note{kind = "info", title = string.format("%s, %d of %d", vh.translate(m.title), my.step, #m.steps), text = s.riddle, seconds = 25}
  end
  function M.why()                                -- why there is no new map now, or nil
    if my.id then return "One map at a time" end
    if count() == #MAPS then return "You have found everything. The next maps have not been drawn yet" end
    if my.day and S.day() < my.day + WAIT then return "The next old map turns up in a day or two" end
  end
  function M.buy()
    local why = M.why()
    if why then return vh.notify("Collector: " .. vh.translate(why)) end
    if busy() then return vh.notify("Collector: not during a mission. Come back afterwards") end
    local open = {}
    for _, m in ipairs(MAPS) do if not my.done[m.id] then open[#open + 1] = m end end
    local sum = S.cost(COST)
    local ok, no = vh.cash_take(sum)
    if not ok then return vh.notify("Collector: " .. (no or "not enough money")) end
    vh.emit("expense", {from = "collector", what = "an old map", sum = sum, kind = "fun"})
    my.id, my.step, my.told = open[math.random(#open)].id, 1, nil
    H.log("treasure map %s", my.id)
    save()
    M.read()
  end
  function M.hint()
    local m, s = current()
    if not m then return vh.notify("Collector: you have no map. Buy one first") end
    vh.note{kind = "info", title = m.title, text = s.hint, seconds = 20}
    my.hinted = my.step
    save()
  end
  function M.answer()
    local m, s = current()
    if not m then return vh.notify("Collector: you have no map. Buy one first") end
    if my.hinted ~= my.step then return vh.notify("Collector: take the hint first. It is free") end
    panel = vh.decide{title = "Show the place?", text = "The way is shown on the map. The find is then worth half as much to a buyer.", options = {{id = "yes", text = "Show it"}, {id = "no", text = "I will look for it myself"}}, on_answer = function(id)
      panel = nil
      if id ~= "yes" or select(2, current()) ~= s then return end
      my.told = true
      vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.z, from = "collector"})
      save()
    end}
  end
  local function finish(m, how)
    local e = ENDS[m.find.key]
    if how == "sell" then
      local sum = S.wage(my.told and e.sell // 2 or e.sell)
      local ok, why = vh.cash_add(sum)
      if not ok then askAt = vh.ticks() + 8000 return vh.notify("Collector: " .. (why or "your wallet is full")) end      -- it stays in your hand: asked again
      vh.emit("income", {from = "collector", what = m.find.name, sum = sum, kind = "sale"})
      vh.note{kind = "receipt", title = m.find.name, text = "Sold. The dealer does not ask, and you do not say anything.", amount = "+$" .. sum, seconds = 10}
    elseif how == "museum" then
      S.news(e.museum, {kind = "people"})
      S.deed("treasure", {points = 2, seen = "witness"})
      vh.note{kind = "info", title = m.find.name, text = "The museum writes your name on a small card beside it. With a spelling mistake.", seconds = 10}
    else
      S.deed("treasure", {points = 3, seen = "witness"})
      vh.emit("diary_line", {from = "collector", text = e.backText})
      vh.note{kind = "info", title = m.find.name, text = e.backText, seconds = 14}
    end
    my.done[m.id], my.id, my.step, my.told, my.hinted, my.spot, my.found, my.day = how, nil, nil, nil, nil, nil, nil, S.day()
    vh.emit("treasure_found", {id = m.id, name = m.find.name, how = how, n = count(), of = #MAPS})
    H.log("the find of %s: %s", m.id, how)
    save()
  end
  local function decide(m)
    local e = ENDS[m.find.key]
    panel = vh.decide{title = m.find.name, text = m.find.text, options = {{id = "back", text = e.back}, {id = "museum", text = "Take it to the museum"}, {id = "sell", text = "Sell it", right = "$" .. S.wage(my.told and e.sell // 2 or e.sell)}},
      on_answer = function(id)
        panel = nil
        if id and my.id == m.id then return finish(m, id) end
        if not id and my.id == m.id then askAt = vh.ticks() + 60000 H.build() end      -- not now: in a minute, or on the page
      end}
    if not panel then askAt = vh.ticks() + 5000 end
  end
  function M.ask() if my.found then askAt = 0 else vh.notify("Collector: you have found nothing yet") end end
  function M.tick()                               -- once a second
    local m, s = current()
    if not m then return end
    local me = S.me()
    if not me or panel then return end
    if busy() or not S.alive(me) or S.car(me) then still = nil return drop() end
    if my.found then if S.free() and vh.ticks() >= askAt then decide(m) end return end      -- asked again after a load or with a full wallet
    local p = S.pos(me)
    local d = S.far(p, s)
    if my.step < #m.steps then
      if d > NEAR or math.abs(p.z - s.z) > 60 or (vh.native("ENTITY::GET_ENTITY_SPEED", me) or 0) > 0.8 then still = nil return end
      still = (still or 0) + 1
      if still < 2 then return end
      still = nil
      my.step = my.step + 1
      vh.emit("guide_off", {from = "collector"})
      H.log("treasure map %s: step %d", m.id, my.step)
      save()
      return M.read()
    end
    if d > DIG or math.abs(p.z - s.z) > 60 then since = nil return drop() end
    if type(my.spot) ~= "table" then
      local a, r = math.random() * 2 * math.pi, 8 + math.random() * 17
      my.spot = {x = s.x + math.cos(a) * r, y = s.y + math.sin(a) * r}
      vh.store.set("maps", my)
    end
    since = since or vh.ticks()
    local reach = 4 + (vh.ticks() - since) / 8000      -- 4 m at first, 30 m after three and a half minutes
    local far = S.far(p, my.spot)
    local hot = far <= reach
    line = {left = "Somewhere here", mid = hot and "hot" or far < reach + 9 and "warm" or "cold", right = m.title, progress = math.max(0, math.min(1, 1 - far / 60))}
    vh.task_line("treasure", line)
    if not hot then if prompt then vh.note_close(prompt); prompt = nil end return end
    if not prompt then
      prompt = vh.prompt{text = "Dig here", at = p, radius = 4, on_use = function()
        vh.note_close(prompt) prompt = nil
        if my.id ~= m.id then return end
        my.found = true
        drop()
        if my.told then vh.emit("guide_off", {from = "collector"}) end      -- the way that was shown ends here, it stayed on the map
        vh.notify("Collector: there is something. It is under a root")
        save()
      end}
    end
  end
  function M.page(page)
    page:section("Treasure maps")
    page:status("Found", function() return count() .. " of " .. #MAPS end)
    local m = current()
    page:status("Your map", function() local c = current() return c and string.format("%s, %d of %d", vh.translate(c.title), my.step, #c.steps) or "none" end)
    if m and my.found then
      page:action("Decide about my find", M.ask)
      page:help("Give it back, take it to the museum, or sell it.")
    elseif m then
      page:action("Read the riddle", M.read)
      page:action("A hint", M.hint)
      page:action("Show me the place", M.answer)
      page:help("After the hint. The find is then worth half as much to a buyer.")
    else
      page:action("Buy an old map", M.buy)
      page:help("Three riddles and something in the ground. Go to the place, on foot, and stand still for a moment.")
    end
  end
  return M
end
