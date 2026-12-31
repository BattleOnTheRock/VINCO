-- Test of Collector (docs/mod-tests.md): a short list of its own stands in for the game's (vh.goods), and the test answers for the
-- game how many of each are in the bag. The last cases ask the real game about the real list.
local FOUND, BAG, COORDS = "INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", "INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", "ENTITY::GET_ENTITY_COORDS"
local CARDS, RELICS, READING, FILMS = 1, 2, 3, 4                -- the choice "Group"
local ASK, SHOW, TELL, FORGET = "Give me something to look for", "Show my finds on the map / hide them", "Tell me when something is ticked off", "Forget my noted places"
local count, place, bagId, goods, reason                       -- goods: group -> list; reason: why vh.goods gives none

local function load(change)                                    -- another save: it does not read while the game loads
  T.set("nextTick", vh.ticks() + 400)
  change()
  T.emit("player_spawned", {}) T.wait(200)
end
local function read()                                          -- a whole round through the list
  T.till(4000, function() return T.need("rounds") >= 1 end)
end
local function add(id, group, name, n, kind)
  goods[group] = goods[group] or {}
  goods[group][#goods[group] + 1] = {hash = id, name = name, kind = kind or ""}
  count[id] = n
end
local function stage()
  goods, count, place, bagId, reason = {}, {}, {x = 11, y = 22, z = 3}, 7, nil
  for i = 1, 15 do add(i, "cards", string.format("Card %02d", i), i <= 2 and 1 or 0, i <= 5 and "Birds" or "Boats") end   -- two of fifteen
  add(101, "finds", "Gold coin", 0) add(102, "finds", "Old compass", 0)
  add(201, "reading", "Not in this game", -1)                                       -- the game gives no number for it
  add(301, "films", "The only film", 1)
  T.later(function()                                                                -- the last thing of all: the game's own list again
    T.set("items", {}) T.set("byId", {}) T.set("sums", nil) T.set("waits", "reading") T.set("at", 1) T.set("rounds", 0) T.set("goal", nil)
    T.need("ask")() T.need("build")()
  end)
  T.fakeVh("goods", function(group) if reason then return nil, reason end return goods[group] or {} end)
  T.fake(BAG, function() return bagId end)
  T.fake(FOUND, function(_, id) return count[id] end)
  T.fake(COORDS, function() return place end)
  T.set("items", {}) T.set("byId", {}) T.set("goal", nil) T.set("pages", 1)
  T.set("had", {}) T.set("full", {})                                                -- nothing was ever in the bag
  T.need("ask")()
  T.later(function()
    if #T.need("marks") > 0 then T.press(SHOW) end
    T.press(FORGET)
  end)
  T.press(FORGET)
  T.choose("Group", CARDS)
  T.toggle(TELL, true)
  T.set("at", 1) T.set("rounds", 0)
  read()
  T.mark()
end
local function find(id, by) count[id] = count[id] + (by or 1) T.wait(1200) end      -- the next round sees it

T.case("found and missing, group by group", function()
  local order, heads, named = T.need("ORDER"), T.need("HEADING"), {}
  for _, g in ipairs(order) do named[heads[g] or "?"] = true end
  T.ok("five groups, each with a heading of its own", #order == 5 and named["Things to read"] and not named["?"], #order .. " groups")
  stage()
  T.ok("two of fifteen cards", T.says("Cards") == "2 of 15", T.says("Cards"))
  T.ok("no relic", T.says("Treasures") == "0 of 2", T.says("Treasures"))
  T.ok("what the game does not know does not count", T.says("Things to read") == "-", T.says("Things to read"))
  T.ok("a complete group", T.says("Films") == "complete (1)", T.says("Films"))
  T.ok("everything", T.says("Everything") == "3 of 18 (16 %)", T.says("Everything"))
  T.ok("13 names are missing: two pages", T.row("Next names (1 of 2)") ~= nil)
  T.press("Next names (1 of 2)")
  T.ok("the second page", T.row("Next names (2 of 2)") ~= nil)
  T.press("Next names (2 of 2)")
  T.ok("and round again", T.row("Next names (1 of 2)") ~= nil)
  T.press("Next names (1 of 2)") T.choose("Group", RELICS)
  T.ok("two relics fit on one page", T.row("Next names") == nil and T.row("Group").value == RELICS)
  T.choose("Group", READING) T.mark() T.press(ASK)
  T.ok("what the game does not know is not asked for", T.told("nothing is missing") and T.says("Goal") == "none", T.notices())
end)

T.case("a find is ticked off by itself", function()
  stage()
  find(5)
  T.ok("it says what and how many", T.told("Found: Card 05 (Cards 3 of 15)"), T.notices())
  T.ok("the panel", T.says("Cards") == "3 of 15" and T.says("Last find") == "Card 05" and T.row("Next names") == nil, T.says("Cards"))
  local f = T.need("finds")
  T.ok("the place is noted", #f == 1 and f[1].name == "Card 05" and f[1].x == 11 and f[1].y == 22 and #vh.store.get("finds") == 1, #f .. " places")
  T.mark() T.wait(1500)
  T.ok("told once", T.notices() == "", T.notices())
  T.mark() find(5)
  T.ok("the same one again is a find too", T.told("Card 05 (Cards 3 of 15)") and #T.need("finds") == 2, T.notices())
  T.mark() find(6, 9)
  T.ok("nine at once are a load, no find", T.notices() == "" and #T.need("finds") == 2 and T.says("Cards") == "4 of 15", T.notices())
  T.toggle(TELL, false) T.mark() place = {x = 50, y = 60, z = 3} find(7)
  T.ok("without telling: noted, but quiet", T.notices() == "" and T.says("Last find") == "Card 07" and T.need("finds")[3].x == 50, T.notices())
end)

T.case("the cards stand under their subjects", function()
  stage()
  T.ok("both subjects of the first page", T.row("Birds") ~= nil and T.row("Boats") ~= nil)
  T.press("Next names (1 of 2)")
  T.ok("and only one on the second", T.row("Birds") == nil and T.row("Boats") ~= nil)
  T.choose("Group", RELICS)
  T.ok("the others have none", T.row("Birds") == nil and T.row("Boats") == nil)
end)

T.case("another save has other finds", function()
  stage()
  load(function() for id = 1, 15 do count[id] = id <= 9 and 1 or 0 end count[101] = 1 end)
  read()
  T.ok("counted anew, nothing told, nothing noted", T.says("Cards") == "9 of 15" and T.says("Treasures") == "1 of 2" and T.notices() == "" and #T.need("finds") == 0, T.says("Cards") .. " " .. T.notices())
  find(10)
  T.ok("a find afterwards counts", T.told("Card 10 (Cards 10 of 15)"), T.notices())
end)

T.case("Jason and Lucia have a bag each", function()
  stage()
  bagId = 8 for id = 1, 15 do count[id] = id <= 4 and 1 or 0 end
  T.wait(300) read()
  T.ok("the other bag is read afresh, nothing told", T.says("Cards") == "4 of 15" and T.notices() == "" and #T.need("finds") == 0, T.says("Cards") .. " " .. T.notices())
  T.mark() count[4] = 0 T.wait(1200)
  T.ok("sold: missing again, nothing told", T.says("Cards") == "3 of 15" and T.notices() == "", T.says("Cards") .. " " .. T.notices())
  bagId = 0 T.mark() find(6)
  T.ok("no bag to read: the counts stand", T.says("Cards") == "3 of 15" and T.notices() == "", T.says("Cards"))
end)

T.case("something to look for", function()
  stage()
  T.choose("Group", RELICS)
  T.press(ASK)
  local goal = T.says("Goal")
  T.ok("one of the missing ones", (goal == "Gold coin" or goal == "Old compass") and T.told(goal) and type(vh.store.get("goal")) == "number", goal)
  T.mark() find(1)
  T.ok("another find leaves it", T.says("Goal") == goal and not T.told("goal reached"), T.notices())
  T.mark() find(goal == "Gold coin" and 101 or 102)
  T.ok("found: goal reached", T.told("goal reached - " .. goal) and T.says("Goal") == "none" and vh.store.get("goal") == nil, T.notices())
  T.mark() find(goal == "Gold coin" and 102 or 101)
  T.ok("the group is complete", T.says("Treasures") == "complete (2)", T.says("Treasures"))
  T.mark() T.press(ASK)
  T.ok("nothing left to look for", T.told("nothing is missing") and T.says("Goal") == "none", T.notices())
  T.choose("Group", CARDS) T.press(ASK)
  goal = T.says("Goal")
  T.mark() load(function() count[tonumber(goal:match("%d+"))] = 1 end) read()
  T.ok("found while the mod was off: ticked off quietly", T.says("Goal") == "none" and T.notices() == "", goal .. ", now " .. T.says("Goal"))
end)

T.case("my finds on the map", function()
  stage()
  local on, names = {}, {}
  T.fakeVh("marker_add", function(p) on[#on + 1] = p return #on end)
  T.fakeVh("marker_name", function(id, name) names[id] = name end)
  T.fakeVh("marker_colour", function() end)
  local gone = 0
  T.fakeVh("marker_remove", function() gone = gone + 1 end)
  T.mark() T.press(SHOW)
  T.ok("none yet, and it says so", T.told("no finds noted yet") and #on == 0, T.notices())
  local f = T.need("finds")
  for i = 1, 45 do f[i] = {name = "Find " .. i, x = i, y = 0, z = 0} end
  T.mark() T.press(SHOW)
  T.ok("the newest forty", #on == 40 and names[1] == "Find 45" and on[1].x == 45 and names[40] == "Find 6" and T.told("40 finds on the map"), T.notices())
  T.mark() T.press(SHOW)
  T.ok("off again", gone == 40 and T.told("off the map"), T.notices())
  T.press(SHOW) gone = 0 T.press(FORGET)
  T.ok("forgotten: off the map too", gone == 40 and #T.need("finds") == 0 and #vh.store.get("finds") == 0 and T.says("Last find") == "-", T.says("Last find"))
  f = T.need("finds")
  for i = 1, 400 do f[i] = {name = "Find " .. i, x = i, y = 0, z = 0} end
  find(8)
  T.ok("four hundred places, the oldest goes", #f == 400 and f[1].name == "Find 2" and f[400].name == "Card 08", #f .. ", the last " .. f[#f].name)
end)

T.case("the game's list is not there yet", function()
  stage()
  reason = "reading"
  T.set("items", {}) T.set("byId", {}) T.set("sums", nil) T.set("waits", "") T.set("rounds", 0)
  T.need("ask")()
  T.ok("the page says so and counts nothing", T.says("Everything") == "reading ..." and T.get("waits") == "reading" and T.row("Group") == nil, T.says("Everything"))
  T.ok("my finds are there all the same", T.says("Goal") == "none" and T.row(SHOW) ~= nil)
  reason = "the list is broken" T.wait(2300)
  T.ok("another reason", T.get("waits") == "the list is broken" and T.says("Everything") == "-", T.says("Everything"))
  goods, reason = {}, nil T.wait(2300)
  T.ok("a list without names", T.get("waits"):find("no names", 1, true) and T.says("Everything") == "-", T.get("waits"))
  add(5, "cards", "Card 05", 1) T.wait(2300) read()
  T.ok("it asks again by itself", T.says("Cards") == "complete (1)" and T.notices() == "", T.says("Cards") .. " " .. T.notices())
end)

T.case("the game speaks another language, or knows more names", function()
  stage()
  find(5)
  T.choose("Group", RELICS) T.press(ASK)
  local goal = T.need("goal")
  goods.finds = {} add(102, "finds", "Alter Kompass", 0) add(101, "finds", "Goldstueck", 0) add(103, "finds", "Muschel", 1)
  for _, g in ipairs(goods.cards) do g.name = g.name:gsub("Card", "Karte") end
  T.mark() T.emit("goods_changed", {}) T.wait(100)
  T.ok("what was counted stays", T.says("Cards") == "3 of 15", T.says("Cards"))
  T.ok("the goal is the same thing", T.need("goal") == goal and T.says("Goal") == (goal == 101 and "Goldstueck" or "Alter Kompass"), T.says("Goal"))
  T.ok("a find too", T.says("Last find") == "Karte 05", T.says("Last find"))
  T.wait(1500)
  T.ok("the new one is counted, not told", T.says("Treasures") == "1 of 3" and T.notices() == "", T.says("Treasures") .. " " .. T.notices())
  reason = "reading" T.emit("goods_changed", {}) T.wait(100)
  T.ok("the list goes: the one it has stays", T.says("Treasures") == "1 of 3", T.says("Treasures"))
end)

T.case("what an older version saved", function()
  stage()
  vh.store.set("goal", "Old compass") T.set("goal", "Old compass")
  T.ok("the name is shown until the list is there", T.says("Goal") == "Old compass", T.says("Goal"))
  T.need("ask")()
  T.ok("a goal by its name is found again", T.need("goal") == 102 and vh.store.get("goal") == 102 and T.says("Goal") == "Old compass", T.says("Goal"))
  -- the words of one thing come late: the first list is out without them, a later one has them
  local whole = goods.finds
  goods.finds = {whole[1]}
  vh.store.set("goal", "Old compass") T.set("goal", "Old compass") T.set("nameTill", nil)
  T.emit("goods_changed", {}) T.wait(300)
  T.ok("its name is not there yet: kept", T.get("goal") == "Old compass" and vh.store.get("goal") == "Old compass" and T.says("Goal") == "Old compass", T.says("Goal"))
  goods.finds = whole
  T.emit("goods_changed", {}) T.wait(300)
  T.ok("found in the list that has it", T.get("goal") == 102 and vh.store.get("goal") == 102, tostring(T.get("goal")))
  vh.store.set("goal", "No such thing") T.set("goal", "No such thing") T.set("nameTill", nil) T.need("ask")()
  local till = T.get("nameTill")
  T.need("ask")()
  T.ok("the wait counts from the first list", till and till > vh.ticks() + 500000 and T.get("nameTill") == till, tostring(till))
  T.set("nameTill", vh.ticks()) T.wait(300)
  T.ok("a name nobody has is dropped in the end", T.get("goal") == nil and vh.store.get("goal") == nil and T.says("Goal") == "none", T.says("Goal"))
  vh.store.set("goal", true) T.set("goal", true) T.need("ask")()
  T.ok("what is neither a name nor a number goes at once", T.get("goal") == nil and vh.store.get("goal") == nil, tostring(T.get("goal")))
  local f = T.need("finds")
  f[1] = {name = "Heron, first series", x = 1, y = 2, z = 3}
  T.ok("a find without its number keeps its name", T.says("Last find") == "Heron, first series", T.says("Last find"))
end)

T.case("once had stays ticked: after a sale, and after a load", function()
  stage()
  T.ok("ever had: what is in the bag", T.says("Ever had") == "3 of 18", T.says("Ever had"))
  find(5) T.mark() count[5] = 0 T.wait(1200)
  T.ok("sold: the bag has one less, the list does not ask for it", T.says("Cards") == "2 of 15" and T.says("Ever had") == "4 of 18" and T.row("Next names") == nil, T.says("Cards") .. ", " .. T.says("Ever had"))
  local _, v = T.sent("collection")
  T.ok("the other mods hear it", v and v.have == 4 and v.all == 18 and v.full == 1, vh.json.encode(v))
  T.toggle("What I once had is not missing", false)
  T.ok("switched off: it is missing again", T.row("Next names (1 of 2)") ~= nil)
  T.toggle("What I once had is not missing", true)
  load(function() for id = 1, 15 do count[id] = 0 end end) read()
  T.ok("after a load with an empty bag as well", T.says("Cards") == "0 of 15" and T.says("Ever had") == "4 of 18" and #vh.store.get("had") == 4, T.says("Ever had"))
  T.press("Forget what I once had") read()
  T.ok("forgotten: only what is in the bag", T.says("Ever had") == "1 of 18", T.says("Ever had"))
end)

T.case("a full group: a title, and the bonus once", function()
  stage() T.purse(0, 0)
  T.ok("no title yet", T.says("Titles") == "none yet", T.says("Titles"))
  find(101) T.ok("half of it: nothing", vh.cash() == 0)
  find(102)
  T.ok("full: a title and $2,000", vh.cash() == 2000 and T.says("Titles") == "Treasure hunter" and T.told("Treasure hunter"), vh.cash() .. ", " .. T.says("Titles"))
  local times, v = T.sent("income") T.ok("told as income once", times == 1 and v.sum == 2000)
  do local c, w = T.sent("news") T.ok("and a line for the paper", c == 1 and w.kind == "people" and w.big == false and w.from == "collector", c) end
  T.shot("full-group")
  count[101] = 0 T.wait(1200) find(101)
  T.ok("sold and found again: no second bonus", vh.cash() == 2000, vh.cash())
  T.mark() load(function() for id = 1, 15 do count[id] = 1 end end) read()
  T.ok("full by a load: the title, no money, no news", T.sent("news") == 0 and vh.cash() == 2000 and T.says("Titles") == "Card player, Treasure hunter", T.says("Titles"))
  T.ok("the card series too", T.says("Full card series") == "2 of 2" and T.says("Full groups") == "3 of 5", T.says("Full card series") .. ", " .. T.says("Full groups"))
end)

T.case("where and how a find was made, and the file", function()
  stage()
  T.fakeVh("street", function() return nil, nil, "Test Beach", nil end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", 0) T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 5)
  find(5)
  local f = T.need("finds")[1]
  T.ok("part of town, day, hour, inside", f.area == "Test Beach" and f.how == "inside" and f.day and f.hour and f.date, vh.json.encode(f))
  T.ok("the page says it", T.says("Where that was"):find("^Test Beach %- %d%d:00 %- inside") ~= nil, T.says("Where that was"))
  local name, text
  T.fakeVh("write_file", function(a, b) name, text = a, b end)
  T.press("Write my finds into a file")
  T.ok("one line for each find", name == "my-finds.txt" and text:find("Card 05 | Cards | Test Beach | 11.0 | 22.0 | 3.0", 1, true) ~= nil and select(2, text:gsub("\n", "")) == 2, text)
  T.ok("its number stands at the end", text:find("| inside | 5\r\n", 1, true) ~= nil, text)
  T.need("finds")[1].name, T.need("finds")[1].hash = "Old | name", nil T.press("Write my finds into a file")
  T.ok("noted before 0.4.0: no number, and a bar in the name does not break the columns", text:find("Old / name | - | Test Beach | 11.0", 1, true) ~= nil and text:find("| inside | -\r\n", 1, true) ~= nil, text)
  T.fakeVh("write_file", function() error("disk full") end) T.mark()
  T.press("Write my finds into a file") T.ok("it cannot be written: said, not broken", T.told("could not be written"), T.notices())
end)

local S, person = T.need("S"), T.need("person")
local days = 800000
local function meet(fake)                                      -- the collector is there and talks; answers what he wants
  stage() T.purse(0, 0)
  person.close("test")
  local at, hour = {}, 12
  T.fake(COORDS, function(e) local a = at[tostring(e)] or place return {x = a.x, y = a.y, z = a.z} end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end)
  T.fakeVh("mission", function() return false end) T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = v.z}, 0 end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("take_item", function(id, n) if count[id] < n then return false, "none" end count[id] = count[id] - n return true end)
  T.fakeVh("give_item", function(id, n) count[id] = count[id] + n return true end)
  local spawn = vh.spawn_ped
  T.fakeVh("spawn_ped", function(k, p, h) local e = spawn(k, p, h) if e then at[tostring(e)] = {x = p.x, y = p.y, z = p.z} end return e end)
  local day = S.day
  days = days + 1 S.day = function() return days end
  T.later(function() S.day = day person.close("test") vh.store.set("person", nil) end)
  T.toggle("Somebody looks for one of my things each day", true)
  T.till(6000, function() return person.today() ~= nil and not person.today().done end)
  local t = person.today()
  if not t then return end
  t.fake = fake == true
  place = {x = t.at.x + 5, y = t.at.y, z = t.at.z}
  T.till(12000, function() return T.panel() ~= nil end)
  T.answer("use") T.wait(200)
  return t
end
T.case("the collector in person: off at first, then a sale", function()
  stage() T.wait(2500)
  T.ok("off: nobody comes", T.says("Looks for") == "nobody yet" and S.room() == 3, T.says("Looks for"))
  local t = meet()
  T.ok("he looks for something out of the bag", t ~= nil and (count[t.id] or 0) >= 1, t and t.id)
  if not t then return end
  T.shot("collector")
  local had, price = count[t.id], t.price
  T.answer("more") T.wait(300)
  T.ok("haggled: a quarter more or a little less", t.price == math.floor(price * 1.25) or t.price == math.floor(price * 0.85), price .. " to " .. t.price)
  T.answer("sell") T.wait(1500)
  T.ok("the thing is gone, the money is there", count[t.id] == had - 1 and vh.cash() == t.price, vh.cash() .. " of " .. t.price)
  local times = T.sent("income") T.ok("once a day", times == 1 and t.done and T.says("Looks for") == "was there today", T.says("Looks for"))
  T.wait(4500) T.ok("nobody stands there any more", S.room() == 3)
end)
T.case("the collector: a swap, a fake, and a game that does not let go", function()
  local t = meet()
  if not t then return T.fail("nobody came") end
  local other = t.other T.mark() T.answer("swap") T.wait(4000)
  T.ok("swapped: one gone, one there", count[t.other] == 1 and vh.cash() == 0 and t.done, count[t.other])
  T.wait(1500) local f = T.need("finds")
  T.ok("what he hands over is ticked, but it is no find of a place", T.need("had")[other] == true and #f == 0 and not T.told("Found:"), #f .. " places, " .. T.notices())
  t = meet() T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  local before = count[t.id] T.mark() T.answer("sell") T.wait(3500)
  T.ok("a full wallet: you keep it, and getting it back is no find either", count[t.id] == before and T.told("You keep it") and #T.need("finds") == 0 and not T.told("Found:"), T.notices())
  count[t.id] = count[t.id] + 1 T.set("given", {}) T.wait(1500) T.ok("a real find of the same thing counts as ever", #T.need("finds") == 1 and T.told("Found:"), T.notices())
  t = meet(true)
  T.answer("look") T.wait(300)
  T.ok("looked closely: a fake", T.told("The print is blurred"), T.notices())
  local before = count[t.id] T.answer("swap") T.wait(1500)
  T.ok("nothing is lost", count[t.id] == before and t.done, count[t.id])
  t = meet()
  T.fakeVh("take_item", function() return true end)
  T.answer("sell") T.wait(4500)
  T.ok("the count does not change: no money", vh.cash() == 0 and t.done and T.told("does not let go"), T.notices())
end)

-- ---------------------------------------------------------------- 0.7.0: places from friends, the search, the exhibition
local LEAD, HOT, NEXT, AGAIN, OPEN = "Lead me to the nearest missing one", "Hot and cold", "It is not here: the next one", "Read the lists again", "Show my full groups at the museum"
local trail = T.need("trail")
local function lists(files)                                    -- files: number -> text; the ones of the player are left alone
  local read = vh.read_file
  T.fakeVh("read_file", function(name) local i = name:match("^finds%-(%d)%.txt$") if i then return files[tonumber(i)] end return read(name) end)
  local function ready() return T.says("Known places") ~= "reading ..." end
  T.till(3000, ready) T.press(AGAIN) T.till(3000, ready)
end
local function quiet()                                         -- on foot, no mission, nobody wants anything
  T.fake("PED::GET_VEHICLE_PED_IS_USING", 0) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.fakeVh("mission", function() return false end)
  T.fakeVh("street", function() return nil, nil, "Test Beach", nil end)
  T.later(function() trail.stop() vh.store.delete("skip") vh.store.delete("show") trail.fetch() trail.read() end)      -- and the player's own lists again
  trail.stop() vh.store.delete("skip") vh.store.delete("show") trail.fetch()
end
local function line(id, name, x, y, z) return string.format("%s | Cards | Test Beach | %.1f | %.1f | %.1f | 2026-01-01 | 12:00 | outside%s\r\n", name, x, y, z or 3, id and " | " .. id or "") end

T.case("in the game: the real list", function()
  if #T.need("items") == 0 then T.need("ask")() end
  local all, seen, odd = T.need("items"), {}, 0
  for _, i in ipairs(all) do if seen[i.id] or #i.name < 2 or i.name:find("^0x") then odd = odd + 1 end seen[i.id] = true end
  T.game("the game's list has names, each only once", #all > 500 and odd <= 5, #all .. " names, " .. odd .. " odd, " .. tostring(T.get("waits")))
  T.set("at", 1) T.set("rounds", 0)
  local whole = T.till(40000, function() return T.need("rounds") >= 1 end)
  T.game("the whole list in about half a minute", whole, T.says("Everything"))
  local known, have, names = 0, 0, {}
  for _, i in ipairs(T.need("items")) do
    if i.known then known = known + 1 end
    if (i.found or 0) > 0 then have = have + 1; if #names < 8 then names[#names + 1] = i.name .. " x" .. i.found end end
  end
  T.game("the bag answers for every name", known > 0 and known >= #T.need("items") * 0.95, known .. " of " .. #T.need("items") .. ", " .. T.says("Everything"))
  vh.log(string.format("collector: bag %s: %d of %d in it: %s", tostring(T.get("bag")), have, #T.need("items"), table.concat(names, ", ")))
  -- a zero for everything would look the same as an empty bag: what you wear is in the same place and has to count
  local ped, worn, counted = vh.native("PLAYER::PLAYER_PED_ID"), 0, 0
  for _, id in ipairs(ped and vh.wears and vh.wears(ped) or {}) do
    worn = worn + 1
    if (vh.native(FOUND, vh.native(BAG, ped), id, false) or 0) > 0 then counted = counted + 1 end
  end
  if worn == 0 then return T.skip("the count is real: clothes you own", "no clothes could be read") end
  T.game("the count is real: clothes you own", counted > 0, counted .. " of " .. worn .. " worn pieces are in the bag (0 with borrowed clothes only)")
end)

T.case("in the game: lists, the way and the museum", function()
  T.till(5000, function() return T.says("Known places") ~= "reading ..." end)
  T.value("places out of lists", T.says("Known places")) T.value("of things missing", T.says("Of things you miss")) T.value("museum", T.says("At the museum"))
  local me = S.me() if not me then return T.skip("the way", "no player") end
  T.value("today", S.day()) T.value("mission", tostring(vh.mission())) T.value("free for a payment", tostring(S.free()))
  if T.need("rounds") == 0 then return T.skip("the way", "the bag was not read") end      -- the case before this one waits for it
  local want for _, i in ipairs(T.need("items")) do if i.known and i.found == 0 and not T.need("had")[i.id] then want = i break end end
  if not want then return T.skip("the way", "nothing is missing") end
  local at = S.pos(me) quiet() T.real("PED::GET_VEHICLE_PED_IS_USING")
  lists({line(want.id, "?", at.x + 30, at.y, at.z)})
  T.game("its number is found again after a trip through a file", T.says("Of things you miss") == "1", want.name .. ", " .. tostring(want.id))
  local car = S.car(me) T.value("driver's seat", car and tostring(vh.native("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == me) or "on foot")
  T.press(HOT) T.wait(1200) T.value("the line at 30 m", tostring(T.task("trail"))) T.game("warm", (T.task("trail") or ""):find("warm", 1, true) ~= nil, tostring(T.task("trail")))
  T.shot("hot-and-cold")
  T.press(LEAD) T.wait(500) T.value("the mark on the map", T.sent("guide_to")) T.shot("the-way")
end)

T.case("treasure maps: from the first riddle to every way it can end", function()
  local M = T.need("maps")
  local at, car, mission, chosen, day, speed = {x = 9000.0, y = 9000.0, z = 5.0}, 0, false, nil, 10, 0
  T.fake(COORDS, function() return {x = at.x, y = at.y, z = at.z} end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return car end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return speed end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day end)
  T.fakeVh("mission", function() return mission end)
  T.fakeVh("decide", function(o) chosen = o return 1 end)
  local prompt T.fakeVh("prompt", function(o) prompt = o return 1 end)
  local function clear() vh.store.delete("maps") M.close() M.fetch() end
  T.later(clear) clear() T.purse(1000, 1000)
  T.ok("five maps, three steps each, a find with three ends", #M.MAPS == 5)
  for _, m in ipairs(M.MAPS) do if #m.steps ~= 3 or not m.find or not M.ENDS[m.find.key] then T.fail("not whole", m.id) end end
  local function go(s) at = {x = s.x + 10, y = s.y, z = s.z} end
  local total = 0
  for round, how in ipairs({"back", "museum", "sell", "sell", "back"}) do
    M.buy() local m, s = M.current()
    T.ok("a map for $40", m ~= nil) if not m then return end
    if round == 1 then
      M.answer() T.ok("the hint comes before the answer", T.told("take the hint first"))
      go(s) car = vh.native("PLAYER::PLAYER_PED_ID") T.wait(3300) T.ok("not from the car", M.my().step == 1)
      car, mission = 0, true T.wait(3300) T.ok("not in a mission", M.my().step == 1) mission = false
    end
    if round == 4 then M.hint() M.answer() chosen.on_answer("yes") chosen = nil T.wait(60) T.ok("the place is shown", M.my().told == true and T.sent("guide_to") == 1) end
    for i = 1, 2 do go(m.steps[i]) T.till(5000, function() return M.my().step == i + 1 end) end
    T.ok("three steps", M.my().step == 3)
    if round == 2 then T.emit("save_loaded", {matched = true, older = false}) T.wait(60) T.ok("a load keeps the step", M.my().step == 3) end
    prompt = nil go(m.steps[3]) T.wait(1200)
    local spot = M.my().spot T.ok("a spot near the place", spot ~= nil and math.sqrt((spot.x - m.steps[3].x) ^ 2 + (spot.y - m.steps[3].y) ^ 2) <= 25)
    at = {x = spot.x, y = spot.y, z = at.z} T.till(3000, function() return prompt end)
    if round == 1 then
      local told, tell = 0, vh.task_line T.fakeVh("task_line", function(id, l) if id == "treasure" and l then told = told + 1 end return tell(id, l) end) T.wait(2000) T.fakeVh("task_line", tell)
      T.ok("the line at the top is told again before the menu takes it away", told >= 4, told .. " times in two seconds")
    end
    T.ok("hot: dig", prompt ~= nil) chosen = nil T.mark() local closed, close = 0, vh.note_close T.fakeVh("note_close", function(id) closed = closed + 1 return close(id) end) prompt.on_use() T.ok("its hint goes", closed >= 1) T.fakeVh("note_close", close) T.till(3000, function() return chosen end)
    T.ok("a decision", chosen ~= nil and #chosen.options == 3)
    if round == 4 then T.ok("the way that was shown ends with the find", T.sent("guide_off") >= 1, T.sent("guide_off")) end
    if round == 3 then
      chosen.on_answer(nil, "closed") chosen = nil T.wait(3300)
      T.ok("closed without an answer: it does not come again every second", chosen == nil and M.my().found == true and T.row("Decide about my find", "action") ~= nil)
      T.press("Decide about my find") T.till(3000, function() return chosen end) T.ok("but from the page", chosen ~= nil)
      chosen.on_answer(nil, "scene") chosen = nil T.set("askAt", vh.ticks() - 1, "=maps") T.till(3000, function() return chosen end) T.ok("and by itself a minute later", chosen ~= nil)
      local add = vh.cash_add T.fakeVh("cash_add", function() return false, "your wallet is full" end)
      T.mark() chosen.on_answer("sell") chosen = nil T.wait(2500) T.ok("a full wallet: said, kept, and not asked at once", T.told("your wallet is full") and M.my().found == true and chosen == nil, T.notices())
      T.fakeVh("cash_add", add) T.set("askAt", 0, "=maps") T.till(3000, function() return chosen end) T.ok("asked again then", chosen ~= nil)
    end
    local before = T.purse() chosen.on_answer(how) T.wait(100)
    local gain = T.purse() - before total = total + gain
    T.ok("money only for a sale", how == "sell" and gain == (round == 4 and M.ENDS[m.find.key].sell // 2 or M.ENDS[m.find.key].sell) or how ~= "sell" and gain == 0, gain)
    T.ok("done", M.current() == nil and M.my().done[m.id] == how)
    M.buy() T.ok("not the next one at once", M.current() == nil)
    day = day + 2
  end
  T.ok("each once, then none is left", M.why():find("everything", 1, true) ~= nil)
  T.value("sold for", total)
end)

T.case("lists of places: read, understood, bounded", function()
  stage() quiet()
  lists({})
  T.ok("none: it says what the file is called", T.told("The first one is called finds-1.txt") and T.says("Known places") == "0", T.notices())
  T.mark() T.press(LEAD) T.press(HOT) T.ok("and there is nothing to look for", T.told("no list yet") and T.sent("guide_to") == 0 and T.task("trail") == nil, T.notices())
  T.mark()
  lists({"# a friend's | x | y | a | b | c\r\n\r\n" .. line(5, "Karte 05", 100, 0) .. line(nil, "CARD 06", 200, 0) .. line(999, "card 07", 300, 0) .. line(1, "Card 01", 400, 0) .. line(1, "#1 Card", 450, 0) .. line(nil, "Nobody knows this", 500, 0)
           .. "nonsense\r\nCard 08 | Cards | - | here | there | 3.0\r\nCard 08 | Cards | - | 1e999 | 0 | 0\r\n" .. string.rep("x", 500) .. "\r\n",
         [3] = line(5, "Card 05", 100, 0) .. "Card 09 | Cards | - | 600.0 | 0.0 | 3.0"})
  T.ok("two lists, seven places: the same one in both counts once, a name may begin with #", T.says("Known places") == "7" and T.told("Known places: 7"), T.says("Known places"))
  T.ok("four lines are left out", T.says("Lines left out") == "4", T.says("Lines left out"))
  T.ok("by the number in another language, by the name without one or with one nobody knows; not what you have", T.says("Of things you miss") == "4", T.says("Of things you miss"))
  find(9) T.wait(200) T.ok("found: one less", T.says("Of things you miss") == "3", T.says("Of things you miss"))
  for _, g in ipairs(goods.cards) do g.name = g.name:gsub("Card", "Karte") end T.emit("goods_changed", {}) T.wait(200)
  T.ok("another language: only those with a number are known", T.says("Of things you miss") == "1", T.says("Of things you miss"))
  local much = {} for i = 1, 2100 do much[i] = line(5, "Card 05", i * 10, 0) end
  lists({table.concat(much)}) T.ok("two thousand lines of a file, no more", T.says("Known places") == "2000" and T.row("Lines left out") == nil, T.says("Known places"))
  T.ok("capitals with dots", trail.parse("\195\132PFEL|-|-|1|2|3").name == "\195\164pfel" and trail.parse("|-|-|1|2|3") == nil)
end)

T.case("what I write can be read by a friend", function()
  stage() quiet()
  place = {x = 700, y = -80.5, z = 12} find(5) find(101)
  local text T.fakeVh("write_file", function(_, b) text = b end) T.press("Write my finds into a file")
  count[5], count[101] = 0, 0 T.set("had", {}) T.wait(1200)
  lists({[5] = text})
  T.ok("both places, both missing here", T.says("Known places") == "2" and T.says("Of things you miss") == "2" and T.row("Lines left out") == nil, T.says("Known places") .. ", " .. T.says("Of things you miss"))
  T.mark() T.press(LEAD) local _, to = T.sent("guide_to")
  T.ok("and the way leads to where it was found", to and to.x == 700 and to.y == -80.5 and to.z == 12, vh.json.encode(to or {}))
end)

T.case("the way to the nearest missing one", function()
  stage() quiet()
  local marks = {} T.fakeVh("marker_add", function(p) marks[#marks + 1] = p return #marks end) T.fakeVh("marker_name", function() end) T.fakeVh("marker_colour", function() end)
  local gone = 0 T.fakeVh("marker_remove", function() gone = gone + 1 end)
  place = {x = 0, y = 0, z = 3}
  lists({line(1, "Card 01", 10, 0) .. line(6, "Card 06", 300, 0) .. line(5, "Card 05", 100, 0) .. line(5, "Card 05", 0, 200)})
  T.ok("no search: no rows for it", T.row(NEXT) == nil and T.row("End the search") == nil)
  do T.set("placesAt", -1e9, "=trail") T.mark() T.emit("places_ask", {}) T.wait(1200) local c, v = T.sent("places")
    T.ok("Map markers asks: the places of things you miss, the nearest first, by name", c == 1 and v.from == "Collector" and #v.list == 3 and v.list[1].name == "Card 05" and v.list[1].x == 100 and v.list[2].y == 200 and v.list[3].name == "Card 06", vh.json.encode(v or {}))
    T.set("placesAt", -1e9, "=trail") T.mark() find(5) T.wait(1200) c, v = T.sent("places") T.ok("found one: told again, without its places", c == 1 and #v.list == 1 and v.list[1].name == "Card 06", vh.json.encode(v or {}))
    count[5] = 0 T.set("had", {}) T.wait(1200) T.set("placesAt", -1e9, "=trail") T.mark() T.press(HOT) T.wait(100) c, v = T.sent("places")
    T.ok("hot and cold is a search without an arrow: the list is taken back", c == 1 and #v.list == 0, vh.json.encode(v or {}))
    T.mark() T.emit("places_ask", {}) T.wait(1200) T.ok("and asked again it stays empty: nothing is told", T.sent("places") == 0, T.sent("places"))
    T.set("placesAt", -1e9, "=trail") T.mark() T.press("End the search") T.wait(1200) c, v = T.sent("places") T.ok("the search is over: the places are back", c == 1 and #v.list == 3, vh.json.encode(v or {}))
    T.mark() trail.close() c, v = T.sent("places") T.ok("the mod ends: nothing of it stays in the list", c == 1 and #v.list == 0, c) T.mark() end
  T.mark() T.press(LEAD) T.wait(100)
  local n, to = T.sent("guide_to")
  T.ok("the nearest one you miss, not the one you have", n == 1 and to.name == "Card 05" and to.x == 100 and to.from == "collector" and marks[1].x == 100, vh.json.encode(to or {}))
  T.ok("it says what and where", T.told("you look for Card 05. Part of town: Test Beach") and T.says("You look for") == "Card 05", T.notices())
  T.shot("search")
  T.mark() T.press(NEXT) T.wait(100) n, to = T.sent("guide_to")
  T.ok("not here: the next place of it", n == 1 and to.y == 200 and gone == 1 and T.sent("guide_off") == 0, vh.json.encode(to or {}))
  T.mark() T.emit("guide_off", {from = "collector"}) T.wait(200) T.ok("a treasure map ends the arrow: told again", T.sent("guide_to") == 1)
  T.mark() T.emit("guide_off", {from = "pet"}) T.wait(200) T.ok("another mod's does not matter", T.sent("guide_to") == 0)
  T.mark() find(7) T.ok("another find does not end it", T.sent("guide_off") == 0 and T.says("You look for") == "Card 05")
  T.mark() find(5) T.ok("in the bag: over, with a word", T.sent("guide_off") == 1 and T.told("that was it, Card 05") and T.row("You look for") == nil and gone == 2, T.notices())
  T.mark() T.press(LEAD) n, to = T.sent("guide_to") T.ok("the next thing", n == 1 and to.name == "Card 06", vh.json.encode(to or {}))
  T.mark() T.press(NEXT) T.wait(100) T.ok("no more places: over", T.told("no more places of things you miss") and T.sent("guide_off") == 1 and T.row(NEXT) == nil, T.notices())
  trail.fetch() T.mark() T.press(HOT) T.ok("a load keeps what was left out", T.told("no more places"), T.notices())
  T.press(AGAIN) T.till(3000, function() return T.says("Known places") ~= "reading ..." end) T.mark() T.press(LEAD) T.ok("read again: it counts again", T.sent("guide_to") == 1, T.notices())
  T.mark() T.press("End the search") T.wait(100) T.ok("ended by hand", T.sent("guide_off") == 1 and T.row("End the search") == nil)
  T.fakeVh("mission", function() return true end) T.mark() T.press(LEAD) T.ok("not in a mission", T.told("not during a mission") and T.sent("guide_to") == 0, T.notices())
end)

T.case("hot and cold", function()
  stage() quiet()
  local car, driver, mission = 0, true, false
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return car end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return driver and vh.native("PLAYER::PLAYER_PED_ID") or nil end)
  T.fakeVh("mission", function() return mission end)
  place = {x = 0, y = 0, z = 3}
  lists({line(5, "Card 05", 2000, 0)})
  T.mark() T.press(HOT) T.wait(1100)
  T.ok("no arrow", T.sent("guide_to") == 0 and T.says("You look for") == "Card 05")
  do local told, tell = 0, vh.task_line T.fakeVh("task_line", function(id, l) if id == "trail" and l then told = told + 1 end return tell(id, l) end) T.wait(2000) T.fakeVh("task_line", tell)
    T.ok("the line at the top is told again before the menu takes it away", told >= 4, told .. " times in two seconds") end
  for _, v in ipairs({{0, "Not around here | ice cold"}, {1601, "Somewhere here | ice cold"}, {1851, "Somewhere here | cold"}, {1951, "Somewhere here | warm"}, {1986, "Somewhere here | hot"}}) do
    place = {x = v[1], y = 0, z = 3} T.wait(1100)
    T.ok(string.format("%d m: %s", 2000 - v[1], v[2]), T.task("trail") == v[2] .. " | Card 05", tostring(T.task("trail")))
  end
  T.shot("hot")
  place = {x = 2000, y = 0, z = 63} T.wait(1100) T.ok("right above it on a roof: cold", T.task("trail") == "Somewhere here | cold | Card 05", tostring(T.task("trail")))
  car = vh.native("PLAYER::PLAYER_PED_ID") T.wait(1100) T.ok("at the wheel: goes on", T.task("trail") ~= nil)
  driver = false T.wait(1100) T.ok("as a passenger: nothing", T.task("trail") == nil, tostring(T.task("trail")))
  car, mission = 0, true T.wait(1100) T.ok("in a mission: nothing, but not forgotten", T.task("trail") == nil and T.says("You look for") == "Card 05", tostring(T.task("trail")))
  mission = false T.wait(1100) T.ok("afterwards it is there again", T.task("trail") ~= nil)
  T.mark() find(5) T.wait(1100) T.ok("found: the line goes", T.task("trail") == nil and T.told("The search is over"), T.notices())
  T.set("had", {}) count[5] = 0 T.wait(1200) T.press(HOT) T.wait(1100) T.ok("once more", T.task("trail") ~= nil)
  T.mark() load(function() count[5] = 1 end) T.wait(2500) T.ok("a load brings it: over, with other words", T.task("trail") == nil and T.told("have had this one already"), T.notices())
end)

T.case("the exhibition: three days, one pay each, then a rest", function()
  stage() quiet() T.purse(0, 0)
  local today, real = 900000, {S.day, S.wage}
  S.day = function() return today end S.wage = function(v) return v end
  T.later(function() S.day, S.wage = real[1], real[2] end)
  T.set("full", {}) T.mark() T.press(OPEN)
  T.ok("no full group: not yet", T.told("wants a full group") and trail.show() == nil and T.says("At the museum") == "needs a full group", T.notices())
  T.set("full", {finds = 1}) T.mark() T.press(OPEN) T.wait(1200)
  T.ok("opened, and the paper has it", T.sent("news") == 1 and T.says("At the museum") == "day 1 of 3" and vh.store.get("show") ~= nil, T.says("At the museum"))
  T.ok("no money on the first day", vh.cash() == 0) T.mark() T.press(OPEN) T.ok("only one at a time", T.told("at the museum already"), T.notices())
  today = today + 1 T.mark() T.wait(2500)
  local first, n, v = vh.cash(), T.sent("income")
  T.ok("the first day: 20 to 80 people at $2", first >= 40 and first <= 160 and first % 2 == 0, first)
  T.ok("told once as a prize", n == 1 and v.from == "collector" and v.sum == first and v.kind == "prize" and T.told("visitors came"), vh.json.encode(v or {}))
  T.shot("exhibition")
  T.emit("save_loaded", {matched = true, older = false}) T.wait(1500) T.ok("a load: goes on, not paid again", vh.cash() == first and T.says("At the museum") == "day 2 of 3", T.says("At the museum"))
  today = today - 30 T.emit("save_loaded", {matched = false, older = true}) T.wait(2500)
  T.ok("a save thirty days older: as far along as before, no money", vh.cash() == first and T.says("At the museum") == "day 2 of 3", vh.cash() .. ", " .. T.says("At the museum"))
  today = today + 1 T.wait(2500) local second = vh.cash() T.ok("the second day on the new dates", second > first and second <= first + 160 and trail.show().paid == 2, second)
  local add = vh.cash_add T.fakeVh("cash_add", function() return false, "your wallet is full" end)
  today = today + 1 T.mark() T.wait(2500) T.ok("a full wallet: said once, kept for you", vh.cash() == second and trail.show().paid == 2 and T.told("your wallet is full") and T.says("At the museum") == "closing", T.says("At the museum"))
  local waits = trail.show().today
  T.fakeVh("cash_add", add) trail.fetch() T.wait(1500) T.ok("later the same visitors pay", vh.cash() == second + waits * 2 and trail.show().paid == 3, vh.cash() - second)
  T.ok("over: four days of rest", T.says("At the museum") == "again in 4 days" and T.says("Visitors so far") == string.format("%d, $%d", vh.cash() // 2, vh.cash()), T.says("At the museum") .. "; " .. T.says("Visitors so far"))
  local all = vh.cash() T.mark() T.press(OPEN) T.ok("not at once again", T.told("needs a few days"), T.notices())
  today = today + 3 T.wait(1500) T.ok("the last day of it", T.says("At the museum") == "again tomorrow", T.says("At the museum"))
  today = today + 1 T.wait(1500) T.ok("then there is room, and nothing more was paid", trail.show() == nil and T.says("At the museum") == "the museum has room for you" and vh.cash() == all, T.says("At the museum"))
  T.set("full", {cards = 1, finds = 1, reading = 1, films = 1, valuables = 1}) T.press(OPEN) S.wage = function(v) return v * 3 end
  today = today + 9 T.mark() T.wait(4500) T.ok("slept for days: three pays, each $300 at most", vh.cash() == all + 900 and T.sent("income") == 3, vh.cash() - all)
  T.ok("nothing left the bag", count[1] == 1 and count[301] == 1)
  vh.store.set("show", {from = "x", seen = {}}) trail.fetch() T.ok("a broken store: none", trail.show() == nil)
end)
T.case("once had, counted once", function()
  stage()
  local ever, had = T.need("ever"), T.need("had")
  local a, b = ever() local c, d = ever("cards")
  T.ok("of all, and of a group", a == 3 and b == 18 and c == 2 and d == 15, a .. " of " .. b .. ", " .. c .. " of " .. d)
  local walks, real = 0, ipairs local env = T.need("evers")
  T.ok("kept until something changes", env ~= nil and T.need("evers") == env and select(1, ever("films")) == 1 and T.need("evers") == env)
  find(3) a = ever() T.ok("a find counts at once", a == 4 and T.need("evers") ~= env, a)
  T.set("had", {}) a = ever() T.ok("forgotten: none", a == 0, a)
  load(function() count[1], count[4] = 0, 1 end) read() a, b = ever() T.ok("another save is counted anew", a == 4 and b == 18, a .. " of " .. b)
  local n, v = T.sent("collection") T.ok("and told to the others", n >= 1 and v.have == a and v.all == b, n)
end)

T.case("a full album, with a full wallet", function()
  stage() T.set("full", {}) T.set("ever", function() return 5, 5 end) local bank = vh.bank() T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.need("checkFull")(true) T.ok("the prize goes into the account", vh.bank() > bank, vh.bank() - bank)
end)
