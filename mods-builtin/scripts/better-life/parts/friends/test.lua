-- Test of Friends (docs/mod-tests.md): a number, a call, a meeting in every way it can end, and what it does to the friendship.
local ID, BUNDLE = "friends", "@better-life/main.lua"
local TURN, ENTER, LEAVE, FOLLOW, WANDER = "TASK::TASK_TURN_PED_TO_FACE_ENTITY", "TASK::TASK_ENTER_VEHICLE", "TASK::TASK_LEAVE_ANY_VEHICLE", "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", "TASK::TASK_WANDER_STANDARD"
local function runs() return T.need("running", BUNDLE)[ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function meet() return T.get("meet") end

-- one person made for the test, deleted after the case; the game may refuse (SETTINGS > Labs > experimental spawning)
local function person(metres)
  local at = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 0, y = metres or 8, z = 0})
  local e = vh.spawn_ped(vh.find_model("a_m_y_aa_streetwear_casual_mixed_mid_00"), at, 0)
  if not e then T.skip("a person for this case", "the game made none: experimental spawning is off") return end
  T.later(function() vh.delete(e) end)
  return e
end
local s                                                      -- the situation: you, the other one, the clock, the police
local function begin(list, other)
  s = {here = {x = 0, y = 0, z = 0}, there = {x = 2, y = 0, z = 0}, stars = 0, hour = 12, day = 5, speed = 0.0, seat = true}
  T.later(function() T.need("save")() T.need("build")() end)
  for k, v in pairs({friends = list or {}, met = {}, spots = {}}) do local was = T.need(k) T.set(k, v) T.later(function() T.set(k, was) end) end
  local function plain()
    while T.panel() do T.answer() end                        -- a question the case before left open
    T.set("meet", nil) T.set("call", nil) T.set("nextCall", vh.ticks() + 3600000) T.set("lastDay", nil) T.set("pick", 1) T.set("want", 1) T.set("nextAsk", vh.ticks() + 3600000, "=friends-who") end
  plain() T.later(plain)
  local function is(e) return other and e == other end
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return is(e) and s.there or s.here end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return not (is(e) and s.gone) end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) if is(e) then return s.dead == true end return s.died == true end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(e) if is(e) then return s.theirs and me() or nil end return s.mine and me() or nil end)      -- only asked whether there is a car
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return s.stars end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return s.hour end) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return s.day end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return s.speed end) T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function(_, i) return s.seat and i == 1 end)
  T.fake("PED::IS_PED_HUMAN", function() return s.animal ~= true end) T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function() return s.busy == true end)
  T.fake("CAM::IS_SCREEN_FADED_OUT", false)
  for _, t in ipairs({TURN, ENTER, LEAVE, FOLLOW, WANDER, "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "PED::SET_PED_KEEP_TASK", "ENTITY::SET_ENTITY_AS_MISSION_ENTITY"}) do T.fake(t, nil) end
  T.fakeVh("mission", function() return s.mission == true end)
  T.fakeVh("nearby_people", function() return other and not s.alone and {other} or {} end)
  T.fakeVh("say", function() return true end)
  T.fakeVh("marker_add_for", function() return vh.marker_add({x = 0, y = 0, z = 0}, "friendly") end)
  T.fakeVh("spawn_ped", function() if s.refuse then return nil end return other end)
  T.fakeVh("release", function() s.released = (s.released or 0) + 1 return true end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 0}, 0 end)
  T.need("build")()
  T.mark()
end
local function friend(name, v) return {name = name, model = "0x1234", v = v or 50, day = 5, times = 0, nature = 1, job = 1, likes = {6, 8}, birthday = 999999, log = {}} end
local function bond(name) return T.says(name) end
local function step() T.wait(650) end                        -- it looks twice a second
local function refused(what, press, words) T.mark() press() T.ok(what, T.told(words), T.notices()) end

T.case("getting to know somebody", function()
  local q = person()
  if not q then return end
  begin({}, q)
  T.slide("People give me their number", 100)
  local function know() T.set("met", {}) T.press("Get to know the person next to me") end
  local list = T.need("friends")
  s.stars = 1 refused("not while wanted", know, "not now") s.stars = 0
  s.mission = true refused("not in a mission", know, "not now") s.mission = nil
  s.mine = true refused("not from the car", know, "get out of the car") s.mine = nil
  s.alone = true refused("nobody there", know, "stand next to somebody") s.alone = nil
  s.there.x = 4.1 refused("four steps are too far", know, "stand next to somebody") s.there.x = 2
  s.theirs = true refused("not a driver", know, "stand next to somebody") s.theirs = nil
  s.animal = true refused("not a dog", know, "stand next to somebody") s.animal = nil
  s.busy = true refused("not somebody of the story", know, "stand next to somebody") s.busy = nil
  T.fakeVh("model_key", function() return -77 end) T.fakeVh("model_name", function() return "s_m_y_police_01", "ped" end)
  refused("not an officer", know, "stand next to somebody")
  T.fakeVh("model_key", function() return -78 end) T.fakeVh("model_name", function() return "a_m_y_test", "ped" end)
  T.need("copModel")[-77] = nil
  T.ok("nobody so far", #list == 0, #list .. " friends")
  local cfg = T.need("cfg")
  local luck = cfg.luck
  T.later(function() cfg.luck = luck end)
  cfg.luck = 0 refused("some have no time", know, "no time for you") cfg.luck = 100
  refused("the same person again", function() T.press("Get to know the person next to me") end, "just asked them")
  T.mark() know()
  local f = list[1]
  T.ok("a number", #list == 1 and T.told("'s number now") and f.v == 25 and f.model == string.format("0x%X", -78), T.notices())
  T.ok("on the page: you know each other", f and bond(f.name) == "you know each other (25), met 0 times", f and bond(f.name))
  T.ok("they turn to you", T.called(TURN) == 1)
  for _ = 1, 5 do know() end
  local names, twice = {}, false
  for _, x in ipairs(list) do twice = twice or names[x.name] names[x.name] = true end
  T.ok("six friends, six names", #list == 6 and not twice, #list .. " friends")
  refused("six are enough", know, "six are enough")
  s.alone = true
  T.mark() T.key("Get to know somebody")
  T.ok("the key does the same", T.told("six are enough"), T.notices())
end)

T.case("how good friends you are", function()
  begin({friend("Alma", 34)})
  local grow, f = T.need("grow"), T.need("friends")[1]
  for _, g in ipairs({{1, "friends (35)"}, {25, "good friends (60)"}, {20, "best friends (80)"}, {30, "best friends (100)"}, {-41, "friends (59)"}}) do
    T.mark() grow(f, g[1])
    T.ok(g[2], bond("Alma"):sub(1, #g[2]) == g[2], bond("Alma"))
    if g[1] > 0 and g[1] < 30 then T.ok(g[2] .. ": it says so", T.told("you and Alma: " .. g[2]:match("^(.-) %(")), T.notices()) end
  end
  T.mark() grow(f, -59)
  T.ok("at 0 the number is gone", #T.need("friends") == 0 and T.told("does not want to hear from you") and T.row("Alma") == nil, T.notices())
end)

T.case("phone, present, money, delete", function()
  begin({friend("Alma", 50), friend("Benny", 59)})
  local f = T.need("friends")
  T.choose("Friend", 1)
  T.mark() T.press("Talk on the phone") T.wait(200)
  local _, calm = T.sent("calm")
  T.ok("a talk: +2, good for the nerves", f[1].v == 52 and calm and calm.by > 0 and T.told("a good talk with Alma"), bond("Alma") .. ", " .. T.notices())
  refused("once a day", function() T.press("Talk on the phone") end, "talked today already")
  s.day = 6 T.press("Talk on the phone")
  T.ok("tomorrow again", f[1].v == 54, bond("Alma"))
  s.stars = 2 s.day = 7 refused("not while wanted", function() T.press("Talk on the phone") end, "not now") s.stars = 0
  T.purse(49) refused("no money for a present", function() T.press("Send a present ($50)") end, "not sent")
  T.purse(120) T.press("Send a present ($50)")
  T.ok("a present: $50, +4", T.purse() == 70 and f[1].v == 58, "$" .. T.purse() .. ", " .. bond("Alma")) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 50, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  refused("one a day", function() T.press("Send a present ($50)") end, "one present a day")
  T.ok("and nothing paid", T.purse() == 70, "$" .. T.purse())
  T.choose("Friend", 2)
  refused("59 of 100: no money", function() T.press("Ask for money") end, "well enough (60 of 100)")
  for _, m in ipairs({{60, 200}, {79, 200}, {80, 400}}) do
    f[2].v, f[2].lent = m[1], nil
    T.purse(0) T.press("Ask for money")
    T.ok(m[1] .. " of 100: $" .. m[2], T.purse() == m[2] and f[2].v == m[1] - 6, "$" .. T.purse() .. ", then " .. bond("Benny"))
  end
  f[2].v = 90
  refused("once a day", function() T.press("Ask for money") end, "Tomorrow maybe")
  T.ok("nothing more", T.purse() == 400, "$" .. T.purse())
  T.mark() T.press("Delete the number")
  T.ok("the number is gone", #f == 1 and f[1].name == "Alma" and T.told("out of your phone"), T.notices())
end)

T.case("meet up: where, and when not", function()
  begin({friend("Alma")})
  s.stars = 1 refused("not while wanted", function() T.press("Meet up") end, "not now") s.stars = 0
  s.mission = true refused("not in a mission", function() T.press("Meet up") end, "not now") s.mission = nil
  local marks = {}
  T.fakeVh("marker_add", function(p, style) marks[#marks + 1] = p return vh.marker_add(p, style) end)
  T.mark() T.press("Meet up") T.wait(200)
  local m = meet()
  local far = m and math.sqrt(m.spot.x ^ 2 + m.spot.y ^ 2) or 0
  T.ok("at a road 150 to 350 m away", far >= 150 and far <= 350 and #marks == 1 and T.told("eight minutes"), string.format("%.0f m, %s", far, T.notices()))
  T.near("they wait eight minutes", (m.till - vh.ticks()) / 60000, 8, .05)
  local n, to = T.sent("guide_to")
  T.ok("Map markers leads you there", n == 1 and to.name == "Alma" and to.from == ID and math.abs(to.x - m.spot.x) < .1, n .. " times")
  T.ok("the page", T.says("Meeting") == "Alma waits for you", T.says("Meeting"))
  refused("one meeting at a time", function() T.press("Meet up") end, "meeting Alma already")
  refused("on the way they do not chat", function() T.press("Talk on the phone") end, "is on the way")
  T.press("Delete the number")
  T.ok("nor can you delete them now", #T.need("friends") == 1)
  T.mark() T.press("End the meeting") T.wait(200)
  T.ok("called off", not meet() and T.told("see you, Alma") and T.sent("guide_off") == 1 and T.need("friends")[1].v == 50, T.notices())
  T.fakeVh("road_near", function() return nil end)
  refused("no road around", function() T.press("Meet up") end, "no place to meet")
end)

T.case("real places from Map markers", function()
  begin({friend("Alma")})
  T.toggle("Meet at real places", true)
  T.set("nextFind", 0) step()
  local n, ask = T.sent("place_find")
  T.ok("it asks for cafes, bars and sights", n == 1 and ask["for"] == ID and #ask.kinds == 3, n .. " times")
  for _, p in ipairs({{"food", "Hungry"}, {"fun", "go out"}, {"sight", "something else"}}) do
    T.emit("place_found", {["for"] = ID, list = {{name = "Test place", kind = p[1], x = 200, y = 0}}}) T.wait(150)
    T.need("friends")[1].last = nil
    T.mark() T.press("Meet up")
    T.ok(p[1], meet() and meet().spot.x == 200 and T.told("Test place") and T.told(p[2]), T.notices())
    T.press("End the meeting")
  end
  T.press("Meet up")
  T.ok("not twice at the same one", meet() and meet().place == nil)
  T.press("End the meeting")
  T.need("friends")[1].last = nil
  T.emit("place_found", {["for"] = "somebody else", list = {}}) T.wait(150)
  T.toggle("Meet at real places", false)
  T.press("Meet up")
  T.ok("switched off: at the road", meet() and meet().place == nil)
end)

local function start(v, other, place)                        -- a meeting agreed on, 200 m from here
  begin({friend("Alma", v)}, other)
  s.there = {x = 200, y = 0, z = 0}
  T.slide("How long you meet", 4)
  if place then T.set("spots", {{name = "Test place", kind = place, x = 200, y = 0}}) T.set("spotsAt", vh.ticks())
  else T.fakeVh("road_near", function() return {x = 200, y = 0, z = 0}, 0 end) end
  T.press("Meet up")
  T.need("nextFind") T.set("nextFind", vh.ticks() + 3600000)
  T.mark()
  return T.need("friends")[1]
end
local function arrive() s.here = {x = 195, y = 0, z = 0} step() step() return meet() end

T.case("they wait, and you do not come", function()
  local f = start(50)
  T.wait(1200)
  T.ok("far away: still waiting", meet() and meet().state == "way")
  meet().till = vh.ticks() - 1 step()
  T.ok("eight minutes over: -10", not meet() and f.v == 40 and T.told("waited for nothing"), T.notices() .. "; " .. bond("Alma"))
  f = start(5)
  meet().till = vh.ticks() - 1 step()
  T.ok("with 5 of 100 that was it", #T.need("friends") == 0 and T.told("does not want to hear"), T.notices())
  f = start(50)
  s.stars, s.here = 2, {x = 125, y = 0, z = 0} step()
  T.ok("you bring the police: -4", not meet() and f.v == 46 and T.told("saw the police"), T.notices() .. "; " .. bond("Alma"))
  f = start(50)
  s.mission = true step()
  T.ok("a mission begins: nobody is cross", not meet() and f.v == 50 and T.told("another time"), T.notices())
  f = start(50)
  s.died = true step()
  T.ok("you die: nobody is cross", not meet() and f.v == 50, bond("Alma"))
end)

T.case("a meeting from hello to goodbye", function()
  local q = person()
  if not q then return end
  local f = start(50, q)
  local m = arrive()
  T.ok("you come near: Alma is there and says hello", m and m.state == "here" and m.met and T.told("Alma: \""), T.notices())
  T.ok("the page", T.says("Meeting") == "Alma is with you" and T.says("Can friends come") == "yes", T.says("Meeting"))
  T.ok("the arrow of Map markers goes", T.sent("guide_off") == 1, T.sent("guide_off") .. " times")
  T.ok("walks with you", T.called(FOLLOW) >= 1, T.called(FOLLOW) .. " times")
  T.mark() m.minute = vh.ticks() - 60000 step()
  local n, calm = T.sent("calm")
  T.ok("a minute together: +3 and calmer", f.v == 53 and n == 1 and calm.by > 0, bond("Alma"))
  s.mine, m.task = true, 0
  T.mark() step()
  T.ok("you get into your car: they take the free seat", T.called(ENTER) == 1 and T.last(ENTER, 4) == 1, T.called(ENTER) .. " times, seat " .. tostring(T.last(ENTER, 4)))
  m.task, s.speed = 0, 9.0
  T.mark() step()
  T.ok("not while it drives", T.called(ENTER) == 0)
  s.speed, s.seat = 0.0, false step()
  T.ok("nor without a free seat", T.called(ENTER) == 0)
  s.mine, s.theirs, m.task = nil, true, 0
  T.mark() step()
  T.ok("you get out: they do too", T.called(LEAVE) == 1, T.called(LEAVE) .. " times")
  s.theirs = nil
  T.mark() m.since, m.minute = vh.ticks() - 3.9 * 60000, vh.ticks() step()
  T.ok("four minutes are not over", meet() ~= nil)
  m.since = vh.ticks() - 4 * 60000 step() T.wait(150)
  local fed, food = T.sent("fed")
  T.ok("goodbye: +4, met once, something to eat", not meet() and f.v == 57 and f.times == 1 and fed == 1 and food.food > 0, bond("Alma"))
  T.ok("they walk off and are let go", T.called(WANDER) == 1 and s.released == 1, T.called(WANDER) .. " and " .. tostring(s.released))
end)

T.case("what you do together", function()
  local q = person()
  if not q then return end
  for _, p in ipairs({{"food", "I'm buying", .45, .4, nil}, {"fun", "This is fun", 0, .15, .24}, {"sight", "Look at that", nil, nil, nil}}) do
    local f = start(50, q, p[1])
    local m = arrive()
    m.since = vh.ticks() - 45001 step() T.wait(150)
    local n, fed = T.sent("fed")
    local c, calm = T.sent("calm")
    T.ok(p[1] .. ": after 45 s there", f.v == 53 and T.told(p[2]) and c == 1 and calm.by > 0, T.notices())
    T.ok(p[1] .. ": what Needs gets", p[3] and n == 1 and fed.food == p[3] and fed.drink == p[4] and fed.alcohol == p[5] or not p[3] and n == 0, n == 1 and string.format("food %s, drink %s, alcohol %s", fed.food, fed.drink, tostring(fed.alcohol)) or n .. " times")
    T.mark() step()
    T.ok(p[1] .. ": once", T.sent("calm") == 0)
  end
end)

T.case("a meeting that ends badly", function()
  local q = person()
  if not q then return end
  local f = start(50, q) arrive()
  s.here = {x = 325, y = 0, z = 0} step()
  T.ok("you leave them standing: -6", not meet() and f.v == 44 and T.told("left Alma standing"), T.notices())
  f = start(50, q) arrive()
  s.stars = 1 step()
  T.ok("the police: -8", not meet() and f.v == 42 and T.told("nothing to do with the police"), T.notices())
  f = start(50, q) arrive()
  s.dead = true step()
  T.ok("they die: the friend is gone", not meet() and #T.need("friends") == 0 and T.told("Alma is dead"), T.notices())
  f = start(50, q) arrive()
  s.gone = true step()
  T.ok("the game took them away: nobody's fault", not meet() and #T.need("friends") == 1 and f.v == 50, bond("Alma"))
  f = start(50, q) arrive()
  s.gone = true T.emit("player_spawned", {}) T.wait(200)
  T.ok("the same after a load", not meet() and f.v == 50, bond("Alma"))
  f = start(50, q)
  s.refuse = true s.here = {x = 195, y = 0, z = 0}
  T.wait(3000)
  T.ok("spawning is off: it says where to switch it on", not meet() and f.v == 50 and T.told("experimental spawning") and T.says("Can friends come"):sub(1, 2) == "no", T.notices())
end)

T.case("they call you", function()
  begin({friend("Alma")})
  T.slide("They call about every", 20)
  T.set("nextCall", vh.ticks() + 20 * 60000 + 500) step()
  T.ok("not yet", not T.get("call"))
  s.hour = 8 T.set("nextCall", vh.ticks()) step()
  T.ok("not before nine", not T.get("call"))
  s.hour = 9 T.set("nextCall", vh.ticks()) s.stars = 1 step()
  T.ok("not while wanted", not T.get("call"))
  s.stars = 0
  local f = T.need("friends")[1]
  local function rings() T.set("nextCall", vh.ticks()) T.mark() step() return T.panel() end
  local function later() return (T.need("nextCall") - vh.ticks()) / 60000 end
  local function over(v) return not T.get("call") and not T.panel() and f.v == v, bond("Alma") .. "; " .. T.notices() end
  local p = rings()
  T.ok("it rings: a call from Alma, yes or no", p and p.kind == "call" and p.name == "Alma" and #p.options == 2 and T.says("Meeting") == "Alma is calling", p and p.text)
  T.answer("yes")
  T.ok("yes: a meeting", not T.get("call") and meet() and meet().f == f and T.says("Meeting") == "Alma waits for you", T.notices())
  T.press("End the meeting")
  T.near("after a meeting they wait again", later(), 20, .1)
  rings() T.answer("no")
  T.ok("no: another time, nobody is cross", over(50))
  T.ok("and Alma says so", T.told("Another time") and not meet(), T.notices())
  T.near("the next call in 20 minutes", later(), 20, .1)
  rings() T.answer(nil, "timeout")
  T.ok("you let it ring: -1", over(49))
  T.near("and the next one in 20 minutes", later(), 20, .1)
  rings() T.answer(nil, "closed")
  T.ok("you close it: like a no", over(49))
  rings() T.answer(nil, "scene")
  T.ok("a scene cuts it off: not your fault", over(49))
  rings() T.get("call").till = vh.ticks() - 1 step()
  T.ok("it never came up, behind a long scene: not your fault", over(49))
  T.near("they try again in 20 minutes", later(), 20, .1)
  rings() T.key("Yes, let's meet")
  T.ok("the second key says yes, the panel goes", meet() and not T.panel() and f.v == 49, T.says("Meeting"))
  T.press("End the meeting")
  rings() T.press("Answer the call: yes")
  T.ok("the row does the same", meet() ~= nil and not T.panel())
  T.press("End the meeting")
  T.fakeVh("road_near", function() return nil end)
  rings() T.answer("yes")
  T.ok("yes, but there is no place to meet", not meet() and T.told("no place to meet") and f.v == 49, T.notices())
  T.near("they do not ring again at once", later(), 20, .1)
  -- six questions wait already: no panel, the key of the page answers
  T.fakeVh("call", function() return nil end)
  rings()
  T.ok("no panel to be had: it says who calls", T.get("call") and T.told("Alma calls"), T.notices())
  T.near("for 20 seconds", (T.get("call").till - vh.ticks()) / 1000, 20, 1)
  T.get("call").till = vh.ticks() - 1 step()
  T.ok("then it was missed: -1", over(48))
  T.slide("They call about every", 0) T.wait(1500)
  T.ok("0: they never call", not T.get("call"))
end)

T.case("your friends on the phone", function()
  begin({friend("Alma", 58), friend("Benny", 80)})
  local list = T.need("friends")
  local function ask()                                       -- who is in Contacts, and what is grey there
    T.mark() T.emit("contacts_ask", {}) T.wait(150)
    local n, v = T.sent("contacts")
    return n == 1 and v.from == ID and v.list or {}
  end
  local function act(who, what) T.mark() T.emit("contact_call", {from = ID, id = who, act = what}) T.wait(150) end
  local function why(c, what) for _, a in ipairs(c and c.acts or {}) do if a.act == what then return a.why or "" end end return "missing" end
  local v = ask()
  T.ok("both, with how good friends you are", #v == 2 and v[1].name == "Alma" and v[1].sub == "friends, 58 of 100" and v[2].sub == "best friends, 80 of 100", v[1] and v[1].sub)
  T.ok("Alma does not know you well enough for money", why(v[1], "lend"):find("well enough", 1, true) ~= nil and why(v[1], "meet") == "" and why(v[1], "chat") == "" and why(v[1], "present") == "", why(v[1], "lend"))
  T.ok("Benny does", why(v[2], "lend") == "", why(v[2], "lend"))
  act("Benny", "chat")
  T.ok("talk: +2", list[2].v == 82 and T.told("a good talk with Benny"), T.notices())
  T.purse(60) act("Alma", "present")
  T.ok("a present to Alma, not to Benny: $50, +4", T.purse() == 10 and list[1].v == 62 and list[2].v == 82, "$" .. T.purse())
  T.purse(0) act("Benny", "lend")
  T.ok("Benny lends $400", T.purse() == 400 and list[2].v == 76, "$" .. T.purse()) do local k, e = T.sent("income") T.ok("and Economy hears of it", k > 0 and e.sum == 400 and e.kind == "gift", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  v = ask()
  T.ok("what is done for today is grey", why(v[2], "chat") ~= "" and why(v[1], "present") ~= "" and why(v[2], "lend") ~= "" and why(v[1], "chat") == "", why(v[2], "chat") .. "; " .. why(v[1], "present") .. "; " .. why(v[2], "lend"))
  act("Alma", "meet")
  T.ok("meet up", meet() and meet().f == list[1], T.notices())
  v = ask()
  T.ok("one meeting at a time, and no talk on the way", why(v[2], "meet") ~= "" and why(v[1], "chat") ~= "", why(v[2], "meet") .. "; " .. why(v[1], "chat"))
  T.press("End the meeting")
  act("Nobody", "meet") T.ok("somebody who is no friend any more: nothing", not meet() and T.notices() == "", T.notices())
  T.mark() T.emit("contact_call", {from = "somebody else", id = "Alma", act = "meet"}) T.emit("contact_call", 5) T.wait(150)
  T.ok("a call for another mod: nothing", not meet() and T.notices() == "", T.notices())
  T.set("friends", {}) ask()
  T.ok("no friends: no answer", T.sent("contacts") == 0)
end)

T.case("days without them", function()
  begin({friend("Alma", 50), friend("Benny", 1), friend("Cruz", 30)})
  local f = T.need("friends")
  s.day = 5 step()
  s.day = 6 step()
  T.ok("the day after: nothing", f[1].v == 50 and #f == 3, bond("Alma"))
  f[3].day = 7
  T.mark() s.day = 7 step()
  T.ok("another day: -1", f[1].v == 49, bond("Alma"))
  T.ok("who had 1 is gone", #f == 2 and f[2].name == "Cruz" and T.told("Benny has not heard from you"), T.notices())
  T.ok("who heard from you today is not cross", f[2].v == 30, bond("Cruz"))
  T.mark() T.emit("day_ask", {}) T.wait(300)
  local n, line = T.sent("day_line")
  T.ok("the morning report", n >= 1 and line.from == "Friends" and line.text == "2", line and line.text)
  f[2].v = 19 T.mark() T.emit("day_ask", {}) T.wait(300)
  n, line = T.sent("day_line")
  T.ok("and who misses you", n >= 1 and line.text == "2, Cruz misses you", line and line.text)
end)

T.case("friends are kept; the part goes off in the middle", function()
  local q = person()
  if not q then return end
  T.later(function() if not runs() then turn(true) end end)
  start(70, q) arrive()
  T.need("save")()
  T.mark() turn(false)
  T.ok("off: they are let go", s.released == 1 and T.called(WANDER) == 1, tostring(s.released) .. " times")
  turn(true)
  T.ok("on again: Alma is still a friend", #T.need("friends") == 1 and bond("Alma"):find("(70)", 1, true) ~= nil and not meet(), bond("Alma"))
end)

-- Who they are (who.lua): the day of the stage is the test's word, and nobody else comes unasked.
local function who(list, other)
  begin(list, other)
  local S = T.need("S", "=friends-who")
  local was = {}
  for k, f in pairs({day = function() return 740000 + s.day end, hour = function() return s.hour end, free = function() return s.stars == 0 end, mayCall = function() return s.stars == 0 end, passer = function() return 77 end}) do was[k], S[k] = S[k], f end
  T.later(function() for k, f in pairs(was) do S[k] = f end T.set("police", {}, "=friends-who") T.need("W").more = {} end)
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake("ENTITY::GET_ENTITY_HEALTH", 50)
  return T.need("W"), T.need("friends")
end

T.case("who they are", function()
  local W, f = who({{name = "Old", model = "0x1", v = 50, day = 5, times = 3}, friend("Alma", 50)})
  W.fit(f[1])
  T.ok("a friend from before gets a nature, a job, two likes and a birthday", W.NATURES[f[1].nature] and W.JOBS[f[1].job] and f[1].likes[1] ~= f[1].likes[2] and f[1].birthday > 740005, W.about(f[1]))
  f[2].birthday = 740010 T.choose("Friend", 2)
  T.ok("on the page", T.says("Who they are"):find("^mechanic, cheerful") ~= nil and T.says("Who they are"):find("Birthday in 5 days") ~= nil, T.says("Who they are"))
  T.mark() T.emit("date_ask", {}) T.wait(100) T.ok("the planner knows the birthdays", T.sent("date_add") == 2, T.sent("date_add"))
  for i = 1, 6 do W.remember(f[2], "thing " .. i) end T.ok("the last five things are kept", #f[2].log == 5 and T.says("Last time") == "thing 6", T.says("Last time"))
  s.day = 7 T.ok("and come up again", W.memory(f[2]):find("^2 days ago thing ") ~= nil, W.memory(f[2]))
  f[2].birthday = 740007 T.purse(100) T.press("Send a present ($50)") T.ok("a present on the birthday counts ten", f[2].v == 60, f[2].v)
  f[1].birthday = 740007 T.set("lastDay", 0, "=friends-who") s.day = 8 T.mark() W.step(vh.ticks()) T.ok("a forgotten one costs three", f[1].v == 47 and T.told("had a birthday yesterday"), f[1].v)
end)

T.case("what they can do for you", function()
  local W, f = who({friend("Alma", 50)})
  T.purse(500) local x = f[1] x.job = 1 local fixed, whole = 0, false
  T.fake("VEHICLE::SET_VEHICLE_FIXED", function() fixed = fixed + 1 end) T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return whole and 1.0 or .6 end) T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", 1.0)
  refused("a mechanic needs a car", function() T.press("Ask for a favour") end, "sit in the car")
  s.mine = true T.press("Ask for a favour") T.ok("and repairs it for $80", fixed == 1 and vh.cash() == 420 and x.v == 48, vh.cash()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 80 and e.kind == "car", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  refused("not every day", function() T.press("Ask for a favour") end, "a short while ago") s.mine = nil
  for _, j in ipairs({{2, "medicine"}, {3, "calm"}, {4, "points_gone"}, {5, "fed"}, {6, "calm"}}) do
    x.favour, x.job = nil, j[1] T.mark() T.press("Ask for a favour") T.wait(100) T.ok("the " .. W.JOBS[j[1]][1], T.sent(j[2]) >= 1 and x.favour ~= nil, T.notices())
  end
  x.v, x.favour = 20, nil refused("not from 20 of 100", function() T.press("Ask for a favour") end, "well enough (35")
end)

T.case("what they ask of you", function()
  local q = person() if not q then return end
  local W, f = who({friend("Alma", 50)}, q)
  local x = f[1]
  T.emit("place_found", {["for"] = "friends-police", list = {{name = "Station", kind = "police", x = 300, y = 0}}}) T.wait(100)
  T.set("nextAsk", vh.ticks() - 1, "=friends-who") W.step(vh.ticks()) T.ok("they call", T.panel() ~= nil and T.panel().name == "Alma") T.answer("no") T.wait(100) T.ok("no costs one", x.v == 49, x.v)
  W.ask(x, W.ASKS[1]) T.shot("station") T.answer("yes") T.wait(100)
  local m = meet() T.ok("at the police station", m and m.errand ~= nil and m.spot.x == 300 and T.told("ten minutes"), T.notices()) if not m then return end
  s.here = {x = 300, y = 0, z = 0} s.there = {x = 302, y = 0, z = 0} T.till(4000, function() step() return m.met end) step()
  T.ok("they come along, and home is on the map", m.met and m.errand.mark, T.notices())
  s.here = {x = m.errand.to.x, y = m.errand.to.y, z = 0} s.there = {x = s.here.x + 2, y = s.here.y, z = 0} T.mark() step()
  T.ok("home: +10, and they remember it", not meet() and x.v == 59 and x.log[1].text:find("station") ~= nil and T.sent("deed") == 1, x.v)
  s.here = {x = 0, y = 0, z = 0} W.ask(x, W.ASKS[2]) T.answer("yes") T.wait(100) meet().till = vh.ticks() - 1 s.here = {x = -900, y = 0, z = 0} step() T.ok("forgotten: -8", x.v == 51, x.v)
  s.here = {x = 0, y = 0, z = 0} T.purse(200) W.ask(x, W.ASKS[4]) T.answer("yes") T.wait(100) T.ok("a loan", vh.cash() == 50 and x.owes.sum == 170 and x.v == 57, vh.cash()) do local k, e = T.sent("untaxed") T.ok("and Economy hears of it", k > 0 and e.amount == -150, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  s.day = 7 T.set("lastDay", 0, "=friends-who") W.step(vh.ticks()) T.ok("comes back with a little on top", vh.cash() == 220 and x.owes == nil, vh.cash()) do local k, e = T.sent("untaxed") T.ok("and Economy hears of it", k > 0 and e.amount == 170, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  W.ask(x, W.ASKS[3]) T.answer("yes") T.wait(100) m = meet() m.met, m.ped, m.state = true, q, "here" s.mine = true s.here = m.spot s.there = m.spot
  local e = m.errand for _ = 1, 82 do W.errand(m, me(), m.spot, vh.ticks()) end
  T.ok("a move: the car stands there until everything is in", e.load == nil and e.mark == true and T.told("That is all of it"), tostring(e.load))
end)

T.case("a meeting with small questions", function()
  local q = person() if not q then return end
  local W, f = who({friend("Alma", 50)}, q)
  local n = 0 for _, k in ipairs({"food", "fun", "sight", "range", "stadium"}) do n = n + #W.questions[k] end T.ok("two for each of five kinds of place", n == 10, n)
  local m = {f = f[1], ped = q, met = true, place = {name = "Grill", kind = "food"}, spot = {x = 0, y = 0, z = 0}, state = "here", since = vh.ticks(), minute = vh.ticks(), task = 0, till = vh.ticks() + 100000, recalled = true}
  T.set("meet", m) T.purse(100)
  W.decide(m, 2) T.shot("question") T.answer("2") T.wait(100) T.ok("you pay: $25 and +3", vh.cash() == 75 and f[1].v == 53, vh.cash() .. ", " .. f[1].v)
  f[1].likes = {1, 8} W.decide(m, 1) T.answer("2") T.wait(100) T.ok("what they like counts double and more", f[1].v == 56, f[1].v)
  W.decide(m, 1) T.answer(nil, "timeout") T.wait(100) T.ok("no answer costs nothing", f[1].v == 56, f[1].v)
  T.toggle("Small questions at a meeting", false) W.decide(m, 1) T.ok("switched off: none", T.panel() == nil)
  T.emit("place_found", {["for"] = "friends-more", list = {{name = "Gun range", kind = "range", x = 500, y = 0}}}) T.wait(100) T.set("meet", nil)
  T.choose("What to do", "The shooting range") T.mark() T.press("Meet up") T.ok("the range, when you ask for it", meet() and meet().place and meet().place.kind == "range" and T.told("does not shoot back"), T.notices())
end)

T.case("introduced, hired, out at night", function()
  local W, f = who({friend("Alma", 80), friend("Benny", 40)})
  T.fakeVh("model_key", function() return 77 end)
  W.introduce(f[1]) T.answer("yes") T.wait(100) T.ok("somebody new through a friend", #f == 3 and f[3].v == 30, #f) W.introduce(f[1]) T.ok("once", T.panel() == nil)
  T.choose("Friend", 2) refused("not from 40 of 100", function() T.press("Ask them to work for you") end, "75 of 100")
  T.choose("Friend", 1) T.mark() T.press("Ask them to work for you") T.wait(100)
  local n, a = T.sent("crew_add") T.ok("the crew is asked", n == 1 and a.name == "Alma" and a.trade == 1, n)
  T.wait(1700) T.ok("nobody answers: it says so, and Alma stays", T.told("Crew is off") and #f == 3, T.notices())
  T.press("Ask them to work for you") T.emit("crew_added", {who = "friends:Alma", ok = true}) T.wait(100) T.ok("hired: no longer in this list", #f == 2 and f[1].name == "Benny", #f)
  T.mark() T.emit("night_ask", {}) T.wait(100) local k, l = T.sent("night_friends") T.ok("who can come out tonight", k == 1 and #l.list == 2 and l.list[1].name == "Benny", k)
  T.emit("night_over", {names = {"Benny"}, good = true, what = "we danced until three"}) T.wait(100) T.ok("a good night: +8, remembered", f[1].v == 48 and f[1].log[1].text == "we danced until three", f[1].v)
  T.mark() T.emit("with_ask", {}) T.wait(100) k, l = T.sent("with") T.ok("nobody with you takes no seat", k == 1 and l.kind == "friend" and l.seats == 0, k)
  f[1].v = 60 T.emit("own_arrest_end", {}) T.till(22000, function() return T.panel() ~= nil end) T.ok("after an arrest the best friend calls", T.panel() ~= nil and T.panel().name == "Benny", T.panel() and T.panel().text)
  if T.panel() then T.answer("yes") T.wait(100) T.ok("and comes to you", meet() ~= nil and T.told("is on the way to you"), T.notices()) end
end)

T.case("a real friend beside you", function()
  local was = T.need("friends")
  T.set("friends", {{name = "Alma", model = string.format("0x%X", vh.find_model("a_f_y_aa_nightlife_casual_mixed_mid_00") or 1), v = 50, day = 0, times = 0}})
  T.set("spots", {})
  T.need("build")()
  T.later(function() T.set("friends", was) T.need("save")() T.need("build")() end)
  T.later(function() T.press("End the meeting") T.wait(200) end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.fakeVh("mission", function() return false end)
  T.fakeVh("release", function(e) return vh.delete(e) end)   -- not left in the street
  local ahead = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 0, y = 5, z = 0})
  local real = T.need("dist")
  T.set("dist", function() return 200 end)                   -- the marker may be next to you for once
  T.fakeVh("road_near", function() return ahead, 0 end)
  T.press("Meet up")
  T.set("dist", real)
  T.till(12000, function() return meet() and meet().met end)
  local m = meet()
  local ped = m and m.ped
  T.game("Alma stands there", ped and vh.native("ENTITY::DOES_ENTITY_EXIST", ped) and not vh.native("ENTITY::IS_ENTITY_DEAD", ped), T.says("Meeting"))
  T.wait(2500)
  T.shot("with-alma")
end)
