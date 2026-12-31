-- Police duty, orders to your backup (in testing). A key beside an officer who came for you, a small window, and they do it at once:
--   stay here      they stand where they are                come along    a few steps behind you, until you drive off
--   watch them     beside whoever is in cuffs, and out of the way once the patrol car is there. Then you may go further away
--   you can go     thank you, they walk off
-- The word counts for everybody of them within 12 m. It holds until the next one or until the call and the wait for the car are over.
--
-- WHO AN OFFICER BELONGS TO. One at a time, and only the owner gives them a task. This is the one place where it is written down (M.owner):
--   "car"     car.lua, from the spawn until they stand beside their car: then H.out hands them to "call"
--   "call"    main.lua, the list `officers`: they go for the suspect. When the cuffs are on the list goes to "cuffs"
--   "cuffs"   arrest.lua, its list of cops: they stay with the cuffed one, lead them off or hand them over, and are let go
--   "scene"   scene.lua, the mate who walks beside you. When it becomes a hunt they go to "call"
--   "you"     this file: with your order they are TAKEN OUT of the list they were in (the mate stays in the scene, which leaves them alone as long
--             as M.has says so). They never go back into a list; at the end of the order they are let go here, once
-- The game's own officers belong to the game and never get an order.
-- Danger first: while an armed suspect runs free, those with an order go for the suspect too, and take up the order again afterwards.
-- Without an order one of them does the sensible thing: walk away from somebody in cuffs, and an officer watches them; are there two and it is
-- quiet for 25 s, one goes, and the last one stays as long as somebody stands there in cuffs.
-- The end: M.over(why) for all, let(m) for one of them. A load, your death, a mission, the end of duty and the end of the mod come through M.over.
return function(vh, H, S, U, arrest)              -- H.officers() the list of main.lua, H.release(ped)
  local M = {}
  local cfg, n = H.cfg, H.n
  local NEAR, HEAR, WATCH, QUIET, MOST = 3, 12, 15, 25000, 360000      -- metres: the key, your word, you leave the cuffed one; ms
  local mine = {}                                 -- {ped, order, who, q, since, taskAt, aside}
  local held                                      -- the latest in cuffs with officers: {who, cops, since, told}
  local key                                       -- {ped, prompt}
  local panel
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: crew: " .. string.format(text, ...)) end
  local function find(ped) for i, m in ipairs(mine) do if m.ped == ped then return m, i end end end
  local function out(list, ped) for i, o in ipairs(list) do if o == ped then table.remove(list, i) return true end end end
  local function mate() local c = H.scene.on() return c and c.mate and not c.mate.over and c.mate or nil end
  local function prisoner() return held and S.alive(held.who) and (arrest.has(held.who) or H.searching()) and held.who or nil end

  function M.has(ped) return find(ped) ~= nil end
  function M.owner(ped)
    if ped == nil then return nil end
    if find(ped) then return "you" end
    for _, o in ipairs(H.officers()) do if o == ped then return "call" end end
    if mate() and mate().ped == ped then return "scene" end
    if held then for _, o in ipairs(held.cops) do if o == ped then return "cuffs" end end end
    if arrest.has(ped) then return "cuffs" end
    local u = H.unit()
    for _, o in ipairs(u and u.crew or {}) do if o == ped then return "car" end end
    return nil
  end
  local function all()                            -- whoever could be told something
    local list = {}
    local function add(p) if S.alive(p) and not S.car(p) then list[#list + 1] = p end end
    for _, m in ipairs(mine) do add(m.ped) end
    for _, o in ipairs(H.officers()) do add(o) end
    if held then for _, o in ipairs(held.cops) do add(o) end end
    if mate() then add(mate().ped) end
    return list
  end
  function M.guarded(who) for _, m in ipairs(mine) do if m.order == "guard" and m.who == who then return true end end return false end

  -- ---------------------------------------------------------------- one of them is done
  local function let(m, why)
    local _, i = find(m.ped)
    if not i then return end
    table.remove(mine, i)
    log("one goes: %s", why)
    if m.q then                                   -- the scene's mate is the scene's to let go
      if why == "sent" and not m.q.over then S.leave(m.q, "done") end
      return
    end
    H.release(m.ped)
  end
  function M.drop(ped) local m, i = find(ped) if m then table.remove(mine, i) end end      -- somebody else takes them over: main.lua's hunt
  local function hide() if key then vh.note_close(key.prompt) key = nil end end
  function M.over(why)
    hide()
    if panel then U.unask(panel) panel = nil end
    for i = #mine, 1, -1 do let(mine[i], why) end
    held = nil
  end

  -- ---------------------------------------------------------------- an order
  local function task(m, now, me)                 -- given again when it is time, never each second
    local p, ped = S.pos(m.ped), m.ped
    m.taskAt = now
    if m.order == "come" then
      local d = S.far(p, S.pos(me))
      if d > 5 then n("TASK::TASK_GO_TO_ENTITY", ped, me, -1, 3.5, d > 12 and 3.0 or 1.4) else n("TASK::TASK_STAND_STILL", ped, 6000) end
      return
    end
    if m.order == "guard" and m.who and S.there(m.who) then
      local at = S.pos(m.who)
      if m.aside then
        if not m.asideAt then                     -- the way to the car is free: five metres off, away from it
          local dx, dy = p.x - at.x, p.y - at.y
          local long = math.max(0.5, math.sqrt(dx * dx + dy * dy))
          m.asideAt = {x = at.x + dx / long * 5, y = at.y + dy / long * 5, z = p.z}
          n("TASK::TASK_GO_TO_COORD_ANY_MEANS", ped, m.asideAt, 1.4, nil, false, 0, -1.0)
        end
        return
      end
      if S.far(p, at) > 3 then return n("TASK::TASK_GO_TO_ENTITY", ped, m.who, -1, 1.8, 1.4) end
      if not m.faced then m.faced = true return n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", ped, m.who, 2000, 0.0, 0.0, 0.0) end
    end
    n("TASK::TASK_STAND_STILL", ped, 9000)
  end
  local ANSWER = {stay = "they stay here", come = "they come along", guard = "they watch them", go = "thank you. They go back to work"}
  function M.give(ped, order)                     -- to this one and whoever hears it. -> how many
    local me, now = S.me(), vh.ticks()
    local who, count = prisoner(), 0
    if order == "guard" and not who then return 0 end
    for _, o in ipairs(all()) do
      if o == ped or S.far(S.pos(o), S.pos(me)) <= HEAR then
        local m = find(o)
        if not m then
          m = {ped = o}
          if mate() and mate().ped == o then m.q = mate() elseif not out(H.officers(), o) and held then out(held.cops, o) end
          mine[#mine + 1] = m
          n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", o, true, true)
          n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", o, true)
        end
        count = count + 1
        m.order, m.who, m.since, m.faced, m.aside, m.asideAt, m.fights = order, order == "guard" and who or nil, now, nil, nil, nil, nil
        n("TASK::CLEAR_PED_TASKS", o, false, false)
        if order ~= "go" then task(m, now, me) end
      end
    end
    if order == "go" then for i = #mine, 1, -1 do if mine[i].order == "go" then let(mine[i], "sent") end end end
    log("%s, to %d", order, count)
    return count
  end
  local function ask(ped)
    if panel or not S.alive(ped) then return end
    hide()
    local m, who = find(ped), prisoner()
    local function why(o) return m and m.order == o and "They do" or nil end
    panel = U.ask{window = {icon = "shield", sub = "Your backup"}, ped = ped, name = "Officer", text = "What do you need?", seconds = 20, options = {
      {id = "come", text = "Come with me", why = why("come")}, {id = "stay", text = "Wait here", why = why("stay")},
      {id = "guard", text = "Watch them for me", why = not who and "Nobody is in cuffs" or why("guard")}, {id = "go", text = "Thank you, you can go"}}, on_answer = function(id)
      panel = nil
      if ANSWER[id or ""] and S.alive(ped) and M.owner(ped) and M.give(ped, id) > 0 then say(ANSWER[id]) end
    end}
  end

  -- ---------------------------------------------------------------- once a second
  function M.hand(who, cops) if #cops > 0 then held = {who = who, cops = cops, since = vh.ticks()} end end      -- main.lua: the cuffs are on
  local function danger() local c = H.call() return c and c.kind.armed and c.state == "running" and S.alive(c.suspect) and c.suspect or nil end
  local function offer(me)                        -- the key beside the nearest one; whoever is in cuffs goes first
    local best, far
    for _, o in ipairs(all()) do local d = S.far(S.pos(o), S.pos(me)) if d < NEAR and (not far or d < far) then best, far = o, d end end
    local first = prisoner() or H.scene.on() and H.scene.on().man and H.scene.on().man.ped
    if best and (S.car(me) or panel or danger() or H.call() and H.call().state == "hands up" or first and S.there(first) and S.far(S.pos(first), S.pos(me)) < 2.2) then best = nil end
    if key and key.ped ~= best then hide() end
    if best and not key then
      local id = vh.prompt{text = "Tell them something", entity = best, radius = NEAR, on_use = function() ask(best) end}
      if id then key = {ped = best, prompt = id} end
    end
  end
  function M.tick(now)
    local me = S.me()
    if not me or vh.paused() then return end
    if not S.alive(me) or vh.mission() == true or not H.onDuty() and not H.call() and #mine == 0 then if #mine > 0 or key or panel or held then M.over("not now") end return end
    if not cfg.orders then if #mine > 0 or key or panel then M.over("switched off") end return end
    if held and not prisoner() then held = nil end
    local bad = danger()
    for i = #mine, 1, -1 do
      local m = mine[i]
      local state = m.who and arrest.state(m.who)
      if m.q and (m.q.over or mate() ~= m.q) then table.remove(mine, i)      -- the scene has let them go, or gave them to the hunt
      elseif not S.alive(m.ped) then let(m, "gone")
      elseif bad and not m.q then if not m.fights then m.fights = true n("TASK::TASK_ARREST_PED", m.ped, bad) end
      elseif m.order == "come" and S.car(me) and S.far(S.pos(m.ped), S.pos(me)) > 12 then let(m, "you drove off")
      elseif m.order == "guard" and (not state and not H.searching() or not S.alive(m.who)) then let(m, "nobody to watch any more")
      elseif not m.q and not prisoner() and not H.call() and now - m.since > 8000 then let(m, "it is over")
      elseif now - m.since > MOST then let(m, "long enough")
      else
        if m.fights then m.fights, m.taskAt = nil, nil end
        if (state == "near" or state == "here") and not m.aside then m.aside, m.taskAt = true, nil end
        if not m.taskAt or now - m.taskAt > (m.order == "come" and 2500 or 6000) then task(m, now, me) end
      end
    end
    local h = held
    if h and #h.cops > 0 and not bad then
      if S.far(S.pos(me), S.pos(h.who)) > WATCH and not M.guarded(h.who) and S.alive(h.cops[1]) and not S.car(h.cops[1]) then      -- you go: one of them sees to it by themselves
        local o = table.remove(h.cops, 1)
        mine[#mine + 1] = {ped = o, order = "guard", who = h.who, since = now}
        if not h.told then h.told = true say("your backup watches them") end
      elseif now - h.since > QUIET and #h.cops > 1 then
        local o = table.remove(h.cops)
        log("two are not needed any more")
        H.release(o)
      end
    end
    offer(me)
  end
  return M
end
