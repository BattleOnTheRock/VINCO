-- The rules of a conversation: reads what people say from text files and picks the line that fits best. Plain Lua without a call
-- of the game. VINCO, PolyForm Noncommercial 1.0.0. The line with the
-- most conditions fulfilled is said.
--
-- The text files:
--   # a note
--   @weather                                     a moment: everything below belongs to it, until the next @
--                                                (@weather new: instead of what other files say there, not besides it)
--   > Nice talking to you | -> bye               an answer the player can always give here (it stands before the first line)
--   rain | Three weeks of this. Three! | mood+1  when it is true | what they say | what it does
--     > At least it's warm | mood+1              an answer to the line above; without one the moment's answers are offered
--     >~ [night] And at this hour | -> late      ~ one of several, two of them at a time; [ ] when it is offered at all
-- When it is true: words with a space between them, all of them have to be; ! turns one round, a/b is one or the other, * is
-- always, and numbers are compared: mood>=2. Among the lines that are true the one with the weightiest words wins, those that
-- were not said lately first.
-- What it does: mood+1 mood-2 fear+1 patience-1, say=greet (the game's own voice), do=leave (what they do, see talk.lua; two at
-- once: do=arms+crowd), set=word (true for this person from then on; two: set=named+warned), event=name (tells other mods), what=insult (the name of the deed for other mods),
-- right=$20 (shown beside an answer), once, danger (shown red), forgive (what you did to them is no longer held against you),
-- end (the conversation is over with it),
-- -> moment (what comes next) or, when do= can fail, -> moment / other.
-- A moment without lines is a list of answers: what was said last stays on the panel.

local M = {}
M.URGENT = 4                                       -- a word of this weight cannot wait: nothing else is said instead

