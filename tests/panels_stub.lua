-- The panels of the mod host (vh.note, task_line, prompt, talk, call, decide), as a stand-in for the plain Lua tests here.
-- dofile("panels_stub.lua")(vh, g): what is said goes to vh.notify; g.line and g.lines hold the lines at the top; g.panel is
-- the open question and g.choose(id, why) answers it; g.prompts are the keys on offer and g.use(text) presses one of them.
-- Apps on the phone: g.apps, g.page(app, path) asks for a page and checks it, g.press(app, path, text, dir) uses one of its items
-- ("off: ..." when it says why not) and g.item(app, path, text) finds one. No display of the menu is on (vh.shown); g.shown[value] = a
-- box {x, y, w, h} or true puts one there. g.inPhone = true: the phone is in the hand, vh.phone_call asks on its glass.
return function(vh, g)
  local last = 0
  g.lines, g.prompts, g.panel, g.shown = {}, {}, nil, {}
  vh.shown = function(value)
    local at = g.shown[value]
    if type(at) == "table" then return true, at end
    return at == true
  end
  local function text(v, what) assert(type(v) == "string" and v ~= "", what .. " wants text, got " .. tostring(v)) return v end
  vh.note = function(t)
    if type(t) == "string" then return vh.notify(t) end
    assert(({info = 1, alarm = 1, error = 1, receipt = 1})[t.kind or "info"], "vh.note: no kind " .. tostring(t.kind))
    vh.notify((t.title and t.title .. ": " or "") .. text(t.text, "vh.note") .. (t.amount and " - " .. text(t.amount, "amount") or ""))
    return true
  end
  vh.task_line = function(id, l)
    text(id, "vh.task_line")
    if l == nil then g.lines[id] = nil return end
    for _, k in ipairs({"left", "mid", "right"}) do if l[k] ~= nil then text(l[k], "task_line " .. k) end end
    assert(l.left or l.mid or l.right, "vh.task_line: nothing to show")
    assert(not l.progress or l.progress == l.progress and l.progress >= 0 and l.progress <= 1, "task_line progress " .. tostring(l.progress))
    g.lines[id] = l
    g.line = table.concat({l.left or "", l.mid or "", l.right or ""}, "  ")
  end
  vh.prompt = function(p)
    text(p.text, "vh.prompt")
    assert(type(p.on_use) == "function", "vh.prompt wants on_use")
    last = last + 1
    g.prompts[last] = p
    return last
  end
  local function ask(kind)
    return function(a)
      assert(type(a.on_answer) == "function", kind .. " wants on_answer")
      if #(a.options or {}) > 0 or a.kind then assert(#a.options <= 9, kind .. ": too many options") end
      if a.text ~= nil then text(a.text, kind) end
      local ids = {}
      for i, o in ipairs(a.options or {}) do
        if type(o) == "string" then ids[tostring(i)] = true
        else text(o.text, kind .. " option"); if not o.why then ids[o.id or tostring(i)] = true end end
      end
      if kind == "call" or kind == "decide" and not a.options then ids.yes = true; ids.no = kind == "call" or nil end
      assert(next(ids) or kind == "talk" and a.text, kind .. ": nothing to choose")      -- a talk without options only says something
      last = last + 1
      g.panel = {id = last, kind = kind, spec = a, ids = ids}
      return last
    end
  end
  vh.talk, vh.call, vh.decide = ask("talk"), ask("call"), ask("decide")
  local calling = ask("phone_call")
  vh.phone_call = function(a)                    -- the call page of the phone: nil while the phone is away (g.inPhone)
    text(a.name, "phone_call name")
    assert(#(a.options or {}) >= 1 and #a.options <= 4, "phone_call wants 1 to 4 options")
    if not g.inPhone then return nil end
    return calling(a)
  end
  vh.note_close = function(id)
    if g.panel and g.panel.id == id then g.panel = nil end
    g.prompts[id] = nil
  end
  vh.note_keys = function() return "J", "N", "E" end
  function g.choose(id, why)
    local p = assert(g.panel, "no question is open")
    assert(id == nil or p.ids[id], "the question has no answer " .. tostring(id))
    g.panel = nil
    p.spec.on_answer(id, why or id == nil and "closed" or nil)
  end
  g.apps, g.badges = {}, {}
  local KINDS = {row = 1, head = 1, section = 1, text = 1, button = 1, step = 1, bar = 1, chart = 1, card = 1, photo = 1, input = 1, switch = 1, choice = 1, notice = 1}
  vh.phone_app = function(a)
    text(a.id, "phone_app id")
    text(a.name, "phone_app name")
    assert(type(a.view) == "function", "phone_app wants view")
    g.apps[a.id] = a
  end
  vh.phone_remove = function(id) g.apps[id] = nil end
  vh.phone_badge = function(id, count) assert(math.type(count) == "integer", "badge " .. tostring(count)); g.badges[id] = count end
  vh.phone_open = function(id, path) g.opened = {id, path} return true end
  function g.page(app, path)
    local p = assert(g.apps[app], "no app " .. app).view(path or "")
    if p == nil then return nil end
    assert(type(p) == "table" and #p <= 80, app .. ": no page")
    text(p.title, app .. " title")
    for i, it in ipairs(p) do
      local where = app .. " " .. (path or "") .. " item " .. i
      if type(it) == "string" then text(it, where)
      else
        local kind = it.kind or "row"
        assert(KINDS[kind], where .. ": kind " .. tostring(kind))
        if it.text ~= nil or kind ~= "chart" then text(it.text, where) end
        for _, k in ipairs({"sub", "right", "why", "open", "confirm"}) do assert(it[k] == nil or type(it[k]) == "string", where .. ": " .. k .. " is " .. tostring(it[k])) end
        local sort = type(it.picture)
        assert(it.picture == nil or math.type(it.picture) == "integer" or sort == "string" and it.picture ~= "" and #it.picture <= 60, where .. ": picture " .. tostring(it.picture))
        assert(it.face == nil or kind == "card", where .. ": a face belongs on a card")
        assert(it.tone == nil or ({good = 1, warn = 1, bad = 1, quiet = 1})[it.tone], where .. ": tone " .. tostring(it.tone))
        assert(it.on == nil or type(it.on) == "function", where .. ": on")
        assert(not (kind == "button" or kind == "step" or kind == "input" or kind == "switch" or kind == "choice") or it.on, where .. ": does nothing")
        if kind == "input" then assert(it.value == nil or type(it.value) == "string", where .. ": value"); assert(it.max == nil or it.max >= 1 and it.max <= 60, where .. ": max") end
        if kind == "switch" then assert(type(it.is) == "boolean", where .. ": is") end
        if kind == "choice" then assert(math.type(it.chosen) == "integer" and it.chosen >= 0 and it.chosen <= #it.fields and #it.fields >= 1 and #it.fields <= 8, where .. ": chosen " .. tostring(it.chosen)) end
        assert(not it.half or kind == "row" or kind == "button", where .. ": only a row or a button is a half")
        if kind == "bar" then assert(it.value == it.value and it.value, where .. ": value") end
        for _, v in ipairs(it.points or {}) do assert(v == v and math.abs(v) < 1e12, where .. ": point " .. tostring(v)) end
        for _, f in ipairs(it.fields or {}) do text(f[1], where); if kind ~= "choice" or f[2] ~= nil then text(f[2], where) end end
      end
    end
    if phone_audit then phone_audit(app, path or "", p) end      -- tests/phonepagestest.cpp draws it in the three languages
    return p
  end
  function g.item(app, path, name)
    for _, it in ipairs(g.page(app, path) or {}) do if type(it) == "table" and it.text:find(name, 1, true) then return it end end
  end
  function g.press(app, path, name, dir)
    local it = assert(g.item(app, path, name), app .. " " .. (path or "") .. ": no item " .. name)
    if it.why then return "off: " .. it.why end
    return assert(it.on, name .. " does nothing")(dir or 0)
  end
  function g.use(name)
    for _, p in pairs(g.prompts) do if p.text:find(name, 1, true) then p.on_use() return true end end
    return false
  end
end
