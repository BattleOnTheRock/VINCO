-- The app Hangar: your planes, what is to be paid, the stands, the planes for sale, the pass and the way to the licence.
return function(vh, H)
  local S = H.S
  local function add(p, ...) for _, it in ipairs({...}) do p[#p + 1] = it end return p end
  local function text(t, tone) return {kind = "text", text = t, tone = tone} end
  local function section(t) return {kind = "section", text = t} end
  local function sorted(k)                       -- the fields a plane fits, the nearest first; your own ground before all
    local at, list = H.here() or {x = 0, y = 0}, {}
    for _, f in ipairs(H.own()) do if H.takes(f, k) then list[#list + 1] = {f = f, d = -1} end end
    for _, f in ipairs(H.FIELDS) do if H.takes(f, k) then list[#list + 1] = {f = f, d = H.flat(f, at)} end end
    table.sort(list, function(a, b) return a.d < b.d end)
    return list
  end
  local function rent(k, f) local sum = H.rentOf(k, f) return sum > 0 and H.money(sum) .. " a day" or "free" end
  local function buys(f) return f.kind ~= "pad" end      -- new ones are brought to an airfield, not onto a roof
  local PAGES = {}

  local function step(p)                         -- why you cannot buy yet, and what comes next
    local ok, why, s = H.licence()
    if ok then return add(p, {text = "Pilot licence", right = "valid", tone = "good"}) end
    add(p, {text = "Pilot licence", sub = why, right = "missing", tone = "warn"})
    if s.path then add(p, {text = s.text, sub = "Ten questions and a short flight", open = s.path}) else add(p, {kind = "button", text = s.text, on = s.open}) end
    return add(p, {text = "No aircraft for the test?", sub = "An airfield brings out a school plane", open = "school"})
  end
  function PAGES.home()
    local d = H.get()
    local p = {title = "Hangar"}
    if #d.list == 0 then add(p, text("You have no plane yet. With a pilot licence you can buy one here. It stands on an airfield, and stays wherever you leave it.")) end
    for _, x in ipairs(d.list) do
      add(p, {text = H.kind(x).name, sub = H.place(x), right = x.wreck and "wreck" or x.chained and "chained" or x.owed and "to pay" or nil, tone = (x.wreck or x.chained) and "bad" or x.owed and "warn" or nil, open = "p:" .. x.id, picture = x.model})
    end
    add(p, section("To buy"))
    step(p)
    add(p, {text = "Planes", open = "buy:plane"}, {text = "Helicopters", open = "buy:heli"}, section("Airfields"), {text = "Your pass", sub = H.gate.says(), open = "pass"})
    return p
  end
  function PAGES.school()
    local why = H.world.whySchool()
    local function out(name, model) return {kind = "button", text = name, why = why, on = function() H.world.school(model) end} end
    local p = {title = "School plane", text("An airfield brings one out for a lesson or the flight test. It stands on the grounds, with a pass for it at the gate. Half an hour at the most, without a fee.")}
    add(p, out("Bring out a plane", "mammatus"), out("Bring out a helicopter", "maverick"))
    if why == "You have one already" then add(p, {kind = "button", text = "Give it back", on = function() H.world.back() end}) end
    return p
  end
  function PAGES.exam()
    local E, x = H.exam, H.get().exam
    local z, p = E.quiz(), {title = "Pilot licence"}
    if x.passed then return add(p, {kind = "head", text = "Passed", tone = "good", sub = "You may fly, and buy"}) end
    if z then
      local e = z.list[z.at]
      add(p, {kind = "bar", text = string.format("Question %d of %d", z.at, #z.list), value = (z.at - 1) / #z.list}, text(e.q.q))
      for i, a in ipairs(e.order) do add(p, {text = e.q[1][a], on = function() if z.list[z.at] == e then E.pick(i) end end}) end
      return p
    end
    if E.run() then return add(p, text("The flight test is running. The line at the top says what to do."), {kind = "button", danger = true, text = "Stop it", confirm = "Stop it now?", on = E.quit}) end
    add(p, x.theory and {text = "Questions", right = "passed", tone = "good"} or {kind = "button", text = "Answer the questions", right = x.asks and "Paid already" or H.money(E.fee("theory")), confirm = not x.asks and "Ten questions for " .. H.money(E.fee("theory")) .. "? Eight have to be right." or nil, on = function() E.theory() end})
    add(p, {kind = "button", text = "Begin the flight test", right = x.credit and "free" or H.money(E.fee("flight")), why = E.why(), confirm = "Begin now? Put the phone away then.", on = function() E.fly() end},
      text("You take off, climb, hold your height, turn round and land where you began."), {text = "School plane", open = "school"})
    local r = E.result()
    if r and #r.wrong > 0 then add(p, section("What would have been right")) for _, w in ipairs(r.wrong) do add(p, text(w.q, "quiet"), {text = w.answer, tone = "good"}, text(w.why)) end end
    return p
  end
  PAGES["pass"] = function()
    local p = {title = "Your pass", {text = "Here", sub = H.gate.says()}}
    for _, f in ipairs(H.FIELDS) do if H.gate.pass(f) then add(p, {text = f.name, right = H.gate.shown(f) and "shown" or "not shown", tone = H.gate.shown(f) and "good" or nil}) end end
    return add(p, text("While a plane of yours stands on a paid stand, you may walk and drive on that airfield. Show the pass at the gate first. It holds until you leave, and it covers no crime."),
      {kind = "button", text = "Call the gate and show it", on = function() H.gate.call() end})
  end
  local function shop(what)
    local p = {title = what == "heli" and "Helicopters" or "Planes"}
    for _, k in ipairs(H.KINDS) do if (k.heli == true) == (what == "heli") then add(p, {text = k.name, right = H.money(S.cost(k.price)), sub = k.floats and "Stands on the water, too" or nil, open = "k:" .. k.model, picture = k.model}) end end
    return p
  end
  local function model(id)
    local k = H.kind({model = id})
    if not k then return nil end
    local why = H.whyNot(k)
    local p = {title = k.name, {kind = "photo", text = k.name, right = H.money(S.cost(k.price)), picture = k.model}}
    if why then add(p, text(why .. ".", "warn")) end
    if not H.licence() then step(p) end
    add(p, section("Where is it to stand?"))
    for _, e in ipairs(sorted(k)) do
      if buys(e.f) then add(p, {text = e.f.name, sub = e.d < 0 and "Your own ground" or H.far(e.d) .. " from here", right = rent(k, e.f), why = H.whyNot(k, e.f), confirm = string.format("Buy the %s for %s?", k.name, H.money(S.cost(k.price))), on = function() if H.buy(k, e.f) then vh.phone_open("hangar", "") end end}) end
    end
    return p
  end
  local function mine(id)
    local x = H.plane(id)
    if not x then return nil end
    if H.world.is(x) then H.world.note(x) end
    local k, c = H.kind(x), H.whole(x)
    local p = {title = k.name, {kind = "photo", text = k.name, sub = H.place(x), right = x.wreck and "wreck" or nil, picture = k.model}}
    if x.chained then add(p, text(x.chained == "rent" and "It is chained because the stand was not paid." or x.chained == "towed" and "It was towed out of the open and stands on a chain until the tow is paid." or "It was recovered from a place nobody can get to, and stands on a chain until that is paid.", "bad")) end
    if x.owed then add(p, {kind = "button", text = "Pay what is open", right = H.money(x.owed), on = function() H.settle(x) end}) end
    if x.wreck then
      add(p, {kind = "button", text = "Have it rebuilt", right = H.money(H.rebuildCost(x)), confirm = "Rebuild it for " .. H.money(H.rebuildCost(x)) .. "? It then waits on a stand.", on = function() H.rebuild(x) end})
    else
      add(p, {kind = "bar", text = "Condition", right = string.format("%d %%", c * 100 // 1), value = c, tone = c > 0.8 and "good" or c > 0.5 and "warn" or "bad"},
        {kind = "button", text = "Repair it", right = c < 0.995 and H.money(H.repairCost(x)) or nil, why = H.whyNotRepair(x), confirm = "Repair it for " .. H.money(H.repairCost(x)) .. "?", on = function() H.repair(x) end})
    end
    local f = x.field and H.field(x.field)
    add(p, {text = "Stand", sub = f and f.name or "None", right = f and rent(k, f) or nil, open = "s:" .. x.id},
      {text = x.ins and "End the insurance" or "Insure it", sub = "Repairs and a wreck then cost a fraction", right = H.money(H.insurance(k)) .. " a day", on = function() H.insure(x, not x.ins) end},
      {text = "Lead me to it", why = x.wreck and "It is a wreck" or nil, on = function() local a = x.waits and H.field(x.waits) or x vh.emit("guide_to", {name = k.name, x = a.x, y = a.y, z = a.z or 0, from = H.ID, kind = "airfield"}) end})
    local get = math.max(0, H.worth(x) - (x.owed or 0))
    return add(p, {text = "Sell it", danger = true, right = H.money(get), why = H.whyNotSell(x), confirm = "Sell the " .. k.name .. " for " .. H.money(get) .. "?", on = function() if H.sell(x) then vh.phone_open("hangar", "") end end})
  end
  local function stands(id)
    local x = H.plane(id)
    if not x then return nil end
    local k = H.kind(x)
    local p = {title = "A stand", text("Booked every day from your account. You fly the plane there yourself. The first day is paid now.")}
    if x.field then add(p, {kind = "button", text = "Give the stand up", danger = true, confirm = "Give it up? The plane then stands in the open.", on = function() H.giveUp(x) end}) end
    for _, e in ipairs(sorted(k)) do
      if e.f.kind ~= "own" then add(p, {text = e.f.name, sub = H.far(e.d) .. " from here", right = rent(k, e.f), tone = x.field == e.f.id and "good" or nil, why = H.whyNotBook(x, e.f), confirm = "Book it for " .. rent(k, e.f) .. "?", on = function() H.book(x, e.f) end}) end
    end
    return p
  end
  local function view(path)
    if not S.me() then return {title = "Hangar", text("One moment ...")} end
    if path ~= "" and PAGES[path] then return PAGES[path]() end
    local what, id = tostring(path):match("^(%a+):([%w_]+)$")
    return what == "buy" and shop(id) or what == "k" and model(id) or what == "p" and mine(id) or what == "s" and stands(id) or PAGES.home()
  end
  if vh.has("phone_app") then vh.phone_app{id = "hangar", name = "Hangar", icon = "globe", colour = 0x3A6EA5, view = view} end
  return {view = view}
end
