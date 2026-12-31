-- What the mode borrows from your game, and the one way all of it goes back.
--   the menu's side   traffic, pedestrians, the most possible stars. They do not belong to a save, so they lie in away.json, a file of the mod
--                     that does not follow the save. A game that ended in the middle: the next start puts the rows back.
--   your side         health, armour, ammunition, clock and weather. The mark lies in the store, and the store follows the save (vh.store): a save
--                     the game wrote in the middle of the mode brings its mark along, and everything of yours is put back once it is loaded.
-- A mark belongs to one character and to one world. It counts only while no save was loaded since it was made (owed.json, which does not follow
-- the save, says so), or when the menu is sure that the store is that of the loaded save. In every other case it is thrown away: what was loaded holds.
-- Whatever somebody else changed meanwhile stays theirs: a value goes back only while it is still the one we set.
return function(vh, H)
  local n, S, log = H.n, H.S, H.log
  local B = {}
  local FILE, MARK, OWED, OTHERS = "away.json", "borrowed", "owed.json", "borrowed_others"      -- OTHERS: model -> the mark of the one who is not played
  local ARMOUR = 1                                  -- its place among the values of a body
  local ROWS = {cars = "Traffic", walkers = "Pedestrians"}
  local REASON = 0xBC9403C8                         -- the game wants one when ammunition is added
  local out                                         -- what is out just now: {cars = {was, set}, walkers, stars, session}
  local yours                                       -- your body then, for the count when the other one is played
  local you                                         -- {no, who, health, armour, ammo = {[kind] = count}, x, y, z, h, hour, minute, day, sky}
  local sky, look                                   -- the hash we set; the number the game gave our look, and its name

  local function whole(v) return math.type(v) == "integer" and v or nil end
  local function who() local p = S.me() return p and string.format("%X", vh.model_key(p) or 0) or "0" end
  local function write(t)
    local ok, err = pcall(vh.write_file, FILE, vh.json.encode(t or {}))
    if not ok then log("%s cannot be written: %s", FILE, tostring(err)) end
    return ok
  end
  -- ---------------------------------------------------------------- whose mark is it
  local function owes()                             -- the marks of this world: {session, list = {number, ...}}
    local ok, t = pcall(vh.json.decode, vh.read_file(OWED) or "{}")
    t = ok and type(t) == "table" and t.session == vh.session() and type(t.list) == "table" and t or {}
    return {session = vh.session(), list = t.list or {}}
  end
  local function oweing(no)
    for _, x in ipairs(owes().list) do if x == no then return true end end
    return false
  end
  local function owe(no, on)
    if not no then return true end
    local t = owes()
    for i = #t.list, 1, -1 do if t.list[i] == no then table.remove(t.list, i) end end
    if on then t.list[#t.list + 1] = no end
    return (pcall(vh.write_file, OWED, vh.json.encode(t)))
  end
  local function noDebts() pcall(vh.write_file, OWED, vh.json.encode{session = vh.session(), list = {}}) end
  local function sure(s) return type(s) == "table" and s.matched == true and s.on ~= false end      -- the store is that of the loaded save
  local waits                                       -- since when it is open which save was loaded, and whether a load is certain
  local settledAt = -1e9
  local function forget(why)                        -- the world these marks were made in is gone
    noDebts()
    if vh.store.get(MARK, nil) == nil and vh.store.get(OTHERS, nil) == nil then return end
    vh.store.set(MARK, nil) vh.store.set(OTHERS, nil)
    log("a mark of another world is thrown away: %s", why)
  end
  function B.loading(certain)                       -- a new body, and perhaps another world: nothing goes back until that is known
    if vh.ticks() - settledAt > 15000 then waits = {at = vh.ticks(), certain = certain} end      -- "save_loaded" comes before or after it
    settledAt = -1e9                                -- each load has one of both
  end
  function B.gone() noDebts() end
  function B.settled(s)                             -- "save_loaded"
    settledAt = waits and -1e9 or vh.ticks()
    waits = nil
    noDebts()
    if not sure(s) then forget("the menu does not know this save") end
  end
  local function open()                             -- true: not yet known
    if not waits then return false end
    local s = vh.save_state()
    if s == nil and vh.ticks() - waits.at < 120000 then return true end
    if s and s.on ~= false and vh.ticks() - waits.at < H.C.known then return true end
    if waits.certain or not s or s.on == false then forget("nobody can say which save was loaded") end      -- else no load followed: it was only another body
    waits = nil
    return false
  end
  local function row(key)
    local ok, v = vh.row_state("City", ROWS[key])
    return ok == true and whole(v) or nil
  end

  -- ---------------------------------------------------------------- ammunition
  -- No list of weapons is needed: whatever you take into your hand while the mode runs is noted before the first shot.
  local function rounds(kind, ped) return whole(n("WEAPON::GET_PED_AMMO_BY_TYPE", ped or S.me(), kind)) end
  local handAt
  function B.hand()                                 -- called four times a second
    local ped = you and S.me()
    local w = ped and vh.weapon(ped)
    if not w or w == 0 or w == handAt then return end
    handAt = w
    local k = whole(n("WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON", ped, w))
    local key = k and k ~= 0 and string.format("%d", k)
    if not key or you.ammo[key] then return end
    local c = rounds(k)
    if not c then return end
    you.ammo[key] = c
    vh.store.set(MARK, you)
  end
  function B.load(count)                            -- rounds out of the mode's bag into the weapon in your hand; what you had before is noted first
    if not you then return false end
    handAt = nil
    B.hand()
    local ped = S.me()
    local w = ped and vh.weapon(ped)
    local k = w and w ~= 0 and whole(n("WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON", ped, w)) or 0
    local now = k ~= 0 and you.ammo[string.format("%d", k)] and rounds(k)
    if not now then return false end
    n("WEAPON::SET_PED_AMMO_BY_TYPE", ped, k, now + count, 0)
    return (rounds(k) or now) > now
  end
  local GUNS = {}
  for key in ("\n" .. (vh.read_file("guns.txt") or "")):gmatch("\n(0x%x+)|") do GUNS[#GUNS + 1] = math.tointeger(tonumber(key)) end
  local function has(ped, g) return n("WEAPON::HAS_PED_GOT_WEAPON", ped, g, 0, false) == true end
  local function guns(ped) local t = {} for _, g in ipairs(GUNS) do if has(ped, g) then t[#t + 1] = g end end return t end
  -- Thrown away in the mode: you get it again. What you picked up stays with you; no way to take a weapon away is known.
  local function giveGuns(ped, list)
    local short = 0
    for _, g in ipairs(list) do
      g = math.tointeger(tonumber(g))
      if g and not has(ped, g) then vh.give_weapon(ped, g) if not has(ped, g) then short = short + 1 end end
    end
    return short
  end
  -- left: what was there when the mode ended. What came to it since then (bought, found) is yours on top. -> how many kinds did not come back
  local function giveAmmo(t, left)
    local bad = 0
    for k, was in pairs(t) do
      k, was = math.tointeger(tonumber(k)), math.tointeger(tonumber(was))
      local now = k and was and rounds(k)
      local then_ = type(left) == "table" and k and math.tointeger(tonumber(left[string.format("%d", k)]))
      if now and then_ and now > then_ then was = was + now - then_ end
      if now and now ~= was then
        n("WEAPON::SET_PED_AMMO_BY_TYPE", S.me(), k, was, now < was and REASON or 0)
        if rounds(k) ~= was then bad = bad + 1 log("ammunition 0x%X: %d instead of %d", k, rounds(k) or -1, was) end
      end
    end
    return bad
  end

  -- ---------------------------------------------------------------- taking
  -- True, or nil and why. Nothing is changed in here, only written down; without both notes nothing may start.
  function B.take()
    local ped = S.me()
    if not ped then return nil, "Not just now" end
    local cars, walkers = row("cars"), row("walkers")
    if not cars or not walkers then return nil, "The menu does not say how much traffic there is" end
    local at = S.pos(ped)
    local stars = whole(n("PLAYER::GET_MAX_WANTED_LEVEL"))
    B.aside()
    out = {session = vh.session(), cars = {was = cars}, walkers = {was = walkers}, stars = {was = stars}}
    yours = ped
    you = {no = string.format("%d-%d", vh.session(), vh.ticks()), who = who(), armour = tonumber(n("PED::VI_GET_PED_VITAL", ped, ARMOUR)), health = whole(n("ENTITY::GET_ENTITY_HEALTH", ped)), ammo = {}, guns = guns(ped), x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", ped) or 0,
      hour = n("CLOCK::GET_CLOCK_HOURS"), minute = n("CLOCK::GET_CLOCK_MINUTES"), day = n("CLOCK::GET_CLOCK_DAY_OF_MONTH"), sky = whole(n("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME"))}
    if not write(out) or not owe(you.no, true) then out, you = nil, nil return nil, "The mod's folder cannot be written to, so nothing could be put back" end
    handAt = nil
    B.hand()
    vh.store.set(MARK, you)
    log("borrowed: health %s, %02d:%02d, weather %s, traffic %d, people %d, stars %s", tostring(you.health), you.hour, you.minute, tostring(you.sky), cars, walkers, tostring(stars))
    return true
  end
  function B.holds() return out ~= nil end
  function B.hour() if you then return you.hour, you.minute end end      -- the clock that was yours
  function B.aside()                                -- the mark of the other one makes room and stays theirs
    local t = vh.store.get(MARK, nil)
    if type(t) ~= "table" or not t.who or t.who == who() then return end
    local all = vh.store.get(OTHERS, nil)
    all = type(all) == "table" and all or {}
    if all[t.who] then owe(all[t.who].no, false) end
    t.rest = true
    all[t.who] = t
    vh.store.set(OTHERS, all)
    vh.store.set(MARK, nil)
  end
  local function mine()                             -- the mark of the one who is played, and how to strike it
    local t, me = vh.store.get(MARK, nil), who()
    if type(t) == "table" and t.who == me then return t, function() vh.store.set(MARK, nil) owe(t.no, false) end end
    local all = vh.store.get(OTHERS, nil)
    t = type(all) == "table" and all[me] or nil
    if type(t) == "table" then return t, function() all[me] = nil vh.store.set(OTHERS, next(all) and all or nil) owe(t.no, false) end end
  end
  -- A save from the middle of the mode: until it is put right, the clock on the wall is not yours. -> the hour that is
  function B.wrong()
    if out or not S.me() then return end
    local t = mine()
    if t and not t.rest then return t.hour, t.minute end
  end
  function B.owed() return (waits or mine()) and true or false end      -- something is still to be given back, so nothing new may be borrowed
  function B.start() return you end                 -- the place and the time you came from

  function B.streets(key, value)                    -- key: "cars" or "walkers"; value: the entry of the menu's row
    if not out then return end
    local o = out[key]
    if o.set == value or not o.set and value >= o.was then return end      -- emptier than you like it already
    if o.set and row(key) ~= o.set then return end      -- you turned the row yourself: yours
    if vh.row("City", ROWS[key], value) == true then o.set = value write(out) end
  end
  function B.noPolice()
    if not out or not out.stars.was or out.stars.was <= 0 or out.stars.set then return end
    n("PLAYER::SET_MAX_WANTED_LEVEL", 0)
    out.stars.set = 0
    write(out)
  end
  function B.clock(hour, minute) if out then n("CLOCK::SET_CLOCK_TIME", hour, minute, 0, false) end end
  function B.sky(name)
    if not out then return end
    sky = vh.joaat(name) & 0xFFFFFFFF
    n("MISC::SET_WEATHER_TYPE", sky, true, true, false, 0.0, 2, false)
  end
  -- The picture has one place for a look, and Body feedback uses it as well: taken only while it is free, given up when somebody else is there.
  function B.look(name, strength)
    if not out then return end
    local now = n("GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX")
    if look and now ~= look.number then look = nil end
    if not name or strength <= 0 then
      if look then n("GRAPHICS::CLEAR_TIMECYCLE_MODIFIER") look = nil end
      return
    end
    if not look and now ~= -1 then return end
    if not look or look.name ~= name then
      n("GRAPHICS::_0xDF6B189FEBC2F881", vh.joaat(name))
      look = {name = name, number = n("GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX")}
    end
    if look.strength ~= strength then look.strength = strength n("GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH", strength) end
  end
  function B.lookIsOurs() return look ~= nil and n("GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX") == look.number end

  -- ---------------------------------------------------------------- giving back
  local function streetsBack(t, missing)
    for key in pairs(ROWS) do
      local o = t[key]
      if type(o) == "table" and o.set then
        if row(key) == o.set then
          vh.row("City", ROWS[key], o.was)
          if row(key) ~= o.was then missing[#missing + 1] = ROWS[key] t.left = true end      -- the note stays, the next start tries again
        end
        if not t.left then o.set = nil end
      end
    end
  end
  local function skyBack(was, missing)              -- the kind of weather from before, and from there the game goes on by itself
    if whole(n("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME")) ~= sky and sky then log("the weather is somebody else's by now, it stays") sky = nil return end
    if was and was ~= 0 then n("MISC::SET_WEATHER_TYPE", was, true, false, false, 0.0, false, false) else n("MISC::CLEAR_WEATHER_TYPE_PERSIST") end
    sky = nil
    if not was then missing[#missing + 1] = "weather" end
  end
  local function yoursBack(t, missing, o)
    if not o.dead then
      local ped = S.me()
      if not ped or not S.alive(ped) then return false end
      if t.health and not o.keepHealth then
        if (n("ENTITY::GET_ENTITY_HEALTH", ped) or 0) < t.health then n("ENTITY::SET_ENTITY_HEALTH", ped, t.health, nil, false, false) end
        if (n("ENTITY::GET_ENTITY_HEALTH", ped) or 0) < t.health - 2 then missing[#missing + 1] = "health" end
      end
      if t.armour and t.armour > 0 and (tonumber(n("PED::VI_GET_PED_VITAL", ped, ARMOUR)) or 0) < t.armour then
        n("PED::VI_SET_PED_VITAL", ped, t.armour + 0.0, ARMOUR)
        if (tonumber(n("PED::VI_GET_PED_VITAL", ped, ARMOUR)) or 0) < t.armour - 1 then missing[#missing + 1] = "armour" end      -- the vest itself is gone
      end
      if type(t.guns) == "table" and giveGuns(ped, t.guns) > 0 then missing[#missing + 1] = "weapons" end      -- before the ammunition: a new one brings some of its own
      if type(t.ammo) == "table" and giveAmmo(t.ammo, t.left) > 0 then missing[#missing + 1] = "ammunition" end
    end
    return true
  end
  local function timeBack(t, missing)
    if t.hour and t.minute then n("CLOCK::SET_CLOCK_TIME", t.hour, t.minute, 0, false) end
    if t.day and n("CLOCK::GET_CLOCK_DAY_OF_MONTH") ~= t.day then missing[#missing + 1] = "date" end
  end
  -- Everything back, without waiting: it also runs while the mod ends. o.loaded: another save is there already, nothing of yours is touched, and
  -- whether the mark counts is decided by B.settled. The other one of the two is played: clock and sky go back now, the rest waits for its owner.
  -- o.dead: you lie dead; health and ammunition follow once you are up again (B.recover). Answers the list of what is missing.
  function B.back(o)
    o = o or {}
    local missing = {}
    if not out then return missing end
    local t, y = out, you
    out, you = nil, nil
    local function try(what, fn, ...) local ok, err = pcall(fn, ...) if not ok then missing[#missing + 1] = what log("%s: %s", what, tostring(err)) end return ok end
    try("traffic", streetsBack, t, missing)
    try("police", function()
      if t.stars.set and n("PLAYER::GET_MAX_WANTED_LEVEL") == t.stars.set then
        n("PLAYER::SET_MAX_WANTED_LEVEL", t.stars.was)
        if n("PLAYER::GET_MAX_WANTED_LEVEL") ~= t.stars.was then missing[#missing + 1] = "police" end
      end
    end)
    try("picture", function() if look and n("GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX") == look.number then n("GRAPHICS::CLEAR_TIMECYCLE_MODIFIER") end look = nil end)
    if o.loaded then
      try("weather", function() if sky and whole(n("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME")) == sky then n("MISC::CLEAR_WEATHER_TYPE_PERSIST") end sky = nil end)
    else
      if sky then try("weather", skyBack, y.sky, missing) end
      try("clock", timeBack, y, missing)
      local done
      if y.who == who() then try("body", function() done = yoursBack(y, missing, o) end) end      -- the other one of the two is played by now: theirs waits
      if done and not o.dead then vh.store.set(MARK, nil) owe(y.no, false)
      else                                          -- rest: only what the body is owed
        y.rest, y.left = true, {}
        if yours and S.there(yours) then 
          for k in pairs(y.ammo) do y.left[k] = rounds(math.tointeger(tonumber(k)), yours) end
          local gone = {}                           -- only what you lost here: what is sold later is not given again
          for _, g in ipairs(y.guns or {}) do if not has(yours, g) then gone[#gone + 1] = g end end
          y.guns = gone
        else y.guns = nil end
        vh.store.set(MARK, y)
      end
    end
    write(t.left and t or nil)
    log("%s", #missing == 0 and (o.dead and "all back but health and ammunition, they follow" or "all back") or "NOT back: " .. table.concat(missing, ", "))
    return missing
  end

  -- ---------------------------------------------------------------- what an earlier night left behind
  -- Called every few seconds while nothing runs. Answers what it did, for the note, or nil.
  local looked
  function B.recover()
    if out or not S.me() then return end
    local did
    if not looked then                              -- once a start: the rows of a game that ended in the middle
      looked = true
      local text = vh.read_file(FILE)
      local ok, t = pcall(vh.json.decode, text or "{}")
      if ok and type(t) == "table" and (type(t.cars) == "table" or type(t.walkers) == "table") then
        local missing = {}
        streetsBack(t, missing)
        if type(t.stars) == "table" and t.stars.set and t.session == vh.session() and n("PLAYER::GET_MAX_WANTED_LEVEL") == t.stars.set then n("PLAYER::SET_MAX_WANTED_LEVEL", t.stars.was) end
        write(t.left and t or nil)
        did = "streets"
        log("an earlier night was broken off: traffic and people %s", #missing == 0 and "are back" or "are NOT back")
      end
    end
    if open() then return did end
    local t, strike = mine()                        -- the other one of the two is played: their mark waits
    if not t or not S.free() then return did end
    if not oweing(t.no) and not sure(vh.save_state()) then forget("it is not from this world") return did end
    local missing = {}
    if not t.rest then
      timeBack(t, missing)
      if t.sky and t.sky ~= 0 then n("MISC::SET_WEATHER_TYPE", t.sky, true, false, false, 0.0, false, false) end
    end
    if not yoursBack(t, missing, {}) then return did end
    strike()
    log("a save from the middle of the mode: %s", #missing == 0 and "all of yours is back" or "NOT back: " .. table.concat(missing, ", "))
    return t.rest and "body" or "save", t
  end
  function B.lookAgain() looked = nil end           -- after a load
  return B
end
