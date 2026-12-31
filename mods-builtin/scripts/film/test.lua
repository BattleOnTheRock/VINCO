-- Test of Film (docs/mod-tests.md): points, the preview, a take with everything it borrows and gives back, what ends it, files of strangers.
-- The camera is made up here, the way of a ride as well: straight lines are enough. The last case rides once for real, in the game only.
local E, cfg, share, shots, rides = T.need("E"), T.need("cfg"), T.need("share"), T.need("shots"), T.need("rides")
local ESC, KEY = 0x1B, {E = 0x45, F = 0x46, P = 0x50, R = 0x52, Z = 0x5A, CTRL = 0x11, TAB = 0x09, UP = 0x26, DOWN = 0x28, LEFT = 0x25, RIGHT = 0x27, DEL = 0x2E}
local w
local function world()
  w = {down = {}, wanted = 0, health = 100.0, mission = false, scene = "walk", phone = -1, held = 0, back = 0, dims = {}, rows = {["Stop the clock"] = false, ["Weather stays like this"] = false}, weather = {hash = 77, name = "CLEAR"}, sets = 0, clears = 0}
  T.fake("ENTITY::DOES_ENTITY_EXIST", true) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("ENTITY::GET_ENTITY_SPEED", 0.0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = 100.0, y = 200.0, z = 10.0} end)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return w.health end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.wanted end)
  T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0.0, y = 0.0, z = 0.0} end)
  T.fake("_UNNAMED::_0xA0567FFC02A30D36", function() return w.phone end)
  T.fake("MISC::SET_WEATHER_TYPE", function() w.sets = w.sets + 1 end) T.fake("MISC::CLEAR_WEATHER_TYPE_PERSIST", function() w.clears = w.clears + 1 end)
  T.fakeVh("has", function() return true end)
  T.fakeVh("mission", function() return w.mission end) T.fakeVh("scene", function() return w.scene, "foot" end)
  T.fakeVh("weather", function() return w.weather end)
  T.fakeVh("row_state", function(_, label) return w.rows[label] ~= nil, w.rows[label] end)
  T.fakeVh("row", function(_, label, on) w.rows[label] = on return true, on end)
  T.fakeVh("dim", function(alpha) w.dims[#w.dims + 1] = alpha end)
  T.fakeVh("key_down", function(c) return w.down[c] == true end)
  T.fakeVh("hold_camera", function(c)
    if not c then if w.eye or w.ride then w.back = w.back + 1 end w.eye, w.ride = nil, nil return end
    if w.no then return nil, w.no end
    w.held, w.wish, w.ride = w.held + 1, c, nil
    if not w.eye or c.jump then w.eye = {x = c.x, y = c.y, z = c.z, pitch = c.pitch, yaw = c.yaw, lens = c.lens, shown = true} end
    return w.eye
  end)
  T.fakeVh("camera_path", function(r)
    local times, places, ms = {}, {}, 0
    for i, p in ipairs(r.points) do times[i], places[i] = ms, {x = p.x, y = p.y, z = p.z, ms = ms} if i < #r.points then ms = ms + p.ms end end
    return {total = ms, times = times, places = places}
  end)
  T.fakeVh("play_camera", function(r)
    if r == true and not w.ride then return nil, w.why or "no ride runs" end
    if type(r) == "table" then
      w.ride, w.eye = {r = r, from = vh.ticks() + r.wait, total = E.sum(r.points)}, {}
      for i = 1, r.from - 1 do w.ride.from = w.ride.from - r.points[i].ms end
      w.last = r
    end
    local at = math.max(0, math.min(w.ride.total, vh.ticks() - w.ride.from))
    local p = w.ride.r.points[at >= w.ride.total and #w.ride.r.points or 1]
    w.eye = {x = p.x, y = p.y, z = p.z, pitch = p.pitch, yaw = p.yaw, lens = p.lens, shown = true}
    return {at = at, total = w.ride.total, x = p.x, y = p.y, z = p.z, pitch = p.pitch, yaw = p.yaw, lens = p.lens, shown = true, done = at >= w.ride.total}
  end)
  local kept = {}
  for _, k in ipairs({"soft", "even", "hand", "bars", "count", "still", "speed", "help", "shows", "signal"}) do kept[k] = cfg[k] end
  cfg.shows, cfg.signal = 1, false
  w.files = {} T.fakeVh("write_file", function(name, text) w.files[#w.files + 1] = {name, text} end)
  T.later(function() w.down = {} E.stop(nil, true) for k, v in pairs(kept) do cfg[k] = v end end)
end
local function press(c) w.down[c] = true T.wait(120) w.down[c] = nil T.wait(120) end
local function fly(x) w.eye.x = x T.wait(60) end
local function P(x, ms, more) local p = {x = x, y = 200.0, z = 11.0, pitch = 0.0, yaw = 0.0, lens = 50.0, world = 1.0, ms = ms or 1000} for k, v in pairs(more or {}) do p[k] = v end return p end
local function start(points) local why = E.begin(points or {}) T.wait(200) return why end

T.case("points: set, choose, change, undo", function()
  world()
  T.ok("it begins", start() == nil and E.session() ~= nil and w.held > 0)
  press(KEY.E) fly(110) press(KEY.E) fly(120) press(KEY.E)
  local s = E.session()
  T.ok("three points where the camera was", #s.points == 3 and s.points[2].x == 110 and s.points[3].x == 120, #s.points)
  T.ok("two seconds from one to the next", E.sum(s.points) == 4000)
  press(KEY.LEFT) press(KEY.UP)
  T.ok("the second takes longer", s.sel == 2 and s.points[2].ms == 2100, s.points[2].ms)
  press(KEY.TAB) press(KEY.UP)
  T.ok("its lens is wider, and seen at once", s.points[2].lens == 51 and w.eye.lens == 51, s.points[2].lens)
  press(KEY.TAB) press(KEY.DOWN)
  T.ok("the world is slower there", s.points[2].world == 0.75, s.points[2].world)
  press(KEY.TAB) press(KEY.UP)
  T.ok("the whole ride is longer", E.sum(s.points) == 4600, E.sum(s.points))
  fly(115) press(KEY.E)
  T.ok("one between two of them, they share the time", #s.points == 4 and s.points[3].x == 115 and E.sum(s.points) == 4600, E.sum(s.points))
  press(KEY.DEL)
  T.ok("and away again", #s.points == 3 and E.sum(s.points) == 4600)
  w.down[KEY.CTRL] = true press(KEY.Z) press(KEY.Z) w.down[KEY.CTRL] = nil
  T.ok("undone twice", #s.points == 3 and s.points[3].x == 120)
  press(KEY.F)
  T.ok("a point comes to the camera", s.points[s.sel].x == w.eye.x)
  w.down[ESC] = true T.wait(200)
  T.ok("Escape: the camera is kept while the key is down, so the game does not hear it", w.eye ~= nil and w.wish.move == false)
  w.down[ESC] = nil T.wait(200)
  T.ok("then all is back", E.session() == nil and w.eye == nil and w.back == 1)
  T.ok("the points stay", #T.need("now") == 3)
end)

T.case("the times of a ride", function()
  local list = {P(1, 1000), P(2, 3000), P(3, 100), P(4, 9999)}
  E.scale(list, 8200)
  T.ok("twice as long, all in proportion", list[1].ms == 2000 and list[2].ms == 6000 and list[3].ms == 200 and list[4].ms == 9999, list[1].ms .. " " .. list[2].ms .. " " .. list[3].ms)
  E.scale(list, 10)
  T.ok("never too short", E.sum(list) >= 1000 and list[3].ms >= 100, E.sum(list))
  E.scale(list, 900000)
  T.ok("nor too long", E.sum(list) == 60000, E.sum(list))
end)

T.case("preview", function()
  world()
  start({P(100, 1000), P(105, 1000), P(110)})
  press(KEY.RIGHT) press(KEY.P)
  T.ok("it runs from the chosen point, with the screen as it is", w.last and w.last.from == 2 and w.last.quiet == false and w.last.wait == 0)
  T.wait(2200)
  T.ok("then the camera is yours again, at the chosen point", E.session().mode == "set" and w.ride == nil and w.eye.x == 105, w.eye.x)
  T.ok("clock and weather were left alone", w.rows["Stop the clock"] == false and w.sets == 0)
end)

T.case("a take, and once more", function()
  world()
  cfg.count, cfg.still, cfg.bars, cfg.hand, cfg.even, cfg.soft = 2, true, 3, 40, true, false
  start({P(100, 1000, {lens = 35.0}), P(110)})
  press(KEY.R)
  T.ok("first it counts, at the first point", E.session().mode == "count" and w.eye.x == 100 and w.eye.lens == 35 and w.last == nil)
  T.ok("clock and weather stand", w.rows["Stop the clock"] == true and w.sets == 1)
  T.till(3000, function() return w.last end)
  T.ok("then it is black and the ride waits", w.dims[1] == 1 and w.last and w.last.wait == 300 and w.last.from == 1)
  T.ok("with nothing on the screen, bars, hand and speed as chosen", w.last.quiet and w.last.bars == 2.39 and math.abs(w.last.hand - 0.4) < 0.001 and w.last.even and not w.last.soft)
  T.wait(600)
  T.ok("the picture is there when it moves", w.dims[2] == 0 and w.ride ~= nil)
  T.till(3000, function() return E.session().mode == "set" end)
  T.ok("black again at the end, then light", w.dims[3] == 1 and w.dims[4] == 0 and #w.dims == 4, #w.dims)
  T.ok("the clock goes on, the weather too", w.rows["Stop the clock"] == false and w.clears == 1)
  w.last = nil
  press(KEY.R) T.till(4000, function() return w.last end) T.wait(500)
  T.ok("the next take", w.ride ~= nil)
  press(ESC)
  T.ok("Escape stops the take, not the work on it", E.session() and E.session().mode == "set" and w.rows["Stop the clock"] == false and w.dims[#w.dims] == 0)
end)

T.case("what the film shows", function()
  local function run(shows)
    E.stop(nil, true) world()
    cfg.count, cfg.still, cfg.shows = 0, false, shows
    start({P(100, 1000), P(110)}) press(KEY.R) T.till(12000, function() return w.last end)
    return w.last or {}
  end
  local r = run(1)
  T.ok("nothing but the picture, as before", r.quiet == true and r.shows == nil and r.wait == 300)
  r = run(2)
  T.ok("the displays stay", r.shows == "displays" and r.quiet == false)
  T.ok("and have time to come back behind the black", r.wait == 800, r.wait)
  E.stop(nil, true) w.last = nil
  start({P(100, 1000), P(110)}) press(KEY.P) T.wait(200)
  T.ok("the preview shows the same", w.last and w.last.shows == "displays" and w.last.wait == 0)
  E.stop(nil, true) w.last, w.phone = nil, 0
  T.ok("the phone is no part of it", E.begin({P(100), P(110)}) ~= nil)
  r = run(3)
  T.ok("everything", r.shows == "all" and r.quiet == false)
  w.phone = 0 T.wait(300)
  T.ok("the phone may be in it", E.session() ~= nil and w.ride ~= nil)
  w.scene = "shop" T.fakeVh("game_screens", function() return {"cellphone"} end) T.wait(300)
  T.ok("the window of a mod as well", E.session() ~= nil and w.ride ~= nil)
  T.fakeVh("game_screens", function() return {"shop_menu"} end) T.wait(300)
  T.ok("a shop of the game ends it", E.session() == nil and w.eye == nil)
end)

T.case("no word of ours in the take, and none of the mods lost", function()
  world()
  cfg.count, cfg.still, cfg.shows = 0, false, 3
  T.need("say")("kept")
  start({P(100, 1000), P(110)}) press(KEY.R) T.wait(2000)
  T.ok("it waits until our note is gone", E.session().mode == "count" and w.last == nil)
  T.till(9000, function() return w.last end)
  T.ok("then it begins", w.last ~= nil)
  E.stop(nil, true)
  world()
  cfg.count, cfg.shows, w.rows["Clean recording mode"] = 0, 2, true
  start({P(100, 1000), P(110)})
  T.ok("clean recording mode would hide it all: it says so", tostring(E.take()):find("Clean recording mode") ~= nil and E.session().mode == "set" and w.last == nil)
  cfg.shows = 1
  T.ok("without displays it does not matter", E.take() == nil)
end)

T.case("the word to a recorder", function()
  world()
  cfg.count, cfg.still = 1, false
  start({P(100, 1000), P(110)}) press(KEY.R) T.till(6000, function() return E.session().mode == "set" end)
  T.ok("none unless wished for", #w.files == 0, #w.files)
  cfg.signal = true
  local function states() local out = {} for i, f in ipairs(w.files) do out[i] = f[1] == "take.txt" and f[2]:match("state (%a+)") .. f[2]:match("whole (%d)") or f[1] end return table.concat(out, " ") end
  press(KEY.R)
  T.ok("ready while it counts", states() == "ready0", states())
  T.till(6000, function() return w.ride end)
  T.ok("on with the black, before the ride moves", states() == "ready0 on0", states())
  T.till(6000, function() return E.session().mode == "set" end)
  T.ok("off at the end, and whole", states() == "ready0 on0 off1", states())
  T.ok("one number for one take", w.files[2][2]:match("number (%d+)") == w.files[3][2]:match("number (%d+)"), w.files[3][2])
  press(KEY.R) T.till(6000, function() return w.ride end) T.wait(300) press(ESC)
  T.ok("broken off: off, not whole", states() == "ready0 on0 off1 ready0 on0 off0", states())
  E.stop(nil, true)
  T.ok("and said once", #w.files == 6, #w.files)
end)

T.case("what the player holds stays held", function()
  world()
  cfg.count, cfg.still, w.rows["Stop the clock"], w.weather = 0, true, true, {hash = 77, next = 78}
  start({P(100, 1000), P(110)}) press(KEY.R) T.wait(400)
  T.ok("no weather is set while another one comes", w.sets == 0 and w.last ~= nil)
  T.till(3000, function() return E.session().mode == "set" end)
  T.ok("the clock the player stopped stands", w.rows["Stop the clock"] == true and w.clears == 0)
end)

T.case("what ends it", function()
  local function ends(name, disturb)
    world()
    cfg.count, cfg.still = 0, true
    start({P(100, 5000), P(110)}) press(KEY.R) T.wait(500)
    T.ok(name .. ": it runs", w.ride ~= nil)
    disturb() T.wait(300)
    T.ok(name .. ": it ends, and all is back", E.session() == nil and w.eye == nil and w.ride == nil and w.rows["Stop the clock"] == false and w.clears == 1 and w.dims[#w.dims] == 0)
  end
  ends("the police", function() w.wanted = 1 end)
  ends("being hurt", function() w.health = 80.0 end)
  ends("a mission", function() w.mission = true end)
  ends("a mission nobody knows of", function() w.mission = nil end)
  ends("a scene", function() w.scene = "film" end)
  ends("the phone", function() w.phone = 0 end)
  ends("the menu", function() T.emit("menu_opened") T.wait(50) T.emit("menu_closed") end)
  ends("death", function() T.emit("player_died") end)
  ends("a load", function() T.emit("player_spawned") end)
  ends("the menu's own reason", function() w.ride, w.why = nil, "a load" end)
end)

T.case("when it does not begin", function()
  world()
  w.wanted = 2 T.ok("wanted", E.begin({}) ~= nil and E.session() == nil) w.wanted = 0
  w.mission = true T.ok("a mission", E.begin({}) ~= nil) w.mission = nil T.ok("not known", E.begin({}) ~= nil) w.mission = false
  w.phone = 1 T.ok("the phone", E.begin({}) ~= nil) w.phone = -1
  T.ok("a ride far away", tostring(E.begin({P(900), P(910)})):find("Too far") ~= nil and E.session() == nil)
  w.no = "another camera is on" start()
  T.ok("no camera: it says so and is over", E.session() == nil and T.told("another camera is on"), T.notices())
end)

T.case("a circle", function()
  local c = shots.circle({x = 10.0, y = 20.0, z = 5.0}, 4.0, 1.0, 12000, 0.5)
  local good, whole = #c == 13, 0
  for i, p in ipairs(c) do
    good = good and math.abs(math.sqrt((p.x - 10) ^ 2 + (p.y - 20) ^ 2) - 4) < 0.001 and p.z == 6
    local x, y = p.x - math.sin(p.yaw) * 4, p.y + math.cos(p.yaw) * 4      -- 4 m on, the way it looks
    good = good and math.abs(x - 10) < 0.01 and math.abs(y - 20) < 0.01 and p.pitch < 0
    if i < #c then whole = whole + p.ms end
  end
  T.ok("round the middle, looking at it", good)
  T.ok("once round, in twelve seconds", math.abs(c[1].x - c[13].x) < 0.001 and whole == 12000, whole)
  T.ok("where you stand from there", math.abs(shots.angle({x = 0, y = 0}, {x = -5, y = 0}) - math.pi / 2) < 0.001)
end)

T.case("files of strangers", function()
  local ride = {name = "Beach, evening", points = {P(100.5, 1500, {yaw = -2.5, lens = 35.0, world = 0.5}), P(110)}, soft = true, even = false, hand = 0.35, bars = 2.39}
  local text = share.write(ride)
  local back = share.read(text)
  T.ok("what is written is read again", back and back.name == ride.name and #back.points == 2 and back.points[1].yaw == -2.5 and back.points[1].ms == 1500 and back.points[1].world == 0.5 and back.hand == 0.35 and back.bars == 2.39 and back.soft and not back.even, text)
  T.ok("also with the line ends of Windows", share.read("\239\187\191" .. text:gsub("\n", "\r\n")) ~= nil)
  local function bad(what, from, to)
    local broken = from and text:gsub(from, to, 1) or to
    T.ok("refused: " .. what, share.read(broken) == nil and broken ~= text)
  end
  bad("no file", nil, nil) bad("nothing", nil, "") bad("another file", nil, "hello\n") bad("a newer kind", "ride 1", "ride 2")
  bad("a number that is none", "35%.00", "nan") bad("a number in another writing", "35%.00", "1e9") bad("code", "35%.00", "print(1)") bad("a lens of 900", "35%.00", "900")
  bad("a place outside the world", "100%.500", "99999") bad("a number too many", "35%.00", "35 1") bad("a line nobody knows", "way ", "load ") bad("no way", "way [^\n]+\n", "")
  bad("no time", " 1500\n", " 0\n") bad("one point", "point [^\n]+\n$", "")
  bad("too large", nil, text .. (" "):rep(20000))
  local many = {} for i = 1, 21 do many[i] = P(100 + i, 500) end
  bad("too many points", nil, share.write({name = "x", points = many}))
  T.ok("a name is one line of plain words", share.name("  a\n|b\0c ") == "a b c" and #share.name(("x"):rep(200)) == 40 and utf8.len(share.name(("ä"):rep(200))) == 40, share.name("  a\n|b\0c "))
  T.ok("and no way out of the folder", share.fileName("..\\..\\C:/evil") == "ride-c-evil.txt" and share.fileName("///") == nil, tostring(share.fileName("..\\..\\C:/evil")))
end)

T.case("keep, use, pass on", function()
  world()
  local files = {}
  T.fakeVh("write_file", function(name, text) files[name] = text end) T.fakeVh("read_file", function(name) return files[name] end)
  local before = #rides
  T.later(function() while #rides > before do table.remove(rides) end T.need("save")() T.need("build")() end)
  start({P(100, 1000), P(110)}) E.stop(nil, true) T.wait(100)
  T.need("keep")("Test ride")
  T.ok("kept", #rides == before + 1 and rides[#rides].name == "Test ride")
  T.need("keep")("Test ride")
  T.ok("the same name takes its place", #rides == before + 1)
  T.need("export")(rides[#rides])
  local text = files["ride-test-ride.txt"]
  T.ok("written", text ~= nil and text:find("^VINCO ride 1\n") ~= nil)
  T.ok("only head, name, way and points are in it", text and not text:gsub("name [^\n]*\n", ""):gsub("VINCO ride 1\n", ""):gsub("way [%d%. %-]+\n", ""):gsub("point [%d%. %-]+\n", ""):find("%S"))
  T.need("import")("test ride")
  T.ok("read again", #rides == before + 2 and rides[#rides].text == rides[#rides - 1].text)
  T.need("import")("nobody")
  T.ok("a file that is not there", #rides == before + 2 and T.told("There is no such file"))
  T.need("use")(rides[#rides]) T.ok("used", #T.need("now") == 2 and T.told("close the menu"))
  T.set("waits", nil)
end)

-- What the picture does, not what we asked for: the rendered camera, looked at in every turn of the mod.
local function travel(name, soft)
  if T.rehearsal then return T.skip(name, "only in the game") end
  if not vh.has("play_camera") then return T.skip(name, "this menu has no vh.play_camera") end
  local why = E.whyNot()
  if why then return T.skip(name, why) end
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  local a, b = {x = at.x - 4, y = at.y - 4, z = at.z + 1.2, pitch = -0.1, yaw = -0.6, lens = 50, ms = 6000}, {x = at.x + 4, y = at.y - 4, z = at.z + 1.2, pitch = -0.1, yaw = 0.6, lens = 50}
  T.later(function() vh.play_camera(nil) end)
  local c = vh.play_camera({points = {a, b}, soft = soft}, 1000)
  if not T.game(name .. ": it begins", c ~= nil) then return end
  local n, stood, turned, wrong, x, seen = 0, 0, 0, 0, nil, false
  local ends = vh.ticks() + 9000
  while vh.ticks() < ends do
    c = vh.play_camera(true, 1000)
    if not c or c.done then break end
    if c.shown and c.at > 300 and c.at < 5700 then
      local eye = vh.native("CAM::GET_FINAL_RENDERED_CAM_COORD")
      if x then
        n = n + 1
        if math.abs(eye.x - x) < 0.001 then stood = stood + 1 end
        if eye.x < x - 0.001 then turned = turned + 1 end
      end
      x, wrong = eye.x, math.max(wrong, math.abs(eye.x - c.x))
      if not seen and c.at > 3000 then seen = true T.shot(name .. ": half way, you in the picture") end
    end
    T.wait(1)
  end
  vh.log(string.format("film|ride|%s|%d looks, %d without a move, %d backwards, at most %.1f cm from where it should be", name, n, stood, turned, wrong * 100))
  T.game(name .. ": it reaches its end", c ~= nil and c.done == true)
  T.game(name .. ": it never goes back", n > 20 and turned == 0, string.format("%d backwards in %d looks", turned, n))
  T.game(name .. ": it stays near its way", wrong < 0.5)
  T.wait(400)
  local eye = vh.native("CAM::GET_FINAL_RENDERED_CAM_COORD")
  T.game(name .. ": it stands at the last point", math.abs(eye.x - b.x) < 0.1 and math.abs(eye.y - b.y) < 0.1)
end
T.case("an even ride, moved by the game", function() travel("even", false) end)
T.case("a gentle ride, moved by the menu", function() travel("gentle", true) end)

T.case("one real ride", function()
  if T.rehearsal then return T.skip("a ride in the game", "only in the game") end
  if not vh.has("play_camera") then return T.skip("a ride in the game", "this menu has no vh.play_camera") end
  local why = E.whyNot()
  if why then return T.skip("a ride in the game", why) end
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  local list = shots.circle({x = at.x, y = at.y, z = at.z + 0.3}, 4.0, 0.9, 6000, 0)
  T.later(function() E.stop(nil, true) end)
  T.ok("it begins", E.begin(list) == nil)
  T.game("the camera comes", T.till(4000, function() return E.session() and E.session().eye end) ~= nil)
  T.shot("The points and the line of the ride round you")
  T.ok("the preview starts", E.session() and E.show() == nil)
  T.wait(2500) T.shot("In the middle of the preview, you in the middle of the picture")
  T.till(6000, function() return not E.session() or E.session().mode == "set" end)
  T.ok("the take starts", E.session() and E.take() == nil)
  T.wait(cfg.count * 1000 + 3000) T.shot("In the middle of the take: nothing of VINCO and of the game on the picture")
  T.till(9000, function() return not E.session() or E.session().mode == "set" end)
  T.ok("it is over by itself", E.session() ~= nil and E.session().taken ~= nil)
  E.stop(nil, true) T.wait(1000) T.shot("The camera is behind you again, the displays are back")
end)

-- Question 787: what stays on the picture. Each thing in it is shown by this case itself. Whether it was drawn, only the picture says.
T.case("a take with the displays and one with everything", function()
  local name = "two takes with something to see in them"
  if T.rehearsal then world() T.fakeVh("shown", function(what) return what == "values" and w.rows["Status widget"] == true end) w.rows["Status widget"], w.rows["Clean recording mode"], w.rows["Hide all widgets"], w.rows["What is shown when"] = false, false, false, 1 end
  if not vh.has("play_camera") then return T.skip(name, "this menu has no vh.play_camera") end
  local why = E.whyNot()
  if why then return T.skip(name, why) end
  T.keep(cfg)
  cfg.count, cfg.signal, cfg.even, cfg.hand = 1, false, true, 0

  -- the rows this needs, and how they were
  local rows, order = {}, {{"Clean recording mode", false}, {"Hide all widgets", false}, {"What is shown when", 4}, {"Status widget", true}}
  local function giveBack() for row, was in pairs(rows) do vh.row("View", row, was) end end
  T.later(giveBack)
  for _, r in ipairs(order) do
    local ok, was = vh.row_state("View", r[1])
    if ok then
      rows[r[1]] = was
      if was ~= r[2] then vh.row("View", r[1], r[2]) end
      local _, now = vh.row_state("View", r[1])
      T.ok("the row " .. r[1] .. " is set for this", now == r[2], tostring(now))
    else T.look("the row " .. r[1] .. " was not found", tostring(was)) end
  end

  -- what a mod can show: a bar, a line for a job, an arrow over you
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  local on, drawn = true, 0
  local function line() if on then vh.task_line("film_test", {left = "Film", mid = "A line of a mod", right = "1 / 2", progress = 0.5}) end end
  local timer = vh.every(250, line)
  local bar = vh.meter("film_test", "Film test", 0.6)
  vh.on_frame(function()
    if not on then return end
    vh.draw_arrow3d(at.x, at.y, at.z + 1.4, 0, {size = 0.6, color = "amber"})
    drawn = drawn + 1
  end)
  local function clear() on = false vh.cancel(timer) vh.task_line("film_test") vh.meter("film_test") end
  T.later(clear)
  line()
  T.ok("the bar has room", bar == true)

  -- Film draws its points, keys and countdown as a warning, and nothing else of it does: counted here
  local real, helps = vh.draw_as, 0
  T.fakeVh("draw_as", function(kind) if kind == "warning" then helps = helps + 1 end return real(kind) end)
  T.later(function() E.stop(nil, true) end)
  local list = shots.circle({x = at.x, y = at.y, z = at.z + 0.3}, 4.0, 0.9, 7000, 0)
  for _, step in ipairs({{2, "The displays of the mods"}, {3, "Everything"}}) do
    local shows, word = step[1], step[2]
    cfg.shows = shows
    if not T.ok(word .. ": it begins", E.begin(list) == nil) then return end
    if not T.game(word .. ": the camera comes", T.till(5000, function() return E.session() and E.session().eye end) ~= nil) then return end
    T.wait(500)
    T.ok(word .. ": while setting, the helpers of Film are drawn", helps > 0, helps)
    local no = E.take()
    if not T.ok(word .. ": the take starts", no == nil, no) then return end
    if not T.ok(word .. ": it rides", T.till(12000, function() local s = E.session() return not s or s.mode == "take" end) and E.session() and E.session().mode == "take") then return end
    local h, d = helps, drawn
    T.wait(3000)
    local c = E.riding()
    T.game(word .. ": the picture comes from the ride", c ~= nil and c.shown == true and c.at > 0, c and string.format("%s, %d of %d ms", c.shown and "shown" or "not shown", c.at, c.total) or "no ride")
    T.ok(word .. ": the values of the mods have a display that is switched on", vh.shown("values") == true)
    T.ok(word .. ": the arrow of the mod goes on in the take", drawn > d, drawn - d)
    T.ok(word .. ": no helper of Film in the take", helps == h and E.session() and E.session().mode == "take", helps - h)
    T.shot(word .. ": in the middle of the take")
    T.till(12000, function() return not E.session() or E.session().mode == "set" end)
    T.ok(word .. ": the take is whole", E.session() ~= nil and E.session().taken == 1)
    E.stop(nil, true)
    T.wait(1500)
  end
  T.look("both pictures from the middle of a take", "to be seen: the Status widget with the bar Film test, the line at the top, the arrow over you. Not to be seen: points, keys or countdown of Film")
  T.look("notes and questions of the mods in a take", "they do not appear while a test runs: play a ride with a note by hand")
  T.look("the displays of the game itself with Everything", "compare the two pictures: the map and the HUD of the game only in the second, as far as the game shows them")

  -- as before
  clear() giveBack()
  T.wait(1000)
  T.ok("no ride and no camera of ours is left", E.session() == nil and E.riding() == nil)
  for row, was in pairs(rows) do local _, now = vh.row_state("View", row) T.ok("the row " .. row .. " is as before", now == was, tostring(now)) end
  T.shot("After both: the camera is behind you, no line, no bar and no arrow of this test")
end)
