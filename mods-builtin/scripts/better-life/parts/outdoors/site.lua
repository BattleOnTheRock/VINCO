-- Outdoors, around the camp: camp sites, neighbours, a hike with three stops, mosquitoes, storms and a log for fishing.
--   a camp site   named places of the map (part Map markers). The road may be nearer there. A night costs a fee, or nothing with the camping
--                 permit of the town hall (event "city_permit"); that one is good in the parks as well
--   neighbours    somebody at the next tent, in the evening, at a site. They wait until you say hello
--   the hike      three places on the map one after the other, the last stretch on foot
--   mosquitoes    by water and in swamps, in the evening, without rain. A fire or a spray keeps them off
--   storms        Storm season tells of them ("storm_state"): what is not packed suffers
--   fishing       is the game's own, and it does not tell anybody what you caught: you write it down yourself

return function(vh, H)
  local S, n, Q = H.S, H.n, {}
  local SITES = {["Richard Barebone State Park"] = true, ["Grassrivers Visitor Center"] = true, ["Watson Bay Visitor Center"] = true, ["Paradise RV Park Bar"] = true, ["Cottonmouth Lake"] = true, ["Lake Tallaloko"] = true, ["Three Toe Lake"] = true,
    ["Tortoise Lake"] = true, ["Kalaga Reservoir"] = true, ["Mount Kalaga"] = true, ["Lake Bonner"] = true, ["Waterfall"] = true}
  local NATURE = {"lake", "creek", "river", "hill", "park", "mount", "visitor center", "swamp", "reservoir", "cave", "waterfall", "bayou", "marsh", "key", "canyon", "ridge", "bay", "cove", "peninsula", "sandbars"}
  local WET = {"swamp", "glade", "grassrivers", "lake", "marsh", "bayou", "river", "wetland", "key"}
  local function has(text, words) text = tostring(text):lower() for _, w in ipairs(words) do if text:find(w, 1, true) then return true end end return false end
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local sites, sights, askedAt = {}, {}, -1e9
  local permit                                   -- the last day of the town's permit
  vh.on("place_found", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" or v["for"] ~= "outdoors-sights" then return end
    sites, sights = {}, {}
    for _, p in ipairs(v.list) do
      if type(p) == "table" and tonumber(p.x) and tonumber(p.y) then
        if SITES[p.name] then sites[#sites + 1] = p end
        if p.kind == "sight" and has(p.name, NATURE) then sights[#sights + 1] = p end
      end
    end
  end)
  function Q.ask(now) if now - askedAt > 60000 then askedAt = now vh.emit("place_find", {["for"] = "outdoors-sights", kinds = {"sight", "bar"}, from = 0, to = 4000, most = 40}) end end
  vh.on("city_permit", function(_, v) if type(v) == "table" and v.kind == "camping" then permit = tonumber(v.till) end end)
  vh.after(4000, function() vh.emit("city_permit_ask", {}) end)
  local own = {}                                 -- plots of your own (the agency of Home and sleep): nobody asks there for a permit or a fee
  vh.on("estate_places", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    own = {}
    for _, e in ipairs(v.list) do if type(e) == "table" and e.kind == "plot" and tonumber(e.x) and tonumber(e.y) then own[#own + 1] = {x = e.x, y = e.y, z = tonumber(e.z) or 0, r = tonumber(e.r) or 60, name = tostring(e.name or "")} end end
  end)
  vh.after(4500, function() vh.emit("estate_places_ask", {}) end)
  function Q.mine(p) for _, o in ipairs(own) do if (o.x - p.x) ^ 2 + (o.y - p.y) ^ 2 <= o.r * o.r then return o end end end
  -- A camper van asks what this place is (part Camper van): a camp site and its fee, a park, or ground where you may stand anyway
  vh.on("camp_site_ask", function(_, v)
    if type(v) ~= "table" or not tonumber(v.x) or not tonumber(v.y) then return end
    local p = {x = tonumber(v.x), y = tonumber(v.y), z = tonumber(v.z) or 0}
    local s = Q.at(p)
    vh.emit("camp_site", {from = "outdoors", ["for"] = tostring(v.from or ""):sub(1, 40), name = s and s.name or nil, park = H.park(p) or nil, free = Q.mine(p) ~= nil or Q.permit() ~= nil and (s ~= nil or H.park(p) ~= nil), fee = S.cost(tonumber(H.cfg().fee) or 18)})
  end)
  function Q.permit() return permit ~= nil and permit >= S.day() and permit or nil end
  function Q.sites() return sites end
  function Q.at(p) for _, s in ipairs(sites) do if S.far(s, p) < 150 then return s end end end
  local FEE = 18                                 -- when the page has no such setting
  function Q.pitched(c)                          -- the camp stands: whose ground is it?
    if Q.permit() then c.permit = true end
    if Q.mine(c.at) then c.permit = true return H.say("this is your own ground: no fee, no permit") end
    local s = Q.at(c.at)
    if not s then return end
    c.site, c.park = s.name, c.park or s.name
    if c.permit then return H.say("the camping permit of the town is good here") end
    local fee = S.cost(tonumber(H.cfg().fee) or FEE)
    vh.after(1500, function()
      if H.camp() ~= c or c.panel then return end
      c.panel = vh.talk{name = s.name, text = "A box for the fee hangs at the post. One night, please, and leave it as you found it.", seconds = 45, options = {{id = "pay", text = "Put it in", right = "$" .. fee}, {id = "no", text = "Walk past it"}}, on_answer = function(id)
        if H.camp() ~= c then return end
        c.panel = nil
        if id ~= "pay" then return H.say("a ranger looks into the box in the evening") end
        local ok, why = vh.cash_take(fee)
        if not ok then return H.say("not paid: " .. tostring(why)) end
        c.permit = true
        vh.emit("expense", {from = "outdoors", what = "Camp site", sum = fee})
      end}
    end)
  end

  -- ---------------------------------------------------------------- the next tent
  local FOLK = {{"Marge", "Forty summers in the same tent. The tent is on its third."}, {"Otto", "I count birds. My wife counts how often I say so."}, {"Ximena", "I drive a night bus. Here it is dark, and nobody rings."}, {"Cal", "The van broke down in spring. I liked it here, so I stayed."}}
  function Q.neighbour()                         -- once a second at the camp
    local c = H.camp()
    if not c or not c.site or c.building or c.near2 ~= nil or c.panel or H.cfg().neighbours == false then return end
    local h = S.hour()
    if h < 17 or h > 22 or vh.ticks() - c.since < 30000 or not H.near() or S.room() == 0 then return end
    c.near2 = false
    vh.after(0, function()
      local who = FOLK[S.day() % #FOLK + 1]
      local q, why
      q, why = S.person{model = {"a_m_x_aa_camperrvpark_casual_mixed_mid_00", S.passer()}, at = {x = c.at.x + math.cos(c.h) * 11, y = c.at.y + math.sin(c.h) * 11, z = c.at.z}, pose = "drink", name = who[1], text = "Say hello", radius = 3, stay = 900000, on_use = function() Q.hello(c, q, who) end}
      if not q then return H.log("no neighbour: %s", tostring(why)) end
      if H.camp() ~= c then return S.leave(q, "over") end
      c.near2 = q
      H.log("a neighbour at the site: %s", who[1])
    end)
  end
  function Q.hello(c, q, who)
    if H.camp() ~= c or c.panel or q.over then return end
    local meat = H.hunt.portions()
    c.panel = vh.talk{ped = q.ped, name = who[1], text = who[2], seconds = 60, options = {
      {id = "share", text = "We have enough for two, come over", right = meat > 0 and "game" or nil, why = meat <= 0 and H.food() <= 0 and "You have nothing left" or nil},
      {id = "ask", text = "What lives around here?"}, {id = "no", text = "Good evening, and good night"}}, on_answer = function(id)
      if H.camp() ~= c then return end
      c.panel = nil
      if id == "share" then
        if not H.hunt.eat() then H.eat() end
        S.deed("shared_food", {points = 2, seen = "witness"})
        vh.emit("calm", {by = 0.15})
        vh.emit("known_add", {from = "outdoors", who = tostring(q.ped), name = who[1], model = S.keep(q.ped), note = "a neighbour at " .. c.site:sub(1, 40)})
        vh.emit("diary_line", {from = "outdoors", text = "Ate with " .. who[1] .. " at the camp site"})
        S.offer(q, nil)
        S.pose(q.ped, "sit")
        H.say(who[1] .. " brings a pan, and keeps an eye on your tent tonight")
        c.watched = true                          -- nobody sneaks around it
      elseif id == "ask" then vh.note{kind = "info", title = who[1], text = H.hunt.tip(), seconds = 10} end
    end}
  end
  function Q.over(c) if c.near2 then S.leave(c.near2, "over") c.near2 = false end end

  -- ---------------------------------------------------------------- the hike
  local hike
  function Q.hiking() return hike end
  local function away() if hike and hike.mark then vh.marker_remove(hike.mark) hike.mark = nil end end
  function Q.stopHike(text) if hike then away() if hike.panel then vh.note_close(hike.panel) end hike = nil vh.task_line("outdoors-hike") if text then H.say(text) end end end
  local function lead()
    local s = hike.list[hike.i]
    away()
    hike.mark = vh.marker_add({x = s.x, y = s.y, z = s.ground or 0}, "objective")
    vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.ground, from = "Outdoors"})
  end
  function Q.startHike()
    if hike then return "You are on your way already" end
    local me = S.me()
    local no = H.held(true)
    if no then return no end
    local pool, at, list = {}, S.pos(me), {}
    for _, s in ipairs(sights) do pool[#pool + 1] = s end
    for _ = 1, 3 do                              -- the nearest one, then the nearest to that; not all in one spot
      local best, k for i, s in ipairs(pool) do local d = S.far(s, at) if d > 120 and (not best or d < S.far(best, at)) then best, k = s, i end end
      if not best then break end
      list[#list + 1] = best
      at = best
      table.remove(pool, k)
    end
    if #list < 3 then return "No three places are known around here. It needs the part Map markers" end
    hike = {list = list, i = 1, day = S.day()}
    lead()
    H.log("a hike: %s, %s, %s", list[1].name, list[2].name, list[3].name)
    H.say("the hike begins: " .. list[1].name .. ", " .. list[2].name .. ", " .. list[3].name)
  end
  local function arrived()
    local w, s = hike, hike.list[hike.i]
    if w.panel or w.there then return end
    w.there = true
    local my = H.hunt.my()
    local new = not my.stamps[s.name]
    away()
    w.panel = vh.talk{name = s.name, text = new and "You have not been here before. There is a stamp in a tin box." or "You know this place. The tin box is still there.", seconds = 60, options = {
      {id = "sit", text = "Sit down for a while"}, {id = "look", text = "Look round for animals"}, {id = "go", text = w.i < 3 and "Straight on" or "That was the last one"}}, on_answer = function(id)
      if hike ~= w then return end
      w.panel = nil
      my.stamps[s.name] = S.day()
      H.hunt.save()
      if id == "sit" then
        local me = S.me()
        S.pose(me, "sit") vh.emit("calm", {by = 0.12})
        H.rest(8000)
        vh.after(8000, function() if S.me() == me then S.still(me) end end)
      elseif id == "look" then vh.note{kind = "info", title = s.name, text = H.hunt.tip(), seconds = 9} end
      w.i, w.there = w.i + 1, nil
      if w.i <= 3 then return lead() end
      hike = nil
      vh.task_line("outdoors-hike")
      vh.emit("calm", {by = 0.2})
      my.hikes = whole(my.hikes) + 1
      H.hunt.save()
      vh.emit("diary_line", {from = "outdoors", text = "Hiked from " .. w.list[1].name .. " to " .. w.list[3].name})
      H.say("three of three. Your legs will tell you tomorrow")
    end}
    if not w.panel then w.there = nil lead() end
  end
  function Q.walk()                              -- once a second
    if not hike then return end
    local me = S.me()
    if not me or not S.alive(me) or vh.has("mission") and vh.mission() == true then return Q.stopHike() end
    if S.day() - hike.day > 1 or S.day() < hike.day then return Q.stopHike("the hike is over, it got too late") end
    local s = hike.list[hike.i]
    if hike.there then return end
    local d = S.far(S.pos(me), s)
    vh.task_line("outdoors-hike", {left = "Hike", mid = s.name, right = hike.i .. " of 3"})
    if d < 30 then
      if S.car(me) then if not hike.told then hike.told = true H.say("the last steps are on foot") end return end
      arrived()
    end
  end

  -- ---------------------------------------------------------------- mosquitoes and storms
  local biteAt, spray = 0, 0
  function Q.spray() return spray > vh.ticks() end
  function Q.buySpray()
    if Q.spray() then return "You smell of it already" end      -- the phone greys the button only when it is drawn again: a key that bounces paid twice
    local sum = S.cost(9)
    local ok, why = vh.cash_take(sum)
    if not ok then return tostring(why) end
    vh.emit("expense", {from = "outdoors", what = "Mosquito spray", sum = sum})
    spray = vh.ticks() + 1800000
    H.say("that keeps them off for half an hour")
  end
  function Q.bites(now, raining)
    local c = H.camp()
    if not c or c.building or c.fire or raining or Q.spray() or H.cfg().bites == false or not H.near() or now - biteAt < 120000 then return end
    local h = S.hour()
    if h < 18 and h > 6 or not has(S.area(c.at) .. " " .. (c.site or ""), WET) then return end
    biteAt = now
    vh.emit("calm", {by = -0.05})
    if not c.bitten then c.bitten = true H.say("mosquitoes. A fire keeps them off, or a spray") end
  end
  local storm
  vh.on("storm_state", function(_, v)
    if type(v) ~= "table" then return end
    storm = v.state
    local c = H.camp()
    if not c or c.building then return end
    if v.state == "warning" then vh.note{kind = "alarm", title = "Camp", text = "A storm is coming. Pack up, or hold on to the tent: it costs the gear a good deal", seconds = 10}
    elseif v.state == "on" and not c.stormed then c.stormed = true H.wear(20) H.say("the storm pulls at everything. That was not good for the gear") end
  end)
  function Q.storm() return storm == "on" end

  -- ---------------------------------------------------------------- the log for fishing
  Q.FISH = {{"bass", "Bass"}, {"snook", "Snook"}, {"tarpon", "Tarpon"}, {"redfish", "Redfish"}, {"catfish", "Catfish"}, {"snapper", "Snapper"}, {"shark", "Shark"}, {"other", "Something else"}}
  local SIZE = {"small", "a good one", "the big one"}
  function Q.catch(id, size)
    local my = H.hunt.my()
    local f = my.fish[id]
    if type(f) ~= "table" then f = {n = 0, best = 0} my.fish[id] = f end
    f.n = whole(f.n) + 1
    if size > whole(f.best) then f.best, f.place, f.day, f.hour = size, S.area(), S.day(), S.hour() end
    H.hunt.save()
    vh.emit("fishing", {from = "outdoors", on = true, caught = true})      -- Licence and wallet: you were at it just now
  end
  function Q.fishTold(id)
    local name for _, f in ipairs(Q.FISH) do if f[1] == id then name = f[2] end end
    vh.talk{name = name, text = "How big was it?", seconds = 30, options = {{id = "1", text = "Small"}, {id = "2", text = "A good one"}, {id = "3", text = "The biggest so far"}}, on_answer = function(a) if a then Q.catch(id, tonumber(a)) end end}
  end
  function Q.fishText(f) return whole(f.n) .. " times, best: " .. (SIZE[whole(f.best)] or "small") .. ", " .. tostring(f.place) end
  return Q
end
