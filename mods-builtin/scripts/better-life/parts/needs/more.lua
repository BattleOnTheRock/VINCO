-- Needs, the second half: what a meal does for the next hours, coffee, the hour you sleep at, cooking, a delivery, the midday
-- heat, training, a bad stomach, and two habits that are off until you switch them on.
-- All of it is counted by the game's clock in the character's own values (values.x), so it is kept with them, and a value that
-- is not there counts for nothing.
--   what you feel       two factors, how fast your breath goes and how fast it comes back. Needs sets them, or Status effects
--                       when it runs (event "body": breath, recover); the heat goes into the one place that makes you sway
--   the kitchen         event "at_home" {kitchen, gym} of Home and sleep, every few seconds while you are at a home of yours
--   groceries           event "groceries" {list = {{id, name, n}}} of the Market apps; without them this page sells the three
--                       things a recipe needs
--   a delivery          "service_ask" {kind = "delivery"} to City services; nobody answers: the food is there, as it always was
--   strength            PED::_0x382010F8E2E729CB (type 2, your fists), as Firefights uses it; when Firefights runs, that part
--                       sets it with this share in it. lungs: SET_PED_MAX_TIME_UNDERWATER, unless Hardcore sets it
-- Seen in the game: nothing of it yet.

return function(vh, C)
  local S, cfg, clamp, me, warn = C.S, C.cfg, C.clamp, C.me, C.warn
  local X = {}
  local function n(name, ...) return vh.native(name, ...) end
  local function runs(id) return vh.better ~= nil and vh.better.running(id) == true end
  local function save() vh.store.set("cfg", cfg) end
  local function x()                              -- the character's own; nil before one is known
    local v = C.values()
    if not v then return end
    if type(v.x) ~= "table" then v.x = {} end
    return v.x
  end
  local function num(t, k) return tonumber(t and t[k]) or 0 end
  local function less(t, k, by)                   -- a countdown in minutes of the clock; true when it just ended
    local was = num(t, k)
    if was <= 0 then return false end
    t[k] = was > by and was - by or nil
    return was <= by
  end
  local function free()                           -- may you sit down to something now
    local p = me()
    if not p or not x() then return end
    if not S.free() then
      vh.notify("Needs: " .. (vh.has("mission") and vh.mission() == true and "not in a mission" or (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) > 0 and "not while the police are after you" or "not now"))
      return
    end
    if S.car(p) then vh.notify("Needs: get out of the car first") return end
    return p
  end
  local function pay(price)
    local ok, why = vh.cash_take(price)
    if ok then vh.emit("expense", {from = "needs", what = "food and drink", sum = price}) else vh.notify("Needs: not paid - " .. tostring(why)) end
    return ok
  end

  -- ---------------------------------------------------------------- food: hold = minutes it lasts, slow = how fast you get hungry meanwhile
  local KIND = {
    snack = {name = "a snack", hold = 180, slow = 0.35},
    fast = {name = "fast food", hold = 300, slow = 0.6, heavy = 180},
    meal = {name = "a proper meal", hold = 480, slow = 0.5},
    cooked = {name = "home cooking", hold = 600, slow = 0.5, calm = 0.2},
  }
  X.KIND = KIND
  function X.ate(kind, what)                      -- what: a word for it, so that variety can be told
    local k, t = KIND[kind], x()
    if not k or not t then return end
    local hold = k.hold
    if kind ~= "snack" then
      t.last = type(t.last) == "table" and t.last or {}
      table.insert(t.last, 1, tostring(what or kind))
      t.last[4] = nil
      local a, b, c = t.last[1], t.last[2], t.last[3]
      if c and a ~= b and b ~= c and a ~= c then hold = hold * 1.25; C.calm(0.05)
      elseif a == b and b == c then hold = hold * 0.5 end          -- the third time the same
    end
    if hold > num(t, "hold") then t.hold, t.slow = hold, k.slow end
    if k.heavy then t.heavy = k.heavy end
    if k.calm then C.calm(k.calm) end
    vh.log(string.format("needs: %s (%s) holds %d minutes of the clock", k.name, tostring(what or kind), hold // 1))
  end
  function X.coffee()                             -- four hours awake, then all the more tired
    local t = x()
    if not t then return end
    if num(t, "awake") > 0 then C.calm(-0.1) end  -- one on top of the other goes to the nerves
    t.awake, t.crash = 240, nil
  end
  function X.bad(why)                             -- something was off: it begins an hour later
    local t = x()
    if not t or not cfg.stomach or num(t, "ill") > 0 then return end
    t.illIn = 60
    vh.log("needs: a bad stomach in an hour (" .. why .. ")")
  end
  function X.cure(minutes)
    local t = x()
    if not t or num(t, "ill") + num(t, "illIn") <= 0 then return false end
    t.illIn = nil
    t.ill = num(t, "ill") > minutes and t.ill - minutes or nil
    if not t.ill then vh.notify("Needs: your stomach is fine again") end
    return true
  end

  -- ---------------------------------------------------------------- habits, each behind its own switch
  local HABITS = {
    smoke = {hours = 5, want = "You want a cigarette", free = "Three days without a cigarette: you are free of it"},
    wine = {hours = 12, want = "You want a drink", free = "Three days without a drink: you are free of it"},
  }
  local function habit(k) local t = x(); if not t then return end; if type(t[k]) ~= "table" then t[k] = {} end; return t[k] end
  function X.took(k, share)                       -- share: how much deeper it goes, 0 to 1
    if not cfg[k] then return end
    local h = habit(k)
    if h then h.deep, h.want, h.without, h.told = math.min(1, num(h, "deep") + share), nil, nil, nil end
  end
  local function habits(passed)
    for k, H in pairs(HABITS) do
      local h = cfg[k] and habit(k)
      if h and num(h, "deep") > 0 then
        h.without = num(h, "without") + passed
        h.deep = math.max(0, h.deep - passed / 14400)
        if h.deep > 0.15 then h.want = math.min(1, num(h, "want") + passed / (H.hours * 60) * (0.5 + h.deep)) end
        if num(h, "want") >= 0.6 then
          C.calm(-passed / 700 * h.want)
          if not h.told then h.told = true; if cfg.warn then warn(H.want) end end
        end
        if h.without >= 4320 then local t = x(); t[k] = nil; vh.notify("Needs: " .. H.free) end
      end
    end
  end
  function X.craving(k) return cfg[k] and num(habit(k), "want") or 0 end

  -- ---------------------------------------------------------------- the clock
  -- passed: minutes of the clock, 1 to 30. o: {sprint, swim, riding, roof, rain, wet, warmth}. -> factors for food, water, rest
  function X.tick(passed, hour, o)
    local t, v = x(), C.values()
    if not t then return 1, 1, 1 end
    local f, d, r = 1, 1, 1
    if num(t, "hold") > 0 then f = num(t, "slow") > 0 and t.slow or 0.5; less(t, "hold", passed) end
    if num(t, "heavy") > 0 then r = r * 1.25; less(t, "heavy", passed) end
    if num(t, "crash") > 0 then v.rest = clamp(v.rest - 0.25 * math.min(passed, t.crash) / 120, 0, 1); less(t, "crash", passed) end
    if num(t, "awake") > 0 then
      r = 0
      if less(t, "awake", passed) then t.crash = 120; if cfg.warn then warn("The coffee wears off: you get twice as tired now") end end
    end
    if X.rhythm() then r = r * 0.85 end
    if less(t, "illIn", passed) then t.ill = 1440; if cfg.warn then warn("Something you ate was off. Medicine, a clinic or a day of rest helps") end end
    if num(t, "ill") > 0 then f, d = f * 1.3, d * 1.8; less(t, "ill", passed) end
    less(t, "sore", passed)
    for _, k in ipairs({"power", "stamina", "lungs"}) do if num(t, k) > 0 then t[k] = math.max(0, t[k] - passed / 1440) end end
    habits(passed)
    -- the midday sun: about 25 minutes of the clock at a run, less in thick clothes, more in light ones
    local sun = cfg.heat and hour >= 11 and hour < 17 and o.rain < 0.15 and not o.roof and not o.riding and not o.swim and o.wet < 0.2
    local was = num(t, "heat")
    local to = was
    if sun and o.sprint then to = was + passed / 25 * (o.warmth and clamp(0.6 + o.warmth, 0.6, 1.5) or 1)
    else to = was - passed / (o.swim and 5 or sun and 40 or 15) end
    t.heat = clamp(to, 0, 1)
    if t.heat >= 0.6 and was < 0.6 and cfg.warn then warn("You are getting too hot: shade, water, light clothes") end
    if t.heat >= 1 and not t.dizzy then t.dizzy = true; vh.log("needs: too hot, dizzy"); if cfg.warn then warn("The heat makes you dizzy: out of the sun") end
    elseif t.heat < 0.5 then t.dizzy = nil end
    if t.heat == 0 then t.heat = nil end
    return f, d, r
  end
  function X.drank(share) local t = x(); if t and share > 0 and t.heat then t.heat = math.max(0, t.heat - share) end end
  function X.slept(hours)
    local t = x()
    if not t then return end
    for _, k in ipairs({"hold", "heavy", "awake", "crash", "ill", "illIn", "sore"}) do less(t, k, hours * 60) end
    t.heat, t.dizzy = nil, nil
    if hours < 5 then return end
    local day, at = S.day(), S.minute() % 1440
    if t.sleptDay == day then return end           -- a second time on the same day tells nothing
    local off = t.wokeAt and math.abs(at - t.wokeAt) or 1440
    off = math.min(off, 1440 - off)
    local again = off <= 90 and t.sleptDay and day - t.sleptDay <= 2
    t.nights, t.wokeAt, t.sleptDay = again and num(t, "nights") + 1 or 1, at, day
    if t.nights == 3 then vh.notify("Needs: three nights at the same time. You feel stronger") end
  end
  function X.rhythm() local t = x(); return num(t, "nights") >= 3 and S.day() - num(t, "sleptDay") <= 2 end

  -- ---------------------------------------------------------------- what you feel
  function X.breath()                             -- how fast it goes; under 1 is better
    local t = x()
    if not t then return 1 end
    local deep = cfg.smoke and num(type(t.smoke) == "table" and t.smoke or nil, "deep") or 0
    return math.floor(((1 - 0.15 * math.floor(num(t, "stamina") / 10) / 10) * (X.rhythm() and 0.95 or 1) * (1 + 0.15 * math.floor(deep * 10) / 10)) * 1000 + 0.5) / 1000
  end
  function X.recover()                            -- how fast it comes back; over 1 is better
    local t = x()
    if not t then return 1 end
    local bad = math.max(X.craving("smoke"), X.craving("wine")) >= 0.9 and 0.85 or 1
    return math.floor((1 + 0.15 * math.floor(num(t, "lungs") / 10) / 10) * (num(t, "heavy") > 0 and 0.85 or 1) * (num(t, "sore") > 0 and 0.85 or 1) * (num(t, "ill") > 0 and 0.7 or 1) * bad * 1000 + 0.5) / 1000
  end
  function X.sway() local t = x(); return t and t.dizzy and 0.25 or 0 end
  function X.tell(b)                              -- into the event "body"
    local t = x()
    if not t then return end
    b.breath, b.recover = X.breath(), X.recover()
    b.heat, b.ill, b.sore, b.heavy = math.floor(num(t, "heat") * 100 + 0.5), math.ceil(num(t, "ill") / 60), math.ceil(num(t, "sore") / 60), math.ceil(num(t, "heavy") / 60)
    b.awake, b.crash, b.hold, b.rhythm = math.ceil(num(t, "awake") / 60), math.ceil(num(t, "crash") / 60), math.ceil(num(t, "hold") / 60), X.rhythm()
    b.power, b.stamina, b.lungs = math.floor(num(t, "power")), math.floor(num(t, "stamina")), math.floor(num(t, "lungs"))
    b.fists = X.fists()                           -- Firefights sets it while it runs, with its own row on top
    b.craving = math.floor(math.max(X.craving("smoke"), X.craving("wine")) * 100 + 0.5)
  end
  function X.fists()                              -- 1.0 to 1.3
    local t = x()
    return t and cfg.train and cfg.mode > 1 and 1 + 0.3 * math.floor(num(t, "power") / 10) / 10 or 1.0
  end
  local fists, air = 1.0, 30.0                    -- what this part told the game last
  local function strong(ped, now)
    local t = x()
    local want = X.fists()
    if runs("firefights") then fists = 1.0        -- that part sets it, with our share in it
    elseif want ~= fists then pcall(n, "PED::_0x382010F8E2E729CB", ped, 2, want); fists = want; vh.log(string.format("needs: your fists x%.2f", want)) end
    want = cfg.train and cfg.mode > 1 and 30.0 + 15.0 * math.floor(num(t, "lungs") / 10) / 10 or 30.0
    if runs("hardcore") then air = 30.0
    elseif want ~= air then n("PED::SET_PED_MAX_TIME_UNDERWATER", ped, want); air = want end
  end
  X.strong = strong
  function X.back(ped)
    if not ped then return end
    if fists ~= 1.0 then pcall(n, "PED::_0x382010F8E2E729CB", ped, 2, 1.0) end
    if air ~= 30.0 then n("PED::SET_PED_MAX_TIME_UNDERWATER", ped, 30.0) end
    fists, air = 1.0, 30.0
  end
  function X.reload() fists, air = 1.0, 30.0 end

  -- ---------------------------------------------------------------- something that takes a while: a line at the top, a posture, walk away to stop
  local busy
  local function takes(id, left, seconds, pose, done)
    local ped = me()
    if busy or not ped then return vh.notify("Needs: one thing at a time") end
    local mine = {ped = ped, from = S.pos(ped), pose = pose}
    busy = mine
    if pose then S.pose(ped, pose) end
    vh.after(0, function()
      local t0 = vh.ticks()
      while busy == mine do
        local gone = (vh.ticks() - t0) / 1000
        if gone >= seconds then break end
        if me() ~= ped or not S.alive(ped) or S.far(S.pos(ped), mine.from) > 3 then mine.off = true break end
        vh.task_line(id, {left = left, mid = "Walk away to stop", right = math.ceil(seconds - gone) .. " s", progress = clamp(gone / seconds, 0, 1)})
        vh.wait(500)
      end
      vh.task_line(id)
      if busy ~= mine then return end
      busy = nil
      if pose and S.alive(ped) then S.still(ped) end
      if mine.off then return vh.notify("Needs: stopped") end
      done(ped)
    end)
  end
  function X.stop()                               -- the part ends, or a load: nobody stays in a posture
    local b = busy
    busy = nil
    if b and b.pose and S.alive(b.ped) then S.still(b.ped) end
  end

  -- ---------------------------------------------------------------- the kitchen
  local GOODS = {                                 -- id, name, days it keeps
    {"eggs", "eggs", 5}, {"cheese", "cheese", 5}, {"tomatoes", "tomatoes", 4}, {"rice", "rice", 30}, {"beans", "beans", 30}, {"onions", "onions", 12},
    {"chicken", "chicken", 3}, {"tortillas", "tortillas", 6}, {"peppers", "peppers", 5}, {"shrimp", "shrimp", 2}, {"pasta", "pasta", 30}, {"fish", "fish", 2},
    {"potatoes", "potatoes", 12}, {"bread", "bread", 4}, {"pork", "pork", 3}, {"meat", "meat", 3}, {"snacks", "snacks", 30},
  }
  local KEEPS, NAMED = {}, {}
  for _, g in ipairs(GOODS) do KEEPS[g[1]], NAMED[g[1]] = g[3], g[2] end
  local RECIPES = {
    {"Omelette", 9, "eggs", "cheese", "tomatoes"}, {"Rice and beans", 7, "rice", "beans", "onions"}, {"Chicken tacos", 12, "chicken", "tortillas", "peppers"},
    {"Shrimp pasta", 16, "shrimp", "pasta", "tomatoes"}, {"Baked fish with potatoes", 14, "fish", "potatoes", "peppers"}, {"Cuban sandwich", 11, "bread", "pork", "cheese"},
    {"Hunter's stew", 15, "meat", "potatoes", "onions"},              -- what the part Outdoors brings home counts here
  }
  X.RECIPES = RECIPES
  local function pantry() local t = x(); if not t then return {} end; if type(t.pantry) ~= "table" then t.pantry = {} end; return t.pantry end
  local function off(id) local g = pantry()[id]; return type(g) == "table" and S.day() - num(g, "day") > KEEPS[id] end
  function X.put(id, count)
    local p = pantry()
    local g = type(p[id]) == "table" and p[id] or {n = 0}
    if off(id) then g.n = 0 end                   -- the old goes out when the new comes in
    g.n, g.day = math.min(20, num(g, "n") + count), S.day()
    p[id] = g
  end
  local function match(id, name)                  -- a thing of the market -> one of ours
    id, name = string.lower(tostring(id or "")), string.lower(tostring(name or ""))
    if NAMED[id] then return id end
    for _, g in ipairs(GOODS) do
      local stem = g[1]:gsub("e?s$", "")
      if name:find(stem, 1, true) or id:find(stem, 1, true) then return g[1] end
    end
    return "snacks"
  end
  vh.on("groceries", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" or not x() then return end
    local count = 0
    for i, g in ipairs(v.list) do
      if i > 24 then break end
      if type(g) == "table" then
        local c = clamp(math.floor(tonumber(g.n) or 1), 1, 20)
        X.put(match(g.id, g.name), c)
        count = count + c
      end
    end
    if count > 0 then C.save(); vh.notify("Needs: " .. count .. " things for the kitchen") end
  end)
  local homeAt, home = -99999, nil
  vh.on("at_home", function(_, v) if type(v) == "table" then home, homeAt = v, vh.ticks() end end)
  function X.kitchen() return home ~= nil and vh.ticks() - homeAt < 12000 and home.kitchen == true end
  local function missing(r)
    local list = {}
    for i = 3, 5 do if num(pantry()[r[i]], "n") < 1 then list[#list + 1] = NAMED[r[i]] end end
    return list
  end
  cfg.recipe = clamp(math.floor(tonumber(cfg.recipe) or 1), 1, #RECIPES)
  local function take(r)                          -- the three things of a recipe -> was one of them off
    local old = false
    for i = 3, 5 do
      old = old or off(r[i])
      local g = pantry()[r[i]]
      g.n = g.n - 1
      if g.n <= 0 then pantry()[r[i]] = nil end
    end
    return old
  end
  -- Home and sleep cooks in the same kitchen: "larder_ask" {id} -> "larder" {id, ok, what}. The recipe you chose, else whatever is there.
  vh.on("larder_ask", function(_, v)
    if type(v) ~= "table" or not v.id or not x() then return end
    local r = RECIPES[cfg.recipe]
    if #missing(r) > 0 then
      r = nil
      for _, o in ipairs(RECIPES) do if #missing(o) == 0 then r = o break end end
    end
    if not r then return vh.emit("larder", {id = v.id, ok = false}) end
    if take(r) then X.bad("old " .. r[1]) end
    C.save()
    vh.log("needs: Home cooks " .. r[1])
    vh.emit("larder", {id = v.id, ok = true, what = r[1]})
  end)
  function X.cook()
    if not free() then return end
    if not X.kitchen() then return vh.notify("Needs: you need a home with a kitchen, and to be there") end
    local r = RECIPES[cfg.recipe]
    local want = missing(r)
    if #want > 0 then return vh.notify("Needs: missing: " .. table.concat(want, ", ")) end
    takes("cook", "Cooking: " .. r[1], 10, nil, function()
      if #missing(r) > 0 then return end
      local old = take(r)
      C.give(0.75, 0.1, 0, "Needs: " .. r[1] .. ", home-made")
      X.ate("cooked", r[1])
      if old then X.bad("old " .. r[1]) end
      vh.emit("cooked", {from = "needs", what = r[1]})
    end)
  end
  function X.shop()                               -- without the Market apps: the three things of the recipe
    local r = RECIPES[cfg.recipe]
    if not x() then return end
    local price = S.cost(r[2])
    if not pay(price) then return end
    for i = 3, 5 do X.put(r[i], 1) end
    C.save()
    vh.notify("Needs: " .. r[3] .. ", " .. r[4] .. " and " .. r[5] .. " for $" .. price)
  end
  function X.fridge()                             -- a bite between meals
    local g = pantry().snacks
    if num(g, "n") < 1 then return vh.notify("Needs: no snacks in the kitchen") end
    if not X.kitchen() then return vh.notify("Needs: they are at home, in the kitchen") end
    local old = off("snacks")
    g.n = g.n - 1
    if g.n <= 0 then pantry().snacks = nil end
    C.give(0.18, 0, 0, "Needs: a snack")
    X.ate("snack")
    if old then X.bad("old snacks") end
  end

  -- ---------------------------------------------------------------- a delivery
  local MENU = {                                  -- name, price, food, water, kind
    {"Burger and fries", 16, 0.6, 0, "fast"}, {"Rice, beans and chicken", 22, 0.65, 0.05, "meal"}, {"Salad and juice", 19, 0.4, 0.3, "meal"}, {"Coffee and cake", 12, 0.15, 0.15, "snack"},
  }
  X.MENU = MENU
  cfg.order = clamp(math.floor(tonumber(cfg.order) or 1), 1, #MENU)
  local order, orders = nil, 0                    -- {id, dish, price, at, since, heard, prompt}
  local function eat(o)
    local m = o.dish
    if not pay(o.price) then return false end
    C.give(m[3], m[4], 0, "Needs: " .. m[1] .. ", $" .. o.price)
    X.drank(m[4])
    X.ate(m[5], m[1])
    if m[1] == "Coffee and cake" then X.coffee() end
    return true
  end
  local function closeOrder(done)
    if not order then return end
    if order.prompt then vh.note_close(order.prompt) end
    if order.heard and done then vh.emit("service_done", {id = order.id}) end
    order = nil
  end
  local stopBusy = X.stop
  function X.stop()                               -- the part ends, or a load: the driver is sent home, and nobody waits with a key for food
    stopBusy()
    closeOrder(true)
  end
  local function asBefore(o)                      -- nobody brings it: it is there after three seconds
    order = nil
    vh.log("needs: no delivery car, the food comes the old way")
    vh.after(3000, function() eat(o) end)
  end
  function X.order()
    local ped = free()
    if not ped then return end
    if order then return vh.notify("Needs: your order is on its way") end
    local m = MENU[cfg.order]
    local at = S.pos(ped)
    orders = orders + 1
    local o = {id = "needs-" .. orders, dish = m, price = S.cost(m[2]), at = {x = at.x, y = at.y, z = at.z}, since = vh.ticks()}
    order = o
    vh.emit("service_ask", {id = o.id, from = "needs", kind = "delivery", at = o.at, text = m[1]})
    vh.after(1500, function() if order == o and not o.heard then asBefore(o) end end)
  end
  vh.on("service_state", function(_, v)
    local o = order
    if not o or type(v) ~= "table" or v.id ~= o.id then return end
    if v.state == "none" then return asBefore(o) end
    if not o.heard then vh.notify("Needs: " .. o.dish[1] .. " is on its way. Pay when it is here: $" .. o.price) end
    o.heard = true
    if v.state == "here" and not o.prompt then
      vh.notify("Needs: your food is here")
      o.prompt = vh.prompt{text = "Take your food", price = "$" .. o.price, at = o.at, radius = 12, on_use = function() if order == o and eat(o) then closeOrder(true) end end}
      if not o.prompt then if eat(o) then closeOrder(true) end end
    elseif v.state == "gone" then closeOrder(false) end
  end)
  vh.every(2000, function()
    local o, p = order, me()
    if not o then return end
    if vh.ticks() - o.since > 420000 or p and S.far(S.pos(p), o.at) > 250 then
      closeOrder(true)
      vh.notify("Needs: your order was called off, nothing to pay")
    end
  end)

  -- ---------------------------------------------------------------- training
  local gyms = {}                                 -- those near you, told by Map markers
  vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == "needs" and type(v.list) == "table" then gyms = v.list end end)
  local TRAIN = {
    power = {name = "strength", out = "pushups", gym = "curls"}, stamina = {name = "stamina", out = "squats", gym = "squats"}, lungs = {name = "lungs", out = "meditate", gym = "stretch"},
  }
  local function gymHere(ped)
    if home and home.gym and vh.ticks() - homeAt < 12000 then return tostring(home.name) end      -- the corner at home
    for _, g in ipairs(gyms) do if type(g) == "table" and tonumber(g.x) and S.far(S.pos(ped), g) < 45 then return g.name end end
  end
  function X.train(k)
    local T = TRAIN[k]
    if not cfg.train then return vh.notify("Needs: training is switched off") end
    local ped, t = free(), x()
    if not ped then return end
    t.trained = type(t.trained) == "table" and t.trained or {}
    if t.trained[k] == S.day() then return vh.notify("Needs: enough of that for today") end
    if num(t, "ill") > 0 then return vh.notify("Needs: not while your stomach is upset") end
    gyms = {}
    vh.emit("place_find", {["for"] = "needs", kinds = {"gym"}, from = 0, to = 60})
    vh.after(400, function()
      if me() ~= ped then return end
      local gym = gymHere(ped)
      takes("train", (gym and gym .. ": " or "Training: ") .. T.name, 20, gym and T.gym or T.out, function()
        local gain = (gym and 10 or 6) * (1.2 - num(t, k) / 100)
        t[k] = clamp(num(t, k) + gain, 0, 100)
        t.trained[k], t.sore = S.day(), 720
        C.give(-0.05, -0.08, -0.04)
        C.save()
        vh.log(string.format("needs: trained %s%s: %.0f of 100", T.name, gym and " at " .. gym or "", t[k]))
        vh.notify("Needs: " .. T.name .. " " .. math.floor(t[k]) .. " of 100. Sore muscles until tomorrow")
      end)
    end)
  end
  function X.cigarette()
    if not cfg.smoke then return vh.notify("Needs: smoking is switched off") end
    local ped, t = free(), x()
    if not ped then return end
    if num(t, "pack") < 1 then
      local price = S.cost(9)
      if not pay(price) then return end
      t.pack = 20
      vh.notify("Needs: a pack of cigarettes, $" .. price)
    end
    takes("smoke", "A cigarette", 12, "smoke", function()
      t.pack = num(t, "pack") - 1
      X.took("smoke", 0.1)
      C.calm(0.12)
      C.save()
    end)
  end

  -- ---------------------------------------------------------------- its rows
  function X.word()                               -- what is going on, in one line
    local t = x()
    if not t then return "-" end
    local w = {}
    local function say(k, text) if num(t, k) > 0 then w[#w + 1] = text .. " " .. math.ceil(num(t, k) / 60) .. " h" end end
    say("ill", "bad stomach") say("awake", "awake") say("crash", "tired from the coffee") say("heavy", "sluggish") say("hold", "well fed") say("sore", "sore")
    if t.dizzy then w[#w + 1] = "dizzy from the heat" elseif num(t, "heat") >= 0.6 then w[#w + 1] = "too hot" end
    if X.rhythm() then w[#w + 1] = "a good rhythm" end
    return #w > 0 and table.concat(w, ", ") or "nothing special"
  end
  function X.eatPage(page)
    page:status("How it works in you", X.word)
    page:help("A snack holds three hours, fast food fills and makes you sluggish, a proper meal holds long. What you cook yourself is good for the nerves. Three different meals in a row hold longer. Coffee keeps you awake for four hours, then you pay for it.")
    local names = {}
    for i, m in ipairs(MENU) do names[i] = m[1] .. " ($" .. m[2] .. ")" end
    page:choice("What to order", names, cfg.order, function(i) cfg.order = i; save() end)
    page:action("Order it to where I am", X.order)
    page:help("With City services a car brings it to you: walk up and take it, then you pay. Without that part it is there after a moment.")
    page:section("Cooking")
    names = {}
    for i, r in ipairs(RECIPES) do names[i] = r[1] end
    page:choice("Recipe", names, cfg.recipe, function(i) cfg.recipe = i; save() end)
    page:status("It needs", function()
      local r, w = RECIPES[cfg.recipe], {}
      for i = 3, 5 do w[#w + 1] = NAMED[r[i]] .. (num(pantry()[r[i]], "n") < 1 and " (missing)" or off(r[i]) and " (off)" or "") end
      return table.concat(w, ", ")
    end)
    page:status("In the kitchen", function()
      local w = {}
      for _, g in ipairs(GOODS) do local c = num(pantry()[g[1]], "n"); if c > 0 then w[#w + 1] = c .. " " .. g[2] .. (off(g[1]) and " (off)" or "") end end
      return #w > 0 and table.concat(w, ", ") or "nothing"
    end)
    page:action("Cook it", X.cook)
    page:help("At a home of yours with a kitchen (Home and sleep). What is off makes you ill.")
    page:action("Buy what it needs", X.shop)
    page:help("Three things, $7 to $16. The Market apps deliver them, too.")
    page:action("Have a snack from the kitchen", X.fridge)
  end
  function X.sportPage(page)
    page:status("Training", function() local t = x(); return not cfg.train and "not used" or t and string.format("strength %d, stamina %d, lungs %d", num(t, "power") // 1, num(t, "stamina") // 1, num(t, "lungs") // 1) or "-" end)
    page:action("Train strength", function() X.train("power") end)
    page:help("Twenty seconds, once a day of the game's clock each. A gym brings more than the street (Map markers knows fourteen). Your fists hit up to 30 % harder.")
    page:action("Train stamina", function() X.train("stamina") end)
    page:help("At 100 your breath lasts 15 % longer.")
    page:action("Train lungs", function() X.train("lungs") end)
    page:help("At 100 your breath comes back 15 % faster, and you stay 45 seconds under water.")
    page:toggle("Training counts", cfg.train, function(v) cfg.train = v; save(); if not v then X.back(me()) end end)
  end
  function X.healthPage(page)
    page:toggle("Midday heat", cfg.heat, function(v) cfg.heat = v; save(); local t = x(); if t and not v then t.heat, t.dizzy = nil, nil end end)
    page:help("From 11:00 to 17:00 a long run in the sun makes you dizzy. Shade, water, a swim and light clothes help.")
    page:toggle("Food can be off", cfg.stomach, function(v) cfg.stomach = v; save(); local t = x(); if t and not v then t.ill, t.illIn = nil, nil end end)
    page:help("Raw meat and old ingredients upset your stomach for a day of the game's clock. Medicine or a clinic ends it.")
    page:action("Buy stomach medicine ($18)", function()
      local t = x()
      if num(t, "ill") + num(t, "illIn") <= 0 then return vh.notify("Needs: your stomach is fine") end
      if pay(18) then X.cure(9999) end
    end)
  end
  function X.habitPage(page)
    page:section("Habits (off until you want them)")
    local function word(k)
      return function()
        if not cfg[k] then return "switched off" end
        local h = habit(k)
        if not h or num(h, "deep") <= 0 then return "no habit" end
        return (h.deep > 0.6 and "a strong habit" or h.deep > 0.15 and "a habit" or "now and then") .. (num(h, "want") >= 0.6 and ", you want one" or "") .. string.format(", %d h without", num(h, "without") // 60)
      end
    end
    page:toggle("Smoking", cfg.smoke, function(v) cfg.smoke = v; save(); local t = x(); if t and not v then t.smoke = nil end end)
    page:help("Off: cigarettes play no part. On: one calms you for a moment, often makes it a habit, and a habit costs breath and nerves. Three days of the game's clock without, and you are free of it.")
    page:status("Cigarettes", word("smoke"))
    page:action("Smoke a cigarette", X.cigarette)
    page:toggle("Drinking can become a habit", cfg.wine, function(v) cfg.wine = v; save(); local t = x(); if t and not v then t.wine = nil end end)
    page:help("Off: alcohol works as described above and nothing stays. On: often drunk, you want it, and without it your nerves suffer for up to three days.")
    page:status("Alcohol", word("wine"))
  end
  return X
end
