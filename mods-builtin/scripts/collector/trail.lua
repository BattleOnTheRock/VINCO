-- Collector, places from friends and the exhibition at the museum.
--   lists        finds-1.txt to finds-5.txt in the folder of the mod: somebody's my-finds.txt with another name (the mod writes that file
--                itself). We ship none, because the big maps with places belong to their makers. A line counts by the number of the thing,
--                so that a list works between languages, and by its name when it has no number or one this game does not know. Read once
--                at the start and on the button, one file a tick. A line that cannot be read is left out and counted
--   search       the way to the nearest place of something you miss, or hot and cold: no arrow, only four words by the distance.
--   Map markers  the 24 nearest places of things you miss stand in its list of places ("places_ask" -> "places", from "Collector").
--                Not while you play hot and cold, which is a search without an arrow
--                What is not there any more is left out until the lists are read again
--   exhibition   what makes a group full can be shown for three days of the game. The museum pays when a day is over: a day is paid by its
--                number and not by its date, so a load of an older save moves the exhibition and never pays a day twice.
--                Nothing leaves the bag
return function(vh, S, H)      -- H: log(...), build(), name(id) or nil, items(), state(id) true: missing, false: not, nil: not known yet, ready(), full() groups
  local M = {}
  local FILES, LINES, LONG, FAR = 5, 2000, 400, 50000     -- files, lines of each, letters of a line, metres from the middle of the map
  local places, lists, bad, reading = {}, 0, 0, false      -- places: {hash, name, x, y, z, key, id}
  local named = false                                      -- the ids are those of the list of things as it is now
  local skip = {}                                          -- list of keys: "it is not here"
  local mode, target, mark                                 -- mode: "lead", "hot" or nil
  local line                                               -- the line at the top as it was told last

  local tellSoon = false                                   -- Map markers gets the places anew (below), with the next tick
  local function soon() tellSoon = true end                -- something changed: with ten thousand places not more often than every five seconds

  local function busy() return vh.has("mission") and vh.mission() == true end
  local function away(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end      -- heights count: a thing can lie on a roof
  local function fold(text) return (text:lower():gsub("\195([\128-\158])", function(c) return c == "\151" and "\195\151" or "\195" .. string.char(c:byte() + 32) end)) end

  -- ---------------------------------------------------------------- the lists
  local function parse(line)                       -- one line as writeFinds() in main.lua writes it; nil: not one of those
    if #line > LONG then return end
    local f = {}
    for part in (line .. "|"):gmatch("([^|]*)|") do f[#f + 1] = part:match("^%s*(.-)%s*$") end
    local x, y, z = tonumber(f[4] or ""), tonumber(f[5] or ""), tonumber(f[6] or "")
    if f[1] == "" or not (x and y and z) or not (math.abs(x) < FAR and math.abs(y) < FAR and math.abs(z) < FAR) then return end
    local hash = tonumber(f[10] or "")
    return {hash = hash and math.tointeger(hash) or nil, name = fold(f[1]), x = x + 0.0, y = y + 0.0, z = z + 0.0}
  end
  M.parse = parse
  local function readOne(i, seen)
    local text, why = vh.read_file("finds-" .. i .. ".txt")
    if not text then if why then H.log("finds-%d.txt: %s", i, why) end return end
    local lines, good, wrong = 0, 0, 0
    for line in text:gmatch("[^\r\n]+") do
      if line:find("%S") then
        lines = lines + 1
        if lines > LINES then break end
        local p = parse(line)
        if p then
          good = good + 1
          p.key = string.format("%s@%d,%d,%d", p.hash or p.name, p.x // 5, p.y // 5, p.z // 5)      -- the same place in two lists counts once
          if not seen[p.key] then seen[p.key] = true; places[#places + 1] = p end
        elseif not line:find("^%s*#") then wrong = wrong + 1 end      -- a note begins with #, but a name may do so too
      end
    end
    lists, bad = lists + 1, bad + wrong
    H.log("finds-%d.txt: %d places, %d lines left out%s", i, good, wrong, lines > LINES and ", too long: the rest is not read" or "")
  end
  function M.read(asked)                           -- asked: the player pressed the button
    if reading then return end
    reading = true
    if asked then skip = {}; vh.store.set("skip", nil) end
    vh.after(0, function()
      places, lists, bad, named = {}, 0, 0, false
      local seen = {}
      for i = 1, FILES do readOne(i, seen); vh.wait(0) end
      reading = false
      soon()
      if asked then
        vh.notify(lists == 0 and "Collector: no list in the folder of the mod. The first one is called finds-1.txt" or string.format("Collector: the lists are read. Known places: %d", #places))
      end
      H.build()
    end)
  end
  function M.renamed() named = false end           -- the game's list of things is another one, or in another language
  local function resolve()
    if named then return end
    named = true
    local byName = {}
    for _, i in ipairs(H.items()) do local k = fold(i.name); byName[k] = byName[k] or i.id end
    for _, p in ipairs(places) do p.id = p.hash and H.name(p.hash) and p.hash or byName[p.name] end
  end
  local counted, countedAt = 0, nil
  local function missing()                         -- places of things you miss; the page asks twice a second, counted every five
    if countedAt and vh.ticks() - countedAt < 5000 then return counted end
    resolve()
    counted, countedAt = 0, vh.ticks()
    for _, p in ipairs(places) do if p.id and H.state(p.id) then counted = counted + 1 end end
    return counted
  end

  -- ---------------------------------------------------------------- for Map markers: the nearest places of things you miss
  local toldPlaces, placesAt = 0, -1e9
  local function tellPlaces()
    local list, me = {}, S.me()
    if me and mode ~= "hot" and not reading and #places > 0 and H.ready() then
      resolve()
      local at, out, near = S.pos(me), {}, {}
      for _, k in ipairs(skip) do out[k] = true end
      for _, p in ipairs(places) do if p.id and not out[p.key] and H.state(p.id) then near[#near + 1] = {p = p, d = away(p, at)} end end
      table.sort(near, function(a, b) return a.d < b.d end)
      for i = 1, math.min(24, #near) do local p = near[i].p list[i] = {name = H.name(p.id) or "?", x = p.x, y = p.y, z = p.z} end
    end
    placesAt, tellSoon = vh.ticks(), false
    if #list == 0 and toldPlaces == 0 then return end      -- nothing to tell, and nothing to take back
    toldPlaces = #list
    vh.emit("places", {from = "Collector", list = list})
  end
  M.tellPlaces = tellPlaces
  vh.on("places_ask", soon)

  -- ---------------------------------------------------------------- the search
  local function drop()                            -- everything of the search goes
    if mode == "lead" then mode = nil; vh.emit("guide_off", {from = "collector"}) end
    if mark then vh.marker_remove(mark); mark = nil end
    line = nil
    vh.task_line("trail")
    if mode == "hot" then soon() end                -- hot and cold is over: the places may stand in the list again
    mode, target = nil, nil
  end
  function M.again() if line then vh.task_line("trail", line) end end      -- between two ticks, as in maps.lua
  local function nearest(at)
    resolve()
    local out = {}
    for _, k in ipairs(skip) do out[k] = true end
    local best, bestD
    for _, p in ipairs(places) do
      if p.id and not out[p.key] and H.state(p.id) then
        local d = away(p, at)
        if not bestD or d < bestD then best, bestD = p, d end
      end
    end
    return best
  end
  local function guide() vh.emit("guide_to", {name = H.name(target.id) or "?", x = target.x, y = target.y, z = target.z, from = "collector"}) end
  function M.start(how)
    if reading then return vh.notify("Collector: the lists are still being read") end
    if #places == 0 then return vh.notify("Collector: no list yet. Put a friend's my-finds.txt into the folder of the mod and call it finds-1.txt") end
    if not H.ready() then return vh.notify("Collector: your bag is still being read") end
    if busy() then return vh.notify("Collector: not during a mission. Come back afterwards") end
    local me = S.me()
    if not me then return end
    local to = nearest(S.pos(me))
    if not to then
      drop()
      vh.notify("Collector: your lists have no more places of things you miss")
      return H.build()
    end
    if mode ~= how then drop() end
    if mark then vh.marker_remove(mark); mark = nil end
    mode, target = how, to
    if how == "hot" then tellPlaces() end           -- no arrow means no list either
    if how == "lead" then                          -- the mark on the map is for those who play without Map markers
      mark = vh.marker_add({x = to.x, y = to.y, z = to.z}, "friendly")
      if mark then vh.marker_name(mark, H.name(to.id)); vh.marker_colour(mark, "gold") end
      guide()
    end
    vh.notify(string.format("Collector: you look for %s. Part of town: %s", H.name(to.id), vh.translate(S.area(to))))
    H.log("search, %s: %s at %.0f, %.0f, %.0f", how, H.name(to.id), to.x, to.y, to.z)
    H.build()
  end
  function M.next()
    if not target then return vh.notify("Collector: you are not looking for anything") end
    skip[#skip + 1] = target.key
    if #skip > 300 then table.remove(skip, 1) end
    vh.store.set("skip", skip)
    M.start(mode)
  end
  function M.stop() drop() H.build() end
  function M.close()                               -- the mod ends: nothing of it stays in the list of Map markers
    drop()
    if toldPlaces > 0 then toldPlaces = 0 vh.emit("places", {from = "Collector", list = {}}) end
  end
  function M.found(id)                             -- main.lua: this went into the bag just now
    countedAt = nil
    soon()
    if not target or target.id ~= id then return end
    drop()
    vh.notify(string.format("Collector: that was it, %s. The search is over", H.name(id) or "?"))
  end
  function M.warmth(d) return d <= 15 and "hot" or d <= 50 and "warm" or d <= 150 and "cold" or "ice cold" end
  local function search()                          -- once a second
    local is = H.state(target.id)
    if is == false then                            -- it came without a find: a load, or the other one of the two has it
      drop()
      vh.notify("Collector: you have had this one already. The search is over")
      return H.build()
    end
    if mode ~= "hot" then return end
    local me = S.me()
    local car = me and S.car(me)
    if not me or busy() or not S.alive(me) or car and vh.native("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) ~= me then line = nil return vh.task_line("trail") end
    local d = away(S.pos(me), target)
    line = {left = d > 400 and "Not around here" or "Somewhere here", mid = M.warmth(d), right = H.name(target.id)}
    vh.task_line("trail", line)
  end
  -- A step of a treasure map ends every arrow of this mod: ours is told again.
  vh.on("guide_off", function(_, v) if mode == "lead" and type(v) == "table" and v.from == "collector" then guide() end end)

  -- ---------------------------------------------------------------- the exhibition
  local DAYS, REST, TICKET, MOST = 3, 4, 2, 300
  local show                                       -- {from, seen, groups, paid, people, sum, today}: day of the opening, last day seen, days paid, visitors not paid yet
  local again, told = 0, false                     -- the next try after a payment that did not work
  local function keep() vh.store.set("show", show) end
  function M.fetch()                               -- at the start and after a load
    drop()
    skip = vh.store.get("skip", nil)
    if type(skip) ~= "table" then skip = {} end
    local v = vh.store.get("show", nil)
    show, again, told = nil, 0, false
    if type(v) ~= "table" or not tonumber(v.from) or not tonumber(v.seen) then return end
    local function whole(x, low, high) return math.max(low, math.min(high, math.floor(tonumber(x) or low))) end
    show = {from = whole(v.from, 0, 1e7), seen = whole(v.seen, 0, 1e7), groups = whole(v.groups, 1, 5), paid = whole(v.paid, 0, DAYS), people = whole(v.people, 0, 1e6),
            sum = whole(v.sum, 0, 1e6), today = tonumber(v.today) and whole(v.today, 1, 400) or nil}
    show.from = math.min(show.from, show.seen)
  end
  function M.show() return show end
  local function gone() return math.max(S.day(), show.seen) - show.from end      -- days since the opening, for the page
  local function settle()                          -- once a second while there is an exhibition, or a rest after it
    if not S.free() then return end
    local today = S.day()
    if today < show.seen then show.from = show.from - (show.seen - today) end      -- an older save: as far along as before, on other dates
    if today ~= show.seen then show.seen = today; keep() end
    if show.paid >= DAYS then
      if today - show.from >= DAYS + REST then show = nil; keep(); H.build() end
      return
    end
    if today - show.from <= show.paid or vh.ticks() < again then return end
    if not show.today then
      show.today = 0
      for _ = 1, show.groups do show.today = show.today + math.random(20, 80) end
      keep()
    end
    local people, sum = show.today, math.min(MOST, S.wage(show.today * TICKET))
    local ok, why = vh.cash_add(sum)
    if not ok then                                 -- the museum keeps it for you: asked again in a minute
      again = vh.ticks() + 60000
      if not told then told = true; H.log("not paid: %s", why); vh.notify("Collector: " .. (why or "your wallet is full")) end
      return
    end
    show.paid, show.people, show.sum, show.today, told = show.paid + 1, show.people + people, show.sum + sum, nil, false
    keep()
    vh.emit("income", {from = "collector", what = "Exhibition", sum = sum, kind = "prize"})
    vh.note{kind = "receipt", title = "Exhibition", amount = "+$" .. sum, seconds = 10,
            text = string.format(show.paid == DAYS and "%d visitors came on the last day. The museum thanks you." or "%d visitors came to see your collection.", people)}
    H.log("exhibition, day %d: %d visitors, $%d", show.paid, people, sum)
    H.build()
  end
  function M.open()
    if show then return vh.notify(show.paid < DAYS and "Collector: your collection is at the museum already" or "Collector: the museum needs a few days before it shows you again") end
    local k = H.full()
    if k == 0 then return vh.notify("Collector: the museum wants a full group") end
    if busy() then return vh.notify("Collector: not during a mission. Come back afterwards") end
    if not S.me() then return end
    local day = S.day()
    show = {from = day, seen = day, groups = k, paid = 0, people = 0, sum = 0}
    keep()
    S.news("The town museum shows a private collection for three days", {kind = "people"})
    vh.notify("Collector: the museum opens your exhibition. It pays you after each day")
    H.log("exhibition opened with %d groups", k)
    H.build()
  end
  local function text()
    if not show then return H.full() > 0 and "the museum has room for you" or "needs a full group" end
    local d = gone()
    if show.paid < DAYS then return d < DAYS and string.format("day %d of %d", d + 1, DAYS) or "closing" end
    local left = DAYS + REST - d
    return left <= 1 and "again tomorrow" or string.format("again in %d days", left)
  end

  function M.tick()                                -- once a second, not in a pause
    if tellSoon and vh.ticks() - placesAt >= 5000 then tellPlaces() end
    if target then search() end
    if show then settle() end
  end
  function M.page(page)
    countedAt = nil
    page:section("Places from friends")
    page:status("Known places", function() return reading and "reading ..." or tostring(#places) end)
    page:help("A friend's my-finds.txt works here. Put it into the folder of the mod and call it finds-1.txt, up to finds-5.txt.")
    page:status("Of things you miss", function() return (reading or not H.ready()) and "reading ..." or tostring(missing()) end)
    if bad > 0 then page:status("Lines left out", function() return tostring(bad) end) end
    page:action("Lead me to the nearest missing one", function() M.start("lead") end)
    page:action("Hot and cold", function() M.start("hot") end)
    page:help("No arrow: a line at the top says ice cold, cold, warm or hot.")
    if target then
      page:status("You look for", function() return target and H.name(target.id) or "-" end)
      page:action("It is not here: the next one", M.next)
      page:help("Leaves this place out until the lists are read again.")
      page:action("End the search", M.stop)
    end
    page:action("Read the lists again", function() M.read(true) end)
    page:section("Exhibition")
    page:status("At the museum", text)
    page:action("Show my full groups at the museum", M.open)
    page:help("Three days. Visitors pay, at most $300 a day for you. Nothing leaves your bag.")
    if show then page:status("Visitors so far", function() return show and string.format("%d, $%d", show.people, show.sum) or "-" end) end
  end
  M.fetch()
  M.read()
  return M
end
