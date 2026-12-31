-- Test of the recorder's panel: what it tells the program and what it makes of the answers. The program is made up here; nothing is filmed.
local cfg, program, R = T.need("cfg"), T.need("program"), T.need("R")
local w
local function world()
  local kept = {}
  for _, k in ipairs{"shape", "follow", "hevc", "old", "collects"} do kept[k] = cfg[k] end
  w = {files = {}, said = {}, x = 0.5, beat = 1, state = "ready", why = "none", whys = 0, me = {x = 0.0, y = 10.0, z = 1.0}, answers = true}
  cfg.shape, cfg.follow, cfg.hevc, cfg.old = 2, true, false, false
  T.fakeVh("clock", function() return vh.ticks(), 0, 0 end)      -- dry, the time of a test runs faster than the clock on the wall
  T.fakeVh("allowed", function() return w.may ~= false end)
  T.fakeVh("write_file", function(name, text) w.files[name] = text w.n = (w.n or 0) + (name == "aim.txt" and 1 or 0) end)
  T.fakeVh("read_file", function(name)
    if name == "clips.txt" then return w.clips end
    if name ~= "recorder.txt" then return end
    if w.answers then w.beat = w.beat + 1 end
    return string.format("VINCO recorder 1\nstate %s\nseconds 3\nfile take-1.mp4\nbeat %d\nmoments %d\nwhy %s\nwhys %d\n", w.state, w.beat, w.marks or 0, w.why, w.whys)
  end)
  T.fakeVh("notify", function(t) w.said[#w.said + 1] = t end)
  T.fakeVh("world_to_screen", function() return w.x, 0.5 end)
  T.fake("PLAYER::GET_PLAYER_INDEX", 0)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", function() return w.aims == true end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return w.me end)
  T.fake("CAM::GET_FINAL_RENDERED_CAM_COORD", function() return {x = 0.0, y = 0.0, z = 2.0} end)
  T.later(function() R.stop() for k, v in pairs(kept) do cfg[k] = v end T.set("known", nil) end)
  T.wait(2300)                                  -- two answers: the program is there
end
local function take(key) return (w.files["take.txt"] or ""):match("\n" .. key .. " ([^\n]*)") end
local function aim(key) return (w.files["aim.txt"] or ""):match("\n" .. key .. " ([^\n]*)") end
local function heard(t) for _, s in ipairs(w.said) do if s:find(t, 1, true) then return true end end return false end

T.case("a film: ready, on, a pause, a moment, off", function()
  world()
  T.ok("the program is there", R.there())
  R.start()
  T.ok("it may make itself ready at once", take("state") == "ready" and take("follow") == "1", w.files["take.txt"])
  T.wait(900) w.state = "films"
  T.ok("then it begins", take("state") == "on" and take("pause") == "0" and take("moments") == "0")
  R.moment() R.moment() T.ok("two moments", take("moments") == "2")
  R.pause() T.ok("paused", take("pause") == "1" and take("state") == "on" and R.rests())
  R.pause() T.ok("and on", take("pause") == "0")
  R.stop() T.ok("off", take("state") == "off" and not R.films())
  R.pause() R.moment() T.ok("without a film the keys do nothing", take("state") == "off")
end)

T.case("where the picture goes", function()
  world() w.x = 0.62
  R.start() T.wait(1200) w.state = "films"
  T.ok("it says where you stand", aim("on") == "1" and aim("x") == "0.6200", w.files["aim.txt"])
  T.wait(1500) w.n = 0 T.wait(2000)
  T.ok("what stands still is said once a second", w.n >= 1 and w.n <= 3, tostring(w.n))
  w.x = 0.8 T.wait(300)
  T.ok("you have moved", aim("x") == "0.8000" and tonumber(aim("v")) > 0.1, aim("v"))
  w.aims = true T.wait(300) T.ok("aiming: the crosshair", aim("x") == "0.5000") w.aims = false
  w.x = nil T.wait(300) T.ok("not in the picture", aim("on") == "0")
  w.x, w.me = 0.3, {x = 0.0, y = 0.2, z = 1.6} T.wait(300) T.ok("through your own eyes: the middle", aim("on") == "0")
  w.me = {x = 0.0, y = 10.0, z = 1.0} T.wait(300)
  local before = aim("cut")
  R.cameras.here = 1 T.wait(150) T.ok("another camera is a cut", tonumber(aim("cut")) == tonumber(before) + 1) R.cameras.here = nil
  R.stop() T.wait(200) w.n = 0 T.wait(1500) T.ok("nothing films: nothing is written", w.n == 0)
  cfg.shape = 1 R.start() T.ok("a wide film shows all", take("follow") == "0") R.stop()
  cfg.shape, w.may = 2, false R.start() T.ok("without the permission it stays in the middle", take("follow") == "0") R.stop()
end)

T.case("what goes wrong is said, once", function()
  world()
  R.start() T.wait(900) w.state = "films" T.wait(1500)
  w.state, w.why, w.whys = "ready", "disk", 1 T.wait(2500)
  T.ok("the disk is full", heard("less than 2 GB") and not R.films())
  local n = #w.said T.wait(2500) T.ok("once", #w.said == n)
  w.state = "ready" R.start() T.wait(900) w.state, w.why, w.whys = "films", "h264", 2 T.wait(2200)
  T.ok("not while it films: it would be in the film", not heard("H.264"))
  R.stop() w.state = "ready" T.wait(1300) T.ok("but after it", heard("it is in H.264"))
  R.start() T.wait(7000) T.ok("a program that does nothing", heard("did not begin") and not R.films() and take("state") == "off")
  R.start() T.wait(900) w.state = "films" T.wait(1200) w.answers = false T.wait(6000)
  T.ok("a program that died", heard("it saves what it had filmed") and not R.films() and take("state") == "off")
end)

T.case("the moments of a clip", function()
  world()
  w.clips = "VINCO clips 1\nclip t20261230-010203 1080 1920 60.00\nmoments t20261230-010203 2.00 20.50 59.00 999\nclip t20261230-010101 1920 1080 9.00\n" T.wait(1300)
  local id = "t20261230-010203"
  T.ok("they are read, those beyond the end are not", #R.clips() == 2 and #R.clip(id).moments == 3)
  local function goes() R.toMoment(id) local a, b = R.cutOf(id) return string.format("%.1f %.1f", a, b) end
  T.ok("one after the other, and from the front again", goes() == "0.0 5.0" and goes() == "14.5 23.5" and goes() == "53.0 60.0" and goes() == "0.0 5.0")
  R.toMoment("t20261230-010101") T.ok("a clip without one stays whole", select(2, R.cutOf("t20261230-010101")) == 9)
  for _, old in ipairs{false, true} do
    cfg.old = old
    for _, p in ipairs{"record", "clips/" .. id, "film", "settings"} do T.ok((old and "list: " or "panel: ") .. p, T.screen(old and "recorder-list" or "recorder", p) ~= nil) end
  end
end)

-- ---- in the game only -------------------------------------------------------------------------------------------------------------------------
local function n(name, ...) return vh.native(name, ...) end
local function gone(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end

T.case("in the game: a camera of yours takes the picture and gives it back", function()
  local name = "A camera in the world"
  if T.rehearsal then return T.skip(name, "only in the game") end
  if not R.may() then return T.skip(name, "the recorder may not use game functions here") end
  if vh.has("mission") and vh.mission() then return T.skip(name, "a mission runs") end
  local list, on, one = cfg.cams, cfg.camsOn, nil
  local function away() R.cameras.off() for i = #list, 1, -1 do if list[i] == one then table.remove(list, i) end end cfg.camsOn = on R.save() end
  T.later(away)
  cfg.camsOn = false                            -- none of yours takes the picture meanwhile
  local at = n("ENTITY::GET_ENTITY_COORDS", n("PLAYER::PLAYER_PED_ID"), true)
  one = {name = "Test", wake = 45, follow = true, on = true, mm = 28, x = at.x + 6.0, y = at.y + 2.0, z = at.z + 2.0, pitch = 0.0, yaw = 0.0}
  list[#list + 1] = one
  local function seen() return n("CAM::GET_FINAL_RENDERED_CAM_COORD") end
  local before = seen()
  R.cameras.look(#list)
  local came = T.till(3000, function() local c = seen() return R.cameras.here == #list and c and gone(c, one) < 1.0 end)
  T.wait(800) T.shot("recorder-camera")
  T.ok("the picture comes from the camera", came, string.format("%.1f m from it", gone(seen(), one)))
  local back = T.till(8000, function() return R.cameras.here == nil and gone(seen(), one) > 1.0 end)
  T.wait(600) T.shot("recorder-camera-back")
  T.ok("after five seconds it is the game's again", back, string.format("%.1f m from where it was", gone(seen(), before)))
  away()
  T.ok("the camera is taken away", list[#list] ~= one)
end)

T.case("a window over the game: said, and no film is claimed", function()
  world()
  R.start() T.wait(900) w.state = "waits" T.wait(1500)
  T.ok("not at once", not heard("The recorder waits"))
  T.wait(4500) local n = #w.said T.wait(3000)
  T.ok("said once", heard("The recorder waits") and #w.said == n, table.concat(w.said, " | "))
  R.stop() T.ok("nothing was filmed: it says so", heard("Nothing was recorded") and not heard("Recording saved"), table.concat(w.said, " | "))
  w.state, w.said = "ready", {} T.wait(1300)
  R.start() T.wait(900) w.state = "films" T.wait(1300) w.state = "waits" T.wait(1300) R.stop()
  T.ok("a film with a gap is a film", heard("Recording saved") and not heard("Nothing was"), table.concat(w.said, " | "))
end)

T.case("the film while the folder of the clips is away", function()
  world()
  local kept = {film = cfg.film, away = cfg.away, cuts = cfg.cuts, newest = cfg.newest}
  T.later(function() for k, v in pairs(kept) do cfg[k] = v end R.save() end)
  local A, B, C = "t20261230-010101", "t20261230-010102", "t20261230-010103"
  local function shown(...) local s = "VINCO clips 1\n" for _, id in ipairs{...} do s = s .. "clip " .. id .. " 1920 1080 9.00\n" end w.clips = s T.wait(1300) end
  local function film(...) return table.concat(cfg.film, " ") == table.concat({...}, " ") end
  cfg.collects, cfg.film, cfg.away, cfg.cuts, cfg.newest = true, {A, B}, {}, {[A] = {from = 1.0, to = 3.0}}, nil
  shown(A, B) T.ok("both are in the film", film(A, B))
  shown("t20250101-000000") T.ok("another folder: set aside, not forgotten, and an old clip is not new", film() and cfg.cuts[A] ~= nil, table.concat(cfg.film, " "))
  shown(A, B) T.ok("the folder is back: the film as it was, with its cut", film(A, B) and cfg.cuts[A].to == 3.0, table.concat(cfg.film, " "))
  shown(C, A, B) T.ok("what was filmed just now goes to its end", film(A, B, C), table.concat(cfg.film, " "))
end)

T.case("in the game: two clips, shortened, and a film out of them", function()
  local name = "Two clips and a film"
  if T.rehearsal then return T.skip(name, "only in the game") end
  if not T.till(6000, function() return R.there() end) then return T.skip(name, "vinco-recorder.exe does not run") end
  if R.films() then return T.skip(name, "it records already") end
  local kept = {film = cfg.film, title = cfg.title, collects = cfg.collects, steady = cfg.steady}
  T.later(function() R.stop() for k, v in pairs(kept) do cfg[k] = v end R.save() end)
  cfg.film, cfg.title, cfg.collects, cfg.steady = {}, "VINCO test", false, 1
  local function newest(sign, known) for _, c in ipairs(R.clips()) do if c.id:sub(1, 1) == sign and not known[c.id] then return c end end end
  local known, two = {}, {}
  for _, c in ipairs(R.clips()) do known[c.id] = true end
  for i = 1, 2 do
    R.start()
    if not T.ok("clip " .. i .. ": it films", T.till(9000, function() return program.state == "films" end), program.state .. " " .. program.why) then return end
    T.wait(6000)
    R.stop()
    T.till(15000, function() return newest("t", known) ~= nil end)
    local c = newest("t", known)
    if not T.ok("clip " .. i .. ": it is in the list", c ~= nil and c.length > 3, c and string.format("%s, %d x %d, %.1f s", c.id, c.w, c.h, c.length) or "none came") then return end
    known[c.id], two[i] = true, c.id
    T.wait(1200)
  end
  for _, id in ipairs(two) do R.setCut(id, "from", 1.0) R.setCut(id, "to", 3.0) end
  cfg.film = {two[1], two[2]}
  R.open("film") T.wait(1500) T.shot("recorder-film-page")
  R.open("clips/" .. two[1]) T.wait(1500) T.shot("recorder-clip-page")
  R.leave(function() end) T.wait(600)
  R.make()
  T.till(60000, function() return newest("f", known) ~= nil end)
  local film = newest("f", known)
  T.ok("the film is there, as long as its two parts", film ~= nil and film.length > 2.5 and film.length < 8.0, film and string.format("%s, %d x %d, %.1f s", film.id, film.w, film.h, film.length) or "none came, " .. program.state)
end)
