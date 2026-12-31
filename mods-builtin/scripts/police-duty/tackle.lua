-- Police duty: you bring down somebody who runs (in testing). Only on foot, only an unarmed one with half their life or more, you sprint close
-- behind them, and nothing dangerous lies where they slide to (fall.lua). A key offers it from three metres on; it works within two. Beside it
-- costs you eight seconds. They lie for five to seven seconds: nobody gives up and nobody gets away meanwhile. Once they stand: hands up when you
-- are beside them, else some of them run on. Whoever lies too long, or lost life by it, gets an ambulance, and nobody is healed in secret.
-- main.lua asks tick() before every other rule about somebody who runs; true: this look is over. In testing.
return function(vh, H, S)
  local M = {}
  local OFFER, REACH, BESIDE = 3.0, 2.0, 3.0      -- metres: the key is there; it works; near enough for hands up when they stand
  local PAUSE, RUNS, WAITS = 8000, 40, 4000       -- ms after one; percent who run on when you are not there; ms in which running up to them alone does not end it
  local LEFT = 60000                              -- ms: still lying, although an ambulance was asked
  local fall = load(vh.read_file("fall.lua"), "=fall")()(vh, S)
  M.fall = fall
  local ask, askAt, nextAt, missedAt, number = nil, nil, 0, -1e9, 0
  local function n(name, ...) return vh.native(name, ...) end
  local function yes(name, ...) return n(name, ...) == true end
  local function log(text, ...) vh.log("police-duty: tackle: " .. string.format(text, ...)) end
  -- The clips are 2.33 s and 2.07 s long (read); the fall takes over early in them. The folder is fetched as soon as the key is offered: nobody waits
  -- for it, and when it is not there in time they fall at once, as before.
  local TRIP, STUMBLE, FADE = "gameplay@behaviors@tripping@unarmed@run", 450, 0.25      -- FADE: a time in seconds (measured on 2026-12-30)
  local trips, fetched = nil, false               -- who stumbles just now; the folder was asked for
  local function fetch() if not fetched and vh.has("anim_play") then fetched = true n("STREAMING::REQUEST_ANIM_DICT", vh.joaat(TRIP)) end end
  local function letGo() if fetched then fetched = false n("STREAMING::REMOVE_ANIM_DICT", vh.joaat(TRIP)) end end
  local function stumble(s)                       -- -> whether they do
    if not fetched or n("STREAMING::HAS_ANIM_DICT_LOADED", vh.joaat(TRIP)) ~= true then return false end
    local ok, why = vh.anim_play(s, TRIP, math.random(2) == 1 and "fwd_001" or "fwd_004", -1, 0, FADE)
    if ok ~= true then log("no stumble: %s", tostring(why)) end
    return ok == true
  end
  local function unask() if ask then vh.note_close(ask) ask, askAt = nil, nil end end
  local function held(me) return yes("PED::GET_PED_IS_BEING_GRAPPLED", me) or yes("PLAYER::IS_PLAYER_BEING_ARRESTED", me, true) end      -- the game has hold of you: that goes first
  function M.over()                               -- the call ends, whatever the reason
    unask()
    trips = nil letGo()
    local c = H.call()
    if c and c.fall then S.claim(c.fall.ped, false) c.fall = nil end
  end
  -- Why not just now: nil, or the reason. The dear questions come last.
  function M.why(c, s, me, d)
    if H.cfg.tackle == false then return "off" end
    if c.kind.armed or c.dogHas or yes("WEAPON::IS_PED_ARMED", s, 7) then return "armed" end
    if d > OFFER or S.car(me) or S.car(s) then return "too far" end
    if not (yes("TASK::IS_PED_SPRINTING", me) or (n("ENTITY::GET_ENTITY_SPEED", me) or 0) > 5) then return "you do not sprint" end
    if (n("ENTITY::GET_ENTITY_SPEED", s) or 0) < 2.5 then return "they do not run" end
    local p, q, way = S.pos(me), S.pos(s), fall.ahead(s)
    if (p.x - q.x) * way.x + (p.y - q.y) * way.y > 0 then return "you are not behind them" end
    if vh.has("story_person") and vh.story_person(s) == true then return "not them" end
    if not fall.half(s) then return "hurt" end
    if held(me) then return "the game has hold of you" end
    return fall.why(s)
  end
  local function press(c, s)
    unask()
    local me, now = S.me(), vh.ticks()
    if H.call() ~= c or c.state ~= "running" or c.fall or now < nextAt or not me or not S.alive(me) or not S.alive(s) then return end
    nextAt = now + PAUSE
    local d = S.far(S.pos(me), S.pos(s))
    local why = M.why(c, s, me, d)
    if d > REACH or why then
      missedAt = now
      log("beside: %.1f m, %s", d, tostring(why or "too far"))
      return vh.notify("Police duty: missed. Stay on them")
    end
    -- First they stumble, for a moment, then they fall out of it. Nobody of this mod gives them another order meanwhile: c.fall is not set yet, but
    -- the place is taken, and every end of the call and every load lets go of it.
    local stumbled = false
    local function drop()
      if trips ~= s then return end
      trips = nil
      if H.call() ~= c or c.state ~= "running" or c.fall or not S.alive(s) or held(S.me()) then return end
      local x, no
      local bad = stumbled and fall.why(s)        -- they went on for a few metres: what lies ahead of them is looked at once more
      if bad then no = bad else x, no = fall.begin(s) end
      if not x then missedAt = vh.ticks() log("no fall: %s", no) return vh.notify("Police duty: missed. Stay on them") end
      c.fall = x
      S.claim(s, true)
      log("%.1f m behind, they go down", d)
      vh.notify("Police duty: they are down. Get to them before they are up")
    end
    trips = s
    stumbled = stumble(s)
    if stumbled then vh.after(STUMBLE, drop) else drop() end
  end
  function M.wants(now) return ask ~= nil and now - askAt < WAITS or now - missedAt < 2500 end      -- main.lua: within three metres on foot they give up by themselves. Not while you may bring them down
  local function ambulance(x, s)
    if x.asked then return end
    x.asked, number = true, number + 1
    local p = S.pos(s)
    log("hurt: %d life lost, %.1f s", x.life - fall.life(s), (vh.ticks() - x.at) / 1000)
    vh.emit("service_ask", {id = "police-duty:tackle:" .. number, from = "police-duty", kind = "ambulance", at = {x = p.x, y = p.y, z = p.z}, text = "Ambulance for the suspect"})
    vh.notify("Police duty: they are hurt. An ambulance is called")
  end
  function M.tick(c, s, me, d, now)
    local x = c.fall
    if not x then
      if trips then return true end                -- they stumble: no other rule looks at them for this half second
      if c.state ~= "running" or now < nextAt or M.why(c, s, me, d) then unask() return false end
      fetch()
      if not ask then ask, askAt = vh.prompt{text = "Bring them down", entity = s, radius = OFFER + 0.5, on_use = function() press(c, s) end}, now end
      return false
    end
    if held(me) then x.off = true end
    local is = fall.look(x, now)
    c.started = c.started + (now - (x.seen or x.at))      -- the clock of the call stands still
    x.seen = now
    if is == "hurt" then ambulance(x, s) return true end
    if is == "down" then
      if now - x.at < LEFT then return true end
      M.over()
      log("they do not get up")
      H.paid(c.kind.pay, "suspect arrested, hurt")
      return true
    end
    M.over()
    nextAt = math.max(nextAt, now + PAUSE)
    log("up again after %.1f s, %d life lost, you are %.1f m away", (now - x.at) / 1000, x.life - fall.life(s), d)
    if not x.off and (d <= BESIDE and not S.car(me) or math.random(100) > RUNS) then H.up(s, me, now, "hands up! Keep them covered and walk up to cuff them") return true end
    H.flee(s, me, "they are up and run again")
    return true
  end
  return M
end
