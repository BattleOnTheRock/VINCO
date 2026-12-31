-- Filmed. Part of Street life (main.lua loads it). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing.
-- Do something people look at, and one of those with a clear view may hold up a phone. Eight seconds, and the clip goes round.
--   what counts    a deed other mods tell of ("deed", from -4 down or 5 up), stars, shots, a fist fight, a car long in the air
--   who films      an ordinary passer-by, 8 to 45 m away. One who films a fight already (Firefights) is only watched and gets no order
--   stop it        your gun on them, or walk up to them: the phone goes down, and there is no clip. Out of their sight for four seconds: neither
--   the clip       violent, good or a stunt, and how many know it (0 to 100). Half as many a day of the game later, a third in other clothes. Kept
--                  for Jason and for Lucia
--   who knows you  a good one: they wave. A violent one: they look and step aside; while it is fresh somebody rings the police, once for a clip, and
--                  that call is stopped like the filming. Once you were arrested nobody does. One at a time, never while you are wanted, held, or in a mission
-- City news hears of a clip ("news"). The posture of filming, 0xF7356024, has been seen in the game with Conversations; the rest of this has not.
return function(H)
  local vh, S, n = H.vh, H.S, H.n
  local F = {}
  local FILM, LONG, NEAR, FAR = 0xF7356024, 8000, 8, 45
  local BASE = {violent = 60, good = 45, stunt = 35}
  local NEWS = {violent = "A violent clip from this part of town is going round", good = "A clip of somebody who helped is going round", stunt = "A clip of a flying car is going round"}
  local WORD = {violent = "violent", good = "a good one", stunt = "a stunt"}
  local clip                                      -- {kind, heat, minute, area, worn, called}
  local other, otherAt = false, -1e9              -- other clothes than in the clip?
  local rec, call, met = nil, nil, {}             -- who films now; who rings the police now; who knew you already
  local nextTry, nextClip, nextMeet, air = 0, 0, 0, nil
  local function strength() return H.cfg().film_how / 100 end
  local function save() H.set("clip", clip or {}) end
  function F.reload()
    local c = H.get("clip")
    clip, met = type(c) == "table" and BASE[c.kind] and tonumber(c.heat) and tonumber(c.minute) and c or nil, {}
    otherAt = -1e9
  end
  F.reload()

  local function sees(p, me) return n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", p, me, true, false) == true end
  local function films(p) return n("PED::IS_PED_USING_SCENARIO_HASH", p, FILM) == true end
  local function pose(p) n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", p, FILM, 0, true, 0, -1.0, false) end
  local function clothes() local o = {} for i, id in ipairs(vh.wears(S.me()) or {}) do o[i] = tostring(id) end return o end
  local function changed()                        -- two other pieces: the measure of Police Supremacy. Looked at every two seconds at most
    if vh.ticks() - otherAt < 2000 then return other end
    local was, k = {}, 0
    for _, id in ipairs(clip.worn or {}) do was[id] = true end
    if next(was) ~= nil then for _, id in ipairs(clothes()) do if not was[id] then k = k + 1 end end end
    other, otherAt = k >= 2, vh.ticks()
    return other
  end
  function F.known()                              -- 0 to 100: how likely it is that somebody knows you from it
    if not clip then return 0 end
    local gone = math.max(0, S.minute() - clip.minute)
    local heat = clip.heat * 0.5 ^ (gone / 1440)
    if heat < 6 then clip = nil save() return 0 end
    return heat * (changed() and 0.3 or 1)
  end
  function F.clip() return clip end
  function F.rec() return rec end
  function F.calling() return call end

  local function drop(why, flee)                  -- no clip
    local r = rec
    rec = nil
    if not r then return end
    vh.log("street-life: no clip, " .. why)
    if r.mine then S.give(r.ped) end
    if flee and r.mine and S.alive(r.ped) and S.me() then n("TASK::TASK_FLEE_PED", r.ped, S.me(), 0, 0) end
  end
  local function online()
    local r, old = rec, F.known()
    rec = nil
    if r.mine then S.give(r.ped) end
    local heat = math.min(100, BASE[r.kind] * math.max(0.5, math.min(1.5, strength())) + old / 2)
    clip = {kind = r.kind, heat = heat, minute = S.minute(), area = r.area, worn = clothes()}
    otherAt = -1e9
    met, nextMeet = {}, vh.ticks() + 40000
    save()
    S.news(NEWS[r.kind], {kind = r.kind == "violent" and "crime" or "people", area = r.area})
    vh.notify("The clip of you is going round")
    vh.log(string.format("street-life: a clip, %s, %.0f of 100", r.kind, heat))
  end
  local function begin(p, kind, mine)
    rec = {ped = p, kind = kind, at = vh.ticks(), till = vh.ticks() + LONG + (mine and 1200 or 0), mine = mine, area = S.area()}
    nextClip = vh.ticks() + 240000
    if mine then vh.after(1200, function() if rec and rec.ped == p and S.alive(p) then pose(p) end end) end
    vh.notify("Somebody is filming you")
    vh.log("street-life: somebody films, " .. kind .. (mine and "" or ", on their own"))
    return true
  end
  -- Something people look at. sure: the row and the test, no dice.
  function F.moment(kind, sure)
    local now, me = vh.ticks(), S.me()
    if rec or call or not me or not S.alive(me) or vh.paused() or H.story() or not sure and (not H.cfg().film or now < nextTry or now < nextClip) then return false end
    nextTry = now + 3000
    local here, asked = S.pos(me), 0
    for _, p in ipairs(vh.nearby_people(70, 24)) do
      local d = S.far(S.pos(p), here)
      if d >= NEAR and films(p) and sees(p, me) then return begin(p, kind, false) end
      if d >= NEAR and d <= FAR and asked < 5 and H.passer(p) and not H.helper(p) and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) ~= true and n("PED::IS_PED_FLEEING", p) ~= true and sees(p, me) then
        asked = asked + 1
        if (sure or math.random() < 0.16 * strength()) and S.borrow(p, nil, LONG + 4000) then return begin(p, kind, true) end
      end
    end
    return false
  end
  local function stopped(p, me)                   -- your gun on them, or you beside them
    local d = S.far(S.pos(p), S.pos(me))
    if d < 25 and vh.aimed_entity(500) == p then return "aimed" end
    if d < 2.5 and not S.car(me) then return "beside" end
  end
  local function filming(now, me)
    local p = rec.ped
    if not S.alive(p) or n("PED::IS_PED_RAGDOLL", p) or n("PED::IS_PED_FLEEING", p) == true or n("PED::IS_PED_IN_COMBAT", p, me) then return drop("they are gone") end
    local how = stopped(p, me)
    if how then vh.notify("The phone goes down. No clip of you") return drop(how == "aimed" and "your gun on them" or "you walked up to them", how == "aimed") end
    if S.far(S.pos(p), S.pos(me)) > 80 or not sees(p, me) then
      rec.lost = rec.lost or now
      if now - rec.lost > 4000 then return drop("out of sight") end
    else rec.lost = nil end
    if not rec.mine and now - rec.at > 2000 and now < rec.till and not films(p) then return drop("they stopped") end
    if now >= rec.till then online() end
  end

  -- ---------------------------------------------------------------- somebody knows you from it
  local function hang(why) local c = call call = nil if c then S.give(c.ped) vh.log("street-life: the call, " .. why) end end
  local function calling(now, me)
    local p = call.ped
    if not S.alive(p) or n("PED::IS_PED_RAGDOLL", p) then return hang("they are gone") end
    if stopped(p, me) then vh.notify("The phone goes down. Nobody calls") return hang("stopped") end
    if now < call.till then return end
    hang("went through")
    if H.story() or n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then return end
    vh.emit("police_called", {from = "street-life"})      -- Police Supremacy asks for no witness then
    n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", me, 1)
  end
  local function aside(p, me)                     -- a look, then a few steps away from you
    if not S.borrow(p, nil, 8000) then return false end
    vh.after(1300, function()
      if not S.alive(p) or not S.there(me) or S.car(p) then return end
      local a, b = S.pos(p), S.pos(me)
      local d = math.max(0.5, S.far(a, b))
      n("TASK::TASK_GO_TO_COORD_ANY_MEANS", p, {x = a.x + (a.x - b.x) / d * 8, y = a.y + (a.y - b.y) / d * 8, z = a.z}, 1.5, nil, false, 0, -1.0)
    end)
    return true
  end
  local function speak(p, bad)                    -- Conversations has lines for somebody who knows you from the other day
    if vh.better ~= nil and vh.better.running("conversations") == true then vh.after(1500, function() vh.emit("talk_say", {who = tostring(p), moment = bad and "there_bad" or "there_good"}) end)
    elseif vh.has("say") then vh.say(p, bad and "scared" or "greet_friendly") end
  end
  function F.meet(p, heat, sure)                  -- sure: "call", "aside" or "wave" for the test
    local me, bad = S.me(), clip.kind == "violent"
    met[tostring(p)] = true
    if bad and (sure == "call" or not sure and heat >= 35 and not clip.called and math.random() < 0.35) then
      if not S.borrow(p, "phone", 11000) then return nil end
      clip.called = true
      save()
      call = {ped = p, till = vh.ticks() + 8000}
      vh.notify("Somebody knows you from the clip and rings the police")
      return "call"
    end
    if bad then if aside(p, me) then speak(p, true) return "aside" end return nil end
    if S.borrow(p, "cheer", 6000) then speak(p, false) return "wave" end
  end
  local function look(now, me)                    -- every three seconds, while there is a clip
    if now < nextMeet or H.ev() or S.car(me) or not S.free() or S.engaged() then return end
    local heat = F.known()
    if heat <= 0 or math.random(100) > heat * strength() then return end
    for _, p in ipairs(vh.nearby_people(12, 10)) do
      if not met[tostring(p)] and H.passer(p) and not H.helper(p) and n("PED::IS_PED_FLEEING", p) ~= true and S.far(S.pos(p), S.pos(me)) > 3 and sees(p, me) then
        local what = F.meet(p, heat)
        if what then
          nextMeet = now + math.floor(90000 / math.max(0.5, strength()))
          vh.log("street-life: somebody knows the clip, " .. what)
        end
        return
      end
    end
  end

  -- ---------------------------------------------------------------- what you do that people look at
  vh.on("deed", function(_, v)
    if not H.cfg().film or type(v) ~= "table" or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) or v.seen == nil or v.seen == "nobody" then return end
    local points, me = tonumber(v.points) or 0, S.me()
    if points > -4 and points < 5 or not me or S.far(v.at, S.pos(me)) > 40 then return end
    F.moment(points < 0 and "violent" or "good")
  end)
  vh.on("wanted_changed", function(_, v) if H.cfg().film and not (H.robbed and H.robbed()) and type(v) == "table" and (tonumber(v.level) or 0) > (tonumber(v.was) or 0) then F.moment("violent") end end)
  local slow = 0
  function F.tick(now)
    if not H.cfg().film then if rec or call then F.stop() end air = nil return end
    local me = S.me()
    if not me or not S.alive(me) or vh.paused() or H.story() then if rec or call then F.stop() end air = nil return end
    if rec then return filming(now, me) end
    if call then return calling(now, me) end
    local car = S.car(me)
    if car and n("ENTITY::IS_ENTITY_IN_AIR", car) == true and vh.has("scene") and select(2, vh.scene()) == "driving" then air = air or now
    elseif air then
      local ms = now - air
      air = nil
      if car and ms >= 1500 and ms < 12000 then return F.moment("stunt") end
    end
    if now >= nextClip and now >= nextTry and not car and not (H.robbed and H.robbed()) and (n("PED::IS_PED_SHOOTING", me) == true or n("PED::IS_PED_IN_MELEE_COMBAT", me) == true) then return F.moment("violent") end
    if clip and now >= slow then slow = now + 3000 look(now, me) end
  end
  function F.text()
    local heat = math.floor(F.known() + 0.5)
    return clip and string.format("%s, %d of 100 know it", WORD[clip.kind], heat) or "none"
  end
  function F.stop() if rec then drop("it stops") end if call then hang("it stops") end end
  function F.settled()                            -- you were arrested: nobody rings the police over that clip any more
    if call then hang("you were arrested") end
    if clip and not clip.called then clip.called = true save() end
  end
  for _, e in ipairs({"game_arrested", "arrest_served"}) do vh.on(e, F.settled) end
  vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then F.settled() end end)
  function F.forget() rec, call, air = nil, nil, nil F.reload() end      -- after a load: nobody of before is there, and the clip is that save's
  vh.every(300, function() F.tick(vh.ticks()) end)
  return F
end
