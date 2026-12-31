-- Inventory: everything you carry in one window: guns, food, medicine, tools and loot in places you arrange yourself, the keys of your cars and
-- homes, and your papers. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), a part of Better Life; also runs alone. In testing.
--
--   the window    vh.screen with the look "bag" (docs/lua-api.md, "Screens"). It draws and asks; what happens is decided here
--   items.lua     where each thing lies, moving, piles, the ground, and booking out of the game's bag and back
--   whose.lua     Jason and Lucia each have pockets of their own
-- Nothing here gives you anything or takes anything by itself: a thing of the game leaves your bag only when you eat, use or put it down. Guns are
-- never booked: "Take in hand" and "Put it away" are what the game's own wheel does, and that wheel stays as it is.
--
-- Other parts keep what is theirs and are asked for it. With the window open, and now and then without:
--   "stock_ask"  -> "stock" {from, list = {{id, name, n, about, type, icon, tab, size, stack, hot, main, why, acts = {{id, text}}}}, uses = {{hash, word, icon, why}}}
--                   list: things of its own. uses: which things of the game it gives an effect when they are eaten or used
--   "stock_do"   {from, id, act}          a line of one of them was chosen
--   "item_leaves" {hash, n, why}          so many are being booked out of the bag (below 0) or into it: the count will change, and nobody has used
--                                         one yet. n = 0: that is over
--   "item_used"  {hash, name, kind}       one was used, and it is out of the bag
--   "items_changed", "item_moved", "item_added", "item_removed"      for whoever wants to know
-- Asked as well: "my_cars_ask" (Market apps), "places_ask" (your homes), "docs_ask" (papers of every part), "gun_law" (permits), "guide_to" (Map markers).

local ID = "inventory"
local page, list = vh.page("Inventory"), vh.page("My things")
if not (vh.has("carried") and vh.has("screen_open")) then
  page:info("This needs a newer menu: the window for your things came with it.")
  return
end
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local function n(name, ...) return vh.native(name, ...) end
local function me() local p = n("PLAYER::PLAYER_PED_ID") return p and p ~= 0 and p or nil end
local function where()
  local p = me()
  local at = p and n("ENTITY::GET_ENTITY_COORDS", p, true)
  return at and {x = at.x, y = at.y, z = at.z} or nil
end
local function minute()                            -- of the game, without a gap at the end of a month
  local y, m, d = n("CLOCK::GET_CLOCK_YEAR") or 0, (n("CLOCK::GET_CLOCK_MONTH") or 0) + 1, n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 1
  if m <= 2 then y = y - 1 end
  local era = y // 400
  local yoe = y - era * 400
  local day = era * 146097 + yoe * 365 + yoe // 4 - yoe // 100 + (153 * (m + (m > 2 and -3 or 9)) + 2) // 5 + d - 1
  return day * 1440 + (n("CLOCK::GET_CLOCK_HOURS") or 12) * 60 + (n("CLOCK::GET_CLOCK_MINUTES") or 0)
end

-- ---------------------------------------------------------------------------------------------------- settings
local cfg = page:settings({
  {id = "cfgground", label = "Things can be put down", default = true, help = "Not guns, and nothing of a story. It lies where you stand for a day of the game, and the window shows it when you are there again."},
  {id = "cfgpictures", label = "The game's pictures", default = true, help = "Pictures in place of the signs, where the game has one."},
})

-- ---------------------------------------------------------------------------------------------------- what the game says
local carried, whyNot = {}, "reading"              -- hash -> the last answer of vh.carried
local I
local TELL = {
  item_leaves = function(v) vh.emit("item_leaves", v) end, item_used = function(v) vh.emit("item_used", v) end, item_moved = function(v) vh.emit("item_moved", v) end,
  item_added = function(v) vh.emit("item_added", v) end, item_removed = function(v) vh.emit("item_removed", v) end, items_changed = function(v) vh.emit("items_changed", v) end,
}
local screen, open, ready = nil, false, false
local function read()
  local all, why = vh.carried()
  if not all then whyNot = why return false end
  carried, whyNot = {}, nil
  for _, c in ipairs(all) do carried[c.hash] = c end
  return true
