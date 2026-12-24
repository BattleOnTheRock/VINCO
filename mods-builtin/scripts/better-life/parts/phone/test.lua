-- Test of Phone apps (docs/mod-tests.md): the test is the bank that writes letters, the friend in the contacts and the shop in the
-- browser, and reads the pages as they stand on the phone. Characters and letters are the test's own; nobody is called.
local TELL, TRY = "Tell me about new letters", "Test: send me a letter"
local char, badge, opened, there                  -- who you are; the number on Mail; what it opened last; whether the apps are open
local function mails() return T.need("mails") end
local function open(app, path) local page, words = T.phone(app, path) return page or {}, words end
local function find(page, label) for _, it in ipairs(page) do if type(it) == "table" and it.text == label then return it end end end
local function go(app, page, label) return open(app, (find(page, label) or {}).open or "no such row") end      -- as Enter does on that row
local function stage()
  char, badge, opened, there = 0xA1, nil, nil, true
  T.fakeVh("model_key", function() return char end)
  T.fakeVh("phone_badge", function(id, n) if id == "mail" then badge = n end end)
  T.fakeVh("phone_open", function(id, path) opened = id .. " /" .. (path or "") return there end)
  T.fake("CLOCK::GET_CLOCK_HOURS", 7) T.fake("CLOCK::GET_CLOCK_MINUTES", 5)
  for _, name in ipairs({"contacts", "sites", "news"}) do local t = T.keep(T.need(name)) for k in pairs(t) do t[k] = nil end end
  local who, had = T.get("who"), mails()
  T.later(function() T.set("who", who) T.set("mails", had) for _, k in ipairs({"A1", "B2"}) do vh.store.delete("phone.mail_" .. k) vh.store.delete("phone.more_" .. k) end end)
  T.set("who", false) T.set("who", nil, "=more")      -- the pages of more.lua are the test's own too
  for _, k in ipairs({"A1", "B2"}) do vh.store.delete("phone.more_" .. k) end
  T.later(function() T.set("who", nil, "=more") end)
  T.phone("mail")
  T.toggle(TELL, true)
  T.mark()
end
local function send(v) T.emit("mail", v) T.wait(150) end
-- Another mod that answers: fn runs for that event until the case is over.
local function answers(event, fn) local id = vh.on(event, fn) T.later(function() vh.off(id) end) end

