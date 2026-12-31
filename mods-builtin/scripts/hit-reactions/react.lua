-- What runs with whom, step by step. Knows nothing of the game: G is what it may do there (main.lua), so a test can stand in for it.
-- Everything is counted in time, never in frames, and only one means works on a body at a time: a clip, or the body let go, never both.
--   G.there(p) G.dead(p) G.leave(p) (somebody else's now) G.limp(p) G.rising(p) G.standing(p) G.flying(p) G.stunned(p) G.still(p)
--   G.play(p, dictionary, clip, loop, ms) -> true, "wait" (not loaded yet) or false     G.stop(p, dictionary, clip)
--   G.loose(p, ms, most, kind)     G.lie(p, ms) getting up blocked for so long     G.rise(p) allowed again
--   G.pace(p, how fast, or nil for no limit)     G.take(p) -> was, G.give(p, was): ours, and the game's again
return function(M, G, cfg, rnd)
  local R = {running = {}, slow = {}, rest = {}, n = 0, done = 0, refused = 0}
  local LONGEST = 24000                       -- nobody is held longer than this, whatever happens
  local PATIENCE = 600                        -- for a clip that is not loaded
  local WOBBLE = 1200                         -- a common hit lets go of the body for a moment: a clip waits for the end of that
  local QUIET = 4000                          -- nothing light right after getting up, or they never come away

  local function time(ms) return ms * cfg().long / 100 end
  local function quiet(a)                     -- the clip that runs is ended
    if a.dict then G.stop(a.p, a.dict, a.clip) a.dict, a.clip = nil, nil end
  end
  local function over(a, key, touch)
    R.running[key] = nil R.n = R.n - 1
    if touch then
      quiet(a)
      if a.lying then G.rise(a.p) end
    end
    G.give(a.p, touch and a.was or nil)
  end
  local function finish(a, key, now)
    over(a, key, true)
    R.done = R.done + 1
    R.rest[key] = now + QUIET
    if a.r.slow then R.slow[key] = {p = a.p, pace = a.r.slow[1], till = now + time(a.r.slow[2]), again = 0} end
  end
  local function ahead(a, what) for i = a.i, #a.r.steps do if a.r.steps[i][what] then return i end end end

  local begin
  local function nextStep(a, key, now) a.i = a.i + 1 return begin(a, key, now) end
  local function clip(a, now, s)              -- true: it runs, or is waited for
    if G.limp(a.p) then a.want = a.want or true return now - a.at < WOBBLE end
    if type(a.want) ~= "table" then
      local dict, name = M.families[s.play or s.ground](a.h, rnd)
      if not dict then return false end
      a.want = {dict, name}
    end
    local ok = G.play(a.p, a.want[1], a.want[2], s.loop == true or s.air ~= nil, a.ms)
    if ok == "wait" then return now - a.at < PATIENCE + (a.wobbled or 0) end
    if ok then a.dict, a.clip, a.want, a.at = a.want[1], a.want[2], nil, now end
    return ok == true
  end
  function begin(a, key, now)
    local s = a.r.steps[a.i]
    if not s then return finish(a, key, now) end
    a.at, a.want, a.tries, a.fell, a.wobbled = now, nil, 0, nil, nil
    a.ms = time(s.ms or s.loose or s.rest or s.stun or s.air or 0)
    if s.ground and not cfg().ground then return nextStep(a, key, now) end
    quiet(a)
    if s.ground then                          -- out of the limp body into the clip: the clip takes over, so do not wait for them to stand
      a.onGround = true
      local dict, name = M.families[s.ground](a.h, rnd)
      a.want = dict and {dict, name} or nil
      if not dict then return nextStep(a, key, now) end
      local ok = G.play(a.p, dict, name, s.loop == true, a.ms)
      if ok == true then a.dict, a.clip, a.want = dict, name, nil elseif not ok then return nextStep(a, key, now) end
    elseif s.play then
      if not clip(a, now, s) and not s.air then return nextStep(a, key, now) end
    elseif s.loose then
      a.tries = 1
      G.loose(a.p, math.floor(a.ms), math.floor(time(s.most or s.loose)), s.kind)
    elseif s.up then
      a.lying = nil
      G.rise(a.p)
      if a.onGround then G.loose(a.p, 150, 300) end        -- out of the clip into the body, so that the game stands them up from there
    end
    if (s.loose or s.rest) and cfg().ground and ahead(a, "ground") then
      a.lying = true
      G.lie(a.p, math.floor(a.ms + 1500))
    end
  end

  local function step(a, key, now)
    local s, t = a.r.steps[a.i], now - a.at
    if s.air then
      if a.want then clip(a, now, s) end
      if not G.flying(a.p) or t >= a.ms then return nextStep(a, key, now) end
    elseif s.ground then
      if a.want then                          -- waits for its dictionary
        local ok = G.play(a.p, a.want[1], a.want[2], s.loop == true, a.ms)
        if ok == true then a.dict, a.clip, a.want, a.at = a.want[1], a.want[2], nil, now
        elseif not ok or t >= PATIENCE then return nextStep(a, key, now) end
      elseif t >= a.ms then return nextStep(a, key, now) end
    elseif s.play then
      if G.limp(a.p) then                     -- the game let go of the body: it is the stronger one
        local on = ahead(a, "loose")
        if on then a.i = on return begin(a, key, now) end
        if not a.want or t >= WOBBLE then return finish(a, key, now) end
        a.wobbled = t
      elseif a.want then
        if not clip(a, now, s) then return nextStep(a, key, now) end
      elseif t >= a.ms then return nextStep(a, key, now) end
    elseif s.loose then
      if not a.fell then
        if G.limp(a.p) then a.fell = now
        elseif t >= 250 * a.tries then        -- "yes" does not mean that they fall: look, and ask again, twice at most
          if a.tries >= 3 then R.refused = R.refused + 1 return finish(a, key, now) end      -- then they only go slowly
          a.tries = a.tries + 1
          G.loose(a.p, math.floor(a.ms), math.floor(time(s.most or s.loose)), "plain")
        end
      elseif now - a.fell >= a.ms then return nextStep(a, key, now) end
    elseif s.rest then
      if G.limp(a.p) then
        a.fell = now
        if t > 700 and G.still(a.p) or t >= a.ms then return nextStep(a, key, now) end
      elseif a.fell or t > 400 then return finish(a, key, now) end                           -- up already, or never thrown
    elseif s.stun then
      if not G.stunned(a.p) and t > 300 or t >= a.ms then return nextStep(a, key, now) end
    elseif s.up then
      if t > 400 and not G.limp(a.p) and not G.rising(a.p) and G.standing(a.p) or t >= 9000 then return nextStep(a, key, now) end
    end
  end

  -- Somebody is hit. -> the name of what begins, or nil and why not. forced: the test button, which asks for one by its name
  function R.hit(p, h, now, forced)
    local key = tostring(p)
    local name = forced or M.choose(h, cfg().mood)
    local r = name and M.reactions[name]
    if not r then return nil, "nothing for it" end
    local a = R.running[key]
    if a and a.r.rank >= r.rank and not forced then return nil, "something heavier runs" end
    if not forced then
      if not cfg().on(name) then return nil, "switched off" end
      if r.rank < 4 and (R.rest[key] or 0) > now then return nil, "just got up" end
      if r.rank < 6 and rnd() * 100 >= cfg().often then return nil, "not this time" end
    end
    if not a and R.n >= cfg().most then return nil, "enough at once" end
    if a then over(a, key, true) end                       -- the lighter one makes room
    if R.slow[key] then R.slow[key] = nil G.pace(p, nil) end
    a = {p = p, h = h, name = name, r = r, i = 1, from = now, was = G.take(p)}
    R.running[key] = a R.n = R.n + 1
    begin(a, key, now)
    return name
  end

  function R.look(now)
    local keys = {}
    for key in pairs(R.running) do keys[#keys + 1] = key end
    for _, key in ipairs(keys) do
      local a = R.running[key]
      if not G.there(a.p) or G.dead(a.p) then over(a, key, false)
      elseif G.leave(a.p) or now - a.from > math.max(LONGEST, time(LONGEST)) then over(a, key, true)
      else step(a, key, now) end
    end
    for key, s in pairs(R.slow) do
      if not G.there(s.p) or G.dead(s.p) then R.slow[key] = nil
      elseif now >= s.till or G.leave(s.p) then R.slow[key] = nil G.pace(s.p, nil)
      elseif now >= s.again then s.again = now + 500 G.pace(s.p, s.pace) end                 -- each new task of theirs takes the limit off
    end
    for key, till in pairs(R.rest) do if now >= till then R.rest[key] = nil end end
  end
  -- touch = false: after a load the numbers of people mean somebody else, or nobody
  function R.all_back(touch)
    for key, a in pairs(R.running) do over(a, key, touch and G.there(a.p) and not G.dead(a.p)) end
    for key, s in pairs(R.slow) do R.slow[key] = nil if touch and G.there(s.p) then G.pace(s.p, nil) end end
    R.rest = {}
  end
  return R
end