end
local function refresh() if open and screen then vh.screen_refresh(screen) end end
local function notice(text) vh.notify("Inventory: " .. text) end
I = load(vh.read_file("items.lua"), "=items")()({
  get = function(key, both) if both then return vh.store.get(key) end return whose.get(key) end,
  set = function(key, value, both) if both then vh.store.set(key, value) else whose.set(key, value) end end,
  now = vh.ticks, minute = minute, here = where,
  take = function(hash, k) return vh.take_item(hash, k) end,
  give = function(hash, k) return vh.give_item(hash, k) end,
  count = function(hash) if not read() then return nil end return carried[hash] and carried[hash].n or 0 end,
  tell = function(event, v)
    if event == "late" then return notice("the game is taking its time with that. It stays grey until it answers") end
    if TELL[event] then TELL[event](v) end
  end,
})

-- group of vh.goods -> tab, sign, size, how many on one pile, the words under the name
local GROUP = {
  food = {"food", "burger", I.SMALL, 20, "Food and drinks"}, health = {"health", "pills", I.SMALL, 100, "Medicine"}, tools = {"tools", "wrench", I.SMALL, 20, "Tool"},
  hunting = {"loot", "paw", I.MEDIUM, 10, "From hunting"}, loot = {"loot", "ring", I.SMALL, 50, "Goods to sell"}, valuables = {"loot", "ring", I.SMALL, 20, "Valuable"},
  story = {"loot", "parcel", I.MEDIUM, 1, "From the story"}, carry = {"loot", "parcel", I.MEDIUM, 1, "Something to carry"},
}
-- Things to collect are lines under Papers, not places: a hundred trading cards would fill every pocket.
local PAPER = {cards = {"card", "Trading card"}, finds = {"parcel", "Find"}, passes = {"card", "Membership"}, reading = {"receipt", "To read"}, films = {"film", "Film"}, vouchers = {"receipt", "Voucher"}, other = {"parcel", "Collectible"}}
-- The first word of a gun that fits -> sign, size, quick place, on one pile
local GUNS = {{"pistol", "pistol", I.SMALL, "side"}, {"revolver", "revolver", I.SMALL, "side"}, {"smg", "smg", I.MEDIUM, "side"}, {"shotgun", "shotgun", I.LONG, "long"},
              {"melee_knife", "knife", I.SMALL, "melee"}, {"melee", "bat", I.MEDIUM, "melee"}, {"sports", "bat", I.MEDIUM, "melee"}, {"thrown", "flare", I.SMALL, nil}, {"special", "flare", I.SMALL, nil},
              {"tool_fuelcan", "can", I.MEDIUM, nil}, {"tool", "torch", I.SMALL, nil}, {"", "rifle", I.LONG, "long"}}
