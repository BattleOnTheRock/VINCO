-- First week. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0). In testing: nobody has seen it in the game yet.
-- One part of Better Life a day of the game, with a small task, so that nobody has to find out forty switches alone:
--   the card       in the morning, from eight, on foot and in a quiet moment (S.free): what today is about. "Show me" switches the part on
--                  (vh.better.switch), "Not today" puts it at the end, once, "End the week" ends all of it
--   the task       proven by what the parts tell anyway: a bar of Needs that rises, "talked", "deed", "flash_answer", "mail_reply", "job_over",
--                  "slept". Nothing is paid, nothing is lost
--   the next day   keep, later (it comes once more at the end), never (off again). A part that was on before the week is left on and not asked about
-- It begins only when you say so. State in the store: {step, order, phase, day, was, kept, again}.
local ID = "first-week"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local page = vh.page("First week")
local LIST = {
  {id = "needs", name = "Needs", about = "Hunger, thirst and sleep. They show on the screen and in how you move.", task = "Eat or drink something"},
  {id = "conversations", name = "Conversations", about = "You can talk to anybody. Who they are, the hour and what you did decide what they say.", task = "Talk to somebody in the street"},
  {id = "street-life", name = "Street life", about = "Things happen to people around you, and the street remembers what you do.", task = "Do something good that somebody sees"},
  {id = "city-traffic", name = "City traffic", about = "Drivers answer your lights and want accidents settled.", task = "Flash at the car in front of you"},
  {id = "phone", name = "Phone apps", about = "Mail, contacts and your documents on the phone. A letter is on its way to you.", task = "Answer the letter in Mail"},
  {id = "work", name = "Work", about = "One board for every job, and a name you make for yourself.", task = "Do one job from the board"},
  {id = "home", name = "Home and sleep", about = "A place of your own, a safe, a bed. A tent or your car will do for tonight.", task = "Sleep somewhere"},
}
local BY = {}
for _, p in ipairs(LIST) do BY[p.id] = p end
local my = vh.store.get("week", {})
local panel, shown, level
local settle = 0                                 -- until then a part that was just switched on may still be on its way
local build
local function save() vh.store.set("week", my) end
local function log(...) vh.log("first-week: " .. string.format(...)) end
local function able() return vh.better ~= nil and type(vh.better.switch) == "function" end
local function running(id) return able() and vh.better.running(id) == true end
local function part() return my.order and BY[my.order[my.step]] or nil end
local function clear()
  if panel then vh.note_close(panel) panel = nil end
  if shown then vh.task_line("first-week") shown = nil end
end
local function bar() return math.max(vh.better.level("food") or 0, vh.better.level("drink") or 0), (vh.better.level("food") or 0) + (vh.better.level("drink") or 0) end

local function begin()
  if not able() then return vh.notify("First week needs Better Life around it") end
  my = {step = 1, order = {}, phase = "card", day = S.day(), kept = {}, again = {}, from = S.day()}
  for i, p in ipairs(LIST) do my.order[i] = p.id end
  save()
  log("begins")
  vh.notify("Your first week begins. The first card comes in a moment")
  build()
