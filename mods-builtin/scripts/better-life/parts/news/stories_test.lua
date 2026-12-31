-- Test of stories.lua, city.lua and the people of the two papers (docs/mod-tests.md): how a story grows over the days, each way it ends, what is
-- wrong at first, what you have to do with it, and how the city takes it. test.lua runs it with its day, its area and its phone page.
return function(T, C)
  local W, S, st, me                               -- the day of test.lua; the stage of the mod
  local AT = {x = 100, y = 100, z = 10}
  local function town(mistakes)
    W = C.begin()
    if not W then return nil end
    S, st = T.need("S"), T.need("st")
    T.keep(S)
    me = {x = 100, y = 100, z = 10}
    S.pos = function(e) return type(e) == "table" and rawget(e, "at") or me end
    S.minute = function() return W.day * 1440 + W.hour * 60 end
    S.mayCall = function() return false end
    local cfg = T.need("cfg")
    for id, v in pairs({stories = true, mood = true, visits = false, reporter = false, front = 1, letters = true, mistakes = mistakes == true}) do local was = cfg[id] cfg[id] = v T.later(function() cfg[id] = was end) end
    T.fakeVh("nearby_people", function() return {1, 2, 3, 4} end)
    T.fakeVh("nearby_vehicles", function() return {} end)
    W.wears = {jacket = true}
    return W
  end
  local function tell(event, v) T.emit(event, v) T.wait(80) end
  local function scene(id, kind, o) local v = {id = id, from = "test", kind = kind, at = AT, reach = 30, state = "closed", dead = 0, hurt = 0, area = "Testville", day = W.day} for k, x in pairs(o or {}) do v[k] = x end tell("crime_scene", v) end
  local function day(n) for d = W.day + 1, n do W.day = d T.need("minute")() T.wait(60) end end
  local function stories() return T.need("stories").list() end
  local function one() return stories()[1] end
  local function parts(s) local t = {} for _, x in ipairs((s or one() or {parts = {}}).parts) do t[#t + 1] = x.p end return table.concat(t, " ") end
  local function has(s, p) return (" " .. parts(s) .. " "):find(" " .. p .. " ", 1, true) ~= nil end
  local function body(paper, p) local s, M = one(), T.need("stories") for i = #s.parts, 1, -1 do if not p or s.parts[i].p == p then return M.body(s, s.parts[i], paper) end end return "" end
  local function says(paper, words, p) return body(paper, p):find(words, 1, true) ~= nil end
  local function page() local _, v = C.site() local s = one() return v and v.pages and s and v.pages["s" .. s.no] or {}, v end
  local function act(words) for _, a in ipairs((page())) do if a.text:find(words, 1, true) then return a end end end
  local function press(words) local a = act(words) if not a then T.ok("the story has \"" .. words .. "\"", false) return end T.emit("web_do", {from = "news", id = "news", act = a.act}) T.wait(80) return a end

  T.case("a murder goes on for a week", function()
    if not town() then return end
    scene("a", "murder", {state = "closing", dead = 1}) for _ = 1, 3 do scene("a", "murder", {dead = 1, hurt = 1}) end
    T.ok("one line, however often it is told", #C.list() == 1 and #stories() == 1 and parts() == "first", #C.list() .. ", " .. parts())
    T.ok("it says what is known, and that somebody was hurt later", C.text() == "Somebody was killed in Testville" and says("sober", "One person is hurt") and says("sober", "ask for witnesses"), body("sober"))
    tell("crime_scene_find", {id = "a", from = "test", n = 1, what = "casings", text = "Four shell cases lay by the wall.", points = 10, about = "other"})
    tell("crime_scene_find", {id = "a", from = "test", n = 1, what = "casings", text = "Four shell cases lay by the wall.", points = 10, about = "other"})
    tell("crime_scene_quote", {id = "a", from = "test", who = "witness", text = "A woman heard a car drive off.", area = "Testville", day = 100})
    T.ok("nothing of that is in today's paper", parts() == "first", parts())
    day(101) T.ok("tomorrow it is, and it is still one story", has(nil, "finds") and has(nil, "said") and #C.list() == 1 and C.list()[1].day == 101, parts() .. ", " .. #C.list())
    T.ok("the sober one prints what forensics said, the loud one has its own words", says("sober", "Four shell cases lay by the wall.", "finds") and says("loud", "Shell cases, one beside the other!", "finds"), body("loud", "finds"))
    T.ok("each find once, and the witness", #one().finds == 1 and says("sober", '"A woman heard a car drive off."', "said"), body("sober", "said"))
    tell("crime_scene_result", {id = "a", from = "test", kind = "murder", state = "caught", text = "The police have arrested a man of 40.", area = "Testville", day = 102})
    T.ok("an arrest is in the paper at once", parts():find("caught$") ~= nil and says("sober", "a man of 40") and says("loud", "Handcuffs"), body("loud"))
    day(107) T.ok("a week later one more line", parts():find("week$") ~= nil and says("sober", "Somebody has been arrested for it") and #C.list() == 1, body("sober")) T.shot("city-news-story")
    day(111) T.ok("then it is over", #stories() == 0 and #C.list() == 0, #stories())
  end)
  T.case("nobody finds out", function()
    if not town() then return end
    scene("b", "robbery") day(102) T.ok("two quiet days: nothing is made up", parts() == "first", parts())
    day(103) T.ok("the third day: still no answers", parts() == "first silence" and says("sober", "nothing new to say"), parts())
    tell("crime_scene_result", {id = "b", from = "test", kind = "robbery", state = "cold", area = "Testville"}) T.ok("the file is closed, in our own words when they said none", parts():find("cold$") ~= nil and says("sober", "goes into a drawer"), body("sober"))
    tell("crime_scene_result", {id = "b", from = "test", kind = "robbery", state = "cold"}) T.ok("told once", parts() == "first silence cold", parts())
    day(107) T.ok("and after a week", says("sober", "never cleared up"), body("sober"))
    st.items, st.stories, st.face = {}, {}, 20 T.fakeVh("model_name", function() return "Blista" end) T.fakeVh("model_key", function() return 1 end) S.car = function() return 1 end scene("c", "robbery", {day = 107})
    for i, p in ipairs({28, 4, 20}) do tell("crime_scene_find", {id = "c", from = "test", n = i, what = "camera", text = "Camera number " .. i .. " filmed the street.", points = p, about = "player"}) end tell("crime_scene_result", {id = "c", from = "test", state = "known", text = "The police know who it was, and look for them."})
    T.ok("when the traces lead to you, the paper hears whom they look for", one().side == -1 and says("sober", "speak for an unknown person in a Blista", "known"), body("sober")) day(108) T.ok("a trace that leads nowhere is no triumph", says("loud", "Smile!", "finds") and says("loud", "Camera number 2 filmed", "finds"), body("loud", "finds"))
    tell("crime_scene_result", {id = "nobody knows", state = "caught"}) tell("crime_scene", {id = 5}) tell("crime_scene", "broken") tell("fight_over", {}) tell("incident_state", {id = "x", kind = "party", at = AT}) tell("crime_scene_quote", {id = "c", who = "player", text = 5})
    T.ok("what is broken or belongs to nothing is left alone", #stories() == 1)
  end)
  T.case("one place, one story", function()
    if not town() then return end
    tell("incident_state", {id = "i1", kind = "violence", at = AT, state = "open", hurt = 2, trapped = 0}) T.ok("somebody called for help", #stories() == 1 and one().kind == "violence" and says("sober", "2 people are hurt"), body("sober"))
    tell("fight_over", {from = "test", began = "they", down = 2, hurt = 0, gave_up = 0, fled = 1, shots = 0, at = {x = 120, y = 100, z = 10}, area = "Testville", executed = 0}) T.wait(800)
    scene("c", "shooting", {at = {x = 90, y = 110, z = 10}, hurt = 2}) T.ok("the fight and the tape belong to it", #stories() == 1 and one().kind == "shooting" and #C.list() == 1 and C.text():find("shots", 1, true) ~= nil, #stories() .. ", " .. C.text())
    scene("d", "robbery", {at = {x = 900, y = 900, z = 10}}) T.ok("another place is another story", #stories() == 2 and #C.list() == 2)
    day(101) scene("e", "shooting", {day = 101}) T.ok("and so is another day", #stories() == 3)
    tell("incident_state", {id = "i9", kind = "crash", at = {x = 2000, y = 0, z = 0}, state = "refused"}) T.ok("nobody came: no story", #stories() == 3)
  end)
  T.case("a fight alone", function()
    if not town() then return end
    local function fight(o) local v = {from = "test", began = "they", down = 1, hurt = 0, gave_up = 0, fled = 0, shots = 0, executed = 0, at = AT, area = "Testville"} for k, x in pairs(o) do v[k] = x end tell("fight_over", v) return v end
    fight{down = 0} T.wait(800) T.ok("a quarrel that hurt nobody is no news", #stories() == 0)
    T.fakeVh("nearby_people", function() return {1} end) fight{} T.wait(800) T.ok("what nobody saw is not in the paper", #stories() == 0)
    T.fakeVh("nearby_people", function() return {1, 2, 3} end) fight{down = 3, shots = 2} T.wait(800)
    T.ok("with people around it is", #stories() == 1 and one().kind == "violence" and says("sober", "3 people lay on the ground") and says("loud", "hands in the air") and one().side == 0, body("sober"))
    st.items, st.stories = {}, {} fight{down = 1} tell("crime_scene_ask", {id = "q", from = "test", kind = "shooting", at = AT, dead = 1, hurt = 0}) T.wait(800) T.ok("what was asked for says what it was", one() and one().kind == "shooting", one() and one().kind)
    W.mission = true fight{at = {x = 900, y = 0, z = 0}} T.wait(800) scene("m", "murder", {at = {x = 900, y = 0, z = 0}, dead = 1}) T.ok("nothing of a mission", #stories() == 1) W.mission = false
    T.need("cfg").stories = false scene("n", "murder", {at = {x = 900, y = 0, z = 0}, dead = 1}) T.ok("switched off: single lines as before", #stories() == 1)
    C.deed("shooting", -5) T.ok("and they still come", C.list()[2] and C.list()[2].key == "shooting", #C.list())
  end)
  T.case("wrong at first, right the next day", function()
    if not town(true) then return end
    st.crimes = 1 scene("a", "shooting", {hurt = 3}) T.ok("a number is wrong", one().wrong and one().wrong.what == "hurt" and not says("sober", "3 people are hurt"), body("sober"))
    local m = one().wrong.m scene("a", "shooting", {hurt = 4}) T.ok("it stays wrong when more is known", one().wrong.m ~= 4 and one().wrong.n == 4, m .. ", " .. one().wrong.m)
    day(101) T.ok("both put it right, each in its way", has(nil, "fix") and says("sober", "The right number is 4", "fix") and says("sober", "sorry", "fix") and says("loud", "Fine, it was 4, not " .. one().wrong.m, "fix"), body("loud", "fix"))
    day(102) T.ok("once", select(2, parts():gsub("fix", "")) == 1, parts())
    st.stories, st.items, st.crimes = {}, {{no = 900, day = 102, hour = 1, area = "Port", kind = "city", side = 0, weight = 1, text = "The bridge is closed"}}, 1
    scene("b", "robbery", {day = 102}) T.ok("or the part of town, one the paper has written about", one().wrong and one().wrong.what == "area" and says("sober", "in Port"), body("sober"))
    day(103) T.ok("put right", says("sober", "It happened in Testville, not in Port.", "fix"), body("sober", "fix"))
    st.stories, st.items, st.crimes, st.face = {}, {}, 1, 20
    T.fakeVh("model_name", function(k) return k == 7 and "Emperor" or "Blista" end) T.fakeVh("model_key", function(e) return e == 9 and 7 or 1 end) T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return 1 end) T.fakeVh("nearby_vehicles", function() return {9} end) S.car = function() return 1 end
    C.deed("hitrun", -3) scene("c", "hit_and_run", {day = 103}) T.ok("or your car: one that stood near", one().wrong and one().wrong.what == "car" and says("sober", "in a Emperor"), body("sober"))
    day(104) T.ok("put right as well", says("sober", "The right car is a Blista", "fix"), body("sober", "fix"))
    T.need("cfg").mistakes = false st.stories, st.items, st.crimes = {}, {}, 1 scene("d", "shooting", {hurt = 3, day = 104}) T.ok("switched off the paper is right", one().wrong == nil and says("sober", "3 people are hurt"))
  end)
  T.case("it was you, and somebody saw it", function()
    if not town() then return end
    C.deed("shooting", -5) T.ok("first a line of its own", #C.list() == 1 and #stories() == 0)
    scene("a", "murder", {dead = 1}) T.ok("the story takes it in", #C.list() == 1 and one().side == -1 and C.list()[1].story == one().no and C.list()[1].side == -1, #C.list())
    T.ok("the sober one asks for your side, the loud one has a name for you", says("sober", "would like to hear the other side") and says("loud", "Cold Hand") and not says("sober", "Cold Hand"), body("loud"))
    local face, bad = st.face, st.week.bad C.happens("offence", {id = "x", from = "test", what = "killing somebody", grade = 3, seen = "officer"}) T.ok("the offence belongs to it, and counts once", #C.list() == 1 and st.week.bad == bad and st.face == face, #C.list())
    C.happens("offence", {id = "y", from = "test", what = "Camping without a permit", grade = 1, seen = "officer"}) T.ok("another matter beside the tape does not", #C.list() == 2 and C.list()[2].key == "bad", #C.list())
    st.items, st.stories = {}, {} scene("b", "robbery") C.happens("offence", {id = "z", from = "test", what = "Robbery: a shop", grade = 2, seen = "camera"}) T.ok("the other way round as well: first the tape, then your name", #C.list() == 1 and one().side == -1, #C.list())
    st.items, st.stories = {}, {} scene("c", "shooting") me.x = 900 C.deed("shooting", -5) T.ok("somewhere else it is not this one", one().side == 0 and #C.list() == 2, #C.list()) me.x = 100
    st.items, st.stories, st.face = {}, {}, 0 tell("incident_state", {id = "k", kind = "collapse", at = AT, state = "open", hurt = 1}) C.deed("rescue", 4) T.ok("who helped stands there, too", one().side == 1 and #C.list() == 1 and says("sober", "Somebody helped there."), body("sober"))
    T.wait(1200) T.mark() T.need("headlines")() T.wait(60) local _, h = T.sent("headlines") T.ok("and the others hear it as a line about you", h and h.list[1].side == 1 and h.list[1].text == "Somebody collapsed in Testville", h and h.list[1] and h.list[1].text)
  end)
  T.case("the court ends it", function()
    if not town() then return end
    C.deed("shooting", -5) scene("a", "shooting", {hurt = 1}) day(105) T.mark()
    C.happens("verdict", {id = "v", what = "shooting in the street", result = "prison", sum = 0, days = 5}) T.ok("the sentence is part of the story", has(nil, "verdict") and #C.list() == 1 and says("sober", "Prison:") and says("sober", "wrote about it when it happened in Testville") and says("loud", "is behind it"), body("sober"))
    C.happens("verdict", {id = "w", what = "Camping without a permit", result = "fine", sum = 100}) T.ok("another one is a line as before", #C.list() == 2 and C.list()[2].key == "v_fine", #C.list())
  end)
  T.case("what you say at the tape", function()
    if not town() then return end
    scene("a", "murder", {dead = 1}) tell("crime_scene_quote", {id = "a", from = "test", who = "player", answer = "lie", text = "I was at home the whole evening.", area = "Testville", day = 100})
    T.ok("it stands there the same day", says("sober", "I was at home", "tape") and says("loud", "held the microphone in front of a stranger", "tape"), body("loud", "tape"))
    tell("crime_scene_quote", {id = "a", from = "test", who = "player", answer = "saw", text = "I saw everything.", area = "Testville", day = 100}) T.ok("once a day", select(2, parts():gsub("tape", "")) == 1, parts())
    tell("crime_scene_find", {id = "a", from = "test", n = 1, what = "print", text = "A fingerprint was on the door.", points = 20, about = "player"}) tell("crime_scene_find", {id = "a", from = "test", n = 2, what = "phone", text = "A phone lay there.", points = 15, about = "player"})
    T.mark() day(101) local k, d = T.sent("deed") T.ok("the traces say something else: the lie is in the paper", has(nil, "lie") and k == 1 and d.what == "lied" and d.points == -3 and one().side == -1, parts())
    T.ok("they do not believe you any more", T.need("stories").manner("sober") == -1 and T.says("Ines Calder, Leonida Observer") == "Does not believe you any more", T.says("Ines Calder, Leonida Observer"))
    T.ok("and it is their headline", C.text():find("was not true", 1, true) ~= nil and not has(nil, "lie lie"), C.text())
    st.items, st.stories, st.trust = {}, {}, nil scene("b", "murder", {dead = 1, day = 101}) tell("crime_scene_quote", {id = "b", from = "test", who = "player", answer = "saw", text = "I heard two shots.", area = "Testville", day = 101}) tell("crime_scene_result", {id = "b", state = "caught"}) day(102) T.ok("who told the truth has nothing to fear", not has(nil, "lie") and T.need("stories").trust("sober") == 1, parts())
  end)
  T.case("an interview, a letter and a denial", function()
    if not town() then return end
    C.deed("shooting", -5) scene("a", "shooting", {hurt = 1}) T.mark()
    C.press("Interview: say sorry") local _, d = T.sent("deed") T.ok("your word becomes part of the story, not a line of its own", #C.list() == 1 and has(nil, "yours") and d and d.points == 2 and says("sober", "is sorry", "yours"), body("sober", "yours"))
    C.press("Write back: tell how it really was") T.ok("a letter is printed", not has(nil, "letter")) day(101) T.ok("the next day", has(nil, "letter") and says("sober", "what really happened", "letter"), parts())
    T.mark() press("Interview: say it was somebody else") T.ok("a denial is written down", says("sober", "it was somebody else in Testville", "yours") and T.sent("deed") == 0, body("sober", "yours"))
    tell("crime_scene_result", {id = "a", state = "known"}) day(102) T.ok("and it comes back", has(nil, "lie"), parts())
  end)
  T.case("pressure backfires", function()
    if not town() then return end
    C.deed("shooting", -5) scene("a", "shooting", {hurt = 1}) T.mark() press("Tell them to drop it") local M, s = T.need("stories"), one() local _, d = T.sent("deed")
    T.ok("the fair one prints it at once, the other keeps quiet for a day", has(nil, "threat") and s.parts[#s.parts].only == "sober" and d and d.what == "pressed" and d.points == -3, parts())
    T.ok("both think less of you", M.manner("sober") == -1 and M.manner("loud") == -1) T.ok("not a second time", act("Tell them to drop it") == nil)
    day(101) T.ok("tomorrow it is bigger there", s.parts[#s.parts].only == "loud" and C.list()[1].weight >= 8 and M.body(s, s.parts[#s.parts], "loud"):find("keep quiet about Testville", 1, true) ~= nil, C.list()[1].weight)
    T.purse(9000, 0) T.need("st").hush = nil press("Make this story disappear") T.ok("money still works: the story is gone", #C.list() == 0 and T.purse() < 9000, T.purse()) day(108) scene("a", "shooting", {day = 100}) T.ok("and stays away", #C.list() == 0, #C.list())
  end)
  T.case("a picture and a secret", function()
    if not town() then return end
    scene("a", "robbery") T.purse(0, 0) tell("photo", {what = "place", x = 110, y = 100, z = 10, area = "Testville", mark = 1}) T.ok("a bad picture nobody wants", act("Sell them your picture") == nil)
    tell("photo", {what = "place", x = 900, y = 100, z = 10, area = "Testville", mark = 5}) T.ok("nor one of somewhere else", act("Sell them your picture") == nil)
    tell("photo", {what = "place", x = 110, y = 100, z = 10, area = "Testville", mark = 4}) T.mark() press("Sell them your picture") local k, v = T.sent("income") T.ok("a good one of the place is paid and printed", k == 1 and v.kind == "sale" and T.purse() == v.sum and has(nil, "picture"), T.purse()) T.ok("once", act("Sell them your picture") == nil)
    T.purse(0, 0) T.press("Tell something nobody knows") T.ok("without a secret there is no money", T.purse() == 0)
    C.deed("theft", -2, {seen = "nobody"}) T.ok("what nobody saw is still not in the paper", #C.list() == 1) C.press("Tell something nobody knows") T.ok("unless you tell them: paid, and without your name", T.purse() > 0 and #C.list() == 2 and C.list()[2].key == "s_theft" and C.list()[2].side == 0, T.purse())
    C.deed("bribe", -2, {seen = "nobody"}) T.ok("not every day", C.row("Tell something nobody knows") == nil) day(102) T.ok("two days later again", C.row("Tell something nobody knows") ~= nil)
  end)
  T.case("the storm and the match", function()
    if not town() then return end
    C.happens("news", {text = "Storm warning. Secure your windows and stay inside", kind = "weather", big = true, from = "storm"}) tell("storm_state", {state = "warning", name = "storm", level = 2}) T.ok("one story, not two lines, with what Storm season wrote", #C.list() == 1 and #stories() == 1 and C.text():find("on its way", 1, true) ~= nil and says("sober", "Secure your windows and stay inside.") and not says("loud", "Secure"), #C.list() .. ", " .. C.text())
    tell("storm_state", {state = "calm", name = "storm", level = 0}) T.ok("a state the paper does not know (calm) is no part of the story and no line", parts() == "warning" and #C.list() == 1 and #stories() == 1, parts() .. ", " .. #C.list())
    tell("storm_state", {state = "warning", name = "storm", level = 2}) day(101) tell("storm_state", {state = "on", name = "storm", level = 2}) tell("incident_state", {id = "i", kind = "fire", at = AT, state = "open", hurt = 0}) tell("incident_state", {id = "j", kind = "collapse", at = {x = 900, y = 0, z = 0}, state = "open", hurt = 1})
    W.sky = "Thunderstorm" T.need("weather")() tell("storm_state", {state = "over", name = "storm", level = 2}) C.happens("news", {text = "The storm is over. Glass and branches lie in the streets", kind = "weather", from = "storm"})
    T.ok("it goes on, and nobody writes about the weather besides it", parts() == "warning on over" and #C.list() == 3 and says("sober", "Glass and branches lie in the streets."), parts() .. ", " .. #C.list()) day(102) T.ok("the day after counts what really happened", parts():find("after$") ~= nil and says("sober", "come out 2 times"), body("sober"))
    st.items, st.stories, st.wins = {}, {}, 2 C.happens("news", {text = "Vice City 2, Port Gellhorn 1", kind = "sport", from = "match-day"}) local v = {name = "Stadium", x = 1, y = 1, text = "Vice City 2, Port Gellhorn 1", mine = "won", just = true} tell("match_over", v) tell("match_over", v)
    T.ok("the match is one line with its result", #C.list() == 1 and C.text() == v.text and says("sober", "win number 3 in a row"), body("sober")) v.just = nil tell("match_over", v) T.ok("and is not told again", #stories() == 1)
    v.text, v.mine, v.just = "Port Gellhorn 3, Vice City 0", "lost", true tell("match_over", v) T.ok("a defeat ends the row", st.wins == 0)
  end)
  T.case("no accident, and help in time", function()
    if not town() then return end
    tell("incident_state", {id = "f", kind = "fire", at = AT, state = "open", hurt = 1}) T.ok("a fire", one().kind == "fire") tell("incident_state", {id = "f", kind = "fire", at = AT, state = "clear", hurt = 0}) T.ok("everybody has got help", parts() == "first clear", parts())
    tell("incident_done", {id = "f", from = "test", what = "cause", n = 1}) T.ok("somebody lit it: now it is a crime, and goes on", one().kind == "arson" and has(nil, "cause") and says("sober", "on purpose"), parts())
    tell("incident_done", {id = "f", from = "test", what = "cause", n = 1}) T.ok("told once", select(2, parts():gsub("cause", "")) == 1)
    st.items, st.stories = {}, {} C.happens("offence", {id = "x", from = "fire", what = "arson", grade = 2, seen = "witness"}) T.ok("arson has words of its own", C.list()[1].key == "arson" and C.text():find("fire", 1, true) ~= nil, C.text())
  end)
  T.case("the city is afraid, and a series gets a name", function()
    if not town() then return end
    local function mood() local _, v = T.sent("mood_of_area") return v end
    T.mark() scene("a", "murder", {dead = 1}) local v = mood() T.ok("a murder: the part of town is afraid", v and v.area == "Testville" and v.fear == 70 and v.till > 100 and v.why == "Somebody was killed here.", v and v.fear)
    T.set("said", {}, "=news-city") T.mark() T.need("city").facts() T.wait(60) local n, f = T.sent("talk_fact") T.ok("people there talk about it", n > 0 and T.get("said", "=news-city").area_afraid == true, n)
    T.mark() day(102) v = mood() T.ok("a little less each day", v and v.fear == 46, v and v.fear) T.mark() tell("crime_scene_result", {id = "a", state = "caught"}) v = mood() T.ok("an arrest helps", v and v.fear == 23, v and v.fear) T.mark() day(103) v = mood() T.ok("until it is over", v and v.fear == 0, v and v.fear)
    T.need("city").facts() T.ok("they breathe out", T.get("said", "=news-city").area_calm == true)
    st.items, st.stories, st.mood = {}, {}, nil for i = 1, 3 do scene("s" .. i, "robbery", {at = {x = i * 500, y = 0, z = 0}, day = W.day}) end
    local s = stories()[3] T.ok("the third of a kind gives them a name", st.series.robbery and has(s, "series") and not has(stories()[2], "series") and T.need("stories").body(s, s.parts[#s.parts], "sober"):find(st.series.robbery.name, 1, true) ~= nil, parts(s))
    tell("crime_scene_result", {id = "s3", state = "caught"}) T.ok("one arrest, and it is over", st.series.robbery == nil and T.need("stories").body(s, s.parts[#s.parts], "loud"):find("Goodbye", 1, true) ~= nil, parts(s))
    T.need("cfg").mood = false T.mark() scene("z", "murder", {at = {x = 5000, y = 0, z = 0}, dead = 1, area = "Port", day = W.day}) T.ok("switched off nobody is afraid", T.sent("mood_of_area") == 0)
  end)
  T.case("five lines a day, with stories", function()
    if not town() then return end
    for i, w in ipairs({"wallet", "faint", "lost", "dog"}) do C.deed(w, 5) end me.x = 5000 for i = 1, 3 do scene("s" .. i, "murder", {at = {x = i * 500, y = 0, z = 0}, dead = 1}) end
    T.ok("never more than five, the weightiest first", #C.list() == 5 and C.list()[5].story ~= nil and C.text():find("killed", 1, true) ~= nil, #C.list())
    for i = 4, 20 do scene("s" .. i, "assault", {at = {x = i * 500, y = 0, z = 0}}) end T.ok("and never more stories than there is room for", #stories() <= 14 and #C.list() == 5, #stories())
  end)
  T.case("the page of a story", function()
    if not town() then return end
    C.deed("shooting", -5) for i = 1, 5 do scene("s" .. i, "murder", {at = {x = i * 500 - 400, y = 100, z = 0}, dead = 2, hurt = 3}) for k = 1, 4 do tell("crime_scene_find", {id = "s" .. i, n = k, what = "other", text = ("Something lay there, and it was a long story. "):rep(4), points = 1, about = "other"}) tell("crime_scene_quote", {id = "s" .. i, who = "witness", text = ("They heard a lot that night and told it all. "):rep(4)}) end end
    local a = C.row("Dead") or C.row("A death") T.ok("the first page leads there", a and a.open ~= nil and a.sub:find("Crime", 1, true) ~= nil, a and a.sub) day(103) day(107)
    local items, v = page() local bytes, longest = #vh.json.encode(v), 0 for _, p in pairs(v.pages) do for _, x in ipairs(p) do longest = math.max(longest, #x.text) end end
    T.ok("both papers, day by day", #items > 4 and items[3].text:find("Leonida Observer: ", 1, true) == 1 and items[5].text:find("Vice Flash: ", 1, true) == 1, items[3] and items[3].text) T.ok("it fits into one event, and each text into the phone", bytes < 32000 and longest <= 500, bytes .. ", " .. longest)
    T.need("cfg").front = 2 T.ok("the loud one can be in front", C.row("One week later") == nil and C.row("Forgotten?") ~= nil)
  end)
  T.case("every sentence of both papers can be printed", function()
    if not town() then return end
    local M, P, bad, count, longest = T.need("stories"), T.need("PRESS"), {}, 0, 0
    local F = {dead = 2, hurt = 3, trapped = 1, gave_up = true, began = "they", tape = true, list = {{what = "blood"}}, fits = true, text = "A text.", series = "The Quiet Cases", name = "The Quiet Cases", n = 3, m = 4, sum = 5, result = "prison", streak = 4}
    for kind in pairs(P.kinds) do for part in pairs(P.head.sober) do for step = 0, 3 do for side = -1, 1 do
      if not P.kinds[part] or part == kind then
        local f = {} for k, x in pairs(F) do f[k] = x end
        for _, what in ipairs(part == "fix" and {"hurt", "car", "area"} or part == "yours" and {"good_calm", "good_loud", "bad_calm", "bad_loud", "deny"} or part == "letter" and {"thank", "explain", "joke"} or part == "week" and {"caught", "known", "cold", "open"} or {"-"}) do
          f.what, f.how, f.result = what, what, part == "week" and what or f.result if part == "said" then f.list = {{text = "A text."}, {text = "A text.", officer = true}} end
          local s = {kind = kind, area = "Vice Beach", side = side, you = side ~= 0 and {step = step, look = {car = "Blista", wears = "a person in uniform", name = "Lucia"}} or nil}
          for _, paper in ipairs({"sober", "loud"}) do
            for _, t in ipairs(M.sentences(s, {p = P.kinds[part] and "first" or part, f = f}, paper)) do count, longest = count + 1, math.max(longest, #t) if t:find("[{}]") or #t > 150 or not t:find("^[%u%d$\"]") or not t:find("[%.!%?\":]$") then bad[t] = true end end
            local head = M.head(s, {p = P.kinds[part] and "first" or part}, paper) if head == "" or #head > 48 then bad["headline " .. part .. " " .. head] = true end
          end
        end
      end
    end end end end
    local t = {} for k in pairs(bad) do t[#t + 1] = k end T.ok(count .. " sentences, whole ones", count > 2000 and #t == 0, longest .. ": " .. table.concat(t, " / "))
  end)
  T.case("a load in the middle, and an old store", function()
    if not town() then return end
    scene("a", "murder", {dead = 1}) day(101) T.need("save")() local kept = vh.json.decode(vh.json.encode(T.need("_ENV").vh.store.get("paper", {}))) T.ok("the story is in the store", kept.stories and #kept.stories == 1 and kept.stories[1].kind == "murder")
    T.set("st", kept) st = kept T.need("stories").mend() scene("a", "murder", {dead = 1, day = 100}) tell("crime_scene_result", {id = "a", state = "caught"}) T.ok("it goes on where it was", #stories() == 1 and has(nil, "caught"), parts())
    W.day = 99 T.need("minute")() T.wait(60) T.ok("an older save: what has not been yet is not in the paper", #stories() == 0 and #C.list() == 0, #stories()) W.day = 100
    st = {items = {{no = 3, day = 100, hour = 9, area = "Port", kind = "crime", side = -1, weight = 5, key = "theft", line = 1, step = 1, look = {}}}, face = 50, no = 3, day = 100, week = {from = 99, lines = 1, good = 0, bad = 1, jobs = 0, earned = 5}, hushed = 1, last = {theft = 1}} T.set("st", st) T.need("stories").mend() T.need("city").mend()
    T.ok("a store of 0.5.0 is read as it is", #C.list() == 1 and C.text():find("Stolen in Port", 1, true) ~= nil and C.row("Make this story disappear") ~= nil, C.text()) scene("b", "robbery") T.ok("and new stories begin in it", #stories() == 1 and #C.list() == 2)
    st.stories = {{kind = "murder"}, "broken", {no = 7, kind = "party", day = 100}, stories()[1]} st.items[#st.items + 1] = {no = 99, story = 7, day = 100, weight = 3, side = 0} st.mood, st.series = {Port = "broken"}, {robbery = 5} T.need("stories").mend() T.need("city").mend() T.need("minute")() T.ok("broken ones go, the others stay", #stories() == 1 and #C.list() == 2, #stories())
    T.press("A new paper") st = T.need("st") T.ok("a new paper forgets them", #stories() == 0)
  end)
  T.case("the two of them", function()
    if not town() then return end
    local R, now = T.need("readers"), {} S.free, S.engaged, S.car, S.called = function() return true end, function() end, function() end, function() now.called = true end S.mayCall = function() return true end
    C.deed("shooting", -5) scene("a", "murder", {dead = 1}) T.need("cfg").reporter, st.face = true, 60 R.minute() T.wait(60) T.ok("a story brings a call, by somebody with a name", T.panel() ~= nil and T.panel().text:find("two minutes", 1, true) ~= nil and now.called, T.panel() and T.panel().text)
    T.answer("yes") T.wait(80) T.ok("they ask, and you can deny it", T.panel() and #T.panel().options == 4, T.panel() and #T.panel().options) T.answer("deny") T.wait(80) T.ok("it stands in the story, and it is a lie", has(nil, "yours") and one().lied == 100, parts())
    T.mark() tell("contacts_ask", {}) local k, v = T.sent("contacts") T.ok("they are in your contacts", k == 1 and #v.list == 2 and v.list[1].name == "Ines Calder" and #v.list[1].acts == 3, k) T.ok("a second interview today is grey", v.list[1].acts[1].why ~= nil and v.list[1].acts[3].why == nil)
    tell("contact_call", {from = "news", id = "loud", act = "press"}) T.ok("you can lean on them there, too", one().pressed == true) st.known, st.face = nil, 0 T.mark() tell("contacts_ask", {}) T.ok("who never was in the paper has no numbers", T.sent("contacts") == 0)
  end)
  T.case("somebody at your door", function()
    if not town() then return end
    local R, ped, gone = T.need("readers"), {at = {x = 140, y = 100, z = 10}}, nil
    S.free, S.engaged, S.car, S.called, S.room, S.alive, S.seen, S.mayCall = function() return true end, function() end, function() end, function() end, function() return 3 end, function() return true end, function() return false end, function() return true end
    S.person = function(o) return {ped = ped, gone = o.gone} end S.leave = function(q, why, how) q.over, gone = true, how end S.beside = function(q) return q end
    T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 0 end) T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return W.inside or 0 end) local native = vh.native T.fakeVh("native", function(name, ...) if name == "TASK::TASK_GO_TO_ENTITY" then W.walks = true return nil end return native(name, ...) end)
    local talk = vh.talk T.fakeVh("talk", function(o) local c = {} for i, x in pairs(o) do c[i] = x end c.ped = nil return talk(c) end)
    C.deed("shooting", -5) scene("a", "murder", {dead = 1}) T.need("cfg").visits, st.face = true, 90
    R.tick() T.ok("without a home nobody comes", R.visiting() == nil) tell("home_folk", {from = "home", list = {{k = "h", name = "Home", x = 110, y = 100, z = 10}}}) W.hour = 23 R.tick() T.ok("nor at night", R.visiting() == nil) W.hour = 12 st.face = 50 R.tick() T.ok("nor when they do not know your name", R.visiting() == nil) st.face = 90
    R.tick() T.wait(60) T.ok("they come on foot", R.visiting() ~= nil and W.walks == true) R.tick() T.ok("and ask when they are there", T.panel() == nil) ped.at.x = 102 R.tick() T.wait(60) T.ok("the question", T.panel() ~= nil and #T.panel().options == 4) T.answer("calm") T.wait(80) T.ok("answered: they go", R.visiting() == nil and gone == "walk" and has(nil, "yours"), tostring(gone))
    st.interview = nil R.tick() T.ok("not again for days", R.visiting() == nil) st.visit = nil C.list()[1].asked = nil ped.at.x = 140 R.tick() T.wait(60) W.inside = 5 R.tick() T.ok("a door between you: they go", R.visiting() == nil) W.inside = 0
    st.visit = nil R.tick() T.wait(60) R.reset() T.ok("a load ends it", R.visiting() == nil and gone == "now", tostring(gone)) tell("home_folk", {from = "home", list = {}})
  end)

  T.case("in the game: a reporter comes up to you", function()
    if T.rehearsal then return T.skip("a reporter on foot", "only in the game") end
    local s, R = T.need("S"), T.need("readers")
    T.keep(s) s.mayCall = function() return false end s.called()
    if not s.free() or s.car(s.me()) then return T.skip("a reporter", "on foot and without stars") end
    if not C.begin() then return end
    T.need("cfg").visits = true T.later(function() R.reset() end)
    C.deed("rescue", 7) R.begin(C.list()[1], "sober") local v = R.visiting()
    T.till(6000, function() return v.q ~= nil or R.visiting() == nil end)
    if not v.q then return T.game("somebody comes", false, "no place or no person") end
    local first = s.far(s.pos(v.q.ped), s.pos(s.me()))
    T.till(50000, function() return T.panel() ~= nil or R.visiting() == nil end)
    T.game("they walk up to you and ask", T.panel() ~= nil, string.format("from %.0f m", first)) T.shot("city-news-reporter")
  end)
  T.case("in the game: what the paper sees around you", function()
    if T.rehearsal then return T.skip("streets, people and cars", "only in the game") end
    local s, link = T.need("S"), T.need("LINK")
    T.value("the part of town", s.area())
    T.value("people near, three make a fight public", #vh.nearby_people(60, 12))
    local other = link.car("none") T.value("a car they could mix yours up with", other or "none near")
    if other then T.game("another car near you has a name", #other > 1, other) end
  end)
end