-- What the game counts among its weapons and is none: a ball, a camera, a rod. The first word that fits -> sign, size, the heading under Tools
local NO_GUNS = {{"sports", "bat", I.MEDIUM, "Sport and leisure"}, {"tool_fuelcan", "can", I.MEDIUM, "Tools"}, {"tool", "torch", I.SMALL, "Tools"}, {"animal", "parcel", I.SMALL, "Other"}}
local NO_CLASS = {Sports = NO_GUNS[1], Tool = NO_GUNS[3], Animal = NO_GUNS[4]}
-- The sign of a gun -> its heading under Weapons, and which comes first
local HEADS = {pistol = {"Handguns", 1}, revolver = {"Handguns", 1}, smg = {"Submachine guns", 2}, rifle = {"Long guns", 3}, shotgun = {"Long guns", 3}, knife = {"Melee", 4}, bat = {"Melee", 4}, flare = {"Throwables and special", 5}}
-- What to eat, to drink and to smoke has a symbol of its own, and so have many other things: signs.txt, made by tools/bag_food.py. The kind
-- "thing" changes the sign only: tab, size and words stay those of the group.
local SIGNS, SORTS = {}, {food = {"food", "Food", 1}, drink = {"food", "Drinks", 2}, health = {"health", "Medicine", 1}, smoke = {"health", "To smoke", 2}}
for key, sign, kind in (vh.read_file("signs.txt") or ""):gmatch("(%x+)|(%l+)|(%l+)") do SIGNS[tonumber(key, 16)] = {sign, SORTS[kind]} end
local KITS = {[0xBFD0C5C4] = true, [0x083E46A4] = true}  -- for ammunition and explosives: the game has them under health
local function noGun(w)
  local word = tostring(w.word or "")
  for _, g in ipairs(NO_GUNS) do if word:sub(1, #g[1]) == g[1] then return g end end
  return NO_CLASS[w.class or ""]
end
local function gunSort(word) for _, g in ipairs(GUNS) do if word:sub(1, #g[1]) == g[1] and (word ~= "" or g[1] == "") then return g end end end
local function kindFor(c)
  local kind = string.format(c.weapon and "w:0x%08X" or "g:0x%08X", c.hash)
  if c.weapon then
    local no = noGun(c.weapon)
    if no then
      I.define(kind, {source = "game", hash = c.hash, gun = true, name = c.name, about = c.about, type = no[4], head = no[4], rank = no[4] == "Tools" and 1 or 2, tab = "tools", icon = no[2], size = no[3], stack = 1})
      return kind
    end
    local g = gunSort(tostring(c.weapon.word or ""))
    I.define(kind, {source = "game", hash = c.hash, gun = true, name = c.name, about = c.about, type = c.weapon.class or "Weapon", tab = "guns", head = HEADS[g[2]][1], rank = HEADS[g[2]][2], icon = g[2], size = g[3], fits = g[4], stack = 1})
  else
    local g = GROUP[c.group or ""]
    if not g then return nil end
    local s = SIGNS[c.hash]
    if KITS[c.hash] then g = GROUP.tools end
    if s and s[2] then g = {s[2][1], s[1], g[3], g[4], s[2][2], s[2][3]} elseif s then g = {g[1], s[1], g[3], g[4], g[5], g[6]} end
    I.define(kind, {source = "game", hash = c.hash, group = c.group, name = c.name, about = c.about, type = c.kind or g[5], head = g[5], rank = g[6] or 5, tab = g[1], icon = g[2], size = g[3], stack = g[4], story = c.group == "story" or nil})
  end
  return kind
end
local function syncGame()
  if whyNot then return end
  local counts = {}
  for _, c in pairs(carried) do
    local kind = kindFor(c)
    if kind then counts[kind] = c.n end
  end
  I.sync("game", counts)
end

-- ---------------------------------------------------------------------------------------------------- what other parts say
local STALE = 15000
local stock, uses, docs, homes, cars, law = {}, {}, {}, nil, nil, nil      -- each with at = when it was heard
local function heard(v) return type(v) == "table" and type(v.list) == "table" end
local function word(v, most) if type(v) == "string" and v ~= "" then return #v <= most and v or v:sub(1, utf8.offset(v, 0, most) - 1) end end
local function fresh(v) return v and vh.ticks() - v.at < STALE and v or nil end
local TABS = {guns = true, food = true, health = true, clothes = true, tools = true, loot = true}
local SIZES = {small = I.SMALL, medium = I.MEDIUM, long = I.LONG}
local function syncStock(from, v)
  local pre, counts = "s:" .. from .. ":", {}
  for _, t in ipairs(v and v.list or {}) do
    local id, name, k = type(t) == "table" and word(t.id, 24), type(t) == "table" and word(t.name, 60), type(t) == "table" and math.tointeger(tonumber(t.n or 1))
    if id and name and k and k > 0 then
      I.define(pre .. id, {source = "stock", from = from, act = id, name = name, about = word(t.about, 200), type = word(t.type, 60), tab = TABS[t.tab] and t.tab or "loot", icon = word(t.icon, 16) or "parcel", picture = word(t.picture, 80),
                           size = SIZES[t.size], stack = math.tointeger(tonumber(t.stack or 1)), main = word(t.main, 40), why = word(t.why, 160), acts = type(t.acts) == "table" and t.acts or nil, hot = t.hot == true or nil})
      counts[pre .. id] = k
    end
  end
  return I.sync("stock", counts, pre)
end
vh.on("stock", function(_, v)
  if type(v) ~= "table" or not word(v.from, 24) or not v.from:match("^[%w%-_]+$") then return end
  local at = vh.ticks()
  stock[v.from] = {at = at, list = heard(v) and v.list or {}}
  uses[v.from] = {at = at, by = {}}
  for _, u in ipairs(type(v.uses) == "table" and v.uses or {}) do
    if type(u) == "table" and math.tointeger(u.hash) then uses[v.from].by[u.hash & 0xFFFFFFFF] = {word = word(u.word, 40) or "Use it", icon = word(u.icon, 16), why = word(u.why, 160)} end
  end
  if ready then syncStock(v.from, v) end
end)
local function useOf(hash) for _, u in pairs(uses) do if fresh(u) and u.by[hash] then return u.by[hash] end end end
vh.on("my_cars", function(_, v) if heard(v) then cars = {at = vh.ticks(), list = v.list} end end)
vh.on("places", function(_, v) if heard(v) and v.from == "Homes" then homes = {at = vh.ticks(), list = v.list} end end)
vh.on("docs", function(_, v) if heard(v) and word(v.from, 40) then docs[v.from] = {at = vh.ticks(), list = v.list} end end)
vh.on("gun_law", function(_, v)
  law = type(v) == "table" and v.off ~= true and type(v.list) == "table" and {at = vh.ticks(), by = {}} or nil
  if law then for _, g in ipairs(v.list) do if type(g) == "table" and math.tointeger(g.key) then law.by[g.key & 0xFFFFFFFF] = g end end end
end)
local function askAll()
  vh.emit("stock_ask", {from = ID}) vh.emit("my_cars_ask", {from = ID}) vh.emit("places_ask", {from = ID}) vh.emit("docs_ask", {from = ID})
end

-- ---------------------------------------------------------------------------------------------------- the page
local TABLIST = {
  {id = "every", text = "All"}, {id = "guns", text = "Weapons", wide = true, empty_sub = "Guns, blades and what is thrown stand here."}, {id = "food", text = "Food"}, {id = "health", text = "Health"},
  {id = "tools", text = "Tools"}, {id = "clothes", text = "Clothes"}, {id = "loot", text = "Loot"},
  {id = "keys", text = "Key ring", rows = true, icon = "carkey", empty = "No keys yet", empty_sub = "A car or a home you buy has its key here."},
  {id = "papers", text = "Papers", rows = true, icon = "card", empty = "No papers yet", empty_sub = "Your licence, contracts and what you collect stand here."},
  {id = "all", text = "Pockets"},                  -- the pockets and the backpack themselves, to put things in order
}
local SIZE = {"small", "medium", "large"}
local PERMIT = {free = {"in order", "good"}, waiting = {"not released yet", "warn"}, locked = {"no valid permit", "bad"}}
local function money(v) local s = tostring(math.floor(v)) return "$" .. s:reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "") end
local function far(d)
  if vh.has("units") and vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.34) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end
