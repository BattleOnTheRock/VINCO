-- Survivors: who lives in your shelter, who goes along, what they are good at and what is hard with them. At most six, two of them at your side.
-- Only they can be lost for good. Your crew, your partner and your dog belong to other mods: the undead do nothing to them.
return function(vh, H)
  local n, S, C = H.n, H.S, H.C
  local G = {MOST = 6, ALONG = 2}
  local NAMES = {{"Rosa", "f"}, {"Hank", "m"}, {"Imani", "f"}, {"Teo", "m"}, {"June", "f"}, {"Curtis", "m"}, {"Marisol", "f"}, {"Dwight", "m"}, {"Nadine", "f"}, {"Omar", "m"}, {"Celia", "f"}, {"Walt", "m"}, {"Priya", "f"}, {"Lonnie", "m"}, {"Greta", "f"}, {"Ruben", "m"}}
  local JOBS = {medic = "medic, less infection", mechanic = "mechanic, cars need less fuel", guard = "guard, hears hordes early", builder = "builder, repairs count more", cook = "cook, food lasts longer"}
  local FLAWS = {slow = "slow", loud = "loud", hungry = "eats for two", moody = "quarrels"}
  local JOB, FLAW = {"medic", "mechanic", "guard", "builder", "cook"}, {"slow", "loud", "hungry", "moody"}
  G.JOBS, G.FLAWS = JOBS, FLAWS
  local K = H.cast

  -- Somebody nobody of the others is called like. dice(a, b) as math.random. Pure.
  function G.new(list, dice)
    local free = {}
    for i, x in ipairs(NAMES) do local taken for _, p in ipairs(list) do if p.name == x[1] then taken = true end end if not taken then free[#free + 1] = i end end
    if #free == 0 then return nil end
    local x = NAMES[free[dice(1, #free)]]
    return {name = x[1], sex = x[2], job = JOB[dice(1, #JOB)], flaw = FLAW[dice(1, #FLAW)], life = 100, mood = 70}
  end
  function G.clean(t)
    local out = {}
    for _, p in ipairs(type(t) == "table" and t or {}) do
      if type(p) == "table" and type(p.name) == "string" and JOBS[p.job] and FLAWS[p.flaw] and #out < G.MOST then
        out[#out + 1] = {name = p.name:sub(1, 20), sex = p.sex == "f" and "f" or "m", job = p.job, flaw = p.flaw, life = math.max(1, math.min(100, tonumber(p.life) or 100)), mood = math.max(1, math.min(100, tonumber(p.mood) or 70))}
      end
    end
    return out
  end
  local function group() return H.run and H.run.camp and H.run.camp.people or nil end
  function H.helped(job) for _, p in ipairs(group() or {}) do if p.job == job then return true end end return false end
  -- One night of the group: they eat, they rest, somebody may go. store is changed. dice() answers 0 to 1. Pure but for the tables.
  function G.night(list, store, dice)
    local gone, hungry, cook = {}, 0, false
    for _, p in ipairs(list) do if p.job == "cook" then cook = true end end
    for i = #list, 1, -1 do
      local p = list[i]
      local eats = p.flaw == "hungry" and 2 or 1
      if cook and dice() < 0.35 then eats = eats - 1 end
      if (store.food or 0) >= eats and (store.water or 0) >= 1 then
        store.food, store.water = store.food - eats, store.water - 1
        p.mood, p.life = math.min(100, p.mood + 6), math.min(100, p.life + 25)
      else p.mood, hungry = p.mood - 25, hungry + 1 end
      if p.flaw == "moody" and #list > 1 and dice() < 0.3 then for _, q in ipairs(list) do if q ~= p then q.mood = q.mood - 8 end end end
    end
    for i = #list, 1, -1 do if list[i].mood <= 0 then gone[#gone + 1] = list[i].name table.remove(list, i) end end
    return gone, hungry
  end
  function G.morning(r)                             -- lines for the report
    K.clear()
    local list = r.camp.people
    if #list == 0 then return {} end
    local gone, hungry = G.night(list, r.camp.store, math.random)
    local text = #gone > 0 and table.concat(gone, ", ") .. " left you" or hungry > 0 and hungry .. " went hungry" or #list .. ", all well"
    return {{"Your people", text}}
  end
  function G.join(p)
    local list = group()
    if not list or #list >= G.MOST then return false end
    list[#list + 1] = p
    H.count("saved")
    if H.changed then H.changed(true) end
    return true
  end
  function G.lost(p)
    local list = group()
    for i, q in ipairs(list or {}) do if q == p then table.remove(list, i) end end
    for _, q in ipairs(list or {}) do q.mood = q.mood - 12 end
    vh.note{kind = "alarm", title = "Outbreak", seconds = 9, text = p.name .. " is dead"}
    if H.changed then H.changed(true) end
  end
  function G.text()
    local out = {}
    for _, p in ipairs(group() or {}) do out[#out + 1] = p.name .. " (" .. p.job .. ")" end
    return not group() and "only in the campaign" or #out == 0 and "nobody yet" or table.concat(out, ", ")
  end

  -- ---------------------------------------------------------------- at your side
  function G.models(p) return p.sex == "f" and {C.people[2], C.people[4]} or {C.people[1], C.people[3]} end
  local function free(car) for s = 0, 2 do if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, s) == true then return s end end end
  local function step(a, r, me, here)               -- twice a second
    local now, p = H.now(), a.person
    p.life = math.max(1, a.life)
    if r.inside then if a.task ~= "wait" then a.task = "wait" n("TASK::TASK_STAND_STILL", a.ped, -1) end return end      -- in a room there is only you
    local car, own = S.car(me), S.car(a.ped)
    if car and own ~= car then
      local d = S.far(a.at, here)
      if a.task ~= "enter" or a.car ~= car then
        local seat = d < 25 and not H.pedals(car) and free(car)
        if seat then a.task, a.car, a.seat, a.since = "enter", car, seat, now n("TASK::TASK_ENTER_VEHICLE", a.ped, car, 9000, seat, 2.0, 1) return end
      elseif now - a.since > 9000 then              -- it took too long
        a.task = nil
        if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, a.seat) == true and d < 40 then n("PED::SET_PED_INTO_VEHICLE", a.ped, car, a.seat) end
        return
      else return end
    end
    if own then if car ~= own then if a.task ~= "leave" then a.task = "leave" n("TASK::TASK_LEAVE_ANY_VEHICLE", a.ped, 0, 0) end else a.task = "ride" end return end
    local d = S.far(a.at, here)
    if d > 90 then                                  -- lost on the way: behind you, where you do not look
      local at = H.herd.place(18, 35)
      if at then n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", a.ped, {x = at.x, y = at.y, z = at.z + 1.0}, false, false, false, 0.0) a.task = nil end
      return
    end
    if d < 25 and K.fight(a, a.gun == "weapon_pistol" and 18 or 7) then return end
    if a.task ~= "follow" or now - (a.askedAt or 0) > 6000 then
      a.task, a.askedAt = "follow", now
      n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", a.ped, me, {x = a.side, y = -1.8, z = 0}, d > 12 and p.flaw ~= "slow" and 3.0 or 2.0, -1, 1.0, true, false, false, false, false)
    end
    if p.flaw == "loud" and d < 30 and (not a.talkAt or now - a.talkAt > 20000) then a.talkAt = now H.senses.make(a.at, 25, 3, "talking") end
  end
  function G.along(p, at, inside)                   -- from a timer
    if K.count("friend") >= G.ALONG then return nil end
    local a = K.make{models = G.models(p), at = at, kind = "friend", life = p.life, gun = p.job == "guard" and "weapon_pistol" or "weapon_knife", person = p, inside = inside}
    if not a then return nil end
    a.side, a.step = K.count("friend") == 1 and 1.4 or -1.4, step
    a.onFell = function() G.lost(p) end
    return a
  end
  function G.isAlong(p) for _, a in ipairs(K.list) do if a.person == p and not a.gone then return true end end return false end
  function G.pick()
    local r, list = H.run, group()
    if not list then return vh.notify("Outbreak: only in the campaign") end
    if not H.shelter.at() or r.inside then return vh.notify("Outbreak: go to the front of your shelter first") end
    if K.count("friend") >= G.ALONG then return vh.notify("Outbreak: two go along at most") end
    local options, by = {}, {}
    for i, p in ipairs(list) do
      if not G.isAlong(p) then
        local id = "p" .. i
        by[id] = p
        options[#options + 1] = {id = id, text = p.name .. ": " .. JOBS[p.job] .. ". But: " .. FLAWS[p.flaw], right = string.format("%.0f %%", p.life)}
      end
    end
    if #options == 0 then return vh.notify("Outbreak: nobody is in the shelter") end
    vh.decide{title = "Who goes along?", text = "Whoever dies out there is dead for good. The others look after the shelter.", options = options, confirm = "Come along", cancel = "Nobody", seconds = 60, on_answer = function(id)
      local p = id and by[id]
      if not p or H.run ~= r then return end
      vh.after(0, function()
        local me = S.me()
        local q = me and S.pos(me)
        if not q or H.run ~= r then return end
        local at = H.herd.place(6, 25) or {x = q.x + 2, y = q.y, z = q.z - 1}
        if not G.along(p, at) then vh.notify("Outbreak: " .. p.name .. " cannot come just now") end
      end)
    end}
  end
  function G.home() K.clear("friend") vh.notify("Outbreak: they go back to the shelter") end
  return G
end
