-- Outdoors, without a shot: tracks, the wind, counting, pictures and hurt animals. Works with hunting switched off, too.
--   tracks    lead to an animal that is really there (vh.nearby_people); is there none, the tracks are old and it says so
--   stalking  slowly and against the wind until you are 25 m from it. The game tells how strong the wind is (GET_WIND_SPEED), not from where:
--             the direction is ours, a new one every three hours. The animal itself does what the game wants; "noticed" is only our reckoning
--   the wildlife office   one order a day: count animals, a good picture (Photo mode) or a trail to its end. Paid into the wallet
--   hurt ones  one tap on the phone. The game says how much life an animal has

return function(vh, H)
  local S, n, A, T = H.S, H.n, H.A, {}
  local NAMES = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"}
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function kind(e) return not n("PED::IS_PED_HUMAN", e) and S.alive(e) and A.of(vh.model_name(vh.model_key(e) or 0)) or nil end
  local function compass(dx, dy) return math.floor((math.deg(math.atan(dx, dy)) % 360) / 45 + 0.5) % 8 + 1 end      -- north is +y
  T.compass = function(dx, dy) return NAMES[compass(dx, dy)] end
  function T.wind()                              -- from where, as a number of NAMES, and how strong the game says it is
    return (S.day() * 5 + S.hour() // 3 * 3) % 8 + 1, tonumber(n("MISC::GET_WIND_SPEED")) or 0
  end
  function T.windText() return "from the " .. NAMES[(T.wind())] end
  local function blowsTo(from, to)               -- 1: the wind carries your smell straight to it; -1: straight away from it
    local a = math.rad(((T.wind()) - 1) * 45)      -- it comes from there, so it goes the other way
    local d = math.max(0.1, S.far(from, to))
    return -(math.sin(a) * (to.x - from.x) + math.cos(a) * (to.y - from.y)) / d
  end
  T.blowsTo = blowsTo

  -- ---------------------------------------------------------------- the order of the day
  local ORDERS = {count = {"Count animals: five different ones today", 45}, photo = {"A picture of a wild animal, three of five or better", 60}, trail = {"Follow a trail until you are 25 m from the animal", 70}}
  function T.order()
    local my, day = H.hunt.my(), S.day()
    if type(my.order) ~= "table" or my.order.day ~= day then
      my.order = {day = day, kind = ({"count", "photo", "trail"})[day % 3 + 1], n = 0}
      T.counted = {}
    end
    return my.order, ORDERS[my.order.kind][1], math.min(500, whole(S.wage(ORDERS[my.order.kind][2])))
  end
  T.counted = {}
  local function progress(what)
    local o, _, pay = T.order()
    if o.done or o.kind ~= what then return end
    o.n = o.n + 1
    if o.n >= (what == "count" and 5 or 1) then
      if not vh.cash_add(pay) then o.n = o.n - 1 return end
      o.done = true
      vh.emit("income", {from = "outdoors", what = "Wildlife office", sum = pay, kind = "wage"})
      vh.note{kind = "receipt", title = "Wildlife office", text = "Thank you, that helps us", amount = "$" .. pay}
      S.deed("wildlife", {points = 1, seen = "witness"})
    end
    H.hunt.save()
  end
  function T.saw(e, a) local key = tostring(e) if not T.counted[key] and T.order().kind == "count" then T.counted[key] = a[1] progress("count") end end
  function T.photo(mark) if (tonumber(mark) or 0) >= 3 then progress("photo") end end

  -- ---------------------------------------------------------------- a trail
  local trail                                    -- {e, a, step, at, prompt, mark, alarm, near}
  function T.running() return trail end
  function T.stop(text)
    local t = trail
    trail = nil
    if not t then return end
    if t.prompt then vh.note_close(t.prompt) end
    if t.mark then vh.marker_remove(t.mark) end
    vh.task_line("outdoors-trail")
    if text then H.say(text) end
    H.log("trail of %s ends: %s", t.a[1], text or "put away")
  end
  local function distance(d) return d > 90 and "a good way off" or d > 50 and "not far" or "very near" end
  local function spot()
    local t = trail
    local here, there = S.pos(S.me()), S.pos(t.e)
    local part = t.step == 1 and 0.3 or 0.45
    local at = {x = here.x + (there.x - here.x) * part, y = here.y + (there.y - here.y) * part, z = here.z + (there.z - here.z) * part}
    t.at, t.mark = at, vh.marker_add(at, "objective")
    t.prompt = vh.prompt{text = "Look at the tracks", at = at, radius = 4, on_use = function()
      if trail ~= t then return end
      vh.note_close(t.prompt) vh.marker_remove(t.mark)
      t.prompt, t.mark = nil, nil
      if not S.alive(t.e) then return T.stop("the trail ends here") end
      local me = S.me()
      S.pose(me, "inspect")
      vh.after(3000, function()
        if S.me() then S.still(S.me()) end
        if trail ~= t then return end
        if not S.me() then return T.stop() end      -- nobody to stand anywhere in this second (a change of character): the lines below ask where you are
        if not S.alive(t.e) then return T.stop("the trail ends here") end
        local a, b = S.pos(S.me()), S.pos(t.e)
        vh.note{kind = "info", title = t.a[2], text = (t.step == 1 and "Fresh. " or "Very fresh. ") .. "It went " .. T.compass(b.x - a.x, b.y - a.y) .. ", " .. distance(S.far(a, b)) .. ". The wind comes " .. T.windText() .. ".", seconds = 9}
        t.step = t.step + 1
        if t.step == 2 and S.far(a, b) > 45 then spot() else t.stalk = true end
      end)
    end}
  end
  function T.start()
    if trail then return "You follow one already" end
    local me = S.me()
    local no = H.held(true)
    if no then return no end
    if S.car(me) then return "Get out of the vehicle first" end
    local here, best = S.pos(me), nil
    for _, p in ipairs(vh.nearby_people(120, 48)) do
      local a = kind(p)
      if a then local d = S.far(S.pos(p), here) if d > 30 and (not best or a[6] > best.a[6]) then best = {e = p, a = a} end end
    end
    if not best then
      H.say("the tracks here are from yesterday. Try the woods, a shore, or another hour")
      return
    end
    trail = {e = best.e, a = best.a, step = 1, alarm = 0, near = 0}
    H.log("trail of %s, %d m", best.a[1], whole(S.far(S.pos(best.e), here)))
    spot()
  end
  function T.tick(now)                           -- once a second
    local t, me = trail, S.me()
    if not t then return end
    if not me or not S.alive(me) or vh.has("mission") and vh.mission() == true then return T.stop() end
    if S.car(me) then return T.stop("no animal waits for an engine") end
    if not S.alive(t.e) then return T.stop("the trail ends here") end
    local here, there = S.pos(me), S.pos(t.e)
    local d = S.far(here, there)
    if d > 220 then return T.stop("it is too far away now") end
    if not t.stalk then return end
    local speed, smell = tonumber(n("ENTITY::GET_ENTITY_SPEED", me)) or 0, blowsTo(here, there)
    local by = -0.05
    if d < 70 then
      if speed > 3 then by = by + 0.22 elseif speed > 1.8 then by = by + 0.08 end
      if smell > 0.4 then by = by + 0.12 * smell end
      if n("PED::IS_PED_SHOOTING", me) == true then by = 1 end
    end
    t.alarm = math.max(0, math.min(1, t.alarm + by))
    if t.alarm >= 1 then return T.stop("it has noticed you. " .. (smell > 0.4 and "The wind was at your back" or "You were too quick")) end
    t.near = d <= 25 and t.near + 1 or 0
    if t.near >= 4 then
      local e = H.seen()[t.a[1]]
      if e then e.close = whole(e.close) + 1 H.saveSeen() end
      vh.emit("calm", {by = 0.12})
      T.stop("a " .. t.a[2]:lower() .. ", " .. whole(d) .. " m away, and it does not know that you are here")
      vh.emit("diary_line", {from = "outdoors", text = "Came close to a " .. t.a[2]:lower() .. ", and it did not notice"})
      return progress("trail")
    end
    vh.task_line("outdoors-trail", {left = t.a[2] .. ", " .. distance(d), mid = smell > 0.4 and "The wind is at your back" or smell < -0.4 and "The wind is in your face" or "The wind comes from the side", right = t.alarm > 0.6 and "It lifts its head" or "", progress = t.alarm})
  end

  -- ---------------------------------------------------------------- hurt animals
  local told = {}
  function T.hurt()                              -- the nearest one that is not well: entity, kind, or nil and why
    local me = S.me()
    if not me then return nil, H.held(true) end
    local here = S.pos(me)
    for _, p in ipairs(vh.nearby_people(60, 32)) do
      local a = not told[tostring(p)] and kind(p)
      local most = a and tonumber(n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false)) or 0
      if a and most > 0 and (tonumber(n("ENTITY::GET_ENTITY_HEALTH", p)) or most) < most * 0.7 and S.far(S.pos(p), here) < 60 then return p, a end
    end
    return nil, "There is no hurt animal within 60 m"
  end
  function T.help()
    local p, a = T.hurt()
    if not p then return a end
    told[tostring(p)] = true
    if n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, S.me(), true, false) == true then      -- yours: to ring is right, but it is no good deed (until 2026-12-31 it was)
      H.log("hurt %s reported, by whoever shot it", a[1])
      vh.note{kind = "info", title = "Wildlife office", text = "A hurt " .. a[2]:lower() .. ", and it was your shot. We look for it. Next time, wait until you are sure.", seconds = 8}
      return
    end
    S.deed("help_animal", {points = 2, seen = "witness"})
    vh.emit("diary_line", {from = "outdoors", text = "Rang the rangers for a hurt animal"})
    H.hunt.like(H.hunt.which(), 1)
    H.hunt.save()
    H.log("hurt %s reported", a[1])
    vh.note{kind = "info", title = "Wildlife office", text = "A hurt " .. a[2]:lower() .. ". Keep away from it, we look after it. Thank you for ringing.", seconds = 8}
  end
  function T.over() T.stop() told, T.counted = {}, {} end
  return T
end
