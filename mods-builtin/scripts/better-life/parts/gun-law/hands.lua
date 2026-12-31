-- What is in your hands: which gun, whether you may use it, who attacks you, and which guns you have got. Putting one away is the one call
-- the source has used in the game before (Prison, Bleeding out): WEAPON::SET_CURRENT_PED_WEAPON to empty hands. No gun is taken, no
-- ammunition is touched.
--   So that it does not flicker or fight the weapon wheel: a gun has to stay in the hand for two looks, then there is ONE call, and a second
--   one only after 0.7, 1.5 and 3 seconds. After four without an effect, or three that came back by themselves, it leaves you alone for 20
--   seconds. Never while you climb, fall, swim, reload or get into a car: the game puts it away there itself, or is busy.
--   Whether that is enough is question V2 of the plan. Each time is measured and written to the log ("measure: V2 ...").

return function(vh, S, H)
  local n, cfg = H.n, H.cfg
  local K = {foes = 0}
  local EMPTY = 0x5595784F
  local NONE = {[0] = true, [EMPTY] = true, [0xA2719263] = true, [vh.joaat("weapon_unarmed") & 0xFFFFFFFF] = true}
  local AGAIN = {700, 1500, 3000}
  local function key(ped) local k = vh.weapon(ped); return math.type(k) == "integer" and not NONE[k & 0xFFFFFFFF] and k & 0xFFFFFFFF or nil end
  local function yes(name, ped) return n(name, ped) == true end
  K.key = key

  -- ---------------------------------------------------------------- who attacks you
  -- Whoever the game says is in combat with you, the police as well: nobody is left without a gun in a fight. Asked only while it matters.
  local attackedAt, foesAt = -1e9, -1e9
  vh.on("fight", function(_, v)                    -- Firefights sees it, too, and knows who began
    if type(v) == "table" and (tonumber(v.n) or 0) > 0 then attackedAt = vh.ticks(); K.began = v.began; K.beganAt = vh.ticks() end
  end)
  function K.attacked(ped)
    local now = vh.ticks()
    if now - foesAt >= 500 then
      foesAt, K.foes = now, 0
      for _, p in ipairs(vh.nearby_people(60, 24)) do
        if n("PED::IS_PED_IN_COMBAT", p, ped) == true and S.alive(p) then K.foes, attackedAt = K.foes + 1, now end
      end
    end
    return now - attackedAt < 12000
  end

  -- ---------------------------------------------------------------- putting it away
  local st                                         -- {key, at, tries, next, where, defending, fired}
  local gone                                       -- {key, at, where, tries, ms, backs}: just put away; does it come back by itself
  local restTill, backs, saidAt = 0, 0, {}
  K.stats = {}                                     -- where -> {times, first, ms, back, failed}
  local function where(ped)
    if yes("PED::IS_PED_SWIMMING", ped) then return "in water", true end
    if yes("PED::IS_PED_GETTING_INTO_A_VEHICLE", ped) or yes("PED::IS_PED_CLIMBING", ped) or yes("PED::IS_PED_FALLING", ped) or yes("PED::IS_PED_RAGDOLL", ped) or yes("PED::IS_PED_JUMPING", ped)
      or yes("PED::IS_PED_RELOADING", ped) then return "busy", true end
    if S.car(ped) then return "in a car" end
    local cover = n("PED::IS_PED_AIMING_FROM_COVER", ped)      -- the game answers with a number here
    return cover ~= nil and cover ~= 0 and cover ~= false and "in cover" or "on foot"
  end
  local function count(at, what, ms)
    local s = K.stats[at] or {times = 0, first = 0, ms = 0, back = 0, failed = 0}
    K.stats[at] = s
    s[what] = s[what] + 1
    if ms then s.ms = math.max(s.ms, ms) end
  end
  function K.put(ped) n("WEAPON::SET_CURRENT_PED_WEAPON", ped, EMPTY, true, 0, false, false, 0) end
  local function measured(ped, k, now)
    if gone and k == gone.key and now - gone.at < 1500 then      -- nobody opens the wheel and picks one in that time: it came back by itself
      backs = backs + 1
      count(gone.where, "back")
      vh.log(string.format("measure: V2 putting a gun away, %s: it came back after %d ms: no", gone.where, now - gone.at))
      if backs >= 3 then restTill, backs = now + 20000, 0 end
      gone = nil
    elseif gone and now - gone.at >= 1500 then
      vh.log(string.format("measure: V2 putting a gun away, %s: gone after %d ms and %d calls, stayed away: %s", gone.where, gone.ms, gone.tries, gone.tries == 1 and "yes" or "open"))
      gone, backs = nil, 0
    end
  end
  -- Four times a second. Answers the gun in the hand (its key), whether it is locked, and whether you defend yourself with it.
  function K.tick(ped, now)
    local k = key(ped)
    measured(ped, k, now)
    if st and st.key ~= k then
      if st.tries > 0 and not k then
        gone = {key = st.key, at = now, where = st.where, tries = st.tries, ms = now - st.asked}
        count(st.where, "times", gone.ms)
        if st.tries == 1 then count(st.where, "first") end
      end
      if st.fired then H.defended(st.key, st.at) end
      st = nil
    end
    if not k then return nil end
    local why, minutes = H.blocked(k)
    if not why then st = nil return k, false end
    if not st then st = {key = k, at = now, tries = 0, next = now + 200} end
    if H.mode() == "locked" and K.attacked(ped) then
      if not st.defending then st.defending = true; vh.notify("You may defend yourself. Afterwards the gun goes away again") end
      if yes("PED::IS_PED_SHOOTING", ped) then st.fired = true end
      st.next = now + 300
      return k, true, true
    end
    if now < st.next or now < restTill then return k, true end
    local at, busy = where(ped)
    if busy then st.next = now + 300 return k, true end
    if st.tries >= 4 then
      count(at, "failed")
      vh.log(string.format("measure: V2 putting a gun away, %s: still in the hand after %d calls: no", at, st.tries))
      restTill, st.tries = now + 20000, 0
      return k, true
    end
    if st.tries == 0 then st.asked = now end
    K.put(ped)
    st.tries, st.where = st.tries + 1, at
    st.next = now + (AGAIN[st.tries] or 3000)
    if now - (saidAt[k] or -1e9) > 20000 then saidAt[k] = now; H.told(k, why, minutes) end
    return k, true
  end
  function K.reset() st, gone = nil, nil end
  function K.defending() return st and st.defending == true or false end

  -- ---------------------------------------------------------------- which guns are with you
  -- Every gun of guns.lua is asked for within two seconds, a quarter of them each half second. A gun is missing when two full rounds in
  -- a row did not find it. The first round after a load only looks: what is not there then was never lost.
  local at, round, misses = 0, 0, {}
  K.have = {}                                      -- key -> true
  K.quiet = true                                   -- the first full round is not over yet
  local cost, slow = 0, 0
  function K.recount() at, round, misses, K.have, K.quiet = 0, 0, {}, {}, true end
  function K.sweep(ped)
    local list, part = H.guns.list, math.ceil(#H.guns.list / 4)
    local t = vh.has("clock") and vh.clock() or 0
    for i = at + 1, math.min(#list, at + part) do
      local k = list[i][1]
      if n("WEAPON::HAS_PED_GOT_WEAPON", ped, k, 0, false) == true then
        misses[k] = nil
        if not K.have[k] then K.have[k] = true; H.found(H.guns.of(k), K.quiet) end
      else
        misses[k] = (misses[k] or 0) + 1
        if misses[k] == 2 then K.have[k] = nil; H.missing(H.guns.of(k), K.quiet or round < 3) end
      end
    end
    cost = cost + (vh.has("clock") and vh.clock() - t or 0)
    at = at + part
    if at >= #list then
      at, round = 0, round + 1
      slow = math.max(slow, cost)
      if round == 2 then K.quiet = false; vh.log(string.format("measure: V2 a new gun is seen within two seconds: %d guns in four looks, the slowest round cost %.2f ms: %s", #list, slow, slow < 4 and "yes" or "no")) end
      cost = 0
    end
  end
  function K.word()                                -- for the page
    local all, first, back, failed, ms = 0, 0, 0, 0, 0
    for _, s in pairs(K.stats) do all, first, back, failed, ms = all + s.times, first + s.first, back + s.back, failed + s.failed, math.max(ms, s.ms) end
    if all + failed == 0 then return "none yet" end
    return string.format("%d times, %d at the first call, %d came back, %d not possible, at most %d ms", all, first, back, failed, ms)
  end
  return K
end
