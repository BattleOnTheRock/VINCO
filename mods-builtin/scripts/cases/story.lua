-- Cases, the reader: a story is a plain text file (howto.txt says how to write one). This file reads it, says in plain words what is
-- wrong with it and in which line, and walks every way through it. It never runs anything out of a story: a file is only words, and
-- a word it does not know is a fault. Pure Lua without the game, so that tests and authors can use it anywhere.
--   read(text)       -> story, faults        faults: {{line, text}, ...}; a story with faults is not played
--   words(text)      -> {[English] = translation}, faults         the file of a language beside the story
--   walk(story)      -> {ends, steps, longest, stuck}              every way, with every mix of clues
--   open(step, has)  -> the answers that are there now             has: set of clue names
-- The same file lies in Cases and in Strange Leonida, which plays riddles with it; tests/culture_test.py keeps them equal.
-- What a program sets: PLACES, the kinds of places there are; NAMED, the places that can be called by their name ("map Old Church").

local M = {}
local KINDS = {find = 1, go = 1, talk = 1, follow = 1, search = 1, photo = 1, wait = 1, choose = 1, drive = 1, fight = 1, ["end"] = 1}
-- Who somebody is, by the models of the base list: all of them were seen in the game.
M.LOOKS = {
  woman = {"a_f_x_aa_genpop_casual_mixed_mid_00", "a_f_y_aa_nightlife_casual_mixed_mid_00"}, man = {"a_m_y_aa_genpop_casual_mixed_mid_00"},
  old_woman = {"a_f_o_aa_genpopretireecasual_mixed_mixed_mid_00"}, old_man = {"a_m_o_aa_genpopretireecasual_mixed_mixed_mid_00"},
  office_woman = {"s_f_x_aa_officeworkermid_00"}, office_man = {"s_m_x_aa_officeworkermid_00"}, bar_woman = {"s_f_x_aa_bartenderdive_00"}, bar_man = {"s_m_x_aa_bartenderdive_00"},
  courier = {"s_m_x_aa_deliverydriverindependent_00", "s_m_x_aa_deliverydrivercorporate_00"}, worker = {"s_m_x_aa_constructionworker_00"}, mechanic = {"s_m_x_aa_genmechanic_00"},
  guard = {"s_m_x_aa_securityguard_00"}, officer = {"s_m_x_ca_policeambient_00", "s_m_x_vb_policeambient_00"}, officer_woman = {"s_f_x_ca_policeambient_00"},
  street = {"a_m_y_aa_streetwear_casual_mixed_mid_00"}, crook = {"a_m_x_aa_criminalcity_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"},
  passer = {},                                    -- somebody like the people in this street
}
local MOST = {file = 65536, steps = 60, text = 250, answer = 70, answers = 6, clue = 110, title = 40, name = 40, people = 8, places = 8, facts = 24, pay = 5000, hints = 3, marks = 4}
local COMPASS = {north = 0, northeast = 45, east = 90, southeast = 135, south = 180, southwest = 225, west = 270, northwest = 315}
M.COMPASS = COMPASS
M.MOST = MOST
-- the lines "word: value" of a step, and in which kinds of steps they may stand
local FIELDS = {
  next = {find = 1, go = 1, follow = 1, search = 1, photo = 1, wait = 1, drive = 1}, seen = {follow = 1}, lost = {follow = 1, fight = 1}, won = {fight = 1}, failed = {drive = 1}, dead = {drive = 1},
  hint = {find = 1}, hours = {find = 1}, facing = {find = 1}, only = {find = 1}, keep = {["end"] = 1},
  finds = {find = 1, go = 1, follow = 1, search = 1, photo = 1, wait = 1, drive = 1, fight = 1}, pay = {["end"] = 1}, cost = {["end"] = 1}, deed = {["end"] = 1}, news = {["end"] = 1}, record = {["end"] = 1},
}
local ONLY = {foot = 1, rain = 1, boat = 1, unarmed = 1}      -- "only: foot, rain"
local NEEDS = {find = {"next"}, go = {"next"}, follow = {"next", "seen", "lost"}, search = {"next"}, photo = {"next"}, wait = {"next"}, drive = {"next", "failed"}, fight = {"won", "lost"}, talk = {}, choose = {}, ["end"] = {}}

