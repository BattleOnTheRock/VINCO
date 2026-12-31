-- What the sellers, the bank and the street think of you. Part of parts/home (estate.lua loads it and shares the table A).
-- VINCO (PolyForm Noncommercial 1.0.0), own work.
--   register     a conviction for a middle or severe matter makes the deposit dearer (2 % of the price, then 4 or 6 %) and the first
--                part of a mortgage larger (10, 20 or 30 % at least). Somebody who vouches for you brings both one step down for ten days
--   kept back    a seller who backs out of a reservation and keeps the deposit: that goes to small claims. Nobody looks after them:
--                the agency sees to it that you get it back
--   street       who lives next door, for the part Neighbours: "home_folk" on "home_folk_ask"; "home_mood" and "home_watch" come from there
--   town rule    "rents": while it holds rents are a fifth lower, and tenants pay on time
return function(vh, A)
  local H, S, P, T = A.H, A.S, A.P, {}
  local L = load(vh.read_file("letters.lua"), "=letters")()(vh, "home", S)
  local STEPS = {{factor = 1, least = 10}, {factor = 2, least = 20}, {factor = 3, least = 30}}      -- by the heaviest conviction: none or small, middle, severe
  local HER = {Rosa = true, Marisol = true, Tanya = true, June = true, Denise = true, Pilar = true, Yvonne = true, Carla = true}
  local worst, worstAt = 0, -1e9
  local surety = vh.store.get("surety", nil)      -- {name, till}
  if type(surety) ~= "table" or not tonumber(surety.till) then surety = nil end

  -- ---------------------------------------------------------------- the register
  vh.on("register", function(_, v) if type(v) == "table" then worst, worstAt = tonumber(v.worst) or 0, vh.ticks() end end)
  vh.after(4000, function() vh.emit("register_ask", {}) end)
  local function stands() return surety ~= nil and S.day() <= surety.till end
  local function step()                           -- 1 to 3; without a register nobody asks
    local s = vh.ticks() - worstAt < 120000 and math.max(1, math.min(3, worst)) or 1
    return math.max(1, s - (stands() and 1 or 0)), s
  end
  function T.factor() return STEPS[step()].factor end
  function T.least() return STEPS[step()].least end      -- percent of the price
  function T.surety() return stands() and surety or nil end
  function T.text()                               -- one line for the pages, or nil
    local now, plain = step()
    if plain == 1 then return nil end
    return "They have looked into the register: the deposit is " .. string.format("%.0f", 2 * STEPS[now].factor) .. " %, and a mortgage begins at " .. STEPS[now].least .. " %." .. (stands() and " " .. surety.name .. " vouches for you." or "")
  end
  function T.whyNoAsk() local now, plain = step() return plain == 1 and "Nobody asks for it" or now < plain and surety.name .. " does it already" or nil end
  local asking
  vh.on("vouch", function(_, v)
    if not asking or type(v) ~= "table" or v.id ~= asking.id or type(v.list) ~= "table" then return end
    for _, p in ipairs(v.list) do if type(p) == "table" and type(p.name) == "string" and (tonumber(p.trust) or 0) >= math.max(60, asking.trust) then asking.name, asking.trust = p.name:sub(1, 30), tonumber(p.trust) end end
  end)
  function T.ask()                                -- somebody who stands surety
    local why = T.whyNoAsk()
    if why then return A.say(why:gsub("^%u", string.lower)) end
    if asking then return end
    asking = {id = "home:" .. vh.ticks(), trust = 0}
    vh.emit("vouch_ask", {id = asking.id, ["for"] = "a home", n = 1})
    vh.after(900, function()
      local a = asking
      asking = nil
      if not a or not a.name then return A.say("nobody you know would vouch for that. Friends, colleagues and neighbours from 60 of 100 on can") end
      surety = {name = a.name, till = S.day() + 10}
      A.save("surety", surety)
      A.say(a.name .. " vouches for you, for ten days. The deposit is " .. string.format("%.0f", 2 * T.factor()) .. " % now")
    end)
  end

  -- ---------------------------------------------------------------- a deposit that is kept back
  function T.backsOut(h, s)                       -- s: the seller's side, with a deposit held. True when it is told
    local sum = math.floor(s.held)
    s.held, s.deal, s.till, s.cash = nil, nil, nil, nil
    S.undate("deal-" .. h.id)
    local id = "deposit:" .. h.id .. ":" .. S.day()
    if L.claim{id = id, against = "The seller", about = "the seller backed out and kept your deposit", sum = sum, proof = 65, kind = "deposit", at = {x = h.x, y = h.y, z = h.z}} then
      A.letter("the seller has backed out", A.short(h) .. " went to a cousin of the seller. They say the deposit of " .. A.money(sum) .. " is theirs. It is not: the court office has your claim.", "h:" .. h.id)
    else
      A.E.owe(sum, "Deposit back: " .. A.short(h), "back")
      A.letter("the seller has backed out", A.short(h) .. " went to a cousin of the seller. We have seen to it that you get your deposit of " .. A.money(sum) .. " back.", "h:" .. h.id)
    end
    A.say(A.short(h) .. " - the seller has backed out")
    return true
  end

  -- ---------------------------------------------------------------- the street
  local SAFE = 40                                 -- metres round the door: nobody steals a parked car there (Market keeps to it)
  local function place(h) local d = H.door(h) return d and tonumber(d.x) and d or h end      -- the door once it is known, else the place on the list
  local function folk()
    local list = {}
    for _, h in ipairs(H.mine()) do
      local k, people = H.keyOf(h), {}
      for i = 1, 2 do local name, mood = P.neighbour(k, i) people[i] = {name = name, mood = mood, her = HER[name:match("^%S+")] == true} end
      local at = place(h)
      list[#list + 1] = {k = k, name = h.name, x = at.x, y = at.y, z = at.z, safe = SAFE, area = h.area, people = people}
    end
    vh.emit("home_folk", {from = "home", list = list})
  end
  vh.on("home_folk_ask", folk)
  local count = -1
  vh.every(5000, function() local c = "" for _, h in ipairs(H.mine()) do local at = place(h) c = c .. H.keyOf(h) .. string.format(" %.0f %.0f|", at.x, at.y) end if c ~= count then count = c; folk() end end)
  vh.on_stop(function() vh.emit("home_folk", {from = "home", list = {}}) end)      -- switched off: there are no homes to hear of
  vh.on("home_mood", function(_, v)
    local i = type(v) == "table" and tonumber(v.i)
    if (i == 1 or i == 2) and type(v.k) == "string" and tonumber(v.by) and A.byKey(v.k) then P.mood(v.k, math.max(-30, math.min(30, v.by)), i) end
  end)
  vh.on("home_watch", function(_, v)              -- a neighbour keeps an eye on the house: burglars stay away
    if type(v) == "table" and type(v.k) == "string" and tonumber(v.till) and A.byKey(v.k) then P.safe(v.k, math.min(v.till, S.day() + 5)) end
  end)

  -- ---------------------------------------------------------------- what the town decided
  local rule
  vh.on("town_rule", function(_, v) if type(v) == "table" then rule = v.id == "rents" and tonumber(v.till) or nil end end)
  vh.on("town_rule_ask", function() vh.emit("town_rule_obey", {from = "home", ids = {"rents"}}) end)
  vh.after(2500, function() vh.emit("town_rule_ask", {}) end)
  function H.limited() return rule ~= nil and S.day() <= rule end
  A.E.limited = H.limited                         -- main.lua reckons the rent
  function T.again() if surety then surety.till = math.min(surety.till, S.day() + 10) end end
  return T
end
