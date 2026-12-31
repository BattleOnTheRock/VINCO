-- Test of City news (docs/mod-tests.md): every staged deed gets the line that fits, nothing is written without an event, who you
-- are becomes known step by step, interview, money for silence, correction, the tip, the week. The real paper is put back afterwards.
local s                                            -- the situation: which day, what the weather is, where you are
local function begin()
  while T.panel() do T.answer(nil, "closed") end
  local w = {day = 100, hour = 12, sky = nil, mission = false}
  s = w
  for _, name in ipairs({"st", "tip", "lastStory", "lastBreaking", "dice", "asking"}) do local was = T.get(name) T.later(function() T.set(name, was) T.need("save")() end) end
  T.set("st", {items = {}, face = 0, no = 0, day = 100}) T.set("tip", nil) T.set("asking", nil) T.set("lastStory", -1e9) T.set("lastBreaking", -1e9)
  T.set("dice", function(k) return k and 1 or 0 end)
  local S = T.need("S")
  for name, fn in pairs({day = function() return w.day end, hour = function() return w.hour end, area = function() return "Testville" end}) do
    local was = S[name] S[name] = fn T.later(function() S[name] = was end)
  end
  T.fakeVh("mission", function() return w.mission end) T.fakeVh("translate", function(text) return text end)
  T.fakeVh("weather", function() return nil end) T.fakeVh("weather_name", function() return w.sky end) T.fake("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME", 1)
  T.fakeVh("outfit", function() return w.wears end) T.fake("PED::GET_VEHICLE_PED_IS_USING", nil)
  for _, id in ipairs({"on", "breaking", "mistakes", "weather"}) do local cfg = T.need("cfg") local was = cfg[id] cfg[id] = id ~= "mistakes" T.later(function() cfg[id] = was end) end
  T.wait(60) T.mark()
  return w
end
local function list() return T.need("st").items end
local function text(i) local it = T.need("sorted")()[i or 1] return it and T.need("fill")(it) or "nothing" end
local function happens(event, v) T.set("lastStory", -1e9) T.emit(event, v) T.wait(80) end
local function deed(what, points, more) local v = {what = what, points = points, seen = "witness", from = "test", day = 100, hour = 12, area = "Testville"} for k, x in pairs(more or {}) do v[k] = x end happens("deed", v) end
local function site() T.mark() T.emit("web_ask", {}) T.wait(60) local _, v = T.sent("web_site") return v and v.items or {}, v end
local function row(words) for _, a in ipairs((site())) do if a.text:find(words, 1, true) then return a end end end
local function press(words) local a = row(words) if not a then T.ok("the page has \"" .. words .. "\"", false) return end T.emit("web_do", {from = "news", id = "news", act = a.act}) T.wait(80) return a end

