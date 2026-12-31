-- Police Supremacy, an officer has you and says what you do, one step after the other (in testing). One or two stars, an officer within twenty
-- metres sees you, you stand, and nobody shoots:
--   out of the car, slowly      while you sit in one
--   put the gun away            while you hold one
--   stand still, hands where I can see them      from here on it is "stand still to give up" of main.lua, as ever: the cheapest way out
--   on your knees               once you stand still (kneel.lua, a switch of its own): hands at your head, until you are cuffed. A step in any
--                               direction and you are up again at once; stand still once more and you go down once more
-- You do it yourself: your controls stay yours. Drive or run off, or do nothing until the time is up: once a warning, and a few seconds more. After
-- it they write down that you resisted, and it goes on as it was before. That is said once in a pursuit, and never without the warning.
-- The game's own officers are only looked at and never told anything; does the game arrest you itself, that goes first.
-- The end: G.over(why), the only way out. It takes the line away; there is nothing else.
return function(vh, H, S)                         -- H: cfg, log, officer, wanted, armed, busy, resisted, walks, scene, since (when this pursuit began)
  local G = {}
  local STEP, WARNED, STILL, CALM = 14000, 7000, 1500, 6000      -- ms for a step; after the warning; you stand so long first; without a shot
  local TEXT = {car = "Out of the car, slowly", gun = "Put the gun away", still = "Stand still, hands where I can see them"}
  local at                                        -- {since, step, stepAt, warned, from}
  local knees = load(vh.read_file("kneel.lua"), "=kneel")()(vh, {n = function(...) return vh.native(...) end, alive = S.alive, log = H.log})
  local quietAt, handed, watch = nil, nil, nil    -- you stand since; given up: when, and City services goes on with your knees; the quick look
  local stoodAt, shotAt, done = nil, -1e9, nil    -- done: the pursuit it was said in
  local function n(name, ...) return vh.native(name, ...) end
  local function log(text, ...) H.log("at gunpoint: " .. string.format(text, ...)) end
  function G.on() return at ~= nil end
  function G.kneels() return knees.down() end
  local function up(why)
    quietAt, handed = nil, nil
    if watch then vh.cancel(watch) watch = nil end
    knees.over(why)
  end
  local function look()                           -- ten times a second while you kneel: whoever wants to walk is free at once
    local now, me = vh.ticks(), S.me()
    if not knees.on() then return up("it is over") end
    if not me or not S.alive(me) or S.car(me) or vh.mission() == true or not H.cfg.kneel then return up("something else goes first") end
    if handed then
      if not H.scene() and now - handed > 400 then return up("no scene") end      -- "own_arrest_state" below: City services goes on with it
    elseif H.walks() then return up("you move") end
    knees.tick(now)
  end
  local function kneel(me, cop, now)              -- you stand still, and he wants you on the ground
    if not H.cfg.kneel or knees.on() then return end
    quietAt = quietAt or now
    if now - quietAt < 900 then return end
    knees.begin(me, cop)
    watch = watch or vh.every(100, look)
    if not at.told then at.told = true vh.notify("Police: on your knees, hands on your head") end
  end
  function G.over(why)
    if not handed then up(why) end
    if not at then return end
    at = nil
    vh.task_line("gunpoint")
    log("over: %s", why)
  end
  function G.gaveUp()
    if knees.on() then handed = vh.ticks() end
    G.over("you gave up")
  end
  local function what(me) return S.car(me) and "car" or H.armed() and "gun" or "still" end
  function G.tick(now)                            -- twice a second
    if not at and not H.since() then stoodAt = nil return end      -- nobody is after you: nothing to look at
    local me = S.me()
    local speed = me and n("ENTITY::GET_ENTITY_SPEED", S.car(me) or me) or 0
    if not at and speed > 0.6 then stoodAt = nil return end
    local level = H.wanted()
    if not H.cfg.gunpoint or not H.cfg.surrender or not me or not S.alive(me) or level < 1 or level > 2 or H.busy() or vh.paused() or n("PLAYER::IS_PLAYER_BEING_ARRESTED", me, true) == true then
      stoodAt = nil
      return G.over(level < 1 and "no stars any more" or "something else goes first")
    end
    if n("PED::IS_PED_SHOOTING", me) == true then shotAt = now end
    local cop = H.officer(me, at and 30 or 20)
    if cop and n("PED::IS_PED_SHOOTING", cop) == true then shotAt = now end
    if now - shotAt < CALM then stoodAt = nil return G.over("shots") end
    local step = what(me)
    if not at then
      if not cop or done == H.since() or step == "still" then stoodAt = nil return end      -- on foot with empty hands standing still is enough
      stoodAt = stoodAt or now
      if now - stoodAt < STILL then return end
      at = {since = now, step = step, stepAt = now, from = S.pos(me)}
      done = H.since()
      log("begins with: %s", step)
      vh.notify("Police: this is the police! Do what I say, and nobody gets hurt")
    end
    local a = at
    if not cop then
      a.blind = a.blind or now
      if now - a.blind > 5000 then return G.over("no officer near any more") end
    else a.blind = nil end
    if step ~= a.step then
      if a.step == "still" or a.step == "gun" and step == "car" then a.back = true end      -- the gun again, or back into the car
      a.step, a.stepAt, a.from = step, now, S.pos(me)
      if not a.back then a.warned = nil end
    end
    if step == "still" and (speed < 0.3 or knees.on()) and not a.back then      -- you do: main.lua counts from here
      a.stepAt, a.warned = now, nil
      if cop and not H.walks() then kneel(me, cop, now) else quietAt = nil end
    elseif not handed then up("you do something else") end
    local time = a.warned and WARNED or STEP
    local left = time - (now - (a.warned or a.stepAt))
    local off = step == "car" and speed > 3 or S.far(S.pos(me), a.from) > (step == "car" and 8 or 6) or a.back or left <= 0
    if off then
      a.back = nil
      if not a.warned then
        a.warned, a.from = now, S.pos(me)
        log("a warning: %s", step)
        vh.notify("Police: stop! That is my last warning")
      elseif now - a.warned > 2500 then            -- a moment to hear it
        G.over("you did not listen")
        vh.notify("Police: they are resisting!")
        return H.resisted()
      end
      left = WARNED
    end
    vh.task_line("gunpoint", {left = TEXT[step], mid = a.warned and "Last warning" or "An officer has you", right = math.ceil(math.max(0, left) / 1000) .. " s", progress = math.max(0, math.min(1, left / time)), warn = a.warned ~= nil})
  end
  vh.on("gave_up", function() G.gaveUp() end)
  vh.on("own_arrest_state", function(_, v)
    if not handed or type(v) ~= "table" then return end
    if v.state ~= "refused" then knees.leave() end      -- also when first aid comes before the arrest: then you lie, and that is not ended here
    up("no scene")
  end)
  vh.on("player_spawned", function() handed = nil G.over("a load") stoodAt, done = nil, nil end)
  vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then handed = nil G.over("in custody") end end)
  vh.on_stop(function() handed = nil G.over("the mod stops") end)
  return G
end
