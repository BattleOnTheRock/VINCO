-- Cameras you set up in the world. One wakes when you come near, films you as long as you are there, and hands over to the next one. You keep the
-- controls: only the picture comes from there. An idea of xbornxdeadx on Reddit.
return function(R)
  local n, cfg, list = R.native, R.cfg, R.cfg.cams
  local M = {here = nil}                        -- here: the number of the one that has the picture
  local cam, since, placing, trial
  local function gone(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
  local function millimetres(fov) return 12 / math.tan(math.rad(fov) / 2) end      -- of a full-frame camera, whose picture is 24 mm high
  local function degrees(mm) return math.deg(2 * math.atan(12 / mm)) end
  M.LENSES = {14, 18, 24, 28, 35, 50, 70, 85, 105, 135}

  local function back()                         -- the picture is the game's again
    if not cam then return end
    if not R.may() then cam, M.here = nil, nil return end      -- without the permission nothing more can be done from here
    n("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0)
    n("CAM::DESTROY_CAM", cam, false)
    cam, M.here = nil, nil
  end
  local function lensOf(c, away)
    if not c.tele then return degrees(c.mm) end
    return math.max(6, math.min(75, math.deg(2 * math.atan((c.size or 9) / 2 / math.max(2, away)))))      -- what is `size` metres high fills the picture
  end
  local function aim(c, on)
    local at = n("ENTITY::GET_ENTITY_COORDS", on, true)
    n("CAM::SET_CAM_FOV", cam, lensOf(c, gone(c, at)))
  end
  local function wake(i, on)
    local c = list[i]
    if not c then return end
    local new = n("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    if not new or new == 0 or new == -1 then return end
    n("CAM::SET_CAM_COORD", new, {x = c.x, y = c.y, z = c.z}, false)
    n("CAM::SET_CAM_ROT", new, {x = c.pitch, y = 0.0, z = c.yaw}, 2, false)
    if c.follow then n("CAM::POINT_CAM_AT_ENTITY", new, on, {x = 0.0, y = 0.0, z = 0.4}, true) end
    n("CAM::SET_CAM_ACTIVE", new, true)
    local old = cam
    cam, M.here, since = new, i, vh.ticks()
    aim(c, on)
    n("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    if old then n("CAM::DESTROY_CAM", old, false) end
  end

  -- Views from the car for a ride, one after the other: x to the right, y ahead, z up, in metres; `to` is what they look at.
  local VIEWS = {{x = -3.4, y = 3.6, z = 0.9, fov = 42}, {x = 0.0, y = -7.5, z = 2.2, fov = 45}, {x = 4.2, y = 0.4, z = 0.7, fov = 48},
                 {x = 0.6, y = 6.5, z = 0.8, fov = 38}, {x = -1.1, y = -1.9, z = 0.5, fov = 60, ahead = 12}, {x = -7.0, y = -5.0, z = 5.0, fov = 40}}
  local view, viewAt = 0, 0
  local function ride(car)
    if cam and M.here == "ride" and vh.ticks() - viewAt < cfg.viewS * 1000 then return end
    view, viewAt = view % #VIEWS + 1, vh.ticks()
    local v = VIEWS[view]
    local new = n("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    if not new or new == 0 or new == -1 then return end
    n("CAM::ATTACH_CAM_TO_ENTITY", new, car, {x = v.x, y = v.y, z = v.z}, true)
    n("CAM::POINT_CAM_AT_ENTITY", new, car, {x = 0.0, y = v.ahead or 0.0, z = 0.5}, true)
    n("CAM::SET_CAM_FOV", new, v.fov)
    n("CAM::SET_CAM_ACTIVE", new, true)
    local old = cam
    cam, M.here = new, "ride"
    n("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    if old then n("CAM::DESTROY_CAM", old, false) end
  end

  local function you()
    local me = n("PLAYER::PLAYER_PED_ID")
    if not me then return end
    local car = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
    return me, car
  end
  local function free()                         -- may a camera take the picture now?
    if not R.may() or placing or R.panelOpen() or R.menuOpen() or vh.paused() or vh.has("mission") and vh.mission() then return false end
    local me = n("PLAYER::PLAYER_PED_ID")
    return me and not n("ENTITY::IS_ENTITY_DEAD", me)
  end
  function M.look(i) R.leave(function() trial = {i = i, till = vh.ticks() + 5000} end) end
  function M.remove(i) back() table.remove(list, i) R.save() end
  function M.off() trial = nil back() end
  vh.every(100, function()
    if trial and vh.ticks() > trial.till then trial = nil end
    if not (cfg.camsOn or trial or R.rides()) or not free() then return back() end
    local me, car = you()
    if not me then return back() end
    local on = car or me
    local at = n("ENTITY::GET_ENTITY_COORDS", on, true)
    local best, near = nil, nil
    if trial then best, near = trial.i, 0
    elseif cfg.camsOn then
      for i, c in ipairs(list) do
        local d = gone(c, at)
        local within = c.wake * (M.here == i and 1.15 or 1)                 -- it does not flicker at the edge
        local counts = M.here == i and d * 0.8 or d                         -- and does not swap with one as near
        if c.on and d < within and (not near or counts < near) then best, near = i, counts end
      end
    end
    if best then
      if M.here ~= best then
        if M.here and type(M.here) == "number" and not trial and list[M.here] and vh.ticks() - since < 1200 then return end      -- no cut within a second
        wake(best, on)
      elseif list[best].tele then aim(list[best], on) end
    elseif R.rides() and cfg.views and car then ride(car)
    else back() end
  end)
  vh.on_stop(back)

  -- ------------------------------------------------------------------------------------------------ setting one up: you fly the camera there
  local was, went = {}, 0
  local function pressed(key) local is = vh.key_down(key) local new = is and not was[key] was[key] = is return new end
  function M.place(i)                           -- i: this one is set anew
    if placing then return end
    back()
    local me = n("PLAYER::PLAYER_PED_ID")
    local at = n("ENTITY::GET_ENTITY_COORDS", me, true)
    local old = i and list[i]
    placing = {i = i, mm = old and old.mm or 28, x = at.x, y = at.y, z = at.z + 1.2}
    was = {RETURN = true, ESCAPE = true} went = vh.ticks()
  end
  local function done(keep, c)
    local p = placing
    placing = nil
    vh.hold_camera(nil)
    if keep and c then
      local new = p.i and list[p.i]
      if not new then
        if #list >= 24 then return vh.notify("There is room for 24 cameras") end
        new = {name = "Camera " .. (#list + 1), wake = 45, follow = true, on = true}
        list[#list + 1] = new
      end
      new.x, new.y, new.z, new.pitch, new.yaw, new.mm = c.x, c.y, c.z, c.pitch, c.yaw, p.mm
      R.save()
      vh.notify("The camera stands")
    end
    R.open("cameras")
  end
  vh.on_frame(function()
    if placing then
      local p = placing
      local before = p.mm
      for k, way in pairs{PAGEUP = 1, PAGEDOWN = -1} do
        if pressed(k) then
          local at = 1
          for j, mm in ipairs(M.LENSES) do if mm <= p.mm then at = j end end
          p.mm = M.LENSES[math.max(1, math.min(#M.LENSES, at + way))]
        end
      end
      local ask = {x = p.x, y = p.y, z = p.z, lens = degrees(p.mm), reach = 80, speed = 4}
      if before ~= p.mm and p.c then ask.x, ask.y, ask.z, ask.pitch, ask.yaw, ask.jump, ask.middle = p.c.x, p.c.y, p.c.z, p.c.pitch, p.c.yaw, true, {x = p.x, y = p.y, z = p.z} end
      local c, why = vh.hold_camera(ask, 500)
      if not c then placing = nil return vh.notify(tostring(why or "The camera cannot be moved now")) end
      if c.shown then p.c = c end
      vh.draw_rect(0.30, 0.90, 0.40, 0.045, 0x14181CCC)
      vh.draw_text(string.format("Enter: the camera stands here    Page up / down: %d mm    Esc: leave it", p.mm), 0.5, 0.911, 0.021, 0xF2F5F4FF, 1)
      if pressed("ESCAPE") then done(false) elseif pressed("RETURN") and p.c then done(true, p.c) end
      return
    end
    if not R.may() or not cfg.showCams or cam or R.films() or vh.paused() then return end
    local me = n("PLAYER::PLAYER_PED_ID")
    local at = me and n("ENTITY::GET_ENTITY_COORDS", me, true)
    for i, c in ipairs(at and list or {}) do
      if gone(c, at) < 80 then
        local x, y = vh.world_to_screen(c.x, c.y, c.z)
        if x then vh.draw_as("marker") vh.draw_icon("screen", x, y, 0.028, c.on and 0x8BD3C5FF or 0x9BA7A3FF, 0x14181CCC) end
      end
    end
  end)

  -- ---------------------------------------------------------------------------------------------------------------- its pages in the panel
  function M.page(P, i)
    if not i then
      P.sub = #list == 0 and "None stands yet" or #list .. " in the world"
      P:row{kind = "button", text = "Set up a camera", on = function() R.leave(function() M.place() end) end}
      P:turn("They film when you come near", cfg.camsOn, function(v) cfg.camsOn = v end)
      P:turn("Show where they stand", cfg.showCams, function(v) cfg.showCams = v end)
      P:row{kind = "section", text = "Your cameras"}
      if #list == 0 then P:row{kind = "text", text = "Set one up at a corner, on a roof, beside the road. Drive past: it wakes, follows you and hands over to the next."} end
      for k, c in ipairs(list) do
        P:row{text = c.name, sub = string.format("%s, wakes within %d m", c.follow and "follows you" or "stands still", c.wake), right = c.on and (c.tele and "zoom" or c.mm .. " mm") or "off", open = "cameras/" .. k}
      end
      return
    end
    local c = list[i]
    if not c then return P:row{kind = "text", text = "This camera is gone."} end
    P.title = c.name
    P:turn("It films", c.on, function(v) c.on = v end)
    P:step("Wakes within", c.wake .. " m", function(way) c.wake = math.max(10, math.min(150, c.wake + way * 5)) end)
    P:turn("Follows you", c.follow, function(v) c.follow = v end)
    P:turn("Zooms to keep you as large", c.tele, function(v) c.tele = v end)
    if c.tele then P:step("Height of the picture at you", (c.size or 9) .. " m", function(way) c.size = math.max(3, math.min(30, (c.size or 9) + way)) end)
    else P:step("Lens", c.mm .. " mm", function(way)
      local at = 1
      for j, mm in ipairs(M.LENSES) do if mm <= c.mm then at = j end end
      c.mm = M.LENSES[math.max(1, math.min(#M.LENSES, at + way))]
    end) end
    P:row{kind = "button", text = "Look through it for 5 seconds", on = function() M.look(i) end}
    P:row{kind = "button", text = "Put it somewhere else", on = function() R.leave(function() M.place(i) end) end}
    P:row{kind = "button", text = "Name", right = c.name, on = function() R.ask("Name of the camera", c.name, function(t) if t ~= "" then c.name = t:sub(1, 40) R.save() end end, "cameras/" .. i) end}
    P:row{kind = "button", text = "Take it away", danger = true, confirm = "Take this camera away?", on = function() M.remove(i) R.open("cameras") end}
  end
  return M
end
