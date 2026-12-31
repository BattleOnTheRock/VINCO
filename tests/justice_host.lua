-- Several parts of Better Life at once, outside the game (plain Lua 5.4): each with a "vh" and a store of its own, all on one bus of
-- events and one clock. Days go by in fast motion: a step is half an hour of the game and 2.5 real seconds.
--   local W = dofile("justice_host.lua")(<better-life folder>, {parts = {"court", ...}, seed = 1, cash = 5000, bank = 20000})
--   W.start(part), W.stop(part)     a part is switched on or off; its store stays
--   W.days(n), W.hours(n), W.steps(n), W.beat(ms)   time goes by; beat: real time only
--   W.emit(event, v)                somebody else tells something;  W.heard(event) -> how often, the last one
--   W.answer(fn)                    fn(panel) -> the id of an answer, asked for every open question
--   W.use(text)                     a key on offer where you stand
--   W.need(part, name)              a local of the part, found through its functions;  W.put(part, name, value)
--   W.tester(part, expect)          the words of a mod's own test.lua, for cases that need nothing of the game
--   W.press(part, label), W.cfg(part)       a button of its pages; its settings
return function(root, o)
  local W = {ticks = 100000, minute = 9 * 60, cash = o.cash or 5000, bank = o.bank or 20000, wanted = 0, at = {x = 0, y = 0, z = 10}, who = "jason", part = {}, stores = {}, logs = {}, letters = {}, notes = {}, count = {}, last = {}, queue = {},
             mission = false, natives = o.natives or {}, vhs = {}, errors = 0, gun = 0, took = 0, gave = 0}
  math.randomseed(o.seed or 1)
  local function copy(v, depth)                  -- as the bus of the menu does it: only what JSON can hold
    if type(v) ~= "table" then assert(type(v) ~= "function" and type(v) ~= "userdata", "an event with a " .. type(v)) return v end
    assert((depth or 0) < 12, "an event that holds itself")
    local t = {}
    for k, x in pairs(v) do t[k] = copy(x, (depth or 0) + 1) end
    return t
  end
  local function json(v)
    if type(v) ~= "table" then return type(v) == "string" and string.format("%q", v) or tostring(v) end
    local keys, out = {}, {}
    for k in pairs(v) do keys[#keys + 1] = k end
    table.sort(keys, function(a, b) return tostring(a) < tostring(b) end)
    for i, k in ipairs(keys) do out[i] = (type(k) == "string" and string.format("%q:", k) or "") .. json(v[k]) end
    return "{" .. table.concat(out, ",") .. "}"
  end
  local BASE = os.time{year = 2030, month = 3, day = 1, hour = 0}
  local function date() return os.date("!*t", BASE + (W.minute // 1440) * 86400 + 43200) end
  local N = {
    ["PLAYER::PLAYER_PED_ID"] = function() return 7 end, ["PLAYER::GET_PLAYER_INDEX"] = function() return 0 end, ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return W.wanted end, ["PLAYER::GET_MAX_WANTED_LEVEL"] = function() return 5 end,
    ["PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"] = function(_, l) W.wanted = math.max(W.wanted, l) end, ["PLAYER::CLEAR_PLAYER_WANTED_LEVEL"] = function() W.wanted = 0 end,
    ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return e ~= nil and e ~= 0 end, ["ENTITY::GET_ENTITY_COORDS"] = function() return {x = W.at.x, y = W.at.y, z = W.at.z} end,
    ["ENTITY::SET_ENTITY_COORDS"] = function(e, p) if e == 7 and type(p) == "table" then W.at = {x = p.x, y = p.y, z = p.z} end end,
    ["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"] = function(e, p) if e == 7 and type(p) == "table" then W.at = {x = p.x, y = p.y, z = p.z} end end, ["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = function() return true end,
    ["ENTITY::GET_ENTITY_HEADING"] = function() return 0.0 end, ["ENTITY::GET_ENTITY_SPEED"] = function() return 0.0 end, ["ENTITY::GET_ENTITY_HEALTH"] = function() return 200 end, ["ENTITY::GET_ENTITY_MAX_HEALTH"] = function() return 200 end,
    ["PED::GET_VEHICLE_PED_IS_USING"] = function() return W.car end, ["PED::IS_PED_HUMAN"] = function() return true end, ["PED::IS_PED_ON_FOOT"] = function() return W.car == nil end,
    ["CLOCK::GET_CLOCK_YEAR"] = function() return date().year end, ["CLOCK::GET_CLOCK_MONTH"] = function() return date().month - 1 end, ["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = function() return date().day end,
    ["CLOCK::GET_CLOCK_HOURS"] = function() return W.minute % 1440 // 60 end, ["CLOCK::GET_CLOCK_MINUTES"] = function() return W.minute % 60 end,
    ["CLOCK::GET_CLOCK_DAY_OF_WEEK"] = function() return date().wday - 1 end, ["CLOCK::ADD_TO_CLOCK_TIME"] = function(h, m) W.minute = W.minute + h * 60 + m end,
    ["CAM::GET_GAMEPLAY_CAM_ROT"] = function() return {x = 0, y = 0, z = 0} end, ["CAM::IS_SCREEN_FADED_IN"] = function() return true end, ["WEAPON::HAS_PED_GOT_WEAPON"] = function(_, key) return (W.guns or {})[key] == true end,
    ["WEAPON::GET_BEST_PED_WEAPON"] = function() return next(W.guns or {}) or 0 end,
  }
  local hash = dofile((arg[0]:match("^(.*[/\\])") or "") .. "modsim/name_hash.lua")
  local function make(id)
    local P = {id = id, timers = {}, on = {}, frames = {}, stops = {}, rows = {}, cfg = {}, asks = {}, prompts = {}, no = 0}
    local store = W.stores[id] or {}
    W.stores[id] = store
    local vh = {}
    vh.ticks = function() return W.ticks end
    vh.game_time = vh.ticks
    vh.wait = function(ms) ms = math.max(1, ms or 0) 
      if not coroutine.isyieldable() then return W.beat(ms) end      -- a test that calls a part itself
      assert(W.may[coroutine.running()], "vh.wait works in functions of vh.after and vh.every only")      -- as in the menu
      coroutine.yield(ms)
    end
    vh.joaat = hash
    vh.log = function(...) local t = {} for i, v in ipairs({...}) do t[i] = tostring(v) end W.logs[#W.logs + 1] = string.format("%s %4.1f  %s", id, W.minute / 1440, table.concat(t, " ")) end
    vh.notify = function(t) assert(type(t) == "string" and not t:find("nil", 1, true) and not t:find("table:", 1, true), id .. ": a notice " .. tostring(t)) W.notes[#W.notes + 1] = t vh.log("notice: " .. t) end
    vh.note = function(t) if type(t) == "string" then return vh.notify(t) end vh.notify((t.title and t.title .. ": " or "") .. t.text .. (t.amount and " " .. t.amount or "")) return true end
    vh.translate = function(t) assert(type(t) == "string") return t end
    vh.read_file = function(name) local f = io.open(root .. "/" .. (o.folder and o.folder[id] or "parts/" .. id) .. "/" .. name, "rb") if not f then return nil end local t = f:read("a") f:close() return (t:gsub("\r\n", "\n")) end
    vh.store = {get = function(k, d) local v = store[k] if v == nil then return d end return copy(v) end, set = function(k, v) store[k] = copy(v) end, delete = function(k) store[k] = nil end}
    local function timer(ms, fn, every) local t = {at = W.ticks + ms, fn = fn, every = every and ms or nil} P.timers[#P.timers + 1] = t return t end
    vh.every, vh.after = function(ms, fn) return timer(ms, fn, true) end, function(ms, fn) return timer(ms, fn, false) end
    vh.cancel = function(t) if type(t) == "table" then t.dead = true end end
    vh.on = function(name, fn) P.on[name] = P.on[name] or {} table.insert(P.on[name], fn) return fn end
    vh.off = function() end
    vh.json = {encode = json}
    vh.emit = function(name, v) if v ~= nil then local size = #json(v) assert(size < 32768, name .. " is too large for an event: " .. size) end W.queue[#W.queue + 1] = {name, copy(v), id} return true end
    vh.on_frame, vh.on_stop = function(fn) P.frames[#P.frames + 1] = fn end, function(fn) P.stops[#P.stops + 1] = fn end
    vh.native = function(name, ...) local f = W.natives[name] or N[name] if f then return f(...) end return name:find("::_*[A-Z]*_?IS_") and false or nil end
    vh.mission = function() return W.mission end
    vh.paused = function() return false end
    vh.cash, vh.bank = function() return W.cash end, function() return W.bank end
    local function whole(a, most) assert(math.type(a) == "integer" and a >= 1 and a <= most, id .. ": a sum of " .. tostring(a)) end
    vh.cash_take = function(a) whole(a, 20000) if a > W.cash then return false, "not enough money" end W.cash, W.took = W.cash - a, W.took + a return true end
    vh.cash_add = function(a) whole(a, 5000) if W.cash + a > 20000 then return false, "the wallet is full" end W.cash, W.gave = W.cash + a, W.gave + a return true end
    vh.bank_take = function(a) whole(a, 10000000) if a > W.bank then return false, "not enough money" end W.bank, W.took = W.bank - a, W.took + a return true end
    vh.bank_add = function(a) whole(a, 10000000) W.bank, W.gave = W.bank + a, W.gave + a return true end
    vh.model_key = function(e) return e end
    vh.model_name = function(k) return k == 7 and (W.who == "lucia" and "player_lucia" or "player_jason") or "a_m_y_someone", "ped" end
    vh.weapon = function() return W.gun end
    vh.nearby_people, vh.nearby_vehicles = function() return {} end, function() return {} end
    vh.street = function() return "Ocean Drive", nil, "Ocean Beach", "Vice Beach" end
    vh.road_near = function(p) return {x = p.x + 5, y = p.y, z = p.z}, 0 end
    vh.units = function() return "metric" end
    vh.better = {running = function(part) return W.part[part] ~= nil end}
    vh.dim = function() end
    vh.hud = {hint = function() end, tip = function() end, toast = function() end, clear = function() end}
    local function ask(kind)
      return function(a)
        P.no = P.no + 1
        assert(type(a.on_answer) == "function", kind .. " wants on_answer")
        for _, x in ipairs(a.options or {}) do assert(type(x) == "string" or type(x.text) == "string" and #x.text > 0, kind .. ": an option without words") end
        P.asks[#P.asks + 1] = {no = P.no, kind = kind, part = id, spec = a, name = a.name or a.title or "", text = a.text or "", options = a.options or {}}
        return P.no
      end
    end
    vh.talk, vh.call, vh.decide = ask("talk"), ask("call"), ask("decide")
    vh.prompt = function(p) P.no = P.no + 1 P.prompts[P.no] = p return P.no end
    vh.note_close = function(no) P.prompts[no] = nil for i = #P.asks, 1, -1 do if P.asks[i].no == no then table.remove(P.asks, i) end end end
    vh.task_line = function() end
    vh.has = function(path) local t = vh for word in path:gmatch("[^.]+") do t = type(t) == "table" and rawget(t, word) or nil end return t ~= nil end
    vh.page = function(title)
      local p = {}
      local function row(kind, label, fn, more) P.rows[#P.rows + 1] = {kind = kind, label = label, fn = fn, page = title, more = more} return #P.rows end
      p.action = function(_, label, fn) return row("action", label, fn) end
      p.status = function(_, label, fn) return row("status", label, fn) end
      p.toggle = function(_, label, on, fn) return row("toggle", label, fn, on) end
      p.choice = function(_, label, list, at, fn) return row("choice", label, fn, list) end
      p.slider = function(_, label, _, _, _, _, fn) return row("slider", label, fn) end
      p.key = function(_, _, label, _, fn) return row("key", label, fn) end
      for _, k in ipairs({"section", "help", "info", "link"}) do p[k] = function(_, label) return row(k, tostring(label)) end end
      p.set, p.open, p.title = function() end, function() end, function() end
      p.clear = function() for i = #P.rows, 1, -1 do if P.rows[i].page == title then table.remove(P.rows, i) end end end
      p.settings = function(_, list, changed)
        for _, e in ipairs(list) do local v = store["cfg." .. e.id] if v == nil and o.cfg and o.cfg[id] then v = o.cfg[id][e.id] end if v == nil then v = e.default end P.cfg[e.id] = v end
        P.changed = changed
        return P.cfg
      end
      return p
    end
    if o.vh then o.vh(vh, id) end                -- a test with a world of its own (closed_off_test.lua)
    setmetatable(vh, {__index = function() return function() return nil end end})      -- anything else answers with nothing, and vh.has does not see it
    P.vh = vh
    return P
  end
  -- Everything a part does runs in a coroutine, so that vh.wait really waits: the clock goes on, and the part with it when it is time.
  local waiting, idle = {}, nil
  W.may = setmetatable({}, {__mode = "k"})       -- the coroutines that run a timer: only they may wait
  local function worker(job)
    while true do
      W.may[coroutine.running()] = job.timer ~= nil
      local ok, err = xpcall(job.fn, debug.traceback, table.unpack(job, 1, job.n))
      if not ok then W.errors = W.errors + 1 W.firstError = W.firstError or job.P.id .. " (" .. (job.timer and "a timer" or job.what) .. "): " .. tostring(err) end
      if job.timer then job.timer.busy = nil end
      job = coroutine.yield()                    -- nothing: done, and ready for the next
    end
  end
  local function go(co, P, job)
    local ok, ms = coroutine.resume(co, job)
    assert(ok, ms)
    if ms then waiting[#waiting + 1] = {co = co, P = P, at = W.ticks + ms} else idle = co end
  end
  local function call(P, what, fn, ...)
    local co = idle or coroutine.create(worker)
    idle = nil
    go(co, P, {P = P, what = what, fn = fn, timer = type(what) == "table" and what or nil, n = select("#", ...), ...})
  end
  local function wake()                          -- who has waited long enough; a part that was switched off never wakes
    if #waiting == 0 then return end
    local now, later = {}, {}
    for _, w in ipairs(waiting) do local l = W.ticks >= w.at and now or later l[#l + 1] = w end
    waiting = later
    for _, w in ipairs(now) do if W.part[w.P.id] == w.P then go(w.co, w.P) end end
  end
  function W.start(id)
    local P = make(id)
    local src = assert(P.vh.read_file("main.lua"), "no part " .. id)
    W.part[id] = P
    call(P, "its start", assert(load(src, "@" .. id .. "/main.lua", "t", setmetatable({vh = P.vh}, {__index = _G}))))
    return P
  end
  function W.stop(id) local P = W.part[id] for _, fn in ipairs(P.stops) do call(P, "its end", fn) end W.part[id] = nil end
  local function each(fn) for _, id in ipairs(o.parts) do if W.part[id] then fn(W.part[id]) end end for id, P in pairs(W.part) do local known = false for _, x in ipairs(o.parts) do known = known or x == id end if not known then fn(P) end end end
  function W.emit(name, v) W.queue[#W.queue + 1] = {name, copy(v), "test"} end
  local function deliver()
    for _ = 1, 40 do
      if #W.queue == 0 then return end
      local now = W.queue
      W.queue = {}
      for _, e in ipairs(now) do
        W.count[e[1]], W.last[e[1]] = (W.count[e[1]] or 0) + 1, e[2]
        if e[1] == "mail" then W.letters[#W.letters + 1] = {day = W.minute // 1440, subject = e[2].subject, text = e[2].text, from = e[2].sender} assert(#e[2].text <= 700 and not e[2].text:find("nil", 1, true), "a letter that can be read: " .. e[2].text) end
        each(function(P) for _, fn in ipairs(P.on[e[1]] or {}) do call(P, "event " .. e[1], fn, e[1], copy(e[2])) end end)
      end
    end
    error("events answer each other without an end: " .. W.queue[1][1])
  end
  local function panels()
    each(function(P)
      for _, a in ipairs(table.move(P.asks, 1, #P.asks, 1, {})) do
        local id = W.policy and W.policy(a)
        a.since = a.since or W.ticks
        if id ~= nil or W.ticks - a.since > (a.spec.seconds or 30) * 1000 then
          for i = #P.asks, 1, -1 do if P.asks[i] == a then table.remove(P.asks, i) end end
          for i, x in ipairs(a.options) do if type(x) == "table" and (x.id or tostring(i)) == id then assert(not x.why, P.id .. ": " .. x.text .. " is off: " .. tostring(x.why)) end end
          call(P, "an answer", a.spec.on_answer, id, id == nil and "time" or nil)
          deliver()
        end
      end
    end)
  end
  function W.beat(ms)                              -- real time goes by, in steps of a quarter of a second
    local till = W.ticks + (ms or 250)
    repeat
      W.ticks = math.min(till, W.ticks + 250)
      each(function(P)
        for _, fn in ipairs(P.frames) do call(P, "a frame", fn) end
        for i = 1, #P.timers do
          local t = P.timers[i]
          if not t.dead and W.ticks >= t.at then if t.every then t.at = W.ticks + t.every else t.dead = true end if not t.busy then t.busy = true call(P, t, t.fn) end end
        end
        for i = #P.timers, 1, -1 do if P.timers[i].dead then table.remove(P.timers, i) end end
      end)
      wake()
      deliver()
      panels()
    until W.ticks >= till
  end
  function W.steps(count, by)
    for _ = 1, count do
      W.minute = W.minute + (by or 30)
      W.ticks = W.ticks + 2000                     -- most of it in one go, so that 200 days take seconds
      W.beat(500)
      if W.each then W.each() end
    end
  end
  function W.hours(count) W.steps(count * 2) end
  function W.days(count) if count > 60 then W.steps(count * 24, 60) else W.steps(count * 48) end end      -- the long time after a story in whole hours
  function W.till(days, fn) for _ = 1, days * 48 do if fn() then return true end W.steps(1) end return fn() and true or false end
  function W.heard(name) return W.count[name] or 0, W.last[name] end
  function W.answer(fn) W.policy = fn end
  local function search(id, name, chunk)
    local P, seen, todo = W.part[id], {}, {}
    local function add(f) if type(f) == "function" and not seen[f] then seen[f] = true todo[#todo + 1] = f end end
    for _, list in pairs(P.on) do for _, f in ipairs(list) do add(f) end end
    for _, t in ipairs(P.timers) do add(t.fn) end
    for _, r in ipairs(P.rows) do add(r.fn) end
    for _, f in ipairs(P.frames) do add(f) end for _, f in ipairs(P.stops) do add(f) end add(P.changed)
    local at = 1
    while todo[at] do
      local f, i = todo[at], 1
      at = at + 1
      local home = debug.getinfo(f, "S").source
      while true do
        local n, v = debug.getupvalue(f, i)
        if not n then break end
        if n == name and (chunk and home == chunk or not chunk and home:find(id .. "/main.lua", 1, true)) then return f, i, v end
        add(v)
        if type(v) == "table" and at < 4000 then for _, x in pairs(v) do add(x) end end
        i = i + 1
      end
    end
  end
  function W.need(id, name, chunk) local f, _, v = search(id, name, chunk) assert(f, id .. " has no " .. name) return v end
  function W.put(id, name, value, chunk) local f, i = search(id, name, chunk) assert(f, id .. " has no " .. name) debug.setupvalue(f, i, value) end
  function W.press(id, label) for _, r in ipairs(W.part[id].rows) do if r.kind == "action" and r.label == label then call(W.part[id], label, r.fn) deliver() return end end error(id .. " has no row " .. label) end
  function W.use(text)                           -- a key on offer, where you stand; its words, or nil
    for _, P in pairs(W.part) do
      for no, p in pairs(P.prompts) do
        if p.text:find(text, 1, true) and (not p.at or math.sqrt((p.at.x - W.at.x) ^ 2 + (p.at.y - W.at.y) ^ 2) <= (p.radius or 3) + 1) then P.prompts[no] = nil call(P, p.text, p.on_use) deliver() return p.text end
      end
    end
  end
  function W.cfg(id) return W.part[id].cfg end
  function W.said(text) for i = #W.notes, 1, -1 do if W.notes[i]:find(text, 1, true) then return true end end for i = #W.letters, 1, -1 do if (W.letters[i].subject .. " " .. W.letters[i].text):find(text, 1, true) then return true end end return false end
  -- The words of test.lua (docs/mod-tests.md) for one part, so that a case which needs nothing of the game can stand in a test here
  -- and not in the 300 s of the mod's own: need, set, fake, fakeVh, wait, till, emit, mark, sent, told, panel, answer, press, purse.
  function W.tester(id, expect)
    local T, sent, from = {ok = expect}, {}, 1
    local emit = W.part[id].vh.emit
    W.part[id].vh.emit = function(name, v) sent[#sent + 1] = {name, copy(v)} return emit(name, v) end      -- counted at once
    T.need = function(name, chunk) return W.need(id, name, chunk) end
    T.get = T.need
    T.set = function(name, value, chunk) return W.put(id, name, value, chunk) end
    T.fake = function(name, v) W.natives[name] = type(v) == "function" and v or function() return v end end
    T.fakeVh = function(name, fn) rawset(W.part[id].vh, name, fn) end
    T.wait, T.emit = W.beat, W.emit
    T.till = function(ms, fn) for _ = 1, math.ceil(ms / 250) do if fn() then return true end W.beat(250) end return fn() and true or false end
    T.mark = function() from = #sent + 1; T.notes = #W.notes end
    T.sent = function(name) local n, last = 0, nil for i = from, #sent do if sent[i][1] == name then n, last = n + 1, sent[i][2] end end return n, last end
    T.told = function(text) for i = (T.notes or 0) + 1, #W.notes do if W.notes[i]:find(text, 1, true) then return true end end return false end
    T.notices = function() return table.concat(W.notes, " | ", (T.notes or 0) + 1) end
    T.panel = function()                          -- the open question, or a key on offer where you stand
      local P = W.part[id]
      if #P.asks > 0 then return P.asks[#P.asks] end
      for _, p in pairs(P.prompts) do if not p.at or math.sqrt((p.at.x - W.at.x) ^ 2 + (p.at.y - W.at.y) ^ 2) <= (p.radius or 3) + 1 then return {kind = "prompt", text = p.text, options = {}} end end
    end
    T.answer = function(answer, why)
      if answer == "use" then return assert(W.use(T.panel().text), "nothing to use") end
      local P = W.part[id]
      local a = assert(table.remove(P.asks), "no question is open")
      call(P, "an answer", a.spec.on_answer, answer, why)
      deliver()
    end
    T.press = function(label) W.press(id, label) end
    T.purse = function(cash, bank) if cash then W.cash, W.bank = cash, bank or W.bank end return W.cash end
    T.mark()
    return T
  end
  for _, id in ipairs(o.parts) do W.start(id) end
  W.beat(1000)
  return W
end
