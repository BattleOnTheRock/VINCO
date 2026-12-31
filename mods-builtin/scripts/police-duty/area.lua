-- Police duty, the circle in which somebody is looked for: they are surely in it and never in its middle, and it gets smaller with each word
-- about them. scene.lua asks for it, known.lua for its small version. Only numbers, but for A.show().
--   big at first    a district for somebody on foot, more for a car
--   a word          a new circle round where they are now, off to one side again, and smaller; it also says which way they went
--   out of it       they walked on: a new circle at once, but not a smaller one
--   the least       no smaller than that, else it would be a point
--   when            whoever looks in the wrong place hears sooner; after WORDS words somebody stays with them, and they are marked. All
--                   of that lies well before the end of the call (scene.lua, LIMIT)
-- The map: the marker is the middle of the circle, as before. The ring itself is drawn with small places of the menu on the big map
-- (vh.map_places). The game has a circle of its own (BLIP_ADD_FOR_RADIUS), but what it makes cannot be taken away again from a mod: that
-- needs a function of the menu first.
return function(vh)
  local A = {FOOT = {60, 25}, CAR = {180, 70}, WORDS = 3, OUTSIDE = 45000, INSIDE = 70000}      -- metres at first and at least; ms
  local RING = 14                                 -- so many points make the ring
  local function far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  -- where they are -> the middle of a circle with this radius round them: 35 to 75 % of it away, on a road when there is one near
  function A.middle(p, r)
    local a, d = math.random() * 2 * math.pi, r * (0.35 + 0.4 * math.random())
    local mid = {x = p.x + math.cos(a) * d, y = p.y + math.sin(a) * d, z = p.z}
    local q = vh.road_near and vh.road_near(mid)
    if q and far(q, p) <= r * 0.85 and far(q, p) >= r * 0.25 then mid = {x = q.x, y = q.y, z = p.z} end      -- not in the water or behind a fence
    return mid
  end
  function A.new(p, now, kind, r)                 -- kind: A.FOOT or A.CAR; r: smaller from the start
    kind = kind or A.FOOT
    r = r or kind[1]
    return {r = r, least = kind[2], mid = A.middle(p, r), last = {x = p.x, y = p.y}, words = 0, at = now}
  end
  -- Is it time for a word? here: where the player is
  function A.due(a, now, here) return now - a.at >= (far(here, a.mid) > a.r and A.OUTSIDE or A.INSIDE) end
  function A.out(a, p) return far(p, a.mid) > a.r end
  -- A word about them. smaller: false when they only walked out of it. -> which way they went since the last one ("north" ...), or nil
  function A.word(a, p, now, smaller)
    if smaller ~= false then a.words, a.r = a.words + 1, math.max(a.least, a.r * 0.75) end
    local dx, dy, way = p.x - a.last.x, p.y - a.last.y, nil
    if dx * dx + dy * dy > 225 then way = math.abs(dy) >= math.abs(dx) and (dy > 0 and "north" or "south") or dx > 0 and "east" or "west" end
    a.mid, a.last, a.at = A.middle(p, a.r), {x = p.x, y = p.y}, now
    return way
  end
  function A.show(key, a)                         -- the ring on the big map; without a: away
    if not (vh.has("map_places") and vh.map_places) then return false end
    if not a then return vh.map_places(key, nil) end
    local list = {}
    for i = 1, RING do
      local w = i / RING * 2 * math.pi
      list[i] = {name = vh.translate("They are in here"), x = a.mid.x + math.cos(w) * a.r, y = a.mid.y + math.sin(w) * a.r, colour = "light_blue", group = "Where somebody is looked for"}
    end
    return vh.map_places(key, list)
  end
  return A
end
