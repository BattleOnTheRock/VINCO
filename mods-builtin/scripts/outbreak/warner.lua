-- Your dog hears them before you do. The dog belongs to the mod Pet dog: we only say where something is, Pet dog turns the dog there, lets it growl
-- and answers. Without a dog nobody answers and nothing is told.
return function(vh, H)
  local S = H.S
  local W = {FAR = 40, NEAR = 6, REST = 25000}
  H.warner = W
  -- Which one is worth a warning: the nearest you cannot see, not one of those that already have you. Pure.
  function W.which(list, here, seen)
    local best, far
    for _, m in ipairs(list) do
      if m.up and m.at and not (m.sees and S.far(m.at, here) < 12) then
        local d = S.far(m.at, here)
        if d > W.NEAR and d < W.FAR and (not far or d < far) and not seen(m.at) then best, far = m, d end
      end
    end
    return best
  end
  local k = 0
  H.ticking[#H.ticking + 1] = function(r, me, here)
    k = k + 1
    if k % 10 ~= 0 or not H.cfg.dog or r.inside or S.car(me) or r.ms - (r.dogAt or -1e9) < W.REST then return end
    local m = W.which(H.herd.list, here, S.seen)
    if not m then return end
    r.dogAt, r.dogTo = r.ms - W.REST + 3000, {x = m.at.x, y = m.at.y, z = m.at.z}      -- asked again in three seconds, unless a dog answers
    vh.emit("dog_alert", {from = "outbreak", x = m.at.x, y = m.at.y, z = m.at.z})
  end
  vh.on("dog_alerted", function(_, v)
    local r = H.run
    local me = S.me()
    if not r or not r.dogTo or not me or type(v) ~= "table" or v.from ~= "outbreak" then return end
    local here = S.pos(me)
    r.dogAt = r.ms
    vh.notify(tostring(v.name or "Your dog"):sub(1, 30) .. " growls: something is to the " .. H.play.points(math.atan(here.x - r.dogTo.x, r.dogTo.y - here.y)))
    r.dogTo = nil
  end)
  return W
end
