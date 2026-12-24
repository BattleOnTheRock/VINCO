-- What there is to reach with homes: a ladder from a room to a villa, and a home in every part of town. Part of parts/home (estate.lua
-- loads it and shares the table A). VINCO (PolyForm Noncommercial 1.0.0), own work.
-- Each step gives a title (event "title") and no money. What was reached stays, also when the home is sold again.
return function(vh, A)
  local H, S, G = A.H, A.S, {}
  local reached = vh.store.get("ladder", {})      -- "s1" to "s7" -> day
  local parts = vh.store.get("parts", {})         -- part of town -> true
  local shelf = vh.store.get("parts_step", 0)
  local function owns(...)
    local c = 0
    for _, h in ipairs(H.mine()) do for _, k in ipairs({...}) do if h.kind == k then c = c + 1 end end end
    return c
  end
  G.LADDER = {                                    -- what to do, the title, reached?, the kind to look for
    {"A door that locks", "Newcomer", function() return #H.mine() > 0 end, "room"},
    {"Four walls of your own", "Neighbour", function() return owns("trailer", "flat", "house", "villa") > 0 end, "trailer"},
    {"An address in town", "Resident", function() return owns("flat", "house", "villa") > 0 end, "flat"},
    {"A house with a front door", "Householder", function() return owns("house", "villa") > 0 end, "house"},
    {"A house without a mortgage", "Debt-free", function() for _, h in ipairs(H.mine()) do if (h.kind == "house" or h.kind == "villa") and not A.loan[H.keyOf(h)] then return true end end return false end, nil},
    {"Three homes that pay rent", "Landlord", function() local c = 0; for _, h in ipairs(H.mine()) do if H.let(h) and not A.toDo(h) then c = c + 1 end end return c >= 3 end, nil},
    {"A villa", "Villa owner", function() return owns("villa") > 0 end, "villa"},
  }
  G.SHELF = {{3, "Known in three places"}, {6, "At home in the county"}, {9, "Half of Leonida"}, {12, "Key collector"}, {18, "At home everywhere"}}
  function G.parts() local c = 0; for _ in pairs(parts) do c = c + 1 end return c end
  function G.has(area) return parts[area] == true end
  function G.done(i) return reached["s" .. i] ~= nil end
  function G.at() for i = 1, #G.LADDER do if not G.done(i) then return i end end end
  function G.cheapest(kind)
    local best
    for _, h in ipairs(A.forSale()) do if (kind == nil or h.kind == kind) and (not best or A.price(h) < A.price(best)) then best = h end end
    return best
  end
  function G.next()                               -- text, what it takes, the page of the app that helps; nil: all done
    local i = G.at()
    if not i then return end
    local step = G.LADDER[i]
    if i == 5 then return step[1], "Pay your mortgage off early", "mine" end
    if i == 6 then return step[1], "Buy, and let it while you are away", "list" end
    local h = G.cheapest(step[4])
    if not h then return step[1], "None is for sale today", "list" end
    return step[1], "From " .. A.money(A.price(h)) .. ". " .. (A.town and A.town.work(A.price(h)) or ""), "h:" .. h.id
  end
  -- The next goal on "Money at a glance" (Economy): the home the ladder names, after the last step the cheapest one left.
  vh.on("money_goal_ask", function()
    local i = G.at()
    local h = G.cheapest(i and G.LADDER[i][4]) or G.cheapest()
    if h then vh.emit("money_goal", {from = "home", text = A.short(h), sum = A.price(h)}) end
  end)
  local function title(text, what)
    vh.emit("title", {from = "home", title = text})
    vh.note{kind = "receipt", title = text, text = what}
  end
  function G.check()
    local new
    for i, step in ipairs(G.LADDER) do if not G.done(i) and step[3]() then reached["s" .. i], new = S.day(), i end end
    if new then A.save("ladder", reached); title(G.LADDER[new][2], G.LADDER[new][1]) end
    local more
    for _, h in ipairs(H.mine()) do if h.area and h.id and not parts[h.area] then parts[h.area], more = true, true end end
    if more then A.save("parts", parts) end
    local c = G.parts()
    for i, s in ipairs(G.SHELF) do
      if c >= s[1] and i > shelf then shelf = i; A.save("parts_step", i); title(s[2], "Homes in " .. s[1] .. " parts of town") end
    end
  end
  local nextAt = 0
  function G.tick(now) if now >= nextAt then nextAt = now + 10000; G.check() end end
  function G.bought() nextAt = 0 end
  return G
end
