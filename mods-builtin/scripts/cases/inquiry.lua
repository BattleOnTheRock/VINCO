-- Cases, the words of 0.5.0: facts with a source, suspects, two facts laid beside each other, and steps that are played with the head
-- (examine, read, watch, knock, question, accuse). howto.txt explains them to those who write stories.
-- story.lua stays as it is, because Strange Leonida reads its riddles with the same file: each new line is handed to it as an old line that
-- says as much, on the same line of the file. So its checks and its line numbers hold for the new words, too, and what a line really means
-- comes back into the story afterwards. A file without a new word goes through story.lua untouched.
--   M = load(vh.read_file("inquiry.lua"), "=inquiry")()(M)     M: what story.lua answered. The same table, and it knows more:
--   M.read(text)            also the new words. M.trust = true: a story that was walked before (ours, by the tests) is not walked again
--   M.walk(story)           every way with every mix of facts, in whole numbers instead of tables. A story with a board has more mixes than
--                           anybody can count: of two situations in the same step only the one that knows more is followed then, because
--                           whoever knows more can do everything the other can. Only what an "if not" asks for is held apart
--   M.open(step, has)       the answers there are now, also of the steps that make theirs out of what is known
--   M.lay(story, has, a, b) two facts beside each other: the conclusion, or nil and "known", "same" or "nothing"
--   M.source(story, name, label), M.trust_in(story, has, name)     where a fact comes from, and how far it can be trusted
--   M.short(text)           a fact in a few words, for an answer
-- A story has besides: things, facts, lays, suspects (a list, by name as well), blanks; an end may have later = {who, days, text}.
return function(M)
  local readOld, walkOld, waysOld, openOld = M.read, M.walk, M.ways, M.open
  local MOST = M.MOST
  local MY = {things = 6, suspects = 4, looks = 6, lines = 5, doors = 4, asks = 7, lays = 12, name = 40, days = 60, states = 6000}
  local KINDS = {examine = "examine bar", read = "read 2 lines", watch = "watch bar for nico, 60 s", knock = "knock home", question = "question nico at home", accuse = "accuse"}
  local LINES = {                                  -- how the lines of these steps are written
    examine = "look floor, The floor: What is to be seen. -> clue prints", read = "line 02:05, gas station, 14 dollars -> clue receipt", knock = "door old_woman: What she says. -> clue van",
    question = "on receipt, What you say to them: What they answer. -> clue affair", accuse = "nico: photo + receipt -> caught",
  }
  local SURE = {certain = 3, likely = 2, doubtful = 1}
  local DOOR = "Somebody from next door"
  M.walk0 = walkOld                                -- for the test that holds both against each other
  local function trim(s) return (s:gsub("^%s+", ""):gsub("%s+$", "")) end
  local function quote(s) return '"' .. (#s > 40 and s:sub(1, 37) .. "..." or s) .. '"' end

  -- ---------------------------------------------------------------- the new lines out, old ones that say as much in
  local function translate(text)
    local x = {steps = {}, order = {}, things = {}, facts = {}, lays = {}, suspects = {}, blanks = {}, later = {}, wary = {}, texts = {}, own = {}, kindLines = {}}
    local faults, out, no = {}, {}, 0
    local names = {person = {}, place = {}, clue = {}, known = {}, blank = {}}      -- what the head has, for the checks at the end
    local checks, blanks = {}, 0                   -- {line, kind, name}
    local label, step, plain                       -- the step we are in; its new kind; its old one
    local function bad(line, ...) faults[#faults + 1] = {line = line, text = string.format(...)} end
    local function say(line, s, most, what)
      if s == "" then bad(line, "%s is empty", what) end
      if #s > most then bad(line, "%s is %d bytes too long (at most %d)", what, #s - most, most) end
      if s:find("|", 1, true) then bad(line, "%s has a | in it", what) end
      if s:find(" => ", 1, true) then bad(line, "%s has an arrow (=>) in it, which divides the languages", what) end
      x.texts[#x.texts + 1] = {line = line, text = s, most = most}
      for gap in s:gmatch("{([^}]*)}") do checks[#checks + 1] = {line, "gap", gap} end
      return s
    end
    local function want(line, kind, name) checks[#checks + 1] = {line, kind, name} end
    local function mods(line, rest, spoils)        -- what stands behind an arrow; answers it once for us and once for story.lua
      local o, old = {need = {}, no = {}, gives = {}, spoils = {}, line = line}, ""
      for part in (rest or ""):gmatch("[^,]+") do
        part = trim(part)
        local hasNot, has, clue, gone = part:match("^if%s+not%s+([%w_]+)$"), part:match("^if%s+([%w_]+)$"), part:match("^clue%s+([%w_]+)$"), spoils and part:match("^spoils%s+([%w_]+)$")
        if gone then o.spoils[#o.spoils + 1] = gone
        elseif hasNot then o.no[#o.no + 1] = hasNot; old = old .. ", if not " .. hasNot
        elseif has then o.need[#o.need + 1] = has; old = old .. ", if " .. has
        elseif clue then o.gives[#o.gives + 1] = clue; old = old .. ", clue " .. clue
        else bad(line, 'behind the arrow there may be "clue photo", "if photo"%s, not %s', spoils and ', "if not photo" and "spoils floor"' or ' and "if not photo"', quote(part)) end
      end
      return o, old
    end
    local function answer(line, to, old) x.own[line] = true; out[line] = "- x -> " .. (to:match("^[%w_]+$") and to or "?") .. (old or "") end

    local function head(line)
      local word, value = line:match("^(%a+)%s*:%s*(.*)$")
      local kind, name, rest = line:match("^(%a+)%s+([%w_]+)%s*:%s*(.*)$")
      if names[kind] then names[kind][name] = true end
      if kind == "clue" or kind == "known" then for gap in rest:gmatch("{([^}]*)}") do want(no, "gap", gap) end end
      if word == "fit" or word == "lie" then       -- like odd, but the player has to lay the two beside each other
        x.lays[no] = word
        out[no] = "odd: " .. value
        if not value:match("^[%w_]+%s*%+%s*[%w_]+%s*=%s*[%w_]+%s*:%s*.+$") then
          bad(no, "two facts for the board are written: %s: %s", word, word == "fit" and "photo + receipt = away: Then he was across town." or "says + receipt = lied: He was not at home.")
          out[no] = "#"
        end
        return
      end
      local cond
      if not kind then kind, name, cond, rest = line:match("^(%a+)%s+([%w_]+)%s+if%s+([%w_]+)%s*:%s*(.*)$") end
      if kind == "blank" then
        blanks = blanks + 1
        x.blanks[name] = rest
        out[no], x.own[no] = "place " .. name .. ": at 0 0 0, " .. (rest ~= "" and rest:sub(1, MOST.name) or "x"), true
        if rest == "" then bad(no, "a blank is written: blank area: what stands there in a test") end
      elseif kind == "thing" then
        out[no] = "#"
        if x.things[name] then bad(no, 'the thing "%s" is there twice', name) end
        x.things[name] = {name = say(no, rest, MOST.name, "the name of the thing"), line = no}
        x.things.n = (x.things.n or 0) + 1
        if x.things.n == MY.things + 1 then bad(no, "more than %d things", MY.things) end
      elseif kind == "fact" then
        out[no] = "#"
        if x.facts[name] then bad(no, 'the fact "%s" is there twice', name) end
        local f = {about = {}, line = no}
        x.facts[name] = f
        want(no, "clue", name)
        for part in rest:gmatch("[^,]+") do
          part = trim(part)
          local how, where = part:match("^(%a+)%s+at%s+([%w_]+)$")
          local who, about = part:match("^said%s+by%s+([%w_]+)$"), part:match("^about%s+(.+)$")
          if how == "found" or how == "seen" then f.how, f.place = how, where; want(no, "place", where)
          elseif who then f.how, f.who = "said", who; want(no, "person", who)
          elseif SURE[part] then f.sure = part
          elseif about then for w in about:gmatch("[%w_]+") do f.about[#f.about + 1] = w; want(no, "any", w) end
          else bad(no, 'a fact is written: fact photo: found at bar, certain, about nico jacket. It is "found at", "seen at" or "said by", and certain, likely or doubtful, not %s', quote(part)) end
        end
      elseif kind == "suspect" or kind == "chance" or kind == "alibi" then
        out[no] = "#"
        want(no, "person", name)
        local s = x.suspects[name]
        if not s then s = {name = name, line = no}; x.suspects[name] = s; x.suspects[#x.suspects + 1] = s end
        if s[kind] then bad(no, 'the line "%s %s" is there twice', kind, name) end
        if cond then want(no, "fact", cond) end
        if kind == "alibi" then
          s.alibi = {clue = rest, need = cond}
          if rest:match("^[%w_]+$") then want(no, "clue", rest) else bad(no, "an alibi names the clue that is their story: alibi %s: nico_says", name) end
        else s[kind] = {text = say(no, rest, MOST.clue, kind == "suspect" and "the reason" or "the chance"), need = cond, line = no} end
      end
    end

    local function begins(line)                    -- the first line of a step
      local word = line:match("^[%w_]+") or ""
      if word == "follow" and line:match(",%s*wary$") then x.wary[label], out[no] = true, (line:gsub("%s*,%s*wary$", "")) end
      if not KINDS[word] then
        plain = word
        for k in pairs(KINDS) do if #word > 3 and word:sub(1, 3) == k:sub(1, 3) then x.near = x.near or {}; x.near[no] = k end end
        return
      end
      step = {kind = word, line = no, label = label, parts = {}}
      x.steps[label], x.kindLines[no] = step, word
      x.order[#x.order + 1] = step
      out[no] = "choose"
      local ok = true
      if word == "examine" or word == "knock" then
        step.place = line:match("^%a+%s+([%w_]+)$")
        ok = step.place ~= nil
        if ok then want(no, "place", step.place) end
      elseif word == "read" then
        step.picks = tonumber(line:match("^read%s+(%d+)%s+lines?$"))
        ok = step.picks ~= nil
        if ok and (step.picks < 1 or step.picks > MY.lines) then bad(no, "one to %d lines can be noted", MY.lines) end
      elseif word == "question" then
        step.who, step.place = line:match("^question%s+([%w_]+)%s+at%s+([%w_]+)$")
        ok = step.who ~= nil
        if ok then out[no] = "talk " .. step.who .. " at " .. step.place end
      elseif word == "watch" then
        local rest
        step.place, step.who, step.seconds, rest = line:match("^watch%s+([%w_]+)%s+for%s+([%w_]+)%s*,%s*(%d+)%s*s(.*)$")
        step.seconds = tonumber(step.seconds)
        step.with = rest and rest:match("^%s*,%s*with%s+([%w_]+)$")
        ok = step.place ~= nil and (rest == "" or step.with ~= nil)
        if ok then
          out[no] = "drive " .. step.place .. " with " .. step.who
          if step.with then want(no, "person", step.with) end
          if step.seconds < 20 or step.seconds > 180 then bad(no, "watch a door for 20 to 180 seconds") end
        end
      elseif line ~= "accuse" then ok = false end
      if not ok then step.broken = true; bad(no, "this step is written: %s", KINDS[word]) end
    end

    local function inside(line)                    -- a line of a new step
      local kind = step.kind
      local word, value = line:match("^(%l+)%s*:%s*(.*)$")
      local function name(key, optional)           -- "next: step"
        if step[key] then bad(no, '"%s" is there twice in this step', word) end
        step[key] = value
        if not value:match("^[%w_]+$") then bad(no, '"%s" wants one name', word); step[key] = nil; out[no] = "#" return end
        answer(no, value)
        step.free = step.free or not optional
      end
      if kind == "watch" and step.broken then if word then out[no] = "#" end return end
      if kind == "watch" then if word == "missed" then out[no] = "failed: " .. value end return end
      if word == "next" and kind ~= "accuse" then return name("next") end
      if kind == "question" and word == "shut" or kind == "accuse" and (word == "weak" or word == "later") then return name(word, true) end
      if kind == "question" and word == "patience" then
        out[no], step.patience = "#", tonumber(value)
        if not step.patience or step.patience < 1 or step.patience > 5 then bad(no, "patience is a number from 1 to 5: so many questions that lead nowhere") end
        return
      end
      if kind == "knock" and word == "hours" then
        out[no] = "#"
        local a, b = value:match("^(%d+)%s+to%s+(%d+)$")
        a, b = tonumber(a), tonumber(b)
        step.hours = {a or 0, b or 24}
        if not a or a > 24 or b > 24 or a == b then bad(no, "hours are written: hours: 17 to 21") end
        return
      end
      local before, rest = line:match("^(.-)%s*%->%s*(.+)$")
      local body = before or line
      if kind == "accuse" then
        local who = body:match("^([%w_]+)%s*:")
        if not who or not rest then return end
        local needs, go, more = {}, rest:match("^([%w_]+)%s*,?%s*(.*)$")
        for w in body:match(":%s*(.*)$"):gmatch("[^%+]+") do needs[#needs + 1] = trim(w) end
        local o, old = mods(no, more or "")
        for _, k in ipairs(needs) do if k:match("^[%w_]+$") then old = old .. ", if " .. k else bad(no, "facts that carry it are written: nico: photo + receipt -> caught") end end
        o.who, o.needs, o.go = who, needs, go
        want(no, "person", who)
        step.parts[#step.parts + 1] = o
        return answer(no, go or "?", old)
      end
      local first = ({examine = "look", read = "line", knock = "door", question = "on"})[kind]
      if body:match("^(%a+)%s") ~= first then
        if body:match("^%l+%s+[%w_]+[^:]*:") and rest then bad(no, "a line of this step is written: %s", LINES[kind]); out[no] = "#" end
        return
      end
      body = trim(body:sub(#first + 1))
      local o, old = mods(no, rest, kind == "examine")
      if kind == "read" then o.text = say(no, body, MOST.answer, "the line")
      elseif kind == "knock" then
        o.look, o.text = body:match("^([%w_]+)%s*:%s*(.*)$")
        if o.look and not M.LOOKS[o.look] then bad(no, 'nobody looks like "%s": howto.txt has the list', o.look) end
        if o.text then say(no, o.text, MOST.text, "what they say") end
      else                                         -- look id, name: text; on fact, what you say: text
        o.id, o.name, o.text = body:match("^([%w_]+)%s*,%s*(.-)%s*:%s+(.*)$")
        if o.id then say(no, o.name, kind == "question" and MOST.answer or MY.name, kind == "question" and "what you say" or "the name"); say(no, o.text, MOST.text, "the text") end
        if o.id and kind == "question" then old = old .. ", if " .. o.id end
      end
      if not o.text then bad(no, "a line of this step is written: %s", LINES[kind]); out[no] = "#" return end
      step.parts[#step.parts + 1] = o
      answer(no, label, old)
    end

    for raw in (text .. "\n"):gmatch("(.-)\r?\n") do
      no = no + 1
      out[no] = raw
      local line = trim((raw:gsub("^\239\187\191", "")))
      if line == "" or line:sub(1, 1) == "#" then goto on end
      if line:match("^%[.*%]$") then label, step, plain = trim(line:sub(2, -2)), nil, nil
      elseif not label then head(line)
      elseif not step and not plain then begins(line)
      elseif step then inside(line)
      elseif line:match("^later%s*:") then
        out[no] = "#"
        local who, days, t = line:match("^later%s*:%s*([%w_]+)%s*,%s*(%d+)%s*d?a?y?s?%s*,%s*(.+)$")
        if plain ~= "end" then bad(no, '"later" stands under "end" and "accuse" only')
        elseif not who then bad(no, "later is written: later: rosa, 3 days, What she says when she turns up.")
        elseif x.later[label] then bad(no, '"later" is there twice in this step')
        else
          x.later[label] = {who = who, days = tonumber(days), text = say(no, t, MOST.text, "what they say")}
          want(no, "person", who)
          if x.later[label].days < 1 or x.later[label].days > MY.days then bad(no, "somebody turns up after 1 to %d days", MY.days) end
        end
      end
      ::on::
    end

    -- what story.lua cannot check, because it never saw the line
    local SAID = {person = 'nobody is called "%s"', place = 'there is no place "%s"', clue = 'there is no clue "%s"', fact = 'nobody knows "%s": neither a clue nor a conclusion', any = '"%s" is no person, no place and no thing of this story'}
    local conclusions = {}
    for i, l in ipairs(out) do local id = l:match("^%s*odd:[^=]*=%s*([%w_]+)"); if id then conclusions[id] = i end end
    for _, c in ipairs(checks) do
      local line, kind, name = c[1], c[2], c[3]
      local clue, place = names.clue[name] or names.known[name], names.place[name]
      if kind == "gap" then if not place and not names.blank[name] and x.blanks[name] == nil then bad(line, "{%s} is no place of this story", name) end
      elseif not (kind == "person" and names.person[name] or kind == "place" and place or kind == "clue" and clue or kind == "fact" and (clue or conclusions[name])
        or kind == "any" and (names.person[name] or place or x.things[name])) then bad(line, SAID[kind], name) end
    end
    if #x.suspects > 0 and (#x.suspects < 2 or #x.suspects > MY.suspects) then bad(x.suspects[1].line, "there are two to %d suspects, not %d", MY.suspects, #x.suspects) end
    for _, s in ipairs(x.suspects) do if not s.suspect then bad(s.line, 'the line "suspect %s: ..." with the reason is missing', s.name) end end
    for _, s in ipairs(x.order) do
      local most = ({examine = MY.looks, read = MY.lines, knock = MY.doors, question = MY.asks, accuse = 12})[s.kind]
      if not s.broken and s.kind ~= "watch" then
        if #s.parts == 0 then bad(s.line, 'the step "%s" has no line like this: %s', s.label, LINES[s.kind]) end
        if #s.parts > most then bad(s.parts[most + 1].line, "more than %d of these lines", most) end
        if s.kind ~= "accuse" and not s.next then bad(s.line, 'the step "%s" needs a line "next:"', s.label) end
      end
      if s.kind == "examine" then
        local ids = {}
        for _, p in ipairs(s.parts) do if ids[p.id] then bad(p.line, '"%s" is there twice in this step', p.id) end ids[p.id] = true end
        for _, p in ipairs(s.parts) do for _, k in ipairs(p.spoils) do if not ids[k] or k == p.id then bad(p.line, 'there is nothing called "%s" to spoil in this step', k) end end end
      elseif s.kind == "accuse" and not s.broken then
        local carried, people, n = false, {}, 0
        for _, p in ipairs(s.parts) do
          carried = carried or #p.needs > 0
          if not people[p.who] then n = n + 1 end
          if people[p.who] and (people[p.who] == "wrong" or #p.needs == 0) then bad(p.line, 'one line is enough for "%s" when no fact speaks against them', p.who) end
          people[p.who] = #p.needs == 0 and "wrong" or "right"
          if #x.suspects > 0 and names.person[p.who] and not x.suspects[p.who] then bad(p.line, '"%s" is no suspect: write a line "suspect %s: ..."', p.who, p.who) end
        end
        if #s.parts > 0 and not carried then bad(s.line, "nobody can be accused with facts here: nico: photo + receipt -> caught") end
        if n > (s.later and 5 or 6) then bad(s.line, "more than %d people to accuse", s.later and 5 or 6) end
        if not s.weak then bad(s.line, 'the step "%s" needs a line "weak:": where it goes on when the facts do not carry it', s.label) end
      end
    end
    x.blankCount = blanks
    return table.concat(out, "\n"), x, faults
  end

  -- ---------------------------------------------------------------- what the lines mean, back into the story
  local function fits(o, has)
    for _, k in ipairs(o.need) do if not has[k] then return false end end
    for _, k in ipairs(o.no) do if has[k] then return false end end
    return true
  end
  local function plus(list, one) local l = {}; for i, k in ipairs(list) do l[i] = k end l[#l + 1] = one return l end
  local BUILD = {}
  function BUILD.examine(story, st, p)
    st.looks, st.next = p.parts, p.next
    st.paths = {{go = p.next}}
    for _, l in ipairs(p.parts) do l.mark = st.label .. "/" .. l.id; st.paths[#st.paths + 1] = {go = st.label, need = l.need, no = l.no, gives = l.gives} end
    st.routes = function(has)
      local out = {{go = p.next, gives = {}}}
      for _, l in ipairs(p.parts) do if not has[l.mark] and fits(l, has) then out[#out + 1] = {go = st.label, gives = plus(l.gives, l.mark), look = l} end end
      return out
    end
  end
  function BUILD.read(story, st, p)                -- a decision, line by line, until enough is noted
    st.kind, st.reads = "choose", true
    st.paths = {{go = p.next}}
    for i, l in ipairs(p.parts) do
      l.mark = st.label .. "/" .. i
      for _, to in ipairs({st.label, p.next}) do st.paths[#st.paths + 1] = {go = to, need = l.need, no = l.no, gives = l.gives} end
    end
    st.asks = function(has)
      local out, noted = {}, 0
      for _, l in ipairs(p.parts) do if has[l.mark] then noted = noted + 1 end end
      for _, l in ipairs(p.parts) do if not has[l.mark] and fits(l, has) then out[#out + 1] = {text = l.text, gives = plus(l.gives, l.mark), go = noted + 1 >= p.picks and p.next or st.label} end end
      out[#out + 1] = {text = "Put it back", gives = {}, go = p.next}
      return out
    end
  end
  local function step(story, label, line, o)       -- one that no line of the file has by itself
    o.label, o.line, o.kindLine, o.textLine, o.answers = label, line, line, line, {}
    story.steps[label] = o
    story.order[#story.order + 1] = o
    return o
  end
  function BUILD.knock(story, st, p)               -- one door after the other: somebody from each house, a few steps on
    st.hours, st.next = p.hours, p.next
    local function after(i, has)                   -- the next one who has something to say now
      for k = i + 1, #p.parts do if fits(p.parts[k], has) then return st.label .. "/" .. k end end
      return p.next
    end
    st.paths = {{go = p.next}}
    st.routes = function(has) return {{go = after(0, has), gives = {}}, {go = p.next, gives = {}}} end
    for i, d in ipairs(p.parts) do
      local label = st.label .. "/" .. i
      story.people[label] = {name = DOOR, look = d.look, line = d.line, made = true}
      story.places[label] = {name = label, kinds = {}, from = 0, to = 0, line = d.line, beside = p.place, n = i - 1, made = true}
      local paths = {{go = p.next, gives = d.gives}}
      for k = i + 1, #p.parts do paths[#paths + 1] = {go = st.label .. "/" .. k, need = p.parts[k].need, no = p.parts[k].no, gives = d.gives} end
      st.paths[#st.paths + 1] = {go = label, need = d.need, no = d.no}
      step(story, label, d.line, {kind = "talk", who = label, place = label, text = d.text, paths = paths, asks = function(has)
        local with = {}
        for k in pairs(has) do with[k] = true end
        for _, k in ipairs(d.gives) do M.add(story, with, k) end
        local on = after(i, with)
        local out = {{text = "Thank you", gives = d.gives, go = on}}
        if on ~= p.next then out[2] = {text = "Thank you, that is enough", gives = d.gives, go = p.next} end
        return out
      end})
    end
  end
  function BUILD.question(story, st, p)            -- what you know is what you can ask. Each question once; one that leads nowhere costs patience
    local limit, misses = p.patience or 2, 0
    local function asks(has)
      local out = {}
      for _, o in ipairs(p.parts) do if has[o.id] and not has[o.mark] and fits(o, has) then out[#out + 1] = {text = o.name, gives = plus(o.gives, o.mark), go = o.mark} end end
      out[#out + 1] = {text = "That is all", gives = {}, go = p.next}
      return out
    end
    local paths = {{go = p.next}}
    for _, o in ipairs(p.parts) do
      o.mark = st.label .. "/" .. o.id
      if #o.gives == 0 then misses = misses + 1 end
      paths[#paths + 1] = {go = o.mark, need = plus(o.need, o.id), no = o.no, gives = o.gives}
    end
    st.asks, st.paths, st.next = asks, paths, p.next
    for _, o in ipairs(p.parts) do
      local out = p.shut and #o.gives == 0 and misses >= limit
      step(story, o.mark, o.line, {kind = "talk", who = p.who, place = p.place, text = o.text, paths = out and plus(paths, {go = p.shut}) or paths, asks = function(has)
        local n = 0
        for _, q in ipairs(p.parts) do if #q.gives == 0 and has[q.mark] then n = n + 1 end end
        if #o.gives == 0 and n >= limit then return {{text = "Then I will go", gives = {}, go = p.shut or p.next}} end
        return asks(has)
      end})
    end
  end
  function BUILD.accuse(story, st, p)              -- first who, then what proves it. The facts have to carry it
    st.paths = p.later and {{go = p.later}} or {}
    local people = {}
    for _, o in ipairs(p.parts) do
      if not people[o.who] then people[o.who] = {}; people[#people + 1] = o.who end
      table.insert(people[o.who], o)
    end
    for _, who in ipairs(people) do
      local lines, label = people[who], st.label .. "/" .. who
      local wrong = #lines[1].needs == 0
      st.paths[#st.paths + 1] = {go = label}
      local paths = {}
      for _, o in ipairs(lines) do paths[#paths + 1] = {go = o.go, need = o.needs, gives = wrong and plus(o.gives, "wrong/" .. who) or o.gives} end
      if not wrong then paths[#paths + 1] = {go = p.weak} end
      local function result(fact, has)
        if wrong then return lines[1].go, plus(lines[1].gives, "wrong/" .. who) end
        for _, o in ipairs(lines) do
          local all, among = true, false
          for _, k in ipairs(o.needs) do all = all and has[k] == true; among = among or k == fact end
          if all and among then return o.go, o.gives end
        end
        return p.weak, {}
      end
      step(story, label, lines[1].line, {kind = "choose", text = "What proves it? One fact, and it has to be the right one.", paths = paths, accused = who, asks = function(has)
        local list, taken = {}, {}
        local function take(name)
          local c = story.clues[name] or story.said[name]
          if #list < 5 and c and has[name] and not taken[name] then taken[name] = true; list[#list + 1] = {name = name, text = c.text, line = c.line} end
        end
        local right = 0
        for _, o in ipairs(lines) do for _, k in ipairs(o.needs) do if right < 3 and has[k] and not taken[k] then take(k); right = right + 1 end end end
        local rest = {}
        for name in pairs(has) do local c = story.clues[name] or story.said[name]; if c then rest[#rest + 1] = {name = name, line = c.line, about = M.isAbout(story, name, who)} end end
        table.sort(rest, function(a, b) if a.about ~= b.about then return a.about end return a.line < b.line end)      -- first what is about them
        for _, r in ipairs(rest) do take(r.name) end
        table.sort(list, function(a, b) return a.line < b.line end)
        local out = {}
        for i, f in ipairs(list) do local go, gives = result(f.name, has); out[i] = {text = M.SHORT .. f.text, gives = gives, go = go, fact = f.name} end
        local go, gives = result(nil, has)
        out[#out + 1] = {text = "I cannot prove it", gives = gives, go = go}
        return out
      end})
    end
    st.asks = function()
      local out = {}
      for i, who in ipairs(people) do out[i] = {text = story.people[who].name, gives = {}, go = st.label .. "/" .. who} end
      if p.later then out[#out + 1] = {text = "Not yet", gives = {}, go = p.later} end
      return out
    end
  end
  local function attach(story, x)
    story.things, story.facts, story.suspects, story.blanks, story.lays, story.said, story.whole = {}, x.facts, x.suspects, x.blanks, {}, {}, true
    for k, t in pairs(x.things) do if k ~= "n" then story.things[k] = t end end
    local odds = {}
    for _, o in ipairs(story.odds) do                -- those the player lays come out of the list that answers by itself
      if x.lays[o.line] then o.kind = x.lays[o.line]; story.lays[#story.lays + 1] = o else odds[#odds + 1] = o end
      story.said[o.id] = o
    end
    story.odds = odds
    for name in pairs(x.blanks) do story.places[name] = nil end
    for i = #story.texts, 1, -1 do if x.own[story.texts[i].line] then table.remove(story.texts, i) end end
    for _, t in ipairs(x.texts) do story.texts[#story.texts + 1] = t end
    table.sort(story.texts, function(a, b) return a.line < b.line end)
    for label in pairs(x.wary) do if story.steps[label] then story.steps[label].wary = true end end
    for label, l in pairs(x.later) do if story.steps[label] then story.steps[label].later = l end end
    for _, p in ipairs(x.order) do
      local st = story.steps[p.label]
      if p.kind == "watch" then st.kind, st.seconds, st.with = "watch", p.seconds, p.with
      else st.kind, st.answers = p.kind == "examine" and "examine" or p.kind == "knock" and "knock" or p.kind == "question" and "talk" or "choose", {}; st.place = st.place or p.place; BUILD[p.kind](story, st, p) end
    end
    story.givers = {}                                -- clue -> the step that brings it first, for a board of an old save
    for _, s in ipairs(story.order) do
      local function giver(name) if name and not story.givers[name] then story.givers[name] = s.label end end
      giver(s.finds)
      for _, a in ipairs(s.answers) do for _, k in ipairs(a.gives) do giver(k) end end
      for _, l in ipairs(s.looks or {}) do for _, k in ipairs(l.gives) do giver(k) end end
      if s.asks then for _, w in ipairs(s.paths) do for _, k in ipairs(w.gives or {}) do giver(k) end end end
    end
  end

  -- ---------------------------------------------------------------- every way through it
  local function paths(st)                           -- {go, need, no, gives}: what may lead on from this step, and when
    if st.paths then return st.paths end
    if st.kind == "end" then return {} end
    if st.kind == "talk" or st.kind == "choose" then return st.answers end
    local out = {{go = st.next or st.won, gives = {st.finds}}}
    for _, k in ipairs({"seen", "lost", "failed", "dead"}) do if st[k] then out[#out + 1] = {go = st[k]} end end
    return out
  end
  local pending
  function M.walk(story)
    if M.halt then return {ends = {none = true}, steps = setmetatable({}, {__index = function() return true end}), stuck = {}} end      -- there are faults enough already
    if pending and not story.whole then attach(story, pending) end
    local out = {ends = {}, steps = {}, stuck = {}, laid = {}, longest = 0, states = 0}
    if M.trust then
      for _, s in ipairs(story.order) do out.steps[s.label] = true; if s.kind == "end" then out.ends[s.label] = true end end
      for _, o in ipairs(story.lays) do out.laid[o.id] = true end
      story.walked = out
      return out
    end
    local bits, n, at, ways, safe = {}, 0, {}, {}, {}      -- a fact is a bit, a step a number, a situation one whole number of both
    local function mask(list)
      local m = 0
      for _, k in ipairs(list or {}) do if not bits[k] then bits[k] = 1 << n; n = n + 1 end m = m | bits[k] end
      return m
    end
    for i, s in ipairs(story.order) do at[s.label] = i end
    for i, s in ipairs(story.order) do
      ways[i] = {}
      for _, w in ipairs(paths(s)) do ways[i][#ways[i] + 1] = {to = at[w.go], need = mask(w.need), no = mask(w.no), gives = mask(w.gives)} end
      safe[i] = s.kind == "end"
    end
    repeat                                           -- from here an end can always be reached, whatever is known
      local more = false
      for i in ipairs(story.order) do
        if not safe[i] then for _, w in ipairs(ways[i]) do if w.need == 0 and w.no == 0 and safe[w.to] then safe[i], more = true, true break end end end
      end
    until not more
    local odds, lays = {}, {}
    for i, o in ipairs(story.odds) do odds[i] = {need = mask({o.a, o.b}), give = mask({o.id})} end
    for i, o in ipairs(story.lays) do lays[i] = {need = mask({o.a, o.b}), give = mask({o.id}), id = o.id} end
    local function close(m) for _, o in ipairs(odds) do if m & o.need == o.need then m = m | o.give end end return m end
    local SIZE = #story.order + 1
    local starts = {}
    for mix = 0, (1 << #story.known) - 1 do          -- with every mix of what may be known from before
      local m = 0
      for i, name in ipairs(story.known) do if mix & (1 << (i - 1)) ~= 0 then m = m | mask({name}) end end
      starts[#starts + 1] = close(m)
    end
    local function visit(s) out.steps[story.order[s].label] = true; if story.order[s].kind == "end" then out.ends[story.order[s].label] = true end end
    local function on(s, m, add)                     -- everything that can be done here
      if story.order[s].kind == "end" then return end
      for _, w in ipairs(ways[s]) do if m & w.need == w.need and m & w.no == 0 then add(w.to, close(m | w.gives)) end end
      for _, o in ipairs(lays) do if m & o.need == o.need and m & o.give == 0 then out.laid[o.id] = true; add(s, m | o.give, true) end end
    end
    local list, far, seen, open, d = {}, {}, {}, {}, 1
    local function add(step, m, stays)
      local key = m * SIZE + step
      if not seen[key] then seen[key] = true; list[#list + 1] = key; far[#list] = stays and d - 1 or d end
    end
    for _, m in ipairs(starts) do add(1, m) end
    local i, many = 1, false
    while list[i] do
      local key = list[i]
      local s, m = key % SIZE, key // SIZE
      out.longest = math.max(out.longest, far[i])
      visit(s)
      if not safe[s] and story.order[s].kind ~= "end" then open[#open + 1] = key end
      d = far[i] + 1
      on(s, m, add)
      i = i + 1
      if i > MY.states then many = true break end
    end
    out.states = i - 1
    if not many then
      local good = {}
      repeat                                         -- those with a condition on every way out: does one of them lead on to an end
        local more = false
        for _, key in ipairs(open) do
          if not good[key] then
            local s, m = key % SIZE, key // SIZE
            for _, w in ipairs(ways[s]) do
              if m & w.need == w.need and m & w.no == 0 and (safe[w.to] or good[close(m | w.gives) * SIZE + w.to]) then good[key], more = true, true break end
            end
          end
        end
      until not more
      for _, key in ipairs(open) do if not good[key] then out.stuck[story.order[key % SIZE].label] = true end end
    else
      local apart = 0                                -- what an "if not" asks for
      for _, l in ipairs(ways) do for _, w in ipairs(l) do apart = apart | w.no end end
      local best, todo, count = {}, {}, 0            -- step and what is held apart -> the largest mixes; the open ones, by how much is known
      local function size(m) local c = 0; while m ~= 0 do m = m & (m - 1); c = c + 1 end return c end
      local function add2(step, m)
        local key = (m & apart) * SIZE + step
        local had = best[key] or {}
        for _, h in ipairs(had) do if h & m == m then return end end
        for k = #had, 1, -1 do if had[k] & m == had[k] then table.remove(had, k) end end
        had[#had + 1], best[key] = m, had
        local c = size(m)
        todo[c] = todo[c] or {}
        table.insert(todo[c], m * SIZE + step)
      end
      for _, m in ipairs(starts) do add2(1, m) end
      local c = 63
      while c >= 0 do
        local key = todo[c] and table.remove(todo[c])
        if not key then c = c - 1
        else
          local s, m = key % SIZE, key // SIZE
          count = count + 1
          if count > 4 * MY.states then out.much = true break end
          visit(s)
          on(s, m, add2)
          c = 63
        end
      end
      out.states = count
      for i, st in ipairs(story.order) do if out.steps[st.label] and not safe[i] then out.stuck[st.label] = true end end      -- here an end has to be in reach without an "if"
    end
    story.walked = out
    return out
  end
  function M.ways(st, has) return st.routes and st.routes(has) or waysOld(st, has) end
  function M.open(st, has) return st.asks and st.asks(has) or openOld(st, has) end

  function M.read(text)
    if type(text) ~= "string" or text == "" or #text > MOST.file then return readOld(text) end
    local plain, x, faults = translate(text)
    local answers, places, clues, lays = MOST.answers, MOST.places, MOST.facts, 0
    for _ in pairs(x.lays) do lays = lays + 1 end
    MOST.answers, MOST.places, MOST.facts = 99, places + x.blankCount, clues + math.min(lays, MY.lays)      -- what the player lays together does not count among the clues
    pending, M.halt = x, #faults > 0 or nil          -- with a fault of ours nothing is walked
    local story, old = readOld(plain)
    pending, M.halt = nil, nil
    MOST.answers, MOST.places, MOST.facts = answers, places, clues
    for _, f in ipairs(old) do
      local ours = x.kindLines[f.line] and (f.text:find('needs one answer without "if"', 1, true) or f.text:find("has no answers", 1, true))
      if not ours then
        f.text = f.text:gsub("neither a clue nor an odd", "neither a clue nor a conclusion"):gsub("wait, choose, drive, fight or end", "wait, watch, examine, read, knock, question, choose, accuse, drive, fight or end")
          :gsub("clue, known and odd", "clue, known, odd, thing, fact, fit, lie, suspect, chance, alibi and blank")
        if x.kindLines[f.line] == "watch" then f.text = f.text:gsub('"failed:"', '"missed:"') end
        if x.near and x.near[f.line] and f.text:find("a step begins with", 1, true) then f.text = f.text .. ', did you mean "' .. x.near[f.line] .. '"?' end
        faults[#faults + 1] = f
      end
    end
    if story and story.whole then
      for _, s in ipairs(story.order) do if #s.answers > answers then faults[#faults + 1] = {line = s.answers[answers + 1].line, text = "more than " .. answers .. " answers"} end end
      for _, o in ipairs(story.lays) do if not story.walked.laid[o.id] then faults[#faults + 1] = {line = o.line, text = string.format('"%s" and "%s" are never known at the same time', o.a, o.b)} end end
    end
    table.sort(faults, function(a, b) if a.line ~= b.line then return a.line < b.line end return a.text < b.text end)
    return #faults == 0 and story or nil, faults
  end

  -- ---------------------------------------------------------------- the board: where a fact comes from, and what two of them say together
  M.SHORT = "\1"                                     -- before a text: only its first words are wanted, after it was translated
  function M.short(text)
    local head = text:match("^(.-):%s")
    if head and #head >= 4 and #head <= 60 then return head end
    if #text <= 66 then return text end
    local cut = text:sub(1, 63)
    return (cut:match("^(.*)%s%S*$") or cut):gsub("[%s,;:%.]+$", "") .. " ..."
  end
  function M.isAbout(story, name, who)
    local f = story.facts[name]
    if not f then local o = story.said[name]; return o ~= nil and (M.isAbout(story, o.a, who) or M.isAbout(story, o.b, who)) end
    if f.who == who or f.place == who then return true end
    for _, k in ipairs(f.about) do if k == who then return true end end
    return false
  end
  local HOW = {talk = "said", question = "said", follow = "seen", watch = "seen", wait = "seen", photo = "seen", drive = "said"}
  function M.source(story, name, label)              -- {how = found/seen/said/read/thought, who, place}
    if story.said[name] then return {how = "thought"} end
    local f, st = story.facts[name] or {}, story.steps[label or ""] or story.steps[story.givers[name] or ""]
    if f.how then return {how = f.how, who = f.who, place = f.place or st and st.place} end
    if not st then return {how = "found"} end
    if st.reads then return {how = "read"} end
    if st.kind == "choose" then return {how = "thought"} end
    return {how = HOW[st.kind] or "found", who = HOW[st.kind] == "said" and st.who or nil, place = st.place}
  end
  function M.trust_in(story, has, name)              -- "lie", "holds", "certain", "likely" or "doubtful"
    for _, o in ipairs(story.lays) do
      if has[o.id] and (o.a == name or o.b == name) then if o.kind == "lie" then if o.a == name then return "lie" end else return "holds" end end
    end
    if story.said[name] then return "certain" end
    local f = story.facts[name]
    return f and f.sure or M.source(story, name).how == "said" and "doubtful" or "certain"
  end
  function M.lay(story, has, a, b)
    if a == b then return nil, "same" end
    for _, l in ipairs({story.lays, story.odds}) do
      for _, o in ipairs(l) do
        if o.a == a and o.b == b or o.a == b and o.b == a then
          if has[o.id] then return nil, "known" end
          if has[a] and has[b] then return o end
        end
      end
    end
    return nil, "nothing"
  end
  function M.thread(story, has)                      -- {{name, kind, facts = {clue, ...}}, ...}: what each person, place and thing has to do with it
    local out, by = {}, {}
    for name, c in pairs(story.clues) do
      if has[name] then
        local f = story.facts[name] or {about = {}}
        local names = {}
        for _, k in ipairs(f.about) do names[k] = true end
        if f.who then names[f.who] = true end
        for k in pairs(names) do
          if not by[k] then by[k] = {name = k, kind = story.people[k] and "person" or story.things[k] and "thing" or "place", facts = {}}; out[#out + 1] = by[k] end
          table.insert(by[k].facts, {name = name, line = c.line})
        end
      end
    end
    local rank = {person = 1, thing = 2, place = 3}
    table.sort(out, function(a, b) if a.kind ~= b.kind then return rank[a.kind] < rank[b.kind] end return a.name < b.name end)
    for _, t in ipairs(out) do table.sort(t.facts, function(a, b) return a.line < b.line end) for i, f in ipairs(t.facts) do t.facts[i] = f.name end end
    return out
  end
  return M
end
