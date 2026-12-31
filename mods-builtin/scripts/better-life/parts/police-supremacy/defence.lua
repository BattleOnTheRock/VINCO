-- Police Supremacy, who goes for you: an officer who sees it arrests them, also when they run by now. And fists in return are no deed,
-- as long as they began, you had not aimed at them, and they are still at it. What main.lua knows of each person near you (w) is used
-- here: ped, old (their mark on you is from before), began (they hit you or went for you before you touched them, and you gave them no
-- reason). Who began is asked five times a second for those close to you: between two looks a second apart lies a blow and its answer.
-- A blow in self-defence and stars: they go when they came with this fight and with nothing else (D.only). In testing, not seen in the
-- game yet; the case "you hit back beside an officer" in test.lua plays it by itself.
return function(vh, H)
  local n, D = H.n, {last = "nobody yet"}
  local FRESH = 90000                             -- ms after which nobody is arrested for it any more
  local LONG = -99999
  local fair, foul = LONG, LONG                   -- when you last hit back with your fists; when something else happened
  local from, last = nil, LONG                    -- the fight in which you hit back: when they began it, your last blow
  local started, robbed = LONG, LONG              -- when you began one yourself; when you last pulled somebody out of a car
  local cleared, told, mine = {}, false, nil      -- when stars went in this fight; was it said; your health a look ago
  local nextLook = 0
  local same = {at = -1}                          -- what is the same for everybody in one look is asked once, not once for each of them
  local function once(now)
    if same.at ~= now then same.at, same.armed, same.player = now, not H.unarmed(), nil end
    return same
  end

  local function yes(name, ...) return n(name, ...) == true end
  function D.armed()                              -- something in the hand, or a shot not long ago
    return not H.unarmed() or vh.ticks() - H.fired() < 10000
  end
  -- You gave them a reason: a gun pointed at them, a shot, a car taken, or you had begun with somebody beside them.
  local function provoked(w, now)
    return now - (w.aimedAt or LONG) < 60000 or now - (w.reply or LONG) < 30000 or now - H.fired() < 10000 or now - robbed < 30000 or now - started < 30000
  end
  -- For everybody but officers once a second, for those close to you five times.
  function D.look(w, now, me)
    local p = w.ped
    local fights = yes("PED::IS_PED_IN_COMBAT", p, me)
    if not w.began then
      local a = once(now)                         -- a look with bare hands is no threat: then nobody is asked whether you aim at them
      if a.armed then
        a.player = a.player or n("PLAYER::GET_PLAYER_INDEX")
        if yes("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", a.player, p) then w.aimedAt = now end
      end
      if w.was or w.told then return end
      if fights and provoked(w, now) then w.reply = now return end      -- they answer you, however long it takes
      if not (fights or not w.old and H.damaged(me, p)) or provoked(w, now) or H.damaged(p, me) then return end
      w.began, w.beganAt = true, now
    end
    if fights or not w.seenAt then w.seenAt = now end                    -- the last moment they were at it
    if not w.hit and H.damaged(me, p) and (not w.old or fights and w.mine and w.mine > (mine or 0)) then w.hit = true end      -- threatening alone is no reason for an arrest
    w.mine = math.max(w.mine or 0, mine or 0)
    if yes("PED::IS_PED_SHOOTING", p) then w.shot = true end
  end
  -- Only who was looked at a moment ago: in a mission, a scene or a dark screen main.lua does not, and nothing happens here.
  function D.due(now) return now >= nextLook end
  function D.quick(watched, now, me)
    if now < nextLook then return end
    nextLook = now + 200
    if not me then return end
    mine = n("ENTITY::GET_ENTITY_HEALTH", me) or 0
    if yes("PED::IS_PED_JACKING", me) then robbed = now end
    for _, w in pairs(watched) do if not w.cop and not w.hit and (w.near or 99) < 25 and now - (w.at or LONG) < 2500 and H.there(w.ped) then D.look(w, now, me) end end
  end
  local function blow(w, now)                     -- you hit somebody who began: which fight this belongs to
    local began = w.beganAt or now
    if not from or now - last > 30000 then from, cleared, told = began, {}, false else from = math.min(from, began) end
    last = now
  end
  function D.defended(w, now) if w.began and not w.over then blow(w, now) end end
  -- They are hurt, by you. true: that was your fists against somebody who began, no deed. A weapon, or a blow for somebody who was
  -- running away already or is in the hands of an officer, is one: the health tells what came since.
  function D.fists(w, now, me)
    if not H.cfg().fists or not w.began or H.dead(w.ped) then return false end
    local health = n("ENTITY::GET_ENTITY_HEALTH", w.ped) or 0
    local less, ran = w.health == nil or health < w.health, w.runs
    w.health, w.runs = health, yes("PED::IS_PED_FLEEING", w.ped)
    if less and w.fists and ((w.near or 0) > 8 or H.shotAt(w.ped)) and vh.ticks() - H.fired() > 3000 then less = false end      -- that was somebody else
    if less and H.helpless(w.ped) then foul, w.over = now, true return false end
    if less and (D.armed() or ran and not yes("PED::IS_PED_IN_COMBAT", w.ped, me)) then foul = now return false end      -- turned round and at it again: they are
    if less then
      if not w.fists then H.log("self-defence: fists against somebody who began, no deed") end
      w.fists, fair = true, now
      blow(w, now)
    end
    return w.fists == true
  end
  -- You sit in a car and they are marked by you. Hurt just now is a driving offence, and no star of it is forgiven; the punch from
  -- before you got in stays a punch.
  function D.car(w, now)
    local health = n("ENTITY::GET_ENTITY_HEALTH", w.ped) or 0
    if w.fists and health >= (w.health or 0) then return end
    w.was, foul = true, now
  end
  -- Somebody else ended their life: the officer who shot, or whoever stood beside you. The game names them (measured on 2026-12-25).
  function D.byOther(p, me)
    local by = n("PED::GET_PED_SOURCE_OF_DEATH", p)
    return by and by ~= 0 and by ~= me and by ~= p and H.there(by) and yes("ENTITY::IS_ENTITY_A_PED", by) or false
  end
  function D.foul(now, own) foul = now if not own then started = now end end
  function D.reset() fair, foul, last, started, robbed, from, cleared, told, mine, nextLook, same = LONG, LONG, LONG, LONG, LONG, nil, {}, false, nil, 0, {at = -1} end
  -- These stars came with the fight in which you hit back, and with nothing else. One from before it, one of this mod, one for another
  -- matter or for a car stays. Three are possible: with an officer in view the game makes three of one (measured on 2026-12-22).
  function D.only(now, level)
    local since = H.chase()
    return from ~= nil and level >= 1 and level <= 3 and (not since or since >= from - 1500) and H.ownStar() < from and robbed < from and not H.inCar() and not H.other()
  end
  -- They go. The game may give them again at once: four times in twenty seconds, then it is left alone. -> gone, is it news
  function D.clear(now)
    for i = #cleared, 1, -1 do if now - cleared[i] > 20000 then table.remove(cleared, i) end end
    if #cleared >= 4 then
      if not D.stuck then D.stuck = true H.log("self-defence: the game insists on the stars, left alone") end
      return false
    end
    cleared[#cleared + 1], D.stuck = now, nil
    local news = not told
    told = true
    if news then H.log(string.format("self-defence: the star goes, %.1f s after they began", (now - (from or now)) / 1000)) end
    return true, news
  end
  -- Stars, and nothing happened but your fists: they go. -> gone, is it news
  function D.star(now, level)
    if now - fair > 15000 or now - foul < 30000 or not D.only(now, level) then return false end
    return D.clear(now)
  end
  -- The one who went for you and whom an officer sees; the nearest free officer deals with them. A case that ended without them in cuffs
  -- is tried once more. -> ped, what, officer, w
  function D.attacker(watched, now)
    if not H.cfg().attackers then return end
    for _, w in pairs(watched) do
      if w.began and w.hit and not w.dealt and now - (w.seenAt or LONG) < FRESH and H.there(w.ped) and not H.dead(w.ped)
        and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", w.ped) and not H.busy(w.ped) then
        local cop = H.officer(w.ped)
        if cop then return w.ped, w.shot and "shots at you" or "an attack on you", cop, w end
      end
    end
  end
  function D.dealt(w)                             -- the case is open
    w.dealt, w.tries = true, (w.tries or 0) + 1
    D.last = w.shot and "somebody who shot at you" or "somebody who hit you"
  end
  function D.failed(w) if (w.tries or 0) < 2 then w.dealt = nil end end
  return D
end
