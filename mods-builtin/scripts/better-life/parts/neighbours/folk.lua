-- Neighbours, the people themselves: four to six around each home, always the same ones, each with a temper, a trust in you and a memory.
-- Two of them are the ones Home and sleep has at that door; the others are drawn from the home's own name. Loaded by main.lua.
--   trust    0 to 100, for each character of the player. From 60 on they give their word for you, below 30 they speak against you
--   temper   what weighs more with them: a strict one never forgets the noise, a kind one takes every hand twice as well
--   memory   the last four things, with the day

return function(vh, H)
  local S, F = H.S, {}
  local HER = {"Alma", "Bridget", "Celia", "Dolores", "Esther", "Faye", "Gloria", "Inez", "Joyce", "Lorna", "Mabel", "Nadine", "Olga", "Priscilla", "Renata", "Selma"}
  local HIM = {"Abel", "Boyd", "Cliff", "Desmond", "Emilio", "Floyd", "Gus", "Hank", "Ivan", "Jorge", "Kirk", "Lionel", "Marvin", "Nestor", "Orville", "Percy"}
  local LAST = {"Acosta", "Bratton", "Cordero", "Dalton", "Espinal", "Farrow", "Goodwin", "Hollis", "Iglesias", "Jarvis", "Keller", "Lugo", "Merritt", "Nash", "Osborne", "Paredes", "Quinn", "Rojas", "Sutter", "Trejo"}
  local TEMPERS = {                               -- start: trust at first; bad, good: how much a thing weighs
    {id = "strict", text = "strict", start = 42, bad = 1.6, good = 0.8, hello = "The bins are out on Tuesday. Only on Tuesday"},
    {id = "easy", text = "easy-going", start = 55, bad = 0.6, good = 1.0, hello = "Nice evening, isn't it? I don't need much more"},
    {id = "nosy", text = "curious", start = 50, bad = 1.0, good = 1.0, tells = true, hello = "I saw a light at your place last night. Late, was it?"},
    {id = "proud", text = "proud", start = 48, bad = 1.3, good = 1.0, hello = "I built that fence myself. Every board of it"},
    {id = "shy", text = "quiet", start = 50, bad = 0.8, good = 1.2, hello = "Oh. Hello. I was just going in"},
    {id = "kind", text = "kind", start = 58, bad = 0.8, good = 1.6, hello = "Have you eaten? There is always something on my stove"},
  }
  local WORK = {"drives a bus", "is retired", "works nights at the hospital", "repairs boats", "teaches maths", "sells insurance", "cooks in a hotel", "studies law", "paints houses", "writes a column nobody reads"}
  local function sum(text) local v = 11; for i = 1, #text do v = (v * 33 + text:byte(i)) % 1000003 end return v end
  local homes = {}                                -- k -> {k, name, x, y, z, area, own = {{name, mood}, ...}}: what Home and sleep said last
  F.homes = homes
  local order = {}
  F.order = order
  function F.heard(list)                          -- true: the homes are others than before
    local was = table.concat(order, "|")
    for k in pairs(homes) do homes[k] = nil end
    for i = #order, 1, -1 do order[i] = nil end
    for _, h in ipairs(list) do
      if type(h) == "table" and type(h.k) == "string" and tonumber(h.x) and tonumber(h.y) and not homes[h.k] and #order < 8 then
        local people = {}
        for i, p in ipairs(type(h.people) == "table" and h.people or {}) do if i <= 2 and type(p) == "table" and type(p.name) == "string" then people[i] = {name = p.name:sub(1, 30), mood = tonumber(p.mood) or 50, her = p.her == true} end end
        homes[h.k] = {k = h.k, name = tostring(h.name or "your home"):gsub(" %(.*%)$", ""):sub(1, 40), x = tonumber(h.x), y = tonumber(h.y), z = tonumber(h.z) or 0.0, area = h.area, own = people}
        order[#order + 1] = h.k
      end
    end
    return table.concat(order, "|") ~= was
  end
  local function mine(k)                          -- what the one who is played has there: {[name] = {trust, log, said}}
    local all = H.my().people
    all[k] = type(all[k]) == "table" and all[k] or {}
    return all[k]
  end
  local cache = {}
  local everybody
  function F.at(k)                                -- everybody around that home: {{i, name, her, temper, work, theirs}, ...}
    local list = everybody(k)
    if #list == 0 then return list end
    local m, out = mine(k), nil
    for i, p in ipairs(list) do                   -- without those who died
      local gone = type(m[p.name]) == "table" and m[p.name].dead
      if gone and not out then out = table.move(list, 1, i - 1, 1, {}) end
      if out and not gone then out[#out + 1] = p end
    end
    return out or list
  end
  function F.die(p)                               -- false: one of the two of Home and sleep, or the last one there. They live on
    if p.theirs or #F.at(p.k) <= 1 then return false end
    F.of(p).dead = S.day()
    H.save()
    return true
  end
  function everybody(k)
    local h = homes[k]
    if not h then return {} end
    local names = {}
    for i, p in ipairs(h.own) do names[i] = p.name end
    local key = k .. "|" .. table.concat(names, "|")
    if cache[key] then return cache[key] end
    local list, seed = {}, sum(k)
    for i, p in ipairs(h.own) do list[i] = {i = i, k = k, name = p.name, her = p.her, theirs = true, temper = TEMPERS[(seed + i * 7) % #TEMPERS + 1], work = WORK[(seed // 3 + i * 3) % #WORK + 1]} end
    local first = #list
    for i = first + 1, first + 2 + seed % 3 do    -- with the two of Home and sleep: four to six
      local v = seed + i * 7919
      local her = v // 5 % 2 == 0
      local names2 = her and HER or HIM
      list[i] = {i = i, k = k, name = names2[(v // 7 + i) % #names2 + 1] .. " " .. LAST[(v // 13 + i * 3) % #LAST + 1], her = her, temper = TEMPERS[(seed + i * 5) % #TEMPERS + 1], work = WORK[(seed // 3 + i * 3) % #WORK + 1]}
    end
    while #list < 4 do                            -- Home and sleep did not name anybody
      local i = #list + 1
      list[i] = {i = i, k = k, name = HER[(seed + i * 5) % #HER + 1] .. " " .. LAST[(seed + i * 7) % #LAST + 1], her = true, temper = TEMPERS[(seed + i * 5) % #TEMPERS + 1], work = WORK[(seed + i) % #WORK + 1]}
    end
    cache[key] = list
    return list
  end
  function F.find(k, name) for _, p in ipairs(F.at(k)) do if p.name == name then return p end end end
  function F.of(p)                                -- their side of it: {trust, log = {{day, text, by}}, said = day}
    local m = mine(p.k)
    local e = m[p.name]
    if type(e) ~= "table" then e = {trust = p.temper.start, log = {}}; m[p.name] = e end
    e.log = type(e.log) == "table" and e.log or {}
    e.trust = math.max(0, math.min(100, tonumber(e.trust) or p.temper.start))
    return e
  end
  function F.trust(p) return math.floor(F.of(p).trust + 0.5) end
  function F.word(v) return v >= 75 and "a friend" or v >= 60 and "friendly" or v >= 40 and "polite" or v >= 25 and "cool" or "angry" end
  function F.is(p) return F.word(F.trust(p)) end
  -- Something happened between the two of you. by: what it is worth to an ordinary one; quiet: nobody else hears of it.
  function F.change(p, by, text, quiet)
    local e = F.of(p)
    local v = by * (by < 0 and p.temper.bad or p.temper.good)
    e.trust = math.max(0, math.min(100, e.trust + v))
    if text then
      table.insert(e.log, 1, {day = S.day(), text = text, by = math.floor(v + 0.5)})
      while #e.log > 4 do table.remove(e.log) end
    end
    if p.theirs then vh.emit("home_mood", {k = p.k, i = p.i, by = math.floor(v / 2 + 0.5)}) end      -- Home and sleep has a mood of its own for them
    if p.temper.tells and not quiet and math.abs(by) >= 6 then       -- the curious one tells everybody
      for _, q in ipairs(F.at(p.k)) do if q ~= p then F.of(q).trust = math.max(0, math.min(100, F.of(q).trust + by / 4)) end end
    end
    H.save()
    return v
  end
  function F.all(k, by, text) for _, p in ipairs(F.at(k)) do F.change(p, by, text, true) end end
  function F.mean(k) local s, list = 0, F.at(k); for _, p in ipairs(list) do s = s + F.of(p).trust end return #list > 0 and s / #list or 50 end
  function F.near()                               -- the home nearest to you: k, metres
    local me = S.me()
    local at = me and S.pos(me)
    local best, d
    for _, k in ipairs(order) do local far = at and S.far(at, homes[k]) or 1e9; if not d or far < d then best, d = k, far end end
    return best, d
  end
  -- Who speaks for you, and who against: the two best above 60, the worst below 30. The two of Home and sleep answer by themselves.
  function F.vouch()
    local good, bad = {}, nil
    for _, k in ipairs(order) do
      for _, p in ipairs(F.at(k)) do
        local t = F.trust(p)
        if t >= 60 and not p.theirs then good[#good + 1] = {name = p.name, from = "neighbours", trust = t}
        elseif t < 30 and (not bad or t < bad.trust) then bad = {name = p.name, from = "neighbours", trust = t, against = true} end
      end
    end
    table.sort(good, function(a, b) if a.trust ~= b.trust then return a.trust > b.trust end return a.name < b.name end)
    local list = {good[1], good[2]}
    if bad then list[#list + 1] = bad end
    return list
  end
  function F.fade()                               -- a new day: anger and joy both wear off
    for _, k in ipairs(order) do
      for _, p in ipairs(F.at(k)) do
        local e = F.of(p)
        local start = p.temper.start
        if e.trust > start + 10 then e.trust = e.trust - 0.3 elseif e.trust < start - 10 then e.trust = e.trust + (p.temper.id == "proud" and 0.2 or 0.6) end
      end
    end
  end
  function F.known(k) return homes[k] ~= nil end
  F.TEMPERS = TEMPERS
  return F
end
