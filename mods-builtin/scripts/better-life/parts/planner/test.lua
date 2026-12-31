-- Test of the planner (docs/mod-tests.md): the clock and the place are the test's own, so a day passes in a moment.
local HOURS, MINUTES, DAY, COORDS = "CLOCK::GET_CLOCK_HOURS", "CLOCK::GET_CLOCK_MINUTES", "CLOCK::GET_CLOCK_DAY_OF_MONTH", "ENTITY::GET_ENTITY_COORDS"
local dates, diary, goals, S = T.need("dates"), T.need("diary"), T.need("goals"), T.need("S")
local clock = {day = 5, hour = 10, min = 0}
local place = {x = 100.0, y = 200.0, z = 10.0}
local function stage(quick)                       -- our own clock, our own place, an empty calendar; all of it back afterwards
  clock.day, clock.hour, clock.min = 5, 10, 0
  place = {x = 100.0, y = 200.0, z = 10.0}
  T.fake(HOURS, function() return clock.hour end)
  T.fake(MINUTES, function() return clock.min end)
  T.fake(DAY, function() return clock.day end)
  T.fake("CLOCK::GET_CLOCK_MONTH", 0)
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026)
  T.fake(COORDS, function() return place end)
  T.fakeVh("mission", function() return false end)
  T.fakeVh("street", function() return "Ocean Drive", nil, "South Beach", "Vice City" end)
  local function empty() local all = T.need("list", "=dates") for i = #all, 1, -1 do table.remove(all, i) end pcall(T.set, "shown", nil, "=dates") end      -- all of them, also those that rest
  empty()
  T.set("last", nil)
  T.later(function() empty(); dates.stopLead(); diary.forget() end)
  if not quick then T.wait(2100) end
  diary.forget()
  T.mark()
end
local function today() return S.day() end

