-- Another group that wants what you want. They talk first. Share, go, or fight for it.
return function(vh, H)
  local n, S = H.n, H.S
  local V = {}
  local MODELS = {"a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_hiphop_casual_mixed_mid_00"}
  function V.many(day) return day < 15 and 2 or day < 30 and 3 or 4 end      -- Pure
  local function anger(g)
    if g.angry or g.over then return end
    g.angry = true
    vh.notify("Outbreak: they fight for it")
  end
  local function step(a, r, me, here)
    local g = a.group
    if g.over then
      if a.task ~= "go" then a.task = "go" n("TASK::TASK_WANDER_STANDARD", a.ped, 10.0, 0) end
      if S.far(a.at, here) > 80 then H.cast.leave(a) end
      return
    end
    if a.hurt and not g.angry and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", a.ped, me, true, false) == true then anger(g) end
    if g.angry then
      if r.inside then return end
      if a.task ~= "you" or H.now() - (a.youAt or 0) > 6000 then a.task, a.youAt = "you", H.now() n("TASK::TASK_COMBAT_PED", a.ped, me, 0, 0, 0, 0) end
      return
    end
    if H.cast.fight(a, 12) then return end
    if a.task ~= "stand" then a.task = "stand" n("TASK::TASK_STAND_STILL", a.ped, -1) end
    if not g.asked and S.far(a.at, here) < 16 then g.asked = true V.talk(r, g) end
  end
  function V.meet(r, at, onEnd)                     -- from a timer; at: the ground of what they stand at
    local g = {left = 0, onEnd = onEnd}
    for i = 1, V.many(r.camp.day) do
      local a = H.cast.make{models = MODELS, at = {x = at.x + math.cos(i * 1.7) * 3, y = at.y + math.sin(i * 1.7) * 3, z = at.z}, kind = "rival", life = 70, gun = i == 1 and "weapon_pistol" or "weapon_knife"}
      if H.run ~= r then return end
      if a then
        a.group, a.step, g.left = g, step, g.left + 1
        a.onFell = function() g.left = g.left - 1 if g.left <= 0 and not g.over then g.over = true g.onEnd("beaten") end end
        a.onLeft = function() g.left = g.left - 1 if g.left <= 0 and not g.over then g.over = true g.onEnd("left") end end      -- you went away: what is there stays there
      end
      vh.wait(300)
    end
    if g.left == 0 then g.over = true onEnd("nobody") end
    r.gang = g
    return g
  end
  function V.talk(r, g)
    vh.decide{title = "Another group", text = "We were here first. But there is enough in there for two, if nobody shoots.", options = {{id = "share", text = "Share it"}, {id = "go", text = "Leave it to them"}, {id = "fight", text = "It is mine. They are armed"}},
      confirm = "Say it", cancel = "Walk away", seconds = 25, on_answer = function(id)
        if H.run ~= r or g.over or g.angry then return end
        if id == "fight" then return anger(g) end
        g.over = true
        g.onEnd(id == "share" and "share" or "go")
      end}
  end
  H.closing[#H.closing + 1] = function(r) r.gang = nil end
  return V
end
