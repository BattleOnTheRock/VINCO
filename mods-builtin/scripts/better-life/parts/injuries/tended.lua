-- Injuries: somebody gives you first aid. Whoever plays the scene (City services after an arrest) says once a second "first_aid" {from, who = "player",
-- skill, people}, and "first_aid" {on = false} at its end; silence of three seconds is an end, too. What comes of it is decided here, by the worst
-- open wound (firstaid.lua): held, nothing bleeds until the ambulance; slowed, less than half; failed, it goes on. After slowed or failed there is one
-- more try, then it stays; a passer-by (passer.lua) has one, and gives way to everybody else. Hit again, it all begins anew. The answer is "first_aid_state" {who = "player", from, state, again, name, chance}:
-- "begins", "held", "slowed", "failed", "scene" (nothing bleeds: only a picture, no value changes) and "over".
-- H: {F, wounds = function, worst = function, lost = function -> 0 to 1, log, tell}
return function(vh, H)
  local A, F = {}, H.F
  local cur                                      -- {from, skill, since, at, state, tries, next, told}
  local function bleeds() for _, w in ipairs(H.wounds()) do if w.bleed > 0 then return true end end return false end
  local function most() return cur.skill == "passer" and 1 or 2 end
  local function report(state, chance)
    local w = H.worst()
    cur.state, cur.told = state, vh.ticks()
    vh.emit("first_aid_state", {who = "player", from = cur.from, state = state, again = cur.tries < most() and (state == "slowed" or state == "failed"), name = w and w.name or nil, chance = chance})
  end
  local function dress(till)                      -- what they held stays closed; till: only what was there when they began to hold
    for _, w in ipairs(H.wounds()) do if w.bleed > 0 and not w.inner and (not till or w.at <= till) then w.bleed, w.bandaged = 0, true end end
  end
  local function over(why)
    local c = cur
    if not c then return end
    if c.state == "held" then dress() end        -- a pressure dressing stays on. What bleeds inside goes on without them
    report("over")
    cur = nil
    H.log("first aid is over: " .. why)
  end
  function A.hear(v)
    if type(v) ~= "table" or v.who ~= nil and v.who ~= "player" then return end
    if cur and (cur.skill == "passer") ~= (v.skill == "passer") then
      if v.skill == "passer" or v.on == false then return end      -- not theirs
      over("somebody better takes over")
    end
    if v.on == false then return over("they stopped") end
    local now = vh.ticks()
    if not cur then
      cur = {from = tostring(v.from):sub(1, 40), skill = v.skill == "medic" and "medic" or (v.skill == "lay" or v.skill == "passer") and v.skill or "officer", since = now, tries = 0}
      H.log("first aid begins, by " .. cur.from)
      report(bleeds() and "begins" or "scene")
      cur.next = now + F.TAKES
    end
    cur.at = now
  end
  vh.on("first_aid", function(_, v) A.hear(v) end)
  function A.by() return cur and cur.skill end
  function A.state() return cur and cur.state end
  function A.on() return cur ~= nil end
  function A.factor() return cur and F.PACE[cur.state] or 1 end
  function A.hit()                               -- a new wound under their hands
    if not cur or not bleeds() then return end
    if cur.skill == "passer" then                -- they have one attempt: the dressing stays, and the new wound is not theirs
      if cur.state == "held" then dress(cur.heldAt) report(bleeds() and "failed" or "scene") end
      return
    end
    cur.tries, cur.next = 0, vh.ticks() + F.TAKES
    report("begins")
  end
  function A.stop(why) over(why) end
  function A.drop() cur = nil end                -- another world or another body: nothing is done to it
  function A.tick(now)
    if not cur then return end
    if now - cur.at > 3000 then return over("nobody is with you any more") end
    if cur.state == "scene" then if bleeds() then cur.next = now + F.TAKES report("begins") end return end
    if not bleeds() then return report("scene") end
    if cur.state ~= "held" and cur.tries < most() and now >= cur.next then
      local w, first = H.worst(), nil
      for _, o in ipairs(H.wounds()) do if o.bleed > 0 and (not first or o.at < first) then first = o.at end end
      cur.tries = cur.tries + 1
      if cur.skill == "passer" then w.passer = true end
      local state, chance = F.try{zone = w.zone, part = w.part, cause = w.cause, heavy = w.heavy, inner = w.inner, lost = H.lost(), after = (cur.since - (first or cur.since)) / 1000, who = cur.skill, bandage = cur.skill ~= "passer", again = cur.tries > 1}
      -- the second try is for the better: what was slowed is not lost again
      if state == "failed" and cur.state == "slowed" then state = "slowed" end
      cur.next = now + F.AGAIN
      if state == "held" then cur.heldAt = now end
      H.log(string.format("first aid, try %d on %s: %d %% to hold it: %s", cur.tries, w.name, math.floor(chance * 100 + 0.5), state))
      report(state, chance)
      H.tell(state == "held" and w.name .. ": they hold it, the bleeding stands" or state == "slowed" and w.name .. ": they slow it down" or w.name .. ": they cannot stop it")
    elseif now - cur.told > 2000 then report(cur.state) end
  end
  return A
end
