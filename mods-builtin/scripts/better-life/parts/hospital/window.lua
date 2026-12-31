-- A question of a mod as a window: what it is about on a card at the right side, the answers under it, the game in view beside it.
-- VINCO (PolyForm Noncommercial 1.0.0), own work. The same file lies in every mod that uses it (tests/stage_copies_test.py).
--
--   local W = load(vh.read_file("window.lua"), "=window")()(vh)
--   asking = W.decide{title = "Good morning", text = "...", options = {...}, seconds = 40, on_answer = fn,      -- as vh.decide, vh.talk and vh.call
--     window = {icon = "home", facts = {{"Slept", "8 hours"}, {"Open bills", "$42", tone = "warn"}}}}
--   W.close(asking)                               -- as vh.note_close: its function is not called
--   W.paper{title = "City Hospital", sub = "Your bill", lines = {{"an X-ray", "$190"}}, total = "$190", text = "Paid from your wallet.", seconds = 25, instead = fn}
--                                                 a bill or a letter to read, with one key to put it away; where it cannot come, instead() is called
--
-- Everything but `window` is what the panels of vh take, and on_answer hears the same words. The window is made by the menu (vh.screen),
-- so it is a card, a strip or the whole picture as the player likes. When it cannot come (an older menu, the phone in your hand, on the
-- road, a fight, another question) or has to go before you answered (danger, a scene), the panel asks as it always did, with the time left.
--
-- window = {
--   title, sub, right       the head; without them the title or the name of the question, its `side`, and nothing
--   icon, colour            as in vh.screen
--   look                    "machine": what is read stands over the answers (default); "counter": beside them, for longer papers
--   facts                   what is read: {name, value, tone =, sub =}, or an item of a screen, or a text. A function is asked every second
--   says = false            the text of the question is left out: the facts say it already. A text: this one instead of it
--   note = false            the note under the question is left out as well
--   paper = true            a bill or a letter
--   sure = {id = "text"}    this answer asks once more, with this text
-- }
-- An option may also have `sub`, a line under it, which the panels do not show: only what your mod really knows about it. `short`: its
-- text on the window, when the long one for the panel already says what stands in `sub`.
return function(vh)
  local W = {}
  local now, side = nil, 0                       -- the question whose window is up; two windows take turns, so that one can follow the other
  local FAR = 14.0                               -- metres to the person who asks, as the panels count it

  local function finish(q, id, why)
    if q.over then return end
    q.over = true
    if q.timer then vh.cancel(q.timer) end
    if now == q then now = nil end
    if q.key then vh.screen_close(q.key) end
    if q.t.on_answer then q.t.on_answer(id, why) end
  end
  local function left(q) return q.seconds > 0 and math.max(0, q.seconds - (vh.ticks() - q.since) / 1000) or 0 end
  local function panel(q)                        -- the old way
    local t = {}
    for k, v in pairs(q.t) do t[k] = v end
    t.window = nil
    if q.since and q.seconds > 0 then t.seconds = math.max(3, left(q)) end
    q.key = nil
    t.on_answer = function(...) if not q.over then q.over = true if q.t.on_answer then q.t.on_answer(...) end end end
    q.id = vh[q.how](t)
    return q.id
  end

  -- ---------------------------------------------------------------- the page
  local function fact(f)
    if type(f) ~= "table" then return {kind = "text", text = tostring(f)} end
    if f[1] == nil then return f end
    local value = f[2] ~= nil and tostring(f[2]) or nil
    local long = value and #value > 40           -- more than fits at the right end of a line
    return {text = tostring(f[1]), right = not long and value or nil, sub = long and value or f.sub, tone = f.tone}
  end
  local function page(q)
    local t, w = q.t, q.t.window
    local facts = w.facts
    if type(facts) == "function" then facts = facts() end      -- first: it may change what the head says
    local head = w.title or t.title or t.name
    local p = {title = head, sub = w.sub or not t.level and t.side or nil, right = w.right, paper = w.paper}
    if q.seconds > 0 then p.time = {left(q), q.seconds} end
    local says = w.says == nil and t.text or w.says
    if says and says ~= "" then p.person = {name = t.name ~= head and t.name or nil, says = says} end
    if t.level then p[1] = {kind = "bar", text = t.side or "", value = math.max(1, math.min(5, t.level)) / 5, tone = t.level <= 2 and "warn" or nil} end
    local parts = false
    for _, f in ipairs(facts or {}) do p[#p + 1] = fact(f) parts = parts or p[#p].kind == "section" end
    if parts then p[#p + 1] = {kind = "section", text = ""} end      -- what follows does not belong to the last of them
    if t.note and t.note ~= "" and w.note ~= false then p[#p + 1] = {kind = "text", tone = "quiet", text = t.note} end
    local function add(id, o, why)
      p[#p + 1] = {text = o.short or o.text, sub = o.sub, right = o.right, tone = o.tone, why = o.why, danger = o.danger, confirm = w.sure and w.sure[id] or nil, on = function() finish(q, id, why) end}
    end
    if q.how == "call" then
      add("yes", {text = t.yes or "Yes"})
      add("no", {text = t.no or "Not now"})
      return p
    end
    local same = false                           -- the way out is one of the answers already: Esc is enough for it
    for i, o in ipairs(t.options or {}) do
      if type(o) ~= "table" then o = {text = o} end
      same = same or o.text == t.cancel
      add(o.id or tostring(i), o)
    end
    if q.how == "decide" then
      if #(t.options or {}) == 0 then add("yes", {text = t.confirm or "Confirm"}) end
      if not same then add(nil, {text = t.cancel or "Leave", tone = "quiet"}, "closed") end
    end
    return p
  end

  -- ---------------------------------------------------------------- open, watch, close
  local function gone(q)                         -- the person who asks left or died
    local ped = q.t.ped
    if not ped then return false end
    if not vh.native("ENTITY::DOES_ENTITY_EXIST", ped) or vh.native("ENTITY::IS_ENTITY_DEAD", ped) then return true end
    local a, b = vh.native("ENTITY::GET_ENTITY_COORDS", ped, false), vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), false)
    return a and b and ((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) ^ 0.5 > FAR or false
  end
  local function window(q)
    if not (vh.has("screen") and vh.has("screen_open")) then return false end
    local w = q.t.window
    side = 1 - side
    local ok, key = pcall(vh.screen, {id = "window" .. side, name = w.title or q.t.title or q.t.name or "Question", look = w.look or "machine", icon = w.icon or "note", colour = w.colour, question = true,
      view = function() return page(q) end,
      on_close = function(why)
        if q.over then return end
        if why == "closed" then return finish(q, nil, "closed") end
        vh.cancel(q.timer)
        if now == q then now = nil end
        if not panel(q) then q.over = true if q.t.on_answer then q.t.on_answer(nil, "unseen") end end
      end})
    if not ok or not key then return false end
    q.since = vh.ticks()
    if not vh.screen_open(key) then q.since = nil return false end
    q.key = key
    q.timer = vh.every(500, function()
      if q.over or not q.key then return end
      if q.seconds > 0 and left(q) <= 0 then return finish(q, nil, "timeout") end
      if gone(q) then finish(q, nil, "gone") end
    end)
    now = q
    return true
  end
  local function put(how, t)
    if not t.window then return vh[how](t) end
    local q = {how = how, t = t, seconds = math.min(120, tonumber(t.seconds) or how == "call" and 20 or 0)}
    if not now and window(q) or panel(q) then return q end      -- while one of ours is up the next one waits as a panel, as it always did
  end
  function W.decide(t) return put("decide", t) end
  function W.talk(t) return put("talk", t) end
  function W.call(t) return put("call", t) end
  local sheet
  function W.paper(o)
    local function instead() if o.instead then o.instead() end end
    if now or not (vh.has("screen") and vh.has("screen_open")) then return instead() end
    local all = math.min(120, o.seconds or 25)
    local since, timer, key = vh.ticks(), nil, nil
    local function away() if sheet == key then sheet = nil end vh.cancel(timer) end
    local ok
    ok, key = pcall(vh.screen, {id = "paper", name = o.title, look = "machine", icon = o.icon or "note", question = true, on_close = away, view = function()
      local p = {title = o.title, sub = o.sub, paper = true, time = {math.max(0, all - (vh.ticks() - since) / 1000), all}}
      for _, l in ipairs(o.lines or {}) do p[#p + 1] = fact(l) end
      if o.total then p[#p + 1] = {kind = "head", text = "Total", right = tostring(o.total)} end
      if o.text then p[#p + 1] = {kind = "text", text = o.text} end
      p[#p + 1] = {text = "Take it with you", on = function() vh.screen_close(key) end}
      return p
    end})
    if not ok or not key or not vh.screen_open(key) then return instead() end
    sheet = key
    timer = vh.after(all * 1000, function() if sheet == key then vh.screen_close(key) end end)
  end
  function W.close(q)                            -- a question of W or of vh; its function is not called
    if type(q) ~= "table" then return vh.note_close(q) end
    if q.over then return end
    q.over = true
    if q.timer then vh.cancel(q.timer) end
    if now == q then now = nil end
    if q.key then vh.screen_close(q.key) elseif q.id then vh.note_close(q.id) end
  end
  return W
end
