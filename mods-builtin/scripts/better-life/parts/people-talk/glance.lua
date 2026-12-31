-- People answer, a look at you. Part of People answer (main.lua loads it). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing.
-- Now and then somebody who stands three to nine metres in front of you turns to you for a moment, without a word. More often when there is
-- something to see: a uniform or a mask, stars, a gun in your hand. Blood on you is Street life's own matter.
-- Only whoever stands: the order to turn makes a walker stop, and nothing is known that would turn the head alone. The same person at most once
-- a minute, one at a time, and nobody who sits, leans, phones, belongs to the story or to another mod.
return function(H)                                -- H: what main.lua lends
  local G = {count = 0}
  local n = H.n
  local FROM, TO, AGAIN = 3, 9, 60000
  local seen = {}                                 -- tostring(person) -> when they looked
  function G.chance(o)                            -- per cent; o: {gun, stars, dressed}
    return o.gun and 35 or o.stars and 25 or o.dressed and 20 or 4
  end
  local function ahead(me, at, to)                -- in front of you, not behind your back
    local h = n("ENTITY::GET_ENTITY_HEADING", me)
    return -math.sin(h) * (to.x - at.x) + math.cos(h) * (to.y - at.y) > 0
  end
  function G.tick(now)
    if not H.on() or H.quiet() then return end
    if #H.people() == 0 then return end
    local dice = math.random(100)
    if dice > 35 then return end                  -- more than that it never is
    local me = H.me()
    if not me then return end
    -- The dice first: the people are asked about only when somebody may look, not at every turn.
    if dice > G.chance{gun = H.armed(me), stars = n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0, dressed = H.dressed()} then return end
    if n("ENTITY::IS_ENTITY_DEAD", me) or not n("PED::IS_PED_ON_FOOT", me) then return end
    for id, at in pairs(seen) do if now - at > AGAIN then seen[id] = nil end end
    local here = H.pos(me)
    for _, p in ipairs(H.people()) do
      if not seen[tostring(p)] and H.fits(p) then
        local at = H.pos(p)
        local d = H.dist(at, here)
        if d >= FROM and d <= TO and n("ENTITY::GET_ENTITY_SPEED", p) < 0.3 and not n("PED::IS_PED_USING_ANY_SCENARIO", p, false) and ahead(me, here, at) then
          if H.turn(p, 1200) then
            seen[tostring(p)] = now
            G.count = G.count + 1
          end
          return                                   -- one at a time, whether they look or not
        end
      end
    end
  end
  function G.forget() seen = {} end
  return G
end
