-- Licence and wallet, the picture on the identity card: a placeholder, and the card says so on it (asked for by the user on 2026-12-30).
-- In testing: nothing of it has been seen in the game yet.
--   when     only after the player chose it: on the page of the card in the wallet, or on the page of this part. Lucia and Jason, one each
--   how      a plain wall of the game stands behind you for the moment, a soft light comes from the front, a camera of ours looks at your face,
--            and the menu copies the piece round it (vh.face_picture). It looks itself whether the ground came out plain: else there is no
--            picture, the card keeps its sign and you read why. Too dark or too bright: once more with another light. The menu is asked
--            first: it puts the phone and itself away and waits until your head is large in the picture
--   after    wall, light and camera go again, however it ends. The picture stays on this PC; this part never gets it
-- H: {S, n, who, changed, log}

return function(vh, S, H)
  local M = {}
  -- Seen in the game on 2026-12-30: the first is drawn from one side only and has to be turned round, the second is plain on both and stands on feet
  local WALLS = {{"prop_am_whiteboard_01a", math.pi}, {"prop_am_whiteboard_02a", 0}}
  local AWAY, LENS, BEHIND = 1.3, 24.0, 0.45      -- m from the head to the camera, its angle, m from the head to the wall
  local LIGHT, STEP, TRIES = 2500, 2.5, 4         -- 1,000 is to be seen by day, 30,000 lights a whole room (measured)
  local run, wall                                 -- the one that runs; the thing behind you
  local function n(name, ...) return H.n(name, ...) end
  local function say(text) vh.notify("Citizens' office: " .. text) end

  function M.can() return vh.has("face_picture") and vh.has("hold_camera") and vh.has("hold_lights") and vh.has("model_size") end
  function M.whose() local who = H.who() return (who == "lucia" or who == "jason") and who or nil end      -- also for `face` of the card
  function M.there() local who = M.whose() return who ~= nil and M.can() and vh.face_picture(who) == "there" end
  function M.word() return M.there() and "a placeholder" or "none" end

  local function clear()                          -- as it was before, at once
    if wall then local e = wall wall = nil if S.there(e) then vh.delete(e) end end
    if run then
      run = nil vh.hold_lights({}) vh.hold_camera(nil)
      local me = S.me()
      if me then n("PED::SET_PED_CAN_PLAY_AMBIENT_ANIMS", me, true) n("TASK::CLEAR_PED_TASKS", me, true, false) end
    end
  end
  M.stop = clear
  local function head(me)
    local b = n("PED::GET_PED_BONE_COORDS", me, vh.joaat("skel_head"), {x = 0.0, y = 0.0, z = 0.0})
    return type(b) == "table" and (math.abs(b.x) > 0.01 or math.abs(b.y) > 0.01) and b or nil
  end
  -- Is a hand at the face? The figure scratches its chin or shades its eyes by itself (both were on the first pictures, 2026-12-30)
  local function hand(me)
    local h = head(me)
    for _, bone in ipairs({"skel_l_hand", "skel_r_hand"}) do
      local b = h and n("PED::GET_PED_BONE_COORDS", me, vh.joaat(bone), {x = 0.0, y = 0.0, z = 0.0})
      if type(b) == "table" and (b.x - h.x) ^ 2 + (b.y - h.y) ^ 2 + (b.z - h.z) ^ 2 < 0.45 ^ 2 then return true end
    end
    return false
  end
  local function calm(me)                         -- the hands down at once: the movement of its own is broken off
    n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", me, true, false)
    n("PED::SET_PED_CAN_PLAY_AMBIENT_ANIMS", me, false)
    n("TASK::TASK_STAND_STILL", me, 40000)
  end
  function M.whyNot()                             -- nil, or why there can be none now
    if not M.can() then return "this menu cannot take one yet" end
    if run then return "one is being taken" end
    if not M.whose() then return "only Lucia and Jason have one" end
    local why = S.whyNot()
    if why then return why:sub(1, 1):lower() .. why:sub(2) end
    local me = S.me()
    if S.car(me) or n("PED::IS_PED_ON_FOOT", me) ~= true or n("ENTITY::GET_ENTITY_SPEED", me) > 0.3 then return "stand still on your feet" end
    local worn = vh.outfit(me)
    if worn and worn.mask then return "take off your mask first" end
  end
  -- Where a wall of this size stands: its wide side towards you, its middle at the height of your head. low, high: its corners from its middle.
  function M.place(at, h, low, high, round)       -- round: how far its good side is turned away from you
    local wide, deep, tall = high.x - low.x, high.y - low.y, high.z - low.z
    local turn = h
    if deep > wide then wide, deep, turn = deep, wide, h + math.pi / 2 end
    turn = turn + (round or 0)
    if wide < 0.9 or tall < 0.8 or deep > 3 then return nil end
    local fx, fy = -math.sin(h), math.cos(h)
    local cx, cy = (low.x + high.x) / 2, (low.y + high.y) / 2      -- its middle need not be the middle of its box
    local mx, my = cx * math.cos(turn) - cy * math.sin(turn), cx * math.sin(turn) + cy * math.cos(turn)
    local back = BEHIND + deep / 2
    return {x = at.x - fx * back - mx, y = at.y - fy * back - my, z = at.z - (low.z + high.z) / 2}, turn, deep
  end
  local function stand(at, h)                     -- the wall, or nil and why
    for _, w in ipairs(WALLS) do
      local name, round = w[1], w[2]
      local key = vh.find_model(name)
      local low, high
      if key then low, high = vh.model_size(key) end
      local p, turn, deep = nil, nil, nil
      if low then p, turn, deep = M.place(at, h, low, high, round) end
      if p then
        local fx, fy = -math.sin(h), math.cos(h)
        local back = BEHIND + 0.1                 -- a house so near behind you would stand in front of our wall
        if vh.ray(at, {x = at.x - fx * back, y = at.y - fy * back, z = at.z}, {ignore = S.me(), what = "all"}) then return nil, "there is no room behind you" end
        local e = vh.spawn_object(key, p)
        if e and e ~= 0 then
          wall = e
          if not run then clear() return nil, "it was broken off" end      -- the part ended while the game made it
          n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
          n("ENTITY::SET_ENTITY_COLLISION", e, false, false, false)
          n("ENTITY::SET_ENTITY_HEADING", e, turn)
          n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", e, p, false, false, false, 0.0)
          H.log("portrait: %s, %.2f m deep", name, deep)
          return e
        end
      end
    end
    return nil, "the wall behind you could not be put up"
  end
  local function shine(at, h, power)              -- two lights beside the camera, a little higher: no hard shadow in the face
    local fx, fy = -math.sin(h), math.cos(h)
    local list = {}
    for i, side in ipairs({-0.55, 0.55}) do
      list[i] = {x = at.x + fx * 1.1 + fy * side, y = at.y + fy * 1.1 - fx * side, z = at.z + 0.3, r = 255, g = 250, b = 242, range = 5, intensity = math.min(100000, power / 2)}
    end
    return vh.hold_lights(list, 500)
  end
  local function once(who, me)                    -- true, or false and why
    local my = {}
    run = my
    local h, at = n("ENTITY::GET_ENTITY_HEADING", me), head(me)
    if not at then return false, "the game does not say where your head is" end
    local fx, fy = -math.sin(h), math.cos(h)
    local eye = {x = at.x + fx * AWAY, y = at.y + fy * AWAY, z = at.z + 0.04}
    if vh.ray(at, eye, {ignore = me, what = "all"}) then return false, "something stands in front of you" end
    local is, why = vh.face_picture(who, "take")
    if is ~= "busy" then return false, why or "the menu took none" end
    n("PED::SET_PED_CAN_PLAY_AMBIENT_ANIMS", me, false)
    n("TASK::TASK_STAND_STILL", me, 40000)
    vh.wait(1200)                                 -- the phone goes into the pocket, and the menu away
    if run ~= my then return false, "it was broken off" end
    for i = 1, 50 do                              -- 5 s at most
      if not hand(me) then break end
      if i % 10 == 1 then calm(me) end
      vh.wait(100)
      if run ~= my then return false, "it was broken off" end
    end
    at = head(me) or at
    local e, no = stand(at, h)
    if not e then return false, no end
    local power, shown = LIGHT, nil
    local function hold()                         -- camera and light for the next half second; false: it has to end
      if run ~= my or S.whyNot() or S.me() ~= me then return false end
      local c = vh.hold_camera({x = eye.x, y = eye.y, z = eye.z, pitch = 0.0, yaw = h + math.pi, lens = LENS, move = false, turn = false}, 500)
      shown = c and c.shown
      shine(at, h, power)
      return c ~= nil
    end
    local function wait(ms, enough)
      local to = vh.ticks() + ms
      repeat
        if not hold() then return false end
        vh.wait(60)
      until vh.ticks() > to or enough and enough()
      return true
    end
    if not wait(4000, function() return shown end) or not shown then return false, "the game gave no camera" end
    local try, hands = 1, 0
    while try <= TRIES do
      if try > 1 or hands > 0 then
        if not wait(700) then return false, "it was broken off" end      -- the eye of the game gets used to the light
        is, why = vh.face_picture(who, "take")
      end
      if is == "busy" and not wait(16000, function() is, why = vh.face_picture(who) return is ~= "busy" end) then return false, "it was broken off" end
      H.log("portrait: try %d with light %d, %d with a hand: %s", try, math.floor(power), hands, tostring(why or is))
      if why == "it is too dark" then power, try = power * STEP, try + 1 elseif why == "it is too bright" then power, try = power / STEP, try + 1
      elseif is == "there" and hand(me) and hands < 5 then
        hands = hands + 1
        H.log("portrait: a hand was at the face: once more")
        calm(me)
        wait(3000, function() return not hand(me) end)
      else break end
    end
    if M.seen then M.seen(is, why) hold() end     -- for the test: the scene is still there
    return is == "there" and why == nil, why or "it was broken off"
  end
  function M.take()
    local why = M.whyNot()
    if why then say("no picture, " .. why) return false end
    local who, me = M.whose(), S.me()
    run = {}
    vh.after(0, function()
      local ok, good, no = pcall(once, who, me)
      clear()
      if not ok then H.log("portrait: %s", tostring(good)) good, no = false, "something went wrong" end
      M.last = good and "good" or no
      if good then say("your picture is on the card, as a placeholder") else say("no picture, " .. tostring(no)) end
      H.changed()
    end)
    return true
  end
  function M.busy() return run ~= nil end
  function M.delete()
    local who = M.whose()
    if not who or not M.can() then return end
    vh.face_picture(who, "delete")
    say("the picture is deleted")
    H.changed()
  end
  return M
end
