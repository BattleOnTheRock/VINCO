-- You go to your knees (in testing). Shared: the same file lies in Police Supremacy and City services (tests/stage_copies_test.py).
-- vh.anim_play does not touch your own figure, so it is done with what the game itself gives a person to do, one way after the other:
--   kneel    the scenario kneel_inspect_ground: on one knee, without raised hands. Seen on 2026-12-30: down after 4 s, head 0.76 m over the feet
--   (TASK_COWER does nothing, neither to you nor to anybody else: both stood on as they were, 2026-12-30)
--   hands    the hands up, standing, as it was before: this one always works
-- Whether a way worked is measured and never believed: on you the game says "scenario runs" while you still stand (2026-12). Head over feet:
-- about 1.5 m standing, about one metre and less on the knees. A way that did not come twice is not tried again until the menu restarts.
--   K.begin(ped, to)   goes on when you kneel already, whoever began it; to: the officer you raise the hands to
--   K.tick(now)        a few times a second
--   K.over(why)        up again, at once; K.leave(): somebody else goes on with it, nothing is taken from you
--   K.way(), K.down()  which way runs; are you really down
return function(vh, H)                            -- H: n, alive, log
  local n, K = H.n, {}
  local HEAD, LEFT, RIGHT, ZERO = vh.joaat("skel_head"), vh.joaat("skel_l_foot"), vh.joaat("skel_r_foot"), {x = 0.0, y = 0.0, z = 0.0}
  local LOW, LIES = 1.25, 0.35                    -- metres head over feet: under the first you kneel, under the second you lie
  local AGAIN = 14000                             -- the game ends raised hands after some twenty seconds
  local WAYS = {
    {id = "kneel", wait = 6000, start = function(p) n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", p, vh.joaat("kneel_inspect_ground"), 0, true, 0, -1.0, false) end},
    {id = "hands", start = function(p, to) n("TASK::TASK_HANDS_UP", p, 30000, to, -1, 0) end},
  }
  local failed = {}                               -- way -> how often it did not come
  local at                                        -- {ped, to, i, since, seen, lost}
  local function log(text, ...) H.log("your knees: " .. string.format(text, ...)) end
  function K.height(ped)                          -- metres from the feet to the head; nil: not to be read
    local h, l, r = n("PED::GET_PED_BONE_COORDS", ped, HEAD, ZERO), n("PED::GET_PED_BONE_COORDS", ped, LEFT, ZERO), n("PED::GET_PED_BONE_COORDS", ped, RIGHT, ZERO)
    if type(h) ~= "table" or type(l) ~= "table" or type(r) ~= "table" then return nil end
    local up = h.z - math.min(l.z, r.z)
    if up < -1 or up < 0.02 and up > -0.02 or up > 3 then return nil end
    return up
  end
  local function low(ped) local up = K.height(ped) return up ~= nil and up < LOW and up > LIES, up end
  local function start(i, now)
    while WAYS[i].wait and (failed[WAYS[i].id] or 0) >= 2 do i = i + 1 end
    if at.i then n("TASK::CLEAR_PED_TASKS", at.ped, true, false) end
    at.i, at.since, at.seen, at.lost = i, now, nil, nil
    WAYS[i].start(at.ped, at.to)
  end
  function K.on() return at ~= nil end
  function K.way() return at and WAYS[at.i].id or nil end
  function K.down() return at ~= nil and at.seen ~= nil and WAYS[at.i].wait ~= nil end
  function K.begin(ped, to)
    if at and at.ped == ped then at.to = to or at.to return end
    at = {ped = ped, to = to}
    local now = vh.ticks()
    if (low(ped)) then                            -- begun by the other part a moment ago: nothing is asked for a second time
      at.i, at.since, at.seen = 1, now, now
      return log("you kneel already")
    end
    start(1, now)
  end
  function K.tick(now)
    if not at then return end
    if not H.alive(at.ped) then at = nil return end
    local w = WAYS[at.i]
    if not w.wait then
      if now - at.since > AGAIN then at.since = now w.start(at.ped, at.to) end
      return
    end
    local good, up = low(at.ped)
    if good then
      if not at.seen then
        at.seen = now
        log("%s: you are down after %.1f s, head %.2f m over the feet", w.id, (now - at.since) / 1000, up)
      end
      at.lost = nil
    elseif at.seen then                           -- up again by itself: once more from the start, a moment later
      at.lost = at.lost or now
      if now - at.lost < 1500 then return end
      failed[w.id] = at.lost - at.seen > 8000 and 0 or (failed[w.id] or 0) + 1      -- one that held for a while is a good one
      log("%s did not last (%.1f s)", w.id, (at.lost - at.seen) / 1000)
      start(at.i, now)
    elseif now - at.since > w.wait then
      failed[w.id] = (failed[w.id] or 0) + 1
      log("%s did not come: head %s over the feet", w.id, up and string.format("%.2f m", up) or "not to be read")
      start(at.i + 1, now)
    end
  end
  function K.leave() at = nil end
  function K.over(why)
    local a = at
    if not a then return end
    at = nil
    if H.alive(a.ped) and n("PED::IS_PED_RAGDOLL", a.ped) ~= true then n("TASK::CLEAR_PED_TASKS", a.ped, true, false) end
    log("up again: %s", why)
  end
  return K
end