T.case("with Home and sleep there is one note in the morning", function()
  stage() T.toggle("Good morning with ideas", true)
  local home = true T.fakeVh("better", {running = function(p) return p == "home" and home end})
  T.later(function() T.set("hold", 0) end)
  local function fresh() T.set("ideas", {list = {}}) T.set("askedAt", nil) T.set("hold", 0) clock.hour = 7 end
  clock.hour = 3 T.wait(2200) fresh()
  T.emit("slept", {from = "home", hours = 8, good = 1, place = "bed"}) T.mark() T.wait(4500) T.ok("you have just woken: it waits for the report", not T.told("Good morning") and #T.need("ideas").list == 0, T.notices())
  T.emit("day_ask", {from = "home", ideas = true}) T.wait(1500) local lines = {} for _, v in ipairs(T.all and T.all("day_line") or {select(2, T.sent("day_line"))}) do lines[v.from] = v.text end
  T.ok("the report gets the ideas", (lines.Ideas or "") ~= "" and #T.need("ideas").list > 0, vh.json.encode(lines)) T.wait(4200) T.ok("and no second note", not T.told("Good morning"), T.notices())
  T.mark() T.emit("day_ask", {from = "home", ideas = true}) T.wait(1500) T.ok("once a day", T.sent("day_line") == 0, T.sent("day_line"))
  fresh() T.set("hold", vh.ticks() + 1500) T.mark() T.till(9000, function() return T.told("Good morning") end) T.ok("no report came: its own note", T.told("Good morning"), T.notices())
  fresh() home = false T.emit("slept", {hours = 8, good = 1, place = "bed"}) T.wait(60) T.ok("without Home and sleep it does not wait", T.get("hold") == 0) T.mark() T.till(9000, function() return T.told("Good morning") end) T.ok("as before", T.told("Good morning"), T.notices())
  T.emit("job_change", {who = "jason", id = "guard", what = "raise"}) T.emit("job_change", {who = "jason", id = "guard", what = "warned"}) T.wait(60)
  T.ok("a raise stands in the diary", table.concat(diary.words(diary.today()), "|"):find("Got a raise", 1, true) ~= nil, table.concat(diary.words(diary.today()), "|"))
end)

T.case("a date is made, kept in the store, reminded six real minutes before, and leads there", function()
  stage()
  T.toggle("Remind me of dates", true)
  T.emit("date_add", {from = "court", id = "case1", title = "Court: speeding", day = today(), hour = 14, at = {x = 900.0, y = 200.0, z = 10.0}})
  T.wait(100)
  T.ok("it stands in the calendar", #dates.all() == 1 and T.says("Next date") == "Court: speeding, today, 14:00", T.says("Next date"))
  local kept = vh.store.get("planner.dates", {})
  T.ok("and in the store, so it outlives a restart", #kept == 1 and kept[1].key == "court|case1" and kept[1].minute == today() * 1440 + 840, vh.json.encode(kept))
  local left = dates.left(kept[1].minute)
  T.ok("four game hours are 15 to 35 real minutes", left > 15 and left < 35, string.format("%.1f min", left))
  T.value("real minutes for four game hours by day", left)
  T.wait(2100)
  T.ok("too early for a word", T.sent("date_due") == nil or T.sent("date_due") == 0, T.notices())
  clock.hour, clock.min = 13, 0                   -- an hour: about 5.6 real minutes
  T.till(5000, function() return T.panel() ~= nil end)
  local times, due = T.sent("date_due")
  T.ok("date_due with everything in it", times == 1 and due.from == "court" and due.id == "case1" and due.minutes >= 4 and due.minutes <= 7, vh.json.encode(due))
  T.ok("a question with the way there", T.told("Court: speeding at 14:00"), T.notices())
  T.shot("reminder")
  T.answer("yes") T.wait(700)
  local n1, way = T.sent("guide_to")
  T.ok("it leads there", n1 == 1 and way.x == 900 and T.says("The way to") == "Court: speeding", vh.json.encode(way))
  T.wait(4200)
  T.ok("told once, not again and again", (T.sent("date_due")) == 1)
  place = {x = 890.0, y = 200.0, z = 10.0} T.wait(2600)
  T.ok("you are there: the arrow goes", T.says("The way to") == "-" and (T.sent("guide_off")) >= 1, T.says("The way to"))
  clock.hour, clock.min = 15, 1 T.wait(2200)
  T.ok("over, and kept", #dates.all() == 0 and table.concat(diary.words(diary.today()), "|"):find("Kept a date: Court: speeding", 1, true) ~= nil, table.concat(diary.words(diary.today()), "|"))
end)

T.case("a missed date, a moved one, one called off", function()
  stage()
  T.emit("date_add", {from = "taxi", id = "anna", title = "Drive Anna", day = today(), hour = 11, at = {x = 5000.0, y = 0.0, z = 0.0}}) T.wait(100)
  T.emit("date_add", {from = "taxi", id = "anna", title = "Drive Anna", day = today(), hour = 12, at = {x = 5000.0, y = 0.0, z = 0.0}}) T.wait(100)
  T.ok("the same date again moves it", #dates.all() == 1 and T.says("Next date"):find("12:00", 1, true) ~= nil, T.says("Next date"))
  T.emit("date_add", {from = "taxi", id = "bad", title = "No hour", day = today()}) T.wait(100)
  T.ok("one without an hour is left out", #dates.all() == 1)
  T.emit("date_add", {from = "home", id = "rent", title = "Rent", day = today() + 2, hour = 12}) T.wait(100)
  T.ok("sorted by time", #dates.all() == 2 and dates.all()[2].title == "Rent" and dates.when(dates.all()[2]) == "in 2 days, 12:00", dates.when(dates.all()[2]))
  T.emit("date_drop", {from = "home", id = "rent"}) T.wait(100)
  T.ok("called off", #dates.all() == 1)
  T.purse(700, 100)
  clock.hour, clock.min = 13, 5 T.wait(2200)
  T.ok("missed, and it costs nothing", #dates.all() == 0 and table.concat(diary.words(diary.today()), "|"):find("Missed a date: Drive Anna", 1, true) ~= nil and vh.cash() == 700, table.concat(diary.words(diary.today()), "|"))
  T.mark()
  T.emit("player_spawned", {}) T.wait(200)
  T.ok("after a load it asks all mods for their dates", (T.sent("date_ask")) == 1)
end)

T.case("a date of a part that is switched off rests, and the diary says nothing that did not happen", function()
  stage() T.toggle("Remind me of dates", true)
  local on, all = {court = true}, T.need("list", "=dates") T.fakeVh("better", {running = function(p) return on[p] == true end})
  local function said() return table.concat(diary.words(diary.today()), "|") end
  T.emit("date_add", {from = "court", id = "h", title = "Hearing", day = today(), hour = 14, at = {x = 900.0, y = 200.0, z = 10.0}}) T.wait(100)
  T.ok("of a part that runs: it stands there", #dates.all() == 1 and T.says("Next date") == "Hearing, today, 14:00", T.says("Next date"))
  on.court = false T.wait(2200)
  T.ok("switched off: it rests, and is kept", #dates.all() == 0 and #all == 1 and T.says("Next date") == "none", T.says("Next date"))
  clock.hour = 13 T.mark() T.wait(2600) T.ok("nobody is reminded of it", (T.sent("date_due") or 0) == 0 and T.panel() == nil, T.notices())
  on.court = true T.till(5000, function() return T.panel() ~= nil end) T.ok("on again in time: there as before, with its reminder", #dates.all() == 1 and T.sent("date_due") == 1, T.notices()) T.answer("no")
  on.court = false clock.hour, clock.min = 15, 1 T.wait(2200)
  T.ok("its hour passes while the part is off: gone, without a line in the diary", #all == 0 and not said():find("Hearing", 1, true), said())
  T.emit("date_add", {from = "taxi", id = "anna", title = "Drive Anna", day = today(), hour = 16.4, at = {x = 5000.0, y = 0.0, z = 0.0}}) T.wait(100) T.emit("date_drop", {from = "taxi", id = "anna"}) T.wait(100)
  T.ok("called off near its hour, and you never were there: nobody says you kept it", #all == 0 and not said():find("Kept a date: Drive Anna", 1, true), said())
  T.emit("date_add", {from = "taxi", id = "bo", title = "Call Bo", day = today(), hour = 16.4}) T.wait(100) T.emit("date_drop", {from = "taxi", id = "bo"}) T.wait(100)
  T.ok("one without a place counts as kept, as before", said():find("Kept a date: Call Bo", 1, true) ~= nil, said())
  T.emit("date_add", {from = "taxi", id = "cy", title = "Meet Cy", day = today(), hour = 16.4, at = {x = 5000.0, y = 0.0, z = 0.0}}) T.wait(100) T.fakeVh("mission", function() return true end) clock.hour, clock.min = 17, 30 T.wait(2200)
  T.ok("the story called you away at that hour: not missed", #all == 0 and not said():find("Missed a date: Meet Cy", 1, true), said())
  T.fakeVh("mission", function() return false end) clock.hour, clock.min = 10, 0 T.wait(2200)
  T.emit("date_add", {from = "taxi", id = "di", title = "Meet Di", day = today(), hour = 14}) T.wait(100) clock.hour = 13 T.mark() T.till(5000, function() return (T.sent("date_due") or 0) > 0 end)
  clock.hour = 11 T.wait(2200) clock.hour = 13 T.mark() T.till(5000, function() return (T.sent("date_due") or 0) > 0 end)
  T.ok("the clock went three hours back behind the reminder: it comes again", T.sent("date_due") == 1, tostring(T.sent("date_due")))
end)

T.case("three ideas in the morning, taken or left", function()
  stage()
  T.toggle("Good morning with ideas", true)
  T.set("ideas", {list = {}}) T.set("askedAt", nil) T.set("offers", {})
  clock.hour = 5
  T.wait(2200)
  T.ok("not in the night", #T.need("ideas").list == 0 and (T.sent("job_ask")) == nil or (T.sent("job_ask")) == 0)
  clock.hour = 8
  T.till(5000, function() return (T.sent("job_ask") or 0) > 0 end)
  T.emit("job_offer", {from = "courier", id = "late", title = "Late parcel", pay = 180, ok = true, at = {x = 1.0, y = 2.0, z = 3.0}})
  T.emit("job_offer", {from = "taxi", id = "no", title = "Not for you", pay = 900, ok = false, why = "no licence"})
  T.emit("known", {list = {{id = "a", name = "Rosa", place = "the bakery", mood = 4}}})
  T.emit("place_found", {["for"] = "planner", list = {{name = "The old pier", kind = "sight", x = 500.0, y = 600.0, ground = 2.0}}})
  T.emit("headlines", {list = {}})
  T.till(8000, function() return #T.need("ideas").list >= 3 end)
  local list = T.need("ideas").list
  T.ok("a job, a person, a surprise", #list >= 3 and list[1].kind == "job" and list[1].text == "Late parcel" and list[2].text == "Look in on Rosa" and list[3].kind == "surprise", vh.json.encode(list))
  T.ok("one note says good morning", T.told("Good morning") and T.told("Late parcel"), T.notices())
  T.shot("ideas")
  T.mark()
  T.wait(4200)
  T.ok("once a day", not T.told("Good morning"))
  T.press("What could I do today?") T.wait(100)
  T.ok("the question names them", T.told("What do you feel like") and T.panel() ~= nil, T.notices())
  T.answer(nil, "closed") T.wait(100)
  T.ok("left: nothing happens", (T.sent("job_take") or 0) == 0 and (T.sent("guide_to") or 0) == 0)
  T.press("What could I do today?") T.answer("1") T.wait(100)
  local times, job = T.sent("job_take")
  T.ok("the job is taken from its mod", times == 1 and job.from == "courier" and job.id == "late", vh.json.encode(job))
  T.press("What could I do today?") T.answer("3") T.wait(100)
  T.ok("the surprise leads there", (T.sent("guide_to")) == 1 and dates.leading() == "Go and see: The old pier", tostring(dates.leading()))
  T.press("Stop leading me")
  T.ok("and stops when you want", dates.leading() == nil)
end)

T.case("the ways: steps one after the other, titles, never money", function()
  stage()
  local counts, reached = vh.store.get("planner.counts", {}), vh.store.get("planner.reached", {})
  T.ok("six ways with five steps", #goals.WAYS == 6 and #goals.WAYS[1] == 5 and #goals.WAYS[6] == 5)
  local before = goals.total()
  T.purse(1000, 1000)
  for i = 1, 5 do T.emit("job_over", {from = i < 4 and "job" .. i or "job1", id = "x", title = "Job " .. i, pay = 100, good = true, stars = i, minutes = 3}) end
  T.wait(200)
  T.till(14000, function() return goals.steps(goals.WAYS[2]) >= 4 end)
  T.ok("work: a job, five jobs, three trades, five stars", goals.steps(goals.WAYS[2]) == 4, goals.steps(goals.WAYS[2]))
  T.ok("the third step brings a title", goals.title() == "Steady hand" and T.told("You are now called: Steady hand"), T.notices())
  T.ok("not a dollar", vh.cash() == 1000, vh.cash())
  local t, part = goals.next(goals.WAYS[2])
  T.ok("the last one: 25 jobs, five of them done", t == "Finish 25 jobs" and math.abs(part - 0.2) < 0.01, tostring(t) .. " " .. part)
  T.emit("deed", {what = "rescue", points = 5}) T.wait(2300)
  T.ok("street: a good turn", goals.steps(goals.WAYS[4]) >= 1)
  T.emit("job_over", {from = "x", title = "Lost", good = false, stars = 0}) T.wait(100)
  T.ok("one that went wrong does not count", select(2, goals.next(goals.WAYS[2])) == part)
  T.ok("steps are kept", vh.store.get("planner.reached", {}).work == 4 and goals.total() > before)
  T.value("steps in all", goals.total())
end)

T.case("driving counts at the wheel, a jump does not", function()
  stage()
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return vh.native("PLAYER::PLAYER_PED_ID") end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return vh.native("PLAYER::PLAYER_PED_ID") end)
  T.wait(2100)
  local was = diary.today().drove
  for _ = 1, 4 do place = {x = place.x + 50, y = place.y, z = place.z} T.wait(2000) end
  local drove = diary.today().drove - was
  T.ok("200 m driven", drove >= 145 and drove <= 205, drove)
  place = {x = place.x + 3000, y = place.y, z = place.z} T.wait(2100)
  T.ok("3 km in a moment are no drive", diary.today().drove - was <= 205, diary.today().drove - was)
end)

T.case("the diary: every event finds its line, days turn, the last 30 stay", function()
  stage()
  T.toggle("Keep a diary", true)
  T.fakeVh("units", function() return "metric" end)
  T.emit("income", {from = "taxi", what = "fare", sum = 120, kind = "wage"})
  T.emit("income", {from = "homes", what = "rent", sum = 80, kind = "rent"})
  T.emit("job_over", {from = "taxi", id = "1", title = "Taxi", good = true, stars = 4})
  T.emit("job_over", {from = "taxi", id = "2", title = "Taxi", good = true, stars = 4})
  T.emit("deed", {what = "rescue", points = 4, area = "South Beach"})
  T.emit("deed", {what = "rescue", points = 4, area = "South Beach"})
  T.emit("deed", {what = "nobodyknowsthis", points = -3})
  T.emit("verdict", {id = 1, what = "speeding", result = "fine", sum = 250})
  T.emit("news", {text = "A storm is coming", kind = "weather", big = true})
  T.emit("news", {text = "Small talk", kind = "city", big = false})
  T.wait(200)
  local said = table.concat(diary.words(diary.today()), "|")
  for _, w in ipairs({"Earned $200", "Worked: 2 jobs, Taxi", "Helped somebody who needed it - South Beach (2 times)", "Did something people will remember", "In court: a fine, $250", "The city says: A storm is coming"}) do
    T.ok("says: " .. w, said:find(w, 1, true) ~= nil, said)
  end
  T.ok("small talk stays out", not said:find("Small talk", 1, true))
  T.shot("diary")
  clock.day = 6 T.wait(2200)
  T.ok("a new day, the old one is kept", diary.count() == 1 and #diary.list() == 2 and diary.words(diary.today())[1] ~= nil, diary.count())
  T.ok("both in the store", #vh.store.get("planner.days", {}) == 1 and vh.store.get("planner.day", {}).day == today())
  for d = 7, 28 do clock.day = d; T.emit("income", {sum = 10, kind = "wage"}) T.wait(100) T.need("diary").turn(today()) end
  T.fake("CLOCK::GET_CLOCK_MONTH", 1)
  for d = 1, 14 do clock.day = d; diary.turn(today()) T.emit("income", {sum = 10, kind = "wage"}) T.wait(100) end
  clock.day = 15 diary.turn(today())
  T.ok("30 days at most", diary.count() == 30, diary.count())
  T.mark()
  T.press("Save as a text file")
  T.ok("the file is written", T.told("31 days written to planner-diary.txt"), T.notices())
  T.press("Forget the diary")
  T.ok("forgotten", diary.count() == 0)
end)

T.case("the account book: what a day brought, and a goal with money", function()
  stage()
  local cash = T.need("cash")
  cash.leave() T.later(cash.leave)
  -- The book goes by the clock of the game, not by the one of this test: on 2026-12-25 the test looked for its bookings on another day.
  clock.day, clock.hour = 6, 0
  vh.ledger_note("tied", 1, "the day of the book") local note = vh.ledger{pot = "tied", max = 1}[1] vh.ledger_note("tied", -1, "the day of the book")
  if note and note.day then clock.day = clock.day + note.day - today() end
  local real = clock.day diary.turn(today())
  T.purse(5000, 5000)
  local function books(id, sum, why)              -- as another part would
    local run = {part = {id = id}}
    local function go() return run and (sum > 0 and vh.cash_add or vh.cash_take)(math.abs(sum), why) end
    T.ok(id .. " books " .. sum, go())
  end
  local before = cash.day(today()) or {came = 0, went = 0}
  T.ok("no goal at first", cash.goal() == nil and T.says("Your goal") == "none", T.says("Your goal"))
  T.press("Set this goal") T.ok("set: $5,000 in seven days", cash.goal().sum == 5000 and T.says("Your goal"):find("Earn $5,000: $", 1, true) == 1 and T.says("Your goal"):find("7 days left", 1, true) ~= nil, T.says("Your goal"))
  T.ok("one at a time", cash.set(1000, 3) == "You have a goal already")
  local had = cash.have()
  books("taxi", 900, "A fare") books("taxi", -100, "Petrol") books("needs", -60, "A meal") books("economy", 2000, "Loan")
  T.ok("what is left of it counts, a loan does not", cash.have() - had == 800, cash.have() - had)
  local d = cash.day(today()) T.ok("the day in the book", d.came - before.came == 800 and d.went - before.went == 60, d.came .. ", " .. d.went)
  local said = table.concat(diary.words(diary.today()), "|") T.ok("and in the diary", said:find("Earned $" .. d.came, 1, true) ~= nil and said:find("Spent $" .. d.went, 1, true) ~= nil, said)
  T.emit("income", {from = "taxi", what = "fare", sum = 99999, kind = "wage"}) T.wait(50)
  T.ok("told and never paid: the diary does not believe it", not table.concat(diary.words(diary.today()), "|"):find("99999", 1, true))
  T.emit("web_ask", {}) T.wait(50) local _, site = T.sent("web_site") T.ok("on the phone too", vh.json.encode(site):find("Earn $5,000", 1, true) ~= nil)
  T.mark() books("taxi", 4900, "A very long fare") cash.look()
  T.ok("reached: said once, and in the diary", cash.goal() == nil and T.told("Your goal is reached") and table.concat(diary.words(diary.today()), "|"):find("Goal reached: Earn $5,000", 1, true) ~= nil, T.notices())
  cash.set(100000, 3) clock.day = real + 4 cash.look() T.ok("its time is over: it costs nothing", cash.goal() == nil and table.concat(diary.words(diary.today()), "|"):find("Not earned yet: $100,000", 1, true) ~= nil)
end)

T.case("the diary: who, where, and your own words", function()
  stage()
  T.emit("hospital_state", {id = "1", state = "arrived", who = "person", place = "Ocean View"}) T.emit("custody", {on = true, place = "x"}) T.emit("with", {from = "friends", kind = "friend", n = 1, names = {"Rosa"}}) T.emit("with", {from = "friends", kind = "friend", n = 1, names = {"Rosa"}})
  T.emit("storm_state", {state = "on"}) T.emit("diary_line", {from = "test", text = "Paid the rent for Jason"}) T.emit("deed", {what = "wallet", points = 4}) T.wait(150)
  local function said() return table.concat(diary.words(diary.today()), "|") end
  do local was = said() T.emit("storm_state", {state = "calm", level = 0}) T.emit("storm_state", {state = "warning", level = 2}) T.emit("storm_state", {state = "over", level = 2}) T.wait(100) T.ok("a calm sky, a warning and the end are no line in the diary", said() == was, said()) end
  T.ok("somebody else in hospital is not you", not said():find("hospital", 1, true), said()) T.emit("hospital_state", {id = "2", state = "arrived", who = "player", place = "Ocean View"}) T.wait(100)
  for _, w in ipairs({"Came into hospital: Ocean View", "Behind bars", "Met Rosa", "A storm came", "Paid the rent for Jason", "wallet back"}) do T.ok("says: " .. w, said():find(w, 1, true) ~= nil, said()) end
  T.ok("Rosa once", select(2, said():gsub("Met Rosa", "")) == 1, said())
  T.mark() T.ok("how the day was", diary.feel("good") == true and said():find("a good day", 1, true) ~= nil, said()) T.wait(60) T.ok("it calms, once a day", T.sent("calm") == 1 and diary.feel("bad") == false, T.sent("calm")) T.wait(60) T.ok("changing your mind costs nothing", T.sent("calm") == 1)
  T.ok("your own words", diary.write("  I saw a heron  ") and said():find("\"I saw a heron\"", 1, true) ~= nil and not diary.write("  "), said())
  diary.lived("jason") diary.lived("lucia") diary.lived("jason") T.ok("whose day it was", diary.head(diary.today()):find("Jason + Lucia", 1, true) ~= nil, diary.head(diary.today()))
  T.wait(5200) local k = vh.store.get("planner.day", {}) T.ok("all of it is kept", k.felt == "bad" and k.own and #k.own == 1 and k.who and #k.who >= 2, vh.json.encode(k):sub(1, 200))
end)

T.case("a date of your own, and the pages on the phone", function()
  stage()
  T.slide("In how many days", 1) T.slide("At what hour", 9)
  T.need("write")("  Meet Tom ") T.wait(100)
  T.ok("written down for tomorrow at nine", #dates.all() == 1 and dates.all()[1].title == "Meet Tom" and dates.when(dates.all()[1]) == "tomorrow, 09:00" and dates.all()[1].at.x == 100, vh.json.encode(dates.all()))
  T.slide("In how many days", 0)
  T.need("write")("Too late") T.wait(100)
  T.ok("an hour that is over is refused", #dates.all() == 1 and T.told("over already"), T.notices())
  T.emit("web_ask", {}) T.wait(100)
  local times, w = T.sent("web_site")
  T.ok("a page of the Browser", times == 1 and w.name == "Planner" and #w.items >= 5, vh.json.encode(w))
  for _, v in ipairs({"dates", "ways", "diary", "today"}) do
    T.mark()
    T.emit("web_do", {from = "planner", id = "planner", act = v}) T.wait(100)
    local n2, s = T.sent("web_site")
    T.ok("phone page " .. v, n2 == 1 and #s.items >= 1 and #s.items <= 80 and #vh.json.encode(s) < 32000, n2 and #vh.json.encode(s))
  end
  T.mark()
  T.emit("day_ask", {peek = true}) T.wait(100)
  local n3, l = T.sent("day_line")
  T.ok("a line for My day", n3 == 1 and l.text == "Meet Tom, tomorrow, 09:00", vh.json.encode(l))
end)

T.case("the pace of the clock is learned, not guessed", function()
  stage()
  local night, day = dates.left((today() + 1) * 1440 + 120, (today() + 1) * 1440 + 60), dates.left(today() * 1440 + 13 * 60, today() * 1440 + 12 * 60)
  T.ok("a night hour is shorter than one by day", night >= 0.2 and night <= 6 and day >= 2 and day <= 12, string.format("%.1f and %.1f", night, day))
  local whole = dates.left((today() + 1) * 1440, today() * 1440)
  T.ok("a whole day is one to four real hours", whole > 60 and whole < 240, whole)
  T.value("real minutes for a whole game day", whole)
end)

-- ---------------------------------------------------------------------------------------------------- the long way
-- The day, who is played and the money belong to the test. The player's own way is put aside and comes back.
local way, WAY = T.need("way"), "=way"
local w
local function my() return way.my() end
local function lway(who)
  stage(true)
  w = {day = today() + 100, hour = 10, who = who or "you", call = true, free = true, mission = false, on = {}, spawns = 0, at = {x = 0.0, y = 0.0, z = 5.0}}
  local whose, was, owned = T.need("whose"), way.my(), T.need("own", WAY)
  local before = whose.now()
  T.keep(T.need("c", "=goals")) T.keep(owned) T.keep(T.need("heard", WAY)) T.keep(T.need("R", WAY).list)
  local title = goals.title()
  T.later(function()
    way.my().state = "over" T.need("dismiss", WAY)("now")
    T.set("my", was, WAY) vh.store.set("way", was) T.set("who", before, "=whose") T.set("title", title, "=goals") vh.store.set("title", title) T.need("fillLong")()
  end)
  for _, t in ipairs({owned, T.need("heard", WAY), T.need("c", "=goals")}) do for k in pairs(t) do t[k] = nil end end
  T.fakeVh("model_name", function() return w.who == "you" and "a_m_y_somebody" or "player_" .. w.who, "ped" end)
  T.fakeVh("mission", function() return w.mission end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y - 20, z = v.z}, 0 end)
  T.fake(COORDS, function(e) local s = w.people and w.people[tostring(e)] return s or w.at end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", true)
  local fs = {day = function() return w.day end, hour = function() return w.hour end, minute = function() return w.day * 1440 + w.hour * 60 end, mayCall = function() return w.call and w.free end, free = function() return w.free and not w.mission end, room = function() return 3 end}
  local olds = {} for k, f in pairs(fs) do olds[k], S[k] = S[k], f end
  T.later(function() for k, f in pairs(olds) do S[k] = f end end)
  w.people = {}
  local spawn = vh.spawn_ped
  T.fakeVh("spawn_ped", function(m, at, h) local e = spawn(m, at, h) if e then w.spawns = w.spawns + 1 w.people[tostring(e)] = {x = at.x, y = at.y, z = at.z} end return e end)
  T.set("runs", function(p) return w.on[p] == true end, WAY)
  T.set("who", w.who, "=whose")
  T.set("my", {state = "off", run = 0, own = owned}, WAY)
  T.purse(1000, 200000)
  T.mark()
end
local function look(times) for _ = 1, times or 1 do way.look() end end
local function mailed() look(6) end                -- everything that is written goes out
local function to(ch) T.need("enter", WAY)(ch) mailed() T.mark() end
local function jobs(k, from) for _ = 1, k do T.emit("job_over", {from = from or "taxi", good = true}) end T.wait(20) end
local function good(k) for _ = 1, k do T.emit("deed", {what = "rescue", points = 3}) end T.wait(20) end
local function earn(sum, kind) T.emit("income", {from = "taxi", what = "x", sum = sum, kind = kind or "wage"}) T.wait(20) end
local function played(who) w.who = who T.need("whose").check() end
local function tomorrow() w.day, w.hour = w.day + 1, 8 look() end
local function listen() while T.panel() and T.panel().options[1].id == "on" do T.answer("on") end end
local function took(key) return my().picks[key] and my().picks[key].id end
local function sentLetter(what) local k, v = T.sent("letter") return k > 0 and tostring(v.id):find(what, 1, true) ~= nil and v or nil end

T.case("the long way: off until it is begun, and the first letter", function()
  lway() look(3) jobs(3) T.ok("nothing at all before", my().state == "off" and T.sent("letter") == 0 and T.notices() == "", T.notices())
  T.need("fillLong")() T.press("Begin the long way") T.ok("begun", my().state == "on" and my().ch == 1 and my().phase == "open", my().state)
  w.call = false look(2) T.wait(20) T.ok("somebody else has just called: it waits", T.sent("letter") == 0)
  w.call = true w.mission = true look(2) T.wait(20) T.ok("in a mission, too", T.sent("letter") == 0) w.mission = false
  look() T.wait(20) local v = sentLetter("c1open") T.ok("a letter from Consuelo", v ~= nil and v.sender == "Consuelo Quintero" and v.text:find("only for a week", 1, true) ~= nil and v.answers == nil, vh.json.encode(v))
  T.ok("said as something uninvited", T.sent("uninvited") == 1, T.sent("uninvited"))
  T.wait(1000) T.ok("no post office: as mail", T.sent("mail") == 1, T.sent("mail"))
  T.ok("what was there from before counts", way.at(way.story.CHAPTERS[1].ways[3]) == 3, way.at(way.story.CHAPTERS[1].ways[3]))
  T.set("my", {state = "off", run = 0}, WAY) T.emit("homes", {value = 1, count = 1, kinds = {villa = 1}}) T.wait(20) way.begin() look() T.ok("a home from before: the letter comes first all the same", my().phase == "open") look() T.ok("then it counts", my().phase == "ask" and my().done["1"].way == "home")
  T.set("my", {state = "off", run = 0}, WAY) way.begin() T.need("fillLong")() T.ok("the page has it", T.row("Rest") ~= nil and T.says("Where it stands") == "chapter 1 of 8", T.says("Where it stands")) T.shot("long-way")
end)

-- every chapter, every way it can be fulfilled: {chapter, way, what the player does}
local function own(e, v) return function() T.emit(e, v) T.wait(20) end end
local WAYS = {
  {1, "home", own("homes", {value = 1500, count = 1, kinds = {room = 1}})}, {1, "nights", function() for _ = 1, 3 do T.emit("slept", {hours = 8, good = true}) end T.wait(20) end}, {1, "jobs", function() jobs(4) end},
  {2, "jobs", function() jobs(8) end}, {2, "steady", own("job", {who = "you", has = true, id = "x"})}, {2, "earned", function() earn(3000) end},
  {3, "shop", own("business_state", {list = {}, count = 1, worth = 2500})}, {3, "taxi", own("taxi_firm", {open = true, drivers = 1})}, {3, "rank", own("work", {ranks = {taxi = 3}})}, {3, "sales", function() for _ = 1, 3 do earn(40, "sale") end end},
  {4, "house", own("homes", {value = 9000, count = 1, kinds = {house = 1}})}, {4, "areas", function() for _, a in ipairs({"A", "B"}) do T.emit("area_name", {area = a, value = 60, known = true}) end T.wait(20) end}, {4, "people", own("known", {list = {{}, {}, {}}})},
  {5, "pay", function() way.settle() end}, {5, "jobs", function() jobs(6) end}, {5, "earned", function() earn(4000) end}, {5, "good", function() good(5) end},
  {6, "both", function() played("jason") jobs(1) played("lucia") good(1) end}, {6, "along", own("with", {from = "partner", kind = "partner", n = 1})}, {6, "good", function() good(3) end}, {6, "talks", function() for i = 1, 5 do T.emit("talked", {who = "test" .. i}) end T.wait(20) end},
  {7, "boat", own("craft", {from = "my-boat", kind = "boat", list = {{name = "Squalo", who = "jason"}}})}, {7, "plane", own("craft", {from = "my-plane", kind = "plane", list = {{name = "Duster", who = "jason"}}})}, {7, "land", own("homes", {value = 9000, count = 1, kinds = {dock = 1, flat = 1}})},
  {7, "firm", own("business_state", {list = {}, count = 3, worth = 45000})}, {7, "saved", function() T.purse(1000, 80000) end},
}
T.case("the long way: every chapter by every one of its ways", function()
  local seen = {}
  for _, c in ipairs(WAYS) do
    lway(c[2] == "both" and "jason" or nil) T.purse(1000, 20000) way.begin() T.set("spoken", {}, WAY) to(c[1])
    local before = my().phase
    c[3]() look()
    local d = my().done[tostring(c[1])]
    T.ok(c[1] .. " by " .. c[2], before == "open" and my().phase == "ask" and d ~= nil and d.way == c[2], my().phase .. ", " .. tostring(d and d.way)) seen[c[1] .. c[2]] = true
  end
  for i, ch in ipairs(way.story.CHAPTERS) do T.ok("chapter " .. i .. " has two ways at least", i == 8 or #ch.ways >= 2) for _, x in ipairs(ch.ways) do if not seen[i .. x.id] then T.fail("nobody has tried it", i .. x.id) end end end
end)

T.case("the long way: nothing is on", function()
  lway() T.purse(500, 900) way.begin() to(1)
  T.ok("no way is open, and it says what to switch on", way.mayPass() and select(2, way.wayText(way.story.CHAPTERS[1].ways[1])) == "Home and sleep")
  T.need("fillLong")() T.ok("the page, too", T.says("Own a home, however small") == "switched off", T.says("Own a home, however small"))
  w.on.home = true T.ok("one part is on: no leaving out", not way.mayPass()) w.day = w.day + 7 T.ok("after a week you may", way.mayPass()) w.on.home = nil
  for i = 1, 7 do
    T.ok("chapter " .. i .. " may be left out", way.mayPass()) T.need("fillLong")() T.press("Leave this chapter out") T.ok("the question comes all the same", my().phase == "ask", my().phase)
    local all = way.options() local last = all[#all] T.ok("an answer for nothing", last.why == nil and way.answer(last.id), last.id) tomorrow()
  end
  T.ok("the last evening", way.ending() == "evening" and my().passed == 7, my().passed)
  T.need("fillLong")() T.press("Let them write instead") T.ok("it ends", my().state == "after" and T.told("The long way is done"), my().state)
  T.ok("no title for what was left out", #way.titles() == 1, table.concat(way.titles(), ", "))
  T.emit("web_ask", {}) T.wait(20) T.ok("no more than the money of the test", vh.cash() == 500 and vh.bank() == 900, vh.cash() .. ", " .. vh.bank())
end)

T.case("the long way: the boy in room nine, and what became of him", function()
  local function ask3(first) lway() T.purse(1000, 20000) way.begin() to(1) jobs(4) look(2) T.wait(20) T.ok("asked: " .. first, way.answer(first)) to(3) jobs(1) earn(1, "sale") earn(1, "sale") earn(1, "sale") look() end
  ask3("pay") T.ok("his rent is paid", vh.cash() == 700, vh.cash()) T.ok("he says thank you, and three answers", way.askText():find("You helped me", 1, true) ~= nil and #way.options() == 3, way.askText())
  way.answer("keys") T.ok("he has the keys", way.story.toby(my()) and my().things.ledger and way.titles()[1] == "Own boss", tostring(way.titles()[1]))
  to(5) T.ok("and later there is money missing", my().trouble == "till" and my().bill == 1200 and way.whoAsks() == "toby", my().trouble) jobs(6) look() T.ok("kept or not", way.options()[1].id == "stay" and #way.options() == 2)
  way.answer("go") local names = {} for _, g in ipairs(way.guests()) do names[#names + 1] = g[1] end T.ok("sent away: he is not at the table", not table.concat(names, " "):find("toby"), table.concat(names, " "))
  lway() T.purse(1000, 20000) way.begin() to(1) jobs(4) look() T.need("fillLong")() T.press("Pay his two weeks") T.ok("on the page a sum is asked about first", vh.cash() == 1000 and T.panel() ~= nil) T.answer("yes") T.ok("then it is paid", vh.cash() == 700 and took("rent") == "pay", vh.cash())
  ask3("word") way.answer("watch") to(5) T.ok("counted by Renée: nothing is missing, so it is Vane", my().trouble == "street" and my().bill == 2000 and way.whoAsks() == "vane", my().trouble) jobs(6) look() way.answer("report") T.ok("at the table", way.guests()[2][1] == "toby")
  ask3("leave") T.ok("he works for Vane, and two answers", way.askText():find("jacket", 1, true) ~= nil and #way.options() == 2, way.askText()) way.answer("jacket")
  to(5) T.ok("he comes to collect", T.need("join", WAY)(T.need("pieces", WAY)(way.story.CHAPTERS[5].open)):find("I am sending Toby", 1, true) ~= nil)
  ask3("leave") way.answer("come") T.ok("or he comes over", way.story.toby(my()))
end)

T.case("the long way: the money of Curtis Vane", function()
  lway() T.purse(1000, 20000) way.begin() to(2) jobs(8) look() way.answer("take")
  T.ok("5,000 in, 6,000 owed", vh.cash() == 6000 and way.payable() == 6000, vh.cash()) T.wait(20) local c, v = T.sent("untaxed") T.ok("and no tax on it", c == 1 and v.amount == 5000)
  to(3) T.ok("Renée warns", T.need("Y", WAY).BETWEEN.loan ~= nil) to(5) T.ok("it has grown", way.payable() == 9000 and my().trouble == "loan", way.payable())
  T.purse(100, 200) T.ok("without money: no", not way.settle() and way.payable() == 9000 and T.told("Not enough money"), T.notices())
  T.purse(100, 20000) T.ok("paid", way.settle() and vh.bank() == 11000 and my().debt == nil, vh.bank()) look() T.ok("that fulfils it, and he can only be shaken by the hand or reported", my().phase == "ask" and way.options()[1].id == "even" and #way.options() == 2)
  way.answer("even") T.ok("still standing", way.titles()[1] == "Still standing")
  lway() way.begin() to(2) jobs(8) look() way.answer("take") T.ok("paid back early: 6,000", way.settle() and vh.bank() + vh.cash() == 200000, vh.bank()) to(5) T.ok("then it is only the street", my().trouble == "street" and T.need("join", WAY)(T.need("pieces", WAY)(way.story.CHAPTERS[5].open)):find("You said no so nicely", 1, true) == nil)
  for _, how in ipairs({"pay", "report", "favour"}) do
    lway() way.begin() to(2) jobs(8) look() way.answer("take") to(5) good(5) look() T.ok("three ends of a debt", #way.options() == 3) way.answer(how)
    T.ok(how .. ": the debt is gone", my().debt == nil and way.payable() == nil and vh.bank() == (how == "pay" and 191000 or 200000), vh.bank())
    to(7) local said = way.askText() T.ok(how .. " comes back when the motel is sold", said:find(how == "favour" and "who carried it" or how == "report" and "has a lawyer now" or "He says he likes the doors", 1, true) ~= nil, said)
  end
  lway() way.begin() my().lent = true to(2) jobs(8) look() T.ok("he does not lend twice", way.options()[1].why == "He does not lend twice" and not way.answer("take") and way.answer("no"))
end)

T.case("the long way: a save that has the thing and not the payment", function()
  lway() T.purse(1000, 20000) way.begin() to(2) jobs(8) look() way.answer("take") T.purse(100, 20000) T.later(function() local l = T.get("list", "=vouch") for i = #(l or {}), 1, -1 do table.remove(l, i) end end)
  local took_, given = 0, 0 T.fakeVh("bank_take", function() took_ = took_ + 1 return true, "asked" end) T.fakeVh("bank_add", function() given = given + 1 return true, "asked" end) T.fakeVh("ledger", function() return {}, {waits = 0} end)
  T.ok("the money is on its way", way.settle() and took_ == 1, T.notices()) T.wait(6000) T.ok("it never came: asked for again", took_ >= 2, took_)
  local l = T.get("list", "=vouch") for i = #(l or {}), 1, -1 do table.remove(l, i) end
  T.purse(18000, 0) T.ok("what does not fit into the wallet goes into the account as one", T.need("give", WAY)(4000, "x") and given == 1 and vh.cash() == 18000, vh.cash()) T.wait(6000) T.ok("and is asked for again, too", given >= 2, given)
end)
T.case("the long way: Dale's yard, the wish, the motel", function()
  local function yard(id, deeds) lway() way.begin() to(4) good(deeds or 0) T.emit("known", {list = {{}, {}, {}}}) T.wait(20) look() way.answer(id) end
  yard("lend") T.ok("4,000 are gone", vh.bank() == 196000, vh.bank()) to(7) T.ok("and come back, with a compass", vh.cash() == 5000 and my().things.compass == true, vh.cash()) to(7) T.ok("once", vh.cash() == 5000, vh.cash())
  yard("speak") T.ok("nobody knows your name: half of it", my().picks.yard.weak == true and T.told("small shed"), T.notices()) yard("speak", 3) T.ok("three good turns: they listen", my().picks.yard.weak == nil and T.told("they call me sir"), T.notices())
  yard("let") my().picks.wish = {id = "water"} T.ok("lost: he says it in his next letter", T.need("join", WAY)(T.need("pieces", WAY)(way.story.CHAPTERS[7].open)):find("The yard is gone", 1, true) ~= nil)
  for wish, who in pairs({water = "dale", sky = "renee", ground = "consuelo"}) do lway() way.begin() to(6) good(3) look() T.ok(wish, way.answer(wish) and T.need("whoOpens", WAY) ~= nil) my().ch = 7 T.ok(who .. " writes about it", T.need("whoOpens", WAY)() == who, T.need("whoOpens", WAY)()) end
  local function motel(id, warm) lway() way.begin() for i = 1, warm do my().picks["x" .. i] = {id = "x", warm = true, who = "you"} end to(7) look() way.answer(id) end
  motel("buy", 0) T.ok("25,000, and a key", vh.bank() == 175000 and my().things.key == true, vh.bank()) motel("together", 3) T.ok("whom you helped comes", my().picks.motel.weak == nil and T.told("They all came"), T.notices())
  motel("together", 1) T.ok("else only some", my().picks.motel.weak == true and T.told("Some came"), T.notices()) motel("let", 0) T.ok("gone: no key, and she tells of her sister", my().things.key == nil and way.guests()[1][2]:find("my sister", 1, true) ~= nil)
end)

T.case("the long way: by letter, by phone, on the page, face to face", function()
  lway() way.begin() to(1) jobs(4) look(2) T.wait(20) local v = sentLetter("c1ask") T.ok("the letter has the answers", v ~= nil and #v.answers == 3, vh.json.encode(v))
  T.emit("letter_answer", {from = "planner", id = v.id, answer = "word"}) T.wait(20) T.ok("answered by letter", took("rent") == "word" and my().phase == "rest", took("rent"))
  T.emit("letter_answer", {from = "planner", id = v.id, answer = "pay"}) T.wait(20) T.ok("once", took("rent") == "word")
  look() T.ok("not on the same day", my().ch == 1) w.day, w.hour = w.day + 1, 5 look() T.ok("nor at five in the morning", my().ch == 1) w.hour = 7 look() T.ok("at seven it goes on", my().ch == 2 and my().phase == "open", my().ch)
  jobs(8) look(2) T.mark() T.emit("contacts_ask", {}) T.wait(20) local _, c = T.sent("contacts") T.ok("Vane is in Contacts", c.list[1].name == "Curtis Vane" and #c.list[1].acts >= 2, vh.json.encode(c)) T.emit("contact_call", {from = "planner", id = c.list[1].id, act = "o:no"}) T.wait(20) T.ok("answered by phone", took("loan") == "no")
  to(3) T.emit("taxi_firm", {open = true}) T.wait(20) look() T.need("fillLong")() T.press("Not now, Toby") T.ok("answered on the page", took("toby") == "no")
  to(4) T.emit("known", {list = {{}, {}, {}}}) T.wait(20) T.mark() look() local k, f = T.sent("place_find") T.ok("a place is looked for", k == 1 and f["for"] == "planner:way" and f.kinds[1] == "boat", vh.json.encode(f))
  T.emit("place_found", {["for"] = "planner:way", list = {{name = "The slip", x = 50.0, y = 0.0, ground = 5.0}}}) T.wait(20) look() local q = way.stand().q
  T.ok("Dale stands there", q ~= nil and w.spawns == 1 and q.name == "Dale Huckaby", w.spawns) if not q then return end
  T.mark() way.where() T.wait(20) T.ok("the way to him", (select(2, T.sent("guide_to"))).x == 50)
  way.talk(q) listen() T.ok("he asks, and you may ask back", T.panel() ~= nil and vh.json.encode(T.panel().options):find("Why did you sign it?", 1, true) ~= nil, vh.json.encode(T.panel())) T.shot("dale")
  T.answer("more") T.ok("he answers", T.told("The crane broke"), T.notices()) T.answer("later") T.ok("thinking about it costs nothing", my().phase == "ask" and took("yard") == nil)
  way.talk(q) listen() T.answer("lend") T.ok("face to face", took("yard") == "lend", took("yard")) T.ok("he goes", way.stand().q == nil)
  w.free = false to(5) T.ok("not free: nobody comes", way.stand().q == nil)
end)

T.case("the long way: both of the two", function()
  lway("jason") way.begin() to(1) jobs(4) look() T.ok("Jason did it", my().done["1"].who == "jason") way.answer("pay")
  T.mark() played("lucia") T.wait(1700) local k, v = T.sent("life_news") T.ok("Lucia hears of it", k == 1 and v.to == "lucia" and v.text:find("a place to sleep", 1, true) ~= nil, vh.json.encode(v))
  T.wait(1000) look() T.ok("without Two lives: a note of our own", T.told("Found the two of you a place to sleep") and my().tell.lucia == nil, T.notices())
  tomorrow() jobs(8) look() way.answer("no") T.ok("both have decided", my().picks.rent.who == "jason" and my().picks.loan.who == "lucia")
  T.mark() played("jason") T.wait(1700) T.emit("life_news_kept", {["for"] = "planner", to = "jason"}) T.wait(900) look() T.ok("Two lives has it: no second note", not T.told("steady money") and my().tell.jason == nil, T.notices())
  to(6) T.ok("one of them is not enough", (function() jobs(3) look() return my().phase end)() == "open") played("lucia") jobs(1) look() T.ok("both are", my().done["6"] and my().done["6"].way == "both", vh.json.encode(my().done["6"]))
  T.ok("the other one asks what it is for", way.whoAsks() == "jason" and way.askText():find("I have been thinking", 1, true) ~= nil, way.whoAsks()) T.emit("contacts_ask", {}) T.wait(20)
  way.answer("ground") T.ok("counted for each", way.lines()[2] == "Decisions: Jason 1, Lucia 2", way.lines()[2])
  lway("lucia") way.begin() to(6) good(3) look() T.ok("only one is played: Consuelo asks", way.whoAsks() == "consuelo") T.ok("and nobody is said to have decided who is not there", way.answer("sky") and my().picks.wish.who == "lucia")
end)

T.case("the long way: with the real parts beside it", function()
  lway("jason") way.begin() T.part("two-lives") T.part("home") T.wait(300) to(1) jobs(4) look() T.mark()
  w.day = w.day + 1 played("lucia") T.wait(7000) local k, v = T.sent("life_news_kept") T.value("Two lives keeps it", k)
  look() T.ok("Lucia hears of it once, from whoever knows it", select(2, T.notices():gsub("Found the two of you a place to sleep", "")) == 1 and my().tell.lucia == nil, T.notices())
  T.wait(10500) local c, h = T.sent("homes") T.ok("the homes are counted by the part Home", c >= 1 and type(h.count) == "number" and T.need("own", WAY).homes == h.count, vh.json.encode(h))
end)

T.case("the long way: a night with the police, and the way back", function()
  lway() way.begin() to(2) T.emit("custody", {on = true, place = "x"}) T.wait(20) look() T.wait(20) T.ok("Renée writes", sentLetter("arrest") ~= nil) local v, need = way.at(way.story.CHAPTERS[2].ways[1]) T.ok("two jobs more", need == 10 and v == 0, need)
  T.mark() good(2) look(2) T.wait(20) T.ok("two good turns, and it is over", select(2, way.at(way.story.CHAPTERS[2].ways[1])) == 8 and sentLetter("clean") ~= nil) T.emit("custody", {on = true}) T.wait(20) T.ok("told once", my().stain == nil)
end)

T.case("the long way: somebody dies", function()
  lway() way.begin() to(4) T.emit("known", {list = {{}, {}, {}}}) T.wait(20) look() T.emit("place_found", {["for"] = "planner:way", list = {{name = "The slip", x = 50.0, y = 0.0, ground = 5.0}}}) T.wait(20) look()
  local q = way.stand().q T.ok("he stands there", q ~= nil) if not q then return end
  T.fake("PED::GET_PED_SOURCE_OF_DEATH", function() return S.me() end) T.mark() S.leave(q, "dead", "stay") mailed() T.wait(20) T.ok("he writes from the hospital", my().hurt.dale == true and sentLetter("hurtdale") ~= nil) look(3) T.ok("and does not come again", way.stand().q == nil and w.spawns == 1, w.spawns)
  T.ok("the question can still be answered", way.answer("speak")) my().hurt = {} to(4) my().phase = "open" look() T.ok("asked again", my().phase == "ask")
  T.emit("place_found", {["for"] = "planner:way", list = {{name = "The slip", x = 50.0, y = 0.0, ground = 5.0}}}) T.wait(20) look() q = way.stand().q T.fake("PED::GET_PED_SOURCE_OF_DEATH", 0) if q then S.leave(q, "dead", "stay") end T.ok("somebody else did it: no letter to you", q ~= nil and my().hurt.dale == nil)
end)

T.case("the long way: rest, end, begin again", function()
  lway() way.begin() to(2) T.need("fillLong")() T.press("Rest") local since = my().since w.day = w.day + 5 T.mark() jobs(2) look(3) T.wait(20) T.ok("nothing comes, nothing is looked at", T.sent("letter") == 0 and my().ch == 2 and my().n.jobs == 0, my().n.jobs) T.ok("nobody in Contacts", #way.contacts() == 0)
  T.need("fillLong")() T.press("Go on with it") T.ok("five days that do not count", my().rested == 5 and my().since == since + 5 and way.days() == 1, way.days()) T.ok("the work of these days does", way.at(way.story.CHAPTERS[2].ways[1]) == 2)
  jobs(6) look() way.answer("take") T.purse(3000, 1) way.my().titles = {"Own boss"} my().things.ledger = true
  T.need("fillLong")() T.press("End it") T.ok("asked first, with the loan", T.panel() ~= nil and T.told("takes back the $5,000"), T.notices()) T.answer("yes") T.ok("only as far as it is there", my().state == "over" and vh.cash() == 0 and vh.bank() == 1, vh.cash())
  T.ok("title and page stay", way.titles()[1] == "Own boss" and my().things.ledger) T.mark() look(3) T.wait(20) T.ok("silence", T.sent("letter") == 0)
  T.need("fillLong")() T.press("Begin again") T.ok("anew, and he does not lend twice", my().run == 2 and my().ch == 1 and my().lent == true and next(my().picks) == nil) T.ok("the work from before counted once", way.at(way.story.CHAPTERS[1].ways[3]) == 0, way.at(way.story.CHAPTERS[1].ways[3]))
end)

T.case("the long way: a save from the middle, and an older one", function()
  lway() way.begin() to(4) my().picks.rent = {id = "word", who = "you", day = w.day, warm = true, sum = "x"} T.need("save", WAY)()
  local text = vh.json.encode(vh.store.get("planner.way", nil) or {}) local back = vh.json.decode(text) T.ok("all of it is in the store", type(back) == "table" and back.ch == 4 and back.picks.rent.id == "word", text:sub(1, 200))
  T.set("my", back, WAY) T.emit("known", {list = {{}, {}, {}}}) T.wait(20) look() T.ok("and it goes on from there", way.my() == back and my().phase == "ask" and way.answer("lend"), my().phase)
  local R = T.need("R", WAY) local e = R.list[#R.list] T.ok("a receipt for the 4,000", e ~= nil and e.kind == "way" and e.data.key == "yard", vh.json.encode(e))
  local KINDS = T.need("KINDS", "=receipts") T.ok("known to it", KINDS.way.has(e.data)) KINDS.way.undo(e.data) T.ok("undone on the same day: he asks again", my().phase == "ask" and took("yard") == nil, my().phase)
  way.answer("lend") tomorrow() KINDS.way.undo({run = 1, key = "yard"}) T.ok("undone later: you spoke for him instead", took("yard") == "speak" and my().ch == 5, took("yard"))
  my().lent, my().debt = true, {sum = 6000} KINDS.loan.undo() T.ok("the loan never was", my().debt == nil and my().lent == nil)
  my().phase, my().since = "rest", w.day w.day = w.day - 20 look() T.ok("the clock stands before it: no day lies ahead", my().since == w.day and my().start <= w.day, my().since .. ", " .. w.day) tomorrow() T.ok("and the next day it goes on", my().ch == 6, my().ch)
end)

T.case("the long way: the last evening, and the room next door", function()
  lway() way.begin() my().picks = {rent = {id = "pay", who = "you", warm = true, sum = "a"}, toby = {id = "watch", who = "you", warm = true, sum = "b"}, yard = {id = "lend", who = "you", warm = true, sum = "c"}}
  T.need("enter", WAY)(8) T.emit("place_found", {["for"] = "planner:way", list = {{name = "The table", x = 50.0, y = 0.0, ground = 5.0}}}) T.wait(20) look(4)
  local t = way.stand().table or {} T.ok("three people at the table", t[1] and t[2] and t[3] and w.spawns == 3 and t[2].name == "Toby Finch" and t[3].name == "Dale Huckaby", w.spawns) T.shot("last-evening")
  w.mission = true look() T.ok("a scene begins: nobody of ours", way.stand().q == nil and way.stand().table == nil) w.mission = false look(4) T.ok("and afterwards they are back", way.stand().table and way.stand().table[3] ~= nil)
  T.mark() way.speak(2) T.ok("Toby has something to say", T.told("I run it on Sundays"), T.notices()) T.answer("ok") way.speak(1) T.ok("Consuelo has crossed it out", T.told("I have crossed out"), T.notices()) T.answer("ok") T.ok("and counts it up", T.told("It was not always pretty"), T.notices())
  T.answer("later") T.ok("once more round", my().state == "on") way.speak(1) T.answer("ok") T.mark() T.answer("stay") T.ok("done", my().state == "after" and goals.title() == "A name in the book" and my().things.photo, goals.title())
  T.ok("they go home", way.stand().table == nil) T.need("fillLong")() T.ok("what it was", way.lines()[1] == "Time taken, in days of the game: 1", way.lines()[1])
  mailed() T.till(2000, function() return sentLetter("after") ~= nil end) T.ok("the last letter of the way", sentLetter("after") ~= nil) T.mark() look(4) T.wait(20) T.ok("nobody new in the same week", T.sent("letter") == 0)
  local bank, got = vh.bank() + vh.cash(), 0
  for i = 1, 30 do w.day = w.day + 7 T.mark() mailed() T.wait(20) got = got + T.sent("letter") if way.waiting() then T.ok("help " .. i, way.help(way.waiting().id ~= "father")) end end
  T.ok("six people, five helped, five write again: then it is quiet", my().after.next == 7 and got == 11, got) local paid = 0 for id in pairs(my().after.helped) do for _, x in ipairs(way.story.NEXT) do if x.id == id then paid = paid + x.cost end end end T.ok("paid once each", bank - vh.bank() - vh.cash() == paid, bank - vh.bank() - vh.cash())
  T.purse(20000, 100000) T.need("fillLong")() T.press("Put $1,000 into the tin") T.ok("a lock for every door", way.house()[1] == "A lock for every door" and my().after.tin == 1000 and T.told("A lock for every door"), my().after.tin)
  for _ = 1, 10 do way.tin(5000) end local have, nextOne, _, weeks = way.house() T.ok("all five, then weeks ahead", #have == 5 and nextOne == nil and weeks == 18, weeks) w.day = w.day + 7 look() T.ok("a week costs 400", my().after.tin == 50600, my().after.tin)
  w.day = w.day + 7 * 60 for _ = 1, 30 do w.day = w.day + 7 look() end T.ok("empty: nothing is lost, nothing is taken", #way.house() == 5 and my().after.tin >= 43500, my().after.tin)
end)

T.case("the long way: from the beginning to the end", function()
  lway("jason") T.purse(1000, 60000) way.begin()
  local first, script = w.day, {{"home", "word"}, {"jobs", "take"}, {"shop", "keys"}, {"house", "speak"}, {"good", "favour"}, {"both", "water"}, {"boat", "together"}}
  for i, s in ipairs(script) do
    T.ok("chapter " .. i, my().ch == i and my().phase == "open", my().ch .. " " .. my().phase) mailed()
    if i == 4 then good(3) end
    for _, c in ipairs(WAYS) do if c[1] == i and c[2] == s[1] then c[3]() end end
    look(2) T.ok("fulfilled by " .. s[1], my().phase == "ask" and my().done[tostring(i)].way == s[1], my().phase) T.emit("web_do", {from = "planner", id = "planner", act = i == 1 and "long" or "way:o:nothing"}) T.wait(20)
    local _, site = T.sent("web_site") T.ok("on the phone", site and #site.items >= 4 and #site.items <= 80, site and #site.items)
    T.emit("web_do", {from = "planner", id = "planner", act = "way:o:" .. s[2]}) T.wait(20) T.ok("answered: " .. s[2], took(way.story.CHAPTERS[i].ask.key) == s[2], took(way.story.CHAPTERS[i].ask.key)) w.day = w.day + 1 tomorrow()
  end
  T.ok("the last evening", my().ch == 8 and way.ending() == "evening") T.emit("web_do", {from = "planner", id = "planner", act = "way:write"}) T.wait(20)
  T.ok("the end, with a title", my().state == "after" and goals.title() == "Keeper of the door", tostring(goals.title())) T.ok("days", way.days() == w.day - first + 1, way.days())
  local sum = table.concat(way.lines(), "|") for _, x in ipairs({"Decisions: Jason", "You gave your word", "You took the money", "You gave Toby the keys", "You spoke for Dale", "You carried a letter", "You wanted the water", "You got people together"}) do T.ok("remembers: " .. x, sum:find(x, 1, true) ~= nil, sum) end
  T.emit("web_do", {from = "planner", id = "planner", act = "today"}) T.wait(20)
end)

T.case("the long way: every text fits, in the language of the menu, too", function()
  lway() way.begin()
  local function fits(what, t, most) local s = T.need("tr", WAY)(t) if #s > most then T.fail(what .. " is too long", #s .. ": " .. s:sub(1, 60)) end for _, p in ipairs(way.parts(s, 250)) do if #p > 260 then T.fail(what .. ": one sentence is too long", p) end end end
  local join, pieces = T.need("join", WAY), T.need("pieces", WAY)
  for i, ch in ipairs(way.story.CHAPTERS) do
    my().ch = i my().trouble = i == 5 and "street" or my().trouble
    fits("letter " .. i, join(pieces(ch.open)), 500)
    if ch.ask then fits("question " .. i, join(pieces(ch.ask.text)), 440) for _, o in ipairs(T.need("options", WAY)()) do fits("answer " .. o.id, o.text, 60) fits("reply " .. o.id, o.say, 440) end end
  end
  for _, b in pairs(way.story.BETWEEN) do fits("between", b[3], 440) fits("subject", b[2], 70) end for _, x in ipairs(way.story.NEXT) do fits(x.id, x.text, 440) fits(x.id, x.back, 440) if x.with then fits(x.id, x.with[2], 440) end fits(x.id, x.subject, 70) end
  T.ok("all of them", true)
end)

T.case("the clock runs because you wait: not its pace", function()      -- "waiting" of Home and sleep; at the end, for it takes some frames
  stage()
  T.fakeVh("store", {get = function() end, set = function() end})
  local at, ticks = (today() + 1) * 1440 + 13 * 60 - 10, vh.ticks()
  local before = dates.left(today() * 1440 + 14 * 60, today() * 1440 + 13 * 60)
  dates.pace(at, ticks) dates.pace(at + 15, ticks + 500) T.emit("waiting", {from = "home", on = true, left = 60}) T.wait(60) dates.pace(at + 30, ticks + 1000)
  T.emit("waiting", {from = "home", on = true, left = 40}) T.wait(60) dates.pace(at + 75, ticks + 2500) T.emit("waiting", {from = "home", on = false, left = 0}) T.wait(60)
  T.ok("a clock that runs because you wait teaches nothing", dates.left(today() * 1440 + 14 * 60, today() * 1440 + 13 * 60) == before, before)
  dates.pace(at, ticks) dates.pace(at + 15, ticks + 500) dates.pace(at + 30, ticks + 1000) dates.pace(at + 45, ticks + 1500) dates.pace(at + 60, ticks + 2000) dates.pace(at + 75, ticks + 2500)
  T.ok("any other clock does", dates.left(today() * 1440 + 14 * 60, today() * 1440 + 13 * 60) < before, dates.left(today() * 1440 + 14 * 60, today() * 1440 + 13 * 60))
end)
