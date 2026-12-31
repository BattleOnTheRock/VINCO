-- Panic is catching. Part of Street life (main.lua loads it). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing.
-- Somebody runs away from danger, and a few who stand near them run as well: likelier the closer they are, half as likely at each next step, at most
-- two steps on, and everybody is asked once. So it dies out by itself. Two orders in 0.7 s at most, a handful for one scare.
--   who runs already   is asked of the game (PED::IS_PED_FLEEING) and left alone: the game sent them
--   danger             somebody has to be there to run from: you with a gun up, somebody who shoots or fights, or you right beside them. A jogger
--                      who only runs scares nobody
--   never              police, medics, firefighters, guards, soldiers, gangs, people of the story or of a mission, people another mod has just now (H.passer, S.taken)
-- Off in missions. TASK_FLEE_PED with 0, 0 is seen in the game with other mods; that panic spreads has not been seen yet.
return function(H)
  local vh, S, n = H.vh, H.S, H.n
  local P = {count = 0}
  local EVERY, REACH, STEPS, REST, MOST = 700, 16, 2, 12000, 6
  local HELP = {"_emt", "medicalstaff", "firefighter", "guard", "security", "bouncer", "ranger", "swat", "agents", "cops", "police"}      -- in VINCO_ModelNames.tsv
  local known, runs, wave = {}, {}, {n = 0, at = -1e9}      -- who was asked or runs: key -> when; ours: key -> {ped, till, step, from}

  local function helper(p)
    local name = string.lower(vh.model_name(vh.model_key(p) or 0) or "")
    for _, w in ipairs(HELP) do if name:find(w, 1, true) then return true end end
    return false
  end
  P.helper = helper
  local function flees(p) return n("PED::IS_PED_FLEEING", p) == true end
  local function fits(p) return H.passer(p) and not helper(p) and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) ~= true end
  P.fits = fits
  local function harms(p) return n("PED::IS_PED_SHOOTING", p) == true or n("PED::IS_PED_IN_MELEE_COMBAT", p) == true end
  function P.danger(runner, list)                 -- whom they run from, or nil
    local me, at = S.me(), S.pos(runner)
    local d = S.far(S.pos(me), at)
    if d < 50 and (harms(me) or n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) == true) then return me end
    for _, p in ipairs(list) do if p ~= runner and S.far(S.pos(p), at) < 40 and harms(p) then return p end end
    if d < 15 then return me end
  end
  function P.letGo(key)
    local r = runs[key]
    runs[key] = nil
    if r then H.release(r.ped) end
  end
  local function spread(runner, step, from, list, now)
    if step >= STEPS then return end
    local at = S.pos(runner)
    for _, p in ipairs(list) do
      local key = tostring(p)
      if wave.now >= 2 or wave.n >= MOST then return end
      if not known[key] and p ~= from and fits(p) then
        local d = S.far(S.pos(p), at)
        if d <= REACH and not flees(p) then
          known[key] = now
          if math.random() < 0.8 * (1 - d / REACH) * 0.5 ^ step * H.cfg().panic_how / 100 then
            wave.now, wave.n, P.count = wave.now + 1, wave.n + 1, P.count + 1
            runs[key] = {ped = p, till = now + REST, step = step + 1, from = from, at = now}
            S.claim(p)
            n("TASK::TASK_FLEE_PED", p, from, 0, 0)      -- the menu keeps them running
          end
        end
      end
    end
  end
  function P.tick(now)
    if not H.cfg().panic then if next(runs) then P.stop() end return end
    for key, r in pairs(runs) do if now >= r.till or not S.alive(r.ped) then P.letGo(key) end end
    local me = S.me()
    if not me or not S.alive(me) or vh.paused() or H.story() then return end
    if H.lying and H.lying() then if next(runs) then P.stop() end return end      -- you lie there: people come to help, nobody runs from you
    for key, at in pairs(known) do if now - at > 120000 then known[key] = nil end end
    if now - wave.at > 20000 then wave.n = 0 end
    wave.now = 0
    local list = vh.nearby_people(55, 24)
    local due = {}                                 -- the ones before them, a moment later
    for _, r in pairs(runs) do if not r.told and now - r.at >= EVERY then due[#due + 1] = r end end
    for _, r in ipairs(due) do r.told = true if S.alive(r.ped) and S.there(r.from) then spread(r.ped, r.step, r.from, list, now) end end
    for _, p in ipairs(list) do
      local key = tostring(p)
      if not known[key] and not S.taken(p) and not H.mine(p) and flees(p) then      -- a new one; whoever a mod sends running, this one too, belongs to its scene
        known[key] = now
        local from = fits(p) and P.danger(p, list)
        if from then
          if wave.n == 0 then wave.at = now end
          local before = P.count
          spread(p, 0, from, list, now)
          if P.count > before then vh.log(string.format("street-life: panic, %d run along with somebody", P.count - before)) end
        end
      end
    end
  end
  function P.running() local c = 0 for _ in pairs(runs) do c = c + 1 end return c end
  function P.runs(p) return runs[tostring(p)] ~= nil end
  function P.stop() local keys = {} for key in pairs(runs) do keys[#keys + 1] = key end for _, key in ipairs(keys) do P.letGo(key) end end
  function P.forget() known, runs, wave = {}, {}, {n = 0, at = -1e9} end      -- after a load the numbers are somebody else's
  vh.every(EVERY, function() P.tick(vh.ticks()) end)
  return P
end
