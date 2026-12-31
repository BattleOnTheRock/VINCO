-- Collector: which cards, treasures, things to read, films and valuables are in your bag and which are missing, ticked off by itself,
-- with the places where you found things. It only reads (INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID).
-- What there is to find comes out of the running game (vh.goods): all of it, right for this version, in the language you play in.
-- The game also has a list of its own of what was found (COLLECTABLE::), but that one has keys of its own: in two runs on
-- 2026-12-22 it knew none of the 739 things asked for. So what you sold or handed in counts as missing here, and the pages say so.
-- That is why the mod keeps a list of its own: what you once had stays ticked. A full group gives a title and once a bonus.
-- There are no ready-made places in here: the big maps with places belong to their makers. What friends found can be read, though:
-- the file of one's own finds has the number of each thing at the end, so that it works in every language of the game.
--   person.lua   somebody at a pawn shop who wants one of your things; off at first
--   maps.lua     treasure maps: three riddles and a find at a real place (maps.txt)
--   trail.lua    lists of places from friends (finds-1.txt to finds-5.txt), the search with them, and the exhibition at the museum
-- Told every round: "collection" {have, all, full}: how many different things you once had, of how many, and how many groups are full.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing.

-- Our headings for the groups of vh.goods, in the order of the page. cfg.group is a place in ORDER.
local ORDER = {"cards", "finds", "reading", "films", "valuables"}
local HEADING = {cards = "Cards", finds = "Treasures", reading = "Things to read", films = "Films", valuables = "Valuables"}
local PER_PAGE = 12
local items = {}                                   -- {id, group, name, kind, found, known}, group by group in the game's order
local byId = {}
local waits = "reading"                            -- why there are no items: "reading", or a sentence
local finds = vh.store.get("finds", {})            -- {hash, name, x, y, z}; hash since 0.4.0
local cfg = vh.store.get("cfg", {tell = true, group = 1})
if cfg.list ~= 2 then                              -- before 0.4.0 there were six groups: things to read were in three of them
  cfg.group, cfg.list = ({1, 2, 3, 4, 3, 5})[cfg.group] or 1, 2
end
if not ORDER[cfg.group] then cfg.group = 1 end
local at, rounds, nextTick, nextAsk, pages = 1, 0, 0, 0, 1
local marks = {}
local goal = vh.store.get("goal", nil)             -- a hash; before 0.4.0 an English name
local NAMES = 600000                               -- so long, from the first list on, a goal kept by its name may wait for that name
local nameTill                                     -- until then (vh.ticks); names come with files the game loads later
local bag                                          -- the bag the counts are from: Jason and Lucia have one each
local sums                                         -- group -> {in the bag, of all}; nil: something changed, count again
local stale = false                                -- the names on the page are not the missing ones any more
local page, build
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "collector")
local had = {}                                     -- id -> true: once in a bag, of whichever character
for _, id in ipairs(vh.store.get("had", {})) do had[id] = true end
local full = vh.store.get("full", {})              -- group -> the day it was full for the first time
if type(full) ~= "table" then full = {} end
local TITLES = {cards = "Card player", finds = "Treasure hunter", reading = "Bookworm", films = "Film lover", valuables = "Magpie"}
local BONUS = 2000
local hadNew = false
local given = {}                                   -- id -> until when: the collector in person puts this into the bag, and that is no find of a place
local evers                                        -- what ever() counted: group or "all" -> {once had, of all}; nil: count again
local person, maps, trail
local function log(...) vh.log("collector: " .. string.format(...)) end

local function n(name, ...) return vh.native(name, ...) end
local function setGoal(id) goal = id; vh.store.set("goal", id) end

local function count(group)  -- in the bag, of all the bag can be asked for
  if not sums then
    sums = {}
    for _, g in ipairs(ORDER) do sums[g] = {0, 0} end
    for _, i in ipairs(items) do
      local s = sums[i.group]
      if i.known then s[2] = s[2] + 1; if (i.found or 0) > 0 then s[1] = s[1] + 1 end end
    end
  end
  return sums[group][1], sums[group][2]
end

