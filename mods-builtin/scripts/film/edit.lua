-- Film: from the first point to the finished take. One session at a time; it begins only when the player asks for it.
--   set      vh.hold_camera: the player flies, stands still meanwhile, and the keys do not reach the game
--   show     vh.play_camera: the same camera goes along the ride; the menu works out every picture, not this file
--   count    the camera waits at the first point, "3, 2, 1"
--   take     a moment black, the ride with nothing on the screen or with what cfg.shows keeps there, a moment black
-- It ends with Escape, Backspace or B, and by itself: hurt, dead, wanted, a mission, a scene, a load, the menu. Whatever was borrowed goes back
-- through back(), and the camera by itself as soon as this file does not ask for it any more.
return function(vh, C)
  local M, LIMIT, cfg = {}, C.LIMIT, C.cfg
  local n = vh.native
  local s                                         -- the session
  local K = {ESC = 0x1B, BACK = 0x08, TAB = 0x09, CTRL = 0x11, LEFT = 0x25, UP = 0x26, RIGHT = 0x27, DOWN = 0x28, DEL = 0x2E,
             E = 0x45, F = 0x46, G = 0x47, H = 0x48, P = 0x50, R = 0x52, Z = 0x5A}
  local P = {A = 0xC3, B = 0xC4, X = 0xC5, Y = 0xC6, RB = 0xC7, UP = 0xCB, DOWN = 0xCC, LEFT = 0xCD, RIGHT = 0xCE, MENU = 0xCF, LS = 0xD1, RS = 0xD2}
  local FIELDS = {"Time to the next point", "Lens", "Pace of the world", "The whole ride"}
  local PACES = {0.25, 0.35, 0.5, 0.75, 1.0}
  local UNDO, BLACK = 100, 300
  local function black() return cfg.shows > 1 and 800 or BLACK end      -- the displays need a moment to come back behind it
  M.PACES = PACES
  local function copy(list) local out = {} for i, p in ipairs(list) do local q = {} for k, v in pairs(p) do q[k] = v end out[i] = q end return out end
  function M.session() return s end
  function M.riding() local c = vh.play_camera(true, 500) return c end      -- the ride as the menu sees it; nil: none. Only this file may ask, the camera is lent to it
  function M.sum(points) local ms = 0 for i = 1, #points - 1 do ms = ms + points[i].ms end return ms end

  -- ------------------------------------------------------------------------------------------- the points: no call of the game
  function M.scale(points, want)                  -- the whole ride to so many ms; every point goes along
    local sum = M.sum(points)
    if #points < 2 or sum <= 0 then return end
    want = math.max(1000, 100 * (#points - 1), math.min(60000, want))
    local left, rest = want, sum
    for i = 1, #points - 1 do
      local after = #points - 1 - i
      local ms = i == #points - 1 and left or math.floor(points[i].ms * left / rest + 0.5)
      rest, points[i].ms = rest - points[i].ms, math.max(100, math.min(left - 100 * after, ms))
      left = left - points[i].ms
    end
  end
  local function keep()                           -- before a change: so it can be undone
    s.undo[#s.undo + 1] = {points = copy(s.points), sel = s.sel}
    if #s.undo > UNDO then table.remove(s.undo, 1) end
    s.way = nil
  end
  function M.undo()
    local u = table.remove(s.undo)
    if not u then return "Nothing to undo" end
    s.points, s.sel, s.way = u.points, u.sel, nil
  end
  function M.add()                                -- a point where the camera is now, behind the chosen one
    if #s.points >= LIMIT.points then return "No more than " .. LIMIT.points .. " points" end
    local room = 60000 - M.sum(s.points)
    if #s.points > 0 and room < 100 then return "A ride takes 60 seconds at most" end
    keep()
    local e = s.eye
    local at = math.min(s.sel, #s.points) + 1
    local before = s.points[at - 1]
    local p = {x = e.x, y = e.y, z = e.z, pitch = e.pitch, yaw = e.yaw, lens = s.lens, world = before and before.world or 1.0, ms = 2000}
    if before and at <= #s.points then            -- between two: they share the time
      p.ms = math.max(100, math.floor(before.ms / 2))
      before.ms = math.max(100, before.ms - p.ms)
    elseif before then before.ms = math.max(100, math.min(before.ms, room)) end
    table.insert(s.points, at, p)
    s.sel = at
  end
  function M.move()                               -- the chosen point comes here
    local p = s.points[s.sel]
    if not p then return "No point yet" end
    keep()
    p = s.points[s.sel]
    p.x, p.y, p.z, p.pitch, p.yaw, p.lens = s.eye.x, s.eye.y, s.eye.z, s.eye.pitch, s.eye.yaw, s.lens
  end
  function M.drop()
    if not s.points[s.sel] then return "No point yet" end
    keep()
    local gone, last = s.points[s.sel], s.sel == #s.points
    local before = s.points[s.sel - 1]
    if before and not last then before.ms = math.min(60000, before.ms + gone.ms) end
    table.remove(s.points, s.sel)
    s.sel = math.max(math.min(1, #s.points), math.min(s.sel, #s.points))
  end
  function M.change(by, first)                    -- the value of the chosen point, one step; first: the key was pressed, not held
    local p = s.points[s.sel]
    if s.field == 2 then
      s.lens = math.max(10.0, math.min(120.0, s.lens + by))
      if p then if first then keep() p = s.points[s.sel] end p.lens = s.lens s.way = nil end
      s.go = {x = s.eye.x, y = s.eye.y, z = s.eye.z, pitch = s.eye.pitch, yaw = s.eye.yaw}      -- seen at once, from where you are
      return
    end
    if not p then return "No point yet" end
    if s.field == 3 then
      local at = 1
      for i, v in ipairs(PACES) do if math.abs(v - p.world) < math.abs(PACES[at] - p.world) then at = i end end
      local to = math.max(1, math.min(#PACES, at + by))
      if to ~= at then keep() s.points[s.sel].world = PACES[to] end
      return
    end
    if #s.points < 2 then return "A ride needs two points" end
    if s.field == 1 and s.sel == #s.points then return "The last point is the end" end
    if first then keep() p = s.points[s.sel] end
    if s.field == 1 then p.ms = math.max(100, math.min(p.ms + 60000 - M.sum(s.points), p.ms + by * 100))
    else M.scale(s.points, M.sum(s.points) + by * 500) end
    s.way = nil
  end

  -- ------------------------------------------------------------------------------------------- beginning, borrowing, giving back
  local function me() local p = n("PLAYER::PLAYER_PED_ID") if p and n("ENTITY::DOES_ENTITY_EXIST", p) then return p end end
  local function phoneUp(ped)                     -- the same question as in Home and sleep
    local ok, state = pcall(n, "_UNNAMED::_0xA0567FFC02A30D36", ped)
    return ok and math.type(state) == "integer" and state >= 0
  end
  local STOPS = {loading = "a load", film = "a scene", pause = "the pause menu", shop = "a shop", dead = "you are hurt", arrested = "the police are after you", prison = "you are in prison", mission = "a mission"}
  local function edge(ped, now)                   -- a disturbance -> why
    if vh.mission() ~= false then return "a mission" end      -- "do not know" counts as one
    local scene = vh.scene()
    if scene then s.unknown = nil else s.unknown = s.unknown or now if now - s.unknown > 1500 then return "the game does not say what goes on" end end
    if STOPS[scene] and not (scene == "shop" and M.modsWindow()) then return STOPS[scene] end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 1) ~= 0 then return "the police are after you" end
    local health = n("ENTITY::GET_ENTITY_HEALTH", ped) or 0
    if n("ENTITY::IS_ENTITY_DEAD", ped) == true or health < (s.health or 0) - 0.5 then return "you are hurt" end
    s.health = health
    if cfg.shows < 3 and phoneUp(ped) then return "your phone" end
  end
  function M.modsWindow()                         -- the window of a mod counts as a shop. When everything is to be seen it may stay; a shop of the game may not
    if cfg.shows < 3 or not vh.has("game_screens") then return false end
    local open = vh.game_screens()
    if type(open) ~= "table" then return false end
    for _, name in ipairs(open) do if name ~= "cellphone" then return false end end
    return true
  end
  function M.whyNot()
    if s then return "You are filming already" end
    if not (vh.has("play_camera") and vh.has("hold_camera") and vh.has("camera_path")) then return "This needs a newer VINCØ" end
    local ped = me()
    if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) == true then return "Not just now" end
    if vh.mission() ~= false then return "Not during a mission" end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 1) ~= 0 then return "Not while the police are after you" end
    if cfg.shows < 3 and phoneUp(ped) then return "Put your phone away first" end
    if (n("ENTITY::GET_ENTITY_SPEED", ped) or 0) > 1.5 then return "Stand still first" end
  end
  local CLOCK = {"Time & weather", "Stop the clock"}
  local mode                                      -- since when another mod runs a mode with a clock of its own
  vh.on("mode_on", function(_, v) if type(v) == "table" then mode = v.on == true and vh.ticks() or nil end end)
  local function still()                          -- clock and weather stay as they are, if nobody holds them already
    if not cfg.still or s.lent or mode and vh.ticks() - mode < 3600000 then return end      -- Outbreak holds clock and weather itself while it runs
    s.lent = {}
    local ok, on = vh.row_state(CLOCK[1], CLOCK[2])
    if ok and on == false and vh.row(CLOCK[1], CLOCK[2], true) then s.lent.clock = true end
    local held, stays = vh.row_state(CLOCK[1], "Weather stays like this")
    local sky = vh.weather()
    if held and stays == false and sky and sky.hash and not sky.next then      -- while another weather comes it would leap
      n("MISC::SET_WEATHER_TYPE", sky.hash, true, true, false, 0.0, 2, false)
      s.lent.sky = true
    end
    vh.store.set("cfg.lent", {clock = s.lent.clock, sky = s.lent.sky})      -- should the game close now, the next start gives it back
  end
  local function release(lent)
    if lent.clock then vh.row(CLOCK[1], CLOCK[2], false) end
    if lent.sky then n("MISC::CLEAR_WEATHER_TYPE_PERSIST") end
    vh.store.delete("cfg.lent")
  end
  function M.release()                            -- what an earlier run could not give back
    local lent = vh.store.get("cfg.lent", nil)
    if type(lent) == "table" and not (s and s.lent) then release(lent) end
  end
  local function clean() local ok, on = vh.row_state("View", "Clean recording mode") return ok and on == true end
  local function light() if s.dark then s.dark = nil vh.dim(0, 0) end end
  local function back()                           -- after a take, or in the middle of one
    light()
    C.signal("off", s.whole) s.whole = nil
    if s.lent then local lent = s.lent s.lent = nil release(lent) end
  end
  function M.stop(why, quick)                     -- why: words for the player, or nil. quick: nobody waits for a key
    if not s or s.leaving then return end
    back()
    C.keep(copy(s.points))
    if quick then s = nil vh.hold_camera(nil) else s.leaving, s.mode = vh.ticks(), "set" end      -- the key goes up before the game hears keys again
    if why then C.tell("Film: " .. vh.translate("ended") .. " - " .. vh.translate(why)) end
  end
  function M.begin(points)                        -- -> why not
    local why = M.whyNot()
    if why then return why end
    local ped = me()
    local at = n("ENTITY::GET_ENTITY_COORDS", ped, true)
    points = copy(points or {})
    for _, p in ipairs(points) do
      local far = math.sqrt((p.x - at.x) ^ 2 + (p.y - at.y) ^ 2 + (p.z - at.z) ^ 2)
      if far > LIMIT.reach then return "Too far away: go to the place of this ride first" end
    end
    local turn = n("CAM::GET_GAMEPLAY_CAM_ROT", 2) or {x = 0, z = 0}
    local h = turn.z
    s = {mode = "set", points = points, sel = #points > 0 and 1 or 0, field = 1, undo = {}, lens = 50.0, quiet = true, since = vh.ticks(), down = {}, held = {},
         middle = {x = at.x, y = at.y, z = at.z}, health = n("ENTITY::GET_ENTITY_HEALTH", ped)}
    s.start = points[1] or {x = at.x + math.sin(h) * 3, y = at.y - math.cos(h) * 3, z = at.z + 1.0, pitch = -0.1, yaw = h, lens = 50.0}
    s.lens = s.start.lens
    vh.log("film: begins with " .. #points .. " points")
  end

  -- ------------------------------------------------------------------------------------------- the ride
  function M.ride(points)
    return {points = points, soft = cfg.soft, even = cfg.even, hand = cfg.hand / 100, bars = C.BARS[cfg.bars] or 0}
  end
  local function way()                            -- its places for the line, and when it is where; worked out anew after a change
    if not s.way or s.way.even ~= cfg.even or s.way.soft ~= cfg.soft then
      local w, why
      if #s.points >= 2 then w, why = vh.camera_path(M.ride(s.points), 80) end
      s.way = {even = cfg.even, soft = cfg.soft, path = w or nil, why = why}
    end
    return s.way
  end
  local function play(from, take)                 -- -> why not
    if #s.points < 2 then return "A ride needs two points" end
    local w = way()
    if not w.path then return w.why or "This ride does not work" end
    local ride = M.ride(s.points)
    ride.from, ride.quiet, ride.wait = from, take and not C.SHOWS[cfg.shows], take and black() or 0
    ride.shows = C.SHOWS[cfg.shows]               -- the preview shows the same, and how far it is
    local c, why = vh.play_camera(ride, 500)
    if not c then return why or "the camera is not free" end
    s.mode, s.took, s.over = take and "take" or "show", vh.ticks(), nil
  end
  function M.show() return play(s.sel < #s.points and math.max(1, s.sel) or 1, false) end
  local function take()
    s.dark = true
    vh.dim(1, 0)
    C.signal("on")
    local why = play(1, true)
    if why then back() s.mode, s.said = "set", {why, vh.ticks()} end
  end
  function M.take()                               -- the countdown -> why not
    if #s.points < 2 then return "A ride needs two points" end
    if not way().path then return s.way.why or "This ride does not work" end
    if cfg.shows > 1 and clean() then return "Clean recording mode is on: switch it off, or none of it is seen" end
    still()
    C.signal("ready")
    s.go = s.points[1]
    s.lens = s.go.lens
    s.mode, s.counts = "count", math.max(vh.ticks() + cfg.count * 1000, cfg.shows == 3 and C.told and C.told + 8000 or 0)      -- a word of ours is gone by then
  end
  local function toSet()                          -- the camera is the player's again, where the ride left it or at the chosen point
    s.mode, s.quiet, s.go = "set", true, s.points[s.sel] or s.start
    s.lens = s.go.lens or s.lens
  end

  -- ------------------------------------------------------------------------------------------- keys
  local USED = {}
  for _, c in pairs(K) do USED[#USED + 1] = c end
  for _, c in pairs(P) do USED[#USED + 1] = c end
  local function keys(now)
    local any = false
    for _, c in ipairs(USED) do
      local on = vh.key_down(c) == true
      any = any or on
      if s.quiet then on = false end              -- the key that began it is still down
      if on and not s.down[c] then s.down[c], s.held[c] = now, now + 350 elseif not on then s.down[c], s.held[c] = nil, nil end
    end
    if s.quiet and not any then s.quiet = false end
  end
  local function hit(now, ...) for _, c in ipairs({...}) do if s.down[c] == now then return true end end return false end
  local function again(now, c)
    if s.held[c] and now >= s.held[c] then s.held[c] = now + 60 return true end
    return s.down[c] == now
  end
  local function long(now)                        -- the pad's menu button, held
    local d = s.down[P.MENU]
    if d and now - d > 700 and s.menuAt ~= d then s.menuAt = d return true end
    return false
  end
  local function setting(now)                     -- -> what to tell the player
    if hit(now, K.TAB, P.Y) then s.field = s.field % #FIELDS + 1 end
    if vh.key_down(K.CTRL) and hit(now, K.Z) then return M.undo() end
    if hit(now, P.X) then                         -- once: delete. Twice: undo it
      local twice = s.xAt and now - s.xAt < 500
      s.xAt = not twice and now or nil
      if twice then return M.undo() end
      return M.drop()
    end
    if hit(now, K.E, P.A) then return M.add() end
    if hit(now, K.F, P.RS) then return M.move() end
    if hit(now, K.DEL) then return M.drop() end
    if hit(now, K.LEFT, P.LEFT) then s.sel = math.max(math.min(1, #s.points), s.sel - 1) end
    if hit(now, K.RIGHT, P.RIGHT) then s.sel = math.min(#s.points, s.sel + 1) end
    if hit(now, K.G, P.LS) and s.points[s.sel] then s.go = s.points[s.sel] s.lens = s.go.lens end
    if hit(now, K.H) then cfg.help = not cfg.help end
    for _, c in ipairs({K.UP, P.UP}) do if again(now, c) then return M.change(1, s.down[c] == now) end end
    for _, c in ipairs({K.DOWN, P.DOWN}) do if again(now, c) then return M.change(-1, s.down[c] == now) end end
    if hit(now, K.P, P.RB) then return M.show() end
    if hit(now, K.R) or long(now) then return M.take() end
  end

  -- ------------------------------------------------------------------------------------------- what stands on the screen while setting
  local WHITE, SOFT, MINT, AMBER = 0xF2F2F7FF, 0xB8BEC9FF, 0x8FF0D0FF, 0xFFD27AFF
  local HELP = {{"E", "Set a point here"}, {"F", "Move the chosen point here"}, {"G", "Go to the chosen point"}, {"Left, Right", "Choose a point"}, {"Tab", "Next value"}, {"Up, Down", "Change it"},
    {"Delete", "Delete the point"}, {"Ctrl+Z", "Undo"}, {"P", "Preview"}, {"R", "Record"}, {"H", "Hide the keys"}, {"Escape", "Done"}}
  local PADHELP = {{"A", "Set a point here"}, {"R3", "Move the chosen point here"}, {"L3", "Go to the chosen point"}, {"D-pad", "Choose a point, change its value"}, {"Y", "Next value"},
    {"X", "Delete the point"}, {"2 x X", "Undo"}, {"RB", "Preview"}, {"Menu, held", "Record"}, {"B", "Done"}}
  local function seconds(ms) return string.format("%.1f s", ms / 1000) end
  function M.value()                              -- the chosen value in words
    local p = s.points[s.sel]
    if s.field == 2 then return string.format("%.0f°", p and p.lens or s.lens) end
    if s.field == 4 then return seconds(M.sum(s.points)) end
    if not p then return "-" end
    if s.field == 3 then return string.format("x%.2f", p.world) end
    return s.sel == #s.points and "-" or seconds(p.ms)
  end
  local function bars()
    local wish = C.BARS[cfg.bars]
    if not wish then return end
    local high = (1 - (16 / 9) / wish) / 2        -- while setting only; in the ride the menu draws them for the real screen
    vh.draw_rect(0, 0, 1, high, 0x000000B0) vh.draw_rect(0, 1 - high, 1, high, 0x000000B0)
  end
  local function draw(now)
    local tr = vh.translate
    vh.draw_as("warning")
    bars()
    local w = way()
    if w.path then for _, q in ipairs(w.path.places) do
      local x, y = vh.world_to_screen(q.x, q.y, q.z)
      if x and x > 0 and x < 1 and y > 0 and y < 1 then vh.draw_rect(x - 0.001, y - 0.0018, 0.002, 0.0036, 0x8FF0D0C0) end
    end end
    for i, q in ipairs(s.points) do
      local x, y = vh.world_to_screen(q.x, q.y, q.z)
      if x and x > 0 and x < 1 and y > 0 and y < 1 then vh.draw_text(tostring(i), x, y - 0.014, i == s.sel and 0.034 or 0.022, i == s.sel and AMBER or WHITE, 1) end
    end
    vh.draw_rect(0.4985, 0.4975, 0.003, 0.005, 0xFFFFFFA0)
    vh.draw_rect(0.28, 0.845, 0.44, 0.125, 0x101418C8)
    local sum = M.sum(s.points)
    vh.draw_rect(0.30, 0.878, 0.40, 0.003, 0xFFFFFF50)
    for i = 1, #s.points do
      local x = 0.30 + 0.40 * (w.path and w.path.total > 0 and w.path.times[i] / w.path.total or (i - 1) / math.max(1, #s.points - 1))
      vh.draw_rect(x - 0.002, 0.872, 0.004, 0.015, i == s.sel and AMBER or MINT)
      if i == s.sel then vh.draw_text(tostring(i), x, 0.848, 0.018, AMBER, 1) end
    end
    vh.draw_text(#s.points .. " / " .. LIMIT.points, 0.30, 0.895, 0.015, SOFT, 0)
    vh.draw_text(seconds(sum), 0.70, 0.895, 0.015, SOFT, 2)
    if #s.points == 0 then vh.draw_text(tr("Fly to where the ride begins and press E"), 0.5, 0.903, 0.018, WHITE, 1)
    else vh.draw_text(tr(FIELDS[s.field]) .. "   " .. M.value(), 0.5, 0.903, 0.021, WHITE, 1) end
    if s.said and now - s.said[2] < 2500 then vh.draw_text(tr(s.said[1]), 0.5, 0.938, 0.016, AMBER, 1)
    elseif s.taken then vh.draw_text(tr("Recorded. R once more is the next take"), 0.5, 0.938, 0.016, MINT, 1) end
    if cfg.help then
      if vh.key_down(P.A) or vh.key_down(P.LEFT) or vh.key_down(P.RIGHT) then s.pad = true elseif vh.key_down(K.E) or vh.key_down(K.TAB) then s.pad = false end
      local list = s.pad and PADHELP or HELP
      vh.draw_rect(0.015, 0.28, 0.20, 0.026 * #list + 0.016, 0x101418B0)
      for i, l in ipairs(list) do
        vh.draw_text(l[1], 0.022, 0.262 + 0.026 * i, 0.014, MINT, 0) vh.draw_text(tr(l[2]), 0.090, 0.262 + 0.026 * i, 0.014, WHITE, 0)
      end
    end
  end

  -- ------------------------------------------------------------------------------------------- every picture
  local function hold(steers)
    local from = s.go or s.start
    return vh.hold_camera({x = from.x, y = from.y, z = from.z, pitch = from.pitch, yaw = from.yaw, lens = s.lens, middle = s.middle, reach = LIMIT.reach, speed = cfg.speed,
      move = steers, turn = steers, jump = s.go ~= nil}, 500)
  end
  function M.picture()
    if not s then return end
    local now = vh.ticks()
    if s.leaving then
      local any = false
      if now - s.leaving < 1000 then for _, c in ipairs({K.ESC, K.BACK, P.B, P.MENU}) do any = any or vh.key_down(c) end end
      if any and hold(false) then return end
      s = nil
      return vh.hold_camera(nil)
    end
    local ped = me()
    local why = not ped and "not just now" or edge(ped, now)
    if why then return M.stop(why) end
    keys(now)
    if s.mode == "show" or s.mode == "take" then
      local c, no = vh.play_camera(true, 500)
      if not c then return M.stop(no or "the camera is not free") end
      if s.mode == "take" then
        if s.dark and not s.over and c.shown and c.at > 0 then light() end      -- the black is over when the ride begins to move
        if hit(now, K.R) or long(now) then back() return toSet() end
      end
      if hit(now, K.ESC, K.BACK, P.B) or s.mode == "show" and hit(now, K.P, P.RB) then back() return toSet() end
      if c.done then
        if s.mode == "show" then if now - (s.over or now) > 400 then s.over = nil return toSet() end s.over = s.over or now return end
        if not s.dark then s.dark, s.over = true, now vh.dim(1, 0) end      -- the black at the end
        if now - (s.over or now) >= BLACK then s.over, s.taken, s.whole = nil, (s.taken or 0) + 1, true C.took() back() return toSet() end
      elseif s.mode == "show" then
        vh.draw_as("warning")
        vh.draw_text(vh.translate("Preview") .. "  " .. seconds(c.at) .. " / " .. seconds(c.total), 0.5, 0.03, 0.018, WHITE, 1)
      end
      if not c.shown and now - s.took > 5000 then return M.stop("the camera does not come") end
      return
    end
    local c, no = hold(s.mode == "set")
    if not c then return M.stop(no or "the camera is not free") end
    s.go = nil
    if not c.shown then if now - s.since > 5000 and not s.shown then M.stop("the camera does not come") end return end
    s.shown, s.eye = true, {x = c.x, y = c.y, z = c.z, pitch = c.pitch, yaw = c.yaw}
    if s.mode == "count" then
      if hit(now, K.ESC, K.BACK, P.B, K.R) or long(now) then back() return toSet() end
      if now >= s.counts then return take() end
      vh.draw_as("warning")
      bars()
      vh.draw_text(tostring(math.ceil((s.counts - now) / 1000)), 0.5, 0.38, 0.16, WHITE, 1)
      return
    end
    if hit(now, K.ESC, K.BACK, P.B) then return M.stop() end
    local say = setting(now)
    if say then s.said = {say, now} end
    if s and s.mode == "set" and not s.leaving then draw(now) end
  end
  vh.on_frame(M.picture)
  vh.on("player_died", function() M.stop("you are hurt", true) end)
  vh.on("player_spawned", function() if s then s.leaving = nil M.stop("a load", true) end end)
  vh.on("menu_opened", function() if s and not s.leaving then M.stop("the menu is open", true) end end)
  vh.on_stop(function() if s then s.leaving = nil M.stop(nil, true) end end)
  return M
end
