-- Test of Crime scene (docs/mod-tests.md). City services is played by the test: nobody comes, nothing is spawned, no road is closed.
-- What only the game can show is at the end: how the barriers stand on a real road, by day and at night.
local ID = "crime-scene"
local ME, COP, SECOND, LAB, EYE, ASKS, FILMS = 900001, 900011, 900012, 900013, 900014, 900015, 900016
local BARRIER = 900500
local w
local AT = {x = 0, y = 0, z = 5}
local function fake(name, ...)                   -- the game, as far as this mod asks it
  local a, b, c = ...
  w.calls[name] = (w.calls[name] or 0) + 1
  local short = name:match("::(.+)$")
  if short == "PLAYER_PED_ID" then return not w.nobody and ME or 0 end
  if short == "DOES_ENTITY_EXIST" then return w.at[a] ~= nil end
  if short == "IS_ENTITY_DEAD" then return w.dead[a] == true end
  if short == "GET_ENTITY_COORDS" then return w.at[a] or {x = 9999, y = 9999, z = 0} end
  if short == "GET_ENTITY_HEADING" then return w.heading[a] or 0 end
  if short == "GET_VEHICLE_PED_IS_USING" then return w.sits[a] end
  if short == "GET_PED_IN_VEHICLE_SEAT" then for p, v in pairs(w.sits) do if v == a then return p end end return nil end
  if short == "IS_POINT_ON_ROAD" then return not w.field and math.abs(a.x) <= 4 end
  if short == "GET_ENTITY_SPEED" then return w.speed and w.speed[a] or 0 end
  if short == "IS_PED_HUMAN" then return true end
  if short == "IS_PED_SHOOTING" then return w.shoots == a end
  if short == "IS_ENTITY_A_MISSION_ENTITY" then return w.ours[a] == true end
  if short == "GET_PLAYER_WANTED_LEVEL" then return w.stars end
  if short == "GET_CLOCK_HOURS" then return w.hour end
  if short == "GET_CLOCK_MINUTES" then return w.min or 0 end
  if short == "GET_CLOCK_YEAR" then return 2026 end
  if short == "GET_CLOCK_MONTH" then return 5 end
  if short == "GET_CLOCK_DAY_OF_MONTH" then return w.day end
  if short == "TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS" then w.went[a] = b if not w.lame then w.at[a] = {x = b.x, y = b.y, z = b.z} end return end
  if short == "TASK_VEHICLE_DRIVE_TO_COORD" then w.goal[b] = c w.at[b] = {x = c.x, y = c.y, z = c.z} return end
  if short == "TASK_VEHICLE_DRIVE_WANDER" then w.free[b] = true return end
  if short == "BRING_VEHICLE_TO_HALT" then w.halted[a] = true return end
  if short == "TASK_FLEE_PED" then w.fled = w.fled or {} w.fled[a] = b return end
  if short == "SET_BLOCKING_OF_NON_TEMPORARY_EVENTS" then w.deaf = w.deaf or {} w.deaf[a] = b return end
  if short == "TASK_COMBAT_PED" then w.fight = {a, b} return end
  if short == "TASK_START_SCENARIO_IN_PLACE_HASH" then w.pose[a] = b return end
  if short == "IS_PED_USING_SCENARIO_HASH" then return w.pose[a] == b end
  if short == "IS_PED_CUFFED" then return false end
  if short == "VI_RAISE_PLAYER_WANTED_LEVEL" then w.stars = b return end
  return nil
