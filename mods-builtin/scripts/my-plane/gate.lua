-- The pass for the airfield. It counts on the grounds of a field where a plane of yours stands on a stand that is paid (or the school plane
-- you have just now), and only after you have shown it: at the gate, to somebody there or at the intercom, or over the radio when you fly
-- in with that plane. "Event airside" tells it to the others.
-- What it does: while you are on those grounds the highest wanted level is 0 and the police take no notice of you, both as the rows "Never
-- wanted" and "Police ignore you" of the menu do it (their two functions of the game are the only ones known to help; where the game keeps
-- its forbidden grounds nobody has found). That is more than a pass may do, so this file watches: a crime on the grounds takes the pass
-- away at once, and brings the stars it would have brought. Everything goes back when you leave, die, load, begin a mission, when somebody
-- else changes the level, and when the mod stops. If the game sends stars all the same, the pass is not used there again until the next
-- start, and the log says so. Measured on 2026-12-25 at the air station (M46): the level 0 holds the stars off, "Police ignore you" alone does not.
return function(vh, H)
  local S, n, log, say = H.S, H.n, H.log, H.say
  local A = {}
  local EDGE, GONE, SULK, QUIET, LEAVE = 260, 90000, 120, 4000, 180000      -- metres round the grounds where the gate is looked for; ms outside until the pass is put away; minutes nobody lets you in; ms without stars before; ms to leave when the pass ends while you are there
  local KNOWN = 400                              -- metres: so far off the game still knows its roads
  local GUARD = {"s_m_x_aa_securityguard_00", "s_f_x_aa_securityguard_00"}
  local up                                       -- {field, was = the level before, since}: the pass is at work
  local after                                    -- {was, till}: somebody else held the level when it was given back
  local gates, gate = {}, nil                    -- field -> list; the one at work: {field, at, prompt, person, tried}
  local outside, starAt, broken, sent = {}, -1e9, {}, nil
  local quiet = {}                               -- the counters of the game were silent once
  local flown                                    -- the vehicle you sat in when the pass began

  -- ---------------------------------------------------------------- who has one
  local function why(f)                          -- which plane gives you the pass for F, or nil
    for _, p in ipairs(H.get().list) do
      if p.field == f.id and not p.waits and not p.wreck and not p.chained and not p.owed then
        local e = H.world.entity(p)
        if H.flat(e and S.pos(e) or p, f) <= f.r + (H.world.aboard(p) and 300 or 0) then return H.kind(p).name end
      end
    end
    -- One that is bought and paid waits there, whether it is in the world yet or not.
    for _, p in ipairs(H.get().list) do if p.waits == f.id and p.field == f.id and not p.chained and not p.owed then return H.kind(p).name end end
    if H.world.guest(f) then return "school plane" end
  end
  function A.pass(f) return why(f) ~= nil end
  function A.shown(f) return H.get().shown[f.id] == true end
  function A.refused(f)                          -- minutes of the game nobody lets you in any more, or nil
    local till = tonumber(H.get().refused[f.id])
    local left = till and till - S.minute()
    if left and (left <= 0 or left > SULK) then H.get().refused[f.id] = nil return nil end
    return left
  end
  function A.tell()
    local list = {}
    for _, f in ipairs(H.FIELDS) do
      local pass = A.pass(f)
      if pass or A.shown(f) then list[#list + 1] = {id = f.id, name = f.name, pass = pass, shown = A.shown(f)} end
    end
    vh.emit("airside", {from = H.ID, who = H.who(), fields = list})
  end
  local function changed()                       -- told only when it is something else than before
    local line = {}
    for _, f in ipairs(H.FIELDS) do line[#line + 1] = (A.pass(f) and "p" or "-") .. (A.shown(f) and "s" or "-") end
    line = table.concat(line)
    if line ~= sent then sent = line A.tell() end
  end
  function A.says()                              -- one line for the page and the app
    local at = H.here()
    local f = at and H.fieldAt(at, EDGE)
    if not f then return "no airfield here" end
    if A.refused(f) then return "the gate does not let you in" end
    if not A.pass(f) then return "none for " .. f.name end
    if broken[f.id] then return "the guards here do not take it" end
    return A.shown(f) and (up and "shown, the grounds are open" or "shown") or "not shown yet"
  end

  -- ---------------------------------------------------------------- the police leave you alone, and no longer
  local function level() return tonumber((n("PLAYER::GET_MAX_WANTED_LEVEL"))) or 0 end
  local function stars() local p = S.me() return p and tonumber((n("PLAYER::GET_PLAYER_WANTED_LEVEL", p))) or 0 end
  local function row(name) if not vh.has("row_state") then return false end local ok, on = vh.row_state("Wanted", name) return ok == true and on == true end
  local function begin(f)
    local p, was = S.me(), level()
    up = {field = f, was = was > 0 and was or nil, since = vh.ticks()}
    after, flown, quiet = nil, S.car(p), {}
    if up.was then n("PLAYER::SET_MAX_WANTED_LEVEL", 0) end
    n("PLAYER::SET_POLICE_IGNORE_PLAYER", p, true)
    log("airside: open at %s, level %d before, score %s", f.id, was, tostring(n("LAW::GET_WANTED_SCORE", p)))
  end
  function A.lift(reason)                        -- everything back as it was
    if not up then return end
    local u, p = up, S.me()
    up = nil
    if u.was then
      if level() == 0 and not row("Never wanted") then n("PLAYER::SET_MAX_WANTED_LEVEL", u.was) end
      after = {was = u.was, till = vh.ticks() + 10000}
    end
    if p and not row("Police ignore you") and not row("Everyone ignores you") then n("PLAYER::SET_POLICE_IGNORE_PLAYER", p, false) end
    log("airside: closed at %s after %d s: %s, level now %d", u.field.id, (vh.ticks() - u.since) // 1000, reason, level())
  end
  local function look()                          -- who holds the level for a moment gives back what stood there before: our 0
    if not after then return end
    if vh.ticks() > after.till then after = nil return end
    if not up and level() == 0 and not row("Never wanted") then n("PLAYER::SET_MAX_WANTED_LEVEL", after.was) log("airside: the level was 0 again, now %d", after.was) end
  end
  local function crime(what, want)               -- the pass is gone, and the stars come that would have come. want 0: whoever told it sees to them
    if not up then return end
    local f = up.field
    A.lift("a crime, " .. what)
    H.get().shown[f.id] = nil
    H.get().refused[f.id] = S.minute() + SULK
    H.save()
    local p = S.me()
    if want > 0 and p and vh.mission() == false and stars() < want then
      vh.emit("police_called", {from = H.ID})
      n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", p, want)
    end
    log("airside: %s at %s, %d star(s)", what, f.id, want)
    vh.note{kind = "alarm", title = f.name, text = "The pass does not cover that. The gate lets you in again in two hours.", seconds = 8}
    changed()
  end
  local COUNTERS = {{"PLAYER::_0xA165B007F6008060", "somebody run over", 1}}      -- ms since it last happened
  local function watch(p)                        -- four times a second while the pass is at work
    if n("PED::IS_PED_SHOOTING", p) == true then return crime("a shot", 2) end
    if n("PED::IS_PED_IN_MELEE_COMBAT", p) == true then return crime("a fight", 1) end
    local e = vh.has("aimed_entity") and vh.aimed_entity(100)
    if e and n("ENTITY::IS_ENTITY_A_PED", e) == true and S.alive(e) and n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) == true then return crime("a weapon pointed at somebody", 1) end
    for i, c in ipairs(COUNTERS) do
      local ok, ago = pcall(n, c[1], n("PLAYER::GET_PLAYER_INDEX"))
      if not ok or type(ago) ~= "number" or ago < 0 or ago >= 1000 then quiet[i] = true elseif quiet[i] then return crime(c[2], c[3]) end
    end
    local v = S.car(p)
    if v and v ~= flown then
      flown = v
      if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) == p and not H.world.owner(v) and n("VEHICLE::IS_VEHICLE_STOLEN", v) == true then return crime("somebody else's vehicle", 2) end
    elseif not v then flown = nil end
  end
  local function guard()                         -- four times a second
    look()
    local p = S.me()
    local many = p and stars() or 0
    if many > 0 then starAt = vh.ticks() end
    if up then
      if not p or not S.alive(p) then return A.lift("you are dead") end
      if vh.mission() ~= false then return A.lift("a mission") end
      if not H.cfg.airside then return A.lift("switched off") end
      local at = S.pos(p)
      if H.flat(at, up.field) > up.field.r then return A.lift("outside") end
      if A.pass(up.field) then up.last = nil
      elseif not up.last then                    -- sold, given back or not paid while you stand there: nobody drops the police on you for that
        up.last = vh.ticks() + LEAVE
        log("airside: no pass any more at %s", up.field.id)
        say("your pass for " .. up.field.name .. " has ended. You have three minutes to leave the grounds")
      elseif vh.ticks() > up.last then return A.lift("no pass any more") end
      if many > 0 then
        local f = up.field
        if level() > 0 then return crime("stars from somebody else", 0) end      -- somebody meant it
        if up.cleared then
          broken[f.id] = true
          A.lift("the stars came back")
          log("airside: the pass does not help at %s, it is not used there any more", f.id)
          return say("the guards at " .. f.name .. " do not take the pass. Leave the grounds")
        end
        up.cleared = true
        log("airside: %d star(s) in spite of it after %d s, cleared once", many, (vh.ticks() - up.since) // 1000)
        return n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", p)
      end
      if level() > 0 then up.was = level() n("PLAYER::SET_MAX_WANTED_LEVEL", 0) end      -- another row was turned meanwhile
      return watch(p)
    end
    if not p or not H.cfg.airside or many > 0 or vh.ticks() - starAt < QUIET or not S.alive(p) or vh.paused() or vh.mission() ~= false then return end
    local f = H.fieldAt(S.pos(p))
    if f and f.kind ~= "pad" and A.shown(f) and A.pass(f) and not A.refused(f) and not broken[f.id] then begin(f) end
  end
  vh.every(250, guard)
  vh.on("offence", function(_, v) if up and type(v) == "table" and v.from ~= H.ID and (tonumber(v.grade) or 1) >= 2 then crime("told by " .. tostring(v.from), 0) end end)
  vh.on("police_called", function(_, v) if up and type(v) == "table" and v.from ~= H.ID then crime("a call to the police", 0) end end)

  -- ---------------------------------------------------------------- showing it
  local function close()
    if not gate then return end
    if gate.prompt then vh.note_close(gate.prompt) end
    if gate.person then S.leave(gate.person, "done") end
    gate = nil
  end
  local function whyNot(f)
    if A.refused(f) then return "\"Not today. We know what happened here\"" end
    if not A.pass(f) then return "you have no pass for " .. f.name end
    if stars() > 0 then return "not with the police behind you" end
    if not H.able() then return H.notNow(true) end
    local v = S.car(S.me())
    if v and (n("ENTITY::GET_ENTITY_SPEED", v) or 0) > 1.5 then return "stop at the gate first" end
  end
  local function show(f, how)
    local d, plane = H.get(), why(f)
    d.shown[f.id] = true
    outside[f.id] = nil
    H.save()
    log("airside: shown at %s, %s", f.id, how)
    vh.note{kind = "receipt", title = "Airside pass", text = string.format(H.world.guest(f) and "%s: %s, for a lesson. The grounds are open to you until you leave." or "%s: %s, stand paid. The grounds are open to you until you leave.", f.name, plane or "your plane"), seconds = 8}
    changed()
  end
  local asking
  local function scene(f, q)
    if asking then return end
    local no = whyNot(f)
    if no then return say(no) end
    if A.shown(f) then return say("the gate knows you already") end
    asking = vh.talk{ped = q and q.ped or nil, name = "Gate", seconds = 25, text = q and "Good day. Only people with a pass beyond this point. May I see yours?" or "Gate, good day. Only people with a pass. Hold yours up to the camera, please.",
      options = {{id = "show", text = "Show the pass"}, {id = "no", text = "Never mind"}}, on_answer = function(id)
        asking = nil
        if id ~= "show" then return end
        local again = whyNot(f)
        if again then return say(again) end
        if q and not q.over then S.pose(q.ped, "clipboard") end
        show(f, q and "to somebody at the gate" or "at the intercom")
        if gate and gate.prompt then vh.note_close(gate.prompt) gate.prompt = nil end
      end}
    if not asking then show(f, "without a panel") end      -- no panel can stand now: nobody is kept out by that
  end
  function A.call()                              -- the row and the button: at the edge of the grounds, where no gate was found, too
    local at = H.here()
    local f = at and H.fieldAt(at, EDGE)
    if not f or f.kind == "pad" then return say("go to the gate of an airfield first") end
    scene(f, gate and gate.field == f and gate.person or nil)
  end
  -- Waits; where roads lead onto the grounds. Nobody has written down where the gates are, and the game knows only the roads near you:
  -- so each side of the grounds is asked about when you are there, and what is found is kept.
  local function find(f, list, at)
    if not vh.has("road_near") then return end
    for i = 0, 15 do
      local a = i * math.pi / 8
      local edge = {x = f.x + math.cos(a) * f.r, y = f.y + math.sin(a) * f.r, z = f.z}
      local r, way = nil, nil
      if not list.known[i] and H.flat(edge, at) < KNOWN then r, way = vh.road_near(edge) end
      if r then list.known[i] = true end
      if r and math.abs(H.flat(r, f) - f.r) < 90 and math.abs(r.z - f.z) < 15 then
        local new = true
        for _, g in ipairs(list) do if H.flat(g, r) < 70 then new = false end end
        if new then
          local h = math.rad(way or 0)
          list[#list + 1] = {x = r.x, y = r.y, z = r.z, h = h, side = S.beside(r, nil, way, 5.5)}
        end
      end
      vh.wait(20)
    end
    log("airside: %d way(s) onto the grounds of %s", #list, f.id)
  end
  local function stand(at)                       -- the gate you come to, or none
    local f = H.fieldAt(at, EDGE)
    if not f or f.kind == "pad" or not A.pass(f) or A.shown(f) or not S.free() then return close() end
    local list = gates[f.id]
    if not list then list = {known = {}} gates[f.id] = list end
    if not list.from or H.flat(list.from, at) > 100 then
      list.from = at
      vh.after(0, function() find(f, list, at) end)
    end
    local best, bestD
    for _, g in ipairs(gates[f.id]) do local d = H.flat(g, at) if not bestD or d < bestD then best, bestD = g, d end end
    if not best or bestD > 90 then return close() end
    if gate and gate.at ~= best then close() end
    if not gate then
      gate = {field = f, at = best}
      gate.prompt = vh.has("prompt") and vh.prompt{text = "Show your pass at the gate", at = best, radius = 9, on_use = function() scene(f, gate and gate.person) end} or nil
    end
    if H.cfg.guard and not gate.person and not gate.tried and bestD > 25 and S.room() > 0 and not S.seen(best.side) then
      gate.tried = true
      local g = gate
      vh.after(0, function()
        local q, no = S.person{model = GUARD, at = best.side, heading = best.h + math.pi / 2, pose = "guard", name = "Gate"}
        if not q then return log("airside: nobody at the gate of %s: %s", f.id, no) end
        if gate == g then g.person = q else S.leave(q, "over") end
      end)
    end
    if gate.person and gate.person.over then gate.person = nil end
  end
  local function radio(at)                       -- flying in: the tower knows the plane
    local p, e = H.world.pilot()
    if not p then return end
    local f = H.fieldAt(at, 300)
    if not f or f.kind == "pad" or A.shown(f) or not A.pass(f) or A.refused(f) or stars() > 0 or not H.able() then return end
    if (n("ENTITY::GET_ENTITY_SPEED", e) or 0) < 5 or at.z - f.z < 15 then return end
    show(f, "over the radio")
    say("Tower: we see you. Your stand is free")
  end

  -- ---------------------------------------------------------------- once a second
  function A.tick()
    local at = H.here()
    if not at then return end
    local d, now = H.get(), vh.ticks()
    for id in pairs(d.shown) do                  -- away for good: the next time you show it again
      local f = H.field(id)
      if not f then d.shown[id] = nil
      elseif H.flat(at, f) <= f.r + 150 then outside[id] = nil
      else
        outside[id] = outside[id] or now
        if now - outside[id] > GONE then d.shown[id], outside[id] = nil, nil H.save() log("airside: you left %s, the pass is put away", id) end
      end
    end
    radio(at)
    stand(at)
    changed()
  end
  function A.stop() A.lift("the mod stops") close() if after and level() == 0 and not row("Never wanted") then n("PLAYER::SET_MAX_WANTED_LEVEL", after.was) end after = nil end
  function A.up() return up end
  function A.mend() broken = {} end
  return A
end
