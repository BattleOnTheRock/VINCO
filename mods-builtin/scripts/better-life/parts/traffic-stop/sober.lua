-- A sobriety test at the roadside: walk a line, stand on one leg, blow into the device. The same file lies in every mod that uses it
-- (tests/stage_copies_test.py). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing: seen by nobody yet.
--   local Z = load(vh.read_file("sober.lua"), "=sober")()(vh, S, function(text) ... end)
--   Z.play(ped, part, officer, done)    part: "walk", "leg" or "blow". The game has a scene of two for each of them; ped plays the half of the officer
--                                       or of the other one. done(true, how, ms) when it was seen to play, for so long; how: "played" to its end, or
--                                       "cut off". done(false) when not. Always called once, later. A scene takes up to half a minute (Z.TAKES)
--   Z.stop(ped)                         breaks it off; done is not called any more
--   Z.signs(part, drunk, dice)          how many mistakes they make, 0 to 5. drunk 0 to 1, dice(n): 1 to n
--   Z.breath(drunk)                     "nothing", "little", "much" or "far"
--   Z.result(t)                         t = {walk =, leg =, blow =} as far as it was done: "failed", "passed" or "unclear"
-- The scenes were read in the files of the game and never tried: does one not load or not play, that is written into the log once and
-- the test goes on in words. You yourself cannot be given a movement (vh.anim_play says no): you walk with your own feet.
return function(vh, S, log)
  local Z = {}
  local ROOT = "scripted@non_interactive_events@vehicle@police_pulled_over@sobriety_test@"
  local FOLDER = {walk = "walk_and_turn", leg = "one_leg_stand", blow = "breathalyzer_sober_g"}
  local HALF = {officer = "action_ped_00", other = "action_ped_01"}      -- which of the two is the officer the files do not say
  Z.TAKES = {walk = 28330, leg = 23330, blow = 18670}      -- ms, as the files say. Until 2026-12-30 each was broken off after 16 s, and the log said "played"
  local LOAD, BEGIN, LONG = 4000, 700, 32000      -- ms: until it has to be there; until it has to be seen; the longest, over all of TAKES
  Z.MOST = LOAD + LONG                            -- whoever waits for done waits at least so long
  local runs, bad = {}, {}                        -- who plays -> the run; scenes that failed since the start
  local function n(name, ...) return vh.native(name, ...) end
  function Z.folder(part) return ROOT .. FOLDER[part] end
  function Z.bad(part) return bad[part] end
  function Z.stop(ped)
    local r = runs[tostring(ped)]
    if not r then return end
    runs[tostring(ped)] = nil
    if r.plays and S.alive(ped) then n("TASK::CLEAR_PED_TASKS", ped, false, false) end
  end
  function Z.play(ped, part, officer, done)
    Z.stop(ped)
    local key, r = tostring(ped), {}
    local folder, clip = Z.folder(part), officer and HALF.officer or HALF.other
    local dict, name = vh.joaat(folder), vh.joaat(clip)
    local began = vh.ticks()
    runs[key] = r
    local function over(ok, why)                  -- ok: why is "played" or "cut off"
      if runs[key] ~= r then return end
      runs[key] = nil
      if not ok then bad[part] = why end
      local ms = vh.ticks() - (r.plays or began)
      log(string.format("sobriety scene %s, %s: %s, %.1f s", FOLDER[part], clip, why, ms / 1000))
      done(ok, why, ms)
    end
    if bad[part] or not vh.has("anim_play") then return vh.after(0, function() if runs[key] == r then runs[key] = nil done(false) end end) end
    local function watch()
      if runs[key] ~= r then return end
      if not S.alive(ped) then return over(false, "they are gone") end
      local on = n("ENTITY::IS_ENTITY_PLAYING_ANIM", ped, dict, name, 3) == true
      local t = vh.ticks() - r.plays
      if on then r.seen = true end
      if r.seen and not on then return over(true, "played") end
      if not r.seen and t > BEGIN then return over(false, "it does not play") end
      if t > LONG then
        n("TASK::CLEAR_PED_TASKS", ped, false, false)
        return over(true, "cut off")
      end
      vh.after(200, watch)
    end
    n("STREAMING::REQUEST_ANIM_DICT", dict)
    local function look()
      if runs[key] ~= r or not S.alive(ped) then n("STREAMING::REMOVE_ANIM_DICT", dict) return over(false, "they are gone") end
      if n("STREAMING::HAS_ANIM_DICT_LOADED", dict) ~= true then
        if vh.ticks() - began < LOAD then return vh.after(200, look) end
        n("STREAMING::REMOVE_ANIM_DICT", dict)
        return over(false, "not loaded")
      end
      local ok, why = vh.anim_play(ped, folder, clip, -1, 0, 0.25)      -- the fade is a time in seconds: with the usual 8 all three ended 7.8 s early (2026-12-30)
      n("STREAMING::REMOVE_ANIM_DICT", dict)      -- whoever plays it holds it
      if ok ~= true then return over(false, "refused, " .. tostring(why)) end
      r.plays = vh.ticks()
      vh.after(200, watch)
    end
    vh.after(0, look)
  end

  -- ---------------------------------------------------------------- what it says
  function Z.signs(part, drunk, dice)
    if part == "blow" then return 0 end
    if drunk < 0.1 then return dice(100) <= 20 and 1 or 0 end      -- a sober one stumbles, too
    if drunk < 0.2 then return dice(3) - 1 end
    return math.min(5, (drunk >= 0.5 and 2 or 1) + dice(2) + (part == "leg" and drunk >= 0.4 and 1 or 0))
  end
  function Z.breath(drunk) return drunk >= 0.6 and "far" or drunk >= 0.2 and "much" or drunk >= 0.05 and "little" or "nothing" end
  function Z.result(t)                            -- the device has the last word; without it both walks together have to be bad
    if t.blow then return (t.blow == "much" or t.blow == "far" or t.blow == "refused") and "failed" or "passed" end
    local sum, parts = (t.walk or 0) + (t.leg or 0), (t.walk and 1 or 0) + (t.leg and 1 or 0)
    if parts == 0 then return "unclear" end
    if sum >= 4 and parts == 2 then return "failed" end
    if sum == 0 and parts == 2 then return "passed" end
    return "unclear"
  end
  return Z
end
