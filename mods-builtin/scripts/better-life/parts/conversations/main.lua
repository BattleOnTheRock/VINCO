-- Conversations: talk to people, and they react. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing.
--   talk to anybody   a short right click on somebody (the menu's own talk menu, with this part behind it): who they are, how
--                     they are by nature, the hour, the weather, the place, what you did to them and what they think of you
--                     decide what they say and which answers you have. They remember it, ask back, know the way, come along,
--                     get angry, walk off, call the police. Everything is written in text files; nothing leaves the computer.
--   they start        now and then somebody speaks to you first
--   you know them     whoever told you their name, or talked with you for longer, is kept over a restart: you meet them by appointment, or at their usual place at
--                     the same hour (known.lua). Some have a story, told over three to five meetings (talk_stories.txt).
--   for missions      a written conversation step by step, sent by another mod (dialogue.lua), as before
-- The parts: people.lua (who somebody is), lines.lua (the text files and which line fits), talk.lua (the conversation and what
-- a line can do), talk_*.txt (what is said). my_lines.txt beside them is yours: it is read as well and never overwritten.
-- For other mods, all by events:
--   vh.emit("talk_lines", {from = "Boats", text = "@ask\n> Where can I rent a boat? | -> boats_rent\n@boats_rent\n* | Ask at the marina"})
--   vh.emit("talk_start", {who = tostring(ped), moment = "boats_rent"})   vh.emit("talk_say", {who = tostring(ped), moment = "boats_rent"})
--   vh.emit("talk_fact", {name = "festival", value = true})         a word their conditions can use (talk_lines: words = {"festival"})
--   they hear "talk_open" {who, kind, name, mood}, "talk_choice" {who, text, at, to}, "talk_over" {who, how, mood, turns} and
--   "talked" {what, mood, first, who}, the same as from the menu's own talk menu
-- Written conversations for missions of your own: a mod only sends events, nothing has to be copied:
--   vh.emit("dialogue", {id = "keys", name = "Rosa", who = tostring(ped), steps = {...}})
--     who: a person as tostring(ped), a place {x, y, z} (the person nearest to it), or left out (the nearest person)
--     steps: as dialogue.lua explains, without run =
-- and hears: "dialogue_started" {id}, or "dialogue_refused" {id, why}; "dialogue_choice" {id, step, choice} for each answer;
-- "dialogue_over" {id, how, choice}, how = done, closed, timeout, gone, scene or stopped. "dialogue_stop" {id} ends one.
-- examples/small-mission shows a whole small job built on it.

local FILES = {"talk_everybody.txt", "talk_kinds.txt", "talk_ask.txt", "talk_trouble.txt", "talk_first.txt", "talk_known.txt", "talk_stories.txt", "talk_city.txt"}
local OWN = "my_lines.txt"
local function piece(name) return load(vh.read_file(name), "=" .. name:gsub("%.lua$", ""))() end
local S = load(vh.read_file("stage.lua"), "=stage-conversations")()(vh, "conversations")
local kit = {lines = piece("lines.lua"), people = piece("people.lua"), stage = S}
kit.known = piece("known.lua")(vh, kit, S)         -- the people you know, their appointments and stories
-- Whoever you arrest in a conversation (in police clothes): the patrol car of City services fetches them. The same file as in Police Supremacy.
local arrest = load(vh.read_file("arrest.lua"), "=arrest")()(vh, {n = function(...) return vh.native(...) end, log = function(text) vh.log("talk: " .. text) end,
  from = "conversations", release = function() end})      -- release: for people a mod made itself, there are none here
kit.arrest = arrest
local people = piece("talk.lua")(vh, kit)
kit.known.bind(people)
kit.city = piece("city.lua")(vh, kit, S, people)     -- what everybody knows: the day, the storm, the match, the paper, what they saw you do
local play = piece("dialogue.lua")(vh)
local talk, last, played = nil, "nobody talked yet", 0
local function n(name, ...) return vh.native(name, ...) end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end

-- ---------------------------------------------------------------------------------------------------- what is said
local extra, extraOrder = {}, {}                   -- lines of other mods: from -> their text
local texts = {}                                   -- the files of this part, read once: other mods bring lines a dozen times in the first minute
local function fileText(file)
  if texts[file] == nil then texts[file] = vh.read_file(file) or false end
  return texts[file] or nil
end
local function checked(book)
  book.check(people.words, people.acts, people.fills)
  kit.book = book
  for i, why in ipairs(book.problems) do if i <= 20 then vh.log("talk: left out: " .. why) end end
  vh.log(string.format("talk: %d lines in %d moments%s, %d left out", book.count, #book.order, fileText(OWN) and " with your own" or "", #book.problems))
  return book
end
local function readLines(fresh)                    -- fresh: from the disk again (the row for your own lines)
  if fresh then texts = {} end
  local book = kit.lines.new()
  for _, file in ipairs(FILES) do
    local text = fileText(file)
    if text then book.read(text, file) else book.problems[#book.problems + 1] = file .. ": not there" end
  end
  local mine = fileText(OWN)
  if mine then book.read(mine, OWN) end
  for _, from in ipairs(extraOrder) do book.read(extra[from], from) end
  return checked(book)
end
readLines()
vh.on("talk_lines", function(_, v)                 -- another mod brings lines, or takes them back (no text)
  if type(v) ~= "table" then return end
  local from = tostring(v.from or "another mod"):sub(1, 40)
  local text, new = type(v.text) == "string" and v.text ~= "" and v.text:sub(1, 60000) or nil, false
  if type(v.words) == "table" then for _, w in ipairs(v.words) do if type(w) == "string" and not people.words[w] then people.words[w] = 3 new = true end end end
  if extra[from] == text and not new then return end      -- said again after a load or a restart: the book stands as it is
  for i = #extraOrder, 1, -1 do if extraOrder[i] == from then table.remove(extraOrder, i) end end
  local more = text and not extra[from] and #extraOrder < 24
  extra[from] = text
  if extra[from] and #extraOrder < 24 then extraOrder[#extraOrder + 1] = from end
  -- Somebody new, and nothing was left out so far: the lines come behind the others in the same book. All thousand read again took 17 to 35 ms
  -- in one tick, three times after every load (logs of 2026-12-31).
  if more and #kit.book.problems == 0 then kit.book.read(text, from) return checked(kit.book) end
  readLines()
end)
vh.on("talk_fact", function(_, v)                  -- something is true from now on: for everybody, or for one person
  if type(v) ~= "table" or type(v.name) ~= "string" then return end
  if type(v.who) == "string" then people.mind(v.who).flags[v.name] = v.value else people.fact(v.name, v.value) end
end)
vh.on("talk_say", function(_, v)
  local ped = type(v) == "table" and type(v.who) == "string" and people.near(v.who)
  if ped and not talk then people.react(ped, tostring(v.moment)) end
end)

-- ---------------------------------------------------------------------------------------------------- written conversations
-- Somebody to talk to within reach of the panel (14 m), or nil. A person asked for by name may belong to a mod's own story; the
-- people of the game's story keep the game's own talk options and are never chosen.
local function find(who)
  local best, near
  for _, p in ipairs(vh.nearby_people(14, 16)) do
    local named = type(who) == "string" and tostring(p) == who
    if named then return p end
    if type(who) ~= "string" and n("PED::IS_PED_HUMAN", p) and kit.afoot(p) and not people.story(p) and not arrest.has(p) then
      if type(who) ~= "table" then return p end
      local d = dist(pos(p), who)
      if not near or d < near then best, near = p, d end
    end
  end
  return near and near < 6 and best or nil
end
local function start(v)
  local id = tostring(v.id or "?"):sub(1, 40)
  local ped = find(v.who)
  local handle, why
  if not ped then why = "nobody there"
  else
    people.close("another conversation")           -- a story goes before a chat
    for _, s in ipairs(type(v.steps) == "table" and v.steps or {}) do if type(s) == "table" then s.run = nil end end
    handle, why = play{id = id, ped = ped, name = type(v.name) == "string" and v.name or "Stranger", steps = v.steps, keep = v.keep == true, still = v.still == true,
      on_choice = function(step, choice) vh.emit("dialogue_choice", {id = id, step = step, choice = choice}) end,
      on_over = function(how, choice)
        talk = nil
        last = id .. ": " .. how .. (choice and ", " .. tostring(choice) or "")
        vh.log("dialogue " .. last)
        vh.emit("dialogue_over", {id = id, how = how, choice = choice})
      end}
  end
  if not handle then
    last = id .. ": not started, " .. why
    vh.log("dialogue " .. last)
    vh.emit("dialogue_refused", {id = id, why = why})
    return false, why
  end
  talk, played, last = {handle = handle, id = id}, played + 1, id .. " runs"
  vh.emit("dialogue_started", {id = id})
  return true
end
vh.on("dialogue", function(_, v) if type(v) == "table" then start(v) end end)
vh.on("dialogue_stop", function(_, v) if talk and type(v) == "table" and tostring(v.id) == talk.id then talk.handle.stop() end end)

-- The sample: greeting, two ways through it, a good and a bad end.
local SAMPLE = {
  {say = "greet_friendly", text = "Hey. You look like somebody who knows this neighbourhood", gesture = "turn"},
  {label = "ask", text = "I lost my keys somewhere around here. Did you see them?", choices = {
    {id = "help", text = "What do they look like?", say = "agree", go = "help"},
    {id = "joke", text = "Did you look in your pocket?", go = "joke"},
    {id = "rude", text = "Not my problem", danger = true, go = "rude"}}},
  {label = "help", text = "A blue tag and far too many keys. Wait... I hear them. They are in my bag", gesture = "arms"},
  {who = "you", text = "Glad I could help", go = "thanks"},
  {label = "joke", text = "Very funny. Hold on", wait = 2500},
  {text = "Not a word. They were in my pocket"},
  {label = "thanks", say = "thanks", text = "Thank you. Have a good one!", gesture = "leave", go = "end"},
  {label = "rude", say = "insult", text = "And a nice day to you, too", gesture = "leave", go = "end"},
}

-- ---------------------------------------------------------------------------------------------------- the player's click
local function begin(ped, moment)
  if talk then return true end                     -- a written conversation runs: the click belongs to it
  if S.taken(ped) then return true end             -- another mod has them just now: its own question stands beside them
  local ok, why = people.open(ped, moment)
  if not ok then vh.log("talk: not me, " .. why) end
  return ok
end
local function hook()                              -- with it the menu's own list of ten things stays away
  if vh.on_talk then vh.on_talk(kit.set.answer and function(ped) return begin(ped) end or nil) end
end
vh.on("talk_start", function(_, v)
  local ped = type(v) == "table" and find(type(v.who) == "string" and v.who or nil)
  if ped then begin(ped, type(v.moment) == "string" and kit.book.moments[v.moment] and v.moment or nil) end
end)

local page = vh.page("Conversations")
page:section("Talk to people")
page:status("Now", function() return talk and talk.id .. " runs" or people.status() end)
page:status("The one before", function() return people.last() end)
page:help("Who it was, and what they think of you now. They remember it for as long as the game runs.")
page:status("Last arrest", arrest.text)
page:help("In police clothes you can arrest somebody while you talk. The patrol car of City services takes them away; with that part off, nobody can be arrested.")
page:status("Talks since the start", function() return tostring(people.count()) end)
-- The talk key reaches as far as the right click does (menu/talk_reach.h): nobody through a wall or on another floor (the user, 2026-12-30).
local function insight(p)
  local you = n("PLAYER::PLAYER_PED_ID")
  local a, b = n("ENTITY::GET_ENTITY_COORDS", you, false), n("ENTITY::GET_ENTITY_COORDS", p, false)
  if not a or not b or not a.z or not b.z then return true end
  return math.abs(a.z - b.z) <= 1.6 and not vh.ray({x = a.x, y = a.y, z = a.z + 0.6}, {x = b.x, y = b.y, z = b.z + 0.6}, {what = "world"})
end
local function nearest(reach)
  if people.busy() or talk then return end
  for _, p in ipairs(vh.nearby_people(reach or 4, 6)) do if people.fits(p) and insight(p) then return begin(p) end end
end
page:key("talk", "Talk key, besides the right click", nil, function() nearest() end)
page:help("Talks to the nearest person. The short right click on somebody works anyway.")
page:key("window", "Talk through the car window", nil, function()
  local you = n("PLAYER::PLAYER_PED_ID")
  local car = n("PED::GET_VEHICLE_PED_IS_USING", you, false)
  if not car or car == 0 then return vh.notify("You sit in no car") end
  if n("ENTITY::GET_ENTITY_SPEED", car) > 1 then return vh.notify("Stop beside somebody first") end
  if vh.mission and vh.mission() == true then return end
  nearest(7)                                      -- from the seat to the pavement
end)
page:help("Stop beside somebody and press it. As soon as you drive on, the talk is over.")
page:section("People you know")
page:status("You know", kit.known.text)
page:help("Whoever tells you their name or talks with you for longer, up to sixty. You meet them at their usual place at the same hour, or by appointment.")
page:status("Next appointment", kit.known.nextText)
page:status("Their stories", kit.known.storyText)
page:action("Meet the next one now", kit.known.now)
page:action("Forget the people I know", function() kit.known.clear(); people.forget(); vh.notify("Conversations: you start again") end)
page:help("Their stories and appointments go as well.")
kit.set = page:settings({
  {id = "answer", label = "People answer in whole sentences", section = "How they are", default = true,
   help = "A short right click on somebody starts a conversation that fits the person and the moment. Off: the menu's own list of ten things comes up."},
  {id = "first", label = "They speak to you first", options = {"Never", "Now and then", "Often"}, default = 2,
   help = "Somebody asks you something as you walk by. Right click them to answer within about ten seconds, or walk on."},
  {id = "patience", label = "Their patience", min = 50, max = 300, step = 25, default = 100, unit = "%", help = "How long they stay before they have to go. It also depends on who they are and how much they like you."},
  {id = "voice", label = "The game's own voices", default = true, help = "A greeting, a thank you or an insult is spoken as well, where the voice has it recorded."},
  {id = "body", label = "Body language", default = true, help = "Crossed arms, a look at the map, a phone at the ear."},
  {id = "crowd", label = "Others around react", default = true, help = "Threaten somebody in the street and people film it, walk off or say something. Whoever saw what you did, good or bad, speaks to you about it for ten minutes."},
  {id = "police", label = "They may call the police", default = true, help = "You see them ring. For ten seconds you can still talk them out of it, or leave."},
  {id = "show", label = "Show who they are", default = true, help = "Tourist, local, night owl ... at the top of the panel. Off: everybody is a passer-by until they tell you their name."},
  {id = "known", label = "You meet people again", section = "People you know (settings)", default = true, help = "At their usual place at the same hour, or by appointment. One at a time, and never in a mission."},
  {id = "stories", label = "They have stories to tell", default = true, help = "Twelve small ones, over three to five meetings. Ask what worries them."},
  {id = "three", label = "Others put in a word", default = true, help = "Somebody who stands beside the two of you says something, too."},
  {id = "gestures", label = "Gestures while they speak", default = false, help = "In testing: joy lifts their arms, anger crosses them, fear makes them restless, a way needs the map. Not seen in the game yet."},
}, function(id) if id == "answer" then hook() end end)
page:section("What they say")
page:status("Lines", function() return kit.book.count .. " in " .. #kit.book.order .. " moments" end)
page:status("Left out", function() return kit.book.problems[1] or "nothing" end)
page:help("A line that cannot be read or names something that is not there. All of them are in the log.")
page:action("Read the lines again", function()
  people.close("the lines are read again")
  local book = readLines(true)
  vh.notify("Conversations: " .. book.count .. " lines, " .. #book.problems .. " left out")
end)
page:help("For your own lines: a file my_lines.txt in this part's folder, written like the talk_ files beside it. It is never overwritten.")
page:action("Everybody forgets me", function() people.forget(); vh.notify("Conversations: nobody here knows you") end)
page:section("Written conversations")
page:info("Plays conversations other mods wrote: new sentences as text, with a recorded line of the game's own voices where one fits.")
page:status("Last one", function() return last end)
page:status("Played since the start", function() return tostring(played) end)
page:action("Talk to the nearest person", function()
  if talk then return vh.notify("Conversations: " .. talk.id .. " still runs") end
  local ok, why = start({id = "sample", name = "Somebody", steps = SAMPLE})
  if not ok then vh.notify("Conversations: " .. why) end
end)
page:help("The sample. Stand next to somebody on foot, press, and close the menu. Three answers lead to two ends.")
page:action("End the conversation", function() if talk then talk.handle.stop() end; people.close("stopped") end)

hook()
vh.every(350, people.tick)
vh.every(5000, kit.known.look)
vh.every(1000, function()                          -- a mission begins: a written conversation does not wait for its next step
  if talk and vh.mission and vh.mission() == true then talk.handle:stop("scene") end
end)
vh.on("player_spawned", function()                 -- a load, a death, the other one of the two: nobody of before is here any more
  if talk then talk.handle:stop("loaded") end      -- a written conversation and its panel end with them
  people.stop(true); people.strangers(); kit.known.stop(); arrest.stop("the game was loaded")
end)
vh.on_stop(function()
  if vh.on_talk then vh.on_talk(nil) end
  people.stop()
  kit.known.stop()
  arrest.stop()
  if talk then talk.handle.stop() end
end)