local function ever(group)                         -- once had, of all; group nil: everything
  -- Counted once for all groups and kept until something changes: the page asks for seven of these numbers twice a second, and each was a
  -- walk through the whole list (739 things in the game).
  if not evers or evers.had ~= had or evers.items ~= items then
    evers = {had = had, items = items, all = {0, 0}}
    for _, g in ipairs(ORDER) do evers[g] = {0, 0} end
    for _, i in ipairs(items) do
      local s = i.known and evers[i.group]
      if s then
        s[2], evers.all[2] = s[2] + 1, evers.all[2] + 1
        if had[i.id] then s[1], evers.all[1] = s[1] + 1, evers.all[1] + 1 end
      end
    end
  end
  local s = evers[group or "all"] or {0, 0}
  return s[1], s[2]
end
local function setsDone()                          -- the subjects of the cards, each a small album
  local all, order = {}, {}
  for _, i in ipairs(items) do
    if i.known and i.group == "cards" and i.kind ~= "" then
      if not all[i.kind] then all[i.kind] = {0, 0}; order[#order + 1] = i.kind end
      local s = all[i.kind]
      s[2] = s[2] + 1
      if had[i.id] then s[1] = s[1] + 1 end
    end
  end
  local done = 0
  for _, k in ipairs(order) do if all[k][1] == all[k][2] then done = done + 1 end end
  return done, #order
end
local function groupsFull()
  local k = 0
  for _, g in ipairs(ORDER) do local a, b = ever(g); if b > 0 and a == b then k = k + 1 end end
  return k
end
local function tellAll() local a, b = ever(); if b > 0 then vh.emit("collection", {have = a, all = b, full = groupsFull()}) end end
local function checkFull(paid)                     -- paid: a find of now made it full; what was full before gives the title only
  for _, g in ipairs(ORDER) do
    local a, b = ever(g)
    if b > 1 and a == b and not full[g] then
      full[g] = S.day()
      vh.store.set("full", full)
      log("%s are full: %d", g, b)
      if paid then
        local sum = S.wage(BONUS)
        local ok, why = vh.cash_add(sum)
        if not ok then ok, why = vh.bank_add(sum) end      -- a full wallet
        if ok then vh.emit("income", {from = "collector", what = "Full album", sum = sum, kind = "prize"}) else log("not paid: %s", why) end
        vh.note{kind = "receipt", title = HEADING[g], text = "Complete. They call you: " .. TITLES[g], amount = ok and "$" .. sum or nil, seconds = 12}
        S.news("Somebody in town has a whole collection together, down to the last piece", {kind = "people", big = groupsFull() == #ORDER})
      end
    end
  end
end
local function titles()
  local out = {}
  for _, g in ipairs(ORDER) do if full[g] then out[#out + 1] = vh.translate(TITLES[g]) end end
  return #out == 0 and "none yet" or table.concat(out, ", ")
end

-- The game's list as it is now. Read anew when more names came or the language changed: what was counted stays.
local function ask()
  local new, ids, why = {}, {}, nil
  if not vh.goods then why = "This menu cannot read the game's list" end
  for _, group in ipairs(why and {} or ORDER) do
    local list, reason = vh.goods(group)
    if not list then why = reason or "reading" break end
    for _, g in ipairs(list) do
      local was = byId[g.hash] or {}
      local i = {id = g.hash, group = group, name = g.name, kind = g.kind or "", found = was.found, known = was.known}
      if not ids[i.id] then new[#new + 1], ids[i.id] = i, i end
    end
  end
  if why or #new == 0 then                         -- the list we have is better than none
    why = why or "The game has no names for its things right now"
    if #items == 0 and why ~= waits then waits = why; build() end
    return
  end
  items, byId, sums, at = new, ids, nil, 1
  if trail then trail.renamed() end
  if type(goal) == "string" then                   -- kept by its name: looked up in each list until one has it
    nameTill = nameTill or vh.ticks() + NAMES
    for _, i in ipairs(items) do if i.name == goal then setGoal(i.id) break end end
  elseif type(goal) ~= "number" and goal ~= nil then setGoal(nil) end
  build()
end

local function hide()
  for _, m in ipairs(marks) do vh.marker_remove(m) end
  marks = {}
end
local function called(f) return f.hash and byId[f.hash] and byId[f.hash].name or f.name end  -- a find, in the words of today
local function showFinds()
  if #marks > 0 then hide(); return vh.notify("Collector: finds off the map") end
  if #finds == 0 then return vh.notify("Collector: no finds noted yet - they are noted from now on") end
  for i = #finds, math.max(1, #finds - 39), -1 do   -- the newest 40
    local f = finds[i]
    local m = vh.marker_add({x = f.x, y = f.y, z = f.z}, "friendly")
    if m then vh.marker_name(m, called(f)); vh.marker_colour(m, "gold"); marks[#marks + 1] = m end
  end
  vh.notify("Collector: " .. #marks .. " finds on the map")
end
local function found(i)
  local ped = n("PLAYER::PLAYER_PED_ID")
  local p = ped and n("ENTITY::GET_ENTITY_COORDS", ped, true)
  if p then
    local how = S.car(ped) and "in a car" or n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) ~= 0 and "inside" or "outside"
    finds[#finds + 1] = {hash = i.id, name = i.name, x = p.x, y = p.y, z = p.z, day = S.day(), hour = S.hour(), area = S.area(p), how = how,
                         date = string.format("%04d-%02d-%02d", (n("CLOCK::GET_CLOCK_YEAR") or 0) + ((n("CLOCK::GET_CLOCK_YEAR") or 2000) < 2000 and 56 or 0), (n("CLOCK::GET_CLOCK_MONTH") or 0) + 1, n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 1)}
    if #finds > 400 then table.remove(finds, 1) end
    vh.store.set("finds", finds)
  end
  local have, all = count(i.group)
  if goal == i.id then setGoal(nil); vh.notify("Collector: goal reached - " .. i.name .. "!") end
  if cfg.tell then vh.notify(string.format("Found: %s (%s %d of %d)", i.name, HEADING[i.group], have, all)) end
  trail.found(i.id)
  checkFull(true)
  tellAll()
  build()
end
local function writeFinds()                        -- a text file to read or to give away: only your own finds
  if #finds == 0 then return vh.notify("Collector: no finds noted yet - they are noted from now on") end
  local out = {"# My finds. Name | group | part of town | x | y | z | date in the game | hour | where | number of the thing"}
  local function plain(text) return (tostring(text):gsub("[|%c]", "/")) end      -- the bar parts the columns
  for _, f in ipairs(finds) do
    local i, id = byId[f.hash], math.tointeger(f.hash)
    out[#out + 1] = string.format("%s | %s | %s | %.1f | %.1f | %.1f | %s | %s | %s | %s", plain(called(f)), i and HEADING[i.group] or "-", plain(f.area or "-"), f.x, f.y, f.z, f.date or "-", f.hour and string.format("%02d:00", f.hour) or "-", f.how or "-", id and string.format("%d", id) or "-")
  end
  local ok, why = pcall(vh.write_file, "my-finds.txt", table.concat(out, "\r\n") .. "\r\n")
  if not ok then log("not written: %s", why) return vh.notify("Collector: the file could not be written") end
  vh.notify("Collector: " .. #finds .. " finds are in my-finds.txt, in the folder of the mod")
end

local function afresh()  -- another save or the other character has other things: read afresh, tell nothing
  for _, i in ipairs(items) do i.found, i.known = nil, nil end
  at, rounds, sums, evers = 1, 0, nil, nil
end
-- Three things a step, ten steps a second: the whole list in about half a minute, never more than a few reads a frame.
vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end
  nextTick = now + 100
  if #items == 0 then
    if now >= nextAsk then nextAsk = now + 2000; ask() end
    return
  end
  if nameTill and now >= nameTill then             -- no list had the name: such a thing is not in this game, or it has another name now
    nameTill = nil
    if type(goal) == "string" then setGoal(nil) end
  end
  local ped = n("PLAYER::PLAYER_PED_ID")
  if not ped or n("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") then return end
  local inv = n("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", ped)
  if not inv or inv == 0 or inv == -1 then return end
  if inv ~= bag then                               -- the other character's bag: read afresh, tell nothing
    if bag then afresh() end
    bag = inv
  end
  for _ = 1, 3 do
    local i = items[at]
    local c = n("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", inv, i.id, false)
    local known, before = c ~= nil and c >= 0, i.found
    if known ~= i.known then i.known, sums, evers, stale = known, nil, nil, true end
    if known then
      i.found = c
      if c > 0 and not had[i.id] then had[i.id], hadNew, stale, evers = true, true, true, nil end
      if ((before or 0) > 0) ~= (c > 0) then sums, stale = nil, true end
      if before and c > before and c - before <= 5 then   -- a load jumps many at once: not a find
        if (given[i.id] or 0) > now then                 -- handed over at the pawn shop: ticked, but no place of a find. It was noted as one, with "Found"
          given[i.id] = nil
          trail.found(i.id) checkFull(true) tellAll() build()
        else found(i) end
      end
      if c > 0 and goal == i.id then setGoal(nil) end    -- found while the mod was off
    end
    at = at + 1
    if at > #items then
      at, rounds = 1, rounds + 1
      if hadNew then
        hadNew = false
        local list = {}
        for id in pairs(had) do list[#list + 1] = id end
        table.sort(list)
        vh.store.set("had", list)
      end
      checkFull(false)
      tellAll()
      if rounds == 1 or stale then build() end
      break
    end
  end
end)
vh.on("player_spawned", function() afresh() if person then person.close("the game was loaded", "stay") end end)
vh.on("save_loaded", function() if maps then maps.close() maps.fetch() trail.fetch() build() end end)
vh.on_stop(function() if person then person.close("the mod is off") end if maps then maps.close() vh.emit("guide_off", {from = "collector"}) end if trail then trail.close() end end)
person = load(vh.read_file("person.lua"), "=person")()(vh, S, {
  count = function(id) local c = bag and n("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", bag, id, false) return c and c >= 0 and c or nil end,
  have = function() local out = {} for _, i in ipairs(items) do if (i.found or 0) > 0 then out[#out + 1] = i end end return out end,
  missing = function() local out = {} for _, i in ipairs(items) do if i.known and i.found == 0 and not had[i.id] then out[#out + 1] = i end end return out end,
  name = function(id) return byId[id] and byId[id].name or "?" end,
  given = function(id) if id then given[id] = vh.ticks() + 120000 end end,
  log = log, build = function() build() end})
maps = load(vh.read_file("maps.lua"), "=maps")()(vh, S, {log = log, build = function() build() end})
trail = load(vh.read_file("trail.lua"), "=trail")()(vh, S, {log = log, build = function() build() end,
  items = function() return items end, name = function(id) return byId[id] and byId[id].name end, ready = function() return rounds > 0 end,
  state = function(id) local i = byId[id] if not i or i.known == nil then return nil end return i.known and i.found == 0 and not had[id] end,
  full = function() local k = 0 for _, g in ipairs(ORDER) do if full[g] then k = k + 1 end end return k end})
vh.every(1000, function() if not vh.paused() then maps.tick() trail.tick() end end)
vh.every(400, function() if not vh.paused() then maps.again() trail.again() end end)      -- their lines at the top stay without a flicker
vh.every(2000, function() if cfg.person and rounds > 0 and not vh.paused() then person.tick() end end)
vh.on("goods_changed", function() ask() end)       -- more names came, or the game speaks another language

page = vh.page("Collector")
build = function()
  stale = false
  page:clear()
  page:section("In your bag")
  page:status("Everything", function()
    if #items == 0 then return waits == "reading" and "reading ..." or "-" end
    local a, b = 0, 0
    for _, g in ipairs(ORDER) do local h, k = count(g); a, b = a + h, b + k end
    return rounds == 0 and "reading ..." or b > 0 and string.format("%d of %d (%d %%)", a, b, math.floor(100 * a / b)) or "the game does not show your bag"
  end)
  if #items == 0 then page:info(waits == "reading" and "The game's list is being read" or waits)
  else
    if rounds == 0 then page:info("Reading your bag, half a minute after a load ...") end
    for _, g in ipairs(ORDER) do
      page:status(HEADING[g], function()
        local have, all = count(g)
        return all == 0 and "-" or have == all and string.format("complete (%d)", all) or string.format("%d of %d", have, all)
      end)
    end
    page:section("Once had")
    page:status("Ever had", function() local a, b = ever() return rounds == 0 and "reading ..." or b == 0 and "-" or string.format("%d of %d", a, b) end)
    page:help("What you once had stays ticked, sold or not.")
    page:status("Full groups", function() return string.format("%d of %d", groupsFull(), #ORDER) end)
    if select(2, setsDone()) > 0 then page:status("Full card series", function() return string.format("%d of %d", setsDone()) end) end
    page:status("Titles", titles)
    page:section("What is missing")
    local names, group = {}, ORDER[cfg.group]
    for k, g in ipairs(ORDER) do names[k] = HEADING[g] end
    page:choice("Group", names, cfg.group, function(i) cfg.group = i; pages = 1; vh.store.set("cfg", cfg); build() end)
    local missing = {}
    for _, i in ipairs(items) do if i.group == group and i.known and i.found == 0 and not (cfg.once ~= false and had[i.id]) then missing[#missing + 1] = i end end
    local last = math.max(1, math.ceil(#missing / PER_PAGE))
    if pages > last then pages = 1 end
    page:action("Give me something to look for", function()
      if #missing == 0 then return vh.notify("Collector: nothing is missing here") end
      local one = missing[math.random(#missing)]
      setGoal(one.id)
      vh.notify("Collector: today you look for \"" .. one.name .. "\"")
    end)
    page:help("Picks one missing name of this group as your goal; it is ticked off when you find it.")
    if last > 1 then page:action(string.format("Next names (%d of %d)", pages, last), function() pages = pages % last + 1; build() end) end
    if #missing == 0 then
      local _, all = count(group)
      page:info(rounds == 0 and "..." or all > 0 and "Nothing: this group is complete" or "The game does not show this group")
    end
    local subject = ""                             -- of a card: a heading above its names
    for k = (pages - 1) * PER_PAGE + 1, math.min(#missing, pages * PER_PAGE) do
      local i = missing[k]
      if i.kind ~= subject then subject = i.kind; if subject ~= "" then page:section(subject) end end
      page:info(i.name)
    end
  end
  maps.page(page)
  trail.page(page)
  page:section("My finds")
  page:status("Goal", function() return goal == nil and "none" or byId[goal] and byId[goal].name or type(goal) == "string" and goal or "-" end)
  page:status("Last find", function() return #finds > 0 and called(finds[#finds]) or "-" end)
  page:action("Show my finds on the map / hide them", showFinds)
  page:status("Where that was", function()
    local f = finds[#finds]
    if not f or not f.area then return "-" end
    return string.format("%s - %s - %s", vh.translate(f.area), string.format("%02d:00", f.hour or 0), vh.translate(f.how or "outside"))
  end)
  page:action("Write my finds into a file", writeFinds)
  page:help("my-finds.txt in the folder of the mod: names and places of your own finds, to read or to share.")
  page:toggle("What I once had is not missing", cfg.once ~= false, function(v) cfg.once = v; vh.store.set("cfg", cfg) build() end)
  page:toggle("Tell me when something is ticked off", cfg.tell, function(v) cfg.tell = v; vh.store.set("cfg", cfg) end)
  page:action("Forget my noted places", function() hide(); finds = {}; vh.store.set("finds", finds); vh.notify("Collector: places forgotten") end)
  page:action("Forget what I once had", function() had, full = {}, {}; vh.store.set("had", had); vh.store.set("full", full); afresh(); build(); vh.notify("Collector: starts anew with what is in your bag") end)
  page:section("The collector in person")
  page:toggle("Somebody looks for one of my things each day", cfg.person == true, function(v) cfg.person = v; vh.store.set("cfg", cfg) if not v then person.close("switched off") end end)
  page:help("In testing. Somebody waits at a pawn shop from 9 to 20: sell, haggle or swap. This takes things out of your bag.")
  page:status("Looks for", person.text)
  page:action("Show me the way", person.way)
  page:info("The numbers above count what is in the bag of the character you play.")
  page:info("Without the collector in person the mod only reads: it knows no places of finds and changes nothing in your save. In testing.")
end
ask()
if #items == 0 then build() end
