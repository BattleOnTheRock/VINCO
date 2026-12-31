-- Rooms you walk into. The map shows furnished rooms behind its windows and doors, and lets nobody in. So nothing you see is built here:
--   what holds you   a room has no collision of its own. Plain blocks of the game stand in it, invisible: floor, ceiling, walls, and round
--                    what stands there. plans.txt has them for each kind of room, rooms.txt has every room of the map
--   the way in       a key at the front, a dark moment, and you stand inside. The blocks are set up while you stand before it, the rest in
--                    the dark. One room at a time. The key at the front leads out again
--   who is there     somebody at the counter, and guests by the hour. What a room is good for says its kind: a counter of this part
--   light            the game exposes its picture for the street, by day a room is far too dark. So a few lights are held in it, and
--                    without a menu that can hold them the picture gets another look. Clothes dry: the game lets it rain in there
--   you never stay   stars, a mission, a fall, the mod switched off, a save loaded in there: you stand in front of it again
--   houses           houses.txt: church, court room, classroom and three rooms of the prison, each once on the map, with things of the game that we put
--                    there. Every church, court and school that Map markers knows leads into the one there is. Other parts bring you in: houses.lua
-- Seen in the game on 2026-12-26: all kinds but the hotels and motels, the court room, the classroom and the cell. The church of that
-- day lay inside a solid block of the map: whoever was put there was pushed out below, through the floor. Now it is another one, whose inside is free.
-- Free are all rooms of the list, too: twenty that lay in such a block, or behind a staff door that brings a star, were taken out.
return function(vh, H)
  local R = {}
  local S, n, cfg = H.S, H.n, H.cfg
  local MODEL = {S = "prop_am_code_block_5x5", T = "prop_am_code_block_1x1"}      -- 5 x 5 x 0.1 m, 1 x 1 x 0.1 m; any other name is a thing you see
  local KEY = {prefab_am_wall_partition_02a = -4892377233622247804}      -- not in the menu's list of names, so vh.find_model does not know it: the cell stood open to the yard (2026-12-26)
  R.KEY = KEY
  -- What closes a room to the eye: made first and waited for. The rooms have no wall of their own towards the street, you looked out through the front (2026-12-26).
  local function isWall(name) return KEY[name] ~= nil or name:find("^mint_wall_slats_") ~= nil or name:find("^mint_retail_backboard_") ~= nil end
  R.isWall = isWall
  local DOOR = {home = "prop_am_door_res_01a_r", other = "prop_am_door_comind_01a_r"}      -- a metre wide, to the left of its hinge; stands before that wall where you came in
  local MEN = {Dale = true, Esteban = true, Gus = true, Ivo = true, Kenji = true, Marv = true, Ozzie = true, Quincy = true, Silvio = true, Ulises = true, Walt = true, Zeb = true}
  local GUESTS = {"a_f_x_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00", "a_f_x_aa_genpopcuban_casual_mixed_mid_00", "a_m_x_aa_genpopcuban_casual_mixed_mid_00",
    "a_f_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_tourist_casual_mixed_mid_00"}
  local HOLD, GONE = 1.0, 45                      -- the middle of a person over the floor; from where a room goes again
  local REACH, LONG = 14, 80                      -- metres to a door that Map markers knows; tenths of a second that the map may take to load around you

  -- What a room is: the words at its counter, its hours (over 24: after midnight), what Map markers calls such a place, who works there.
  local OFFICE, FORMAL = {"s_f_x_aa_officeworkermid_00", "s_f_x_aa_officeworkercasual_00"}, {"a_m_m_aa_corporate_formal_mixed_high_00", "a_f_m_aa_corporate_formal_mixed_high_00"}
  local KIND = {
    cafe = {open = {7, 21}, map = "food", like = {food = true, snack = true}, staff = {"s_f_x_aa_baristahipstaff_00", "s_f_x_aa_baristacuban_00", "s_f_x_aa_baristafranchise_00"}},
    fast = {open = {10, 26}, map = "food", like = {food = true, snack = true}, staff = {"s_f_x_aa_burgershotstaff_00", "s_f_x_aa_restaurantstaffcasual_00", "s_f_x_aa_kitchenstaffcasual_00"}},
    market = {open = {7, 23}, map = "shop", staff = {"s_f_x_aa_shopkeeperbodega_00", "s_f_x_aa_shopkeeperconveniencestoremarket_00"}},
    liquor = {open = {10, 24}, map = "shop", staff = {"s_f_x_aa_shopliquor_00", "s_f_x_aa_shopliquorlow_00"}},
    vape = {open = {10, 22}, map = "shop", staff = {"s_f_x_aa_shopkeeperthrifthip_00"}},
    gifts = {open = {9, 21}, map = "shop", staff = {"s_f_x_aa_shopkeeperfleamarket_00", "s_f_x_aa_shopkeeperartisanal_00"}},
    books = {open = {9, 19}, map = "shop", like = {shop = true, school = true}, staff = {"s_f_x_aa_shopkeeperartisanal_00", "s_f_x_aa_shopkeeperthrifthip_00"}},
    tools = {open = {7, 19}, map = "service", like = {service = true, repair = true}, staff = {"s_f_x_aa_shopkeeperfleamarket_00"}},
    electronics = {open = {10, 20}, map = "electronics", staff = {"s_f_x_aa_shopelectronicshigh_00"}},
    pharmacy = {open = {8, 22}, map = "pharmacy", staff = {"s_f_x_aa_medicalstaff_00"}},
    pawn = {open = {10, 19}, map = "pawn", staff = {"s_f_x_aa_pawnshopstafflow_00", "s_f_x_aa_pawnshopstaffmid_00"}},
    jewel = {open = {10, 19}, map = "pawn", staff = {"s_f_x_aa_shopkeeperjewelrymid_00", "s_f_x_aa_shopkeeperjewelryhigh_00", "s_f_x_aa_jewelrystorelow_00"}},
    fence = {open = {20, 29}, map = "gang", staff = {"s_f_x_aa_pawnshopstafflow_00"}},
    wear = {open = {10, 21}, map = "clothes", staff = {"s_f_x_aa_shopkeeperclothingmid_00", "s_f_x_aa_shopkeeperclothingstorefashion_00", "s_f_x_aa_shopkeeperthrifthip_00"}},
    salon = {open = {9, 19}, map = "hair", staff = {"s_f_x_ca_hairbyclair_00", "s_f_x_aa_spastaff_00"}},
    tattoo = {open = {12, 24}, map = "tattoo", staff = {"s_f_x_ab_tattooparlour_casual_mixed_low_00", "s_f_x_ct_tattooparlour_casual_mixed_low_00"}},
    bank = {open = {9, 17}, map = "bank", like = {bank = true, loan = true}, staff = {"s_f_x_aa_banktellermid_00", "s_f_x_aa_banktellerhigh_00"}},
    hotel = {map = "hotel", staff = {"s_f_x_aa_hotelstafffrontdeskmid_00", "s_f_x_aa_hotelstafffrontdeskhip_00", "s_f_x_aa_hotelstafffrontdeskhigh_00"}},
    flat = {map = "hotel", like = {}},
    town = {open = {8, 18}, map = "civic", staff = OFFICE}, jobs = {open = {9, 17}, map = "civic", like = {}, staff = OFFICE}, permits = {open = {9, 17}, map = "civic", like = {}, staff = OFFICE},
    school = {open = {9, 18}, map = "school", like = {}, staff = OFFICE}, homes = {open = {9, 18}, map = "service", like = {}, staff = OFFICE}, insurance = {open = {9, 17}, map = "service", like = {}, staff = OFFICE},
    law = {open = {9, 18}, map = "service", like = {}, staff = {"s_f_x_aa_officeworkermid_00"}}, practice = {open = {8, 18}, map = "service", like = {}, staff = {"s_f_x_aa_medicalstaff_00"}},
    church = {open = {7, 22}, map = "church", like = {church = true}, staff = FORMAL, pose = "wait"}, court = {open = {9, 17}, map = "court", like = {court = true}, staff = FORMAL, pose = "notes"}, cell = {like = {}},
  }
  R.KIND = KIND
  local WHO = {clerk = FORMAL, lawyer = FORMAL, other = FORMAL, guard = {"s_m_x_aa_securityguardprison_00", "s_f_x_aa_securityguardprison_00"}, mate = {"s_m_x_aa_prisoner_00", "s_f_x_aa_prisoner_00"}}      -- at the spots of a house, when somebody asks for them

  -- In metres of the room: x to the right, y from the front inwards, z over the floor.
  local PLANS = {}
  local function numbers(text) local out = {} for v in text:gmatch("%S+") do out[#out + 1] = tonumber(v) or v end return out end
  local function lists(text) local out = {} if text ~= "-" then for v in text:gmatch("[^,]+") do out[#out + 1] = numbers(v) end end return out end
  local function insideOf(name, line)             -- one line of plans.txt or houses.txt
    if line:sub(1, 1) ~= "#" then
      local f = {}
      for x in (line .. " | "):gmatch("(.-) | ") do f[#f + 1] = x end
      local o = {id = f[1], name = f[3] ~= "-" and f[3] or nil, ways = lists(f[4] or ""), box = numbers(f[5] or ""), size = numbers(f[6] or ""), staff = f[7] ~= "-" and numbers(f[7] or "") or nil,
        order = f[8] ~= "-" and numbers(f[8] or "") or nil, guests = lists(f[9] or "-"), roof = tonumber(f[10]), lights = lists(f[11] or "-"), blocks = lists(f[12] or "-"), spots = {}}
      o.enter = o.ways[1] or {}
      if not (#o.enter >= 2 and #o.box == 4 and #o.size == 3 and o.roof and #o.blocks > 4) then return H.log("%s: a line that does not fit: %s", name, line:sub(1, 60)) end
      PLANS[o.id] = o
      local first = 0                             -- what is seen comes after what holds you, but for the walls: they take seconds to show up
      for _, t in ipairs(lists(f[13] or "-")) do
        if isWall(t[1]) then first = first + 1; table.insert(o.blocks, first, t) else o.blocks[#o.blocks + 1] = t end
      end
      for _, t in ipairs(lists(f[14] or "-")) do o.spots[t[1]] = {x = t[2], y = t[3], z = t[4], turn = t[5], pose = t[6]} end
      return o, f[2]
    end
  end
  for line in (vh.read_file("plans.txt") or ""):gmatch("[^\r\n]+") do insideOf("plans.txt", line) end
  R.PLANS, R.list, R.pace, R.many = PLANS, {}, 1, 1       -- the menu waits for each block, 0.08 s on 2026-12-25, and gets a turn before the next; pace 0: all at once

  local function world(r, x, y, z)
    local c, s = math.cos(r.way), math.sin(r.way)
    return {x = r.x + c * x - s * y, y = r.y + s * x + c * y, z = r.z + (z or 0)}
  end
  local function within(r, p)                     -- where p is in the room
    local c, s, x, y = math.cos(r.way), math.sin(r.way), p.x - r.x, p.y - r.y
    return c * x + s * y, c * y - s * x, p.z - r.z
  end
  R.world, R.within = world, within
  -- You arrive behind the door you came through: a pillar of one house stood in the middle of the front and filled the picture (2026-12-26).
  local function way(plan, x)
    local best = plan.enter
    for _, w in ipairs(plan.ways) do if #w >= 2 and math.abs(w[1] - x) < math.abs(best[1] - x) - 0.05 then best = w end end
    return best
  end
  function R.entry(r) return r.enter or r.plan.enter end
  -- Which way you look when you come in, in degrees of the room: at the counter, when it stands to the side (a lobby showed you its lifts, 2026-12-26).
  function R.first(r)
    local e, o = R.entry(r), r.plan.order
    if e[3] then return e[3] end                  -- reckoned beforehand: only as far as the camera behind you has room (a tattoo studio showed you its wall, 2026-12-27)
    local turn = o and math.deg(math.atan(e[1] - o[1], o[2] - e[2])) or 0
    return math.abs(turn) > 20 and math.max(-50, math.min(50, turn)) or 0
  end
  local SQUARE, squares = 64, {}                  -- the rooms by where their front is: over 800 are too many to go through twice a second
  local function square(x, y) return math.floor(x / SQUARE) * 100000 + math.floor(y / SQUARE) end
  local function lies(r) local k = square(r.door.x, r.door.y); squares[k] = squares[k] or {}; table.insert(squares[k], r) end
  for line in (vh.read_file("rooms.txt") or ""):gmatch("[^\r\n]+") do
    if line:sub(1, 1) ~= "#" then
      local id, what, use, x, y, z, turn, dx, dy, step = line:match("^(%w+) | (%w+) | (%w+) | (%S+) | (%S+) | (%S+) | (%S+) | (%S+) | (%S+) | (%S+)$")
      x, y, z, turn, dx, dy, step = tonumber(x), tonumber(y), tonumber(z), tonumber(turn), tonumber(dx), tonumber(dy), tonumber(step)
      if id and PLANS[what] and KIND[use] and H.BY[use] and x and y and z and turn and dx and dy and step then
        local r = {id = id, plan = PLANS[what], use = use, x = x, y = y, z = z, way = math.rad(turn), step = step, enter = way(PLANS[what], dx)}
        r.door = world(r, dx, dy, step)
        R.list[#R.list + 1] = r
        lies(r)
      else H.log("rooms.txt: a line that does not fit: %s", line:sub(1, 80)) end
    end
  end
  -- The houses: each once. R.houses: name -> its room; one without a door of its own is only entered from elsewhere.
  local houses = {}
  R.houses = houses
  for line in (vh.read_file("houses.txt") or ""):gmatch("[^\r\n]+") do
    local id, x, y, z, turn, door, name = line:match("^at | (%w+) | (%S+) | (%S+) | (%S+) | (%S+) | (.-) | (.+)$")
    local o = id and houses[id]
    x, y, z, turn = tonumber(x), tonumber(y), tonumber(z), tonumber(turn)
    if o and x and y and z and turn then
      o.x, o.y, o.z, o.way, o.name = x, y, z, math.rad(turn), name ~= "-" and name or nil
      local d = door ~= "-" and numbers(door)
      if d and #d == 3 then o.step = d[3]; o.door = world(o, d[1], d[2], d[3]); R.list[#R.list + 1] = o; lies(o) end
    elseif id then H.log("houses.txt: a line that does not fit: %s", line:sub(1, 80))
    else
      local q, use = insideOf("houses.txt", line)
      if q and KIND[use] then houses[q.id] = {id = q.id, plan = q, use = use, house = true} end
    end
  end
  -- Doors of Map markers that lead into a house far away: name of the kind there -> the house.
  local LEADS = {church = "church", court = "court", school = "class"}
  R.LEADS = LEADS
  function R.doors(list)                          -- {what, name, x, y, ground}: once, when Map markers has told them
    if R.far or not houses.church then return 0 end
    R.far = {}
    for _, s in ipairs(list) do
      local o = houses[LEADS[s.what] or ""]
      if o and o.x and not tostring(s.name):find("Abandoned", 1, true) and not tostring(s.name):find("Library", 1, true) then      -- a ruin, and no school
        local r = {id = o.id .. #R.far + 1, plan = o.plan, use = o.use, x = o.x, y = o.y, z = o.z, way = o.way, step = 0, name = s.name, far = true, house = true, door = {x = s.x, y = s.y, z = tonumber(s.ground) or 0}}
        R.far[#R.far + 1], R.list[#R.list + 1] = r, r
        lies(r)
      end
    end
    return #R.far
  end

  local function around(p, most, fn)              -- the best of the rooms near p: fn says how far, or nil
    local best, far
    for i = -1, 1 do for j = -1, 1 do
      for _, r in ipairs(squares[square(p.x + i * SQUARE, p.y + j * SQUARE)] or {}) do
        local d = fn(r)
        if d and d <= most and (not far or d < far) then best, far = r, d end
      end
    end end
    return best, far
  end
  -- A counter of the game serves there: the small room of that kind steps back, unless the switch brings it back.
  local function second(r)
    if cfg.beside or r.house then return false end
    if r.spare == nil then r.spare = H.real.beside(r.use, r.door) ~= nil end
    return r.spare
  end
  R.second = second
  local function level(r, p) return math.abs(p.z - r.door.z - HOLD) < (r.far and 12 or 2) end      -- on the floor of that door. One of Map markers was set on a map by hand
  local function nearest(p, most)                 -- rooms lie above each other, too: the one of your floor
    return around(p, math.max(most, REACH), function(r)
      if not level(r, p) or second(r) then return nil end
      local d = S.far(p, r.door) + (r.far and 0 or math.abs(p.z - r.door.z - HOLD) * 0.5)
      return d <= (r.far and math.max(most, REACH) or most) and d or nil
    end)
  end
  R.nearest = nearest
  local function covers(r, p) local x, y, z = within(r, p); local o = r.plan.size; return x > o[1] and x < o[2] and y > 0.1 and y < o[3] and z > -1.5 and z < 3 end
  local function general(r) return r.name or r.plan.name or H.BY[r.use].name end
  R.general = general

  -- ---------------------------------------------------------------- setting up and taking away
  local at                                        -- the room we are at: {r, things, fails, ready, since, name, place}
  -- A star without a deed and without a witness, seconds after you came in: the game watches that place (three rooms on 2026-12-26). It stays shut
  -- for a week. With a weapon in your hand, or somebody hurt, it was you.
  local my = H.my
  my.watched = type(my.watched) == "table" and my.watched or {}
  local WEEK, SOON = 7, 3000                      -- days; ms after you came in: a star that is there sooner is from the street (those three took 4.7 to 9 s)
  local function watched(id) local d = tonumber(type(my.watched) == "table" and my.watched[id]) return d ~= nil and math.abs(S.day() - d) < WEEK end
  local called = -1e9                             -- a mod said the next star is its own: not the fault of the room
  vh.on("police_called", function() called = vh.ticks() end)
  local function noDeed(a, me)
    if vh.ticks() - called < 15000 then return false end
    if n("WEAPON::IS_PED_ARMED", me, 7) == true then return false end
    for _, q in ipairs(a and a.people or {}) do
      if not S.alive(q.ped) or n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", q.ped, me, true, true) == true then return false end
    end
    return true
  end
  local inside, moving, bad = nil, false, {}      -- the room you are in: {r, from, at, and what light() keeps}; behind the dark picture; id -> it did not hold somebody
  local front                                     -- the room whose front you stand at: {r, name, place, shut, till, since}
  local prompts = {}
  R.now = function() return at, inside, moving, front end
  local function quiet() for _, id in pairs(prompts) do vh.note_close(id) end prompts = {} end
  -- A block is made this far under its place and comes up finished: it lies flat until it is turned, and one that lay on the pavement for that
  -- moment pushed you through the ground, or three metres up (market2 and wear1 in the game, 2026-12-25).
  local BELOW = 14
  R.BELOW = BELOW
  local function set(o)
    n("ENTITY::SET_ENTITY_ROTATION", o.e, {x = o.stands and math.pi / 2 or 0.0, y = 0.0, z = o.turn}, 2, true)
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", o.e, o.p, false, false, false, 0.0)
  end
  local function sits(o)                          -- where it shall be, and upright or flat as it shall be; what the game does not say counts as yes
    local p, top = S.pos(o.e), n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", o.e, {x = 0.0, y = 0.0, z = 1.0})
    if not p or not top then return true end
    return S.far(p, o.p) < 0.1 and math.abs(p.z - o.p.z) < 0.1 and math.abs(top.z - p.z - (o.stands and 0 or 1)) < 0.1
  end
  local function straight(a)                      -- one wall of phones1 stayed flat, and the shopkeeper stood on it: whatever does not sit is set again
    local again = 0
    for _ = 1, 4 do
      local odd = 0
      for _, o in ipairs(a.set) do if S.there(o.e) and not sits(o) then odd = odd + 1; set(o) end end
      if odd == 0 then break end
      again = again + odd
      vh.wait(100)
      if at ~= a then return end
    end
    if again > 0 then H.log("%s: %d times something had to be set again", a.r.id, again) end
    a.again = again
  end
  local function put(b, r)                        -- {S or T, f or w, x, y, z, degrees}: it holds you and is not seen. {name, x, y, z, degrees}: a thing
    local holds = MODEL[b[1]]
    local stands, i = holds and b[2] == "w", holds and 3 or 2
    local key = KEY[b[1]] or vh.find_model(holds or b[1])
    local p = world(r, b[i], b[i + 1], holds and not stands and b[i + 2] - 0.1 or b[i + 2])
    local e = key and vh.spawn_object(key, {x = p.x, y = p.y, z = p.z - BELOW})
    if not e or e == 0 then return nil end
    n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
    local o = {e = e, p = p, stands = stands, turn = r.way + math.rad(b[i + 3])}
    set(o)
    if holds then n("ENTITY::SET_ENTITY_VISIBLE", e, false) end
    return e, o
  end
  local function strike(why)
    if not at then return end
    local a = at
    at = nil
    quiet()
    for _, q in ipairs(a.people or {}) do S.leave(q, "gone", "now") end
    for _, e in ipairs(a.things) do if S.there(e) then vh.delete(e) end end
    if a.door and S.there(a.door) then vh.delete(a.door) end
    H.log("%s: taken away, %s", a.r.id, why)
  end
  local function placeOf(r)                       -- the shop that Map markers knows here, and what this one is called
    local o = KIND[r.use]
    local s = not r.house and H.nearest(world(r, 0, -0.8), 12, function(q) if o.like then return o.like[q.what] == true end return q.what == o.map end)
    return s and s.name or general(r), s
  end
  local function hours(r, s)                      -- open now, and until or from when
    local h = KIND[r.use].open
    if not cfg.hours or not h then return true end
    local hour = S.hour()
    local open = hour >= h[1] and hour < h[2] or hour + 24 < h[2]
    if s and s.open ~= nil then open = s.open end
    return open, (open and h[2] or h[1]) % 24
  end
  local function looks(seed)                      -- of two guests: people of this street in their own clothes, never the same twice, nobody on duty
    local out, had = {}, {}
    for _, p in ipairs(vh.nearby_people(120, 24)) do
      local key = vh.model_key(p)
      local name = string.lower(vh.model_name(key or 0) or "")
      if name:find("^a_") and name:find("casual", 1, true) and not had[name] and S.alive(p) and not (vh.has("story_person") and vh.story_person(p)) then
        had[name] = true
        out[#out + 1] = key
      end
    end
    for i = 0, 1 do
      local name = GUESTS[(seed // 11 + i) % #GUESTS + 1]
      if not had[name] then out[#out + 1] = name end
    end
    return out
  end
  -- Somebody comes 0.3 m over the floor, and a posture that begins before they have come down holds them there: four of forty clerks stood in the
  -- air on 2026-12-26 (1.35 and 1.52 m instead of 1.0).
  local function down(r, q, x, y, z)
    local p = S.there(q.ped) and S.pos(q.ped)
    if p and math.abs(p.z - world(r, x, y, z + 1).z) > 0.15 then n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", q.ped, world(r, x, y, z + 1.02), false, false, false, 0.0) end
  end
  -- Set down right after their posture was asked for, they faced the north and kept that: turning them and the same posture once more changed it for
  -- 2 of 17. On the street, where nobody is set down, a posture may begin at once (question 394). So first down, then the turn, and the posture a
  -- little later: three lobbies that were all wrong before stood right (2026-12-26, question 363).
  R.STILL = 600                                   -- ms between the turn and the posture
  local function begin(a, q, way, pose, x, y, z)
    down(a.r, q, x, y, z)
    n("ENTITY::SET_ENTITY_HEADING", q.ped, way)
    vh.after(R.STILL, function()
      if at ~= a or q.over or not S.alive(q.ped) then return end
      q.pose = S.pose(q.ped, pose, function(name, ok) q.pose, q.posed = name, ok end)
    end)
  end
  R.FACE = {2500, 5000, 8000}                     -- ms after they were made: whoever stands wrong all the same is taken out of it and begins again
  local function facing(a, q, way, pose, x, y, z)
    for _, ms in ipairs(R.FACE) do
      vh.after(ms, function()
        if at ~= a or q.over or not S.alive(q.ped) or not q.pose or not S.runs(q.ped, q.pose) then return end
        local now = n("ENTITY::GET_ENTITY_HEADING", q.ped)
        local off = type(now) == "number" and (now - way + math.pi) % (2 * math.pi) - math.pi or 0
        if math.abs(off) < 0.35 then return end
        H.log("%s: somebody in \"%s\" stood %.0f degrees off after %.1f s, posture begun again", a.r.id, q.pose, math.deg(off), ms / 1000)
        n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", q.ped, true, false)
        begin(a, q, way, pose, x, y, z)
      end)
    end
  end
  local function people(a)
    local r, o, k, counter = a.r, a.r.plan, KIND[a.r.use], H.BY[a.r.use]
    a.people = {}
    if not a.place and not r.house then return end
    local who = a.place and H.people.who(a.place)
    local seed = H.mix(r.id, S.day(), S.hour())
    local function one(x, y, turn, model, pose, name, guest, z)
      if #a.people > 0 and R.pace > 0 then vh.wait(50) end                      -- half a second each: the menu gets its turn in between
      if at ~= a then return end
      local way = (r.way + math.rad(turn)) % (2 * math.pi)
      local q, why = S.person{model = model, at = world(r, x, y, (z or 0) + 0.05), heading = way, name = name, guest = guest}
      if q then a.people[#a.people + 1], q.way = q, way; begin(a, q, way, pose, x, y, z or 0); facing(a, q, way, pose, x, y, z or 0) else H.log("%s: nobody at %.1f %.1f: %s", r.id, x, y, tostring(why)) end
      return q
    end
    local staff = k.staff
    if staff and o.staff and not (counter and counter.staff == false) then
      a.staff = one(o.staff[1], o.staff[2], o.staff[3], MEN[who] and {"a_m_x_kl_genshopkeeper_00"} or {staff[seed // 7 % #staff + 1], "a_f_x_kl_genshopkeeper_00"}, k.pose or "counter", who, true, o.staff[4])
    end
    for _, name in ipairs(a.want) do
      local s, from = o.spots[name], name == "other" and r.use == "cell" and WHO.mate or WHO[name]      -- in the prison the other one at the table is an inmate
      if s and from then one(s.x, s.y, s.turn, {from[(seed // 3 + #a.people) % #from + 1], from[1]}, s.pose, nil, true, s.z) end
    end
    local many = cfg.guests and r.use ~= "fence" and math.min(#o.guests, seed % 3) or 0
    local from = many > 0 and looks(seed) or {}
    for i = 1, many do
      local g = o.guests[i]
      if from[i] and S.room() > 0 then one(g[1], g[2], g[3], from[i], g[4]) end
    end
    if R.more then R.more(a, one) end             -- houses.lua: a service in the church
  end
  R.GUESTS = GUESTS
  local offer
  local function overDoor(r, b)                   -- a curtain where the door is: that one is left out
    return b ~= nil and not r.house and b[1] == "mint_dd_curtain_01a" and math.abs(b[2] - R.entry(r)[1]) < 1.85
  end
  R.overDoor = overDoor
  local function doorOf(a)                        -- the door you came through, seen from inside; without it the room is as good
    local key = vh.find_model((a.r.use == "flat" or a.r.use == "hotel") and DOOR.home or DOOR.other)
    local p = world(a.r, R.entry(a.r)[1] + 0.5, 0.24, 0.0)
    local e = key and vh.spawn_object(key, {x = p.x, y = p.y, z = p.z - BELOW})
    if not e or e == 0 then return H.log("%s: no door on the inside", a.r.id) end
    if at ~= a then return vh.delete(e) end
    n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
    n("ENTITY::SET_ENTITY_ROTATION", e, {x = 0.0, y = 0.0, z = a.r.way}, 2, true)
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", e, p, false, false, false, 0.0)
    a.door = e
  end
  -- Some things, then the game goes on. all: the rest at once, behind the dark picture; the one that is being made meanwhile is waited for.
  local function build(a, all)
    local made = 0
    while at == a and not a.ready do
      while overDoor(a.r, a.r.plan.blocks[a.next]) do a.next = a.next + 1 end
      if a.next <= #a.r.plan.blocks then
        local b = a.r.plan.blocks[a.next]
        a.next, a.busy = a.next + 1, true
        local e, o = put(b, a.r)
        if at ~= a then if e then vh.delete(e) end return end
        a.busy = nil
        if e and isWall(b[1]) then a.wall = {e = e, since = vh.ticks()} end
        if e then a.things[#a.things + 1], a.set[#a.set + 1] = e, o elseif MODEL[b[1]] then a.fails, a.next = a.fails + 1, a.next - 1 else a.without = b[1] end      -- a thing to look at may be missing
        if a.fails >= 5 then bad[a.r.id] = true; H.log("%s: the game makes no %s", a.r.id, MODEL[b[1]]); return strike("setup") end
        if not all then
          if a.quick then return end              -- somebody goes in: the rest comes in the dark
          made = made + 1
          if not e or made >= R.many then return vh.after(e and R.pace or 500, function() if not a.quick then build(a, R.pace == 0) end end) end
        elseif not e then vh.wait(300) end
      elseif a.crew or a.busy then                -- the other one is at it
        if not all then return end
        vh.wait(50)
      else
        a.crew = true
        straight(a)
        if at == a and not a.r.house then doorOf(a) end
        if at == a then people(a) end
        if at ~= a then for _, q in ipairs(a.people or {}) do S.leave(q, "gone", "now") end return end
        a.ready = true
        H.log("%s, %s: %d things and %d people in %d ms%s", a.r.id, a.r.use, #a.things, #a.people, vh.ticks() - a.since, a.without and ", without " .. a.without or "")
      end
    end
  end
  local function start(r, name, place, want)      -- want: names of spots where somebody shall stand
    at = {r = r, things = {}, set = {}, next = 1, fails = 0, since = vh.ticks(), name = name, place = place, want = want or {}}
    local a = at
    vh.after(0, function() if not a.quick then build(a, R.pace == 0) end end)
  end

  -- ---------------------------------------------------------------- in and out
  -- most: tenths of a second to wait for the ground. tend: called meanwhile, at least every 0.6 s. True when the ground or the floor holds you there
  local function stand(p, heading, most, tend)
    tend = tend or function() end
    local ped = S.me()
    if not ped then return false end
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    n("STREAMING::REQUEST_COLLISION_AT_COORD", p)
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = p.x, y = p.y, z = p.z + HOLD + 0.1}, false, false, false, 0.0)
    if heading then n("ENTITY::SET_ENTITY_HEADING", ped, heading % (2 * math.pi)) end
    for _ = 1, most or 15 do tend(); vh.wait(100); if n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped) == true then break end end
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
    n("PHYSICS::ACTIVATE_PHYSICS", ped)           -- let go a hand's breadth over the floor somebody stays in the air: the push brings them down
    n("ENTITY::SET_ENTITY_VELOCITY", ped, {x = 0.0, y = 0.0, z = -0.5})
    if heading then n("ENTITY::SET_ENTITY_HEADING", ped, heading % (2 * math.pi)) end
    tend()
    vh.wait(600)
    -- the view only now: brought round in the same moment as you, it goes by where you looked before (three lobbies, 2026-12-26)
    if heading and S.alive(ped) then n("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", 0.0, 0.0) end
    return S.alive(ped) and math.abs(S.pos(ped).z - p.z - HOLD) < 0.45
  end
  local function travel(p)                        -- a room far away: you hang there, unseen, until the map around it is there
    local ped = S.me()
    if not ped then return end
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    n("STREAMING::REQUEST_COLLISION_AT_COORD", p)
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = p.x, y = p.y, z = p.z + HOLD + 0.1}, false, false, false, 0.0)
    local since = vh.ticks()
    for i = 1, LONG do vh.wait(100); if i > 5 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped) == true then break end end
    H.log("on the way: the map there took %d ms", vh.ticks() - since)
  end
  local function look() return n("GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX") or -1 end
  -- Twice a second. Lights that the menu holds in every picture of the game; from pictures of the game, 2026-12-25: 1,000 is hardly seen, 30,000
  -- lights a room well. Those pictures cut off whatever is brighter than white, so none of them says that something is too bright; the test
  -- measures it again. Without them: the look the game has for its own delicatessen, at a strength for the day and one for the night.
  R.EYE = 12                                      -- tenths of a second in the lit room before you see it
  R.SEEN = 6500                                   -- ms from the making of a wall until it is there to see: not yet after 5 s, there a second later (one cell, 2026-12-26)
  R.LIGHT = {day = 30000, night = 9000, colour = {255, 245, 232}, range = 8.0, look = 0x832E22BB, look_day = 1.0, look_night = 0.4}
  local function lamps(v)
    if not vh.has("hold_lights") or v.dark then return false end
    local hour, o, list = S.hour(), R.LIGHT, {}
    for i, l in ipairs(v.r.plan.lights) do
      local p, range = world(v.r, l[1], l[2], l[4] or v.r.plan.roof - 0.4), l[3] or o.range      -- a lamp higher up reaches further and is as much stronger
      list[i] = {x = p.x, y = p.y, z = p.z, r = o.colour[1], g = o.colour[2], b = o.colour[3], range = range, intensity = (hour >= 7 and hour < 19 and o.day or o.night) * (range / o.range) ^ 2}
    end
    local ok, frames, missed = vh.hold_lights(list, 1000)
    if ok then v.held, v.frames, v.missed = true, frames, missed elseif not v.held then v.dark = true; H.log("no lights held: %s", tostring(frames)) end
    return ok == true
  end
  local function light(v)
    if lamps(v) then return end
    local now, o = look(), R.LIGHT
    if v.lit and not v.look and now ~= -1 then v.look = now end                 -- the game gives it a number a moment later
    if now ~= -1 and now ~= v.look then v.other = true end                      -- another mod, the menu or a scene has the picture: hands off
    if v.other then return end
    local hour = S.hour()
    local strong = hour >= 7 and hour < 19 and o.look_day or o.look_night
    local lost = v.lit and v.look and now == -1                                 -- somebody clears every look: a few tries, then it stays dark
    if lost then v.lost = (v.lost or 0) + 1 end
    if (v.lost or 0) > 3 or v.lit == strong and not lost then return end
    n("GRAPHICS::_0xDF6B189FEBC2F881", o.look)
    n("GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH", strong)
    v.lit = strong
  end
  local function plainly(v)                       -- the picture of the street again, if it is still ours that is on
    if v.held then vh.hold_lights({}); v.held = nil end
    if v.lit and not v.other and (not v.look or look() == v.look) then n("GRAPHICS::CLEAR_TIMECYCLE_MODIFIER") end
    v.lit, v.look = nil, nil
  end
  local function apart(on) vh.emit("apart", {from = "shops.rooms", on = on, why = on and "room" or nil}) end      -- whoever goes with you waits outside
  local function dark(text, fn)
    if moving then return end
    moving = true
    quiet()
    vh.dim(1, 300, text)
    vh.after(350, function()
      local ok, why = pcall(fn)
      if not ok then
        H.log("error on the way: %s", tostring(why))
        local ped = S.me()
        if ped then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false) end
      end
      moving = false
      vh.dim(0, 450)
      offer()
    end)
  end
  local function free(text)                       -- you are out: why, for the log
    if not inside then return end
    local v = inside
    inside = nil
    plainly(v)
    apart(false)
    H.log("%s: out, %s%s", v.r.id, text, v.frames and string.format(", lights in %d pictures, %d missed", v.frames, v.missed or 0) or "")
    if R.gone then R.gone(v) end
    if v.by then vh.emit("inside_left", {["for"] = v.by, id = v.r.id, why = text}) end
    if not moving then offer() end                -- else the end of the dark picture does it
  end
  function R.leave(why, text, to)                 -- to: {x, y, z of the ground, h}, else where you came from
    local v = inside
    if not v or moving then return end
    if H.visit then H.leave() end
    if R.gone then R.gone(v) end
    dark(text or "Going out ...", function()
      if inside ~= v then return end              -- a save was loaded in the dark: you are somewhere else now
      to = to or v.from or v.r.door
      stand(to, to.h or not v.r.house and v.r.way + math.pi or nil, v.r.house and LONG or nil)
      free(why)
    end)
  end
  local function why(r, empty)                    -- why nobody can go in now, or nil. empty: nobody shall serve you there
    if not cfg.rooms then return "Switched off" end
    if H.BY[r.use] and not empty then return H.why(H.BY[r.use]) end
    if H.inMission() then return "Not in a mission" end
    if not S.alive(S.me()) then return "Not now" end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) or 0) > 0 then return "Not while the police are after you" end
  end
  -- Still dark: how far the camera hangs behind you. In a hair salon it sat in your neck in four runs, and neither the model nor the map has anything there (2026-12-27).
  -- Then you look another way, and if that does not help either you begin at the counter. go(): still the same room, and the light goes on.
  local function roomy(v, spot, turn, go)
    local r, o = v.r, v.r.plan.order
    local function far(other)                     -- other: another way than the planned one
      local c, ped = n("CAM::GET_GAMEPLAY_CAM_COORD"), S.me()
      local p = ped and S.pos(ped)
      if not (p and type(c) == "table" and c.x) then return nil end
      -- Far away and looking past you is no better: in the workshop of the prison you were not in the picture at all (2026-12-27).
      local rot, d = n("CAM::GET_GAMEPLAY_CAM_ROT", 2), math.sqrt((c.x - p.x) ^ 2 + (c.y - p.y) ^ 2)
      local off = type(rot) == "table" and rot.z and d > 0.2 and (rot.z - math.atan(c.x - p.x, p.y - c.y) + math.pi) % (2 * math.pi) - math.pi or 0
      if math.abs(off) > 0.7 then return 0, string.format(" but looks %.0f degrees past you", math.deg(off)) end
      -- In the same workshop it hung behind the boxes on a table (04:57): the furniture we know of must not stand in between.
      if other and d > 0.2 then
        local px, py = within(r, p) local cx, cy = within(r, c)
        for _, b in ipairs(r.plan.blocks) do if b[1] == "T" then
          local x, y = tonumber(b[3]), tonumber(b[4])
          local k = math.max(0, math.min(1, ((x - px) * (cx - px) + (y - py) * (cy - py)) / (d * d)))
          if k > 0 and (px + k * (cx - px) - x) ^ 2 + (py + k * (cy - py) - y) ^ 2 < 0.45 ^ 2 then return 0, string.format(" but something stands in between (%.1f %.1f)", x, y) end
        end end
      end
      return d, ""
    end
    local function look(way)
      local ped = S.me()
      if not ped then return nil end
      n("ENTITY::SET_ENTITY_HEADING", ped, (r.way + math.rad(way)) % (2 * math.pi))
      for _ = 1, 2 do if not go() then return nil end vh.wait(100) end
      n("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", 0.0, 0.0)
      for _ = 1, 3 do if not go() then return nil end vh.wait(100) end
      return far(way ~= turn)
    end
    local first = far()
    if not first or first >= 0.9 then return end
    local best, most, said = turn, first, string.format("%.0f: %.1f m", turn, first)
    for _, by in ipairs({35, -35, 70, -70, 100, -100}) do
      local d, past = look(turn + by)
      if not d then return end
      said = said .. string.format(", %.0f: %.1f m%s", turn + by, d, past)
      if d > most + 0.2 then best, most = turn + by, d end
      if most >= 0.9 then break end
    end
    if most < 0.9 and o and r.plan.staff then
      local to = math.deg(math.atan(o[1] - r.plan.staff[1], r.plan.staff[2] - o[2]))
      local held = stand(world(r, o[1], o[2], 0.02), r.way + math.rad(to), nil, go)
      local d = held and go() and look(to)
      said = said .. string.format(", at the counter: %s", d and string.format("%.1f m", d) or "no")
      if d and d > most + 0.2 then best, v.moved = to, true elseif go() then stand(spot, r.way + math.rad(best), nil, go) end
    end
    local last, past = nil, ""
    if go() and not v.moved then last, past = look(best) end
    v.turn = best
    H.log("%s: the camera hung %.1f m behind you; tried %s; now %.0f degrees%s%s", r.id, first, said, best, v.moved and ", at the counter" or "", last and string.format(", %.1f m%s", last, past) or "")
  end
  local loads, coming = 0, nil                    -- saves loaded so far: what began before the last one is over; whoever brings you in just now
  -- o: {name, place, from = {x, y, z of the ground, h}, text, and for another part: by, spot, want, to, done(ok, why)}
  local function into(r, o)
    local turn = loads
    local function no(text, words) if o.done then o.done(false, text) elseif words then H.say(words) end end
    coming = o
    dark(o.text or "Going in ...", function()
      if loads ~= turn then return no("load") end
      local was, e = inside, R.entry(r)
      if was then plainly(was); if R.gone then R.gone(was) end; inside = nil end      -- from one room into the next
      if at and (at.r ~= r or o.by) then strike("another room") end
      local here = S.me() and S.pos(S.me())
      local away = here and S.far(here, r) > 60
      if away then travel(world(r, e[1], e[2], 0.02)) end
      if loads ~= turn then return no("load") end
      if not at then start(r, o.name, o.place, o.want) end
      local a = at
      a.quick, a.empty = true, o.empty
      for _ = 1, 40 do if not a.busy then break end vh.wait(50) end
      build(a, true)
      if at ~= a or loads ~= turn then            -- nothing holds you there, or a save was loaded meanwhile
        if loads == turn and (away or was) then stand(o.from, o.from.h, LONG) end
        if was then apart(false) end
        return no(loads == turn and "setup" or "load", a.fails >= 5 and "this door does not open today" or nil)
      end
      local s = o.spot and r.plan.spots[o.spot] or {x = e[1], y = e[2], z = 0, turn = R.first(r)}
      -- The light is on before you are in, and the picture stays black a moment longer: the eye of the game had got used to the dark, and the
      -- room was as good as white for four seconds (measured on 2026-12-25).
      local v = {r = r, from = o.from, by = o.by, over = o.over}
      local spot = world(r, s.x, s.y, s.z + 0.02)
      local held = stand(spot, r.way + math.rad(s.turn), nil, function() light(v) end)
      if not held and at == a and loads == turn and S.alive(S.me()) then      -- the first church did, with all its blocks in place (2026-12-26)
        local near, far
        for _, q in ipairs(a.set) do if not q.stands and S.there(q.e) then local d = S.far(q.p, spot) + math.abs(q.p.z - spot.z) if not far or d < far then near, far = q, d end end end
        local z = near and S.pos(near.e)
        H.log("%s: fell to %.2f; the floor under it lies at %s, wanted %.2f, %.1f m off; once more", r.id, S.pos(S.me()).z, z and string.format("%.2f", z.z) or "?", near and near.p.z or 0, far or -1)
        for _, q in ipairs(a.set) do if S.there(q.e) then n("ENTITY::SET_ENTITY_COLLISION", q.e, true, true, true) n("ENTITY::FREEZE_ENTITY_POSITION", q.e, false) set(q) n("ENTITY::FREEZE_ENTITY_POSITION", q.e, true) end end
        vh.wait(300)
        if at == a and loads == turn then held = stand(spot, r.way + math.rad(s.turn), 40, function() light(v) end) end
        H.log("%s: the second time it %s", r.id, held and "holds" or "does not hold either")
      end
      for _ = 1, held and R.EYE or 0 do if at ~= a or loads ~= turn then break end light(v); vh.wait(100) end
      if held and not o.spot and at == a and loads == turn then
        roomy(v, spot, s.turn, function() light(v) return at == a and loads == turn end)
      end
      if held and a.wall and not a.wall.seen then
        local w, shape = a.wall, nil
        w.seen = true
        while at == a and loads == turn and vh.ticks() - w.since < R.SEEN do
          if not shape and n("ENTITY::DOES_ENTITY_HAVE_DRAWABLE", w.e) == true then shape = vh.ticks() - w.since end
          light(v); vh.wait(100)
        end
        H.log("%s: shown %d ms after its walls were made; the game says they have a shape: %s", r.id, vh.ticks() - w.since, shape and "after " .. shape .. " ms at the latest" or "no")
      end
      if at ~= a or loads ~= turn then plainly(v) return no("load") end
      if not held then plainly(v) end
      if held then
        v.at, v.heard, inside = vh.ticks(), vh.ticks(), v
        apart(true)
        light(inside)
        H.log("%s: in%s", r.id, o.by and ", for " .. o.by or "")
        if o.done then o.done(true) end
      else
        H.log("%s: the floor did not hold you: %.2f instead of %.2f", r.id, S.pos(S.me()).z, r.z + HOLD)
        bad[r.id] = true
        front = nil
        stand(o.from, o.from.h or r.way + math.pi, away and LONG or nil)
        strike("floor")
        if was then apart(false) end
        no("floor", "this door stays shut today")
      end
    end)
  end
  local function here(back)                       -- where you stand; back: you look the other way when you come out again
    local ped = S.me()
    local p = S.pos(ped)
    return {x = p.x, y = p.y, z = p.z - HOLD, h = back and (n("ENTITY::GET_ENTITY_HEADING", ped) or 0) + math.pi or nil}
  end
  function R.enter()
    local f = front
    if not f or inside or moving then return end
    if f.shut then return H.say(f.till and string.format("%s: closed, opens at %d:00", f.name, f.till) or f.name .. ": closed until the storm is over") end
    local no = why(f.r)
    if no then return H.say(no) end
    into(f.r, {name = f.name, place = f.place, from = here(f.r.house)})
  end

  -- Another part brings you in: the court to a hearing, the prison into the cell. You are held there, without a key at the door, until it lets go.
  --   "inside_go"     {from = part, id = a name of houses.txt, spot = where you stand, people = {"clerk", ...}, text = words of the dark picture}
  --   "inside_ready"  {["for"] = part, id, ok, why, spots = {name = {x, y, z, h}}}      always comes. Not ok: you stand where you stood
  --                   or, instead of id, room = an id out of the list "rooms": any room you can walk into, as an empty one. Nobody works there, its
  --                   hours do not count; the answer has use = what kind it is, and the spots door, counter, back, left and right. wait = ms the
  --                   picture stays dark once you are in, for whatever the other part puts there
  --   "inside_leave"  {from = part, to = {x, y, z of the ground, h}}      without `to` you stand where you came from. here = true: let go on the spot
  --   "inside_hold"   {from = part}      every five seconds while you are in there; without it for twenty the door has a key again
  --   "inside_ask"    {} -> "inside_state" {list = names of the rooms there are now}       house.lua, in the other parts, does all of this
  --   "inside_left"   {["for"] = part, id, why}      you are out, whoever did it: done, mission, fell, switch, load, dead, moved
  local function byId(id) for _, r in ipairs(R.list) do if r.id == id and not r.far then return r end end end
  local function corners(r)                       -- places in there where you can stand
    local b, e, o, out = r.plan.box, R.entry(r), r.plan.order, {}
    local function at_(name, x, y, turn) local p = world(r, x, y, 0); out[name] = {x = p.x, y = p.y, z = p.z, h = r.way + math.rad(turn)} end
    at_("door", e[1], math.min(e[2], 1.2), 180)
    at_("back", (b[1] + b[2]) / 2, b[4] - 0.4, 180)
    at_("left", b[1] + 0.4, (b[3] + b[4]) / 2, -90)
    at_("right", b[2] - 0.4, (b[3] + b[4]) / 2, 90)
    if o then at_("counter", o[1], o[2], 0) end
    return out
  end
  vh.on("inside_go", function(_, v)
    if type(v) ~= "table" or type(v.from) ~= "string" then return end
    local room = v.id == nil and v.room ~= nil and byId(tostring(v.room)) or nil
    local r = room or houses[tostring(v.id)]
    local function answer(ok, no)
      local spots = ok and room and corners(room) or {}
      if ok then for name, s in pairs(r.plan.spots) do local p = world(r, s.x, s.y, s.z); spots[name] = {x = p.x, y = p.y, z = p.z, h = r.way + math.rad(s.turn)} end end
      vh.emit("inside_ready", {["for"] = v.from, id = v.id or v.room, ok = ok, why = no, spots = spots, use = room and room.use, name = room and general(room)})
      local ms = ok and math.min(3000, tonumber(v.wait) or 0) or 0
      if ms > 0 then vh.wait(ms) end
    end
    local no = not (r and r.x) and "no such room" or bad[r.id] and "floor" or (moving or inside and inside.by ~= v.from) and "busy" or why(r, room ~= nil)
    if no then H.log("%s is not opened for %s: %s", tostring(v.id), v.from, no) return answer(false, no) end
    local want = {}
    for _, name in ipairs(type(v.people) == "table" and v.people or {}) do want[#want + 1] = tostring(name) end
    into(r, {name = general(r), from = inside and inside.from or here(), text = type(v.text) == "string" and v.text:sub(1, 60) or nil, by = v.from, empty = room ~= nil, spot = v.spot, want = want, done = answer})
  end)
  vh.on("inside_ask", function()
    local list = {}
    for id, r in pairs(houses) do if cfg.rooms and r.x and not bad[id] then list[#list + 1] = id end end
    vh.emit("inside_state", {from = "shops", list = list})
  end)
  vh.on("inside_hold", function(_, v) if type(v) == "table" and inside and inside.by == v.from then inside.heard = vh.ticks() end end)
  vh.on("inside_leave", function(_, v)
    if type(v) ~= "table" then return end
    if v.here == true and inside and v.from and inside.by == v.from then return free("done") end
    local over = {to = type(v.to) == "table" and tonumber(v.to.x) and tonumber(v.to.y) and tonumber(v.to.z) and v.to or nil}
    if inside and inside.by == v.from and v.from then inside.over = over; if not moving then R.leave("done", nil, over.to) end
    elseif moving and coming and coming.by and coming.by == v.from then coming.over = over end      -- on the way in: out again at the next look
  end)
  function R.again() offer() end                  -- the keys once more: houses.lua has another one
  offer = function()
    quiet()
    if moving or not vh.has("prompt") then return end
    if inside then
      local r, o, k = inside.r, inside.r.plan, H.BY[inside.r.use]
      local e = R.entry(r)
      if not at or at.r ~= r or inside.by then return end
      if R.extra then R.extra(prompts, inside, at) end      -- houses.lua: what there is to do in a church
      prompts.out = vh.prompt{text = "Go outside", at = world(r, e[1], math.min(e[2], 1.2), HOLD), radius = 1.3, on_use = function() R.leave("door") end}
      local spot = o.order or k and k.staff == false and {e[1], e[2] + 0.6}
      if k and not k.shut and spot and (at.staff and S.alive(at.staff.ped) or k.staff == false) then
        prompts.order = vh.prompt{text = r.house and "Talk to the teacher" or k.ask, at = world(r, spot[1], spot[2], HOLD), radius = 1.4, on_use = function()
          local ok, no = H.enter(k, at.place)
          if not ok then H.say(no) end
        end}
      end
    elseif front then
      local f = front
      local text = not f.shut and "Go in: " .. f.name or f.till and string.format("%s: closed, opens at %d:00", f.name, f.till) or f.name .. ": closed until the storm is over"
      prompts.into = vh.prompt{text = text, at = {x = f.r.door.x, y = f.r.door.y, z = f.r.far and S.pos(S.me()).z or f.r.door.z + HOLD}, radius = f.r.far and REACH or 2.2, on_use = R.enter}
    end
  end

  -- ---------------------------------------------------------------- twice a second
  local function standing(r)                      -- you are at the front of r, or of none: its name, its hours, its key
    if not r then if front then front = nil; if not inside then quiet() end end return end
    local name, s = placeOf(r)
    local open, till = hours(r, s)
    local storm = H.storm() == "on" and r.use ~= "hotel" and r.use ~= "flat" and r.use ~= "church"
    local shut = not open or storm
    if front and front.r == r and front.name == name and front.shut == shut then return end
    local new = not front or front.r ~= r
    local c = r.plan.order or R.entry(r)
    local p = world(r, c[1], c[2], 1)
    front = {r = r, name = name, shut = shut, till = not storm and till or nil, since = new and vh.ticks() or front.since, place = H.BY[r.use] and H.place(r.use, name, p.x, p.y, p.z) or nil}
    if at and at.r == r then at.name, at.place = name, front.place end
    if not inside then offer() end
  end
  function R.holds(p)                             -- the prompt of the street steps back: you are inside, or at the front of a room you can walk into
    return moving or inside ~= nil or front ~= nil and S.far(p, front.r.door) < (front.r.far and REACH or 3) and level(front.r, p)
  end
  local dueAt = -1e9                              -- a hearing waits for you at this door: Record and court has the key there
  vh.on("court_state", function(_, v) if type(v) == "table" then dueAt = v.due == true and vh.ticks() or -1e9 end end)
  local toldAt = 0
  local function tick(now)
    if moving then return end
    local ped = S.me()
    local p = ped and S.pos(ped)
    if not p then return end
    if inside then
      local v = inside
      if not S.alive(ped) then return free("dead") end
      if v.over then return R.leave("done", nil, v.over.to) end
      if v.by and now - v.heard > 20000 then H.log("%s: nothing more from %s, the door is open", v.r.id, v.by); v.by = nil; offer() end
      if not cfg.rooms then return R.leave("switch") end
      local x, y, z = within(v.r, p)
      if S.far(p, v.r) > 40 then return free("moved") end      -- a mission, the menu, another mod
      if H.inMission() then return R.leave("mission") end
      local stars = not v.by and n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0
      if stars > 0 then
        if not v.r.house and now - v.at >= SOON and (stars == 1 or stars >= 4) and noDeed(at, ped) then      -- one: a guarded door; four at once: ground that is closed off, the airport for one
          if type(my.watched) ~= "table" then my.watched = {} end
          my.watched[v.r.id] = S.day()
          H.save()
          H.log("%s: %d stars without a deed, %.1f s after you came in; not offered for %d days", v.r.id, stars, (now - v.at) / 1000, WEEK)
        end
        return R.leave("stars", "You are thrown out ...")        -- whoever holds you there sees to it
      end
      local o = v.r.plan.size
      if x < o[1] - 0.5 or x > o[2] + 0.5 or y < -0.4 or y > o[3] + 0.6 or z < 0.2 or z > 3.2 then return R.leave("fell") end
      if prompts.order and at and at.staff and not S.alive(at.staff.ped) then      -- whoever lies behind the counter serves nobody (until 2026-12-31 the page still opened)
        vh.note_close(prompts.order)
        prompts.order = nil
        if H.visit then H.leave() end
        H.say("nobody serves you here now")
      end
      light(v)
      n("PED::CLEAR_PED_WETNESS", ped)
      if now - toldAt >= 3000 then
        toldAt = now
        apart(true)
        local s = v.r.plan.staff
        if s and at and at.staff and at.r == v.r and S.alive(at.staff.ped) then down(v.r, at.staff, s[1], s[2], tonumber(s[4]) or 0) end
      end
      return
    end
    if at and not cfg.rooms then strike("switch") end
    if at and at.empty then strike("it was set up without anybody in it") end
    if at and S.far(p, at.r) > GONE then strike("distance") end
    local walks = cfg.rooms and not H.inMission() and not H.inMode() and S.alive(ped) and n("PED::IS_PED_ON_FOOT", ped) == true and not vh.paused()
      and (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) == 0      -- in a shop of the game: "Go in: Barber shop" came through its wall (2026-12-30)
    local r, far
    if walks then r, far = nearest(p, 8) end
    if r and (bad[r.id] or watched(r.id) or r.use == "court" and now - dueAt < 12000) then r = nil end
    if r and front and front.r ~= r and not bad[front.r.id] and not watched(front.r.id) and level(front.r, p) and S.far(p, front.r.door) < far + 0.7 then r, far = front.r, S.far(p, front.r.door) end      -- between two doors nothing flickers
    standing(r)
    if not r or r.far or front.shut or at and at.r == r or now - front.since < 600 then return end
    if far < 2.5 or (n("ENTITY::GET_ENTITY_SPEED", ped) or 0) < 0.8 then      -- whoever only walks by sets up nothing
      if at then strike("another room") end
      start(r, front.name, front.place)
    end
  end
  H.tick[#H.tick + 1] = tick
  R.tick = tick
  -- A save made in there, or the mod stopped while you are inside: without us there is no floor and no door.
  local function rescue(text)
    local ped = S.me()
    local p = ped and S.pos(ped)
    if not p then return false end
    local r = inside and inside.r or around(p, 1, function(q) return not q.far and covers(q, p) and 0 or nil end)
    for _, o in pairs(houses) do if not r and o.x and covers(o, p) then r = o end end
    if not r or not covers(r, p) then return false end
    local to = inside and inside.from or r.door or vh.road_near(p) or p      -- a room without a door of its own: the next street
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = to.x, y = to.y, z = to.z + HOLD + 0.1}, false, false, false, 0.0)
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
    H.log("%s: put out in front, %s", r.id, text)
    return true
  end
  function R.loaded()
    loads = loads + 1
    moving, bad, front = false, {}, nil
    free("load")
    strike("load")
    quiet()
    if rescue("load") then vh.after(700, function() local ped = S.me(); if ped and not inside then local q = S.pos(ped); stand({x = q.x, y = q.y, z = q.z - HOLD}) end end) end
  end
  function R.stopped()
    if inside then rescue("stopped") free("stopped") end
    strike("stopped")
    front = nil
    quiet()
  end
  function R.text()                               -- for the part's page
    if inside then return "you are in: " .. (at and at.name or general(inside.r)) end
    local p = S.me() and S.pos(S.me())
    local best, far
    if p then best, far = nearest(p, 64) end
    if not best then return "none within 64 m" end
    if bad[best.id] then return "it does not hold you, see the log" end
    if watched(best.id) then return "shut for some days: the police watch that place" end
    if at and at.r == best and at.ready then return "ready: " .. at.name end
    local imperial = vh.has("units") and vh.units() == "imperial"
    return string.format("%s, %.0f %s", (placeOf(best)), imperial and far * 1.0936 or far, imperial and "yd" or "m")
  end

  -- Map markers shows them on the map: it asks, and gets them in parts, because an event has room for 32 KiB.
  local EACH = 180
  local function tell(on)
    local list, parts = {}, {}
    for _, r in ipairs(on and R.list or {}) do
      if not second(r) then
        if #list == EACH then parts[#parts + 1] = list; list = {} end
        list[#list + 1] = {id = r.id, x = math.floor(r.door.x * 10) / 10, y = math.floor(r.door.y * 10) / 10, z = math.floor(r.door.z * 10) / 10, kind = KIND[r.use].map, name = general(r)}
      end
    end
    for _, d in ipairs(on and H.real and H.real.LIST or {}) do list[#list + 1] = {id = d.id, x = d.x, y = d.y, z = d.z, kind = KIND[d.use].map, name = d.name} end      -- a few more: there is room for them
    parts[#parts + 1] = list
    for i, l in ipairs(parts) do vh.after((i - 1) * 100, function() vh.emit("rooms", {from = "shops", part = i, parts = #parts, list = l}) end) end
  end
  vh.on("rooms_ask", function() tell(cfg.rooms) end)
  function R.tell() tell(cfg.rooms) end
  -- The churches, courts and schools of the map, once Map markers runs.
  vh.on("place_found", function(_, v)
    if type(v) == "table" and v["for"] == "shops.rooms" and type(v.list) == "table" and #v.list > 0 and R.doors(v.list) > 0 then H.log("%d doors lead into a room far away", #R.far); R.tell() end
  end)
  local function askDoors()
    if R.far or not next(houses) then return end
    if vh.better and vh.better.running("map-markers") then vh.emit("place_find", {["for"] = "shops.rooms", kinds = {"church", "court", "school"}, from = 0, to = 30000, most = 40}) end
    vh.after(20000, askDoors)
  end
  vh.after(3000, askDoors)
  return R
end
