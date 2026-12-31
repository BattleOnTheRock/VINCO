-- The look of a tornado, and the round, faint discs it is made of. VINCO (PolyForm Noncommercial 1.0.0), own work.
-- The same file lies in Chaos and in Storm season, because a mod reads only its own folder (tests/stage_copies_test.py).
--   F.lens(c)                 once a picture, before anything else: where the camera is; c: the middle of what is drawn
--   F.spot(x, y, z)           where that is on the screen, and how high a metre is there; nil: outside
--   F.disc(sx, sy, h, rgba)   a disc on the screen; F.puff(x, y, z, metres, rgba, [layers]) one in the world
--   F.tornado(c, t)           the whole of it at c, t in seconds -> how many of its F.PIECES are in the picture
--   F.cost()                  ms a picture for that on the average, and over how many: our own part, not the painting by the menu
return function(vh)
  local F = {PIECES = 240}
  -- The menu draws no soft picture, but a symbol of vh.draw_icon may lie on a round plate, and a symbol without colour is not drawn: that leaves
  -- a disc you can see through, with a dark hem: a light one shows a ring, a dark one gets a softer edge from it. Many faint ones over each other have no edge. One call each, and the menu takes 400 a picture from all mods.
  local eye, metre, wide = nil, 1.07, 0.5625    -- where the camera is; screen heights of one metre, a metre away; heights to widths
  local function lens(c)                       -- once a picture
    eye = vh.native("CAM::GET_FINAL_RENDERED_CAM_COORD") or vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
    local dx, dy, dz = c.x - eye.x, c.y - eye.y, c.z - eye.z
    local flat = math.sqrt(dx * dx + dy * dy)
    if flat < 1 then return end
    local ax, ay = vh.world_to_screen(c.x, c.y, c.z)
    local bx, by = vh.world_to_screen(c.x - dy / flat, c.y + dx / flat, c.z)      -- a metre to the side: that one is never seen shortened
    if not ax or not bx then return end        -- behind you: as in the picture before
    local k = math.sqrt(((bx - ax) / wide) ^ 2 + (by - ay) ^ 2) * math.sqrt(flat * flat + dz * dz)
    if k > 0.3 and k < 12 then metre = k end
  end
  local function disc(sx, sy, h, rgba) if h >= 0.002 then vh.draw_icon("shield", sx, sy, math.min(0.4, h), 0, rgba) end end
  local function spot(x, y, z)                 -- where it is on the screen, and how high a metre is there
    local sx, sy = vh.world_to_screen(x, y, z)
    if not sx or sx < -0.3 or sx > 1.3 or sy < -0.3 or sy > 1.3 then return end
    return sx, sy, metre / math.max(1, math.sqrt((x - eye.x) ^ 2 + (y - eye.y) ^ 2 + (z - eye.z) ^ 2))
  end
  local function puff(x, y, z, metres, rgba, layers)
    local sx, sy, m = spot(x, y, z)
    if not sx then return end
    for i = 0, (layers or 1) - 1 do disc(sx, sy, metres * m * (1 - i * 0.25), rgba) end
    return sx > 0 and sx < 1 and sy > 0 and sy < 1
  end
  F.lens, F.disc, F.spot, F.puff = lens, disc, spot, puff
  function F.eye() return eye end

  -- Each piece has its own place round the middle, by chance and always the same: evenly spaced ones ran together into a ribbon.
  -- They are of very different sizes: the large ones hardly to be seen and outside, the small ones denser and near the middle. So it thins
  -- out towards its rim, and no edge of a disc shows.
  local ANY = {}
  for i = 0, 203 do local v = math.sin(i * 12.9898 + 4.1) * 43758.5453 ANY[i] = v - math.floor(v) end
  local spent, pictures = 0, 0
  function F.tornado(c, t)
    local before, seen = vh.clock(), 0
    lens(c)
    for i = 0, 203 do                                         -- the funnel: close together at its foot
      local up, big = (i / 203) ^ 1.2, ANY[(i * 7) % 204]
      local r = (0.8 + 9.5 * up * up) * (0.15 + 0.85 * big)
      local a = t * (5 - 2.5 * up) + ANY[i] * 6.2832
      local size = (2 + 7.5 * up) * (0.55 + 0.95 * big)
      if puff(c.x + math.cos(a) * r, c.y + math.sin(a) * r, c.z + 0.5 + up * 40 + (ANY[(i * 11) % 204] - 0.5) * 5 * up, size, 0x3E3A3500 + math.floor((34 - 20 * big) * (1 - 0.35 * up))) then seen = seen + 1 end
    end
    for i = 0, 35 do                                          -- the dust at its foot
      local a, big = t * (3 + ANY[i]) + i * 0.1745, ANY[i + 20]
      local r = 1.5 + 6 * ANY[i + 60]
      if puff(c.x + math.cos(a) * r, c.y + math.sin(a) * r, c.z + 0.3 + 1.6 * ANY[i + 110], 1.6 + 3 * big, 0x4E473E00 + math.floor(26 - 14 * big)) then seen = seen + 1 end
    end
    spent, pictures = spent + vh.clock() - before, pictures + 1
    return seen
  end
  function F.cost() return pictures > 0 and spent / pictures or 0, pictures end
  return F
end
