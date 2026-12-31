-- Which part of the picture an upright, portrait or square film shows: the program cuts it out, and this says where on the screen that stands what
-- matters. That is you or your car, a little ahead of the way it goes; the crosshair while you aim; the middle when you are not in the picture or look
-- through your own eyes. It goes to aim.txt, only when it has changed, at most eight times a second. The calm way out of it is the program's (follow.h).
return function(R)
  local n, cfg = R.native, R.cfg
  local M, sent = {}, nil                       -- sent: what stands in aim.txt, and when it was written
  local last, cut, here = nil, 0, nil           -- last: {x, at, v}; cut grows when the camera jumps
  local function gone(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
  local function place()                        -- 0 to 1 from the left of the screen; nil: nothing to go after
    local me = n("PLAYER::PLAYER_PED_ID")
    if not me then return end
    local eye = n("CAM::GET_FINAL_RENDERED_CAM_COORD")
    local at = n("ENTITY::GET_ENTITY_COORDS", me, true)
    if type(at) ~= "table" or type(eye) ~= "table" or gone(at, eye) < 1.1 then return end      -- through your own eyes
    if not R.cameras.here and n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) == true then return 0.5 end
    local car, ahead = n("PED::GET_VEHICLE_PED_IS_USING", me, false), 0
    if car and car ~= 0 then
      at = n("ENTITY::GET_ENTITY_COORDS", car, true)
      ahead = math.min(5, (tonumber(n("ENTITY::GET_ENTITY_SPEED", car)) or 0) * 0.2)
      local way = ahead > 0.5 and n("ENTITY::GET_ENTITY_FORWARD_VECTOR", car)
      if way then at = {x = at.x + way.x * ahead, y = at.y + way.y * ahead, z = at.z} end
    end
    local x = vh.world_to_screen(at.x, at.y, at.z + 0.4)
    return x and x == x and math.max(-0.2, math.min(1.2, x)) or nil
  end
  local function tell(x, v)
    local now = vh.ticks()
    if sent and sent.cut == cut and (sent.x == nil) == (x == nil) and now - sent.at < 1000 and (not x or math.abs(x - sent.x) < 0.006 and math.abs(v - sent.v) < 0.06) then return end
    sent = {x = x, v = v, cut = cut, at = now}
    pcall(vh.write_file, "aim.txt", x and string.format("VINCO aim 1\non 1\nx %.4f\nv %.3f\ncut %d\n", x, v, cut) or string.format("VINCO aim 1\non 0\ncut %d\n", cut))
  end
  function M.wanted() return cfg.follow and cfg.shape > 1 and R.may() end
  vh.every(125, function()
    if not R.films() or not M.wanted() then sent, last = nil, nil return end
    if here ~= R.cameras.here then here, cut, last = R.cameras.here, cut + 1, nil end           -- another camera has the picture
    local x, now, v = place(), vh.ticks(), 0
    if x and last and now > last.at then v = last.v + (math.max(-3, math.min(3, (x - last.x) * 1000 / (now - last.at))) - last.v) * 0.5 end
    last = x and {x = x, at = now, v = v} or nil
    tell(x, v)
  end)
  return M
end
