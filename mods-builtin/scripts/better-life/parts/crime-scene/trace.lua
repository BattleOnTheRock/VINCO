-- Crime scene, the traces: what forensics finds and in which order, the light at night, what becomes of it a day or more later, and the
-- candles afterwards.
--   L.make(sc)            three to five traces for this kind of crime, thrown once
--   L.tick(sc, now)       forensics goes from one to the next: a marker, a picture, a sentence ("crime_scene_find")
--   L.light(sc)           floodlights and their light, while it is dark
--   L.results() L.shrine()      once a second, wherever you are
-- What you did yourself leaves traces about you ("about" = "player"). Together they are told to the court with "record_set" {id, found}.
return function(vh, X)
  local S = X.S
  local function n(...) return X.n(...) end
  local L = {}
  local SPOTS = {{2.6, 0.4}, {-1.8, 2.2}, {0.9, -3.1}, {-3.4, -1.2}, {3.9, 3.0}}      -- metres round the place
  local WORK, SLOW = 9000, 45000                 -- ms at each trace; at most until they are there
  -- what -> {text, points}: how much it says about who it was
  local FINDS = {
    casings = {{"Cartridge cases, all from the same weapon.", 18}, {"Cartridge cases from two different weapons.", 10}},
    blood = {{"Blood that is not the victim's.", 25}, {"Blood, but only the victim's.", 4}},
    print = {{"The print of a shoe with a worn heel.", 14}, {"Half a fingerprint on a piece of glass.", 20}, {"Prints of gloves. Somebody was careful.", 3}},
    tyre = {{"Marks of tyres. Somebody left in a hurry.", 10}, {"A little paint of a car on the kerb.", 16}},
    phone = {{"A phone with a broken screen. It still rings.", 20}, {"A phone that nobody can unlock yet.", 8}},
    camera = {{"A camera over a door filmed the street.", 28}, {"The camera over the door has been broken for months.", 0}},
    cloth = {{"A piece of cloth, torn off a jacket.", 10}, {"A cap. Somebody lost it while running.", 15}},
  }
  local KIND = {murder = {"casings", "blood", "print", "camera", "cloth", "phone"}, shooting = {"casings", "blood", "camera", "tyre", "print"}, robbery = {"print", "camera", "cloth", "phone", "tyre"},
    arson = {"cloth", "print", "camera", "phone"}, hit_and_run = {"tyre", "blood", "camera", "cloth"}, assault = {"blood", "print", "phone", "cloth", "camera"}}
  L.KIND, L.FINDS = KIND, FINDS

  function L.make(sc)
    if sc.traces then return end
    sc.traces = {}
    local bag = {}
    for _, what in ipairs(KIND[sc.kind] or KIND.assault) do bag[#bag + 1] = what end
    local g = sc.guilty
    if g and not g.gun or sc.kind == "murder" and not g and math.random() < 0.35 then for i = #bag, 1, -1 do if bag[i] == "casings" then table.remove(bag, i) end end end
    local want = math.min(#bag, 3 + math.random(0, 2))
    for i = 1, want do
      local what = table.remove(bag, i == 1 and 1 or math.random(#bag))
      local f = FINDS[what][math.random(#FINDS[what])]
      if g and what == "casings" then f = FINDS.casings[1] end
      if g and what == "camera" and g.mask then f = {"A camera filmed the street, but the face is covered.", 6} end
      if g and what == "casings" and g.picked then f = {"Somebody picked up the cartridge cases before we came.", 8} end
      local at = X.road.add(sc.at, {x = SPOTS[i][1], y = SPOTS[i][2]}, 1)
      sc.traces[i] = {what = what, text = f[1], points = f[2], at = at}
    end
  end
  function L.sum(sc) local c = 0 for _, f in ipairs(sc.traces or {}) do if f.found then c = c + f.points end end return math.max(0, math.min(100, c - (sc.spoilt or 0))) end
  function L.count(sc) local c = 0 for _, f in ipairs(sc.traces or {}) do if f.found then c = c + 1 end end return c end
  function L.found(sc, i, by)
    local f = sc.traces[i]
    if not f or f.found then return end
    f.found = true
    vh.emit("crime_scene_find", {id = sc.id, from = X.ID, n = i, what = f.what, text = f.text, points = f.points, about = sc.guilty and f.points > 5 and "player" or "other"})
    X.log("find %d: %s, %d points%s", i, f.what, f.points, by and ", by " .. by or "")
    if X.near() < 40 and X.cfg().notes then vh.note{kind = "info", title = "Forensics", text = f.text} end
    X.tell()
  end

  -- ---------------------------------------------------------------- forensics at work
  local function mark(sc, f)                     -- the little yellow marker beside it
    if f.marker then return end
    f.marker = true
    vh.after(0, function()
      local set = X.scene() == sc and S.things({{model = {"prop_am_police_evidencemarkers_01a"}, at = X.road.add(f.at, {x = 0.5, y = 0.2}, 1), heading = math.random() * 6}})
      if not set then return end
      for _, e in ipairs(set) do if S.there(e) then n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", e, true, true) end end
      if X.scene() ~= sc then return S.strike(set) end
      sc.sets[#sc.sets + 1] = set
    end)
  end
  function L.tick(sc, now)                       -- true when there is nothing left to do
    local job = sc.forensics
    if not job or job.state ~= "working" then return end
    local i = job.trace or 0
    local f = sc.traces[i]
    if f and not f.found then
      if not f.arrived and now - f.sent > SLOW then f.arrived = now end      -- they cannot get there: they look from where they are
      if f.arrived then
        mark(sc, f)
        if now - f.arrived > WORK then L.found(sc, i) else return end
      else return end
    end
    i = i + 1
    f = sc.traces[i]
    if not f then return true end
    job.trace, f.sent = i, now
    if f.found then return end
    vh.emit("service_order", {id = job.id, n = 1, to = X.road.add(f.at, {x = 0.5, y = 0.5}, 1), look = f.at, pose = "inspect", key = i})
    vh.emit("service_order", {id = job.id, n = 2, to = X.road.add(f.at, {x = -1.4, y = 0.9}, 1), look = f.at, pose = "camera", key = -i})
  end
  function L.at(sc, v) local f = sc.traces[v.key] if f and v.n == 1 and not f.arrived then f.arrived = vh.ticks() end end      -- "service_at"

  -- ---------------------------------------------------------------- light at night
  -- vh.hold_lights holds it in every picture of the game. The strength was tried in a room: 30,000 lights 5 x 8 m well, 1,000 is hardly
  -- seen by day. Out here nobody has looked yet, so it can be set, and the test takes pictures of three strengths.
  local held = false
  function L.dark() local h = S.hour() return h >= 19 or h < 7 end
  local function lamps(sc)                       -- where the two masts stand: beside the place, not on it
    local d = sc.plan.way or {x = 1, y = 0}
    local side = {x = d.y, y = -d.x}
    return {X.road.add(sc.at, d, 4.6, side, 3.2), X.road.add(sc.at, d, -4.6, side, -3.2)}
  end
  function L.lamps(sc) return lamps(sc) end
  function L.stand(sc)                           -- the masts and their generator
    if sc.lit or not X.cfg().light then return end
    sc.lit = true
    local list = {}
    for i, p in ipairs(lamps(sc)) do list[i] = {model = {"prop_am_floodlight_01a", "prop_am_floodlight_03a"}, at = p, heading = X.road.heading({x = sc.at.x - p.x, y = sc.at.y - p.y})} end
    list[3] = {model = {"prop_am_generator_01a"}, at = X.road.add(list[1].at, {x = 1.4, y = 0.6}, 1), heading = 0}
    vh.after(0, function()
      local set = X.scene() == sc and S.things(list)
      if not set then return end
      for _, e in ipairs(set) do if S.there(e) then n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", e, true, true) n("ENTITY::FREEZE_ENTITY_POSITION", e, true) end end
      if X.scene() ~= sc then return S.strike(set) end
      sc.lamp = set
      X.log("floodlights stand, %d things", #set)
    end)
  end
  function L.list(sc, share)                     -- the lights: one before each mast, and one over the place
    local out, power = {}, 30000 * share
    for i, p in ipairs(lamps(sc)) do
      local to = {x = p.x + (sc.at.x - p.x) * 0.25, y = p.y + (sc.at.y - p.y) * 0.25}
      out[i] = {x = to.x, y = to.y, z = p.z + 2.3, r = 255, g = 244, b = 224, range = 13, intensity = power}
    end
    out[3] = {x = sc.at.x, y = sc.at.y, z = sc.at.z + 3.4, r = 255, g = 246, b = 232, range = 11, intensity = power * 0.6}
    return out
  end
  function L.light(sc)
    local on = sc and sc.lamp and L.dark() and X.cfg().light and X.near() < 150 and vh.has("hold_lights")
    if on then
      local ok, frames, missed = vh.hold_lights(L.list(sc, (X.cfg().bright or 50) / 100), 1000)
      if ok then held, sc.frames, sc.missed = true, frames, missed end
    elseif held then held = false vh.hold_lights({}) end
  end
  function L.out() if held then held = false vh.hold_lights({}) end end

  -- ---------------------------------------------------------------- a day or more later
  local SAID = {
    caught = {"The police have arrested somebody. The traces led to them.", "Somebody gave themselves up. The traces left no way out."},
    known = {"The police know who it was, and look for them.", "There is a name, but nobody knows where they are."},
    cold = {"No name, no witness. The file goes into a cupboard.", "The traces lead nowhere. The police ask for help."},
  }
  L.SAID = SAID
  function L.close(sc)                           -- the scene is over: what it will come to
    local sum, st = L.sum(sc), X.st()
    if sc.guilty and sc.guilty.id and sum > 0 then
      vh.emit("record_set", {id = sc.guilty.id, found = math.min(30, sum // 3), who = sc.guilty.who})
      X.log("the court hears of the traces: %d percent more", math.min(30, sum // 3))
    end
    local owned = sc.guilty and sc.guilty.owned or nil      -- you said it was you; solved without that: somebody has told the end already
    if owned or not sc.solved then st.open[#st.open + 1] = {id = sc.id, owned = owned, kind = sc.kind, area = sc.area, due = S.day() + 1 + (math.random() < 0.4 and 1 or 0), mine = sc.guilty ~= nil or nil, who = sc.guilty and sc.guilty.who or nil, sum = sum} end
    while #st.open > 6 do table.remove(st.open, 1) end
    if sc.dead > 0 then st.shrine = {x = sc.at.x, y = sc.at.y, z = sc.at.z, till = S.day() + 3, from = S.day(), mine = sc.guilty ~= nil or nil} end
    X.save()
  end
  function L.results()
    local st, day = X.st(), S.day()
    for i, o in ipairs(st.open) do
      if day >= (tonumber(o.due) or 0) then
        table.remove(st.open, i)
        X.save()
        local luck = math.random() * 100
        local state = o.owned and "caught" or o.mine and (o.sum >= 45 and "known" or "cold") or luck < o.sum + 15 and "caught" or luck < o.sum + 40 and "known" or "cold"
        local text = SAID[state][o.owned and 2 or math.random(#SAID[state])]
        vh.emit("crime_scene_result", {id = o.id, from = X.ID, kind = o.kind, state = state, text = text, area = o.area, day = day})
        X.log("result of %s: %s (%d points)", tostring(o.id), state, o.sum)
        local you = o.mine and state == "known" and (o.who == nil or o.who == X.who())      -- the other one of the two did it: then it is news like any other
        if X.cfg().notes and S.free() then vh.note{kind = you and "alarm" or "info", title = "Crime scene: " .. tostring(o.area), text = you and "The traces are enough. The police know that it was you." or text} end
        return
      end
    end
  end
  function L.told(id)                            -- another mod (Cases) said how it ended
    local st = X.st()
    for i, o in ipairs(st.open) do if o.id == id then table.remove(st.open, i) X.save() return true end end
  end

  -- ---------------------------------------------------------------- candles and flowers, for three days
  local shrine                                   -- what stands there now: {set, prompt}
  function L.gone() if shrine then S.strike(shrine.set) if shrine.prompt then vh.note_close(shrine.prompt) end shrine = nil end end
  function L.shrineOn() return shrine ~= nil end
  local function flowers()
    local st = X.st()
    local m, price = st.shrine, S.cost(10)
    if not m then return end
    local ok, why = vh.cash_take(price, "Flowers")
    if not ok then return vh.notify(why or "Not enough money") end
    m.yours = S.day()
    X.save()
    S.deed("flowers", {points = m.mine and 0 or 2, seen = "witness"})
    vh.note{kind = "receipt", title = "Flowers", text = m.mine and "You put them down and look away. Nobody here knows." or "You put them down with the others. Somebody nods to you.", amount = X.money(price)}
    L.gone()
  end
  function L.shrine()
    local st, me = X.st(), S.me()
    local m = st.shrine
    if not m or not me then return end
    if S.day() > (tonumber(m.till) or 0) or not X.cfg().shrine then st.shrine = nil X.save() return L.gone() end
    local d = S.far(S.pos(me), m)
    if shrine then if d > 160 then L.gone() end return end
    if d > 120 or d < 25 or X.scene() or S.seen(m) then return end
    shrine = {}
    vh.after(0, function()
      local at = X.road.kerb(m)
      local list, day = {}, S.day() - (tonumber(m.from) or S.day())
      local WHAT = {"prop_am_candle_memorial_01a", "veg_pot_flower_bouquet_01", "prop_am_candles_01a", "veg_pot_flower_bouquet_02", "prop_am_candles_03a", "veg_pot_flower_bouquet_03", "prop_am_candle_memorial_01a", "prop_am_candles_05a"}
      for i = 1, math.min(8, 3 + day * 2 + (m.yours and 1 or 0)) do list[i] = {model = {WHAT[i]}, at = {x = at.x + (i % 4 - 1.5) * 0.45, y = at.y + (i // 4) * 0.4, z = at.z}, heading = i} end
      local set = S.things(list)
      if not set then shrine = nil return end
      for _, e in ipairs(set) do if S.there(e) then n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", e, true, true) end end
      if not shrine then return S.strike(set) end
      shrine.set = set
      if not m.yours and vh.has("prompt") then shrine.prompt = vh.prompt{text = "Lay down flowers", price = X.money(S.cost(10)), at = at, radius = 2.5, on_use = flowers} end
      X.log("candles for somebody, day %d, %d things", day, #set)
    end)
  end
  return L
end
