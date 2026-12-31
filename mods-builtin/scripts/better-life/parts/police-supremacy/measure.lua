-- Police Supremacy, measuring: what the game's own police, medics and people do by themselves, written to the log. It reads only.
-- While it is on, the mod itself does nothing (main.lua asks M.on()). Off after a restart.
--   M.set(on)      the switch of the page          M.on()       is it measuring
--   M.tick(now)    twice a second while it is on   M.gauge()    what was counted so far, nil while off (the page reads it, and gives one order)
--   M.verdict()    the answer so far, in words     M.note(text) a line of the measurement in the log
-- H: n, me, there, dead, pos, dist, carOf, wanted, cops() and people() (around the player, new each second), unarmed (weapons that are none)
return function(vh, H)
  local n, me, there, dead, pos, dist, carOf, wanted = H.n, H.me, H.there, H.dead, H.pos, H.dist, H.carOf, H.wanted
  local M = {}
  -- The unnamed ones by hash; what they give is shown in this build's code. A read that fails is left out.
  local READ = {
    score = "LAW::GET_WANTED_SCORE",
    incident = "_UNNAMED::_0xC6083B9EAAA46238",     -- (ped, slot, also inactive) -> the incident's number, -1 none
    evasion = "MISC::_0x336FF3B161B9577A",          -- (ped, slot, also inactive) -> 0 to 6
    pursuers = "MISC::_0x6CD3654A4EA32D06",         -- (ped) -> officers after that person
    threat = "_UNNAMED::_0xD12B57E626BBC4B2",       -- (ped) -> threat state
    witnesses = "LAW::ARE_WITNESSES_ACTIVE",
    seen = "LAW::_GET_TIME_SINCE_LAST_SEEN_BY_LAW", -- (ped, slot, also inactive) -> seconds
    target = "PED::GET_CURRENT_TARGET_FOR_PED",
    arrested = "TASK::IS_PED_BEING_ARRESTED",
    cuffed = "TASK::IS_PED_CUFFED",
    group = "PED::GET_PED_RELATIONSHIP_GROUP_HASH",
  }
  local gauge                                       -- the measurement, nil while off
  local function note(text) vh.log("police-measure: " .. text) end
  local function read(what, ...)
    if gauge.broken[what] then return nil end
    if not gauge.used[what] then                    -- should the game stop here, the last line in the log says at which read
      gauge.used[what] = true
      note("first read: " .. what)
    end
    local ok, value = pcall(vh.native, READ[what], ...)
    if ok then return value end
    gauge.broken[what] = true
    note(what .. " can't be read: " .. tostring(value))
  end
  local function law(p)                             -- what the game's law keeps about that person
    local incident = read("incident", p, 0, false) or -1
    return {score = read("score", p) or -1, incident = incident, evasion = incident >= 0 and read("evasion", p, 0, false) or -1,
            pursuers = read("pursuers", p) or -1, threat = read("threat", p) or -1,
            seen = incident >= 0 and read("seen", p, 0, false) or -1}
  end
  local function lawText(l) return string.format("score %d, incident %d, evasion %d, pursuers %d, threat %d, last seen %.0f s", l.score, l.incident, l.evasion, l.pursuers, l.threat, l.seen) end
  local function after(p)                           -- how many officers go for that person, and the nearest officer
    local count, near = 0, 999
    local at = pos(p)
    for _, c in ipairs(H.cops()) do
      if there(c) and not dead(c) then
        if n("PED::IS_PED_IN_COMBAT", c, p) or read("target", c) == p then count = count + 1 end
        near = math.min(near, dist(pos(c), at))
      end
    end
    return count, near
  end
  local function line(key, text, extra)             -- only when it changed, or every ten seconds
    local now, last = vh.ticks(), gauge.lines[key]
    if last and last.text == text and now - last.at < 10000 then return end
    gauge.lines[key] = {text = text, at = now}
    note(key .. ": " .. text .. (extra or ""))
  end
  local SERVICE = {"police", "sheriff", "swat", "ambul", "medic", "fire", "army", "milit", "barracks", "riot", "fbi", "tank"}
  local function meet(e, vehicle)                   -- each kind of person on duty and each service vehicle once
    local key = vh.model_key(e)
    if key == nil or gauge.met[key] then return end
    gauge.met[key] = true
    local name = vh.model_name(key) or "model " .. tostring(key)
    if vehicle then
      for _, part in ipairs(SERVICE) do
        if string.lower(name):find(part, 1, true) then
          gauge.services = gauge.services + 1
          return note("vehicle " .. name .. " at " .. wanted() .. " stars")
        end
      end
    elseif not name:find("^a_") then                -- a_ = passers-by
      local group = read("group", e)
      note(string.format("person %s, group %s, at %d stars", name, math.type(group) == "integer" and string.format("0x%08X", group & 0xFFFFFFFF) or "?", wanted()))
    end
  end
  local function tickGauge(now)
    local g, ped = gauge, me()
    -- who commits a crime right now (twice a second)
    for _, p in ipairs(H.people()) do
      if there(p) and not dead(p) then
        local what = n("PED::IS_PED_SHOOTING", p) and "shoots" or n("PED::IS_PED_JACKING", p) and "steals a car" or n("PED::IS_PED_IN_MELEE_COMBAT", p) and "fights" or nil
        local key = tostring(p)
        local c = g.crimes[key]
        if what and not c and g.open < 6 then
          g.count, g.open = g.count + 1, g.open + 1
          c = {ped = p, id = "npc " .. g.count, what = what, mission = n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p)}
          g.crimes[key] = c
        end
        if what and c and not c.over then c.what, c.at = what, now end
      end
    end
    if now < g.next then return end
    g.next = now + 1000
    g.seconds = g.seconds + 1
    -- you
    local mine, level = law(ped), wanted()
    local armed = not H.unarmed[vh.weapon(ped)]
    local hunters, near = after(ped)
    local held = read("arrested", ped)
    held = held == true or type(held) == "number" and held ~= 0
    if level > 0 then
      local row = level .. (armed and " armed" or " unarmed")
      local r = g.stars[row] or {seconds = 0, combat = 0, arrest = 0}
      g.stars[row] = r
      r.seconds, r.combat, r.arrest = r.seconds + 1, r.combat + (hunters > 0 and 1 or 0), r.arrest + (held and 1 or 0)
    end
    line("you", string.format("%d stars, %s, %s, %s, witnesses %s, officers %d, going for you %d%s", level, armed and "armed" or "unarmed",
      carOf(ped) and "in a car" or n("ENTITY::GET_ENTITY_SPEED", ped) > 0.5 and "moving" or "still", lawText(mine), tostring(read("witnesses", ped)), #H.cops(), hunters, held and ", BEING ARRESTED" or ""),
      string.format(", nearest %.0f m", near))
    -- them, for 30 s after the last deed
    for _, c in pairs(g.crimes) do
      if not c.over then
        if not there(c.ped) then c.over = "gone"
        elseif dead(c.ped) then c.over = "dead"
        elseif now - c.at > 30000 then c.over = "calm" end
        if c.over then
          g.open = g.open - 1
          line(c.id, c.over .. (c.police and ", the police had been after them" or ", no officer cared"))
          if c.over == "dead" and c.police then g.shot = g.shot + 1 end
          c.ped = nil
        else
          local l = law(c.ped)
          local officers, d = after(c.ped)
          local cuffed = read("cuffed", c.ped) == true
          if l.score > 0 and not c.scored then c.scored = true; g.scored = g.scored + 1 end
          if l.incident >= 0 and not c.incident then c.incident = true; g.incidents = g.incidents + 1 end
          if d < 60 and not c.close then c.close = true; g.close = g.close + 1 end
          if officers > 0 and not c.police then c.police = true; g.chased = g.chased + 1 end
          if cuffed and not c.cuffed then c.cuffed = true; g.cuffed = g.cuffed + 1 end
          line(c.id, string.format("%s%s, %s, officers going for them %d%s", c.what, c.mission and " (mission or mod person)" or "", lawText(l), officers, cuffed and ", CUFFED" or ""),
            string.format(", nearest officer %.0f m", d))
        end
      end
    end
    -- one order given with the test row: does it hold
    local o = g.order
    if o then
      if now > o.till or not there(o.cop) or not there(o.ped) then
        g.order = nil
        note("order: over")
      else
        local cuffed = read("cuffed", o.ped) == true
        line("order", string.format("officer on foot %s, in combat with you %s, suspect cuffed %s, target is the suspect %s", tostring(carOf(o.cop) == nil),
          tostring(n("PED::IS_PED_IN_COMBAT", o.cop, ped)), tostring(cuffed), tostring(read("target", o.cop) == o.ped)), string.format(", %.0f m apart", dist(pos(o.cop), pos(o.ped))))
      end
    end
    if g.seconds % 3 == 0 then
      for _, p in ipairs(vh.nearby_people(120, 48)) do meet(p) end
      if vh.nearby_vehicles then for _, v in ipairs(vh.nearby_vehicles(120, 32)) do meet(v, true) end end
    end
  end
  local function verdict()                          -- the answer so far, in a few words
    local g = gauge
    if not g then return "not measuring" end
    if g.close == 0 then return "no crime near an officer yet" end
    return string.format("officers went after %d of %d", g.chased, g.close)
  end
  local function measure(on)
    if on == (gauge ~= nil) then return end
    if on then
      gauge = {broken = {}, used = {}, lines = {}, met = {}, crimes = {}, stars = {}, count = 0, open = 0, close = 0, scored = 0, incidents = 0, chased = 0,
               cuffed = 0, shot = 0, services = 0, seconds = 0, next = 0}
      note("on. The mod itself does nothing now")
      return vh.notify("Police: measuring. The mod only watches until you switch it off")
    end
    local g = gauge
    note(string.format("RESULT after %d s: %d people committed a crime, %d near an officer, %d with a score, %d with an incident, %d with officers after them, %d cuffed, %d shot",
      g.seconds, g.count, g.close, g.scored, g.incidents, g.chased, g.cuffed, g.shot))
    local rows = {}
    for row in pairs(g.stars) do rows[#rows + 1] = row end
    table.sort(rows)
    for _, row in ipairs(rows) do
      local r = g.stars[row]
      note(string.format("RESULT you at %s: %d s, officers fighting you %d s, arresting you %d s", row, r.seconds, r.combat, r.arrest))
    end
    gauge = nil
    vh.notify("Police: measured. The result is in VINCOHook.log")
  end
  function M.on() return gauge ~= nil end
  function M.gauge() return gauge end
  M.set, M.tick, M.verdict, M.note = measure, tickGauge, verdict, note
  return M
end
