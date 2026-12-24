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
  T.shot("full-group")
  count[101] = 0 T.wait(1200) find(101)
  T.ok("sold and found again: no second bonus", vh.cash() == 2000, vh.cash())
  load(function() for id = 1, 15 do count[id] = 1 end end) read()
  T.ok("full by a load: the title, no money", vh.cash() == 2000 and T.says("Titles") == "Card player, Treasure hunter", T.says("Titles"))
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
  T.answer("swap") T.wait(4000)
  T.ok("swapped: one gone, one there", count[t.other] == 1 and vh.cash() == 0 and t.done, count[t.other])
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