T.case("a letter comes and is read", function()
  stage()
  local page, words = open("mail")
  T.ok("no letters", #page == 1 and words:find("No letters", 1, true) ~= nil and T.says("Letters") == "0", words)
  send({sender = "Bank", subject = "your account", text = "All is well."})
  T.ok("it tells you who and what", T.told("Mail: Bank: Your account"), T.notices())
  T.ok("the number on the app", badge == 1 and T.says("Letters") == "1, 1 new", T.says("Letters"))
  page = open("mail")
  local row = page[1]
  T.ok("in the list, marked as new", row.text == "Bank" and row.sub == "Your account" and row.right == "new")
  page, words = go("mail", page, "Bank")
  T.ok("open: sender, subject and text", words:find("Bank; Your account; All is well.", 1, true) ~= nil, words)
  T.ok("no app belongs to it", find(page, "Open the app") == nil)
  T.ok("read: no number any more", badge == 0 and T.says("Letters") == "1", T.says("Letters"))
  T.ok("the list shows when it came", open("mail")[1].right == "07:05", open("mail")[1].right)
  T.ok("kept for the next start", vh.store.get("phone.mail_A1")[1].subject == "Your account" and vh.store.get("phone.mail_A1")[1].read == true)
  T.toggle(TELL, false) T.mark()
  send({sender = "Bank", subject = "Again"})
  T.ok("without telling: quiet, but there", T.notices() == "" and badge == 1 and #open("mail") == 3, T.notices())
end)

T.case("the letter you read stays the one you read", function()
  stage()
  send({sender = "Bank", subject = "First", text = "one"}) send({sender = "Clinic", subject = "Second", text = "two"})
  local page = open("mail")
  T.ok("the newest on top", page[1].text == "Clinic" and page[2].text == "Bank")
  local path = page[2].open
  T.ok("the first letter", select(2, open("mail", path)):find("one", 1, true) ~= nil)
  send({sender = "Friend", subject = "Third", text = "three"})
  local _, words = open("mail", path)                          -- the phone asks for the open page again every second
  T.ok("another one comes in meanwhile: the page stays", words:find("one", 1, true) ~= nil and words:find("two", 1, true) == nil, words)
  T.ok("and the new ones stay new", badge == 2, badge)
end)

T.case("its app, and away with it", function()
  stage()
  send({sender = "Bank", subject = "A bill", text = "Pay it.", app = "economy.bank", path = "bills"}) send({sender = "Clinic", subject = "Get well"})
  local page = go("mail", open("mail"), "Bank")
  find(page, "Open the app").on()
  T.ok("straight to the app and page it is about", opened == "economy.bank /bills" and T.told("not there") == false, opened)
  there = false T.mark() find(page, "Open the app").on()
  T.ok("the app is not there: it says so", T.told("this app is not there now"), T.notices())
  there = true find(page, "Delete this letter").on()
  T.ok("deleted, and back to the list", #mails() == 1 and mails()[1].sender == "Clinic" and opened == "mail /", opened)
  local _, words = open("mail", "letter:99")
  T.ok("a letter that is not there", words:find("This letter is gone", 1, true) ~= nil, words)
  page = open("mail")
  local all = find(page, "Delete all letters")
  T.ok("all of them: it asks first", all.confirm == "Delete all 1 letters?" and all.danger == true, all.confirm)
  all.on()
  T.ok("none left, none kept", #mails() == 0 and badge == 0 and #vh.store.get("phone.mail_A1") == 0 and select(2, open("mail")):find("No letters", 1, true) ~= nil)
end)

T.case("thirty letters, and what is no letter", function()
  stage()
  T.toggle(TELL, false)
  for i = 1, 32 do T.emit("mail", {sender = "Bank", subject = "Letter " .. i}) if i % 8 == 0 then T.wait(100) end end
  T.wait(100)
  T.ok("the newest thirty are kept", #mails() == 30 and mails()[1].subject == "Letter 32" and mails()[30].subject == "Letter 3", #mails() .. ", the last " .. mails()[30].subject)
  find(open("mail"), "Delete all letters").on()
  for _, v in ipairs({{}, {sender = "Bank"}, {subject = ""}, {subject = {1}}, "text", 5}) do T.emit("mail", v) end
  T.wait(150)
  T.ok("no subject: no letter", #mails() == 0, #mails())
  send({subject = ("x"):rep(200), text = ("y"):rep(900), sender = {}})
  local m = mails()[1]
  T.ok("too long is cut, no sender is somebody", #m.subject == 70 and #m.text == 500 and m.sender == "Somebody", #m.subject .. " and " .. #m.text)
  send({sender = "Bank", subject = "Only a subject"})
  T.ok("without a text the subject stands there", select(2, open("mail", open("mail")[1].open)):find("Only a subject; Only a subject", 1, true) ~= nil)
end)

T.case("each character has letters of their own", function()
  stage()
  send({sender = "Bank", subject = "For the first"})
  char = 0xB2 T.emit("player_spawned", {}) T.wait(150)
  T.ok("the other one has none, and no number on the app", T.says("Letters") == "0" and badge == 0, T.says("Letters") .. ", number " .. tostring(badge))
  send({sender = "Shop", subject = "For the second"}) send({sender = "Shop", subject = "And one more"})
  T.ok("two of their own", #open("mail") == 3 and badge == 2)
  char = 0xA1 T.emit("player_spawned", {}) T.wait(150)
  T.ok("back: the first one's letter, still new", #open("mail") == 2 and open("mail")[1].text == "Bank" and badge == 1, badge)
  T.set("who", false)
  vh.store.set("phone.mail_A1", {{subject = "Good", read = true}, "rubbish", {sender = "Nobody"}, {subject = 7}})
  local page = open("mail")
  T.ok("a damaged store: what can be read is read", #page == 3 and page[1].text == "Somebody" and page[1].sub == "Good" and page[2].sub == "7", #page - 1 .. " letters")
end)

T.case("contacts", function()
  stage()
  local acts = {{act = "come", text = "Come over", right = "$50", confirm = "Pay $50?"}, {act = "no", text = "Lend me money", why = "Not now"}, {kind = "text", text = "Likes you"}, {act = "empty"}, "rubbish"}
  local on = true
  answers("contacts_ask", function()
    if not on then return end
    vh.emit("contacts", {from = "tst", list = {{id = "zoe", name = "Zoe", sub = "A friend", acts = acts}, {id = 7, name = "Adam"}, {id = "nameless"}, "rubbish"}})
    vh.emit("contacts", {list = {{id = "x", name = "Has no sender"}}}) vh.emit("contacts", {from = "bad", list = "rubbish"})
  end)
  local _, words = open("contacts")
  T.ok("nobody at first", words:find("Nobody to call yet", 1, true) ~= nil, words)
  T.wait(150)
  local page = open("contacts")
  T.ok("two numbers, by name; what is no contact is left out", #page == 2 and page[1].text == "Adam" and page[2].text == "Zoe" and page[2].sub == "A friend", select(2, T.phone("contacts")))
  T.ok("it asks once in three seconds", T.sent("contacts_ask") == 1, T.sent("contacts_ask"))
  T.wait(3000) open("contacts") T.wait(100)
  T.ok("and then again", T.sent("contacts_ask") == 2, T.sent("contacts_ask"))
  page, words = go("contacts", page, "Zoe")
  local come, lend = find(page, "Come over"), find(page, "Lend me money")
  T.ok("the person's page", words:find("^Zoe; A friend; Come over; $50; ") ~= nil and #page == 4, words)
  T.ok("what costs money asks first, what does not work says why", come.confirm == "Pay $50?" and lend.why == "Not now" and find(page, "Likes you").on == nil)
  come.on() T.wait(100)
  local n, v = T.sent("contact_call")
  T.ok("the choice goes to the mod it came from", n == 1 and v.from == "tst" and v.id == "zoe" and v.act == "come", n .. " times")
  open("contacts") T.wait(100)
  T.ok("and it asks anew at once", T.sent("contacts_ask") == 3, T.sent("contacts_ask"))
  T.ok("a number as id works too", select(2, go("contacts", open("contacts"), "Adam")) == "Adam")
  on = false
  for _, g in pairs(T.need("contacts")) do g.at = vh.ticks() - 31000 end
  _, words = open("contacts", "c:tst|zoe")
  T.ok("that mod is silent for half a minute: the number is dead", words:find("does not answer any more", 1, true) ~= nil and select(2, open("contacts")):find("Nobody to call yet", 1, true) ~= nil, words)
end)

T.case("the browser", function()
  stage()
  local on = true
  answers("web_ask", function()
    if not on then return end
    vh.emit("web_site", {from = "tst", id = "shop", name = "Test shop", about = "Everything", items = {{kind = "head", text = "Welcome"}, {act = "buy", text = "Buy", right = "$5", confirm = "Buy it?"}, {kind = "bar", text = "Stock", value = .5}, {kind = "rocket", act = "fly", text = "Odd kind"}}})
    vh.emit("web_site", {from = "tst", id = "broken", name = "No items"})
  end)
  answers("day_ask", function(_, v) if v.peek then vh.emit("day_line", {from = "Money", text = "$20 a day"}) vh.emit("day_line", {from = "Body", text = "fed"}) vh.emit("day_line", {from = "Nothing"}) end end)
  local page = open("web")
  T.ok("My day is always there", #page == 7 and page[1].text == "My day", #page)
  T.wait(150)
  page = open("web")
  T.ok("the shop's page is found, a broken one is not", #page == 8 and page[8].text == "Test shop" and page[8].sub == "Everything", #page)
  local site, words = go("web", page, "Test shop")
  T.ok("the page as the shop sent it", words:find("^Test shop; Welcome; ") ~= nil and find(site, "Buy").right == "$5" and find(site, "Stock").value == .5 and find(site, "Buy").confirm == "Buy it?", words)
  T.ok("an unknown kind becomes a row", find(site, "Odd kind").kind == nil and find(site, "Odd kind").on ~= nil)
  find(site, "Buy").on() T.wait(100)
  local n, v = T.sent("web_do")
  T.ok("the choice goes to the shop", n == 1 and v.from == "tst" and v.id == "shop" and v.act == "buy", n .. " times")
  go("web", page, "My day") T.wait(150)
  page, words = go("web", page, "My day")
  T.ok("My day: a line for each, by name", #page == 2 and page[1].text == "Body" and page[2].text == "Money" and page[2].sub == "$20 a day", words)
  on = false
  for _, s in pairs(T.need("sites")) do s.at = vh.ticks() - 31000 end
  T.ok("the shop is gone: the page can't be reached", select(2, open("web", "site:tst|shop")):find("can't be reached", 1, true) ~= nil and #open("web") == 7)
end)

T.case("try it", function()
  stage()
  T.mark() T.press(TRY) T.wait(150)
  T.ok("a letter of the post office", T.told("Post office: A letter to try it out") and badge == 1, T.notices())
  local page = go("mail", open("mail"), "Post office")
  find(page, "Open the app").on()
  T.ok("its button leads to your contacts, as it says", opened == "phone.contacts /", opened)
end)

-- ---------------------------------------------------------------- what came with 0.2 (more.lua)
local function more() return T.need("M") end
local function luck(percent) local was = math.random math.random = function(a, b) if not a then return .5 elseif a == 100 and not b then return percent end return b and a or 1 end T.later(function() math.random = was end) end
local w
local function world()                            -- on foot at noon on the tenth, nothing of the story runs
  stage()
  w = {at = {x = 100, y = 200, z = 5}, day = 10, hour = 12, car = nil}
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0) T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return w.day end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return e == w.car and w.carAt or w.at end) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("ENTITY::DOES_ENTITY_EXIST", true) T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.fakeVh("paused", function() return false end) T.fakeVh("mission", function() return w.story == true end) T.fakeVh("street", function() return "Ocean Road", nil, "South Beach", "Vice City" end) T.fakeVh("units", function() return "metric" end)
  T.toggle("Let people ring", true) T.purse(1000) T.mark()
  for k in pairs(T.need("nextAsk")) do T.need("nextAsk")[k] = 0 end      -- the case before has just asked
  return more()
end
local function web(path) return open("web", path) end

T.case("calendar and news", function()
  local M = world()
  local today = T.need("S", "=more").day()
  local _, words = web("calendar:") T.ok("an empty calendar says what it is for", words:find("No dates", 1, true) ~= nil, words) T.ok("it asks everybody", T.sent("date_ask") == 1, T.sent("date_ask"))
  T.emit("date_add", {from = "court", id = "h", title = "Hearing", day = today + 1, hour = 9, at = {x = 1, y = 2, z = 3}}) T.emit("date_add", {from = "tst", id = "b", title = "Pay the bank", day = today, hour = 18}) T.emit("date_add", {from = "tst", id = "old", title = "Long ago", day = today - 1, hour = 9}) T.emit("date_add", {from = "tst", id = "far", title = "Dentist", day = today + 4, hour = 8}) T.wait(120)
  local page page, words = web("calendar:") T.ok("sorted: today, tomorrow, in 4 days, and nothing that is over", words:find("Today; Pay the bank; 18:00; Tomorrow; Hearing; 09:00; In 4 days; Dentist; 08:00", 1, true) ~= nil, words) T.shot("the calendar")
  local one = web(find(page, "Hearing").open) find(one, "Lead me there").on() T.wait(60) T.ok("it leads you to the place", select(2, T.sent("guide_to")).x == 1 and find(web(find(page, "Dentist").open), "Lead me there") == nil, "")
  T.emit("date_drop", {from = "court", id = "h"}) T.wait(60) T.ok("called off: gone", find(web("calendar:"), "Hearing") == nil, "")
  T.set("wire", {}, "=more") T.set("heads", {at = -1e9, list = {}}, "=more") T.ok("no news", select(2, web("news:")):find("A quiet day", 1, true) ~= nil, "")
  T.emit("news", {text = "Lorry lost its oranges", kind = "traffic", area = "Harbour", day = today}) T.wait(60) T.ok("news as they come", select(2, web("news:")):find("Traffic · Harbour; Lorry lost its oranges", 1, true) ~= nil, select(2, web("news:")))
  T.emit("headlines", {list = {{text = "Mayor opens a bridge", kind = "city", area = "Downtown", day = today - 1}}}) T.wait(60) T.ok("the part News has better ones", select(2, web("news:")):find("City · Downtown · yesterday; Mayor opens a bridge", 1, true) ~= nil and not select(2, web("news:")):find("oranges", 1, true), select(2, web("news:")))
end)

T.case("jobs", function()
  world() answers("job_ask", function() vh.emit("job_offer", {from = "tst", id = "a", title = "Deliver a cake", pay = 120, minutes = 6, place = "South Beach", ok = true}) vh.emit("job_offer", {from = "tst", id = "b", title = "Fly a plane", pay = 900, ok = false, why = "You need a pilot's licence"}) vh.emit("job_offer", {from = "tst", title = "No id"}) end)
  web("jobs:") T.wait(120) local page, words = web("jobs:") T.ok("two offers", #page == 2 and words:find("Deliver a cake; 6 min, South Beach; $120", 1, true) ~= nil, words) T.shot("jobs")
  local plane = web(find(page, "Fly a plane").open) T.ok("what you may not do says why", find(plane, "Take it").why == "You need a pilot's licence", "") find(web(find(page, "Deliver a cake").open), "Take it").on() T.wait(60)
  local n, v = T.sent("job_take") T.ok("taken", n == 1 and v.from == "tst" and v.id == "a", n .. " times")
  T.emit("web_site", {from = "work", id = "jobs", name = "Job board", items = {}}) T.wait(60) T.ok("the part Work has a board of its own: ours steps back", find(web(""), "Jobs") == nil and find(web(""), "Job board") ~= nil, "") T.need("sites")["work|jobs"] = nil
end)

T.case("garage and notes", function()
  local M = world()
  T.ok("nothing driven yet", select(2, web("garage:")):find("remembers where", 1, true) ~= nil, "")
  local ped = vh.native("PLAYER::PLAYER_PED_ID") w.car, w.carAt = ped, {x = 400, y = 600, z = 5}      -- the car of this test: a place, four hundred metres away
  T.fakeVh("model_name", function() return "Banshee (banshee)" end) T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", .5) T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", .9)
  local page, words = web("garage:") T.ok("the car you sit in, and its state", page[1].text == "Banshee" and page[2].right == "50 %" and page[2].tone == "warn" and page[3].right == "90 %", words)
  M.lookAtCar() T.fake("ENTITY::GET_ENTITY_COORDS", function() return w.car and w.carAt or w.carAt end) w.car = nil M.lookAtCar() T.fake("ENTITY::GET_ENTITY_COORDS", function() return w.at end)
  page, words = web("garage:") T.ok("got out: where, and how far", page[1].text == "Banshee" and page[1].right == "500 m" and page[1].sub == "Left at 12:00, Ocean Road", words) T.shot("the garage") T.mark() find(page, "Lead me there").on() T.wait(60) T.ok("the way there", select(2, T.sent("guide_to")).x == 400, "")
  T.emit("docs", {from = "tst", list = {{id = "p", name = "Registration", group = "Vehicles", sub = "Banshee"}, {id = "q", name = "Lease", group = "Home"}}}) T.wait(60) page = web("garage:") T.ok("papers of cars, no others", find(page, "Registration") ~= nil and find(page, "Lease") == nil, "") find(page, "Registration").on() T.ok("they open in Documents", opened == "docs /d:tst|p", tostring(opened))
  T.emit("docs", {from = "licence", list = {{id = "id", name = "Identity card", group = "ID and licences"}}}) T.wait(60)
  local heads = {} for _, it in ipairs((T.phone("docs", ""))) do if it.kind == "section" then heads[#heads + 1] = it.text end end
  T.ok("Documents begin with ID and licences", heads[1] == "ID and licences" and heads[2] == "Home", table.concat(heads, ", "))
  -- notes
  find(web("notes:"), "Note this place").on() page = web("notes:") T.ok("a place noted, with street and time", #page == 2 and page[2].text == "Ocean Road, South Beach" and page[2].sub == "12:00", tostring(page[2] and page[2].text))
  w.at = {x = 100, y = 1700, z = 5} local note = web(page[2].open) T.ok("and found again", note[1].right == "1.5 km", tostring(note[1].right)) T.set("who", nil, "=more") T.phone("mail") T.ok("kept", #M.my().notes == 1 and M.my().car.name == "Banshee", #M.my().notes .. " notes")
  find(web("notes:1"), "Delete this note").on() T.ok("deleted", #M.my().notes == 0, "") for _ = 1, 12 do M.noteHere() end T.ok("twelve at most", find(web("notes:"), "Note this place").why == "Twelve notes are the most", "")
end)

T.case("a call with three answers", function()
  local M = world() local call = {from = "tst", id = "date", name = "Zoe", text = "Dinner at eight?", voice = "Call me, it is about dinner.", answers = {{id = "yes", text = "Gladly"}, {id = "late", text = "At nine"}, {id = "no", text = "Not today"}, {id = "four", text = "One too many"}}}
  local function ring() T.mark() T.emit("phone_call", call) T.wait(80) end
  for _, a in ipairs({"yes", "late", "no"}) do ring() T.ok("it rings, three answers", T.panel() ~= nil and #T.panel().options == 3 and T.sent("phone_rings") == 1, "") if a == "yes" then T.shot("a call") end T.answer(a) T.wait(80) local n, v = T.sent("phone_answer") T.ok("answer " .. a .. " goes back", n == 1 and v.id == "date" and v.answer == a and not v.missed, tostring(v and v.answer)) end
  ring() T.answer(nil, "timeout") T.wait(80) local _, v = T.sent("phone_answer") T.ok("nobody picks up: missed", v.missed == true and v.answer == nil and T.told("Zoe left you a message"), T.notices())
  local page, words = open("contacts") T.ok("under Missed calls, and in the mailbox", find(page, "Missed calls").right == "1" and find(page, "Mailbox").right == "1", words) T.ok("the message", select(2, open("contacts", "box:")):find("Call me, it is about dinner", 1, true) ~= nil, "")
  T.mark() page = open("contacts", open("contacts", "missed:")[1].open) find(page, "At nine").on() T.wait(80) _, v = T.sent("phone_answer") T.ok("ringing back brings the same three", v.answer == "late" and v.late == true and #M.my().missed == 0, tostring(v.answer))
  w.car = vh.native("PLAYER::PLAYER_PED_ID") ring() T.ok("at the wheel: yes or no", T.panel() ~= nil and T.panel().kind == "call", "") T.answer("no") T.wait(80) T.ok("no is the last answer", select(2, T.sent("phone_answer")).answer == "no", "") w.car = nil
  T.toggle("Let people ring", false) ring() T.ok("silent: straight to the mailbox", T.panel() == nil and #M.my().missed == 1 and select(2, T.sent("phone_answer")).missed == true, "") T.toggle("Let people ring", true)
  w.story = true ring() T.ok("not in a mission", T.panel() == nil and #M.my().missed == 1, #M.my().missed .. " missed") w.story = false w.day = 12 T.ok("after two days a missed call is forgotten", find(open("contacts"), "Missed calls") == nil, "")
  T.mark() T.press("Test: somebody rings") T.wait(80) T.ok("the row to try it", T.panel() ~= nil, "") T.answer("yes") T.wait(60)
end)

T.case("a small ad from reading to selling", function()
  local M = world() luck(60)
  local list, again, days, cheap, risky = M.ads(), M.ads(), 0, 0, 0
  T.ok("four, the same all day", #list == 4 and list[1].id == again[1].id and list[4].price == again[4].price, #list .. " ads") for d = 1, 28 do w.day = d for _, a in ipairs(M.ads()) do days = days + 1 if a.stars <= 3 then risky = risky + 1 end if a.price < a.worth * .4 - 5 or a.price > a.worth * 1.13 then cheap = cheap + 1 end end end w.day = 10
  T.value("ads with three stars or fewer in 28 days", risky .. " of " .. days) T.ok("40 to 112 % of what it is worth", cheap == 0 and risky > 20 and risky < 70, cheap .. " outside")
  local a, page = list[1], web("ads:thing1") T.ok("the ad: price, stars, usual price", find(page, "Buy it for $" .. a.price) ~= nil and page[1].sub:find(a.stars .. " of 5 stars", 1, true) ~= nil, page[1].sub) T.shot("a small ad")
  find(page, "Buy it for $" .. a.price).on() T.ok("paid, on its way", vh.cash() == 1000 - a.price and M.my().things[1].state == "post", "$" .. vh.cash()) T.ok("not a second time", find(web("ads:thing1"), "Buy it for $" .. a.price).why == "You have bought it", "")
  M.my().things[1].bad, M.my().things[1].worth = false, 200 T.mark() M.passed(400) T.wait(100) T.ok("it came, with a letter", M.my().things[1].state == "here" and T.sent("mail") == 1, M.my().things[1].state) T.purse(1000)
  find(web("ads:mine"), "Put it up for sale").on() T.mark() M.passed(400) T.wait(80) T.ok("somebody rings: $160 for it", T.panel() ~= nil and T.panel().options[1].right == "$160", T.panel() and T.panel().options[1].right or "nobody") T.answer("more") T.wait(80) T.ok("a tenth more is too much for them", #M.my().things == 1 and T.told("too much for them"), T.notices())
  luck(40) M.passed(400) T.wait(80) T.answer("more") T.wait(80) local _, i = T.sent("income") T.ok("the next one pays it", #M.my().things == 0 and vh.cash() == 1176 and i.kind == "sale" and i.sum == 176, "$" .. vh.cash())
  -- a fraud
  luck(1) T.purse(1000) a = list[2] find(web("ads:thing2"), "Buy it for $" .. a.price).on() T.ok("a fraud", M.my().things[1].bad == true, "") M.passed(400) T.ok("it never came", M.my().things[1].state == "lost", M.my().things[1].state) find(web("ads:mine"), "Report the seller").on() M.passed(400) T.ok("reported: the money is back", #M.my().things == 0 and vh.cash() == 1000, "$" .. vh.cash()) T.ok("and it is no income", T.sent("untaxed") == 1 and select(2, T.sent("untaxed")).amount == a.price, T.sent("untaxed"))
  luck(90) M.my().things[1] = {kind = 1, worth = 100, paid = 50, seller = "x", state = "report", left = 1} M.passed(2) T.ok("or it is not", #M.my().things == 0 and vh.cash() == 1000, "")
  M.my().things[1] = {kind = 1, worth = 100, paid = 50, seller = "x", state = "sale", left = 1} M.passed(2) T.wait(80) T.answer(nil, "timeout") T.wait(80) page = open("contacts", "missed:1") T.ok("a buyer you missed: ring back", page[2] ~= nil and page[2].text == "It is yours", tostring(page.title)) find(page, "It is yours").on() T.ok("and it is sold", #M.my().things == 0, "")
end)

T.case("cars, a case, and pages of a site", function()
  local M = world() answers("car_wanted", function() vh.emit("car_offers", {list = {{id = 1, model = "futo", name = "Futo", price = 9000, state = 60, note = "One owner", seller = "Al"}, "rubbish"}}) end)
  local got answers("web_do", function(_, v) got = v end) answers("web_ask", function() vh.emit("web_site", {from = "car-trade", id = "cars", name = "Used cars", items = {{text = "Prices", open = "prices"}, {kind = "step", text = "Budget", right = "$5000", act = "budget"}}, pages = {prices = {{kind = "text", text = "Everything is negotiable"}}}}) end)
  web("ads:") T.wait(120) web("") T.wait(120) local page, words = web("ads:") T.ok("the cars of Car trade", find(page, "Futo").right == "$9000" and find(page, "Futo").open == "site:car-trade|cars", words)
  T.ok("no story without the part Cases", find(page, "Who has seen something?") == nil, "") T.emit("docs", {from = "Cases", list = {}}) T.wait(60) T.mark() find(web("ads:"), "Who has seen something?").on() T.wait(60) T.ok("with it: one", T.sent("case_open") == 1 and find(web("ads:"), "Who has seen something?").right == "answered", "") T.need("docs").Cases = nil
  page = web("site:car-trade|cars") T.ok("a site with pages of its own", page[1].open == "site:car-trade|cars#prices" and select(2, web(page[1].open)):find("negotiable", 1, true) ~= nil, tostring(page[1].open)) page[2].on(1) T.wait(60) T.ok("a step says which way", got and got.act == "budget" and got.dir == 1, tostring(got and got.dir))
  T.ok("a page it does not have", select(2, web("site:car-trade|cars#nothing")):find("can't be reached", 1, true) ~= nil, "") for k in pairs(T.need("sites")) do T.need("sites")[k] = nil end
end)
