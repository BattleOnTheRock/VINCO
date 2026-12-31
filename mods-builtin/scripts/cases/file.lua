-- Cases, the case file: the notebook as one window. The page of the mod and the paper on the phone stay as they are; this shows the same
-- and calls the same functions.
--   case      what it is about, what to do now, the way, a hint, put it aside
--   clues     each fact with where it comes from and how far it can be trusted: choose two, one after the other, and see whether they fit
--   people    who had a reason, a chance and a story
--   stories   the others, new or put aside
-- H: running(), doing(), title(), begin(id), stories() -> {{id, title, about, state, minutes}}, way(), hint(), hints(), aside(), fill(text).
return function(vh, B, H)
  local F = {}
  local key
  local TABS = {{"case", "The case"}, {"clues", "Clues"}, {"people", "People"}, {"stories", "The stories"}}
  local PAGE = {}
  local function first(p, text, o, fn) p[#p + 1] = {text = text, sub = o.sub, right = o.right, confirm = o.confirm, tone = o.tone, on = function() vh.screen_close(key) vh.after(300, fn) end} end      -- the window goes first

  function PAGE.case(p, run)
    p[#p + 1] = {kind = "text", text = H.fill(run.story.about)}
    first(p, "Show me the way", {sub = H.doing()}, H.way)
    if run.step.kind == "find" then
      p[#p + 1] = {kind = "section", text = "Hints"}
      for _, h in ipairs(H.hints()) do p[#p + 1] = {kind = "text", text = h} end
      p[#p + 1] = {kind = "section", text = ""}
      p[#p + 1] = {text = "Give me a hint", sub = "The last hint names the part of the map", on = H.hint}
    end
    first(p, "Put it aside", {sub = "It goes on from the same step", tone = "quiet"}, H.aside)
  end
  function PAGE.clues(p, run)
    local list, picked = B.clues(run)
    if #list == 0 then p.empty = {title = "No clues yet", text = "They stand here as soon as you find some.", icon = "note"} return end
    for _, c in ipairs(list) do p[#p + 1] = c end
    p[#p + 1] = {kind = "section", text = picked and "Chosen" or "Do they fit?"}
    p[#p + 1] = {kind = "text", text = picked or #list > 1 and "Choose two facts, one after the other: they fit, or one of them is a lie." or "It takes two facts to compare them."}
    local any = false
    for _, o in ipairs(B.conclusions(run)) do
      if not any then any = true p[#p + 1] = {kind = "section", text = "What follows from it"} end
      p[#p + 1] = {kind = "text", text = H.fill(o.text)}
    end
    for i, x in ipairs(B.knots(run)) do
      if i == 1 then p[#p + 1] = {kind = "section", text = "What hangs together"} end
      p[#p + 1] = {kind = "text", text = x}
    end
  end
  function PAGE.people(p, run)
    local list = B.suspects(run)
    if #list == 0 then p.empty = {title = "Nobody is suspected", text = "This case is not about who did it.", icon = "note"} return end
    for _, s in ipairs(list) do
      p[#p + 1] = {kind = "section", text = s.name}
      p[#p + 1] = {text = s.state, tone = s.tone}
      p[#p + 1] = {text = "Reason", sub = s.reason or "not known yet"}
      p[#p + 1] = {text = "Chance", sub = s.chance or "not known yet"}
      if s.says then p[#p + 1] = {text = "Their story", sub = s.says} end
    end
  end
  function PAGE.stories(p)
    for _, s in ipairs(H.stories()) do first(p, s.title, {sub = s.about, right = s.state, tone = s.state == "over" and "quiet" or s.state == "running" and "good" or nil}, function() H.begin(s.id) end) end
    if #p == 0 then p.empty = {title = "The stories are being read", text = "Look again in a moment.", icon = "note"} end
  end
  local function view(path)
    local run = H.running()
    if not run then path = "stories" elseif not PAGE[path] then path = "case" end
    local p = {title = run and H.title() or "The case file", sub = run and H.doing() or "No case is open", groups = {}}
    for _, t in ipairs(TABS) do if run or t[1] == "stories" then p.groups[#p.groups + 1] = {id = t[1], text = t[2], open = t[1], on = t[1] == path} end end
    if #p.groups < 2 then p.groups = nil end
    PAGE[path](p, run)
    return p
  end
  function F.open()
    if not (vh.has("screen") and vh.has("screen_open")) then return vh.notify("Cases: this needs a newer VINCO. The notebook has the same") end
    key = key or vh.screen{id = "file", name = "The case file", look = "counter", icon = "note", view = view}
    if not key then return vh.notify("Cases: not now: try again in a moment") end      -- there are more windows than the program takes
    local ok, why = vh.screen_open(key)
    if ok == false then vh.notify("Cases: not now: " .. tostring(why or "try again in a moment")) end
  end
  -- What is known, for a decision: the latest first, as short as it goes.
  function F.facts(run)
    local out, list = {}, B.facts(run)
    if #list > 0 then out[1] = {kind = "section", text = "What you know"} end
    for i = #list, math.max(1, #list - 5), -1 do
      local t = B.trust(run, list[i].name)
      out[#out + 1] = {text = B.short(run, list[i].name), sub = t[1], tone = t[2]}
    end
    return out
  end
  return F
end
