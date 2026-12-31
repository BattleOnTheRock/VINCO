-- Cases, the board: what is known, each fact with where it comes from and how far it can be trusted; two of them laid beside each other;
-- who had a reason, a chance and a story; and what has to do with whom. It stands in the notebook (B.fill) and on the phone (B.items).
-- It works for a story without a word of 0.5.0 as well: the source is then the step that brought the fact.
-- H: tr(text), fill(text) with the places in it, heard(name) -> {label, day} or nil, save(), log(...).
return function(vh, S, M, H)
  local B = {}
  local pick = {1, 2}                              -- what the two choices of the page show
  local chosen                                     -- the first fact on the phone, by name
  local function t(text) return vh.translate(text) end
  local function put(pattern, ...) local list, i = {...}, 0; return (t(pattern):gsub("{}", function() i = i + 1 return tostring(list[i] or "") end)) end
  local function clueText(story, name) return (story.clues[name] or story.said[name] or {}).text or name end
  local function long(story, name) return H.fill(clueText(story, name)) end
  local function short(story, name) return H.fill(M.SHORT .. clueText(story, name)) end
  B.TRUST = {lie = {"a lie", "bad"}, holds = {"it holds", "good"}, certain = {"certain"}, likely = {"likely"}, doubtful = {"only a word", "warn"}}

  function B.facts(run)                            -- in the order in which they came in, as far as that is known
    local out = {}
    for name, c in pairs(run.story.clues) do
      if run.has[name] then
        local h = H.heard(name)
        out[#out + 1] = {name = name, line = c.line, n = h and h.n or 0}
      end
    end
    table.sort(out, function(a, b) if a.n ~= b.n then return a.n < b.n end return a.line < b.line end)
    return out
  end
  function B.source(run, name)                     -- "Said by Rosa Diaz", "Found: Pier 7"
    local h = H.heard(name)
    local s = M.source(run.story, name, h and h.label)
    local who = s.who and run.story.people[s.who] and vh.translate(H.fill(run.story.people[s.who].name))
    local at = s.place and run.places[s.place]
    at = at and at.name
    if s.how == "said" and who then return put("Said by {}", who) end
    if s.how == "seen" then return at and put("Seen with your own eyes: {}", at) or t("Seen with your own eyes") end
    if s.how == "read" then return t("You have read it yourself") end
    if s.how == "thought" then return t("Your own conclusion") end
    return at and put("Found: {}", at) or t("Found")
  end
  function B.trust(run, name) return B.TRUST[M.trust_in(run.story, run.has, name)] or B.TRUST.certain end
  function B.conclusions(run)                      -- what was laid together, and what does not fit by itself
    local out = {}
    for _, o in ipairs(run.story.lays) do if run.has[o.id] then out[#out + 1] = o end end
    for _, o in ipairs(run.story.odds) do if run.has[o.id] then out[#out + 1] = o end end
    table.sort(out, function(a, b) return a.line < b.line end)
    return out
  end
  function B.suspects(run)                         -- {name, reason, chance, says, state}; what is not known yet is nil
    local out = {}
    for _, s in ipairs(run.story.suspects) do
      local function known(o) return o and (not o.need or run.has[o.need]) and H.fill(o.text) or nil end
      local a = s.alibi
      local says = a and (not a.need or run.has[a.need]) and run.has[a.clue] and a.clue or nil
      local trust = says and M.trust_in(run.story, run.has, says)
      out[#out + 1] = {id = s.name, name = H.fill(run.story.people[s.name].name), reason = known(s.suspect), chance = known(s.chance), says = says and long(run.story, says),
        state = not says and "has not been asked yet" or trust == "lie" and "the story is a lie" or trust == "holds" and "the story holds" or "nobody has checked the story", tone = trust == "lie" and "bad" or trust == "holds" and "good" or nil}
    end
    return out
  end

  -- Two facts beside each other. Answers "lie", "fit", "odd", or nil and why.
  function B.lay(run, a, b)
    if not a or not b then return nil, "nothing" end
    local o, why = M.lay(run.story, run.has, a, b)
    if not o then
      vh.notify(why == "same" and "Cases: take two different facts" or why == "known" and "Cases: you know that already" or "Cases: these two say nothing about each other")
      return nil, why
    end
    M.add(run.story, run.has, o.id)
    H.log("board: %s and %s: %s (%s)", a, b, o.id, o.kind or "odd")
    vh.note{kind = o.kind == "fit" and "info" or "alarm", title = o.kind == "fit" and "These two fit" or o.kind == "lie" and "One of them is a lie" or "Two clues do not fit", text = H.fill(o.text), seconds = 12}
    H.save()
    return o.kind or "odd", o.id
  end

  function B.fill(page, run)                       -- the rows of the notebook
    local story, facts = run.story, B.facts(run)
    page:section("What you know")
    if #facts == 0 then page:info("No clues yet.") end
    for _, f in ipairs(facts) do
      page:info(long(story, f.name))
      page:status(B.source(run, f.name), function() return B.trust(run, f.name)[1] end)
    end
    if #facts >= 2 then
      local names = {}
      for i, f in ipairs(facts) do names[i] = short(story, f.name) end
      pick[1], pick[2] = math.min(pick[1], #facts), math.min(pick[2], #facts)
      if pick[1] == pick[2] then pick[1], pick[2] = 1, 2 end
      page:section("Lay two beside each other")
      page:choice("This one", names, pick[1], function(i) pick[1] = i end)
      page:choice("And this one", names, pick[2], function(i) pick[2] = i end)
      page:action("Do they fit?", function() B.lay(run, facts[pick[1]] and facts[pick[1]].name, facts[pick[2]] and facts[pick[2]].name) end)
      page:help("Either they fit, or one of them is a lie, or they say nothing about each other. What comes out of it can be used in the next talk.")
    end
    local list = B.conclusions(run)
    if #list > 0 then
      page:section("What follows from it")
      for _, o in ipairs(list) do page:info(H.fill(o.text)) end
    end
    if #story.suspects > 0 then
      page:section("Who it could have been")
      for _, s in ipairs(B.suspects(run)) do
        page:status(s.name, function() return s.state end)
        page:info(put("Reason: {}", s.reason or t("not known yet")))
        page:info(put("Chance: {}", s.chance or t("not known yet")))
        if s.says then page:info(put("Their story: {}", s.says)) end
      end
    end
    local thread, any = M.thread(story, run.has), false
    for _, x in ipairs(thread) do
      if #x.facts >= 2 then
        if not any then any = true; page:section("What hangs together") end
        page:info(B.knot(run, x))
      end
    end
  end
  function B.knot(run, x)                          -- "The guard's jacket: photo from the camera, what Nico says"
    local story, list = run.story, {}
    for i, name in ipairs(x.facts) do if i <= 5 then list[#list + 1] = short(story, name) end end
    local name = x.kind == "person" and H.fill(story.people[x.name].name) or x.kind == "thing" and H.fill(story.things[x.name].name) or run.places[x.name] and run.places[x.name].name or x.name
    return name .. ": " .. table.concat(list, " / ")
  end

  function B.short(run, name) return short(run.story, name) end
  function B.knots(run)
    local out = {}
    for _, x in ipairs(M.thread(run.story, run.has)) do if #x.facts >= 2 then out[#out + 1] = B.knot(run, x) end end
    return out
  end
  function B.clues(run)                            -- for the window: items to choose from, and the text of the first one that was chosen
    local out, facts = {}, B.facts(run)
    if chosen and not run.has[chosen] then chosen = nil end
    for i, f in ipairs(facts) do
      local trust = B.trust(run, f.name)
      out[i] = {text = short(run.story, f.name), sub = B.source(run, f.name), right = f.name == chosen and "chosen" or trust[1], tone = f.name == chosen and "good" or trust[2], on = function() B.touch(run, "lay:" .. f.name) H.touched() end}
    end
    return out, chosen and long(run.story, chosen) or nil
  end

  function B.items(run, doing)                     -- the same as a paper on the phone: touch two facts, one after the other
    local story, facts = run.story, B.facts(run)
    local items = {{kind = "text", text = H.fill(story.about)}, {text = "What to do", sub = doing}, {kind = "button", text = "Show me the way", act = "way"}, {kind = "section", text = "Notebook"}}
    local function add(o) if #items < 40 then items[#items + 1] = o end end
    if chosen and not run.has[chosen] then chosen = nil end
    if chosen then add{kind = "text", text = long(story, chosen)} elseif #facts >= 2 then add{kind = "text", text = "Touch two facts, one after the other: do they fit, or is one of them a lie?"} end
    for _, f in ipairs(facts) do
      local trust = B.trust(run, f.name)
      add{text = short(story, f.name):sub(1, 70), sub = B.source(run, f.name), right = f.name == chosen and "chosen" or trust[1], tone = f.name == chosen and "good" or trust[2], act = #facts >= 2 and "lay:" .. f.name or nil}
    end
    local list = B.conclusions(run)
    if #list > 0 then add{kind = "section", text = "What follows from it"} end
    for _, o in ipairs(list) do add{kind = "text", text = H.fill(o.text)} end
    if #story.suspects > 0 then add{kind = "section", text = "Who it could have been"} end
    for _, s in ipairs(B.suspects(run)) do
      add{text = s.name, sub = s.state, tone = s.tone}
      if s.reason then add{kind = "text", text = s.reason} end
    end
    return items
  end
  function B.touch(run, act)                       -- a fact on the phone was touched
    local name = tostring(act):match("^lay:([%w_]+)$")
    if not name or not run.has[name] or not run.story.clues[name] then return false end
    if not chosen or chosen == name then chosen = chosen ~= name and name or nil return true end
    local first = chosen
    chosen = nil
    B.lay(run, first, name)
    return true
  end
  function B.reset() pick, chosen = {1, 2}, nil end
  return B
end