end
local function finish(why)
  if not my.order then return end
  clear()
  local kept = {}
  for _, p in ipairs(LIST) do if my.kept[p.id] then kept[#kept + 1] = p.name end end
  my = {done = S.day(), kept = my.kept}
  save()
  log("over: %s, kept %s", why, table.concat(kept, ", "))
  vh.note{kind = "info", title = "First week", text = #kept > 0 and "The week is over. You kept: " .. table.concat(kept, ", ") or "The week is over. Everything is as it was before", seconds = 14}
  vh.emit("diary_line", {from = "First week", text = "The first week is over"})
  build()
end
local function nextPart(day)                     -- the card for it comes on DAY at the earliest
  my.step = my.step + 1
  my.phase, my.day, my.was, my.did = "card", day, nil, nil
  if not part() then return finish("all shown") end
  save()
  build()
end
local function done()
  if my.phase ~= "task" then return end
  my.did, my.phase = true, "night"
  save()
  if shown then vh.task_line("first-week") shown = nil end
  vh.emit("calm", {by = 0.1})
  vh.note{kind = "info", title = part().name, text = "That is how it works. Tomorrow you decide whether it stays", seconds = 10}
  log("%s: the task is done", part().id)
  build()
end
local function letter()
  vh.emit("mail", {from = ID, id = "hello", sender = "Better Life", subject = "A letter for you", text = "This is what letters look like. Some of them want an answer, and people remember it. How is your week?", replies = {{id = "good", text = "Good so far"}, {id = "much", text = "A lot at once"}, {id = "quiet", text = "Too quiet"}}})
end
local function start()                           -- "Show me"
  local p = part()
  my.was = running(p.id)
  if not my.was then vh.better.switch(p.id, true) end      -- it takes a moment until the part runs
  my.phase, my.day, level, settle = "task", S.day(), nil, vh.ticks() + 2000
  save()
  vh.after(1500, function()
    if part() ~= p or my.phase ~= "task" or running(p.id) then return end
    log("%s could not be switched on", p.id)
    vh.notify("This part cannot be switched on here. On to the next one")
    nextPart(S.day())
  end)
  log("%s is on (%s before)", p.id, my.was and "on" or "off")
  if p.id == "phone" then vh.after(3000, letter) end
  build()
end
local function card()
  local p = part()
  panel = vh.decide{title = "First week: " .. p.name, text = p.about .. " " .. "Today:" .. " " .. p.task .. ".", confirm = "Choose", cancel = "In an hour", seconds = 60, options = {
    {id = "show", text = "Show me"}, {id = "skip", text = "Not today"}, {id = "end", text = "End the week"}}, on_answer = function(id)
    panel = nil
    if my.phase ~= "card" or part() ~= p then return end
    if id == "show" then start() elseif id == "skip" then
      if not my.again[p.id] then my.again[p.id] = true my.order[#my.order + 1] = p.id end      -- not today: once more at the end
      nextPart(S.day() + 1)
    elseif id == "end" then finish("ended") else my.wait = S.minute() + 60 save() end
  end}
end
local function judge()                           -- the morning after
  local p = part()
  panel = vh.decide{title = p.name, text = my.did and "You have tried it. Does it stay?" or "There was no time to try it yesterday. Does it stay?", confirm = "Choose", cancel = "In an hour", seconds = 60, options = {
    {id = "keep", text = "Keep it"}, {id = "later", text = "Later, off for now"}, {id = "never", text = "Never"}}, on_answer = function(id)
    panel = nil
    if my.phase ~= "task" and my.phase ~= "night" or part() ~= p then return end
    if id == "keep" then my.kept[p.id] = true
    elseif id == "later" or id == "never" then
      if running(p.id) then vh.better.switch(p.id, false) end
      if id == "later" and not my.again[p.id] then my.again[p.id] = true my.order[#my.order + 1] = p.id end
    else my.wait = S.minute() + 60 return save() end
    log("%s: %s", p.id, id)
    nextPart(S.day())                            -- today's card comes in a moment
  end}
end
local W = load(vh.read_file("start.lua"), "=start")()(vh, S, ID, log)      -- start from the beginning; nil without Better Life around it
local function quiet() return S.free() and not S.car(S.me()) and not S.engaged() end      -- no card in a cell, a hospital bed or in the middle of a job

vh.every(1000, function()
  if W then W.tick() end
  if not my.order or not able() then return end
  local p, day = part(), S.day()
  if not p then return finish("all shown") end
  if day < my.day - 1 or day > my.day + 30 then my.day = day save() end      -- another save: go on from there
  if my.wait and (S.minute() >= my.wait or S.minute() < my.wait - 120) then my.wait = nil end
  if panel or my.wait then return end
  if my.phase == "card" then
    if day >= my.day and (S.hour() >= 8 or day == my.from) and S.hour() < 22 and quiet() then card() end
    return
  end
  if day > my.day and S.hour() >= 8 then         -- the next morning
    if my.phase == "night" or my.phase == "task" then
      if shown then vh.task_line("first-week") shown = nil end
      if my.was then my.kept[p.id] = true return nextPart(day) end
      if quiet() then judge() end
    end
    return
  end
  if my.phase ~= "task" then return end
  if vh.ticks() < settle then return end
  if not running(p.id) then return nextPart(day + 1) end      -- you switched it off yourself: that is an answer, too
  if p.id == "needs" then
    local _, sum = bar()
    if level and sum > level + 0.04 then return done() end
    level = sum
  end
  local ok = S.free()
  if ok and shown ~= p.id then vh.task_line("first-week", {left = p.task}) shown = p.id
  elseif not ok and shown then vh.task_line("first-week") shown = nil end
end)
vh.every(400, function()                         -- the menu takes a line away a second after it was last told: told once, the task was gone at once
  local p = shown and my.order and part()
  if p and p.id == shown then vh.task_line("first-week", {left = p.task}) end
end)
local function is(id) return my.order and my.phase == "task" and part() and part().id == id end
vh.on("talked", function() if is("conversations") then done() end end)
vh.on("deed", function(_, v) if is("street-life") and type(v) == "table" and (tonumber(v.points) or 0) > 0 and v.seen ~= "nobody" then done() end end)
vh.on("flash_answer", function() if is("city-traffic") then done() end end)
vh.on("job_over", function(_, v) if is("work") and type(v) == "table" and v.good ~= false then done() end end)
vh.on("slept", function(_, v) if is("home") and type(v) == "table" and (tonumber(v.hours) or 0) >= 1 then done() end end)
vh.on("mail_reply", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  vh.notify("Better Life: \"" .. (v.reply == "much" and "Then take your time. Nothing runs away" or v.reply == "quiet" and "Wait until you drive past the harbour at night" or "Good to hear") .. "\"")
  if is("phone") then done() end
end)
vh.on("day_ask", function() if my.order and part() then vh.emit("day_line", {from = "First week", text = "today: " .. part().name}) end end)

build = function()
  page:clear()
  if W and W.on() then W.build(page, build) if not my.order then return end end
  page:section("First week")
  if not able() then page:info("This part shows the parts of Better Life. Alone it has nothing to show") return end
  if my.order then
    page:status("Day", function() return part() and "step " .. math.min(my.step, #my.order) .. " of " .. #my.order .. ", " .. part().name or "-" end)
    page:status("Task", function() local p = part() return not p and "-" or my.phase == "card" and "the card comes from eight in the morning" or my.phase == "night" and "done, tomorrow you decide" or p.task end)
    page:action("End the week", function() finish("ended") end)
    page:help("Skips all the rest. What you kept stays on, the part of today stays as it is.")
  else
    page:status("Your week", function() return my.done and "is over" or "has not begun" end)
    page:action(my.done and "Begin once more" or "Begin the week", begin)
    page:help("In testing. Seven days of the game, a good two hours each. One part a day, a small task, and every morning you decide whether it stays.")
  end
end
build()
vh.on("player_spawned", clear)
vh.on_stop(function() clear() if W then W.stop() end end)
