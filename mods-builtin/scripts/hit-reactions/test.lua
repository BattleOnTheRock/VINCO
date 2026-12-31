-- Test of Hits and falls (docs/mod-tests.md). The steps of a reaction run here with a made-up body and a clock of our own; the mod itself
-- runs with made-up people. Whether a movement looks right only the game can say: that is a trial of its own.
T.leave = {"Try it on who you aim at"}
local M = load(vh.read_file("moves.lua"), "=moves of the test")()

-- ---------------------------------------------------------------- the steps, with a body of ours
local function bench(o)
  o = o or {}
  local b = {now = 1000, log = {}, body = {}, cfg = {long = 100, often = 100, most = 3, mood = 1.0, ground = o.ground ~= false}}
  function b.cfg.on(name) return name ~= o.off end
  local function say(what, p) b.log[#b.log + 1] = {what, p, b.now} end
  local function of(p) b.body[p] = b.body[p] or {limpTill = 0} return b.body[p] end
  local G = {}
  function G.there(p) return not of(p).gone end
  function G.dead(p) return of(p).dead == true end
  function G.leave(p) return of(p).leave end
  function G.limp(p) local o = of(p) return not o.clip and o.limpTill > 0 and b.now < math.max(o.limpTill, o.lieTill or 0) end
  function G.rising() return false end
  function G.standing(p) return not of(p).clip and not G.limp(p) end
  function G.flying(p) return b.now < (of(p).airTill or 0) end
  function G.stunned(p) return b.now < (of(p).stunTill or 0) end
  function G.still() return true end
  function G.play(p, dict, clip, loop)
    if of(p).wait then return "wait" end
    if of(p).noclips then return false end
    if of(p).clip then b.two = true end
    of(p).clip = clip say("clip " .. dict .. " " .. clip .. (loop and " loop" or ""), p) return true
  end
  function G.stop(p) of(p).clip = nil say("stop", p) end
  function G.loose(p, ms, most, kind) if of(p).clip then b.two = true end say("loose", p) if not of(p).stiff then of(p).limpTill = b.now + most end return true end
  function G.lie(p, ms) of(p).lieTill = b.now + ms say("lie", p) end
  function G.rise(p) of(p).lieTill = nil say("rise", p) end
  function G.pace(p, how) of(p).pace = how say("pace " .. tostring(how), p) end
  function G.take(p) of(p).ours = true return {} end
  function G.give(p) of(p).ours = false end
  b.R = load(vh.read_file("react.lua"), "=react of the test")()(M, G, function() return b.cfg end, function() return o.luck or 0 end)
  b.of = of
  function b.go(ms, every) local to = b.now + ms while b.now < to do b.now = b.now + (every or 100) b.R.look(b.now) end end
  function b.count(what, p) local c = 0 for _, l in ipairs(b.log) do if l[1]:find(what, 1, true) == 1 and (not p or l[2] == p) then c = c + 1 end end return c end
  function b.first(what) for _, l in ipairs(b.log) do if l[1]:find(what, 1, true) then return l[3] end end end
  return b
end
local function hit(zone, more)
  local h = {cause = "shot", zone = zone, side = "left", from = "front", gait = "idle", share = 0.05, left = 0.95, row = 1}
  for k, v in pairs(more or {}) do h[k] = v end
  return h
end

T.case("which reaction to which hit", function()
  local function is(want, h, mood) T.ok((h.zone or h.cause) .. " " .. h.share .. " -> " .. tostring(want), M.choose(h, mood or 1.0) == want, tostring(M.choose(h, mood or 1.0))) end
  is("flinch", hit("chest")) is("hold", hit("chest", {row = 2})) is("knees", hit("chest", {row = 3})) is("stagger", hit("chest", {share = 0.2, left = 0.8}))
  is("hold", hit("belly")) is("belly", hit("belly", {share = 0.25, left = 0.75})) is("arm", hit("arm")) is("arm", hit("forearm", {share = 0.5, left = 0.5}))
  is("flinch", hit("leg")) is("leg", hit("leg", {share = 0.15, left = 0.85})) is("trip", hit("leg", {gait = "run"}))
  is("daze", hit("head")) is("head", hit("head", {share = 0.4, left = 0.6}))
  is("startle", hit("chest", {cause = "blast", share = 0})) is("blast", hit("chest", {cause = "blast", share = 0.3}))
  is("fire", hit("chest", {cause = "fire"})) is("stun", hit("chest", {cause = "stun"})) is(nil, {cause = "shot", share = 0.1, left = 0.9, row = 1})
  is("flinch", hit("leg", {share = 0.13, left = 0.99}), 0.7) is("leg", hit("leg", {share = 0.1, left = 0.99}), 1.4)
end)

T.case("every reaction names steps that exist", function()
  local ranks = 0
  for name, r in pairs(M.reactions) do
    ranks = ranks + 1
    local limp = false
    for i, s in ipairs(r.steps) do
      local family = s.play or s.ground
      if family then
        T.ok(name .. " " .. i .. ": " .. family, type(M.families[family]) == "function")
        local dict, clip = M.families[family](hit("chest"), function() return 0.5 end)
        if dict then T.ok(name .. " " .. i .. ": names", type(clip) == "string" and not dict:find("nil"), dict) end
      end
      if s.ground then T.ok(name .. ": on the ground only after the body was let go", limp) end
      limp = limp or s.loose ~= nil or s.rest ~= nil
    end
    if limp then T.ok(name .. ": the game stands them up at the end", r.steps[#r.steps].up == true) end
  end
  T.ok("there are seventeen", ranks == 17, ranks)
end)

T.case("a leg: clip, limp, ground, up", function()
  local b = bench()
  T.ok("it begins", b.R.hit("a", hit("leg", {share = 0.2, left = 0.8}), b.now) == "leg")
  T.ok("first the clip", b.count("clip ") == 1 and b.count("loose") == 0)
  b.go(500) T.ok("then the body, getting up blocked", b.count("loose") == 1 and b.count("lie") == 1 and b.of("a").clip == nil, #b.log)
  b.go(1000) T.ok("then the ground", b.first("downed@incap@left_leg@idle") ~= nil and b.of("a").clip == "idle", tostring(b.of("a").clip))
  b.go(3600) T.ok("they crawl", b.first("reposition") ~= nil)
  b.go(2600) T.ok("allowed to get up", b.count("rise") >= 1 and b.of("a").clip == nil)
  b.go(1500) T.ok("over, and slow for a while", b.R.n == 0 and b.of("a").pace == 0.8 and b.of("a").ours == false, tostring(b.of("a").pace))
  T.ok("right afterwards nothing light", b.R.hit("a", hit("chest"), b.now) == nil)
  b.go(15000) T.ok("the pace is given back", b.of("a").pace == nil and next(b.R.slow) == nil)
  T.ok("never two means at once", not b.two)
end)

T.case("time, not frames", function()
  for _, every in ipairs({20, 100, 300}) do
    local b = bench()
    b.R.hit("a", hit("leg", {share = 0.2, left = 0.8}), b.now)
    b.go(12000, every)
    local t = b.first("reposition")
    T.ok("a look every " .. every .. " ms", t and math.abs(t - 1000 - 4850) <= 5 * every, tostring(t))
  end
  local b = bench() b.cfg.long = 200
  b.R.hit("a", hit("chest"), b.now) b.go(1000) T.ok("twice as long", b.R.n == 1) b.go(600) T.ok("and over", b.R.n == 0)
end)

T.case("the heavier one goes first", function()
  local b = bench()
  b.R.hit("a", hit("chest"), b.now) b.go(100)
  T.ok("the leg breaks off a flinch", b.R.hit("a", hit("leg", {share = 0.2, left = 0.8}), b.now) == "leg" and b.count("stop") == 1 and b.R.n == 1)
  b.go(1500)
  T.ok("a flinch does not break off the leg", b.R.hit("a", hit("chest"), b.now) == nil and b.R.busy == nil and b.R.running["a"].name == "leg")
  T.ok("fire does", b.R.hit("a", hit("chest", {cause = "fire"}), b.now) == "fire" and b.count("rise") >= 1)
  T.ok("never two means at once", not b.two)
end)

T.case("yes does not mean that they fall", function()
  local b = bench() b.of("a").stiff = true
  b.R.hit("a", hit("head", {share = 0.4, left = 0.6}), b.now)
  b.go(5000)
  T.ok("asked three times, no more", b.count("loose") == 3, b.count("loose"))
  T.ok("then left alone, only slow", b.R.n == 0 and b.R.refused == 1 and b.of("a").pace == 0.8 and b.count("rise") >= 1)
end)

T.case("a clip that does not come", function()
  local b = bench() b.of("a").wait = true
  b.R.hit("a", hit("leg", {share = 0.2, left = 0.8}), b.now) b.go(900)
  T.ok("not loaded in time: on without it", b.count("clip ") == 0 and b.count("loose") == 1)
  b.go(20000) T.ok("and it ends", b.R.n == 0)
  local c = bench() c.of("a").noclips = true
  c.R.hit("a", hit("chest"), c.now) c.go(300) T.ok("refused: nothing hangs", c.R.n == 0)
  local d = bench() d.of("a").limpTill = d.now + 500
  d.R.hit("a", hit("arm"), d.now) d.go(400) T.ok("the short wobble of a hit is waited for", d.count("clip ") == 0 and d.R.n == 1)
  d.go(300) T.ok("then the clip", d.count("clip ") == 1)
end)

T.case("everybody is given back", function()
  local b = bench()
  for _, p in ipairs({"a", "b", "c"}) do b.R.hit(p, hit("leg", {share = 0.2, left = 0.8}), b.now) end
  T.ok("no more than allowed", b.R.hit("d", hit("chest"), b.now) == nil and b.R.n == 3)
  b.go(600) b.of("a").leave = "in a vehicle" b.of("b").dead = true b.go(100)
  T.ok("another one's now: let go, with getting up allowed", b.R.running["a"] == nil and b.count("rise", "a") == 1)
  T.ok("dead: not touched any more", b.R.running["b"] == nil and b.count("rise", "b") == 0)
  b.R.all_back(true) T.ok("off: the last one, too", b.R.n == 0 and b.count("rise", "c") == 1 and b.of("c").ours == false and next(b.R.rest) == nil)
  local d = bench() d.R.hit("a", hit("leg", {share = 0.2, left = 0.8}), d.now) d.go(600) local before = #d.log
  d.R.all_back(false) T.ok("after a load nobody is touched by an old number", d.R.n == 0 and #d.log == before)
end)

T.case("switches, luck and the ground", function()
  local b = bench({off = "flinch"}) T.ok("switched off", b.R.hit("a", hit("chest"), b.now) == nil)
  b.now = 9000 T.ok("the test button does it all the same", b.R.hit("a", hit("chest"), b.now, "flinch") == "flinch")
  local c = bench({luck = 0.9}) c.cfg.often = 50
  T.ok("not every time", c.R.hit("a", hit("chest"), c.now) == nil) T.ok("but a car always", c.R.hit("a", hit("chest", {cause = "car"}), c.now) == "car")
  local d = bench({ground = false}) d.R.hit("a", hit("leg", {share = 0.2, left = 0.8}), d.now) d.go(8000)
  T.ok("without the ground: up at once, never blocked", d.count("lie") == 0 and d.first("downed") == nil and d.R.n == 0)
  local e = bench() e.of("a").airTill = e.now + 1500 e.R.hit("a", hit("chest", {cause = "air"}), e.now) e.go(1000)
  T.ok("in the air", e.first("falling@loops") ~= nil and e.R.n == 1) e.go(700) T.ok("until they land", e.R.n == 0)
  local f = bench() f.of("a").stunTill = f.now + 3000 f.R.hit("a", hit("chest", {cause = "stun"}), f.now) f.go(2500)
  T.ok("the stun gun: the game first", f.count("loose") == 0) f.go(1000) T.ok("then ours", f.count("loose") == 1)
end)

-- ---------------------------------------------------------------- the mod with made-up people
-- Nobody of the game is needed: somebody is a table, and every native the mod calls goes with you in their place to an answer of the test. So the
-- kinds of the arguments are still looked at, and the game never hears of it.
local w
local REAL = vh.native("PLAYER::PLAYER_PED_ID")
local function street()
  w = {hp = 200, bone = nil, story = false, mission = false, one = false, clips = {}, limp = 0, rises = 0, harm = true, aimed = true, boom = false}
  w.p, w.me = {}, {}
  local fakes = {
    ["ENTITY::DOES_ENTITY_EXIST"] = true, ["ENTITY::IS_ENTITY_DEAD"] = function() return w.first == w.p and w.hp <= 0 end, ["ENTITY::GET_ENTITY_HEALTH"] = function() return w.hp end,
    ["ENTITY::GET_ENTITY_MAX_HEALTH"] = 200, ["ENTITY::GET_ENTITY_COORDS"] = function() return w.first == w.p and {x = 0, y = 5, z = 1} or {x = 0, y = 0, z = 1} end,
    ["ENTITY::GET_ENTITY_FORWARD_VECTOR"] = {x = 0, y = -1, z = 0}, ["ENTITY::GET_ENTITY_SPEED"] = 0.0, ["ENTITY::GET_ENTITY_CAN_BE_DAMAGED"] = function() return w.harm end,
    ["ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE"] = function() return w.car == true end, ["ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY"] = true,
    ["ENTITY::IS_ENTITY_ATTACHED"] = false, ["ENTITY::IS_ENTITY_A_PED"] = true, ["ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND"] = 1.0,
    ["PED::IS_PED_A_PLAYER"] = false, ["PED::IS_PED_HUMAN"] = true, ["PED::IS_PED_RAGDOLL"] = function() return vh.ticks() < w.limp end, ["PED::IS_PED_FALLING"] = false,
    ["PED::IS_PED_IN_ANY_VEHICLE"] = function() return w.seated == true end, ["PED::GET_PED_IS_BEING_GRAPPLED"] = false, ["PED::GET_PED_IS_GRAPPLING"] = false,
    ["PED::IS_PED_BEING_STEALTH_KILLED"] = false, ["PED::IS_PED_SWIMMING"] = false, ["PED::IS_PED_BEING_STUNNED"] = false, ["PED::IS_PED_IN_COMBAT"] = function() return w.fights == true end,
    ["PED::GET_PED_BONE_COORDS"] = function(_, b) return {x = 0, y = 5, z = b == vh.joaat("skel_head") and 1.6 or 1.0} end, ["PED::SET_PED_MAX_MOVE_BLEND_RATIO"] = 0,
    ["TASK::IS_PED_CUFFED"] = false, ["TASK::IS_PED_RUNNING"] = false, ["TASK::IS_PED_SPRINTING"] = false, ["TASK::IS_PED_GETTING_UP"] = false,
    ["TASK::STOP_ANIM_TASK"] = 0, ["TASK::TASK_COMBAT_PED"] = 0, ["FIRE::IS_ENTITY_ON_FIRE"] = false, ["FIRE::IS_EXPLOSION_IN_SPHERE"] = function() return w.boom end,
    ["STREAMING::DOES_ANIM_DICT_EXIST"] = true, ["STREAMING::REQUEST_ANIM_DICT"] = 0, ["STREAMING::HAS_ANIM_DICT_LOADED"] = true, ["STREAMING::REMOVE_ANIM_DICT"] = 0,
    ["_UNNAMED::_0xC3085EDD7CED87A3"] = 0, ["_UNNAMED::_0x6D7347397E589D74"] = function() w.rises = w.rises + 1 return 0 end,
  }
  for name, v in pairs(fakes) do T.fake(name, v) end
  local before = T.get("n")
  T.set("n", function(name, ...)
    if name == "PLAYER::PLAYER_PED_ID" then return w.me end
    local list = table.pack(...)
    w.first = list[1]
    for i = 1, list.n do if list[i] == w.p or list[i] == w.me then list[i] = REAL end end
    if fakes[name] == nil then error("the test has no answer for " .. name) end
    return vh.native(name, table.unpack(list, 1, list.n))
  end)
  T.fakeVh("mission", function() return w.mission end) T.fakeVh("nearby_people", function() return {w.p} end) T.fakeVh("aimed_entity", function() return w.aimed and w.p or nil end)
  T.fakeVh("story_person", function() return w.story end) T.fakeVh("hit_bone", function() return w.bone and vh.joaat(w.bone) end)
  T.fakeVh("row_state", function() return true, w.one end)
  T.fakeVh("anim_play", function(_, dict, clip) w.clips[#w.clips + 1] = dict .. " " .. clip return true end)
  T.fakeVh("go_limp", function(_, ms, most) w.falls = (w.falls or 0) + 1 w.limp = vh.ticks() + most return true end)
  T.keep(T.need("cfg")).often = 100                 -- no luck in here
  T.set("OLD", false) T.set("oneShotAt", -1e9) T.set("dicts", {})     -- what was looked up before there were answers counts for nothing
  T.later(function() T.need("R").all_back(false) T.set("n", before) T.set("OLD", not (vh.has("go_limp") and vh.has("anim_play"))) end)
  T.emit("save_loaded", {})
  T.wait(700)
end
local function shot(bone, by) w.bone = bone w.hp = w.hp - by T.wait(450) end
local function runs() local a = T.need("R").running[tostring(w.p)] return a and a.name end

T.case("a shot in the arm, seen by the mod", function()
  street()
  T.ok("nobody hit, nothing happens", runs() == nil and #w.clips == 0)
  T.mark() shot("skel_l_upperarm", 10)
  T.ok("the arm", runs() == "arm", tostring(runs()))
  T.ok("the others hear it", T.sent("person_held") >= 1)
  T.ok("the clip for a hit from the front in the left shoulder", w.clips[1] and w.clips[1]:find("@front@normal left_shoulder", 1, true) ~= nil, w.clips[1])
  T.wait(700) T.ok("then the hand on it", w.clips[2] and w.clips[2]:find("hold_injury@left_arm@upperarm", 1, true) ~= nil, w.clips[2])
end)

T.case("switched off by a mission, given back at once", function()
  street() w.fights = true shot("skel_r_thigh", 40) T.wait(700)
  T.ok("the leg", runs() == "leg" and (w.falls or 0) >= 1, tostring(runs()))
  w.fights = false T.mark() w.rises = 0 w.mission = true T.wait(300)
  T.ok("nobody runs any more, getting up is allowed", runs() == nil and w.rises == 1, w.rises)
  T.ok("the fight goes on", T.called("TASK::TASK_COMBAT_PED") == 1)
  shot("skel_r_thigh", 40) T.ok("nothing in a mission", runs() == nil)
end)

T.case("who is left alone", function()
  for _, x in ipairs({{"the story", "story"}, {"in a vehicle", "seated"}, {"One shot is enough", "one"}}) do
    street() w[x[2]] = true T.set("oneShotAt", -1e9) T.wait(200) shot("skel_l_calf", 40)
    T.ok(x[1], runs() == nil and #w.clips == 0, tostring(runs()))
  end
  street() w.harm = false shot("skel_l_calf", 40) T.ok("who cannot be hurt", runs() == nil)
  street() T.emit("person_held", {who = tostring(w.p), from = "bounty", on = true}) T.wait(200) shot("skel_l_calf", 40) T.ok("who another mod has", runs() == nil)
  T.emit("person_held", {who = tostring(w.p), from = "bounty", on = false}) T.wait(200) shot("skel_l_calf", 40) T.ok("and when it lets them go", runs() == "leg", tostring(runs()))
end)

T.case("a car, an explosion", function()
  street() w.car = true w.limp = vh.ticks() + 6000 w.hp = 150 T.wait(450) T.ok("hit by a car", runs() == "car", tostring(runs()))
  street() w.boom = true T.wait(450) T.ok("an explosion nearby, nobody hurt", runs() == "startle", tostring(runs()))
end)

T.case("a load", function()
  street() shot("skel_l_calf", 40) T.wait(700) T.ok("somebody lies", runs() == "leg", T.need("last"))
  w.rises = 0 T.emit("save_loaded", {}) T.wait(200)
  T.ok("nobody is touched by an old number", runs() == nil and w.rises == 0)
end)

T.case("the test button", function()
  street() T.need("cfg").try = "stagger" T.press("Try it on who you aim at") T.ok("it runs", runs() == "stagger", tostring(runs()))
  street() w.aimed = false T.mark() T.press("Try it on who you aim at") T.ok("nobody there: it says so", runs() == nil and T.told("aim at somebody first"), T.notices())
end)
