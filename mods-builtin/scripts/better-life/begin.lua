-- Better Life, start from the beginning: what is open to you and what still waits. Loaded by main.lua, which asks it before a part starts.
-- Everything here is about OUR layer: the money, cars, homes and story of the game are never touched, and no mission is ever held up.
--   a step       something you get: an identity card, an account, the first pay, a licence, a roof, a car with papers. first-week/start.lua sees
--                that you have it and shows what comes next
--   a part       that belongs to a step you do not have yet is not started, however its switch stands: no bill, no letter, no notice of it, and the
--                money goes the game's own way. When the step is done it starts. Those marked "later" come one a day of the game
--   your old life   what the parts of LIFE had kept lies in the same store under "aside." and comes back whole; their settings and keys stay
-- One question for everybody: vh.better.open(what) -> true, or false and one sentence. WHAT is a step (id, account, job, drive, roof, car), "settled" (all of them) or a part.
-- Store: "begin" {on, got = {step = true}, later = {part = true}, day, over, life = "start" or nil, kept = "own", "start" or nil}. Whatever is damaged there
-- counts as no start: then everything is open.

return function(real, PARTS, H)
  local B = {}
  local STEPS = {                                 -- need: what comes before; via: the part it is done with, without it the step falls away
    {id = "id", name = "Identity card", need = {}, first = "First you need an identity card", how = "At a town hall, open from 8 to 17, or ordered here. It is free."},
    {id = "account", name = "Bank account", need = {"id"}, via = "economy", first = "First you need a bank account", how = "In the app Bank on your phone. It is your account of the game: no money moves."},
    {id = "job", name = "First pay", need = {"id"}, via = "work", first = "First earn your first money", how = "Do one job. The page Work has a board, and every job mod counts."},
    {id = "drive", name = "Driving licence", need = {"id"}, via = "licence", first = "First you need a driving licence", how = "Theory and a test drive, in the app My wallet."},
    {id = "roof", name = "A roof over your head", need = {"account"}, via = "home", first = "First you need a roof over your head", how = "A night at a motel, or a home of your own in the app Homes."},
    {id = "car", name = "A car with papers", need = {"account", "drive"}, via = "economy", first = "First you need a car with papers", how = "Sit in a car of yours and register it in the app Licences."},
  }
  local LOCK = {                                  -- part -> {step, later}
    licence = {"id"}, work = {"id"}, friends = {"id", true}, passport = {"id", true}, news = {"id", true},
    economy = {"account"}, home = {"account"}, market = {"account", true}, rides = {"account", true},
    planner = {"job", true}, ["night-out"] = {"job", true},
    ["traffic-law"] = {"drive"}, ["traffic-stop"] = {"drive"}, ["car-care"] = {"drive", true}, ["car-dealer"] = {"drive", true}, ["gun-law"] = {"drive", true},
    neighbours = {"roof", true}, storm = {"roof", true},
    camper = {"car", true}, ["car-trade"] = {"car", true},
    business = {"settled", true}, ["court-office"] = {"settled", true}, channel = {"settled", true}, backroom = {"settled", true}, casino = {"settled", true},
  }
  -- Whose store begins anew. Not the body, the police file and the cell: they hold things of yours (guns, a sentence) that have to come back by themselves.
  local LIFE = {"economy", "licence", "home", "neighbours", "market", "business", "work", "gun-law", "court", "court-office", "car-trade", "car-dealer", "planner", "friends", "city-services",
    "passport", "backroom", "channel", "rides", "night-out", "news", "phone"}
  local SETTING = {"^cfg$", "^cfg%.", "^key%.", "^hint%.", "^before$"}      -- of a part's keys: no life, but how the player wants it
  B.STEPS, B.LOCK, B.LIFE = STEPS, LOCK, LIFE
  local BY, PART = {}, {}
  for _, s in ipairs(STEPS) do BY[s.id] = s end
  for _, p in ipairs(PARTS) do PART[p.id] = p end

  local my
  local function read()
    my = real.store.get("begin")
    if type(my) ~= "table" then my = {} end
    if type(my.got) ~= "table" or type(my.later) ~= "table" then my.on, my.got, my.later = nil, {}, {} end
    if my.life ~= "start" then my.life = nil end
    if my.kept ~= "own" and my.kept ~= "start" then my.kept = nil end
    my.on = my.on == true or nil
  end
  read()
  local function save() real.store.set("begin", my) end
  local function wanted(id)                       -- as its switch stands, whether it runs or waits
    local p, on = PART[id], real.store.get("on." .. id)
    if not p then return false end
    if on == nil then return p.on == true end
    return on == true
  end
  B.wanted = wanted
  function B.on() return my.on == true and wanted("first-week") end
  function B.life() return my.life == "start" end
  local function got(id)
    if id == "settled" then for _, s in ipairs(STEPS) do if not got(s.id) then return false end end return true end
    local s = BY[id]
    return s == nil or my.got[id] == true or s.via ~= nil and not wanted(s.via)
  end
  function B.open(what)
    if not B.on() then return true end
    local lock = LOCK[what]
    local id = lock and lock[1] or what
    if not got(id) then return false, id == "settled" and "First settle in: an identity card, a bank account and the rest" or BY[id].first end
    if lock and lock[2] and my.later[what] ~= true then return false, "It comes in the next days" end
    return true
  end
  function B.waits(id) return LOCK[id] ~= nil and not B.open(id) end
  function B.steps()                              -- {id, name, how, state = "done", "open" or "waits", why}, what can be done now first
    local out = {}
    for _, state in ipairs({"open", "waits", "done"}) do
      for _, s in ipairs(STEPS) do
        local why
        for _, need in ipairs(s.need) do if not why and not got(need) then why = BY[need].first end end
        local is = got(s.id) and "done" or why and "waits" or "open"
        if is == state and not (is == "done" and my.got[s.id] ~= true) then out[#out + 1] = {id = s.id, name = s.name, how = s.how, state = is, why = why} end
      end
    end
    return out
  end

  local function wake()                           -- starts what is wanted and waits no longer -> how many
    local c = 0
    for _, p in ipairs(PARTS) do
      if not H.running[p.id] and wanted(p.id) and LOCK[p.id] and not B.waits(p.id) and H.start(p) then c = c + 1 end
    end
    H.rebuild()
    return c
  end
  function B.done(id)                             -- a step is reached, or left out
    if not B.on() or not BY[id] or my.got[id] then return false end
    my.got[id] = true
    save()
    H.log("the start: " .. id .. " is done")
    wake()
    return true
  end
  function B.next(day)                            -- one of those that come later, one a day -> the part, or nil; at the end the start is over
    if not B.on() then return end
    if my.day and math.abs(day - my.day) < 1 then return end
    for _, p in ipairs(PARTS) do
      local lock = LOCK[p.id]
      if lock and lock[2] and wanted(p.id) and not my.later[p.id] and got(lock[1]) then
        my.later[p.id], my.day = true, day
        save()
        wake()
        return p
      end
    end
    if got("settled") then B.finish() return nil, true end
  end
  function B.finish()                             -- all of it is open from here on
    if not my.on then return end
    my.on, my.over = nil, true
    save()
    H.log("the start is over, everything is open")
    wake()
  end

  -- ---------------------------------------------------------------- the old life, kept aside
  local function keys(pre)                        -- of the parts of LIFE, without their settings
    local out = {}
    for _, key in ipairs(real.store.keys and real.store.keys() or {}) do
      if key:sub(1, #pre) == pre then
        for _, id in ipairs(LIFE) do
          local own = key:sub(#pre + 1)
          if own:sub(1, #id + 1) == id .. "." then
            local rest, setting = own:sub(#id + 2), false
            for _, p in ipairs(SETTING) do setting = setting or rest:find(p) ~= nil end
            if not setting then out[#out + 1] = own end
            break
          end
        end
      end
    end
    return out
  end
  local function lift(pre)                        -- takes them out of the store
    local out = {}
    for _, k in ipairs(keys(pre)) do out[k] = real.store.get(pre .. k) real.store.delete(pre .. k) end
    return out
  end
  local function lay(pre, list) for k, v in pairs(list) do real.store.set(pre .. k, v) end end
  local function rest(fn)                         -- with the parts of LIFE off, or they would write over it
    for _, id in ipairs(LIFE) do if PART[id] and H.running[id] then H.stop(PART[id], "another life", "off") end end
    fn()
    save()
    for _, p in ipairs(PARTS) do if H.running[p.id] and B.waits(p.id) then H.stop(p, "it waits for its step", "off") end end
    for _, p in ipairs(PARTS) do if not H.running[p.id] and wanted(p.id) then H.start(p) end end
    H.rebuild()
  end
  function B.kept() return my.kept end
  function B.why()                                -- why not now; nil: it can be done
    for _, k in ipairs(keys("")) do
      local v = k:find("^economy%.who_") and real.store.get(k)
      if type(v) == "table" and (tonumber(v.held) or 0) > 0 then return "The bank holds money of yours. Wait until its investigation is over" end
    end
  end
  function B.start()                              -- -> true, or false and why
    local why = B.why()
    if why then return false, why end
    rest(function()
      local mine = lift("")
      if my.life ~= "start" then                  -- a start that was begun is thrown away; what you had before it stays where it is
        lift("aside.")
        lay("aside.", mine)
        my.kept = next(mine) and "own" or nil
      end
      my.on, my.got, my.later, my.day, my.life, my.over = true, {}, {}, nil, "start", nil
      if PART["first-week"] and H.running["first-week"] then H.stop(PART["first-week"], "a new start", "off") end
      real.store.delete("first-week.start")
      real.store.set("on.first-week", true)
    end)
    H.log("a start from the beginning, " .. (my.kept and "the old life is kept aside" or "there was nothing to keep"))
    return true
  end
  function B.back()                               -- changes places with what is kept aside, so nothing is ever lost by it
    if not my.kept then return false, "Nothing is kept aside" end
    local why = B.why()
    if why then return false, why end
    rest(function()
      local mine, old = lift(""), lift("aside.")
      lay("", old)
      lay("aside.", mine)
      my.life, my.kept = my.kept == "start" and "start" or nil, (next(mine) or my.life) and (my.life or "own") or nil
      my.on = my.life == "start" and not my.over or nil
    end)
    H.log("the life that was kept aside is back")
    return true
  end
  function B.reload() read() end
  return B
end