end
local function begin(o)
  o = o or {}
  w = {at = {[ME] = o.me or {x = 30, y = -30, z = 5}}, heading = {}, dead = {}, sits = {}, ours = {}, calls = {}, went = {}, goal = {}, free = {}, halted = {}, pose = {}, stars = 0, hour = o.hour or 12, day = 10, now = 1000000, later = {}, things = {},
    prompts = {}, talks = {}, lights = nil, field = o.field, luck = o.luck or .5, held = 0}
  local X = T.need("X")
  local n, stage = X.n, T.need("n", "=stage")
  X.n = fake
  T.set("n", fake, "=stage")
  local real = X.tick X.tick = function() if w.stepping then real() end end      -- only the test lets time pass
  T.later(function() X.n, X.tick = n, real T.set("n", stage, "=stage") end)
  T.keep(T.need("cfg"))
  local cfg = T.need("cfg")
  for k, v in pairs({on = true, own = true, crash = true, minutes = 2, road = true, forensics = true, light = true, bright = 50, lookers = 3, trouble = 1, press = false, interview = true, rules = true, notes = true, shrine = true, traces = true}) do cfg[k] = v end
  for k, v in pairs(o.cfg or {}) do cfg[k] = v end
  T.fakeVh("ticks", function() return w.now end)
  T.fakeVh("wait", function() end)
  T.fakeVh("after", function(ms, fn) w.later[#w.later + 1] = {at = w.now + ms, fn = fn} return #w.later end)
  T.fakeVh("has", function(what) return what ~= "mission" and what ~= "paused" end)
  T.fakeVh("paused", function() return false end)
  T.fakeVh("better", {running = function(id) return not (o.alone and id == "city-services") end, level = function() end})
  T.fakeVh("street", function() return "Ocean Drive", nil, "Vice Beach", "Vice City" end)
  T.fakeVh("road_near", function(p) if w.field then return nil end return {x = 0, y = p.y, z = 5}, 0 end)
  T.fakeVh("nearby_people", function() local l = {} for p in pairs(w.at) do if p ~= ME and p < 900100 then l[#l + 1] = p end end table.sort(l) return l end)
  T.fakeVh("nearby_vehicles", function() w.looks = (w.looks or 0) + 1 local l = {} for p in pairs(w.at) do if p >= 900100 and p < 900200 then l[#l + 1] = p end end table.sort(l) return l end)
  T.fakeVh("model_key", function(e) return e end)
  T.fakeVh("model_name", function(k) return k == 900190 and "police3" or k == COP and "s_m_x_aa_police_00" or k == ME and w.name or "somebody" end)
  T.fakeVh("find_model", function() return 7 end)
  T.fakeVh("story_person", function() return false end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("spawn_object", function(_, p) local e = BARRIER + #w.things w.things[#w.things + 1] = e w.at[e] = {x = p.x, y = p.y, z = p.z} return e end)
  T.fakeVh("release", function(e) w.at[e] = nil return true end) T.fakeVh("delete", function(e) w.at[e] = nil return true end)
  T.fakeVh("say", function(p, line) w.said = line return true end)
  T.fakeVh("prompt", function(q) q.id = 900700 + #w.prompts w.prompts[#w.prompts + 1] = q return q.id end)
  T.fakeVh("talk", function(q) w.talks[#w.talks + 1] = q return 900800 + #w.talks end)
  T.fakeVh("note_close", function(id) for _, q in ipairs(w.prompts) do if q.id == id then q.closed = true end end return true end)
  T.fakeVh("marker_add", function() return 5 end) T.fakeVh("marker_colour", function() end) T.fakeVh("marker_remove", function() w.unmarked = true end)
  T.fakeVh("hold_lights", function(list) w.lights = list w.held = w.held + 1 return true, 10, 0 end)
  T.fakeVh("outfit", function() return {mask = w.mask} end)
  T.fakeVh("cash_take", function(v) if w.poor then return false, "Not enough money" end w.spent = (w.spent or 0) + v return true end)
  T.fake("MISC::GET_FRAME_COUNT", 1)
  local st = T.need("st") for k in pairs(st) do st[k] = nil end st.open = {}
  T.set("sc", nil) T.set("pending", nil) T.set("shot", nil) T.set("wakeAt", 0) T.set("duty", {}) for _, name in ipairs({"worst", "lit", "stuck", "had"}) do T.set(name, {}) end
  local tape = T.need("tape") tape.said, tape.at = 0, 0
  T.need("people").forget() T.need("road").forget() T.need("trace").gone()
  T.later(function() T.set("sc", nil) T.set("pending", nil) T.need("people").forget() T.need("road").forget() local x = T.need("st") for k in pairs(x) do x[k] = nil end x.open = {} T.need("save")() end)
  local random = math.random
  T.need("_ENV").math.random = function(a, b) if not a then return w.luck end if b then return a end return 1 end
  T.later(function() T.need("_ENV").math.random = random end)
  T.mark()
end
local function sc() return T.need("sc") end
local function flush() for _ = 1, 4 do local l = w.later w.later = {} for _, x in ipairs(l) do if x.at <= w.now then x.fn() else w.later[#w.later + 1] = x end end end end
local function run(seconds) for _ = 1, seconds do w.now, w.stepping = w.now + 1000, true T.need("X").tick() w.stepping = false if sc() and sc().state == "closed" then T.need("trace").light(sc()) end flush() end end
local function hear(name, v) T.emit(name, v) T.wait(40) end
local function ask(v) v = v or {} hear("crime_scene_ask", {id = v.id or "a", from = "a test", kind = v.kind or "murder", at = v.at or AT, dead = v.dead or 1, hurt = v.hurt or 0, mine = v.mine}) end
local function state(role, what, crew) local job = sc()[role] for i, p in ipairs(crew or {}) do w.at[p] = {x = 2 + i, y = 0, z = 5} w.ours[p] = true end hear("service_state", {id = job.id, state = what, crew = crew and {tostring(crew[1]), tostring(crew[2])}}) end
local function there(role, i, key) hear("service_at", {id = sc()[role].id, n = i, key = key, ok = true}) end
local function shut(v)                           -- the whole way to a closed road
  ask(v) state("cordon", "working", {COP, SECOND}) run(1) there("cordon", 1, "line1") there("cordon", 2, "line2") run(3)
  return sc() and sc().state == "closed"
end
local function last(name) local _, v = T.sent(name) return v or {} end
local function people(...) for i, p in ipairs({...}) do w.at[p] = {x = 12 + i, y = 20, z = 5} end end

T.case("a road is closed", function()
  begin()
  ask{dead = 1}
  T.ok("two officers are asked for", last("service_ask").kind == "cordon" and last("service_ask").stay == 1200 and last("crime_scene").state == "closing", last("service_ask").kind)
  T.near("the road is as wide as it is", sc().plan.lines[1].half, 4, .6)
  T.ok("the lines lie sixteen metres off, on both sides", math.abs(math.abs(sc().plan.lines[1].at.y) - 16) < .1 and sc().plan.lines[1].at.y * sc().plan.lines[2].at.y < 0)
  run(3) T.ok("nothing stands there before they come", #w.things == 0)
  state("cordon", "working", {COP, SECOND}) local _, o = T.sent("service_order") T.ok("each is sent to a line", T.sent("service_order") == 2 and o.pose == "box_down")
  run(2) T.ok("still nothing: they have to walk there", #w.things == 0)
  there("cordon", 1, "line1") run(1) local one = #w.things
  T.ok("the first line goes up", one >= 3 and one <= 8 and sc().state == "closing", one)
  there("cordon", 2, "line2") run(3)
  T.ok("both stand: closed", sc().state == "closed" and last("crime_scene").state == "closed" and last("road_closed").on == true and last("road_closed").reach == 16)
  run(3) T.ok("nothing else begins there meanwhile", last("event_running").id == ID) T.ok("signs and cones before them, cones round the place", sc().laid.warn == "yes" and sc().laid.ring == "yes" and #w.things <= 34, #w.things)
  T.ok("none of it lies far away", (function() for _, e in ipairs(w.things) do if math.abs(w.at[e].y) > 45 or math.abs(w.at[e].x) > 10 then return false end end return true end)())
  T.need("cfg").forensics = false run(125)
  T.ok("after the time it is opened again", last("crime_scene").state == "opening")
  run(8) T.ok("nothing is left behind", (function() for _, e in ipairs(w.things) do if w.at[e] then return false end end return true end)() and last("road_closed").on == false and T.sent("service_done") > 0)
  state("cordon", "gone") T.ok("over", sc() == nil and last("crime_scene").state == "over" and w.unmarked == true, last("crime_scene").state)
end)
T.case("a place without a road, and a road that stays open", function()
  begin{field = true} T.ok("closed", shut() == true) run(2)
  T.ok("only a ring round it", sc().plan.lines == nil and #w.things == 8 and T.sent("road_closed") == 0, #w.things)
  T.ok("seven metres are inside, nine are not", T.need("road").inside(sc().plan, {x = 5, y = 0, z = 5}) and not T.need("road").inside(sc().plan, {x = 9, y = 0, z = 5}))
  begin{cfg = {road = false}} shut() T.ok("the switch: no line across the road", sc().plan.lines == nil and T.sent("road_closed") == 0)
end)
T.case("why nothing is closed", function()
  local function no(what, text) ask() T.ok(what, sc() == nil and last("crime_scene").state == "none" and tostring(last("crime_scene").why):find(text, 1, true) ~= nil, last("crime_scene").why) end
  begin{cfg = {on = false}} no("switched off", "switched off") begin() w.stars = 2 no("the police are after you", "after you") begin{alone = true} no("without City services", "City services")
  begin{me = {x = 0, y = -500, z = 5}} no("too far away", "far away") begin() ask{dead = 0, hurt = 0, kind = "assault"} T.ok("nothing bad enough", sc() == nil and last("crime_scene").why == "nothing bad enough")
  begin() T.fakeVh("has", function(what) return what ~= "paused" end) T.fakeVh("mission", function() return true end) no("a mission", "mission")
  begin() ask() state("cordon", "none") T.ok("no police free: nothing stands", sc() == nil and last("crime_scene").state == "none")
  begin() ask() ask{id = "b", at = {x = 5, y = 5, z = 5}, dead = 3} T.ok("the same place twice is one scene, the worse of both", sc().id == "a" and sc().dead == 3 and T.sent("service_ask") == 1)
  ask{id = "c", at = {x = 0, y = 90, z = 5}} T.ok("another place has to wait", last("crime_scene").id == "c" and last("crime_scene").state == "none")
end)
T.case("cars turn back", function()
  begin() shut()
  local CAR, DRIVER = 900110, 900030
  w.at[CAR], w.heading[CAR], w.sits[DRIVER], w.at[DRIVER] = {x = 1, y = 50, z = 5}, math.pi, CAR, {x = 1, y = 50, z = 5}      -- 34 m before the line, towards it
  run(2) T.ok("the driver slows down", (w.calls["TASK::SET_DRIVE_TASK_CRUISE_SPEED"] or 0) == 1 and last("person_held").who == tostring(DRIVER))
  w.at[CAR].y = 30 run(2) T.ok("stops before the barrier", w.halted[CAR] == true)
  run(3) T.ok("and drives back where they came from", w.goal[CAR] ~= nil and w.goal[CAR].y > 100, w.goal[CAR] and w.goal[CAR].y)
  run(2) T.ok("then goes on as before", w.free[CAR] == true and last("person_held").on == false and select(2, T.need("road").count()) == 1)
  local P, Q = 900190, 900031
  w.at[P], w.heading[P], w.sits[Q], w.at[Q] = {x = 1, y = 30, z = 5}, math.pi, P, {x = 1, y = 30, z = 5} run(3) T.ok("a police car may pass", not w.halted[P])
  local A, B = 900111, 900032
  w.at[A], w.heading[A], w.sits[B], w.at[B] = {x = 1, y = 30, z = 5}, 0, A, {x = 1, y = 30, z = 5} run(2) T.ok("who drives away is left alone", not w.halted[A] and not w.goal[A])
  begin() ask() w.at[CAR], w.heading[CAR], w.sits[DRIVER], w.at[DRIVER] = {x = 1, y = 3, z = 5}, 0, CAR, {x = 1, y = 3, z = 5}
  state("cordon", "working", {COP, SECOND}) run(2) T.ok("who is inside when it is closed is let out first", w.goal[CAR] and math.abs(w.goal[CAR].y) > 40, w.goal[CAR] and w.goal[CAR].y)
end)
T.case("forensics", function()
  begin() shut() run(10)
  T.ok("forensics is asked for", last("service_ask").kind == "forensics" and #sc().traces >= 3)
  state("forensics", "working", {LAB, EYE}) run(1)
  local _, o = T.sent("service_order") T.ok("both go to the first trace", o.id == sc().forensics.id and o.pose == "camera")
  there("forensics", 1, 1) run(4) T.ok("a marker stands there, and nothing is known yet", sc().traces[1].marker == true and T.sent("crime_scene_find") == 0)
  run(8) local v = last("crime_scene_find") T.ok("a find, as a sentence", v.n == 1 and v.what == "casings" and #v.text > 10 and v.about == "other" and last("crime_scene").finds == 1, v.text)
  for i = 2, #sc().traces do there("forensics", 1, i) run(12) end
  T.ok("all of them, then they leave", T.need("trace").count(sc()) == #sc().traces and sc().forensics.done == true, T.need("trace").count(sc()))
  begin() shut() run(10) state("forensics", "none") run(45) T.ok("nobody comes: the officers write down what they see", T.sent("crime_scene_find") == 1)
  begin() shut() run(10) state("forensics", "working", {LAB, EYE}) run(60) T.ok("they cannot get there: they look from where they are", T.sent("crime_scene_find") >= 1)
end)
T.case("light at night", function()
  begin{hour = 23} shut() run(3)
  T.ok("two masts and a generator", sc().lamp and #sc().lamp == 3)
  T.ok("three lights, held by the game", w.lights and #w.lights == 3 and w.lights[1].intensity == 15000 and w.lights[1].range <= 60, w.lights and w.lights[1].intensity)
  T.need("cfg").bright = 200 run(1) T.ok("as bright as you set it, never too bright for the game", w.lights[1].intensity == 60000)
  w.hour = 8 run(1) T.ok("off in the morning", #w.lights == 0)
  begin{hour = 23} shut() run(3) T.need("openUp")("a test") T.ok("off when it is opened", #w.lights == 0)
  begin{hour = 23, cfg = {light = false}} shut() run(3) T.ok("the switch", sc().lamp == nil and w.lights == nil)
  begin{hour = 12} shut() run(3) T.ok("by day none", sc().lamp == nil)
end)
T.case("people look on", function()
  begin() people(900021, 900022, 900023, 900024) shut() run(20)
  T.ok("three of them, no more", T.need("people").count() == 3, T.need("people").count())
  T.ok("they stand before the barriers", (function() for _, g in ipairs(T.need("people").lookers()) do if T.need("road").inside(sc().plan, g.to) then return false end end return true end)())
  local _, h = T.sent("person_held") T.ok("no other mod takes them meanwhile", h.on == true)
  run(110) T.ok("nobody stays for ever, and the same one does not come twice", T.need("people").count() <= 1, T.need("people").count())
  begin() people(900021, 900022) shut() run(10) w.shoots = ME run(1) T.ok("shots: they are let go at once", T.need("people").count() == 0)
  T.ok("and they hear the shots and run: nobody films on", w.fled and w.fled[900021] == ME and w.fled[900022] == ME and w.deaf[900021] == false and w.deaf[900022] == false)
  begin{cfg = {lookers = 0}} people(900021) shut() run(10) T.ok("the slider at none", T.need("people").count() == 0)
end)
T.case("somebody makes trouble", function()
  local function make(kind, luck)
    begin{luck = luck or .5} people(900021, 900022) shut() sc().asksDone = true run(12) w.at[COP] = {x = 0, y = 14, z = 5} w.at[SECOND] = {x = 0, y = -14, z = 5}
    T.need("people").make(kind) run(1)
    return T.need("people").trouble()
  end
  local x = make("relative") T.ok("it begins with a sign", x and x.step == "sign" and T.told("shouts a name"), T.notices())
  run(8) T.ok("then they go in, and an officer goes to them", x.step ~= "sign" and last("service_order").key == "stop" and w.went[x.ped] ~= nil)
  run(25) T.ok("led back, and let go", T.need("people").trouble() == nil and last("service_order").key == "post", last("service_order").key)
  x = make("angry") run(8) w.at[COP] = w.at[x.ped] w.at[SECOND] = w.at[x.ped] run(2) T.ok("the angry one goes at the officer", w.fight and w.fight[1] == x.ped)
  run(4)
  T.ok("and is arrested", T.need("people").trouble() == nil and T.need("X").arrest.has(x.ped) and last("suspect_ready").who == tostring(x.ped) and (w.calls["TASK::TASK_ARREST_PED"] or 0) == 1)
  T.need("X").arrest.stop("the test is over")
  begin{cfg = {trouble = 1}, luck = 0} shut() T.ok("never means never", sc().trouble == nil) begin{cfg = {trouble = 2}, luck = .05} shut() T.ok("rarely: about one place in eight", sc().trouble ~= nil)
  begin{cfg = {trouble = 2}, luck = .13} shut() T.ok("and mostly nobody", sc().trouble == nil)
end)
T.case("you are the police there", function()
  begin() people(900021) shut() run(12) hear("duty_role", {from = "a test", role = "police", on = true})
  T.need("people").make("film") run(8) hear("duty_role", {from = "a test", role = "police", on = true}) run(1)
  local q = w.prompts[#w.prompts] T.ok("you may speak to them", q and q.text == "Speak to them") if not q then return end
  q.on_use() local t = w.talks[#w.talks] T.ok("three ways", t and #t.options == 3) t.on_answer("calm")
  T.ok("calmly: it is over", T.need("people").trouble() == nil and T.told("delete it"), T.notices())
  w.at[ME] = {x = 1, y = 1, z = 5} T.mark() hear("duty_role", {from = "a test", role = "police", on = true}) run(5) T.ok("on duty the tape is not for you", T.sent("offence") == 0 and not T.told("crime scene"))
end)
T.case("behind the tape", function()
  begin() shut() T.mark() w.at[ME] = {x = 2, y = 9, z = 5} run(1) T.ok("a warning first", T.told("Go back behind the tape") and T.sent("offence") == 0, T.notices())
  run(10) T.ok("then the last one", T.told("Last warning") and T.sent("offence") == 0) run(10)
  T.ok("then it is an offence", last("offence").grade == 1 and last("offence").what == "Crossing a police line" and last("offence").fine == 120) run(30) T.ok("once", T.sent("offence") == 1)
  begin() shut() w.at[ME] = {x = 1, y = 1, z = 5} run(22) T.ok("on the place itself it is worse", last("offence").grade == 2)
  begin{me = {x = 2, y = 5, z = 5}} shut() run(18) T.ok("who was there before gets time to go", T.told("walk to the other side") and T.sent("offence") == 0, T.notices())
  begin{cfg = {rules = false}} shut() w.at[ME] = {x = 1, y = 1, z = 5} run(30) T.ok("the switch", T.sent("offence") == 0)
end)
T.case("the press", function()
  begin{cfg = {press = true}, luck = .1} people(900021) shut() run(33) T.ok("a team comes", last("service_ask").kind == "press", last("service_ask").kind)
  state("press", "working", {ASKS, FILMS}) people(900022, 900023) run(1) T.ok("pictures first", last("service_order").pose == "camera")
  run(24) T.ok("the officer says something", last("crime_scene_quote").who == "officer", last("crime_scene_quote").who) run(14) T.ok("then somebody who stood there", last("crime_scene_quote").who == "witness", last("crime_scene_quote").who)
  w.at[ME] = {x = 6, y = 22, z = 5} w.at[ASKS] = {x = 4, y = 20, z = 5} run(8)
  local q for _, t in ipairs(w.talks) do if t.name == "Reporter" then q = t end end
  T.ok("and you", q ~= nil and #q.options == 3) if not q then return end
  q.on_answer("nothing") local v = last("crime_scene_quote") T.ok("your words, for the paper", v.who == "player" and v.answer == "nothing" and v.area == "Vice Beach" and #v.text > 5, v.text)
  run(4) T.ok("then they pack up", last("service_done").id == sc().press.id)
end)
T.case("the second officer asks somebody who saw it", function()
  begin() people(900021) shut() run(29) local _, o = T.sent("service_order") T.ok("the second one goes to somebody at the tape", o.n == 2 and o.key == "ask" and o.pose == "notes", o.key) if o.key ~= "ask" then return end
  local before = #sc().traces there("cordon", 2, "ask") run(13) local v = last("crime_scene_find") T.ok("and hears something", #sc().traces == before + 1 and v.what == "witness" and v.n == before + 1 and v.text:find("A witness", 1, true) == 1, v.text)
  T.ok("then back to the line", last("service_order").key == "post" and last("service_order").n == 2) run(40) T.ok("once", #sc().traces == before + 1)
  begin() people(900021) shut() sc().guilty = {id = "o1", mask = true} run(29) there("cordon", 2, "ask") run(13) T.ok("a covered face: nobody knows it", last("crime_scene_find").points == 6, last("crime_scene_find").text)
  begin() people(900021) shut() run(29) hear("service_at", {id = sc().cordon.id, n = 2, key = "ask", ok = false}) run(2) T.ok("no way there: back to the line", sc().asks == nil and last("service_order").key == "post")
end)
T.case("the line at the top: traces, and whom you can go to", function()
  begin{cfg = {press = true, interview = true}} people(900021) T.wait(1200) T.need("X").line() T.ok("no scene, no line", T.task("crime-scene") == nil) shut() run(12) w.at[ME] = {x = 6, y = 22, z = 5}
  T.need("X").line() local s = tostring(T.task("crime-scene")) T.ok("how many traces, and somebody to ask", s:find("Traces %d of %d") ~= nil and s:find("Somebody at the tape to ask", 1, true) ~= nil, s) T.shot("crime scene line")
  local g = T.need("people").lookers()[1] g.asked_ = true T.need("X").line() s = tostring(T.task("crime-scene")) T.ok("asked: what goes on there", s:find("to ask", 1, true) == nil and s:find("police", 1, true) ~= nil, s)
  sc().press = {id = "p", state = "working", step = 3, crew = {}} state("press", "working", {ASKS, FILMS}) T.need("X").line() s = tostring(T.task("crime-scene")) T.ok("the press waits for you", s:find("The press wants a word", 1, true) ~= nil, s)
end)
T.case("the officer and the others", function()
  begin() people(900021) shut() run(12) local g = T.need("people").lookers()[1] w.at[ME] = {x = g.to.x + 1, y = g.to.y, z = 5} w.at[COP] = {x = g.to.x + 2, y = g.to.y, z = 5} run(2)
  local byText = {} for _, q in ipairs(w.prompts) do byText[q.text] = q end
  T.ok("both can be asked", byText["Talk to the officer"] ~= nil and byText["Ask what happened"] ~= nil)
  T.mark() byText["Ask what happened"].on_use() T.ok("a rumour", T.notices() ~= "" and g.asked_ == true, T.notices())
  byText["Talk to the officer"].on_use() local q = w.talks[#w.talks] T.ok("you did nothing: you cannot say it was you", q and #q.options == 3)
  local before = T.need("trace").count(sc()) q.on_answer("saw") T.ok("what you saw is a trace more", T.need("trace").count(sc()) == before + 1 and T.told("more than most"))
end)
T.case("it was you", function()
  begin() w.shoots = ME run(1) w.shoots = nil w.mask = true
  hear("offence", {id = "o1", from = "police-supremacy", what = "killing somebody", grade = 3, violent = true, gun = true})
  T.ok("remembered, and nobody has come yet", T.need("pending") ~= nil and sc() == nil) w.at[ME] = {x = 31, y = -30, z = 5} run(1)
  local q = w.prompts[1] T.ok("the cartridge cases can be picked up", q and q.text == "Pick up the cartridge cases") if q then q.on_use() end
  w.at[ME] = {x = 31, y = -100, z = 5} run(35) T.ok("then somebody finds them", sc() ~= nil and sc().kind == "murder" and sc().guilty.picked == true and sc().dead == 1)
  local casing for _, f in ipairs(sc().traces) do if f.what == "casings" then casing = f end end T.ok("the cases are gone, and that is seen", casing and casing.points == 8, casing and casing.text)
  for i in ipairs(sc().traces) do T.need("trace").found(sc(), i) end T.ok("the traces are about you", last("crime_scene_find").about == "player")
  local sum = T.need("trace").sum(sc()) sc().state = "closed" T.need("finish")("done") T.ok("the court hears of it", last("record_set").id == "o1" and last("record_set").found == math.min(30, sum // 3), last("record_set").found)
  w.day = 13 T.need("st").shrine = nil run(1) T.ok("days later: a result", last("crime_scene_result").state == (sum >= 45 and "known" or "cold") and #T.need("st").open == 0, last("crime_scene_result").state)
  begin{me = {x = 2, y = 0, z = 5}} hear("offence", {id = "o2", from = "police-supremacy", what = "killing somebody", grade = 3, violent = true}) w.at[ME] = {x = 900, y = 0, z = 5} run(35)
  T.ok("you are far away: closed when you come back", sc() == nil and T.need("st").asleep ~= nil and T.need("pending") == nil)
  w.at[ME] = {x = 2, y = -190, z = 5} run(1) T.ok("not from so far", sc() == nil) w.at[ME] = {x = 2, y = -155, z = 5} run(1) T.ok("now it is, and the car stands across the road already", sc() and last("service_ask").parked ~= nil and math.abs(last("service_ask").parked.h) == 90, last("service_ask").parked and last("service_ask").parked.h)
  begin() w.stars = 2 ask{id = "f", dead = 2, mine = true} T.ok("a fight, and they still look for you: later", sc() == nil and last("crime_scene").state == "none" and T.need("st").asleep ~= nil) run(40) T.ok("still", sc() == nil)
  w.stars = 0 run(2) T.ok("nobody looks for you any more: now it is closed off", sc() and sc().id == "f" and sc().dead == 2, sc() and sc().id)
  begin{cfg = {own = false}} hear("offence", {id = "o3", from = "police-supremacy", what = "killing somebody", grade = 3, violent = true}) T.ok("the switch", T.need("pending") == nil)
end)
T.case("it was you, and the matter got worse meanwhile", function()
  local function again(what, gun) hear("offence", {id = "o1", from = "police-supremacy", what = what, grade = 3, violent = true, gun = gun}) end
  begin() again("killing somebody") again("killing somebody") w.at[ME] = {x = 31, y = -100, z = 5} run(35)      -- told again when a pursuit becomes one matter
  T.ok("one death told twice stays one", sc() ~= nil and sc().dead == 1, sc() and sc().dead)
  begin() again("attacking an officer") again("killing an officer", true) w.at[ME] = {x = 31, y = -100, z = 5} run(35)
  T.ok("an officer, first attacked and then killed: somebody lies there", sc() ~= nil and sc().kind == "murder" and sc().dead == 1 and sc().guilty.gun == true, sc() and sc().kind .. ", " .. sc().dead)
  begin() again("killing somebody") again("killing several people") again("killing an officer") w.at[ME] = {x = 31, y = -100, z = 5} run(35)
  T.ok("several are several, whatever comes after", sc() ~= nil and sc().dead == 2, sc() and sc().dead)
end)

T.case("a lie, a confession, and pride", function()
  begin() shut() sc().guilty = {id = "o1"} local pl = T.need("people") w.at[COP] = {x = 30, y = -32, z = 5} run(2)
  local q for _, p in ipairs(w.prompts) do if p.text == "Talk to the officer" then q = p end end T.ok("the officer can be asked", q ~= nil) if not q then return end
  q.on_use() w.talks[#w.talks].on_answer("saw") T.ok("a lie at the right time helps", sc().spoilt == 12 and T.told("tall one"), T.notices())
  q.on_use() w.talks[#w.talks].on_answer("me") T.ok("you say it was you", last("record_set").confessed == true and last("record_set").id == "o1" and w.stars == 1 and sc().solved == true)
  local trace, st = T.need("trace"), T.need("st") st.open = {} trace.close(sc()) T.ok("the file knows it", #st.open == 1 and st.open[1].owned == true)
  st.open[1].due = 0 T.mark() trace.results() local _, r = T.sent("crime_scene_result") r = r or last("crime_scene_result")
  T.ok("and nobody writes that it was never solved", r and r.state == "caught" and r.text == trace.SAID.caught[2], r and r.text)
  sc().guilty = nil sc().solved = true trace.close(sc()) T.ok("Cases told the end already: no second one", #st.open == 0, #st.open)
end)
T.case("you leave and come back", function()
  begin() shut() T.need("trace").found(sc(), 1) local id = sc().id w.at[ME] = {x = 30, y = -300, z = 5} run(1)
  T.ok("far away nothing stands there", sc() == nil and T.need("st").asleep.id == id and (function() for _, e in ipairs(w.things) do if w.at[e] then return false end end return true end)())
  T.ok("for the others it is still closed", last("crime_scene").state == "closed", last("crime_scene").state)
  hear("player_spawned", {}) T.ok("a load does not end it", type(T.need("st").asleep) == "table" and T.need("st").asleep.id == id)
  w.at[ME] = {x = 30, y = -150, z = 5} run(1) T.ok("it stands there again, with what was found", sc() and sc().id == id and T.need("trace").count(sc()) == 1)
  w.at[ME] = {x = 30, y = -300, z = 5} run(1) w.hour, w.day = 23, 11 run(1) T.ok("the next day it is over, and the file is open", T.need("st").asleep == nil and #T.need("st").open == 1)
end)
T.case("candles", function()
  begin() shut() sc().state = "closed" T.need("trace").found(sc(), 1) T.need("finish")("done") T.ok("somebody died: there will be candles", T.need("st").shrine ~= nil)
  w.things = {} w.at[ME] = {x = 30, y = -90, z = 5} run(1) T.ok("they stand there when nobody looks", #w.things == 3 and T.need("trace").shrineOn(), #w.things)
  local q = w.prompts[#w.prompts] q.on_use() T.ok("you can lay down flowers", w.spent == 10 and T.need("st").shrine.yours ~= nil and T.told("nods to you"))
  w.poor = true T.need("st").shrine.yours = nil q.on_use() T.ok("not without money", T.need("st").shrine.yours == nil) w.day = 14 run(1) T.ok("after three days they are gone", T.need("st").shrine == nil and not T.need("trace").shrineOn())
end)
T.case("out of an incident of the city", function()
  local function inc(v) v.id, v.at = v.id or "i", AT v.police = v.police or "here" hear("incident_state", v) end
  begin() inc{kind = "violence", state = "open", hurt = 2, police = "coming"} T.ok("not while it is dangerous", sc() == nil) inc{kind = "violence", state = "safe", hurt = 1} T.ok("safe, and the police are there: closed off", sc() ~= nil and sc().kind == "assault" and sc().from == ID)
  begin{cfg = {crash = false}} inc{kind = "crash", state = "safe", hurt = 3} T.ok("an accident is no crime", sc() == nil) inc{id = "f", kind = "fire", state = "safe", hurt = 1} T.ok("nor is every fire", sc() == nil)
  hear("incident_done", {id = "f", what = "cause", n = 1}) inc{id = "f", kind = "fire", state = "clear", hurt = 0} T.ok("one that somebody lit is", sc() ~= nil and sc().kind == "arson", sc() and sc().kind)
end)
T.case("who may pass", function()
  begin() shut() run(3) local before = #w.things
  local CAR, DRIVER = 900110, 900030
  w.at[CAR], w.heading[CAR], w.sits[DRIVER], w.at[DRIVER], w.ours[DRIVER], w.speed = {x = 1, y = 50, z = 5}, math.pi, CAR, {x = 1, y = 50, z = 5}, true, {[CAR] = 9}
  run(1) local l = sc().plan.lines[1].at.y > 0 and 1 or 2 T.ok("an ambulance comes: the line opens", sc().laid[l] == "open" and sc().laid[3 - l] == "yes" and sc().state == "closed", tostring(sc().laid[l]))
  T.ok("nobody turns it back", not w.halted[CAR] and last("service_order").pose == "flagger")
  w.at[CAR].y = 15 run(4) T.ok("open as long as it stands in the way", sc().laid[l] == "open") w.at[CAR].y, w.speed[CAR] = 4, 0 run(5)
  T.ok("closed again behind it", sc().laid[l] == "yes" and #w.things > before, #w.things) run(3) T.ok("and it stays closed while it stands there", sc().laid[l] == "yes" and sc().gates == 1, sc().gates)
  w.heading[CAR], w.speed[CAR] = 0, 5 w.at[CAR].y = 8 run(1) T.ok("it opens to let it out as well", sc().laid[l] == "open") w.at[CAR].y = 60 run(5) T.ok("closed", sc().laid[l] == "yes")
  w.ours[DRIVER] = nil w.heading[CAR] = math.pi w.at[CAR].y = 30 run(3) T.ok("anybody else has to turn round", w.halted[CAR] == true and sc().laid[l] == "yes")
end)
T.case("a bad accident", function()
  local function inc(v) v.id, v.at, v.kind, v.police = "i", AT, "crash", v.police or "here" hear("incident_state", v) end
  begin{cfg = {press = true}} inc{state = "open", hurt = 1, trapped = 1, danger = true} T.ok("not while there is danger", sc() == nil) inc{state = "safe", hurt = 1, trapped = 0}
  T.ok("somebody was trapped: the road is closed", sc() and sc().kind == "accident" and last("crime_scene").id == "i", last("crime_scene").state)
  if not sc() then return end
  state("cordon", "working", {COP, SECOND}) run(1) there("cordon", 1, "line1") there("cordon", 2, "line2") run(20)
  T.ok("no forensics, and no traces", sc().state == "closed" and sc().forensics == nil and #sc().traces == 0 and last("crime_scene").text == "Closed until everybody is helped", last("crime_scene").text)
  run(130) T.ok("as long as it takes", sc() and sc().state == "closed") inc{state = "clear", hurt = 0} run(17) T.ok("everybody is helped: open again", sc() and sc().state == "opening") inc{state = "safe", hurt = 2} run(8) state("cordon", "gone")
  inc{state = "safe", hurt = 2} T.ok("no file is left, and it is not closed twice", sc() == nil and #T.need("st").open == 0 and T.need("st").shrine == nil)
  begin{cfg = {crash = false}} inc{state = "safe", hurt = 3} T.ok("the switch", sc() == nil)
  begin() inc{state = "safe", hurt = 1} T.ok("one person who is hurt closes no road", sc() == nil)
  begin() inc{state = "safe", hurt = 2, mine = true} T.ok("two do", sc() ~= nil) if not sc() then return end
  state("cordon", "working", {COP, SECOND}) run(1) there("cordon", 1, "line1") there("cordon", 2, "line2") run(3) w.at[ME] = {x = 1, y = 3, z = 5} T.mark() run(40) T.ok("you were in it: nobody sends you away", T.sent("offence") == 0)
  w.at[ME] = {x = 30, y = -300, z = 5} run(1) T.ok("far away: it does not wait for you", sc() == nil and T.need("st").asleep == nil)
end)
T.case("the end, whatever happens", function()
  begin() people(900021) shut() run(8) T.need("cfg").on = false run(1) T.ok("switched off: all is gone", sc() == nil and T.need("people").count() == 0 and (function() for _, e in ipairs(w.things) do if w.at[e] then return false end end return true end)())
  begin() shut() w.dead[ME] = true run(1) T.ok("you die", sc() == nil and last("crime_scene").state == "over")
  begin() shut() state("cordon", "gone") T.ok("the officers are gone: open again", sc() == nil and last("road_closed").on == false)
end)
T.case("ends that left something behind: a load, nobody there, a mission", function()
  begin() people(900021) shut() run(12) local g = T.need("people").lookers()[1]
  w.at[ME] = {x = g.to.x + 1, y = g.to.y, z = 5} w.at[COP] = {x = g.to.x + 2, y = g.to.y, z = 5} run(2)
  local asked, wander = #w.prompts, w.calls["TASK::TASK_WANDER_STANDARD"] or 0
  hear("player_spawned", {})
  T.ok("a load while it stands: the marker on the map goes", sc() == nil and w.unmarked == true)
  T.ok("no question stays on the screen", asked > 0 and (function() for _, q in ipairs(w.prompts) do if not q.closed then return false end end return true end)(), asked)
  T.ok("who looked on walks on", T.need("people").count() == 0 and (w.calls["TASK::TASK_WANDER_STANDARD"] or 0) > wander, (w.calls["TASK::TASK_WANDER_STANDARD"] or 0) - wander)
  begin() shut() local CAR, DRIVER = 900110, 900030
  w.at[CAR], w.heading[CAR], w.sits[DRIVER], w.at[DRIVER] = {x = 1, y = 50, z = 5}, math.pi, CAR, {x = 1, y = 50, z = 5} run(2)
  hear("player_spawned", {}) T.ok("and a driver who was held drives on", w.free[CAR] == true and T.need("road").count() == 0)
  begin() shut() T.need("trace").found(sc(), 1) local writes, set = 0, vh.store.set
  local store = T.need("_ENV").vh.store local real = store.set store.set = function(...) writes = writes + 1 return real(...) end T.later(function() store.set = real end)
  w.nobody = true run(3) T.ok("nobody is there, as while the game loads: nothing is ended, nothing written", sc() ~= nil and writes == 0, writes)
  w.nobody = nil run(1) T.ok("and it goes on afterwards", sc() ~= nil and sc().state == "closed")
  store.set = real
  begin() shut() T.need("trace").found(sc(), 1) T.fakeVh("has", function(what) return what ~= "paused" end) T.fakeVh("mission", function() return w.mission or false end)
  w.mission = true run(1) T.ok("a mission begins: everything goes at once, and the file stays", sc() == nil and #T.need("st").open == 1 and (function() for _, e in ipairs(w.things) do if w.at[e] then return false end end return true end)())
  w.things = {} w.at[ME] = {x = 30, y = -90, z = 5} w.day = 12 T.mark() run(2)
  T.ok("in the mission no result comes and no candles are put up", T.sent("crime_scene_result") == 0 and #w.things == 0 and #T.need("st").open == 1, #w.things)
  hear("offence", {id = "m1", from = "police-supremacy", what = "killing somebody", grade = 3, violent = true}) T.ok("what a mission asks of you is not looked into", T.need("pending") == nil)
  w.mission = nil run(2) T.ok("after it both come", T.sent("crime_scene_result") == 1 and #w.things >= 3, #w.things)
  begin() shut() run(3) w.looks = 0 run(5) T.ok("the cars around are asked for once a second, not twice", w.looks == 5, w.looks)
end)
T.case("what one of the two did is not the other one's doing", function()
  begin() w.name = "Jason" w.shoots = ME run(1) w.shoots = nil
  hear("offence", {id = "o1", from = "police-supremacy", what = "killing somebody", grade = 3, violent = true, gun = true})
  w.at[ME] = {x = 31, y = -100, z = 5} run(35) T.ok("his doing is remembered as his", sc() ~= nil and sc().guilty.who == "jason", sc() and tostring(sc().guilty.who))
  if not sc() then return end
  state("cordon", "working", {COP, SECOND}) run(1) there("cordon", 1, "line1") there("cordon", 2, "line2") run(3)
  local at = sc().at w.name = "Lucia" w.at[ME] = {x = at.x + 9, y = at.y + 30, z = 5} w.at[COP] = {x = at.x + 10, y = at.y + 30, z = 5} run(2)
  local q for _, p in ipairs(w.prompts) do if p.text == "Talk to the officer" and not p.closed then q = p end end
  T.ok("she can ask the officer", q ~= nil) if not q then return end
  q.on_use() local o = w.talks[#w.talks] local me = false for _, x in ipairs(o.options) do if x.id == "me" then me = true end end
  T.ok("she cannot say it was her", not me, #o.options)
  w.name = "Jason" q.on_use() o = w.talks[#w.talks] me = false for _, x in ipairs(o.options) do if x.id == "me" then me = true end end T.ok("he can", me)
  for i in ipairs(sc().traces) do sc().traces[i].points = 30 T.need("trace").found(sc(), i) end sc().state = "closed" T.need("finish")("done")
  T.ok("the file knows whose it is", T.need("st").open[1] and T.need("st").open[1].who == "jason")
  w.name = "Lucia" w.day = 13 T.need("st").shrine = nil T.mark() run(1)
  T.ok("the result is news for her, not a charge", last("crime_scene_result").state == "known" and not T.told("it was you"), T.notices())
end)
-- Counted, not estimated: every question to the game, every look around (nearby_people, nearby_vehicles), every write to the save and every
-- event sent while a closed road stands for ten seconds, with six people who could look on, four cars that come towards it, forensics and
-- the light at night. The test lets a second pass as the mod's own clock does: one look of the scene, two of the light.
T.case("what a second costs", function()
  begin{hour = 23}
  people(900021, 900022, 900023, 900024, 900025, 900026)
  if not T.ok("the road is closed", shut()) then return end
  for i = 1, 4 do local car, driver = 900110 + i, 900030 + i w.at[car], w.heading[car], w.sits[driver], w.at[driver] = {x = 1, y = 40 + i * 12, z = 5}, math.pi, car, {x = 1, y = 40 + i * 12, z = 5} end
  run(4)
  local v, c = T.need("_ENV").vh, {looks = 0, writes = 0, events = 0}
  local function counted(k, fn) return function(...) c[k] = c[k] + 1 return fn(...) end end
  T.fakeVh("emit", counted("events", v.emit)) T.fakeVh("nearby_people", counted("looks", v.nearby_people)) T.fakeVh("nearby_vehicles", counted("looks", v.nearby_vehicles))
  local set = v.store.set v.store.set = counted("writes", set) T.later(function() v.store.set = set end)
  w.calls = {}
  for _ = 1, 10 do run(1) if sc() and sc().state == "closed" then T.need("trace").light(sc()) end end
  local natives, most = 0, {}
  for name, k in pairs(w.calls) do natives = natives + k most[#most + 1] = {name, k} end
  table.sort(most, function(a, b) return a[2] > b[2] or a[2] == b[2] and a[1] < b[1] end)
  for i = 1, math.min(#most, 6) do most[i] = string.format("%s %.0f", most[i][1]:match("::(.*)") or most[i][1], most[i][2] / 10) end
  T.value("cost a second, a closed road with six people and four cars", string.format("%.0f natives, %.1f looks around, %.1f writes to the save, %.1f events; most: %s", natives / 10, c.looks / 10, c.writes / 10, c.events / 10, table.concat(most, ", ", 1, math.min(#most, 6))))
  T.ok("the scene still stands, with people who look on", sc() ~= nil and sc().state == "closed" and T.need("people").count() > 0, sc() and sc().state)
  T.ok("the save is written when something changes, not every second", c.writes <= 4, c.writes .. " writes in ten seconds")
  T.ok("one look for people and one for cars a second, at most", c.looks <= 20, c.looks .. " looks in ten seconds")
  T.ok("a closed road asks the game less than 150 times a second", natives / 10 <= 150, natives / 10)
end)

T.case("in the game: barriers on a real road", function()
  if T.rehearsal then return T.skip("the barriers on a real road", "only in the game") end
  local S = T.need("S") T.keep(S) S.mayCall = function() return false end S.called()
  local me = S.me() local p = S.pos(me) local road, trace = T.need("road"), T.need("trace")
  local r, deg = vh.road_near(p)
  if not r or S.far(r, p) > 60 then return T.skip("the barriers on a real road", "no road here") end
  local plan = road.plan({x = r.x, y = r.y, z = r.z})
  T.game("two lines across the road", plan.lines ~= nil, plan.lines and string.format("%.1f and %.1f m wide", plan.lines[1].half * 2, plan.lines[2].half * 2))
  if not plan.lines then return end
  local h = S.hour() local sets = {road.lay(plan, 1), road.lay(plan, 2)} T.wait(1500)
  for i, set in ipairs(sets) do T.game("line " .. i .. " stands", #set >= 3 and math.abs(S.pos(set[1]).z - plan.lines[i].at.z) < 1.5, #set) T.value("line " .. i .. " height", S.pos(set[1]).z - plan.lines[i].at.z) end
  T.shot("crime-scene-line") T.look("the barriers stand across the road, side by side and facing the traffic")
  local s = {at = plan.at, plan = plan} local lamp = S.things((function() local l = {} for i, q in ipairs(trace.lamps(s)) do l[i] = {model = {"prop_am_floodlight_01a", "prop_am_floodlight_03a"}, at = q, heading = 0} end return l end)()) T.wait(500)
  for _, share in ipairs({.2, .5, 1}) do
    local ok, frames, missed = vh.hold_lights(trace.list(s, share), 1000) T.wait(700)
    T.game("light at " .. share, ok == true, tostring(frames) .. " pictures, " .. tostring(missed) .. " missed") T.value("hour", h) T.shot("crime-scene-light-" .. math.floor(share * 100))
  end
  vh.hold_lights({}) S.strike(lamp) for _, set in ipairs(sets) do S.strike(set) end
  T.look("three pictures of the light, darkest first: which strength looks right at night")
end)
T.case("behind the tape when nobody else collects fines", function()
  local function nobody() T.fakeVh("better", {running = function(id) return id ~= "police-supremacy" and id ~= "court" end, level = function() end}) end
  begin() nobody() shut() T.purse(1000) T.mark() w.at[ME] = {x = 2, y = 9, z = 5} run(21)
  T.ok("the fine is taken here, once, and the others hear that it is paid", w.spent == 120 and T.sent("offence") == 1 and last("offence").due == 0 and T.told("That costs you something"), "$" .. tostring(w.spent) .. ", " .. T.notices())
  begin() nobody() shut() T.purse(0) T.mark() w.at[ME] = {x = 2, y = 9, z = 5} run(21)
  T.ok("nothing on you: the officer does not say that it costs", T.sent("offence") == 1 and w.spent == nil and last("offence").due == 120 and T.told("You have no money on you") and not T.told("That costs you something"), T.notices())
  begin() shut() T.purse(1000) T.mark() w.at[ME] = {x = 2, y = 9, z = 5} run(21)
  T.ok("with Police Supremacy or Court the fine is theirs to take", w.spent == nil and T.sent("offence") == 1 and last("offence").due == nil and T.told("That costs you something"), "$" .. tostring(w.spent))
end)
T.case("how long a place stays closed, and how soon a deed is found, are settings", function()
  begin() T.ok("eight hours and thirty seconds, as before", T.need("cfg").stays == 8 and T.need("cfg").found == 30, tostring(T.need("cfg").stays))
  T.slide("Closed while I am away", 2) shut()
  local s = sc() T.ok("two hours: a place closed now is closed for 120 minutes of the game", s and math.abs(s.till - T.need("S").minute() - 120) <= 2, s and s.till - T.need("S").minute())
  T.slide("Closed while I am away", 8)
end)
