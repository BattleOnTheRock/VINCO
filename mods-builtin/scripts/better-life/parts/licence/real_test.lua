-- Licence and wallet in the real game.
--   the picture    could a picture of yourself be on the identity card? The game has no call for a small portrait of somebody, and its way to
--                  take a photo writes into its own gallery. So this is the menu's way: a camera of ours in front of your face and a picture of
--                  the screen. Nothing uses it yet: first somebody has to look at it (question 890)
--   the card       the picture taken with the button, and the card with it on the phone (question 897). In the release test it goes into a file of
--                  its own that is deleted afterwards: a picture of the player is neither shown nor touched
--   the ranger     comes to you, asks, looks at the paper and goes again (question 891)
--   the rod        does the game say that a rod is in your hand, and does the menu tell water from land (893 away from water, 894 beside it:
--                  the test looks for the bank itself and puts you there; a berth of the map lies in the water, there is no ground)
return function(T)
  local function file(name) return vh.read_file("better-life/parts/licence/" .. name) or vh.read_file("parts/licence/" .. name) or vh.read_file(name) end
  local K = load(file("eyes_test.lua"), "=eyes_test.lua")()(T, vh)
  local n = K.n
  K.real("for real: a picture for the identity card", function(me)
    local head, f = K.bone(me, "skel_head"), n("ENTITY::GET_ENTITY_FORWARD_VECTOR", me)
    if not T.ok("where the head is", head ~= nil and type(f) == "table", head and string.format("%.2f m over your middle", head.z - K.pos(me).z)) then return end
    local cam = n("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    T.later(function() n("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) n("CAM::DESTROY_CAM", cam, false) end)
    n("CAM::SET_CAM_ACTIVE", cam, true) n("CAM::SET_CAM_FOV", cam, 24.0)
    for _, shot in ipairs({{"from the front", 0.0}, {"a little from the side", 0.35}}) do
      local s = shot[2]
      local x, y = head.x + f.x * 1.3 + f.y * s, head.y + f.y * 1.3 - f.x * s
      head = K.bone(me, "skel_head") or head
      n("CAM::SET_CAM_COORD", cam, {x = x, y = y, z = head.z + 0.06}, false)
      n("CAM::POINT_CAM_AT_COORD", cam, {x = head.x, y = head.y, z = head.z + 0.05})
      n("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
      T.wait(500)
      local on, x2, y2 = vh.world_to_screen(head.x, head.y, head.z + 0.05)
      T.value("the face on the screen, " .. shot[1], string.format("%s, %s", tostring(on), tostring(x2 or y2)))
      T.shot("portrait " .. shot[1])
    end
    T.look("a picture for the identity card", "is the face whole, lit and in the middle? Hour " .. tostring(n("CLOCK::GET_CLOCK_HOURS")))
  end)
  local ROD = 0xCCCA787D
  local function hand(ped)                        -- three ways to ask what is in a hand
    local thing = n("WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX", ped, 0)
    local key = K.there(thing) and vh.model_key(thing)
    return vh.weapon(ped), key and tostring(vh.model_name(key) or string.format("0x%X", key)) or "nothing", n("WEAPON::HAS_PED_GOT_WEAPON", ped, ROD, 0, false) == true
  end
  local function told(what, ped)
    local w, thing, has = hand(ped)
    T.value(what, string.format("vh.weapon %s, thing %s, owned %s", math.type(w) == "integer" and string.format("0x%08X", w & 0xFFFFFFFF) or tostring(w), thing, tostring(has)))
    return math.type(w) == "integer" and w & 0xFFFFFFFF == ROD, thing:lower():find("fishingrod", 1, true) ~= nil
  end
  -- Where you can stand with water beside you: {x, y, z, h}, and how many places were looked at. water(x, y) and ground(x, y) -> height or nil,
  -- free(p) -> may you stand there. Water counts only over a bed that was read: over ground that is not loaded everything would be sea.
  local function bank(at, most, water, ground, free)
    local looked = 0
    for far = 6, most, 6 do
      for i = 0, 15 do
        local a = i * math.pi / 8
        local cx, cy = math.cos(a), math.sin(a)
        local wet = water(at.x + cx * far, at.y + cy * far)
        looked = looked + 1
        if wet and ground(at.x + cx * far, at.y + cy * far) then
          for back = 3, 12, 3 do
            local x, y = at.x + cx * (far - back), at.y + cy * (far - back)
            local z = not water(x, y) and ground(x, y)
            if z and z > wet + 0.1 and z < wet + 4 and free({x = x, y = y, z = z}) then return {x = x, y = y, z = z, h = math.atan(-cx, cy)}, looked end
          end
        end
      end
    end
    return nil, looked
  end
  local function checkBank()                      -- a shore 30 m to the east, and nothing loaded from 60 m to the west on
    local function water(x) return (x > 30 or x < -60) and 0.0 or nil end
    local function ground(x) if x < -60 then return nil end return x > 30 and -3.0 or 1.5 end
    local p = bank({x = 0, y = 0, z = 1.5}, 120, water, ground, function() return true end)
    T.ok("a bank is found, on land and close to the water", p ~= nil and p.x <= 30 and p.x > 15 and p.z == 1.5, p and string.format("%.1f, %.1f", p.x, p.y))
    T.ok("ground that is not loaded is no water", bank({x = -50, y = 0, z = 1.5}, 40, water, ground, function() return true end) == nil)
  end
  local function toBank(me)                       -- you at the next bank; K.real takes you back afterwards
    local at = K.pos(me)
    local function ground(x, y) local r = vh.ray({x = x, y = y, z = at.z + 12}, {x = x, y = y, z = at.z - 40}, {what = "world"}) return r and r.z or nil end
    local function water(x, y) return vh.water_at({x = x, y = y, z = at.z}) end
    local function free(p) return n("MISC::IS_POSITION_OCCUPIED", {x = p.x, y = p.y, z = p.z + 1.0}, 0.8, false, true, true, false, false, nil, false) ~= true end
    local p, looked
    T.till(12000, function() p, looked = bank(at, 120, water, ground, free) return p ~= nil end)      -- the ground further off is loaded a little later
    if not p then return nil, looked .. " places looked at, up to 120 m" end
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = p.x, y = p.y, z = p.z + 1.0}, false, false, false, 0.0) n("ENTITY::SET_ENTITY_HEADING", me, p.h)
    T.wait(1500)
    return p, string.format("%.1f, %.1f, %.1f, %.0f m from where you were", p.x, p.y, p.z, K.far(p, at))
  end
  local PLACE = {[true] = {x = -271.5, y = 975.0}, [false] = {x = -816.0, y = 4358.4}}      -- of the questions 894 and 893 (probe/rounds.txt)
  local function rodCase(me, water)
    local W = T.need("H").water
    local there = K.far(K.pos(me), PLACE[water]) < 60      -- else the whole test of this mod runs somewhere: then it is no fault that a place is dry
    local name = water and "for real: a rod beside water" or "for real: a rod away from water"
    if vh.has("water_at") then
      if water then
        local p, how = toBank(me)
        T.value("the bank", how)
        if not p then
          if there then T.ok("a bank is found", false, how) return end
          return T.skip(name, "no water near here: " .. how)
        end
      elseif not there and W.near(me) ~= false then return T.skip(name, "there is water near here") end
    end
    if T.game("this menu can look for water", vh.has("water_at")) then
      local near, far = W.near(me)
      T.game(water and "water is found beside you" or "no water is found here", near == water, tostring(near) .. ", " .. tostring(far))
    end
    local was = vh.weapon(me)
    T.later(function() if K.alive(K.me()) then n("WEAPON::SET_CURRENT_PED_WEAPON", K.me(), was or 0x5595784F, true, 0, false, false, 0) end end)
    told("before", me)
    if n("WEAPON::HAS_PED_GOT_WEAPON", me, ROD, 0, false) ~= true then T.value("a rod is handed to you, it stays with you", tostring(vh.give_weapon(me, ROD))) T.wait(1500) end
    n("WEAPON::SET_CURRENT_PED_WEAPON", me, ROD, true, 0, false, false, 0)
    local by, thing
    T.till(6000, function() by = vh.weapon(me) return math.type(by) == "integer" and by & 0xFFFFFFFF == ROD end)
    T.wait(1500)
    by, thing = told("with the rod", me)
    K.shot(me, water and "a rod beside water" or "a rod without water")
    T.game("the game says that a rod is in your hand", by, "by the thing in the hand: " .. tostring(thing))
    T.ok("and the mod counts it as fishing", W.fishing(me, vh.ticks()) == by)
    n("WEAPON::SET_CURRENT_PED_WEAPON", me, 0x5595784F, true, 0, false, false, 0)
    T.wait(2500)
    T.game("put away it says so too", not (told("put away", me)))
  end
  K.real("for real: a rod away from water", function(me) rodCase(me, false) end)
  K.real("for real: a rod beside water", function(me) rodCase(me, true) end, checkBank)
  -- The mod knows who is played from its first look on, two seconds after it was switched on: a test that is quicker found nobody (891 on
  -- 2026-12-30). And in the test of the whole mod the case before had switched the part off: then nobody ever looks.
  local function awake()
    local from = vh.ticks()
    local function known() local ok, H = pcall(T.need, "H") return ok and H and H.my() ~= nil and H or nil end
    local H
    if not T.till(6000, function() H = known() return H ~= nil end) then
      T.value("the part was off, switched on for this case", vh.ticks() - from .. " ms")
      T.part("licence", true)
      T.till(8000, function() H = known() return H ~= nil end)
    end
    local ped = K.me()
    return H, string.format("after %d ms, who: %s, model: %s", vh.ticks() - from, H and tostring(H.who()) or "nobody", tostring(vh.model_name(vh.model_key(ped) or 0)))
  end
  K.real("for real: the picture on the identity card", function(me)
    local H, how = awake()
    if not T.ok("somebody is played", H ~= nil, how) then return end
    local F = H.portrait
    if not T.game("this menu can take one", F.can()) then return end
    local why = F.whyNot()
    if not T.ok("it can be taken now", why == nil, why) then return end
    T.later(function() F.seen = nil F.stop() end)
    local who = F.whose()
    T.ok("none before", vh.face_picture(who) == "none")
    local light
    F.seen = function(is, no) light = tostring(no or is) T.shot("the scene of the picture") end
    T.mark()
    F.take()
    T.till(60000, function() return not F.busy() end)
    T.value("what came of it", tostring(F.last) .. ", the menu: " .. tostring(light))
    if not T.game("there is a picture", vh.face_picture(who) == "there", T.notices()) then return end
    T.ok("the wall is gone, the camera is yours", T.need("wall", "=portrait") == nil and n("CAM::IS_GAMEPLAY_CAM_RENDERING") == true)
    T.wait(1500)
    local open, own = false, T.need("_ENV").vh      -- the part's own: it knows its app by the short name
    if T.tap("K") then T.till(8000, function() open = own.phone_open("wallet", "id") == true return open end) end
    if T.game("the card on the phone", open, "K brings your phone apps") then
      T.wait(1500) T.shot("the identity card")
      T.look("the identity card", "your face from the front, the ground plain, and Placeholder to be read on it?")
      T.tap("K") T.wait(1200)
    end
    F.delete()
    T.ok("deleted", vh.face_picture(who) == "none")
  end)
  K.real("for real: the ranger looks at your licence", function(me)
    local H, how = awake()
    if not T.ok("somebody is played", H ~= nil, how) then return end
    local W = H.water
    local o = H.papers.own()
    local was = vh.json.encode(o)
    T.later(function() T.need("my").own = vh.json.decode(was) H.save() end)
    o.fishing, o.water = {since = o.days, left = 20, card = "here"}, {}
    T.mark()
    vh.after(0, function() W.visit(false) end)
    if not T.game("somebody comes and asks", T.till(20000, function() return T.panel() ~= nil end) == true, T.notices()) then return W.stop() end
    local v = W.now()
    T.value("how near they stand", v and v.q and string.format("%.1f m", K.far(K.pos(me), K.pos(v.q.ped))) or "-")
    if v and v.q then K.shot(v.q.ped, "the ranger asks") end
    T.answer("show") T.wait(500)
    T.ok("a good word, nothing to pay", T.told("All in order"), T.notices())
    T.ok("and they are gone again", W.now() == nil)
  end)
end
