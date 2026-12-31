-- Police Supremacy: an officer brings you down (in testing, OFF at first: how it lives with the hold the game itself has on you nobody has seen).
-- One or two stars, on foot, no gun in your hand, you run, and an officer of the street is less than two metres behind you. Once in a pursuit, and
-- never without a word before: from eight metres on you hear that somebody is right behind you, and a second and a half is yours to turn away.
-- You lie for about five seconds. Nothing of ours hurts you meanwhile, you do not fall a second time, and lying there is no giving up. Then you
-- choose: run on, or stand still, and that is giving up as ever (main.lua). The officers of the game are only looked at, never told anything.
-- Does the game take hold of you itself, this here is over at once.
return function(vh, H, S)                         -- H: cfg, log, wanted, armed, since (when this pursuit began), nearest(ped, metres), busy
  local M = {}
  local WARN, REACH, WORD, RUNS, LONG = 8.0, 2.0, 1500, 3.0, 20000      -- metres; metres; ms after the word; m/s; ms: whatever happens, it is over then
  local fall = load(vh.read_file("fall.lua"), "=fall")()(vh, S)
  M.fall = fall
  local x, told, toldAt, done, upAt, noAt = nil, nil, 0, nil, -1e9, nil      -- the fall; the pursuit you were warned in; the one it happened in; since when you stand again
  local function n(name, ...) return vh.native(name, ...) end
  local function log(text, ...) H.log("brought down: " .. string.format(text, ...)) end
  local function held(me) return n("PED::GET_PED_IS_BEING_GRAPPLED", me) == true or n("PLAYER::IS_PLAYER_BEING_ARRESTED", me, true) == true end
  function M.down(now) return x ~= nil or now - upAt < 1500 end      -- lying there, and the first moment after it, is no giving up
  function M.over(why)
    if not x then return end
    x = nil
    log("over: %s", why)
  end
  function M.tick(now)                            -- four times a second
    if not x and (H.cfg.tackled ~= true or not H.since()) then return end
    local me = S.me()
    if not me or not S.alive(me) or vh.mission() == true then return M.over("something else goes first") end
    if x then
      if held(me) then return M.over("the game has hold of you") end
      local is = fall.look(x, now)
      if is == "hurt" then return log("%d life lost, %.1f s", x.life - fall.life(me), (now - x.at) / 1000) end
      if is == "down" and now - x.at < LONG then return end
      upAt = now
      log("you stand after %.1f s, %d life lost", (now - x.at) / 1000, x.life - fall.life(me))
      M.over(is == "up" and "you are up" or "the time is over")
      if H.wanted() > 0 then vh.notify("Police: run, or stand still and give up") end
      return
    end
    local since, level = H.since(), H.wanted()
    if done == since or level < 1 or level > 2 or H.busy() or vh.paused() or S.car(me) or H.armed() or (n("ENTITY::GET_ENTITY_SPEED", me) or 0) < RUNS or n("PED::IS_PED_ON_FOOT", me) ~= true then return end
    local cop = H.nearest(me, WARN)
    if not cop or not S.alive(cop) then return end
    local d = S.far(S.pos(cop), S.pos(me))
    if told ~= since then
      told, toldAt = since, now
      return vh.notify("Police: an officer is right behind you and wants to bring you down")
    end
    if d >= REACH or now - toldAt < WORD or held(me) then return end
    local why = fall.why(me)
    if why then                                   -- a drop, water, a car: nobody does it there
      if noAt ~= since then noAt = since log("not here: %s", why) end
      return
    end
    done = since
    local f, no = fall.begin(me)
    if not f then return log("the game refused it: %s", no) end
    x = f
    log("an officer %.1f m behind you, %d star(s)", d, level)
    vh.notify("Police: they have you on the ground")
  end
  vh.on("player_spawned", function() x, told, done, upAt = nil, nil, nil, -1e9 end)
  vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then M.over("in custody") end end)
  vh.on("player_died", function() M.over("you died") end)
  return M
end
