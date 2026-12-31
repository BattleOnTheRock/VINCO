-- Police duty, an arrest from a distance (in testing). After a chase their car stands. Instead of running to it you stay where you are and say
-- what they do, one step after the other. The same words are there for whoever has their hands up more than six metres away:
--   engine off      they cannot simply drive on
--   out             out of the car, hands up. Whoever wants to run, runs here and not later
--   turn round      their back to you: they do not see when you come
--   on the ground   nobody has seen in the game yet that somebody kneels when a mod asks for it. So it is looked at each time: they kneel, or they
--                   lie down, or they stay standing with their hands up. Whatever it was, the log says it, and the arrest never hangs on it
--   I come to you   your last word: nothing more to say
-- No step has to be. But whoever is walked up to thinks about it once more, and each step you left out makes it likelier that they run. How they
-- take a word: nature.lua, and no rules beside it. They obey after a short moment, never at once.
-- Who tells them what to do: while run is set and they sit in the car, main.lua's follow() asks us first (M.holds) and does not touch them. Once
-- they stand outside with their hands up it is main.lua's arrest as ever, and we only say how they stand. Walking up and cuffing always works.
-- Without a word from you within six seconds everything goes as before this file: they get out and run.
-- The end: M.over(why), the only way out: key, question and the brake of the car are given back.
return function(vh, H, S, U)
  local M = {}
  local n, cfg, N = H.n, H.cfg, H.nature
  local NEAR, FAR, WAIT, LONG = 6, 30, 6000, 45000      -- metres you must be away; metres they hear you; ms for the first word; ms until the next one
  local HANDS, SEEN = 14000, 6000                 -- ms: hands up is said again before the game ends it after 20 s; ms until we look whether they kneel
  local RISK = {gives = 4, afraid = 8, drunk = 10, hides = 20, runs = 35, knife = 30, shoots = 30}      -- of 100: how likely they run when you walk up
  local LESS = {engine = 0.9, turn = 0.6, ground = 0.3}
  local run                                       -- {call, who, car, since, wordAt, done = {}, nature, key, panel, doing = {id, at}, handsAt, out, thought, halted}
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: from a distance: " .. string.format(text, ...)) end
  local function some(list) return list[math.random(#list)] end

  local function quiet(r)
    if r.key then vh.note_close(r.key) r.key = nil end
    if r.panel then vh.note_close(r.panel) r.panel = nil end
  end
  local function free(r)
    if r.halted then r.halted = nil if S.there(r.car) then n("VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", r.car) end end
    if r.locked then r.locked = nil if S.there(r.car) then n("VEHICLE::SET_VEHICLE_ENGINE_ON", r.car, false, true, false) end end      -- still off, but it may be started again: it never did
  end
  function M.over(why)
    local r = run
    if not r then return end
    run = nil
    quiet(r)
    free(r)
    if r.words then log("over: %s", why) end
  end
  function M.on() return run ~= nil end
  function M.how(c) return run and run.call == c and run.words and run.out and "distance" or nil end      -- for the duty book, when they are in cuffs
  local function begin(c, who, car)
    if run and run.call == c then return run end
    M.over("the next one")
    run = {call = c, who = who, car = car, since = vh.ticks(), wordAt = vh.ticks(), done = {}, out = car == nil,
      nature = N.BASE[c.kind.nature] and c.kind.nature or c.kind.armed and "shoots" or some{"runs", "runs", "hides", "afraid", "gives"}}
    return run
  end
  local function hands(r, now, away)              -- hands up. away: they do not turn to you for it
    r.handsAt = now
    n("TASK::TASK_HANDS_UP", r.who, -1, not away and S.me() or nil, -1, 0)
  end
  function M.risk(nature, done)                   -- 0 to 35, for the test too
    local r = RISK[nature] or 20
    for id, by in pairs(LESS) do if done[id] then r = r * by end end
    return r
  end

  -- ---------------------------------------------------------------- your words
  local STEPS = {
    {id = "engine", text = "Engine off!", can = function(r) return not r.out end}, {id = "out", text = "Get out, hands up!", can = function(r) return not r.out end},
    {id = "turn", text = "Turn round!", can = function(r) return r.out and not r.done.ground end}, {id = "ground", text = "Down on the ground!", can = function(r) return r.out end},
    {id = "come", text = "Stay like that, I come to you", can = function(r) return r.out end},
  }
  local function aims(who) return n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), who) == true end
  local function runs(r, now, me, text)           -- they do not play along: from here it is the chase on foot as ever, or the car goes on
    local c, who, inside = r.call, r.who, not r.out
    M.over("they run")
    if inside then
      say(c.kind.armed and "they do not listen. Careful, they are armed" or text)
      n("TASK::TASK_LEAVE_ANY_VEHICLE", who, 0, 0) c.nextOut = now + 2500 c.orders = "off"
      return                                       -- main.lua sees them outside, and sends them running
    end
    c.state, c.turn, c.standsTill = "running", nil, nil
    H.flee(who, me, text)
  end
  local function order(r, id)
    local now, me = vh.ticks(), S.me()
    r.wordAt, r.words = now, (r.words or 0) + 1
    if id == "come" then r.quiet = true return end
    local o = {gun = aims(r.who), far = 3, round = (r.no or 0) + 1, rough = false, mate = #H.officers() > 0}
    local chance = r.out and 100 or N.chance(r.nature, "order", o) + (r.done.engine and 10 or 0) + (r.no and 15 or 0)      -- hands up already: they have made up their mind
    local yes = math.random(100) <= chance
    log("%s to somebody who %s, chance %d: %s", id, r.nature, chance, yes and "yes" or "no")
    if yes then r.doing = {id = id, at = now + math.random(500, 2000)} return end
    r.no = (r.no or 0) + 1
    if r.no >= 3 or id == "out" and (r.nature == "runs" or r.nature == "shoots") or r.no >= 2 and r.nature ~= "gives" and r.nature ~= "afraid" then return runs(r, now, me, "they do not listen, and they try to get away") end
    vh.notify(some{"Police duty: nothing moves in the car. Say it again", "Police duty: they shake their head. Say it again", "Police duty: they look at you and do nothing. Say it again"})
  end
  local function ask(r)
    if r.panel or r.doing then return end
    local options = {}
    for _, s in ipairs(STEPS) do if s.can(r) and not r.done[s.id] then options[#options + 1] = {id = s.id, text = s.text} end end
    r.panel = vh.talk{name = "From a distance", text = r.out and "They stand there with their hands up." or "Their car stands. They look at you in the mirror.", seconds = 20, options = options, on_answer = function(id)
      r.panel = nil
      if run ~= r or not id then return end
      order(r, id)
    end}
    if r.panel then r.wordAt = vh.ticks() end
  end
  local function key(r, d)
    local want = not r.panel and not r.doing and not r.quiet and d > NEAR and d < FAR
    if want and not r.key then r.key = vh.prompt{text = "Give them orders", entity = r.car or r.who, radius = FAR, on_use = function() if run == r then quiet(r) ask(r) end end}
    elseif not want and r.key then vh.note_close(r.key) r.key = nil end
  end

  -- ---------------------------------------------------------------- they do it
  local function doIt(r, now, me)
    local id = r.doing.id
    if now < r.doing.at then return end
    r.doing = nil
    r.wordAt = now
    if id == "engine" then
      r.done.engine, r.locked = true, true
      n("VEHICLE::SET_VEHICLE_ENGINE_ON", r.car, false, true, true)
      return say("the engine is off")
    elseif id == "out" then
      r.leaves = now
      return n("TASK::TASK_LEAVE_ANY_VEHICLE", r.who, 0, 0)
    elseif id == "turn" then
      r.done.turn = true
      local a, b = S.pos(r.who), S.pos(me)
      n("TASK::TASK_ACHIEVE_HEADING", r.who, math.atan(-(a.x - b.x), a.y - b.y), 1500)      -- away from you
      r.upAt = now + 1600
    elseif id == "ground" then
      r.done.ground = true
      n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", r.who, vh.joaat("kneel_inspect_ground"), 0, true, 0, -1.0, false)      -- TASK_COWER does nothing (2026-12-30)
      r.look = {at = now + SEEN, how = "kneel"}
    end
  end
  local function low(ped)                         -- the bones say it: head less than 1.25 m over the feet
    local z = {}
    for i, b in ipairs({"skel_head", "skel_l_foot", "skel_r_foot"}) do
      local p = n("PED::GET_PED_BONE_COORDS", ped, vh.joaat(b), {x = 0.0, y = 0.0, z = 0.0})
      if type(p) ~= "table" then return false end
      z[i] = p.z
    end
    local up = z[1] - math.min(z[2], z[3])
    return up > 0.02 and up < 1.25
  end
  local function lies(r, now)                     -- do they kneel, lie, or neither
    local l = r.look
    local ok = l.how == "kneel" and low(r.who)
    if now < l.at and not ok then return end
    if l.how == "kneel" then
      if not ok then
        r.look = {at = now + 3000, how = "lie"}
        n("TASK::CLEAR_PED_TASKS", r.who, true, false)
        return n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", r.who, vh.joaat("lying_ground_onback"), 0, true, 0, -1.0, false)
      end
    else ok = S.runs(r.who, "lie") end
    r.look = nil
    log("on the ground: %s", ok and (l.how == "kneel" and "they kneel" or "they lie down") or "neither works here, they stand with their hands up")
    if ok then r.down = l.how return say(l.how == "kneel" and "they kneel" or "they lie down") end
    n("TASK::CLEAR_PED_TASKS", r.who, true, false)
    hands(r, now, r.done.turn)
    say("they stay where they are, hands up")
  end

  -- ---------------------------------------------------------------- what main.lua asks, four times a second
  function M.holds(c, s, me, d, now)              -- they sit in a car that stands. true: main.lua leaves them alone this time
    if not cfg.order or c.orders == "off" then return false end
    if run and run.call ~= c then M.over("another call") end
    local r = run
    if not r then
      if (c.stuck or 0) < 8 or d > FAR or d < NEAR then return false end
      r = begin(c, s, c.car)
      r.halted = true
      n("VEHICLE::BRING_VEHICLE_TO_HALT", c.car, 3.0, 60, false, false)
    end
    if (n("ENTITY::GET_ENTITY_SPEED", c.car) or 0) > 4 then M.over("the car moves on") return false end
    if d > FAR + 10 then c.orders = "off" M.over("you are too far away") return false end
    if r.doing then doIt(r, now, me) return run == r end
    if r.leaves then                              -- on the way out: once more after three seconds, then as ever
      if now - r.leaves > 7000 then c.orders = "off" M.over("the door is stuck") return false end
      if now - r.leaves > 3000 and not r.twice then r.twice = true n("TASK::TASK_LEAVE_ANY_VEHICLE", s, 0, 0) end
      return true
    end
    if now - r.wordAt > (r.words and LONG or r.panel and 21000 or WAIT) then c.orders = "off" M.over("nobody says anything") return false end
    if d <= NEAR and not r.words then c.orders = "off" M.over("you are at the car") return false end
    key(r, d)
    return true
  end
  function M.out(c, s, me, now)                   -- they are out of the car. true: because you said so, hands up
    local r = run
    if not r or r.call ~= c then return false end
    quiet(r)
    free(r)
    if not r.leaves then M.over("out without a word") return false end
    r.out, r.car, r.leaves, r.wordAt = true, nil, nil, now
    H.up(s, me, now, "they are out, hands up. Tell them more, or walk up to cuff them")
    r.handsAt = now
    return true
  end
  function M.tick(c, s, me, d, now)               -- they have their hands up. true: they run after all
    if not cfg.order then M.over("switched off") return false end
    if run and run.call ~= c then M.over("another call") end
    local r = run
    if not r then
      if d <= NEAR + 2 or d > FAR or #H.officers() > 0 or c.kind.quick then return false end
      r = begin(c, s)
      r.handsAt = now
    end
    if r.doing then doIt(r, now, me) end
    if r.upAt and now >= r.upAt then r.upAt = nil hands(r, now, true) end
    if r.look then lies(r, now) end
    if d < NEAR then
      if not r.thought and r.words then           -- you come: once they think about it
        r.thought = true
        local risk = M.risk(r.nature, r.done)
        if math.random(1, 1000) / 10 <= risk then runs(r, now, me, "they saw their chance, and they run") return true end
        log("they stay, risk %d of 100", math.floor(risk))
      end
      if (r.down or r.look) and d < 3.5 then      -- up again for the handcuffs: nobody has tried them on somebody who lies there
        r.down, r.look = nil, nil
        n("TASK::CLEAR_PED_TASKS", s, true, false)
        hands(r, now, true)
        c.covered = now
      end
    elseif not r.down and not r.look and not r.upAt and now - (r.handsAt or 0) > HANDS then hands(r, now, r.done.turn) end
    key(r, d)
    return false
  end
  function M.look()                               -- once a second: nothing of us stays when the call is over
    if run and H.call() ~= run.call then M.over("the call is over") end
  end
  return M
end
