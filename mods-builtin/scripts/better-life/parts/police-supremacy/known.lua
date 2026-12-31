-- Police Supremacy, what the police know about you, and what they do with it (in testing).
--   known         your face, your clothes, your car, and whether a camera filmed you: each with the matter it comes from and how long they
--                 remember it. It stays when the stars are gone, for each of the two on their own, and it is in the save
--   from whom     an officer or a witness who saw the deed, an officer who sees you in a pursuit, a camera. With a mask nobody knows the
--                 face. Your own car leads to you, a stolen one does not
--   a camera      nobody has looked at the film yet: that takes two to six hours of the game. Then it says what a witness would say
--   known, no stars   an officer who sees you compares: face, clothes, car. Seconds, longer for less, shorter for worse. Then they are after you
--   nobody knows you  they only investigate. The matter goes to no court and no detective asks, until traces lead to you, or it is closed
--   the radio     says what they look for, in words, once in a pursuit, again when an officer sees you look different, and after it. Put on
--                 other clothes or take another car out of their sight, and you are told that this no longer fits
--   something severe  with violence: often nothing happens for days. Then a detective asks, or they prepare an arrest: a hint before it, and
--                 then two stars at once. Give up, or run. At most three times, then a warrant
--   an end        always: nobody known, it is closed (COLD); known, the court has it after LONG at the latest, whatever you do meanwhile
-- Held back for the court with "under_investigation" {from, who, ids}, every five seconds. For others: "police_knows" {from, who, face,
-- clothes, car, camera, fits = {face, clothes, car}, cases}. The widget is told with vh.shown("known_face", true) and so on.
-- The game has a recognition of its own (LAW::_GET_RECOGNITION_STATE_FOR_PED_...). It is not used here: it has never been called yet.
-- Cameras: the game's own ones are looked for near the deed. Until that was seen working once, luck decides, the same all the time for one place.
return function(vh, H, S)                         -- H: what main.lua lends
  local n, book, cfg = H.n, H.book, H.cfg
  local K = {}
  local LOOKS, CASES = 3, 12                       -- so many outfits and cars, so many matters at once
  local HOUR = 60
  local STAY = {face = {24, 96, 240}, clothes = {12, 48, 96}, car = {24, 120, 288}, camera = {24, 96, 240}}      -- hours: an offence, a crime, a killing
  local COLD = {3, 8, 20}                          -- days until nobody works on it any more, when nobody knows who it was
  local LONG = {3, 6, 14}                          -- days they may take once they know who it was; then it goes to the court as it is
  local REACH = {face = 12, clothes = 20, car = 30}
  local TIME = 5000                                -- ms between "an officer looks twice" and the pursuit, at least: time to get out of sight
  local PACE = {face = 0.16, clothes = 0.10, car = 0.12}      -- how much of the way to "that is them" one second brings
  local CAMERAS = {"prop_am_cctv_camera_01a", "prop_am_cctv_camera_01b", "prop_am_cctv_camera_02a", "prop_am_cctv_camera_03a", "prop_am_cctv_camera_04a", "prop_am_cctv_camera_04b",
                   "prop_am_cctv_camera_05a", "prop_am_cctv_camera_06a", "prop_am_cctv_camera_07a", "prop_am_cctv_camera_07b"}
  local my                                         -- of the one who is played: {face, camera, clothes = {}, car = {}, cases = {id -> case}}
  local whose
  local glanced = 0                                -- when an officer looked twice
  local heat, looked, chased, caughtAt, freeAt, saidAt = 0, 0, false, -99999, nil, -99999
  local D = load(vh.read_file("describe.lua"), "=describe")()(vh, function(...) return n(...) end)      -- what somebody would say about a car
  local function log(text, ...) H.log("known: " .. string.format(text, ...)) end
  local function save() if whose then vh.store.set("known_" .. whose, my) end end
  local function whole(raw)
    raw = type(raw) == "table" and raw or {}
    for _, k in ipairs({"clothes", "car", "cases"}) do if type(raw[k]) ~= "table" then raw[k] = {} end end
    for _, k in ipairs({"face", "camera"}) do if type(raw[k]) ~= "table" or not tonumber(raw[k].till) then raw[k] = nil end end
    for _, k in ipairs({"clothes", "car"}) do for i = #raw[k], 1, -1 do if type(raw[k][i]) ~= "table" or not tonumber(raw[k][i].till) then table.remove(raw[k], i) end end end
    for id, c in pairs(raw.cases) do if type(c) ~= "table" or not tonumber(c.next) then raw.cases[id] = nil end end
    return raw
  end
  local function mine()                            -- the book of the one who is played now
    local who = book.who() or "you"
    if who ~= whose then
      whose, my, heat, chased, freeAt = who, whole(vh.store.get("known_" .. who, nil)), 0, false, nil
    end
    return my
  end
  function K.reload() whose = nil end               -- a load: the store belongs to another save

  -- ---------------------------------------------------------------- the matters
  local function entry(id)                         -- the matter, or the one of the same pursuit it went into
    local e = id and book.find(id)
    if e and e.part then e = book.find(e.part) or e end
    return e
  end
  local function open(e) return e ~= nil and not e.part and e.grade >= 2 and (e.state == "open" and e.due == 0 or e.state == "court") end
  local function level(e) return (e.worst or e.grade == 3 and tostring(e.what):find("kill", 1, true)) and 3 or e.grade == 3 and 2 or 1 end
  local function severe(e) return e.grade == 3 and book.violent(e) end
  local function hours(kind, rank) return STAY[kind][rank] * ({0.5, 1, 2})[cfg.memory or 2] end

  -- ---------------------------------------------------------------- what they learn
  local function wears()                           -- the pieces as texts, sorted out by nobody; nil when it cannot be told
    local list, set, some = vh.wears(S.me()), {}, 0
    for _, id in ipairs(type(list) == "table" and list or {}) do some = some + 1; set[some] = tostring(id) end
    return some > 0 and set or nil
  end
  local function masked() local o = vh.has("outfit") and vh.outfit(S.me()) return type(o) == "table" and o.mask == true end
  local function coat() local o = vh.has("outfit") and vh.outfit(S.me()) if type(o) == "table" then return o.jacket == true end end
  local function same(items, now)                  -- fewer than two other pieces: the measure of "other clothes"
    if not now then return false end
    local had, other = {}, 0
    for _, id in ipairs(items) do had[id] = true end
    for _, id in ipairs(now) do if not had[id] then other = other + 1 end end
    return other < 2
  end
  -- A car is known by its model, its colour and the look of its plate, never by a number. New paint makes it another one.
  local function carNow()                          -- {key, name, own, colour, shade, look, plate, bare}, or nil on foot
    local car = S.car(S.me())
    local key = car and vh.model_key(car)
    if not key then return nil end
    local d = D.of(car) or {}
    return {key = tostring(key), name = tostring(vh.model_name(key) or "a car"), own = n("VEHICLE::IS_VEHICLE_STOLEN", car) ~= true,
      colour = d.colour, shade = d.shade, look = d.look, plate = d.plate, bare = d.bare, kind = d.kind}
  end
  local function twin(o, car)                       -- the same one, as far as anybody could tell; what an older save did not know says nothing
    return o.key == car.key and not (o.colour and car.colour and o.colour ~= car.colour) and not (o.look and car.look and o.look ~= car.look)
      and not (o.look and car.bare) and not (o.bare and car.look)
  end
  local function look() local car = carNow() return {mask = masked(), clothes = wears(), car = car, coat = coat()} end
  local function keep(kind, rank, id, more)         -- until when, and from which matter; what they know longer stays longer
    local t = more or {}
    t.rank, t.id, t.till = rank, id, S.minute() + hours(kind, rank) * HOUR
    return t
  end
  local function longer(old, new)
    if old and old.till > new.till then new.till, new.rank, new.id = old.till, old.rank, old.id end
    return new
  end
  local function add(kind, item, equal)             -- clothes and cars: the newest first
    local list = my[kind]
    for i = #list, 1, -1 do if equal(list[i]) then item = longer(list[i], item); table.remove(list, i) end end
    table.insert(list, 1, item)
    while #list > LOOKS do table.remove(list) end
  end
  -- l: how you looked; near: close enough for a face behind a windscreen. True when something new came to it.
  local function learn(l, rank, id, near)
    local before = (my.face and 1 or 0) + #my.clothes * 10 + #my.car * 100
    if not l.mask and (not l.car or near) then my.face = longer(my.face, keep("face", rank, id)) end
    if l.clothes and (not l.car or near) then add("clothes", keep("clothes", rank, id, {items = l.clothes, coat = l.coat}), function(o) return same(o.items, l.clothes) end) end
    if l.car then add("car", keep("car", rank, id, {key = l.car.key, name = l.car.name, own = l.car.own or nil, colour = l.car.colour, shade = l.car.shade, look = l.car.look,
      plate = l.car.plate, bare = l.car.bare, kind = l.car.kind}), function(o) return twin(o, l.car) end) end
    return (my.face and 1 or 0) + #my.clothes * 10 + #my.car * 100 ~= before
  end
  local function leads(l, near) return not l.mask and (not l.car or near) or l.car ~= nil and l.car.own == true end      -- to a name

  -- ---------------------------------------------------------------- cameras
  local asked = 0
  local function cameraNear(at)                     -- true, false; the game's own ones when it can tell
    local found = false
    for _, name in ipairs(CAMERAS) do
      local key = vh.find_model(name)
      local ok, thing
      if key then ok, thing = pcall(n, "OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", {x = at.x, y = at.y, z = at.z}, 30.0, key, false, false, false) end
      if ok and thing and S.there(thing) and S.far(S.pos(thing), at) < 35 then found = name break end
    end
    asked = asked + 1
    if asked <= 20 then log("a camera near %.0f, %.0f: %s", at.x, at.y, found or "none that the game tells of") end
    if found then if vh.store.get("cfg.cameras_work", false) ~= true then vh.store.set("cfg.cameras_work", true) end return true end
    if vh.store.get("cfg.cameras_work", false) == true then return false end
    return (math.floor(at.x / 40) * 7919 + math.floor(at.y / 40) * 104729) % 100 < 35
  end
  local function film(l, rank, id)
    if my.camera and my.camera.look then return end      -- one film waits already
    my.camera = longer(my.camera, keep("camera", rank, id, {look = l, seenAt = S.minute() + math.random(2 * HOUR, 6 * HOUR)}))
    log("a camera filmed you: %s%s", l.mask and "masked" or "the face is on it", l.car and ", with " .. l.car.name or "")
  end
  local function watchFilm()                        -- somebody looks at it
    local c = my.camera
    if not c or not c.look or S.minute() < c.seenAt then return end
    local l, k = c.look, my.cases[c.id or ""]
    c.look, c.seenAt = nil, nil
    learn(l, c.rank, c.id, false)
    if k then
      k.points = math.min(95, k.points + (l.mask and 5 or 30))
      if leads(l, false) then k.known = true end
    end
    save()
    log("the film was looked at: %s", leads(l, false) and "they know who it is" or "nobody knows who it is")
    if cfg.showknown and leads(l, false) then vh.note{kind = "alarm", title = "Police", text = "They have looked at the film of a camera, and you are on it"} end
  end

  -- ---------------------------------------------------------------- a new matter
  local function soon(from, to) return S.minute() + math.random(from * HOUR, to * HOUR) end
  function K.matter(e)                              -- it was just written down
    if not cfg.known or not S.me() or not open(e) or e.state ~= "open" then return end
    mine()
    if my.cases[e.id] then return end
    local l, rank = look(), level(e)
    if e.masked then l.mask = true end            -- whoever tells of it later knows how it was
    local officer = e.seen == "officer"
    local near = officer and H.officer(S.me(), 15, false, true) ~= nil
    local filmed = e.seen == "camera" or cameraNear(S.pos(S.me()))
    if officer or e.seen == "witness" then learn(l, rank, e.id, near) end
    if filmed then film(l, rank, e.id) end
    local some = 0
    for id in pairs(my.cases) do some = some + 1 end
    if some >= CASES then return save() end
    my.cases[e.id] = {known = (officer or e.seen == "witness") and leads(l, near) or false, points = math.max(5, math.min(90, e.evidence - (l.mask and 25 or 0))), next = severe(e) and soon(6, 60) or soon(12, 24), raids = 0, born = S.minute()}
    save()
    log("%s: %s, evidence %d%s", e.what, my.cases[e.id].known and "they know who it was" or "nobody knows who it was", my.cases[e.id].points, filmed and ", a camera" or "")
    K.tell()
  end

  -- ---------------------------------------------------------------- what others ask
  function K.case(e) return cfg.known and mine().cases[e.id] or nil end
  function K.holds(e)                               -- no court and no penalty order yet
    local c = K.case(e)
    return c ~= nil and open(e) and (not c.known or severe(e) and not c.through)
  end
  function K.may(e)                                 -- may a detective ask about it: true, false; nil: as ever
    local c = K.case(e)
    if not c then return nil end
    if severe(e) then return c.stage == "questions" end
    if not c.known then return false end
  end
  function K.answered(e, sure, o)                   -- the talk with a detective is over
    local c = K.case(e)
    if not c then return end
    c.asked, c.known, c.points, c.stage = true, true, sure, nil
    if severe(e) and (o.confessed or o.broken or sure >= 55) then c.next = (o.confessed or o.broken) and soon(1, 6) or soon(12, 72) else c.through = true end
    save()
    K.tell()
  end
  function K.caught()                               -- they have you: nothing has to be looked for any more
    if not cfg.known then return end
    caughtAt, heat, chased, freeAt = vh.ticks(), 0, false, nil      -- a cell says it every few seconds
    mine()
    local some = my.face or my.camera or #my.clothes > 0 or #my.car > 0
    my.face, my.camera, my.clothes, my.car = nil, nil, {}, {}
    for id, c in pairs(my.cases) do
      local e = book.find(id)
      if not c.through and (c.known or e and e.seen == "officer") then c.known, c.through, c.stage, some = true, true, nil, true end
    end
    if not some then return end
    save()
    K.tell()
  end
  function K.open() mine() return my.cases end      -- the matters they work on, by their number
  function K.wipe() mine() my.face, my.camera, my.clothes, my.car, my.cases = nil, nil, {}, {}, {} heat, freeAt = 0, nil save() K.tell() end

  function K.fade(hours)                            -- you lay low until nobody looked for you: clothes and car go sooner, a face a third of that
    hours = math.max(0, math.min(24, tonumber(hours) or 12))
    if not cfg.known or not S.me() or hours == 0 then return end
    mine()
    if my.face then my.face.till = my.face.till - math.floor(hours * HOUR / 3) end
    for _, k in ipairs({"clothes", "car"}) do for _, i in ipairs(my[k]) do i.till = i.till - math.floor(hours * HOUR) end end
    save()
    log("you lay low: %.0f hours less for clothes and car", hours)
  end

  -- ---------------------------------------------------------------- does it still fit
  function K.fits()                                 -- {face, clothes, car}: what an officer would see on you right now
    mine()
    local now, car = wears(), carNow()
    local f = {face = my.face ~= nil and not masked(), clothes = false, car = false}
    for _, c in ipairs(my.clothes) do f.clothes = f.clothes or same(c.items, now) end
    for _, c in ipairs(my.car) do f.car = f.car or car ~= nil and twin(c, car) end
    return f, car
  end
  function K.has() mine() return {face = my.face ~= nil, clothes = #my.clothes > 0, car = #my.car > 0, camera = my.camera ~= nil} end
  function K.tell()
    if not cfg.known then return end
    saidAt = vh.ticks()
    local has, ids, some = K.has(), {}, 0
    for id in pairs(my.cases) do local e = book.find(id) if open(e) then some = some + 1 if K.holds(e) then ids[#ids + 1] = id end end end
    vh.emit("under_investigation", {from = "police-supremacy", who = whose, ids = ids})
    vh.emit("police_knows", {from = "police-supremacy", who = whose, face = has.face, clothes = has.clothes, car = has.car, camera = has.camera, fits = S.me() and K.fits() or {}, cases = some, shown = cfg.showknown == true})
  end
  local function show()                             -- the widget: a word each second, or nothing at all
    if not cfg.showknown or not vh.has("shown") then return end
    local has, fits = K.has(), K.fits()
    for _, k in ipairs({"face", "clothes", "car", "camera"}) do vh.shown("known_" .. k, has[k]) end
    for _, k in ipairs({"face", "clothes", "car"}) do vh.shown("fits_" .. k, has[k] and fits[k]) end
  end

  -- ---------------------------------------------------------------- what the radio says about you, and what no longer fits
  local spokenAt, spoken, told = -1e9, nil, {}      -- told: which of it does not fit any more, said already
  function K.description()                          -- in words, or nil when they have nothing
    mine()
    local c, car, out = my.clothes[1], my.car[1], {}
    if not (c or car or my.face) then return nil end
    out[1] = vh.translate(whose == "lucia" and "a woman" or whose == "jason" and "a man" or "one person")
    if c then out[2] = vh.translate(c.coat == true and "in a jacket" or c.coat == false and "without a jacket" or "in the clothes from before") end
    if car then out[#out + 1] = string.format(vh.translate("last seen in: %s"), D.say({name = tostring(car.name or "a car"), colour = car.colour, shade = car.shade, plate = car.plate, bare = car.bare, kind = car.kind})) end
    out[#out + 1] = vh.translate(my.face and "the face is known" or "nobody saw the face")
    return table.concat(out, ", ")
  end
  local function radio(now)                         -- in a pursuit: once, and when it is another one
    local text = K.description()
    if not text or text == spoken or now - spokenAt < 45000 then return end
    if cfg.tell then vh.notify((spoken and "Police radio, new description: " or "Police radio: ") .. text) end
    log("the radio says: %s", text)
    spoken, spokenAt = text, now
  end
  local function changed(busy)                      -- without stars: you put on something else, or sit in another car
    if busy or not cfg.showknown then return end
    local has, f, car = K.has(), nil, nil
    if not has.clothes then told.clothes = nil end
    if not has.car then told.car = nil end
    if not (has.clothes or has.car) or not S.me() then return end
    f, car = K.fits()
    for _, k in ipairs({"clothes", "car"}) do
      if has[k] and f[k] then told[k] = false        -- it did fit: only then a change is worth a word
      elseif has[k] and told[k] == false and (k == "clothes" and wears() or k == "car" and car) then
        told[k] = true
        log("the description no longer fits: %s", k)
        vh.notify(k == "clothes" and (f.face and "Police: these clothes are not in the description. Your face still is" or "Police: these clothes are not in the description")
          or "Police: they look for another car than this one")
      end
    end
  end

  -- ---------------------------------------------------------------- once a second
  local function fade()
    local now, gone = S.minute(), false
    local function over(i) local e = entry(i.id) return now >= i.till or i.id ~= nil and not open(e) and not (e and e.state == "open") end
    local function raise(kind, i)                   -- the charge got worse meanwhile
      local e = entry(i.id)
      local rank = e and e.grade >= 2 and level(e) or i.rank
      if rank > i.rank then i.till, i.rank = i.till + (hours(kind, rank) - hours(kind, i.rank)) * HOUR, rank end
    end
    for _, k in ipairs({"face", "camera"}) do if my[k] then raise(k, my[k]) if over(my[k]) then my[k], gone = nil, true end end end
    for _, k in ipairs({"clothes", "car"}) do for i = #my[k], 1, -1 do raise(k, my[k][i]) if over(my[k][i]) then table.remove(my[k], i) gone = true end end end
    for id, c in pairs(my.cases) do
      local e = book.find(id)
      if not open(e) then my.cases[id], gone = nil, true
      else                                         -- every matter has its end, also when the clock was set back or a save is from before this
        if not tonumber(c.born) or c.born > now then c.born = now end
        if c.next > now + 4 * 24 * HOUR then c.next = now + 24 * HOUR end
        if c.known and (not tonumber(c.since) or c.since > now) then c.since, gone = now, true end
        if c.known and not c.through and now - c.since >= LONG[level(e)] * 24 * HOUR then
          c.through, c.stage, gone = true, nil, true
          log("%s: they have taken long enough, the court gets it", e.what)
        end
      end
    end
    if gone then save() K.tell() end
  end
  local function compare(now)                       -- an officer sees you, and there are no stars
    local f, car = K.fits()
    local best, kind, rank, cop = 0, nil, 1, nil
    for _, k in ipairs({"face", "clothes", "car"}) do
      if f[k] and (k == "car" or not car) then
        local c, d = H.officer(S.me(), REACH[k])
        if c then
          local item = k == "face" and my.face or my[k][1]
          for _, i in ipairs(k ~= "face" and my[k] or {}) do if i.rank > item.rank then item = i end end
          best, cop = best + PACE[k] * (0.6 + 0.4 * item.rank) * (1.3 - 0.6 * d / REACH[k]), cop or c
          if item.rank > rank or not kind then rank, kind = math.max(rank, item.rank), kind or k end
        end
      end
    end
    local was = heat
    heat = math.max(0, math.min(1, heat + (best > 0 and best or -0.08)))
    if was < 0.4 and heat >= 0.4 then
      glanced = now
      log("an officer looks twice: %s", kind or "?")
      if cfg.tell then vh.notify("Police: an officer looks twice at you. Get out of sight, slowly") end
    end
    if heat < 1 then return end
    if now - glanced < TIME then heat = 0.99 return end      -- from close by it was one second (2026-12-27)
    heat = 0
    local text = ({face = "They know your face", clothes = "They know these clothes", car = "They know this car"})[kind or "face"]
    log("recognised by %s, %d star(s)", kind or "?", math.min(3, rank))
    if cfg.tell then vh.note{kind = "alarm", title = "Police", text = text .. ". They are after you"} end
    H.stars(math.min(3, rank))
  end
  local function raid(e, c)
    c.raids, c.stage, c.warned = c.raids + 1, nil, nil
    c.next = soon(24, 60)
    if c.raids >= 3 then c.through = true; if H.court() then book.set{warrant = true} end end
    my.face = longer(my.face, keep("face", level(e), e.id))
    save()
    log("they come to arrest you: %s, time %d", e.what, c.raids)
    vh.note{kind = "alarm", title = "Police", text = "Police! You are under arrest. Stand still, gun away, hands where we see them"}
    H.stars(2)
  end
  local function work()                             -- one matter after the other
    local now = S.minute()
    for id, c in pairs(my.cases) do
      local e = book.find(id)
      if open(e) and not c.through then
        local cold = COLD[level(e)]
        if c.stage == "raid" then
          if not c.warned and now >= c.next - 120 then
            c.warned = true
            save()
            if cfg.tell then vh.notify("The same grey car has stood across the street since this morning") end
          end
          if now >= c.next and S.free() and not S.engaged() then return raid(e, c) end
        elseif c.stage == "questions" then
          if now >= c.next then c.stage, c.asked = nil, true; c.next = soon(6, 24); if c.points < 55 then c.through = true end save() end      -- you were never to be found
        elseif now >= c.next then
          c.next = severe(e) and soon(12, 60) or soon(18, 30)
          if not c.known then
            c.points = math.min(95, c.points + math.random(2, 8))
            if c.points >= 60 and math.random(100) <= 40 then
              c.known = true
              my.face = longer(my.face, keep("face", level(e), e.id))
              log("%s: the traces lead to you", e.what)
              if not severe(e) and cfg.tell then vh.notify("Police: somebody gave them your name") end
            elseif now - (c.born or now) >= cold * 24 * HOUR then
              log("%s: nobody works on it any more", e.what)
              my.cases[id] = nil
              book.set{id = id, state = "closed"}
              vh.emit("record_set", {id = id, state = "closed"})
              book.say()
              if cfg.showknown then vh.notify("Police: a matter is closed. Nobody ever found out who it was") end
              save()
              return K.tell()
            end
          elseif severe(e) then
            local dice = math.random(100)
            if dice <= 35 then log("%s: nothing happens for now", e.what)
            elseif not c.asked and cfg.detective and (dice <= 70 or c.points < 55) then c.stage, c.next = "questions", now + 3 * 24 * HOUR log("%s: a detective wants to ask", e.what)
            elseif c.points >= 55 then c.stage, c.next = "raid", soon(3, 10) log("%s: they prepare an arrest", e.what)
            else c.through = true end
          end
          save()
          K.tell()
        end
      end
    end
  end
  -- While they are after you: who sees you. H.watching knows an officer by the game's own group as well as by the name of the model: on
  -- 2026-12-27 two sat in a patrol car 32 m away with a clear line, and nothing was learned. And whoever sees you from further than the menu
  -- looks counts, too: for four seconds the game said "in view" (1, only true with a star) with no officer within 80 m.
  -- What a pursuit looked like goes into the log at its end, so that the next one explains itself.
  local seen
  local function inView()
    local ok, case = pcall(n, "_UNNAMED::_0xC6083B9EAAA46238", S.me(), 0, false)
    if not ok or type(case) ~= "number" or case < 0 then return false end
    local fine, view = pcall(n, "MISC::_0x336FF3B161B9577A", S.me(), 0, false)
    return fine and view == 1
  end
  local function seenBy(busy)                       -- the distance, or nil; 100: from far away
    local w, view = H.watching(S.me()), inView()
    seen = seen or {looks = 0, there = 0, clear = 0, view = 0, busy = 0, named = 0}
    seen.looks = seen.looks + 1
    if w.count > 0 then seen.there = seen.there + 1 end
    if w.clear then seen.clear = seen.clear + 1 end
    if view then seen.view = seen.view + 1 end
    if busy then seen.busy = seen.busy + 1 end
    seen.named = math.max(seen.named, w.count - w.unnamed) seen.most = math.max(seen.most or 0, w.count)
    if w.near then seen.near = math.min(seen.near or 999, w.near) end
    if w.clear and w.clear <= 60 then return w.clear end
    if view then return w.near or 100 end
  end
  local function sayPursuit()
    if not seen then return end
    log("the pursuit, looked at %d times: officers near %d times, %d at most (%d of them by the name of the model), the nearest %s, a clear line %d times, in view for the game %d times, not counted %d times",
      seen.looks, seen.there, seen.most, seen.named, seen.near and string.format("%.0f m", seen.near) or "none", seen.clear, seen.view, seen.busy)
    seen = nil
  end
  function K.tick(now, stars, busy)                 -- busy: a mission, a scene, a stop
    if not cfg.known or not S.me() then heat = 0 return end
    mine()
    fade()
    watchFilm()
    if stars > 0 then
      heat, freeAt = 0, nil
      if now - caughtAt > 10000 then chased = true end
      local d = seenBy(busy)
      if d and not busy then
        local l = look()
        if d > 60 then l.mask = true end           -- from so far nobody knows a face
        local new = learn(l, stars >= 3 and 2 or 1, nil, d < 15)
        if new or now - looked > 10000 then looked = now save() end
        radio(now)
        if new then log("an officer sees you: they know %s", K.words()) K.tell() end
      end
    elseif chased then
      freeAt = freeAt or now
      if now - caughtAt < 10000 then chased, freeAt = false, nil
      elseif now - freeAt > 6000 then                -- they lost you: what stays
        chased, freeAt, spoken = false, nil, nil
        local has = K.has()
        sayPursuit()
        log("they lost you, and know %s", K.words())
        if cfg.showknown then
          if has.face or has.clothes or has.car then vh.notify("Police: you got away, but they know what to look for: " .. K.description())
          else vh.notify("Police: you got away, and nobody knows who you are. They only investigate") end
        end
        for id, c in pairs(my.cases) do if my.face and not c.known then local e = book.find(id) if e and e.seen == "officer" then c.known = true end end end
        save()
        K.tell()
      end
    elseif busy then heat = 0
    else
      if not H.uniform() then compare(now) end
      work()
    end
    if stars == 0 then changed(busy) end
    show()
    if now - saidAt > 5000 then K.tell() end
  end

  -- ---------------------------------------------------------------- what forensics found
  vh.on("record_set", function(_, v)
    if not cfg.known or type(v) ~= "table" or v.id == nil or v.from == "police-supremacy" then return end
    if v.who ~= nil and v.who ~= (book.who() or "you") then return end
    local c = mine().cases[tostring(v.id)]
    if c and tonumber(v.found) and v.state == nil and not v.confessed and not c.found and not c.asked then      -- once; the detective tells the same event
      c.found, c.points = true, math.max(5, math.min(95, c.points + math.floor(tonumber(v.found))))
      save()
      log("the traces: evidence %d", c.points)
    end
  end)

  -- ---------------------------------------------------------------- the page
  function K.words()
    local has, out = K.has(), {}
    for _, k in ipairs({"face", "clothes", "car", "camera"}) do if has[k] then out[#out + 1] = k end end
    return #out > 0 and table.concat(out, ", ") or "nothing"
  end
  function K.line(kind)                             -- for a row
    if not cfg.known then return "off" end
    if not cfg.showknown then return "hidden" end
    if not S.me() then return "-" end
    mine()
    local list = kind == "face" and {my.face} or kind == "camera" and {my.camera} or my[kind]
    if #list == 0 then return kind == "camera" and "not filmed" or "not known" end
    if kind == "camera" and my.camera.look then return "filmed, nobody has looked at it yet" end
    local till = 0
    for _, i in ipairs(list) do till = math.max(till, i.till) end
    local left = math.max(1, math.ceil((till - S.minute()) / HOUR))
    return "known for " .. (left >= 48 and left // 24 .. " more days" or left .. " more hours")
  end
  function K.count() if not S.me() then return 0 end mine() local c = 0 for id in pairs(my.cases) do if open(book.find(id)) then c = c + 1 end end return c end
  return K
end