local function trim(s) return (s:gsub("^%s+", ""):gsub("%s+$", "")) end
local function quote(s) return '"' .. (#s > 40 and s:sub(1, 37) .. "..." or s) .. '"' end
local function apart(a, b)                        -- how many letters have to change
  local row = {}
  for j = 0, #b do row[j] = j end
  for i = 1, #a do
    local last = row[0]
    row[0] = i
    for j = 1, #b do last, row[j] = row[j], math.min(row[j] + 1, row[j - 1] + 1, last + (a:sub(i, i) == b:sub(j, j) and 0 or 1)) end
  end
  return row[#b]
end
local function near(word, list)                   -- a likely slip of the pen: "taalk" -> talk
  local best, far
  for k in pairs(list) do
    local d = #k > 2 and #word < 40 and apart(word, k) or 9
    if d <= (#k > 4 and 2 or 1) and (not far or d < far or d == far and k < best) then best, far = k, d end
  end
  return best and ', did you mean "' .. best .. '"?' or ""
end

function M.read(text)
  local faults, story = {}, {people = {}, places = {}, clues = {}, odds = {}, steps = {}, order = {}, texts = {}, known = {}, after = 0}
  local function bad(line, ...) faults[#faults + 1] = {line = line, text = string.format(...)} end
  if type(text) ~= "string" or text == "" then return nil, {{line = 0, text = "the file is empty or cannot be read"}} end
  if #text > MOST.file then return nil, {{line = 0, text = "the file is larger than 64 KB"}} end
  text = text:gsub("^\239\187\191", "")
  if not utf8.len(text) then bad(0, "the file is not saved as UTF-8: save it again and choose UTF-8") end
  local function say(line, s, most, what)          -- a text the player reads
    if s == "" then bad(line, "%s is empty", what) end
    if #s > most then bad(line, "%s is %d bytes too long (at most %d)", what, #s - most, most) end
    if s:find("|", 1, true) then bad(line, "%s has a | in it", what) end
    if s:find(" => ", 1, true) then bad(line, "%s has an arrow (=>) in it, which divides the languages", what) end
    story.texts[#story.texts + 1] = {line = line, text = s, most = most}
    return s
  end
  local facts, count = {}, {people = 0, places = 0, facts = 0}
  local function fact(line, name)
    if facts[name] then bad(line, 'the name "%s" is there twice', name) end
    facts[name], count.facts = line, count.facts + 1
    if count.facts > MOST.facts then bad(line, "more than %d clues", MOST.facts) end
  end
  local step, no, pending = nil, 0, nil
  local function flush()                          -- the lines of a text are one text
    if step and pending then step.text = say(pending.line, table.concat(pending, " "), step.kind == "end" and 280 or MOST.text, "the text"); step.textLine = pending.line end
    pending = nil
  end
  for raw in (text .. "\n"):gmatch("(.-)\r?\n") do
    no = no + 1
    local line = trim(raw)
    if line == "" or line:sub(1, 1) == "#" then goto on end
    if line:match("^%[.*%]$") then
      flush()
      local label = trim(line:sub(2, -2))
      if not label:match("^[%w_]+$") then bad(no, "the name of a step has letters, digits and _ only: %s", quote(label)) end
      if story.steps[label] then bad(no, 'the step "%s" is there twice, first in line %d', label, story.steps[label].line) end
      step = {label = label, line = no, answers = {}}
      story.steps[label] = step
      story.order[#story.order + 1] = step
      if #story.order == MOST.steps + 1 then bad(no, "more than %d steps", MOST.steps) end
      goto on
    end
    if not step then                              -- the head of the file
      local word, value = line:match("^([%a_]+)%s*:%s*(.*)$")
      local kind, name, rest = line:match("^(%a+)%s+([%w_]+)%s*:%s*(.*)$")
      if kind == "person" then
        local shown, look = rest:match("^(.-)%s*,%s*([%w_]+)$")
        if not shown then bad(no, "a person is written: person rosa: Rosa Diaz, woman")
        else
          if not M.LOOKS[look] then local all = {}; for k in pairs(M.LOOKS) do all[#all + 1] = k end; table.sort(all); bad(no, 'nobody looks like "%s". There are: %s', look, table.concat(all, ", ")) end
          if story.people[name] then bad(no, 'the person "%s" is there twice', name) end
          story.people[name] = {name = say(no, shown, MOST.name, "the name"), look = look, line = no}
          count.people = count.people + 1
          if count.people > MOST.people then bad(no, "more than %d people", MOST.people) end
        end
      elseif kind == "place" then
        local kinds, from, to = rest:match("^([%a ]+),%s*(%d+)%s+to%s+(%d+)%s*m?$")
        from, to = tonumber(from), tonumber(to)
        local map, x, y, z, shown = rest:match("^map%s+(.+)$"), rest:match("^at%s+(%-?[%d%.]+)%s+(%-?[%d%.]+)%s+(%-?[%d%.]+)%s*,%s*(.+)$")
        if map or x then                          -- one place and no other: by its name on the map, or by its position
          local fixed = map and M.NAMED and M.NAMED[map] or not map and {x = tonumber(x), y = tonumber(y), z = tonumber(z), name = shown}
          if map and M.NAMED and not fixed then bad(no, "no place on the map is called %s%s", quote(map), near(map, M.NAMED))
          elseif not map and not (fixed.x and fixed.y and fixed.z and math.abs(fixed.x) < 12000 and math.abs(fixed.y) < 12000) then bad(no, "that is not on the map: place hut: at -120.5 340 12, The hut") end
          if story.places[name] then bad(no, 'the place "%s" is there twice', name) end
          if not map then say(no, shown, MOST.name, "the name of the place") end
          story.places[name] = {name = name, kinds = {}, from = 0, to = 20000, line = no, map = map, fixed = fixed or nil}
          count.places = count.places + 1
          if count.places > MOST.places then bad(no, "more than %d places", MOST.places) end
        elseif not kinds then bad(no, "a place is written: place bar: bar food, 300 to 2500")
        elseif from >= to or to > 9000 then bad(no, "the distance goes from the smaller to the larger number, at most 9000 m")
        else
          local list = {}
          for k in kinds:gmatch("%a+") do
            if M.PLACES and not M.PLACES[k] then bad(no, 'there is no kind of place called "%s"', k) end
            list[#list + 1] = k
          end
          if story.places[name] then bad(no, 'the place "%s" is there twice', name) end
          story.places[name] = {name = name, kinds = list, from = from, to = to, line = no}
          count.places = count.places + 1
          if count.places > MOST.places then bad(no, "more than %d places", MOST.places) end
        end
      elseif kind == "known" then                 -- a mark another story left behind; the player may have it from the start
        fact(no, name)
        story.clues[name] = {text = say(no, rest, MOST.clue, "what is known"), line = no, known = true}
        story.known[#story.known + 1] = name
        if #story.known == MOST.marks + 1 then bad(no, "more than %d marks of other stories", MOST.marks) end
      elseif kind == "clue" then
        fact(no, name)
        story.clues[name] = {text = say(no, rest, MOST.clue, "the clue"), line = no}
      elseif word == "odd" then
        local a, b, id, t = value:match("^([%w_]+)%s*%+%s*([%w_]+)%s*=%s*([%w_]+)%s*:%s*(.+)$")
        if not a then bad(no, "two clues that do not fit are written: odd: photo + alibi = who: Who is on the photo then?")
        else fact(no, id); story.odds[#story.odds + 1] = {a = a, b = b, id = id, text = say(no, t, MOST.clue, "the question"), line = no} end
      elseif word == "story" then story.title = say(no, value, MOST.title, "the title")
      elseif word == "about" then story.about = say(no, value, 120, "the sentence about the story")
      elseif word == "author" then story.author = value:sub(1, 60)
      elseif word == "after" then
        story.after = math.tointeger(tonumber(value)) or -1
        if story.after < 0 or story.after > 40 then bad(no, "after is a whole number from 0 to 40: so many others have to be solved first") story.after = 0 end
      elseif word == "minutes" then
        story.minutes = tonumber(value)
        if not story.minutes or story.minutes < 1 or story.minutes > 60 then bad(no, "minutes is a number from 1 to 60") end
      elseif word == "call" then
        local who, t = value:match("^([%w_]+)%s*,%s*(.+)$")
        if not who then bad(no, "the call is written: call: rosa, I need your help.") else story.call = {who = who, text = say(no, t, MOST.text, "the call"), line = no} end
      else bad(no, 'before the first step there are only story, about, author, minutes, after, call, person, place, clue, known and odd, not %s', quote(line)) end
      goto on
    end
    if not step.kind then                         -- the first line of a step says what it is
      local words = {}
      for w in line:gmatch("[%w_]+") do words[#words + 1] = w end
      local kind = words[1] or ""
      if not KINDS[kind] then bad(no, 'a step begins with find, go, talk, follow, search, photo, wait, choose, drive, fight or end, not with "%s"%s', kind, near(kind, KINDS)); kind = "?" end
      step.kind, step.kindLine = kind, no
      local shape = {
        find = "^find%s+([%w_]+)%s*,%s*(%d+)%s*m(.*)$", go = "^go%s+([%w_]+)$", talk = "^talk%s+([%w_]+)%s+at%s+([%w_]+)$", follow = "^follow%s+([%w_]+)%s+at%s+([%w_]+)%s*,%s*(%d+)%s*m$", search = "^search%s+([%w_]+)$",
        photo = "^photo%s+([%w_]+)%s+at%s+([%w_]+)$", wait = "^wait%s+([%w_]+)%s*,%s*(%d+)%s*s$", choose = "^choose$", ["end"] = "^end$",
        fight = "^fight%s+(%d)%s+([%w_]+)%s+at%s+([%w_]+)$",
      }
      local a, b, c
      if shape[kind] then
        a, b, c = line:match(shape[kind])
        if not a then
          bad(no, "this step is written: %s", ({find = "find church, 25 m", go = "go bar", talk = "talk rosa at bar", follow = "follow nico at bar, 150 m", search = "search bar", photo = "photo nico at bar",
            wait = "wait home, 40 s", choose = "choose", ["end"] = "end", fight = "fight 2 nico at bar"})[kind])
        end
      end
      if kind == "find" then
        step.place, step.metres = a, tonumber(b)
        step.stay = tonumber((c or ""):match("^%s*,%s*stay%s+(%d+)%s*s$"))
        if a and c ~= "" and not step.stay then bad(no, "behind the metres there may only be the seconds to stay: find church, 25 m, stay 10 s") end
        if step.metres and (step.metres < 8 or step.metres > 150) then bad(no, "a place is found from 8 to 150 m away") end
        if step.stay and (step.stay < 1 or step.stay > 120) then bad(no, "stay 1 to 120 seconds") end
      elseif kind == "go" or kind == "search" then step.place = a
      elseif kind == "talk" or kind == "photo" then step.who, step.place = a, b
      elseif kind == "follow" then
        step.who, step.place, step.metres = a, b, tonumber(c)
        if step.metres and (step.metres < 40 or step.metres > 600) then bad(no, "follow somebody for 40 to 600 m") end
      elseif kind == "wait" then
        step.place, step.seconds = a, tonumber(b)
        if step.seconds and (step.seconds < 5 or step.seconds > 180) then bad(no, "wait 5 to 180 seconds") end
      elseif kind == "fight" then
        step.n, step.who, step.place = tonumber(a), b, c
        if step.n and (step.n < 1 or step.n > 3) then bad(no, "a fight has one to three people") end
      elseif kind == "drive" then
        local place, rest = line:match("^drive%s+([%w_]+)(.*)$")
        step.place = place
        if not place then bad(no, "this step is written: drive court with rosa, quiet") end
        for part in (rest or ""):gsub("^%s+with%s", ", with "):gmatch("[^,]+") do
          part = trim(part)
          local who = part:match("^with%s+([%w_]+)$")
          if who then step.who = who elseif part == "quiet" or part == "fast" or part == "chased" then step[part] = true
          elseif part ~= "" then bad(no, 'a drive is "quiet", "fast", "chased" or "with" somebody, not %s', quote(part)) end
        end
        if step.quiet and step.fast then bad(no, "a drive is quiet or fast, not both") end
      end
      goto on
    end
    if line:sub(1, 1) == "-" then                 -- an answer
      flush()
      local t, rest = line:match("^%-%s*(.-)%s*%->%s*(.+)$")
      if step.kind ~= "talk" and step.kind ~= "choose" then bad(no, 'answers stand under "talk" and "choose" only')
      elseif not t then bad(no, "an answer is written: - What the player says -> step")
      else
        local a = {line = no, text = say(no, t, MOST.answer, "the answer"), need = {}, no = {}, gives = {}}
        a.go = rest:match("^([%w_]+)")
        for part in rest:gsub("^[%w_]+", "", 1):gmatch("[^,]+") do
          part = trim(part)
          local has, hasNot, clue = part:match("^if%s+([%w_]+)$"), part:match("^if%s+not%s+([%w_]+)$"), part:match("^clue%s+([%w_]+)$")
          if hasNot then a.no[#a.no + 1] = hasNot elseif has then a.need[#a.need + 1] = has elseif clue then a.gives[#a.gives + 1] = clue
          elseif part ~= "" then bad(no, 'behind the step there may be "if photo", "if not photo" and "clue photo", not %s', quote(part)) end
        end
        if not a.go then bad(no, "the answer leads nowhere: name a step behind ->") end
        step.answers[#step.answers + 1] = a
        if #step.answers == MOST.answers + 1 then bad(no, "more than %d answers", MOST.answers) end
      end
      goto on
    end
    do
      local word, value = line:match("^(%l+)%s*:%s*(.*)$")
      if word and FIELDS[word] then
        flush()
        if step.kind == "?" then step[word] = value      -- the wrong word above is fault enough
        elseif not FIELDS[word][step.kind] then bad(no, '"%s" has no place in the step "%s"', word, step.kind)
        elseif word == "hint" then
          step.hint = step.hint or {}
          step.hint[#step.hint + 1] = say(no, value, MOST.text, "the hint")
          if #step.hint == MOST.hints + 1 then bad(no, "more than %d hints", MOST.hints) end
        elseif step[word] ~= nil then bad(no, '"%s" is there twice in this step', word)
        elseif word == "hours" then
          local a, b = value:match("^(%d+)%s+to%s+(%d+)$")
          a, b = tonumber(a), tonumber(b)
          step.hours = {a or 0, b or 24}
          if not a or a > 24 or b > 24 or a == b then bad(no, "hours are written: hours: 22 to 4") end
        elseif word == "facing" then
          step.facing = COMPASS[value]
          if not step.facing then bad(no, 'nobody can look "%s": north, northeast, east, southeast, south, southwest, west or northwest', value) end
        elseif word == "only" then
          step.only = {}
          for w in value:gmatch("%a+") do step.only[w] = true if not ONLY[w] then bad(no, 'only can be foot, boat, rain and unarmed, not "%s"', w) end end
          if step.only.foot and step.only.boat then bad(no, "on foot or in a boat, not both") end
        elseif word == "pay" or word == "cost" then
          step[word] = math.tointeger(tonumber(value))
          if not step[word] or step[word] < 1 or step[word] > MOST.pay then bad(no, "%s is a whole number from 1 to %d", word, MOST.pay) end
        elseif word == "deed" then
          step.deed = math.tointeger(tonumber(value))
          if not step.deed or math.abs(step.deed) > 10 then bad(no, "deed is a whole number from -10 to 10") end
        elseif word == "news" then step.news = say(no, value, MOST.clue, "the news")
        elseif word == "record" then
          step.record = value
          if value ~= "clean" then bad(no, 'record can only be "clean"') end
        else
          step[word] = value
          if not value:match("^[%w_]+$") then bad(no, '"%s" wants one name', word) end
        end
      elseif word and value:match("^[%w_%-]+$") then bad(no, 'nobody knows the word "%s"%s', word, near(word, FIELDS))
      else
        if #step.answers > 0 then bad(no, "the text of a step stands before its answers") end
        if pending == nil and step.text then bad(no, "a second text in this step: put it before the lines with a colon") end
        pending = pending or {line = no}
        pending[#pending + 1] = line
      end
    end
    ::on::
  end
  flush()

  -- ---------------------------------------------------------------- does it all fit together
  for _, k in ipairs({"story", "about", "minutes", "call"}) do if not story[k == "story" and "title" or k] then bad(1, 'the line "%s:" is missing', k) end end
  if story.call and not story.people[story.call.who] then bad(story.call.line, 'nobody is called "%s": write a line "person %s: ..."', story.call.who, story.call.who) end
  if #story.order == 0 then bad(no, "there is no step: a step begins with its name in square brackets") end
  for _, o in ipairs(story.odds) do for _, k in ipairs({o.a, o.b}) do if not story.clues[k] then bad(o.line, 'there is no clue "%s"', k) end end end
  local given = {}
  local function target(line, to) if to and not story.steps[to] then bad(line, 'there is no step "%s"%s', to, near(to, story.steps)) end end
  for _, s in ipairs(story.order) do
    local line = s.kindLine or s.line
    if not s.kind then bad(s.line, 'the step "%s" is empty', s.label) end
    if s.place and not story.places[s.place] then bad(line, 'there is no place "%s"%s', s.place, near(s.place, story.places)) end
    if s.who and not story.people[s.who] and not (s.kind == "photo" and s.who == "place") then bad(line, 'nobody is called "%s"%s', s.who, near(s.who, story.people)) end
    if s.kind and s.kind ~= "?" and not s.text then bad(line, 'the step "%s" says nothing: write what the player reads', s.label) end
    for _, k in ipairs(NEEDS[s.kind] or {}) do if not s[k] then bad(line, 'the step "%s" needs a line "%s:"', s.label, k) end end
    for _, k in ipairs({"next", "seen", "lost", "won", "failed", "dead"}) do target(line, s[k]) end
    if s.finds then if not story.clues[s.finds] then bad(line, 'there is no clue "%s"', s.finds) else given[s.finds] = true end end
    if s.kind == "talk" or s.kind == "choose" then
      local free = false
      if #s.answers == 0 then bad(line, 'the step "%s" has no answers', s.label) end
      for _, a in ipairs(s.answers) do
        target(a.line, a.go)
        if #a.need + #a.no == 0 then free = true end
        for _, k in ipairs(a.gives) do if not story.clues[k] then bad(a.line, 'there is no clue "%s"', k) else given[k] = true end end
        for _, l in ipairs({a.need, a.no}) do for _, k in ipairs(l) do if not facts[k] then bad(a.line, 'nobody knows "%s": neither a clue nor an odd', k) end end end
      end
      if #s.answers > 0 and not free then bad(line, 'the step "%s" needs one answer without "if", else somebody could stand there and have nothing to say', s.label) end
    end
    for name in (s.text or ""):gmatch("{([^}]*)}") do if not story.places[name] then bad(s.textLine, "{%s} is no place of this story", name) end end
  end
  for _, s in ipairs(story.order) do if s.kind == "?" and s.finds then given[s.finds] = true end end
  for name, c in pairs(story.clues) do if not given[name] and not c.known then bad(c.line, 'nobody ever finds the clue "%s"', name) end end
  if #faults == 0 then                            -- only a story that holds together can be walked
    local w = M.walk(story)
    for _, s in ipairs(story.order) do
      if not w.steps[s.label] then bad(s.line, 'nothing leads to the step "%s"', s.label)
      elseif w.stuck[s.label] then bad(s.line, 'from the step "%s" there is no way to an end', s.label) end
    end
    if next(w.ends) == nil then bad(no, "the story has no end that can be reached") end
    if w.much then bad(1, "the story has more ways than can be walked: use fewer clues") end
  end
  table.sort(faults, function(a, b) if a.line ~= b.line then return a.line < b.line end return a.text < b.text end)
  return #faults == 0 and story or nil, faults
end

-- ---------------------------------------------------------------- the ways through it
function M.add(story, has, name)                  -- a clue comes in; answers the questions that follow from it
  if not name or has[name] then return {} end
  has[name] = true
  local new = {}
  for _, o in ipairs(story.odds) do if has[o.a] and has[o.b] and not has[o.id] then has[o.id] = true; new[#new + 1] = o end end
  return new
end
function M.open(step, has)
  local out = {}
  for _, a in ipairs(step.answers) do
    local fits = true
    for _, k in ipairs(a.need) do fits = fits and has[k] == true end
    for _, k in ipairs(a.no) do fits = fits and not has[k] end
    if fits then out[#out + 1] = a end
  end
  return out
end
function M.ways(step, has)                        -- {{go, gives = {clue, ...}}, ...}
  if step.kind == "end" then return {} end
  if step.kind == "talk" or step.kind == "choose" then
    local out = {}
    for _, a in ipairs(M.open(step, has)) do out[#out + 1] = {go = a.go, gives = a.gives} end
    return out
  end
  local out = {{go = step.next or step.won, gives = {step.finds}}}
  for _, k in ipairs({"seen", "lost", "failed", "dead"}) do if step[k] then out[#out + 1] = {go = step[k], gives = {}} end end
  return out
end
function M.walk(story)
  local out = {ends = {}, steps = {}, stuck = {}, longest = 0, states = 0}
  local function key(label, has) local l = {}; for k in pairs(has) do l[#l + 1] = k end; table.sort(l); return label .. "|" .. table.concat(l, ",") end
  local list, seen, from = {}, {}, {}             -- from: key -> the keys that lead to it
  for mix = 0, 2 ^ #story.known - 1 do            -- with every mix of what may be known from before
    local first = {label = story.order[1].label, has = {}, far = 1}
    for i, name in ipairs(story.known) do if mix // 2 ^ (i - 1) % 2 == 1 then M.add(story, first.has, name) end end
    local k = key(first.label, first.has)
    if not seen[k] then list[#list + 1] = first; seen[k] = first end
  end
  local at = 1
  while list[at] do
    local s = list[at]
    at = at + 1
    out.states = out.states + 1
    if out.states > 20000 then out.much = true break end
    out.longest = math.max(out.longest, s.far)
    local step, mine = story.steps[s.label], key(s.label, s.has)
    out.steps[s.label] = true
    if step.kind == "end" then out.ends[s.label] = true; s.ends = true end
    for _, w in ipairs(M.ways(step, s.has)) do
      local has = {}
      for k in pairs(s.has) do has[k] = true end
      for _, g in ipairs(w.gives) do M.add(story, has, g) end
      local k = key(w.go, has)
      if not seen[k] then seen[k] = {label = w.go, has = has, far = s.far + 1}; list[#list + 1] = seen[k] end
      from[k] = from[k] or {}
      table.insert(from[k], mine)
    end
  end
  local good, i = {}, 1                           -- backwards from the ends: who gets there
  for k, s in pairs(seen) do if s.ends then good[#good + 1] = k end end
  while good[i] do
    for _, k in ipairs(from[good[i]] or {}) do if not seen[k].ends then seen[k].ends = true; good[#good + 1] = k end end
    i = i + 1
  end
  for _, s in pairs(seen) do if not s.ends then out.stuck[s.label] = true end end
  return out
end

-- ---------------------------------------------------------------- other languages: "English => translation", a line each
function M.words(text, story)
  local out, faults, no = {}, {}, 0
  local function bad(line, ...) faults[#faults + 1] = {line = line, text = string.format(...)} end
  for raw in ((text or "") .. "\n"):gsub("^\239\187\191", ""):gmatch("(.-)\r?\n") do
    no = no + 1
    local line = trim(raw)
    if line ~= "" and line:sub(1, 1) ~= "#" then
      local a, b = line:match("^(.-) => (.+)$")
      if not a or a == "" then bad(no, "a line is written: the English text, an arrow (=>) between two spaces, the translation") else out[a] = {text = b, line = no} end
    end
  end
  if story then
    local wanted = {}
    for _, t in ipairs(story.texts) do
      wanted[t.text] = true
      local w = out[t.text]
      if not w then if not t.told then bad(0, "no translation for line %d of the story: %s", t.line, quote(t.text)) end
      else
        if #w.text > t.most then bad(w.line, "this translation is %d bytes too long (at most %d)", #w.text - t.most, t.most) end
        for gap in t.text:gmatch("{[^}]*}") do if not w.text:find(gap, 1, true) then bad(w.line, "the translation lost %s", gap) end end
      end
    end
    for a, w in pairs(out) do if not wanted[a] then bad(w.line, "the story has no such text: %s", quote(a)) end end
  end
  table.sort(faults, function(a, b) return a.line < b.line end)
  local plain = {}
  for a, w in pairs(out) do plain[a] = w.text end
  return plain, faults
end
return M