T.case("no event, no line", function()
  if not begin() then return end
  T.need("minute")() T.wait(100) T.ok("nothing happened: an empty paper", #list() == 0 and row("Nothing has happened yet") ~= nil, #list())
  deed("wallet", 4, {seen = "nobody"}) deed("favour", 1) deed("strange", 0) happens("deed", {points = 5}) happens("deed", "broken") happens("news", {text = 5}) happens("verdict", {result = "none"})
  T.ok("what nobody saw, what is between two people, what is broken: not in the paper", #list() == 0, #list() .. ", " .. text())
  s.mission = true deed("wallet", 4) T.ok("nothing of a mission", #list() == 0) s.mission = false
  T.need("cfg").on = false deed("wallet", 4) T.ok("switched off: nothing", #list() == 0)
end)
T.case("ten deeds, ten stories", function()
  if not begin() then return end
  for _, d in ipairs({{"wallet", 4, "handed in a wallet"}, {"wallet", -3, "kept it"}, {"faint", 4, "fainted"}, {"lost", 5, "child"}, {"snatch", 4, "Bag thief"}, {"rescue", 4, "Saved"}, {"threaten", -3, "threatened"}, {"shooting", -5, "Shots"}, {"theft", -2, "Stolen"}, {"quarrel", 3, "handshake"},
    {"left wounded", -2, "lay hurt"}, {"something new", 3, "did something good"}, {"something new", -3, "Trouble"}}) do
    T.need("st").items = {} deed(d[1], d[2])
    T.ok(d[1] .. " " .. d[2], #list() == 1 and text():find(d[3], 1, true) ~= nil and text():find("Testville", 1, true) ~= nil and not text():find("{", 1, true), text())
  end
end)
T.case("the city goes on without you", function()
  if not begin() then return end
  for event, words in pairs({bounty_paid = "bounty", chaos_started = "What was that", city_job_done = "city services", police_arrest = "An arrest", courier_delivered = "Parcels", taxi_boarded = "taxi", crew_called = "group of people", partner_called = "very close", pet_called = "whistle", photo_on = "pictures", race_recording = "Tyre marks", train_on = "train"}) do
    T.need("st").items = {} happens(event, {}) T.ok(event, #list() == 1 and text():find(words, 1, true) ~= nil and list()[1].side == 0, text())
  end
  T.need("st").items = {} happens("ride", {state = "off"}) T.ok("the end of a ride is none", #list() == 0) happens("ride", {state = "riding"}) T.ok("one that comes is", #list() == 1, text())
  T.need("st").items = {} T.emit("deed", {what = "faint", points = 4, seen = "witness"}) T.emit("world_event_done", {kind = "faint"}) T.wait(1800) T.ok("an event with its deed: one story", #list() == 1 and list()[1].key == "faint", #list())
  T.need("st").items = {} happens("world_event_done", {kind = "race"}) T.wait(1800) T.ok("without one: a story of its own", #list() == 1 and list()[1].key == "world_event_done", #list())
  happens("news", {text = "The bridge is closed", kind = "traffic", area = "Port", from = "test"}) T.ok("what another mod writes is taken word for word", T.need("fill")(list()[2]) == "The bridge is closed" and list()[2].kind == "traffic", T.need("fill")(list()[2]))
end)
T.case("law, work and money", function()
  if not begin() then return end
  for _, o in ipairs({{"speeding by far", "race track"}, {"running a red light", "red light"}, {"hit and run", "Hit and run"}, {"robbery", "Robbery"}, {"car theft", "A car is gone"}, {"theft", "Stolen"}, {"bribing a witness", "Trouble"}}) do
    T.need("st").items = {} happens("offence", {id = "x", from = "test", what = o[1], grade = 2, seen = "officer", evidence = 50, area = "Testville"}) T.ok(o[1], text():find(o[2], 1, true) ~= nil, text())
  end
  T.need("st").items = {} T.set("lastStory", -1e9) T.emit("deed", {what = "threat", points = -3, seen = "witness"}) T.wait(60) T.emit("offence", {id = "x", from = "test", what = "a threat", grade = 2, seen = "witness"}) T.wait(60) T.ok("a deed and its offence: one story", #list() == 1, #list())
  for _, r in ipairs({"free", "fine", "community", "probation", "driving_ban", "course", "prison"}) do T.need("st").items = {} happens("verdict", {id = "x", what = "speeding", result = r, sum = 400, days = 0}) T.ok("the court: " .. r, #list() == 1 and not text():find("{", 1, true), text()) end
  T.need("st").items = {} happens("job_over", {from = "x", id = "a", title = "Night courier", pay = 200, good = true, stars = 3, minutes = 9}) T.ok("a job like every other is no news", #list() == 0)
  happens("job_over", {from = "x", id = "a", title = "Night courier", pay = 200, good = true, stars = 5, minutes = 9}) T.ok("a very good one is", text():find("Night courier", 1, true) ~= nil, text())
  T.need("st").items = {} happens("income", {from = "x", what = "a car", sum = 4900, kind = "sale"}) T.ok("$4,900 are nobody's business", #list() == 0) happens("income", {from = "x", what = "wage", sum = 200, kind = "wage"}) T.ok("$5,100 in a day are", text():find("$5100", 1, true) ~= nil, text())
  happens("income", {from = "x", what = "wage", sum = 200, kind = "wage"}) T.ok("told once", #list() == 1)
end)
T.case("five lines a day", function()
  if not begin() then return end
  for i, w in ipairs({"wallet", "faint", "lost", "dog", "key"}) do deed(w, 2) end
  T.ok("five", #list() == 5) deed("music", 1) T.ok("a small sixth one has no room", #list() == 5 and list()[5].key == "key", #list())
  deed("rescue", 5) T.ok("a weighty one takes the place of the lightest", #list() == 5 and text():find("Saved", 1, true) ~= nil, text())
  deed("rescue", 5) T.ok("the same again is one line that weighs more", #list() == 5 and T.need("sorted")()[1].count == 2 and row("(2x)") ~= nil, T.need("sorted")()[1].count)
  s.day = 101 T.need("minute")() deed("drunk", 2) T.ok("tomorrow's paper has room again", #list() == 6 and row("Yesterday") ~= nil, #list()) T.shot("city-news")
  s.day = 103 T.need("minute")() T.ok("after three days the old ones go", #list() == 1, #list())
end)
T.case("who you are", function()
  if not begin() then return end
  s.wears = {jacket = true}
  local st = T.need("st") local find = function(words) return text():find(words, 1, true) ~= nil end
  deed("faint", 4) T.ok("first you are somebody", find("Somebody helped"), text())
  T.fakeVh("model_name", function() return "Blista" end) T.fakeVh("model_key", function() return 1 end) T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return vh.native("PLAYER::PLAYER_PED_ID") end)
  st.last, st.items, st.face = nil, {}, 20 deed("faint", 4) T.ok("then a car", find("An unknown person in a Blista helped"), text())
  st.last, st.items, st.face = nil, {}, 50 deed("faint", 4) T.ok("then what you wear", find("A person in a jacket helped"), text())
  T.fakeVh("model_name", function() return "player_lucia" end) st.last, st.items, st.face = nil, {}, 90 deed("faint", 4) T.ok("in the end your name", find("Lucia helped"), text())
  T.ok("the page says how far they are", T.says("What they know of you") == "They know your name", T.says("What they know of you"))
  st.last, st.items, st.face = nil, {}, 0 deed("threat", -3, {seen = "officer"}) T.ok("an officer's eyes tell more than others", st.face == 20, st.face)
  s.day = 104 T.need("minute")() T.ok("quiet days let them forget", st.face == 8, st.face)
end)
T.case("headlines for the others", function()
  if not begin() then return end
  for i, w in ipairs({"wallet", "faint", "lost"}) do deed(w, 1 + i) end
  T.mark() T.need("minute")() T.wait(60)
  local _, v = T.sent("headlines") T.ok("the weightiest first, ready to read", v and #v.list == 3 and v.list[1].text:find("child", 1, true) ~= nil and v.list[1].area == "Testville" and v.list[1].day == 100 and v.list[1].kind == "people", v and #v.list)
  T.mark() T.emit("day_ask", {}) T.wait(60) local _, l = T.sent("day_line") T.ok("My day has the first one", l and l.text == v.list[1].text, l and l.text)
  T.ok("the menu shows them as well", T.says("Story 1") == v.list[1].text, T.says("Story 1"))
end)
T.case("breaking news", function()
  if not begin() then return end
  deed("faint", 4) T.ok("not for every story", not T.told("fainted"), T.notices())
  deed("shooting", -7) T.ok("something big is on the screen", T.told("Shots in"), T.notices()) T.mark()
  happens("news", {text = "The bank was robbed", big = true, from = "test"}) T.ok("but not twice in five minutes", not T.told("The bank"), T.notices())
end)
T.case("an interview", function()
  if not begin() then return end
  T.press("Interview: the calm way") T.ok("nobody asks without a story", T.told("Nobody wants an interview"), T.notices())
  deed("rescue", 5) T.mark() press("Interview: stay modest")
  local _, d = T.sent("deed") T.ok("modest: your name goes up there", d and d.what == "interview" and d.points == 3 and d.area == "Testville", d and d.points) T.ok("and it is in the paper", text():find("Interview", 1, true) ~= nil and #list() == 2, text())
  deed("theft", -4) T.ok("once a day", row("Interview: say sorry") == nil) T.press("Interview: the loud way") T.ok("also from the menu", T.told("One interview a day"), T.notices())
  s.day = 101 T.mark() local face = T.need("st").face press("Interview: laugh about it") _, d = T.sent("deed") T.ok("laughing about it: your name goes down, your face is known", d and d.points == -4 and T.need("st").face == math.min(100, face + 25), d and d.points)
end)
T.case("letters from readers", function()
  if not begin() then return end
  deed("rescue", 5) T.ok("two readers write under a big story", #T.need("readers").letters(list()[1]) == 2 and row("Letters to the paper") ~= nil, #T.need("readers").letters(list()[1]))
  T.mark() press("Write back: make a joke") local _, d = T.sent("deed") T.ok("a joke about something good: people like it", d and d.points == 2 and d.area == "Testville", d and d.points) T.ok("one letter a day", row("Write back") == nil)
  s.day = 101 deed("theft", -4) T.mark() press("Write back: make a joke") _, d = T.sent("deed") T.ok("about something bad they do not", d and d.points == -2, d and d.points)
  T.need("cfg").letters = false T.ok("switched off nobody writes", row("Letters to the paper") == nil) T.need("cfg").letters = true
end)
T.case("the reporter", function()
  if not begin() then return end
  local S, R = T.need("S"), T.need("readers") for name, fn in pairs({mayCall = function() return true end, called = function() end, free = function() return true end, car = function() end}) do local was = S[name] S[name] = fn T.later(function() S[name] = was end) end
  deed("rescue", 7) R.minute() T.ok("nobody finds you while you are somebody", T.panel() == nil) T.need("st").face = 60 R.minute() T.wait(60)
  T.ok("a big story, and they know you: a call", T.panel() ~= nil and T.panel().text:find("two minutes", 1, true) ~= nil, T.panel() and T.panel().text) T.answer("yes") T.wait(80)
  T.ok("a question", T.panel() and #T.panel().options == 3, T.panel() and T.panel().text) T.mark() T.answer("calm") T.wait(80) local _, d = T.sent("deed") T.ok("what you say is in the paper", d and d.points == 3 and list()[#list()].interview == true, d and d.points)
  R.minute() T.ok("once a day", T.panel() == nil) s.day = 101 deed("threat", -7) R.minute() T.wait(60) T.answer("no") T.wait(60) T.ok("no comment costs nothing", T.panel() == nil and T.need("st").interview ~= 101)
  T.need("st").hush, s.day = 500, 101 T.ok("an older save does not make the paper wait for years", T.need("hushWait")() == 0, T.need("hushWait")())
  T.need("st").items = {} happens("hospital_state", {id = "x", state = "driving"}) T.ok("an ambulance is in the paper", #list() == 1 and list()[1].key == "ambulance", text())
end)
T.case("money for silence", function()
  if not begin() then return end
  T.press("Make the worst story disappear") T.ok("nothing to hide", T.told("no bad story"), T.notices())
  deed("threat", -4) deed("faint", 4) local it = T.need("worst")() local sum = T.need("price")(it)
  T.ok("between $500 and $5,000", sum >= 500 and sum <= 5000 and sum % 100 == 0, sum) T.ok("small and big stories stay in there", T.need("price")({weight = 1}) == 500 and T.need("price")({weight = 40}) == 5000)
  T.purse(100, 0) press("Make this story disappear") T.ok("too little money: it stays", #list() == 2 and T.purse() == 100, T.purse())
  T.purse(6000, 0) press("Make this story disappear") T.ok("paid, and it is gone", #list() == 1 and list()[1].key == "faint" and T.purse() == 6000 - sum, T.purse()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == sum and e.kind == "dark", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  deed("theft", -4) s.day = 102 T.ok("not again within three days", row("Make this story disappear").why ~= nil) T.press("Make the worst story disappear") T.ok("nor from the menu", T.purse() == 6000 - sum, T.purse())
  T.need("st").items = {} s.day = 103 deed("theft", -4) T.need("st").hushed = 2 T.press("Make the worst story disappear") T.wait(80) T.ok("the third time that is the story", #list() == 1 and list()[1].key == "hushed", text())
end)
T.case("a false report", function()
  if not begin() then return end
  T.need("cfg").mistakes = true
  for i, w in ipairs({"wallet", "faint", "lost"}) do deed(w, 2) end T.ok("three good ones are told as they were", T.need("wrong")() == nil)
  deed("rescue", 4) local it = T.need("wrong")() T.ok("the fourth is told the wrong way round", it and it.side == -1 and it.was == "rescue", it and it.key)
  T.mark() press("That is wrong: correct it") local _, d = T.sent("deed") T.ok("corrected: no money, and your name goes up", T.need("wrong")() == nil and it.key == "corrected" and it.side == 1 and d and d.what == "corrected" and d.points == 2, it.key)
  T.press("Correct a false report") T.ok("nothing else is wrong", T.told("Nothing in the paper is wrong"), T.notices())
end)
T.case("the tip of the day", function()
  if not begin() then return end
  T.need("newTip")() T.wait(100) T.emit("job_offer", {from = "courier", id = "no", title = "Not for you", pay = 900, ok = false, why = "no licence"}) T.wait(60) T.set("asking", {}) T.wait(1600) T.ok("nobody offers anything: no tip", T.says("Tip of the day") == "none today", T.says("Tip of the day"))
  T.set("asking", nil) T.need("newTip")() T.wait(60) T.set("asking", {}) T.emit("job_offer", {from = "courier", id = "night", title = "Night courier", pay = 240, minutes = 10, place = "Port", ok = true}) T.wait(1700)
  T.ok("a job that is really there", T.says("Tip of the day") == "Help wanted: Night courier, Port, $240", T.says("Tip of the day")) T.mark()
  local there = true local id = vh.on("job_ask", function() if there then vh.emit("job_offer", {from = "courier", id = "night", title = "Night courier", pay = 240, ok = true}) end end) T.later(function() vh.off(id) end)
  press("Help wanted: Night courier") T.wait(700) local _, v = T.sent("job_take") T.ok("taken from the page, when it is still offered", v and v.from == "courier" and v.id == "night", v and v.id) T.ok("then it is gone", row("Help wanted") == nil)
  T.need("newTip")() T.wait(1700) T.ok("the same tip again", T.says("Tip of the day") == "Help wanted: Night courier, $240", T.says("Tip of the day")) there = false T.mark() T.press("Follow the tip") T.wait(700)
  T.ok("the job of this morning is gone by now: it says so, and takes nothing", T.sent("job_take") == 0 and T.told("that job is gone"), T.notices())
  T.need("newTip")() T.wait(60) T.set("asking", {}) T.emit("places", {from = "Homes", list = {{name = "My flat", x = 1, y = 1, z = 1}, {name = "For sale: Beach house", x = 5, y = 6, z = 7}}}) T.wait(1700) T.mark()
  T.press("Follow the tip") T.wait(60) _, v = T.sent("guide_to") T.ok("something for sale: the way there", v and v.name == "For sale: Beach house" and v.x == 5, v and v.name)
end)
T.case("the week in numbers", function()
  if not begin() then return end
  T.need("st").week = {from = 100, lines = 0, good = 0, bad = 0, jobs = 0, earned = 0}
  deed("wallet", 3) deed("theft", -3) happens("job_over", {title = "A job", good = true, stars = 3, pay = 5}) happens("income", {sum = 250})
  local w = T.need("st").week T.ok("counted", w.lines == 2 and w.good == 1 and w.bad == 1 and w.jobs == 1 and w.earned == 250, w.lines .. ", " .. w.earned)
  s.day = 107 T.mark() T.need("minute")() T.wait(60) local _, m = T.sent("mail") T.ok("after seven days a letter with your numbers", m and m.text:find("Stories about you: 2", 1, true) ~= nil and m.text:find("$250", 1, true) ~= nil, m and m.text)
  T.ok("and a new week begins", T.need("st").week.lines == 0 and row("Last week") ~= nil)
end)
T.case("the week counts what was printed, and a job that was called off is no bad job", function()
  if not begin() then return end
  T.need("st").week = {from = 100, lines = 0, good = 0, bad = 0, jobs = 0, earned = 0}
  for _, w in ipairs({"wallet", "faint", "lost", "dog", "key"}) do deed(w, 3) end deed("music", 1) deed("wallet", 3)
  local w = T.need("st").week T.ok("five stories in the paper: five in the week, not the one without room, and the same again once", #list() == 5 and w.lines == 5 and w.good == 5, w.lines .. " lines, " .. w.good .. " good")
  T.need("st").items = {} happens("job_over", {from = "police-duty", id = "shift", title = "A shift with the police", pay = 0, good = false, stars = 0, why = "cut short"})
  T.ok("cut short and nobody's fault: nothing went wrong", #list() == 0, text())
  happens("job_over", {from = "x", id = "a", title = "Night courier", pay = 0, good = false, stars = 0}) T.ok("one that really went wrong is in the paper", #list() == 1 and list()[1].key == "job_bad", text())
end)
T.case("the weather", function()
  if not begin() then return end
  for name, key in pairs({["Heavy rain"] = "w_rain", ["Thunderstorm"] = "w_storm", ["Clear sky"] = "w_clear", ["Scattered clouds"] = "w_cloud", ["Fog"] = "w_fog", ["High pressure"] = "w_clear", ["Haze"] = "w_clear", ["Mixed heavy"] = "w_cloud",
                          ["Convection"] = "w_cloud", ["Sandstorm"] = "w_storm"}) do
    T.need("st").items, T.need("st").sky, s.sky = {}, nil, name T.need("weather")() T.ok(name, #list() == 1 and list()[1].key == key, text())
  end
  T.need("st").items, T.need("st").sky, s.sky = {}, nil, "Mission weather" T.need("weather")() T.ok("not the weather of a mission", #list() == 0)
  s.sky = "Clear sky" T.need("weather")() s.sky = "Rain" T.need("weather")() T.ok("one line a day", #list() == 1, #list()) s.sky = "Thunderstorm" T.need("weather")() T.ok("and one more for a storm", #list() == 2, #list())
end)
T.case("every line of the paper can be printed", function()
  if not begin() then return end
  local count, bad = 0, {}
  for key, e in pairs(T.need("TEXT")) do
    for i = 1, #e do
      count = count + 1
      for step = 0, 3 do
        local t = T.need("fill")({key = key, line = i, step = step, area = "Vice Beach", job = "Night courier", sum = 400, look = {car = "Blista", wears = "a person in uniform", name = "Lucia"}})
        if t:find("[{}]") or #t > 150 or not t:find("^[%u%d$%[]") then bad[#bad + 1] = t end
      end
    end
  end
  T.ok(count .. " lines, each at four steps", count >= 115 and #bad == 0, table.concat(bad, " / "))
end)
T.case("kept over a restart", function()
  if not begin() then return end
  deed("wallet", 4) T.need("save")()
  local saved = T.need("_ENV").vh.store.get("paper", {}) T.ok("the paper is in the store", type(saved.items) == "table" and #saved.items == 1 and saved.items[1].key == "wallet")
  T.press("A new paper") T.ok("a new paper is empty", #list() == 0 and T.need("st").face == 0)
end)
T.case("the sky turns, and the others know which story is about you", function()
  if not begin() then return end
  local clock = 100 * 1440 + 480 local S = T.need("S") local was = S.minute S.minute = function() return clock end T.later(function() S.minute = was end)
  T.need("st").items, T.need("st").sky = {}, nil
  s.hour, s.sky = 3, "Clear sky" T.need("weather")() T.ok("nobody writes about the beach at three in the morning", #list() == 0, text())
  s.hour = 8 T.need("weather")() T.ok("at eight it is clear", text():find("Clear sky", 1, true) ~= nil, text())
  s.sky = "Rain" T.need("weather")() clock = clock + 30 T.need("weather")() T.ok("a shower changes nothing", #list() == 1 and text():find("Clear sky", 1, true) ~= nil, text())
  clock = clock + 40 T.need("weather")() T.ok("a day of rain does", #list() == 1 and text():find("ain", 1, true) ~= nil, text())
  T.need("st").items, T.need("st").face = {}, 50 deed("wallet", 3) deed("theft", -4)
  T.mark() T.need("minute")() T.wait(60) local _, v = T.sent("headlines")
  T.ok("two stories about you, and they know your face", v and #v.list == 2 and v.list[1].step == 2 and v.list[1].side == -1 and v.list[2].side == 1, v and v.list[1].step)
  T.need("st").items = {} happens("ride", {state = "riding"}) T.mark() T.need("minute")() T.wait(60) _, v = T.sent("headlines") T.ok("the city's own are nobody's", v and v.list[1].side == 0 and v.list[1].step == nil)
end)
-- The stories that go on, the two papers and their people have a file of their own.
load(vh.read_file("better-life/parts/news/stories_test.lua") or vh.read_file("parts/news/stories_test.lua") or vh.read_file("stories_test.lua"), "=stories_test.lua")()(T, {begin = begin, deed = deed, happens = happens, site = site, row = row, press = press, list = list, text = text})

T.case("Jason and Lucia: a paper of 1.0.0 goes whole to who is played first, the other one is a stranger to it", function()
  if not begin() then return end
  local char = "player_jason"
  T.fakeVh("model_name", function() return char end) T.fakeVh("model_key", function() return 1 end)
  local function play(name) char = "player_" .. name T.wait(1300) end
  local function canon(v)                          -- the same words for the same content, in whatever order a table keeps it
    if type(v) ~= "table" then return tostring(v) end
    local keys, t = {}, {}
    for k in pairs(v) do keys[#keys + 1] = k end
    table.sort(keys, function(a, b) return tostring(a) < tostring(b) end)
    for _, k in ipairs(keys) do t[#t + 1] = tostring(k) .. ":" .. canon(v[k]) end
    return "{" .. table.concat(t, ",") .. "}"
  end
  local function own(st) local t = {} for _, k in ipairs({"face", "trust", "week", "interview", "hush", "hushed", "known", "good"}) do t[#t + 1] = k .. "=" .. canon(st[k]) end return table.concat(t, " ") end
  local function sides() local t = {} for _, it in ipairs(list()) do t[#t + 1] = tostring(it.side) end return table.concat(t, " ") end
  play("jason") deed("threaten", -3) deed("rescue", 4)
  local st = T.need("st")
  st.face, st.known, st.trust, st.interview, st.hush, st.hushed, st.good, st.week = 60, true, {sober = 2, loud = -1}, 99, 98, 2, 3, {from = 97, lines = 4, good = 1, bad = 3, jobs = 2, earned = 900}
  st.who, st.people, st.taken = nil, nil, nil for _, it in ipairs(st.items) do it.who, it.away = nil, nil end      -- as 1.0.0 wrote it: no names anywhere
  local old, whole, was, wasSides = vh.json.encode(st), canon(st), own(st), sides()
  T.ok("the old paper has a bad and a good story about you", wasSides == "-1 1" or wasSides == "1 -1", wasSides)
  if not T.has("persona") then return T.ok("the paper is kept for each of the two", false, "this version has one paper for both") end
  T.ok("played as Jason: the paper of before is his", T.need("persona")("jason") == true and st.who == "jason") st.who = nil
  T.ok("and nothing of it is lost or changed", canon(st) == whole, own(st)) st.who = "jason"
  T.mark() play("lucia")
  T.ok("Lucia is a stranger to the paper: not known, no week, no interview given, no money paid", st.who == "lucia" and st.face == 0 and st.trust == nil and st.week == nil and st.interview == nil and st.hush == nil and st.known == nil, own(st))
  T.ok("the stories about Jason are stories about somebody for her", sides() == "0 0" and T.need("topic")() == nil, sides())
  local rows = {} for _, a in ipairs((site())) do rows[#rows + 1] = tostring(a.text) end rows = table.concat(rows, " | ")
  T.ok("no interview and no hush money for what she did not do", not rows:find("Interview", 1, true) and not rows:find("Make this story disappear", 1, true), rows)
  T.ok("what Jason is to the paper waits for him", type(st.people) == "table" and type(st.people.jason) == "table" and own(st.people.jason) == was, st.people and st.people.jason and own(st.people.jason) or "nothing kept")
  deed("wallet", 4) local hers = st.face T.ok("what she does counts for her", hers > 0 and st.face < 60 and #list() == 3, hers)
  play("jason")
  T.ok("back as Jason: all of his is there again", st.who == "jason" and own(st) == was, own(st))
  local mine, other = 0, 0 for _, it in ipairs(list()) do if it.who == "jason" and it.side ~= 0 then mine = mine + 1 elseif it.who == "lucia" and it.side == 0 then other = other + 1 end end
  T.ok("his two stories are about him again, hers is not", mine == 2 and other == 1, mine .. " / " .. other)
  play("lucia") T.ok("and Lucia finds hers as she left it", st.who == "lucia" and st.face == hers and sides():gsub("0", ""):find("1", 1, true) ~= nil, own(st) .. " " .. sides())
  -- the same through the store, as after an update: the part starts with the paper that 1.0.0 saved
  local BUNDLE = "@better-life/main.lua"
  local switch = T.need("switchPart", BUNDLE)
  local function runs() return T.need("running", BUNDLE).news ~= nil end
  switch("news", false) T.till(3000, function() return not runs() end) T.wait(200)
  local kept = vh.store.get("news.paper") T.later(function() vh.store.set("news.paper", kept) end)
  vh.store.set("news.paper", vh.json.decode(old)) char = "player_jason"
  switch("news", true) T.till(3000, runs) T.wait(300)
  T.fakeVh("model_name", function() return char end) T.fakeVh("model_key", function() return 1 end) T.wait(1300)
  st = T.need("st")
  T.ok("loaded from a store of 1.0.0: Jason has what was there, to the last field", st.who == "jason" and own(st) == was and sides() == wasSides, tostring(st.who) .. " " .. own(st) .. " " .. sides())
  play("lucia") T.ok("and Lucia starts as a stranger there, too", st.who == "lucia" and st.face == 0 and sides() == "0 0", own(st) .. " " .. sides())
  play("jason") T.ok("nothing was lost on the way", own(st) == was and sides() == wasSides, own(st) .. " " .. sides())
end)
