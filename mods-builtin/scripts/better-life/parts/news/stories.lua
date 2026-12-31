-- City news, stories that go on over days (main.lua loads it). One story has one place in the paper and grows: what is known, a day later what
-- forensics found and what people said, then a result or silence, a week later one more line. VINCO, PolyForm Noncommercial 1.0.0.
--   where from   "crime_scene" and what belongs to it, "incident_state", "fight_over", "match_over", "storm_state", "verdict", and the deeds and
--                offences main.lua hears. What happens at one place on one day is one story; nobody has to answer, each event is enough alone
--   day by day   what comes in is due today or tomorrow, and it is printed as soon as the day has room (five lines a day, as before)
--   mistakes     every third crime is wrong in one thing at first (a number, a car, a part of town), and put right the next day
--   two papers   the same facts, told twice (presstexts.lua); what they think of you shows in how they write
return function(vh, H)
  local S, P = H.S, H.P
  local M = {}
  local FAR, MOST, KEEP, PARTS = 80, 14, 12, 12    -- metres; stories; days without anything new; parts of a story
  local GROUP = {murder = "people", shooting = "people", robbery = "people", assault = "people", violence = "people", collapse = "people", hit_and_run = "road", crash = "road", rescue = "road", arson = "fire", fire = "fire"}
  local FITS = {                                 -- a deed or an offence, and the stories it can be about
    shooting = "murder shooting violence assault robbery", ["left wounded"] = "murder shooting violence assault hit_and_run crash", robbery = "robbery", arson = "arson fire", hitrun = "hit_and_run crash",
    threat = "assault violence", bad = "murder shooting violence assault robbery",      -- bad: only with o.rough, somebody was hurt by it
  }
  local function fits(key, kind, rough) return FITS[key] ~= nil and (key ~= "bad" or rough == true) and (" " .. FITS[key] .. " "):find(" " .. kind .. " ", 1, true) ~= nil end
  local SOON = 180000                              -- ms: what you do near a scene later than this is another matter
  local since = {}                                 -- when a story began, in ticks; after a load nothing of before is joined any more
  local HELPED = {rescue = true, faint = true, good = true}
  local WEIGHT = {caught = 7, lie = 7, verdict = 7, threat = 6, series = 6, finds = 5, known = 5, yours = 5, cause = 5, on = 5, said = 4, tape = 4, picture = 4, cold = 4, warning = 4, over = 4, fix = 3, silence = 3, week = 3, after = 3, letter = 2, clear = 2}
  local PAY = {0, 60, 120, 250, 400}               -- dollars for a picture, by its mark

  local function list() local st = H.st() if type(st.stories) ~= "table" then st.stories = {} end return st.stories end
  local function may() return H.cfg("on") and H.cfg("stories") and not H.mission() end
  local function crime(s) return P.kinds[s.kind].crime == true end
  local function whole(v, most) return math.max(0, math.min(most or 99, math.floor(tonumber(v) or 0))) end
  local function place(at) if type(at) == "table" and tonumber(at.x) and tonumber(at.y) then return {x = tonumber(at.x), y = tonumber(at.y), z = tonumber(at.z) or 0} end end
  local function sentence(v) if type(v) == "string" and v ~= "" and #v <= 240 then return v end end
  local function log(text, ...) vh.log("news: story " .. string.format(text, ...)) end
  -- A store of an older version has no stories, and one that is broken loses only the broken ones.
  function M.mend()
    local l = list()
    for i = #l, 1, -1 do
      local s = l[i]
      if type(s) ~= "table" or not P.kinds[s.kind] or not tonumber(s.no) or not tonumber(s.day) then table.remove(l, i)
      else
        for _, k in ipairs({"parts", "due", "finds", "quotes", "ids"}) do if type(s[k]) ~= "table" then s[k] = {} end end
        s.side, s.last, s.area = tonumber(s.side) or 0, tonumber(s.last) or s.day, type(s.area) == "string" and s.area or "the city"
      end
    end
    local st = H.st()
    for i = #st.items, 1, -1 do local it = st.items[i] if it.story and not M.find(it.story) then table.remove(st.items, i) end end
  end
  function M.find(no) for _, s in ipairs(list()) do if s.no == no then return s end end end
  local function byId(id) if id == nil then return nil end for _, s in ipairs(list()) do if s.ids[tostring(id)] then return s end end end
  local function near(at, kind, far)             -- a story of today at this place that this can belong to
    local best, from
    for _, s in ipairs(list()) do
      if at and s.at and s.day == S.day() and GROUP[s.kind] and GROUP[s.kind] == GROUP[kind] then
        local d = S.far(at, s.at)
        if d <= (far or FAR) and (not from or d < from) then best, from = s, d end
      end
    end
    return best
  end
  local function item(s) for i, it in ipairs(H.st().items) do if it.story == s.no then return it, i end end end
  M.item = item

  -- ---------------------------------------------------------------- what they think of you
  function M.trust(paper, by)
    local st = H.st()
    if type(st.trust) ~= "table" then st.trust = {sober = 0, loud = 0} end
    st.trust[paper] = math.max(-5, math.min(5, (tonumber(st.trust[paper]) or 0) + (by or 0)))
    return st.trust[paper]
  end
  function M.manner(paper) local t = M.trust(paper) return t >= 2 and 1 or t <= -2 and -1 or 0 end

  -- ---------------------------------------------------------------- into the paper
  local function due(s, p, o)
    o = o or {}
    s.due[#s.due + 1] = {p = p, day = o.day or S.day(), f = o.f or {}, only = o.only, weight = o.weight or WEIGHT[p] or 3, big = o.big}
  end
  local function put(s, weight)                  -- its place on the page today: nil when the day is full of weightier things
    local st, day = H.st(), S.day()
    local it = item(s)
    if not it or it.day ~= day then
      if not H.room(day, weight) then return nil end
      it = item(s)                                 -- the one that had to go may have been this one
      if not it then
        st.no = st.no + 1
        it = {no = st.no, story = s.no}
        st.items[#st.items + 1] = it
      end
      it.day, it.weight, it.asked = day, 0, nil
    end
    it.hour, it.area, it.kind, it.side, it.weight = S.hour(), s.area, P.kinds[s.kind].kind, s.side, math.max(it.weight, weight)
    if s.you then it.step, it.look = s.you.step, s.you.look end
    return it
  end
  local function press(s)                        -- prints what is due; the item when something new stands there
    if s.hushed or #s.due == 0 or not may() then return nil end
    local day, now, later, top, big = S.day(), {}, {}, 0, false
    for _, d in ipairs(s.due) do
      if d.day > day then later[#later + 1] = d elseif day - d.day <= 2 then now[#now + 1], top, big = d, math.max(top, d.weight), big or d.big == true end      -- after two days it is no news any more
    end
    if #now == 0 then s.due = later return nil end
    local it = put(s, top)
    if not it then return nil end
    for _, d in ipairs(now) do
      s.parts[#s.parts + 1] = {p = d.p, day = day, hour = S.hour(), f = d.f, only = d.only, weight = d.weight}
      if d.p == "lie" then H.lied(s) end
      log("%d (%s): %s", s.no, s.kind, d.p)
    end
    while #s.parts > PARTS do table.remove(s.parts, 2) end
    s.due, s.last = later, day
    it.side = s.side
    H.save()
    if big then H.breaking(it) end
    vh.after(1000, H.headlines)
    return it
  end
  M.press = press
  local function newest(s, paper)                -- the part that stands on top: of the last day, the weightiest
    local best
    for _, x in ipairs(s.parts) do if (not paper or not x.only or x.only == paper) and (not best or x.day > best.day or x.day == best.day and x.weight >= best.weight) then best = x end end
    return best
  end
  M.newest = newest

  -- ---------------------------------------------------------------- how a story reads
  local BODY = {}
  local function many(t, n) return t[n > 1 and 2 or 1] or t[1] end
  function BODY.first(s, f, p, say)
    say(many(P.first[p][s.kind], f.dead or 0), {n = f.dead})
    if (f.dead or 0) > 0 and s.kind ~= "murder" then say(many(P.dead[p], f.dead), {n = f.dead}) end
    if (f.hurt or 0) > 0 then say(many(P.hurt[p], f.hurt), {n = f.hurt}) elseif (f.dead or 0) == 0 and (f.down or 0) > 0 then say(many(P.down[p], f.down), {n = f.down}) end
    if (f.trapped or 0) > 0 then say(many(P.stuck[p], f.trapped), {n = f.trapped}) end
    if f.gave_up then say(P.gave_up[p]) end
    if f.began == "they" and s.side < 0 then say(P.began[p]) end
    if s.side > 0 then say(P.helped[p]) elseif s.side < 0 and s.you then
      say(P.you[p][s.you.step >= 3 and 2 or 1])
      if P.nick[p] then say(P.nick[p]) end
      if P.side[p] then say(P.side[p]) end
    elseif f.tape then say(P.tape[p]) end
  end
  function BODY.finds(s, f, p, say)
    say(P.finds[p])
    for _, x in ipairs(f.list or {}) do
      if x.text and (p == "sober" or x.weak) then say(x.text) else say(P.found[p][x.what] or P.found[p].other) end      -- weak: a trace that leads nowhere is no triumph
    end
    if f.fits and s.you and s.you.step >= 1 then say(P.fits[p]) end
  end
  local function quote(text) return text and (text:find('"', 1, true) and H.tr(text) or '"' .. H.tr(text) .. '"') end      -- what somebody said, in their own words
  function BODY.said(s, f, p, say) say(P.said[p]) for _, x in ipairs(f.list or {}) do if x.officer then say(x.text) else say(quote(x.text)) end end end
  function BODY.tape(s, f, p, say) say(P.at_tape[p]) say(quote(f.text)) end
  function BODY.caught(s, f, p, say) say(p == "sober" and f.text or P.caught[p]) if f.series then say(P.series_over[p], {name = H.tr(f.series)}) end end
  function BODY.known(s, f, p, say) say(p == "sober" and f.text or P.known[p]) if s.side < 0 and s.you and s.you.step >= 1 then say(P.fits[p]) end end
  function BODY.cold(s, f, p, say) say(p == "sober" and f.text or P.cold[p]) end
  function BODY.week(s, f, p, say) say(P.week[p]) say(P.week_then[p][f.result or "open"]) end
  function BODY.fix(s, f, p, say) say(P.fix[p][f.what], {n = f.n, m = f.m}) say(P.sorry[p]) end
  function BODY.series(s, f, p, say) say(P.series[p][1], {n = f.n}) say(P.series[p][2], {name = H.tr(f.name)}) end
  function BODY.verdict(s, f, p, say)
    if p == "loud" then say(P.verdict.loud[f.result == "free" and "free" or f.result == "prison" and "prison" or "other"]) else say(H.verdict(f.result), {sum = "$" .. (f.sum or 0)}, true) end
    say(P.before[p])
  end
  function BODY.yours(s, f, p, say) say(P.yours[p][f.how]) end
  function BODY.letter(s, f, p, say) say(P.letter[p][f.how]) end
  function BODY.after(s, f, p, say) local n = f.n or 0 if n == 0 then say(P.storm_after[p].none) else say(many(P.storm_after[p], n), {n = n}) end end
  function BODY.match(s, f, p, say) say(P.match[p]) say(f.text, nil, true) if f.streak then say(P.streak[p], {n = f.streak}) end end
  for _, k in ipairs({"silence", "cause", "clear", "lie", "threat", "picture"}) do BODY[k] = function(s, f, p, say) say(P[k][p]) end end
  for _, k in ipairs({"warning", "on", "over"}) do BODY[k] = function(s, f, p, say) say(P.storm[p][k]) if p == "sober" then say(f.text, nil, true) end end end      -- text: what Storm season wrote about it
  function M.sentences(s, part, paper)           -- the sentences of one part, in the language of the menu
    local out, f = {}, part.f or {}
    local you = s.you or s.met or {step = 0, look = {}}      -- met: they asked you at the tape
    local look = you.look or {}
    if f.car then local l = {} for k, v in pairs(look) do l[k] = v end l.car, look = f.car, l end      -- the wrong car of the first day
    local w = {who = H.face(you.step or 0, look), who2 = H.face(you.step or 0, look, true), area = f.area or s.area, nick = H.tr(P.nicks[s.kind] or P.nicks.other)}
    local function say(text, more, stop)         -- stop: it comes without a full stop
      if type(text) ~= "string" or text == "" then return end
      for k, v in pairs(more or {}) do w[k] = tostring(v) end
      out[#out + 1] = H.words(H.tr(text), w) .. (stop and "." or "")
    end
    if s.kind == "match" and part.p == "first" then BODY.match(s, f, paper, say) elseif BODY[part.p] then BODY[part.p](s, f, paper, say) end
    if s.you and s.side ~= 0 and (you.step or 0) >= 2 and (part.p == "first" or part.p == "finds" or part.p == "caught" or part.p == "week") then
      local m = M.manner(paper)
      if m ~= 0 then say(P.tone[paper][m > 0 and "good" or "bad"]) end
    end
    return out
  end
  function M.head(s, part, paper) return H.tr(P.head[paper][part.p == "first" and s.kind or part.p] or P.head[paper][s.kind] or "") end
  function M.body(s, part, paper)
    local out, size = {}, 0
    for _, t in ipairs(M.sentences(s, part, paper)) do if size + #t < 480 then out[#out + 1], size = t, size + #t + 1 end end
    return table.concat(out, " ")
  end
  function M.line(it)                            -- one line for everybody who reads headlines
    local s = M.find(it.story)
    local part = s and newest(s, "sober") or s and newest(s)
    if not part then return "" end
    if s.kind == "match" and part.p == "first" then return H.tr(part.f.text or "") end
    local t = M.sentences(s, part, "sober")
    return ((t[1] or ""):gsub("%.$", ""))
  end
  function M.when(day) local d = S.day() - day return H.tr(d <= 0 and "Today" or d == 1 and "Yesterday" or d .. " days ago") end
  function M.sub(s)                              -- what it is, where, and for how long
    local d = S.day() - s.day + 1
    return H.tr(({crime = "Crime", traffic = "Traffic", city = "City", people = "People", weather = "Weather", sport = "Sport"})[P.kinds[s.kind].kind] or "City") .. " · " .. s.area .. (d > 1 and " · " .. H.tr("day " .. d) or "")
  end

  -- ---------------------------------------------------------------- a new story, and what belongs to it
  local function drop(i) local s = list()[i] local _, at = item(s) if at then table.remove(H.st().items, at) end table.remove(list(), i) end
  local function make(kind, at, area, id)
    local st, l = H.st(), list()
    if #l >= MOST then                             -- the lightest one that nobody has read about for longest
      local low
      for i, s in ipairs(l) do if not low or (crime(s) and 100 or 0) + s.last < (crime(l[low]) and 100 or 0) + l[low].last then low = i end end
      drop(low)
    end
    st.no = st.no + 1
    local s = {no = st.no, kind = kind, day = S.day(), hour = S.hour(), last = S.day(), at = at, area = area or S.area(at), ids = {}, parts = {}, due = {}, finds = {}, quotes = {}, side = 0, dead = 0, hurt = 0}
    if id ~= nil then s.ids[tostring(id)] = true end
    l[#l + 1], since[s.no] = s, vh.ticks()
    return s
  end
  local function values(s)                       -- what the first line says, and what is wrong in it
    local f = {dead = s.dead, hurt = s.hurt, down = s.down, trapped = s.trapped, tape = s.tape, gave_up = s.gave_up, began = s.began}
    local x = s.wrong
    if x and not x.fixed then
      if x.what == "hurt" then
        x.n = s.hurt
        x.m = x.n <= 1 and 2 or x.more and x.n + 1 or x.n - 1
        if x.m < 2 or x.m == x.n then x.m = x.n + 1 end
        f.hurt = x.m
      elseif x.what == "area" then f.area = x.m elseif x.what == "car" then f.car = x.m end
    end
    return f
  end
  local function err(s)                          -- the paper was in a hurry: one thing is wrong, and it is a thing that can be put right
    local st = H.st()
    if not H.cfg("mistakes") or not crime(s) or s.wrong then return end
    st.crimes = (tonumber(st.crimes) or 0) + 1
    if st.crimes % 3 ~= 2 then return end
    local can = {}
    if s.hurt > 0 then can[#can + 1] = {what = "hurt", more = H.dice(2) == 1} end
    for _, it in ipairs(st.items) do if type(it.area) == "string" and it.area ~= s.area and it.area ~= "the city" then can[#can + 1] = {what = "area", n = s.area, m = it.area} break end end
    local mine = s.you and s.you.step == 1 and s.you.look and s.you.look.car
    local other = mine and H.car(mine)
    if other then can[#can + 1] = {what = "car", n = mine, m = other} end
    if #can > 0 then s.wrong = can[H.dice(#can)] log("%d is wrong about the %s at first", s.no, s.wrong.what) end
  end
  local function first(s, big)                   -- the first day: its line follows what is known
    local weight = math.min(10, P.kinds[s.kind].weight + math.min(3, s.dead * 2 + (s.hurt > 2 and 1 or 0)))
    for _, x in ipairs(s.parts) do
      if x.p == "first" then
        if x.day == S.day() then
          x.f, x.weight = values(s), weight
          local it = item(s)
          if it and it.day == x.day then it.weight, it.side, it.kind = math.max(it.weight, weight), s.side, P.kinds[s.kind].kind if s.you then it.step, it.look = s.you.step, s.you.look end end
        end
        return
      end
    end
    for _, d in ipairs(s.due) do if d.p == "first" then d.f, d.weight = values(s), weight return press(s) end end
    due(s, "first", {f = values(s), weight = weight, big = big})
    return press(s)
  end
  local function worse(s, kind)                  -- the same place, and somebody knows better what it is
    local a, b = P.kinds[s.kind], P.kinds[kind]
    if b and GROUP[kind] and (b.crime and not a.crime or (b.crime == a.crime) and b.weight > a.weight) and s.day == S.day() then s.kind = kind return true end
  end
  -- What the paper wrote about you some minutes ago belongs to this story now: one matter, one line.
  local function absorb(s)
    local st = H.st()
    for i = #st.items, 1, -1 do
      local it = st.items[i]
      if not it.story and it.key and it.day == s.day and it.area == s.area and it.side < 0 and fits(it.key, s.kind, it.rough) and math.abs(S.hour() - (it.hour or 0)) <= 1 then
        s.side, s.you = -1, {step = it.step or 0, look = it.look or {}}
        table.remove(st.items, i)
        return
      end
    end
  end
  local function opened(s)                       -- a new one: whose is it, is it one more of a kind, and is the paper right about it
    absorb(s)
    err(s)
    local it = first(s, s.dead > 0 or P.kinds[s.kind].weight >= 6)
    if crime(s) then H.city.afraid(s) H.city.series(s, due) press(s) end
    for _, x in ipairs(list()) do if x.kind == "storm" and x.state == "on" then x.calls = (x.calls or 0) + 1 end end
    H.save()
    return it
  end

  local function yours(s, o, side)                 -- from now on it is about you
    s.side, s.you = side, {step = H.step(), look = H.look()}
    H.about(side, o and o.seen)
  end
  vh.on("crime_scene", function(_, v)
    if type(v) ~= "table" or v.id == nil or not P.kinds[v.kind] or not GROUP[v.kind] then return end
    local s = byId(v.id)
    if v.state ~= "closing" and v.state ~= "closed" then return end
    local at = place(v.at)
    if not s then
      if not may() or not at or tonumber(v.day) and S.day() - tonumber(v.day) > 1 then return end
      s = near(at, v.kind)
      local new = not s
      s = s or make(v.kind, at, type(v.area) == "string" and v.area or nil)
      s.ids[tostring(v.id)], s.tape = true, true
      s.dead, s.hurt = math.max(s.dead, whole(v.dead, 20)), math.max(s.hurt, whole(v.hurt, 20))
      local turned = worse(s, v.kind)
      if new then return opened(s) end
      if turned then absorb(s) H.city.afraid(s) H.city.series(s, due) end
      first(s)
      press(s)
      return H.save()
    end
    local dead, hurt = whole(v.dead, 20), whole(v.hurt, 20)
    if s.day == S.day() and (dead > s.dead or hurt > s.hurt or worse(s, v.kind)) then
      s.dead, s.hurt = math.max(s.dead, dead), math.max(s.hurt, hurt)
      first(s)
      H.save()
    end
  end)
  vh.on("incident_state", function(_, v)
    if type(v) ~= "table" or v.id == nil or not GROUP[v.kind] or v.state == "refused" then return end
    local s, at = byId(v.id), place(v.at)
    if not s then
      if not may() or not at or v.state == "over" then return end
      s = near(at, v.kind)
      local new = not s
      s = s or make(v.kind, at)
      s.ids[tostring(v.id)] = true
      if not s.tape then s.hurt, s.trapped = math.max(s.hurt, whole(v.hurt, 20)), whole(v.trapped, 9) end
      if new then return opened(s) end
      return H.save()
    end
    if v.state == "over" or v.state == "clear" then
      if not crime(s) and s.kind ~= "violence" and not s.cleared and s.hurt > 0 and v.state == "clear" and s.day == S.day() then
        s.cleared = true
        due(s, "clear")
        press(s)
        H.save()
      end
      return
    end
    if s.day == S.day() and not s.tape and whole(v.hurt, 20) > s.hurt then s.hurt = whole(v.hurt, 20) first(s) H.save() end
  end)
  vh.on("incident_done", function(_, v)            -- somebody found out that it was no accident
    local s = type(v) == "table" and v.what == "cause" and tonumber(v.n) == 1 and byId(v.id)
    if not s or s.cause then return end
    s.cause = true
    if s.kind == "fire" then s.kind = "arson" elseif s.kind == "crash" then s.kind = "hit_and_run" end
    due(s, "cause")
    if crime(s) then H.city.afraid(s) H.city.series(s, due) end
    press(s)
    H.save()
  end)
  local asked                                      -- the last "crime_scene_ask": it says what a fight was, also when nobody closes the place off
  vh.on("crime_scene_ask", function(_, v) if type(v) == "table" and GROUP[v.kind] and place(v.at) then asked = {kind = v.kind, at = place(v.at), t = vh.ticks()} end end)
  local function fight(v, at, people)
    local s, new = near(at, "violence"), false
    if not may() then return end
    if not s then
      if people < 3 then return end                -- nobody saw it
      local now = asked and vh.ticks() - asked.t < 5000 and S.far(asked.at, at) <= FAR and GROUP[asked.kind] == "people" and asked.kind
      s, new = make(now or whole(v.executed, 9) > 0 and "murder" or "violence", at, type(v.area) == "string" and v.area or nil), true
    end
    s.down, s.began = math.max(s.down or 0, whole(v.down, 30)), v.began == "they" and "they" or s.began
    s.gave_up = s.gave_up or whole(v.executed, 9) + whole(v.shots, 30) > 0 or nil      -- shots: at people who had given up
    if not s.tape then s.hurt = math.max(s.hurt, whole(v.hurt, 20)) end
    if new then opened(s) else first(s) H.save() end
  end
  vh.on("fight_over", function(_, v)
    local at = type(v) == "table" and place(v.at)
    if not at or whole(v.down) + whole(v.hurt) + whole(v.shots) == 0 then return end      -- a quarrel, no more
    local people = #(vh.nearby_people and vh.nearby_people(60, 12) or {})
    vh.after(700, function() fight(v, at, people) end)      -- "crime_scene_ask" comes right behind it
  end)
  vh.on("crime_scene_find", function(_, v)
    local s = type(v) == "table" and byId(v.id)
    if not s then return end
    for _, x in ipairs(s.finds) do if x.n == v.n and v.n ~= nil then return end end
    if #s.finds < 4 then s.finds[#s.finds + 1] = {n = tonumber(v.n), what = type(v.what) == "string" and P.found.loud[v.what] and v.what or "other", text = sentence(v.text), weak = whole(v.points, 30) < 10 or nil, you = v.about == "player" or nil} end
    if v.about == "player" then
      s.against = (s.against or 0) + whole(v.points, 30)
      if s.against >= 30 then M.exposed(s) end
    end
    H.save()
  end)
  vh.on("crime_scene_quote", function(_, v)
    local s = type(v) == "table" and byId(v.id)
    local text = s and sentence(v.text)
    if not text then return end
    if v.who == "player" then
      if s.quoted == S.day() then return end
      s.quoted = S.day()
      if v.answer == "lie" then s.lied = S.day() elseif v.answer == "proud" then M.trust("loud", 1) M.trust("sober", -1) elseif v.answer == "saw" then M.trust("sober", 1) elseif v.answer == "no_comment" then M.trust("loud", -1) end
      if not s.you then s.met = {step = H.step(), look = H.look()} end
      due(s, "tape", {f = {text = text}})
      press(s)
    elseif #s.quotes < 4 then s.quotes[#s.quotes + 1] = {text = text, officer = v.who == "officer" or nil} end
    H.save()
  end)
  vh.on("crime_scene_result", function(_, v)
    local s = type(v) == "table" and byId(v.id)
    if not s or v.state ~= "caught" and v.state ~= "known" and v.state ~= "cold" or s.result == v.state then return end
    s.result = v.state
    if v.state == "known" and s.side == 0 and (s.against or 0) >= 30 then yours(s, {seen = "officer"}, -1) end      -- the police look for you, and say so
    local over = v.state == "caught" and H.city.solved(s) or nil
    due(s, v.state, {f = {text = sentence(v.text), series = over}, big = v.state == "caught" and s.kind == "murder"})
    if v.state ~= "cold" then M.exposed(s) end
    press(s)
    H.save()
  end)

  -- ---------------------------------------------------------------- the storm and the match
  vh.on("storm_state", function(_, v)
    if type(v) ~= "table" or not ({warning = true, on = true, over = true})[v.state] then return end
    local s
    for _, x in ipairs(list()) do if x.kind == "storm" and S.day() - x.last <= 2 and x.state ~= "over" then s = x end end
    if s and s.state == v.state then return end
    if not may() or not H.cfg("weather") then return end
    if not s then
      if v.state == "over" then return end         -- nobody wrote about the rest of it
      s = make("storm", nil, "the city")
    end
    local st = H.st()
    local words
    for i = #st.items, 1, -1 do
      local it = st.items[i]
      if it.day == S.day() and it.kind == "weather" and not it.story and (it.text or it.key == "w_storm") then words = it.text or words table.remove(st.items, i) end
    end
    s.state, s.area = v.state, S.area()
    if v.state == "over" then s.over = S.day() end
    due(s, v.state, {f = {text = words}, big = v.state == "warning"})
    local it = press(s)
    if it and words then it.text = words end       -- whoever reads the store finds the words of Storm season there, as before
    H.save()
  end)
  vh.on("match_over", function(_, v)
    if type(v) ~= "table" or not v.just or not sentence(v.text) then return end
    local st = H.st()
    if v.mine then st.wins = v.mine == "won" and (tonumber(st.wins) or 0) + 1 or 0 end
    local id = "match:" .. S.day() .. ":" .. v.text
    if byId(id) or not may() then return end
    for i = #st.items, 1, -1 do if st.items[i].text == v.text then table.remove(st.items, i) end end
    local s = make("match", place(v), nil, id)
    due(s, "first", {f = {text = v.text, streak = v.mine == "won" and st.wins >= 3 and st.wins or nil}, weight = 3})
    press(s)
    H.save()
  end)
  function M.has(v)                              -- a line of another mod that a story tells already
    for _, s in ipairs(list()) do
      if s.kind == "match" and s.last == S.day() and s.parts[1] and s.parts[1].f.text == v.text then return true end
      if s.kind == "storm" and v.kind == "weather" and s.last == S.day() then
        local x, it = s.parts[#s.parts], item(s)
        if v.from == "storm" and x and BODY[x.p] and P.storm.sober[x.p] and #v.text <= 240 then x.f.text = v.text if it then it.text = v.text end H.save() end
        return true
      end
    end
    return false
  end

  -- ---------------------------------------------------------------- you in it
  -- A deed or an offence that somebody saw: true when a story of today tells it.
  function M.mine(key, o)
    local me = S.me()
    local at = me and S.pos(me)
    if not at or not may() then return false end
    for _, s in ipairs(list()) do
      if s.at and s.day == S.day() and vh.ticks() - (since[s.no] or -1e9) <= SOON and S.far(at, s.at) <= 200 then
        if fits(key, s.kind, o.rough) then
          if s.side >= 0 then yours(s, o, -1) first(s) end
          H.save()
          return true
        elseif HELPED[key] and (o.points or 0) > 0 and s.side == 0 and GROUP[s.kind] and #s.parts > 0 then
          yours(s, o, 1)
          first(s)
          H.save()
          return true
        end
      end
    end
    return false
  end
  function M.verdict(v, key, rough)                  -- the court decides something the paper wrote about
    local best
    for _, s in ipairs(list()) do
      if s.side < 0 and crime(s) and not s.judged and not s.hushed and S.day() - s.day <= 14 and fits(key, s.kind, rough) and (not best or s.day > best.day) then best = s end
    end
    if not best then return false end
    best.judged, best.result = true, best.result or v.result ~= "free" and "caught" or nil
    due(best, "verdict", {f = {result = v.result, sum = math.floor(tonumber(v.sum) or 0)}, big = v.result == "prison"})
    if v.result ~= "free" then M.exposed(best) end
    press(best)
    H.save()
    return true
  end
  function M.exposed(s)                          -- what you told them was not true, and now it shows: tomorrow it is in the paper
    if not s.lied or s.exposed then return end
    s.exposed = true
    due(s, "lie", {day = S.day() + 1})
  end
  function M.told(s, how)                        -- your interview: calm, loud or deny
    due(s, "yours", {f = {how = how == "deny" and "deny" or (s.side > 0 and "good_" or "bad_") .. how}})
    if how == "deny" then s.lied = S.day() if s.result == "caught" or s.result == "known" or (s.against or 0) >= 30 then M.exposed(s) end end
    press(s)
  end
  function M.wrote(s, how) due(s, "letter", {day = S.day() + 1, f = {how = how}}) H.save() end
  function M.canPress(s) return s and s.side < 0 and not s.pressed and not s.hushed and #s.parts > 0 end
  function M.pressure(s)                         -- the fair one prints it at once, the other drops the story for today and makes it bigger tomorrow
    if not M.canPress(s) then return false end
    s.pressed = true
    M.trust("sober", -2) M.trust("loud", -2)
    due(s, "threat", {only = "sober"})
    due(s, "threat", {only = "loud", day = S.day() + 1, weight = 8, big = true})
    H.deed("pressed", -3, s.area)
    press(s)
    H.save()
    return true
  end
  vh.on("photo", function(_, v)
    if type(v) ~= "table" or not may() then return end
    local at, mark, best, from = place(v), whole(v.mark, 5), nil, nil
    if not at or mark < 2 then return end
    for _, s in ipairs(list()) do
      local d = s.at and GROUP[s.kind] and S.day() - s.day <= 1 and not s.hushed and not s.sold and #s.parts > 0 and S.far(at, s.at)
      if d and d <= 120 and (not from or d < from) then best, from = s, d end
    end
    if not best or best.shot and best.shot.mark >= mark then return end
    local again = best.shot ~= nil
    best.shot = {mark = mark, day = S.day()}
    H.save()
    if not again then vh.notify("City news: the papers would buy that picture. It is on their page") end
  end)
  function M.price(s) return s.shot and not s.sold and not s.hushed and S.day() - s.shot.day <= 1 and S.wage(PAY[s.shot.mark]) or nil end
  function M.sell(s)
    local sum = M.price(s)
    if not sum then return vh.notify("Nobody wants that picture any more") end
    local ok, why = vh.cash_add(math.min(5000, sum))
    if not ok then return vh.notify(why or "The money did not come") end
    s.sold = true
    vh.emit("income", {from = "news", what = "a picture for the paper", sum = sum, kind = "sale"})
    vh.note{kind = "receipt", text = "The paper takes your picture", amount = "$" .. sum}
    M.trust("loud", 1)
    due(s, "picture")
    press(s)
    H.save()
  end
  function M.hush(s) s.hushed, s.due = true, {} end

  -- ---------------------------------------------------------------- the days
  function M.newDay(day)
    local l = list()
    for i = #l, 1, -1 do
      local s = l[i]
      local age = day - s.day
      local waits = false
      for _, d in ipairs(s.due) do waits = waits or d.p == "first" end
      if age < 0 or day - s.last > KEEP or #s.parts == 0 and (not waits or age > 2) or not item(s) and age >= 3 and (s.hushed or not crime(s) and s.kind ~= "storm") or s.week and day - s.last > 3 then drop(i)
      elseif crime(s) and not s.hushed and age >= 1 then
        if s.wrong and not s.wrong.fixed then
          s.wrong.fixed = day
          due(s, "fix", {f = {what = s.wrong.what, n = s.wrong.n, m = s.wrong.m}})
        end
        if #s.finds > (s.found or 0) then
          local some, fits = {}, false
          for k = (s.found or 0) + 1, #s.finds do local x = s.finds[k] some[#some + 1], fits = {what = x.what, text = x.text, weak = x.weak}, fits or x.you == true end
          s.found = #s.finds
          due(s, "finds", {f = {list = some, fits = fits and s.side < 0 or nil}})
        end
        if #s.quotes > (s.heard or 0) then
          local some = {}
          for k = (s.heard or 0) + 1, #s.quotes do some[#some + 1] = s.quotes[k] end
          s.heard = #s.quotes
          due(s, "said", {f = {list = some}})
        end
        if age >= 7 and not s.week then s.week = true due(s, "week", {f = {result = s.result}})
        elseif age >= 3 and age < 7 and not s.result and not s.silent and #s.due == 0 then s.silent = true due(s, "silence") end
      elseif s.kind == "storm" and s.over and day > s.over and not s.done then s.done = true due(s, "after", {f = {n = s.calls or 0}}) end
    end
    M.minute()
  end
  function M.minute()                              -- what found no room, or was due later
    local l = {}
    for _, s in ipairs(list()) do l[#l + 1] = s end
    table.sort(l, function(a, b) local function top(s) local t = 0 for _, d in ipairs(s.due) do t = math.max(t, d.weight) end return t end local x, y = top(a), top(b) if x ~= y then return x > y end return a.no > b.no end)
    for _, s in ipairs(l) do press(s) end
  end
  function M.count() local n = 0 for _, s in ipairs(list()) do if #s.parts > 0 and not s.hushed and S.day() - s.last <= 7 then n = n + 1 end end return n end
  M.list = list

  -- ---------------------------------------------------------------- its page in the phone
  function M.page(s, most)                         -- most: how many of its parts, the newest first
    local out, last, shown = {}, nil, 0
    out[1] = {kind = "text", text = M.sub(s)}
    local parts = {}
    for i, x in ipairs(s.parts) do parts[i] = {x = x, i = i} end
    table.sort(parts, function(a, b) if a.x.day ~= b.x.day then return a.x.day > b.x.day end return a.i > b.i end)
    for _, e in ipairs(parts) do
      local x = e.x
      shown = shown + 1
      if shown > (most or 6) then break end
      if x.day ~= last then last = x.day out[#out + 1] = {kind = "section", text = M.when(x.day)} end
      for _, p in ipairs({"sober", "loud"}) do
        if not x.only or x.only == p then
          out[#out + 1] = {kind = "text", text = P.papers[p] .. ": " .. M.head(s, x, p)}
          out[#out + 1] = {kind = "text", text = M.body(s, x, p), tone = s.side < 0 and "bad" or s.side > 0 and "good" or nil}
        end
      end
    end
    return out
  end
  return M
end
