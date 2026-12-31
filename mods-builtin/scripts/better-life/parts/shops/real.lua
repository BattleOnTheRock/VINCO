-- Shops and counters: receptions and counters the game has built itself, in halls and shops you walk into from the street. No picture goes dark, nobody is set down
-- and nothing is put there: somebody of the game sits at the desk, and the desk gets the counter of an office. The first four were seen in the
-- game on 2026-12-30: the floor holds, no star came, somebody sat there at eleven in the morning.
--   in the hours of the kind (rooms.lua), and only while somebody is at the desk. Else the smaller rooms of that kind are still there.
return function(vh, H)
  local S = H.S
  local D = {}
  -- kind, name, where they sit (height: of somebody who stands in there)
  D.LIST = {
    {use = "town", name = "City office, Harrelson Building", x = -883.6, y = 307.0, z = 3.0},
    {use = "law", name = "Harper Simmons Legal Services", x = -1476.9, y = 887.8, z = 3.7},
    {use = "insurance", name = "Insurance office, Limit Tower", x = -884.7, y = -134.7, z = 3.1},
    {use = "jobs", name = "Job centre, Cospace", x = -762.6, y = -172.0, z = 3.0},
    {use = "homes", name = "Estate agent, Caminos Associates", x = -2595.8, y = -3174.0, z = 9.2},      -- houses on its sign, leaflets of homes for sale
  }
  local REACH, DESK = 4.2, 2.6                    -- from you to them, over the desk; from the chair to whoever works there
  for i, d in ipairs(D.LIST) do d.id, d.place = "desk" .. i, H.place(d.use, d.name, d.x, d.y, d.z) end
  D.LIST[1].place.trade = true                    -- an authority of the state, by the sign in its hall: trade and permits come first there (offices.lua)

  function D.manned(d)                            -- somebody of the game is at that desk
    for _, q in ipairs(vh.nearby_people(REACH + DESK, 24)) do
      local p = S.alive(q) and S.pos(q)
      if p and S.far(p, d) <= DESK and math.abs(p.z - d.z) < 1.6 then return true end
    end
    return false
  end
  function D.open(d)
    local h = H.rooms.KIND[d.use].open
    local hour = S.hour()
    return not H.cfg.hours or hour >= h[1] and hour < h[2]
  end
  function D.at(p)                                -- the desk you stand at, if it serves you now
    if not H.cfg.rooms then return end
    for _, d in ipairs(D.LIST) do
      if S.far(p, d) <= REACH and math.abs(p.z - d.z) < 1.6 then return D.open(d) and D.manned(d) and d or nil end
    end
  end

  -- The counters of real shops and banks: where the tills and desks stand is known, which side is the customer's is not the same everywhere.
  -- So nobody asks: you stand within reach of one, and somebody who works there does, too. The door is the game's, and so are the hours:
  -- whoever is there sells. Tailors, hairdressers and tattoo studios are in the list as "theirs" only, there the game has its own service. Where the game
  -- was seen to open a menu of its own for such a shop, that one stays alone.
  -- SEEN: somebody was at work there in the game on 2026-12-30. A chain counts as a whole: all its places come from the same source. Beside
  -- these the small rooms of the same kind step back (rooms.lua).
  local SEEN = {["Fleeca Bank"] = true, Lombank = true, ["247"] = true, ["Pollo Diablo"] = true, ["Victoria Lee Jeweler"] = true, ["Easy Electronics"] = true, ["Buck's Pawn Shop"] = true, ["Tropik Haze"] = true, ["Uncle Jack's Liquor"] = true,
    ["Leroy's"] = true, ["Gifts A GoGo"] = true, ["Little Cuba Souvenirs"] = true, ["Lost Mines Souvenirs"] = true, ["Billie's Gift Shop"] = true, ["Coastal Souvenirs"] = true, ["Washed Ashore"] = true, ["Beach Please"] = true, ["Key Lento Kahuna"] = true,
    ["Hotel Sapphire"] = true, ["The High Life Hotel"] = true, ["High Tide Hotel"] = true, ["Rico Huxley Hotel"] = true}
  local AS, AROUND = {cafe = "food", fast = "food", fence = "pawn"}, 300      -- the kind of counter a room is a stand-in for; metres
  D.COUNTERS, D.THEIRS = {}, {}                   -- THEIRS: tailors, hairdressers and tattoo studios of the game. We never serve there, the small rooms beside them step back
  for line in (vh.read_file("counters.txt") or ""):gmatch("[^\r\n]+") do
    local kind, shop, tx, ty, tz = line:match("^theirs|(%l+)|([^|]+)|(%-?[%d.]+) (%-?[%d.]+) (%-?[%d.]+)$")
    if kind and H.BY[kind] then D.THEIRS[#D.THEIRS + 1] = {use = kind, name = shop, spots = {{x = tonumber(tx), y = tonumber(ty), z = tonumber(tz)}}, seen = true} end
    local use, name, list = line:match("^(%l+)|([^|]+)|(.+)$")
    if use and H.BY[use] then
      local c = {use = use, name = name, spots = {}, far = 0}
      for x, y, z in list:gmatch("(%-?[%d.]+) (%-?[%d.]+) (%-?[%d.]+)") do c.spots[#c.spots + 1] = {x = tonumber(x), y = tonumber(y), z = tonumber(z)} end
      local a = c.spots[1]
      if a then
        for _, s in ipairs(c.spots) do s.place = H.place(use, name, s.x, s.y, s.z) s.place.key = c.spots[1].place.key c.far = math.max(c.far, S.far(a, s)) end
        c.seen = SEEN[name] == true
        D.COUNTERS[#D.COUNTERS + 1] = c
      end
    end
  end
  function D.beside(use, p)                       -- a counter that was seen, of this kind and near this place, or nil
    for _, c in ipairs(D.COUNTERS) do
      if c.seen and c.use == (AS[use] or use) and S.far(p, c.spots[1]) <= AROUND then return c end
    end
    for _, c in ipairs(D.THEIRS) do if c.use == use and S.far(p, c.spots[1]) <= AROUND then return c end end
  end
  function D.near(p, within)                      -- the place of the nearest till with somebody to remember you, and the metres
    local best, far
    for _, c in ipairs(D.COUNTERS) do
      if H.BY[c.use].staff ~= false and H.switchedOn(H.BY[c.use]) and S.far(p, c.spots[1]) <= c.far + within then
        for _, s in ipairs(c.spots) do
          local d = S.far(p, s)
          if d <= within and math.abs(p.z - s.z) < 3 and (not far or d < far) then best, far = s.place, d end
        end
      end
    end
    return best, far
  end
  local NEAR, BANK, WORK = 3.2, 4.5, 2.4          -- from you to the till, to a desk of a bank, and from there to whoever works at it
  function D.spot(p)                              -- the counter you stand at, manned or not; and all its places within reach, the nearest first
    local best, at, least
    local all = {}
    for _, c in ipairs(D.COUNTERS) do
      local reach = c.use == "bank" and BANK or NEAR
      if S.far(p, c.spots[1]) <= c.far + reach then
        for _, s in ipairs(c.spots) do
          local d = math.abs(p.z - s.z) < 1.3 and S.far(p, s)
          if d and d <= reach then
            all[#all + 1] = {c = c, s = s, d = d}
            if not least or d < least then best, at, least = c, s, d end
          end
        end
      end
    end
    table.sort(all, function(a, b) return a.d < b.d end)
    return best, at, all
  end
  -- you: optional. Somebody whose model does not say "staff" works there as well when the till stands between you and them and they stand
  -- still (Tropik Haze, 2026-12-30: the seller was in the picture and was not known). Never somebody from the street, "a_".
  local function acrossFrom(you, s, q, p)
    local name = tostring(vh.model_name(vh.model_key(q) or 0) or ""):lower()
    if name:sub(1, 2) == "a_" or name:find("guard", 1, true) or name:find("security", 1, true) or name:find("cop", 1, true) or name:find("police", 1, true) then return false end
    return (you.x - s.x) * (p.x - s.x) + (you.y - s.y) * (p.y - s.y) < 0 and S.far(p, s) <= 2.0 and (H.n("ENTITY::GET_ENTITY_SPEED", q) or 0) < 0.3
  end
  function D.worker(s, inside, you)               -- who works at that place, or nil
    for _, q in ipairs(vh.nearby_people(BANK + WORK, 24)) do
      local p = S.alive(q) and not S.car(q) and S.pos(q)
      if p and S.far(p, s) <= WORK and math.abs(p.z - s.z) < 1.3 and (H.atWork(q, inside) or you and inside and acrossFrom(you, s, q, p)) then return q end
    end
  end
  -- A bank has up to nine desks: with their reach alone the key was there in half the hall. So you have to look at whoever serves you.
  local function facing(me, p, q)
    local h, to = tonumber(H.n("ENTITY::GET_ENTITY_HEADING", me)), S.pos(q)
    if not h or not to then return true end
    local x, y = to.x - p.x, to.y - p.y
    local l = math.sqrt(x * x + y * y)
    return l < 0.3 or l <= 3.2 and (-math.sin(h) * x + math.cos(h) * y) / l > 0.8      -- across a desk, 37 degrees to each side: with 53 and any distance it was there at 41 of 96 looks (23:44 on 2026-12-30)
  end
  D.facing = facing
  -- In a shop or a bank whose counters are known only these count. By the map alone "Go to the pharmacist" stood in a Lombank, for the pharmacy next door (2026-12-31).
  function D.within(p)
    for _, c in ipairs(D.COUNTERS) do
      if S.far(p, c.spots[1]) <= c.far + 7 then
        for _, s in ipairs(c.spots) do if S.far(p, s) <= 7 and math.abs(p.z - s.z) < 3 then return c end end
      end
    end
  end
  function D.counter(p, me)                       -- {use, place} when it serves you now
    local c, _, all = D.spot(p)
    if not c then return end
    local inside = H.indoors(me)
    for _, a in ipairs(all) do                    -- a shop with two tills has somebody at one of them (247, 2026-12-30: it was the other one)
      local k = H.BY[a.c.use]
      if H.switchedOn(k) and not (H.my.seen[k.id] and k.over) then
        local who = D.worker(a.s, inside, p)
        if who and (a.c.use ~= "bank" or facing(me, p, who)) then return {use = a.c.use, place = a.s.place} end
      end
    end
  end
  return D
end