local function trim(s) return (s:gsub("^%s+", ""):gsub("%s+$", "")) end
local function words(s) local t = {}; for w in s:gmatch("%S+") do t[#t + 1] = w end return t end

local CHANGE = {mood = true, fear = true, patience = true}
local VALUE = {say = true, ["do"] = true, set = true, event = true, right = true, what = true}
local FLAG = {once = true, danger = true, forgive = true, ["end"] = true}

-- "rain !night tourist/beach mood>=2" -> a list, or nil and what is wrong
local function conditions(s)
  local out = {}
  if s == "*" or s == "" then return out end
  for _, w in ipairs(words(s)) do
    local name, op, number = w:match("^([%a_][%w_]*)([<>=]=?)(%-?%d+)$")
    if name then
      if op ~= ">=" and op ~= "<=" and op ~= ">" and op ~= "<" and op ~= "=" then return nil, "cannot read " .. w end
      out[#out + 1] = {name = name, op = op, number = tonumber(number)}
    else
      local no, list = w:match("^(!?)([%w_/]+)$")
      if not list or list:find("^/") or list:find("/$") or list:find("//", 1, true) then return nil, "cannot read " .. w end
      local c = {no = no == "!", any = {}}
      for one in list:gmatch("[^/]+") do c.any[#c.any + 1] = one end
      out[#out + 1] = c
    end
  end
  return out
end
local function effects(s)
  local out, bad = {}, nil
  local rest = s:gsub("%->%s*([%w_]+)%s*/%s*([%w_]+)", function(a, b) out.go, out.other = a, b return " " end)
  rest = rest:gsub("%->%s*([%w_]+)", function(a) out.go = a return " " end)
  for _, w in ipairs(words(rest)) do
    local name, by = w:match("^(%l+)([+-]%d+)$")
    local key, value = w:match("^(%l+)=(.+)$")
    if name and CHANGE[name] then out[name] = tonumber(by)
    elseif key and VALUE[key] then out[key] = value
    elseif FLAG[w] then out[w] = true
    else bad = bad or "cannot read " .. w end
  end
  if bad then return nil, bad end
  return out
end

function M.new()
  local book = {moments = {}, order = {}, problems = {}, count = 0}
  local function problem(from, number, text)
    if #book.problems < 60 then book.problems[#book.problems + 1] = from .. (number and ", line " .. number or "") .. ": " .. text end
  end
  -- Adds a file's lines. FROM is its name: drop(from) takes them out again.
  function book.read(text, from)
    local moment, line, number, last = nil, nil, 0, false
    for raw in (text:gsub("\r", "") .. "\n"):gmatch("(.-)\n") do
      number = number + 1
      local s = trim(raw:gsub("^\239\187\191", ""))
      local lead = s:sub(1, 1)
      if s == "" or lead == "#" then                -- a gap, a note
      elseif lead == "@" then
        local name, anew = s:match("^@([%a_][%w_]*)%s*(%a*)$")
        line = nil
        if not name or anew ~= "" and anew ~= "new" then problem(from, number, "a moment is @ and one word"); moment = nil
        else
          moment = book.moments[name]
          if not moment then
            moment = {name = name, lines = {}, answers = {}}
            book.moments[name], book.order[#book.order + 1] = moment, name
          elseif anew == "new" then moment.lines, moment.answers = {}, {} end
        end
      elseif not moment then problem(from, number, "stands before the first @moment")
      elseif lead == ">" then
        local some, body = s:match("^>(~?)%s*(.*)$")
        local cond, more = body:match("^%[([^%]]*)%]%s*(.*)$")
        if cond then body = more end
        local said, fx = body:match("^([^|]*)|?(.*)$")
        said = trim(said)
        local when, w1 = conditions(trim(cond or "*"))
        local what, w2 = effects(trim(fx or ""))
        if said == "" then problem(from, number, "an answer without a text")
        elseif not when or not what then problem(from, number, w1 or w2)
        elseif last == "bad" then                   -- it answers a line that was left out
        else
          local a = {text = said, when = when, fx = what, some = some == "~", from = from, number = number}
          local to = line and line.answers or moment.answers
          to[#to + 1] = a
        end
      else
        local cond, said, fx = s:match("^([^|]*)|([^|]*)|?(.*)$")
        local when, w1 = conditions(trim(cond or ""))
        local what, w2 = effects(trim(fx or ""))
        said = trim(said or "")
        last = "bad"
        if not cond then problem(from, number, "it needs: when | what they say | what it does")
        elseif trim(cond) == "" then problem(from, number, "when is it said? * is always")
        elseif said == "" then problem(from, number, "a line without a text")
        elseif not when or not what then problem(from, number, w1 or w2)
        else
          line, last = {text = said, when = when, fx = what, answers = {}, from = from, number = number}, false
          moment.lines[#moment.lines + 1] = line
          book.count = book.count + 1
        end
      end
      if lead == "@" then last = false end
    end
  end
  -- Looks everything over once all files are in: words nobody knows, moments that are not there. What is wrong is left out and
  -- told. KNOWN: word -> weight; ACTS: what do= can be (the part before a colon); FILLS: what can stand in { }.
  function book.check(known, acts, fills)
    local set = {}
    local function each(fn)
      for _, name in ipairs(book.order) do
        local m = book.moments[name]
        for _, a in ipairs(m.answers) do fn(a, m) end
        for _, l in ipairs(m.lines) do fn(l, m); for _, a in ipairs(l.answers) do fn(a, m, l) end end
      end
    end
    each(function(x) for w in (x.fx.set or ""):gmatch("[^+]+") do set[w] = true end end)
    book.set = set
    local function wrong(x)
      x.weight, x.urgent = 0, false
      for _, c in ipairs(x.when) do
        local most = 0
        for _, w in ipairs(c.any or {c.name}) do
          if not known[w] and not set[w] then return "nobody knows the word " .. w end
          most = math.max(most, known[w] or 3)
        end
        x.weight = x.weight + (c.no and 0.5 or most)
        x.urgent = x.urgent or not c.no and most >= M.URGENT
      end
      local d = x.fx["do"]
      for act in (d or ""):gmatch("[^+]+") do
        if acts and not acts[act:match("^[%a_]+") or act] then return "nobody can do " .. act end
      end
      for _, to in ipairs({x.fx.go or "end", x.fx.other or "end"}) do
        if to ~= "end" and to ~= "back" and not book.moments[to] then return "no moment is called " .. to end
      end
      for f in x.text:gmatch("{([^}]*)}") do if fills and not fills[f] then return "nothing fills {" .. f .. "}" end end
    end
    local function sift(list)
      for i = #list, 1, -1 do
        local why = wrong(list[i])
        if why then problem(list[i].from, list[i].number, why); table.remove(list, i) end
      end
    end
    local again
    repeat                                          -- a moment that lost everything takes with it what leads there
      again = false
      for i = #book.order, 1, -1 do
        local m = book.moments[book.order[i]]
        sift(m.answers); sift(m.lines)
        for _, l in ipairs(m.lines) do sift(l.answers) end
        if #m.answers == 0 and #m.lines == 0 then book.moments[book.order[i]] = nil; table.remove(book.order, i); again = true end
      end
    until not again
    book.count = 0
    for _, m in pairs(book.moments) do book.count = book.count + #m.lines end
  end
  function book.drop(from)                          -- one mod's lines go again
    for i = #book.order, 1, -1 do
      local m = book.moments[book.order[i]]
      for _, list in ipairs({m.answers, m.lines}) do
        for k = #list, 1, -1 do if list[k].from == from then table.remove(list, k) end end
      end
      for _, l in ipairs(m.lines) do for k = #l.answers, 1, -1 do if l.answers[k].from == from then table.remove(l.answers, k) end end end
      if #m.answers == 0 and #m.lines == 0 then book.moments[book.order[i]] = nil; table.remove(book.order, i) end
    end
  end
  return book
end

-- ---------------------------------------------------------------------------------------------------- what is true, what fits
-- FACTS: word -> true or a number.
function M.holds(when, facts)
  for _, c in ipairs(when) do
    if c.op then
      local v = facts[c.name]
      v = v == true and 1 or tonumber(v) or 0
      local ok = c.op == ">=" and v >= c.number or c.op == "<=" and v <= c.number or c.op == ">" and v > c.number or c.op == "<" and v < c.number or c.op == "=" and v == c.number
      if not ok then return false end
    else
      local any = false
      for _, w in ipairs(c.any) do local v = facts[w]; if v and v ~= 0 then any = true break end end
      if any == c.no then return false end
    end
  end
  return true
end
-- The line for this moment, or nil. SAID(line): how long ago it was said (a number, the larger the longer), nil: never or
-- long enough ago. RANDOM: math.random, or the test's own. What cannot wait (blood, a gun, what you just did to them) comes
-- before everything else, also when it was said before.
function M.pick(lines, facts, said, random)
  random = random or math.random
  local list, urgent = {}, false
  for _, l in ipairs(lines) do
    if M.holds(l.when, facts) then list[#list + 1] = l; urgent = urgent or l.urgent end
  end
  local fresh, old, oldest, best = {}, nil, -1, 0
  for _, l in ipairs(list) do
    if l.urgent or not urgent then
      local ago = said and said(l)
      if not ago then fresh[#fresh + 1] = l; best = math.max(best, l.weight)
      elseif ago > oldest then old, oldest = l, ago end
    end
  end
  if #fresh == 0 then return old end
  local wide = not urgent and best > 0 and random() < 0.35           -- not every tourist talks of the beach
  local pool = {}
  for _, l in ipairs(fresh) do if wide or l.weight >= best - 0.5 then pool[#pool + 1] = l end end
  return pool[random(#pool)]
end
-- The answers to offer, at most nine: ALL of a moment or of a line. USED(answer): given to this person before. Of the ones with
-- a ~ two at a time, new ones first, the ones that fit best before the others.
function M.offer(all, facts, used, random, some)
  random = random or math.random
  local out, maybe, at = {}, {}, nil
  for _, a in ipairs(all) do
    if M.holds(a.when, facts) and not (a.fx.once and used and used(a)) then
      if a.some then
        at = at or #out + 1
        maybe[#maybe + 1] = {a = a, rank = (used and used(a) and -100 or 0) + math.min(a.weight, 6) + random() * 4}
      else out[#out + 1] = a end
    end
  end
  table.sort(maybe, function(x, y) return x.rank > y.rank end)
  for i = math.min(#maybe, some or 2), 1, -1 do table.insert(out, at, maybe[i].a) end
  while #out > 9 do table.remove(out, #out - 1) end                  -- the last one is the way out
  return out
end

return M