local function apart(a) local p = where() return p and tonumber(a.x) and tonumber(a.y) and math.sqrt((a.x - p.x) ^ 2 + (a.y - p.y) ^ 2) or nil end
local function mission() return vh.has("mission") and vh.mission() == true end

local function thing(id, e, k, at)                 -- one entry as the window wants it
  local t = {id = id, name = k.name, about = k.about, type = k.type, group = k.head, rank = k.rank, tab = k.tab, icon = k.icon, place = at, n = e.n, stack = k.stack, size = ({"small", "medium", "long"})[k.size], room = k.room, fits = k.fits,
             cond = e.cond, hot = e.hot or k.hot, story = k.story or e.lock ~= nil, busy = I.moving ~= nil and (I.moving.id == id or I.moving.ground == id), facts = {}}
  t.join = k.stack > 1 and table.concat({e.kind, e.hot and "hot" or "", e.lock or "", e.bill or ""}, "|") or nil
  if cfg.cfgpictures then t.picture = k.picture or k.hash and string.format("0x%08X", k.hash) end
  if k.gun then
    local c = carried[k.hash]
    local w = c and c.weapon or {}
    t.hand, t.main = w.hand == true, w.hand and "Put it away" or "Take in hand"
    t.facts[1] = w.calibre and {name = "Calibre", value = w.calibre} or nil
    t.facts[#t.facts + 1] = w.mode and {name = "Fire mode", value = w.mode} or nil
    local g = fresh(law) and law.by[k.hash]
    if g and PERMIT[g.state] then t.facts[#t.facts + 1] = {name = "Permit", value = PERMIT[g.state][1], tone = PERMIT[g.state][2]} end
    if w.rounds then
      t.amount = tostring(w.magazine or w.rounds)
      t.stats = {w.size and {name = "Magazine", value = w.size, most = 40} or {name = "Ammunition", value = w.rounds, most = 250}, w.size and {name = "Ammunition", value = w.rounds, most = 250} or nil}
    end
    t.keep = "Guns stay with you here. The game's own menus sell and store them"
  else
    t.facts = {{name = "Size", value = SIZE[k.size]}, {name = "In one place", value = tostring(k.stack)}}
    if e.from then t.facts[#t.facts + 1] = {name = "From", value = e.from} end
  end
  if k.source == "game" and not k.gun then
    local u = useOf(k.hash)
    if u then t.main, t.main_why, t.icon = u.word, u.why, not SIGNS[k.hash or 0] and u.icon or t.icon
    elseif k.group == "food" then t.note, t.note_tone = "You eat it from the game's own wheel. With the part Needs it works here as well", "quiet"
    elseif k.group == "health" then t.note, t.note_tone = "You use it from the game's own wheel. With the part Injuries it works here as well", "quiet" end
  elseif k.source == "stock" then
    t.main, t.main_why, t.acts = k.main, k.why, {}
    for _, a in ipairs(k.acts or {}) do if type(a) == "table" and word(a.id, 24) and word(a.text, 60) and #t.acts < 6 then t.acts[#t.acts + 1] = {id = a.id, text = a.text, why = word(a.why, 120)} end end
    t.keep = "This belongs to another part of Better Life. It cannot be put down here"
  elseif k.source == "own" and I.usable(e.kind) then t.main = "Use it" end
  if not cfg.cfgground then t.keep = t.keep or "Putting things down is switched off on the page of this part" end
  if t.cond then t.stats = {{name = "Condition", unit = " %", value = t.cond, most = 100}} end
  return t
end

local CAR = {you = "you sit in it", parked = "parked", pickup = "ready for you to fetch", coming = "on its way to you", auction = "in the auction", wreck = "a wreck", stolen = "stolen", none = "not in the city"}
local rowAct = {}                                  -- row id -> act id -> what it does
local function rowsOf()
  local rows = {}
  rowAct = {}
  local function add(r, acts)
    r.acts, rowAct[r.id] = {}, {}
    for _, a in ipairs(acts or {}) do r.acts[#r.acts + 1], rowAct[r.id][a.id] = {id = a.id, text = a.text}, a.on end
    rows[#rows + 1] = r
  end
  local function lead(name, at) return {id = "lead", text = "Lead me there", on = function() vh.emit("guide_to", {name = name, x = at.x, y = at.y, z = at.z, from = ID}) return "The way is on your map, if Map markers is on" end} end
  for i, c in ipairs(fresh(cars) and cars.list or {}) do
    local name = type(c) == "table" and word(c.name, 80)
    if name and #rows < 60 then
      local d = apart(c)
      local bad = c.state == "wreck" or c.state == "stolen"
      add({id = "car:" .. tostring(c.id or i):sub(1, 50), tab = "keys", name = name, icon = "carkey", tone = bad and "warn" or nil, right = d and c.state ~= "none" and far(d) or nil,
           sub = c.state == "parked" and (c.home and "parked at home" or word(c.area, 60) and "parked, " .. c.area) or CAR[c.state] or "parked"}, d and c.state ~= "you" and c.state ~= "none" and {lead(name, c)} or nil)
    end
  end
  for i, h in ipairs(fresh(homes) and homes.list or {}) do
    local name = type(h) == "table" and word(h.name, 80)
    if name and not name:find("^For sale: ") and #rows < 90 then
      local d = apart(h)
      add({id = "home:" .. i, tab = "keys", name = name, icon = "housekey", sub = "home", right = d and far(d) or nil}, d and {lead(name, h)} or nil)
    end
  end
  local from, count = {}, 0
  for k in pairs(docs) do if fresh(docs[k]) then from[#from + 1] = k end end
  table.sort(from)
  for _, k in ipairs(from) do
    for _, d in ipairs(docs[k].list) do
      local id, name = type(d) == "table" and word(d.id, 40), type(d) == "table" and word(d.name, 80)
      if id and name and count < 120 then
        count = count + 1
        local facts = {}
        for _, x in ipairs(type(d.items) == "table" and d.items or {}) do
          if type(x) == "table" and #facts < 5 and word(x.text, 40) and word(x.right, 60) then facts[#facts + 1] = {name = word(x.text, 40), value = word(x.right, 60)} end
        end
        local tone = (d.tone == "good" or d.tone == "warn" or d.tone == "bad") and d.tone or nil
        add({id = ("doc:" .. k .. "|" .. id):sub(1, 60), tab = "papers", name = name, sub = word(d.sub, 120) or word(d.group, 40), icon = "card", tone = tone, facts = facts},
            vh.has("phone_open") and vh.better and vh.better.running("phone") and {{id = "read", text = "Read it on the phone", on = function()
              if not vh.phone_open("phone.docs", "d:" .. k .. "|" .. id) then return false, "The phone does not open just now" end
              vh.screen_close(screen)
            end}} or nil)
      end
    end
  end
  local paper = {}
  for hash, c in pairs(carried) do if PAPER[c.group or ""] and not c.weapon then paper[#paper + 1] = c end end
  table.sort(paper, function(a, b) if a.group ~= b.group then return a.group < b.group end return a.name .. a.hash < b.name .. b.hash end)
  for _, c in ipairs(paper) do
    if #rows < 380 then add({id = string.format("own:0x%08X", c.hash), tab = "papers", name = c.name, sub = c.kind or PAPER[c.group][2], about = c.about, icon = SIGNS[c.hash] and SIGNS[c.hash][1] or PAPER[c.group][1], right = c.n > 1 and "x" .. c.n or nil,
                             picture = cfg.cfgpictures and string.format("0x%08X", c.hash) or nil}) end
  end
  return rows
end
local PERSON = {jason = "Jason", lucia = "Lucia"}
local function view()
  local at, cash, who = where(), vh.cash(), PERSON[whose.now()]
  local ped = me()
  local rides = ped and (n("PED::GET_VEHICLE_PED_IS_USING", ped, false) or 0) ~= 0
  local how = rides and "in a vehicle" or "on foot"
  local p = {title = "Inventory", sub = who and who .. ", " .. how or how, cash = cash and money(cash) or nil, tabs = TABLIST, things = {}, rows = rowsOf(),
             drop = "Put {n} down?", drop_sub = "It lies here for a day of the game. After that it is gone.",
             places = {{id = "pockets", name = "Pockets", slots = 12, largest = "small"}, {id = "pack", name = "Backpack", slots = 12, largest = "medium"},
                       {id = "quick", name = "Quick places", slots = 6, largest = "long", quick = true, wants = I.PLACES.quick.wants, names = {"Sidearm", "Long gun", "Long gun", "Melee", "Anything small", "Anything small"}}}}
  if whyNot then p.locked = whyNot == "reading" and "The game's list is still being read. That takes a moment after a start" or "What you carry cannot be read just now"
  elseif mission() then p.locked = "In a mission the game's own wheel applies. Your things stay where they are" end
  local here = I.near(at)
  if #here > 0 then p.places[4] = {id = "ground", name = "On the ground here", slots = 12, largest = "long", other = true} end
  for _, e in ipairs(I.list()) do
    local k = I.kinds[e.kind]
    if k and (k.source ~= "stock" or fresh(stock[k.from])) then p.things[#p.things + 1] = thing(e.id, e, k, e.at) end
  end
  local taken = {}
  for _, g in ipairs(here) do                      -- two places near each other may both have a first one
    local slot = g.slot or 1
    while taken[slot] and slot < 60 do slot = slot + 1 end
    taken[slot] = true
    if slot <= 12 then p.things[#p.things + 1] = thing(g.id, g, I.kinds[g.kind], "ground:" .. slot) p.things[#p.things].main, p.things[#p.things].note = nil, nil end
  end
  return p
end

-- ---------------------------------------------------------------------------------------------------- what is done there
local EMPTY = 0x5595784F
local function no(why, words) return false, words or I.WHY[why] or tostring(why) end
local function later(ok, words)                    -- the window hears of a booking at its next look, the player by a note
  syncGame()
  refresh()
  if words then notice(words) end
  return ok
end
local function hand(hash, off)
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) == true then return no(nil, "Not just now") end
  n("WEAPON::SET_CURRENT_PED_WEAPON", p, off and EMPTY or hash, true, 0, false, false, 0)
  vh.after(700, function() read() refresh() end)
  vh.after(1600, function()
    if not read() then return end
    local c = carried[hash]
    if c and c.weapon and (c.weapon.hand == true) == off then notice(off and "it does not go away just now" or "you cannot take it in your hand just now") end
    refresh()
  end)
end
local function dropAll(id, left, name)             -- the game books ten at a time
  local ok, why, words = I.drop(id, math.min(left, 10), function(went, k)
    local more = went and left - k or 0
    later(went, not went and "the game did not let go of it: " .. name or nil)
    if more > 0 and I.entry(id) then dropAll(id, more, name) end
  end)
  return ok, why, words
end
local function pickAll(id, to, left)
  return I.pick(id, to, math.min(left, 10), function(went, k)
    later(went, not went and "the game did not take it into your bag" or nil)
    if went and left - k > 0 and I.lying(id) then pickAll(id, to, left - k) end
  end)
end
local function act(verb, v)
  if verb == "row" then
    local fn = rowAct[v.id] and rowAct[v.id][v.act]
    if not fn then return no("gone") end
    return fn()
  end
  if mission() then return no("mission") end
  if verb == "sort" then
    local ok, why = I.sort()
    if not ok then return no(why) end
    return "Sorted"
  end
  local g, e = I.lying(v.id), I.entry(v.id)
  if not g and not e then return no("gone") end
  local k = I.kinds[(g or e).kind] or {}
  if verb == "move" then
    local ground = tostring(v.to):sub(1, 7) == "ground:"
    local ok, why, words
    if g and ground then ok, why = I.shift(v.id, v.to)
    elseif g then ok, why, words = pickAll(v.id, v.to, v.n or g.n)
    elseif ground then return act("drop", {id = v.id, n = v.n})
    else ok, why = I.move(v.id, v.to, v.n) end
    if not ok then return no(why, words) end
    return
  end
  if g then return no("place", "Pick it up first") end
  if verb == "drop" then
    if not cfg.cfgground then return no(nil, "Putting things down is switched off on the page of this part") end
    if k.gun then return no(nil, "Guns stay with you here. The game's own menus sell and store them") end
    if k.source == "stock" then return no(nil, "This belongs to another part of Better Life. It cannot be put down here") end
    if (n("PED::GET_VEHICLE_PED_IS_USING", me(), false) or 0) ~= 0 then return no(nil, "Get out first") end
    local ok, why, words = dropAll(v.id, v.n or e.n, k.name)
    if not ok then return no(why, words) end
    return
  end
  if verb == "main" and k.gun then
    local c = carried[k.hash]
    return hand(k.hash, c ~= nil and c.weapon ~= nil and c.weapon.hand == true)
  end
  if k.source == "stock" then
    if verb == "main" and not k.main then return no("place") end
    vh.emit("stock_do", {from = k.from, id = k.act, act = verb == "act" and v.act or "main"})
    vh.after(200, function() vh.emit("stock_ask", {from = ID}) end)
    vh.after(500, refresh)
    return
  end
  if verb == "main" then
    local u = k.source == "game" and useOf(k.hash)
    if k.source == "game" and (not u or u.why) then return no(nil, u and u.why or "Use it from the game's own wheel") end
    local ok, why, words = I.use(v.id, function(went) later(went, not went and "the game did not let go of it: " .. k.name or nil) end)
    if not ok then return no(why, words) end
    return
  end
  return no("place")
end

-- ---------------------------------------------------------------------------------------------------- opening
local function begin()                             -- the first time, after a load, and when somebody else is played
  I.leave()
  I.load()
  ready = true
  if read() then
    for _, c in pairs(carried) do kindFor(c) end
    I.resume()
    syncGame()
    -- once, 2026-12-30: far more of one kind lies on one pile now, and what was spread over many places comes together
    if whose.get("tidy") ~= 2 and I.sort() then whose.set("tidy", 2) end
  end
  for from, v in pairs(stock) do syncStock(from, v) end
end
local function look()                              -- the game's count, and what other parts have
  if not ready then return begin() end
  if I.moving then return end
  if read() then
    for _, c in pairs(carried) do kindFor(c) end
    I.resume()
    syncGame()
  end
end
local askedAt, readAt, firstAt = -1e9, -1e9, -1e9
screen = vh.screen{
  id = "bag", name = "Inventory", look = "bag", icon = "bag", hidden = true,
  view = view, act = act,
  on_close = function() open = false end,
}
local function toggle()
  if not screen then return notice("there is no room for one more window") end
  if open then vh.screen_close(screen) open = false return end
  look()
  askAll()
  askedAt, readAt, firstAt = vh.ticks(), vh.ticks(), vh.ticks()
  local ok, why = vh.screen_open(screen, "")
  if not ok then return notice(tostring(why)) end
  open = true
  vh.after(250, refresh)                           -- by then the others have answered
end

-- ---------------------------------------------------------------------------------------------------- the pages in the menu
local built
local function build()                             -- the plain list: everything on one page, also where the window may not open
  local sign, sorts = {}, {guns = {}, food = {}, tools = {}, clothes = {}, loot = {}}
  for _, e in ipairs(I.list()) do
    local k = I.kinds[e.kind]
    if k and sorts[k.tab] and (k.source ~= "stock" or stock[k.from]) then
      local t = sorts[k.tab]
      t[e.kind] = (t[e.kind] or 0) + e.n
      if t[e.kind] == e.n then t[#t + 1] = e.kind end
    end
  end
  for _, tab in ipairs(TABLIST) do for _, kind in ipairs(sorts[tab.id] or {}) do sign[#sign + 1] = kind .. "=" .. sorts[tab.id][kind] end end
  sign = table.concat(sign, " ") .. tostring(whyNot)
  if sign == built then return end
  built = sign
  list:clear()
  local any = false
  for _, tab in ipairs(TABLIST) do
    local t = sorts[tab.id]
    if t and #t > 0 then
      any = true
      list:section(tab.text)
      table.sort(t, function(a, b) return tostring(I.kinds[a].name) .. a < tostring(I.kinds[b].name) .. b end)
      for i, kind in ipairs(t) do if i <= 60 then list:status(I.kinds[kind].name:sub(1, 60), function() return tostring(I.count(kind)) end) end end
    end
  end
  if not any then list:info(whyNot and "The game's list is still being read. That takes a moment after a start" or "Your pockets are empty") end
end
page:action("Open the inventory", toggle)
page:help("Mouse, keyboard or controller. It closes by itself in a mission, in a scene, when you die, and when an officer who is after you sees you.")
page:key("open", "Open and close it", nil, toggle)
page:status("In your pockets and your backpack", function()
  if whyNot then return whyNot == "reading" and "being read" or "cannot be read now" end
  local used = 0
  for _, e in ipairs(I.list()) do if e.at:sub(1, 5) ~= "quick" then used = used + (I.kinds[e.kind] and I.kinds[e.kind].room or 1) end end
  return used .. " of " .. I.PLACES.pockets.slots + I.PLACES.pack.slots .. " places"
end)
page:status("On the ground", function() local k = #I.lies() return k == 0 and "nothing" or k == 1 and "1 thing" or k .. " things" end)

local nearWas
vh.every(250, function()
  if I.moving then I.poll() return end
  if not open then return end
  local now = vh.ticks()
  if now - askedAt >= 5000 then askedAt = now askAll() end
  if now - readAt >= 2000 then readAt = now look() end
  local near = #I.near(where())
  if near ~= nearWas then nearWas = near refresh() end
end)
vh.every(1000, function() if ready then I.pass() end end)
vh.every(10000, function()
  if vh.paused() or open then return end
  look()
  if ready then build() end
end)
vh.after(1500, function() begin() askAll() build() end)
whose.turn(function() if ready then begin() build() end end)
vh.on("player_spawned", function() if ready then vh.after(1000, function() look() build() end) end end)      -- what is under way goes on
vh.on_stop(function() if open and screen then vh.screen_close(screen) end end)
