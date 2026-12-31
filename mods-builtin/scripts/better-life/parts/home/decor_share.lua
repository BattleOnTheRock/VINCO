-- Furnishings under a name, on another home, and as a file to pass on; the older ones of a home; and their pages in the app Homes. Part of
-- parts/home (estate.lua loads it and shares the table A; the rules are in decor.lua). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   layout    "cfg.decor_plans" in the store, a setting, so an older save does not take them away: {name, home, mx, my, mz, text}; m: from the point of the home to the middle of its rooms
--   file      furnishing-<name>.txt in the folder of Better Life: format, home, name, middle, then a line a thing. Nothing else: no player,
--             no path, no date, and of a spot of your own only that it is one
--   reading   a file is a stranger's: 64 KB at most, only numbers and things we know, places near the home, nothing is carried out.
--             Broken lines are counted and left out
--   trying    a layout, a file: first it only stands there. Nothing is paid or kept before "Keep it"; "Go back", leaving, a load: as before
return function(vh, A)
  local H, D, F = A.H, A.decor, {}
  if not D then return F end
  local add, money, short, say = A.add, A.money, A.short, A.say
  local HEAD, BIG, PLANS = "VINCO furnishing 1", 65536, 30
  local plans = vh.store.get("cfg.decor_plans", {})
  if type(plans) ~= "table" then plans = {} end
  for i = #plans, 1, -1 do local p = plans[i] if type(p) ~= "table" or type(p.name) ~= "string" or type(p.text) ~= "string" then table.remove(plans, i) end end
  F.plans = plans
  local trial                                      -- {k, h, plan, turn, new, count, cost, out, bad, strange, missing}
  local file = ""                                  -- the name written on the page

  function F.name(text)                            -- one line of plain words
    text = tostring(text or ""):gsub("[%c|]", " "):gsub("%s+", " "):gsub("^ ", ""):gsub(" $", "")
    if not utf8.len(text) then text = text:gsub("[\128-\255]", "") end
    return text:sub(1, (utf8.offset(text, 41) or #text + 1) - 1)
  end
  function F.fileName(name)
    local s = F.name(name):lower():gsub("[^%w]+", "-"):gsub("^%-+", ""):gsub("%-+$", ""):sub(1, 40):gsub("%-+$", "")
    return "furnishing-" .. (s ~= "" and s or "home")
  end
  local function middle(h) local a = D.area(h) return D.mm(a.x - h.x), D.mm(a.y - h.y), D.mm(a.z - h.z) end
  function F.plan(k, h, name)
    local x, y, z = middle(h)
    return {name = F.name(name), home = h.id or "own", mx = x, my = y, mz = z, text = D.write(D.live(k))}
  end
  function F.toFile(p)
    return string.format("%s\nhome %s\nname %s\nmiddle %.3f %.3f %.3f\n%s\n", HEAD, p.home, p.name, p.mx, p.my, p.mz, p.text)
  end
  function F.fromFile(text)                        -- -> plan, or nil and why
    if type(text) ~= "string" then return nil, "There is no such file" end
    if #text > BIG then return nil, "This file is too large" end
    if text:sub(1, 3) == "\239\187\191" then text = text:sub(4) end
    local first, rest = text:match("^([^\r\n]*)[\r\n]+(.*)$")
    if first ~= HEAD then
      return nil, tostring(first):match("^VINCO furnishing %d+$") and "This file is from a newer VINCØ" or "This is not a furnishing"
    end
    local p, lines = {home = "own", name = "", mx = 0, my = 0, mz = 0}, {}
    for line in rest:gmatch("[^\r\n]+") do
      local home, name = line:match("^home ([%w_%-]+)$"), line:match("^name (.*)$")
      local x, y, z = line:match("^middle (%-?[%d%.]+) (%-?[%d%.]+) (%-?[%d%.]+)$")
      if #lines == 0 and home then p.home = home:sub(1, 40)
      elseif #lines == 0 and name then p.name = F.name(name)
      elseif #lines == 0 and x then
        x, y, z = tonumber(x), tonumber(y), tonumber(z)
        if x and y and z and D.real(x, 150) and D.real(y, 150) and D.real(z, 150) then p.mx, p.my, p.mz = x, y, z end
      else lines[#lines + 1] = line end
    end
    p.text = table.concat(lines, "\n")
    if p.name == "" then p.name = "Without a name" end
    return p
  end
  function F.fit(p, h, turn)                       -- the things of a plan at this home -> list, outside, broken lines, unknown
    local list, bad, strange = D.parse(p.text)
    local mx, my, mz = middle(h)
    local out, outside, a = {}, 0, (turn or 0) * math.pi / 2
    local c, s = math.cos(a), math.sin(a)
    for _, t in ipairs(list) do
      if p.home ~= h.id or a ~= 0 then             -- to the middle of the other home, turned about it
        local x, y = t.x - p.mx, t.y - p.my
        t.x, t.y, t.z = D.mm(c * x - s * y + mx), D.mm(s * x + c * y + my), D.mm(t.z - p.mz + mz)
        t.rz = D.half(t.rz + a)
      end
      local e = D.around(D.box(D.piece(t.id)), t.rx, t.ry)
      if D.inside(h, D.middle({x = h.x + t.x, y = h.y + t.y, z = h.z + t.z, rz = t.rz}, e)) then out[#out + 1] = t else outside = outside + 1 end
      t.n, t.c = nil, nil                          -- a file never says what is paid
    end
    return out, outside, bad, strange
  end

  -- ---------------------------------------------------------------- trying it
  function F.trial() return trial end
  D.trying = F.trial
  local function lay()
    local t = trial
    local list
    list, t.out, t.bad, t.strange = F.fit(t.plan, t.h, t.turn)
    t.new, t.count, t.cost, t.missing = D.change(D.of(t.k), list, nil, D.broken)      -- what your game does not load is not bought
    t.things = #t.new.things
    D.over[t.k] = t.new.things
  end
  function F.try(k, h, plan)                       -- -> why not
    if D.editing and D.editing() then return "Finish furnishing first" end
    if D.locked() then return D.LOCKED end
    if D.inFlat() then return D.FLAT end
    if not D.ready then D.need() return D.WAIT end
    if D.of(k).wait then return "One moment, the bank is busy" end
    if vh.has("mission") and vh.mission() == true then return "Not during a mission" end
    F.back()
    trial = {k = k, h = h, plan = plan, turn = 0}
    lay()
    if trial.things == 0 then F.back() return "Nothing in it fits here" end
    D.look()
  end
  function F.turn() if trial then trial.turn = (trial.turn + 1) % 4 lay() end end
  function F.back()                                -- as it was
    if not trial then return end
    D.over[trial.k] = nil
    trial = nil
  end
  function F.whyNot()
    local t = trial
    return not t and "Nothing is being tried" or #t.new.stock > D.STOCK and "Your stock is full: sell something out of it first" or D.of(t.k).wait and "One moment, the bank is busy"
      or t.count > 0 and t.cost > 0 and D.open(t.k) and "Pay the open bill first" or t.cost > 0 and D.bill(D.of(t.k)) + t.cost > A.have() and "Not enough money" or nil
  end
  function F.keep()                                -- now it counts: one booking
    local t = trial
    if t then                                      -- reckoned anew: a bill may have been paid since it was laid out
      local cost = t.cost
      lay()
      if t.cost > cost then return "The price is another one now: look again" end
    end
    local why = F.whyNot()
    if why then return why end
    local r = D.of(t.k)
    D.remember(t.k)
    r.things, r.stock, r.next = t.new.things, t.new.stock, t.new.next
    F.back()
    D.keep(t.k)
    why = D.settleUp(t.k)
    say(short(t.h) .. " - " .. (why and "the bill stays open: " .. why or "the furnishing stays"))
  end
  function F.tick()
    if not trial then return end
    local _, p = A.me()
    if not A.byKey(trial.k) then return F.back() end
    if p and A.flat(p, trial.h) > 120 then F.back() say("you left: the furnishing you tried is gone again") end
  end
  function F.postpone() if trial then F.back() end end
  vh.on("player_spawned", F.back)

  -- ---------------------------------------------------------------- layouts and files
  local function save() A.save("cfg.decor_plans", plans) end
  function F.store(k, h, name)                     -- -> why not
    name = F.name(name)
    if name == "" then return "It needs a name" end
    if #D.live(k) == 0 then return "Nothing stands here yet" end
    local at
    for i, p in ipairs(plans) do if p.name == name then at = i end end
    if not at and #plans >= PLANS then return PLANS .. " layouts are the most: forget one first" end
    plans[at or #plans + 1] = F.plan(k, h, name)
    save()
    say("layout kept: " .. name)
  end
  function F.forget(i) table.remove(plans, i) save() end
  function F.export(p)                             -- -> file name, or nil and why
    if not vh.has("write_file") then return nil, "This needs the permission to write files" end
    local base, text = F.fileName(p.name), F.toFile(p)
    local name
    for i = 1, 30 do                               -- never over another one
      local try = base .. (i > 1 and "-" .. i or "") .. ".txt"
      local there, why = vh.read_file(try)
      if there == text then return try end
      if not there and not why then name = try break end
    end
    if not name then return nil, "Too many files with this name" end
    local ok, why = pcall(vh.write_file, name, text)
    if not ok then vh.log("home: " .. tostring(why)) return nil, "The file could not be written" end
    return name
  end
  function F.import(name)                          -- -> plan, or nil and why
    name = tostring(name or ""):gsub("^%s+", ""):gsub("%s+$", ""):gsub("%.[tT][xX][tT]$", "")
    if not name:match("^[%w_%-]+$") or #name > 60 then return nil, "Letters, digits and - only" end
    local function read(file)                      -- some names the menu does not even look for: too long, or one that Windows keeps for itself
      local ok, got = pcall(vh.read_file, file)
      return ok and got or nil
    end
    local text = read(name .. ".txt") or not name:match("^furnishing%-") and read("furnishing-" .. name .. ".txt") or nil
    return F.fromFile(text)
  end

  -- ---------------------------------------------------------------- the pages
  local function text(t, tone) return {kind = "text", text = t, tone = tone} end
  local function button(t, on, o) o = o or {} return {kind = "button", text = t, on = on, confirm = o.confirm, why = o.why} end
  local function answer(why) if why then say(why) return false, why end end
  local P = {}
  function P.decor(k, h)
    local r = D.of(k)
    local bill, c = D.bill(r), #D.live(k)
    local page = {title = "Furniture you place", {kind = "head", text = short(h), right = c .. " of " .. D.MOST, tone = c >= D.MOST and "warn" or nil}}
    if r.wait then add(page, text("The bank books your furniture: " .. money(r.wait) .. ".")) 
    elseif bill > 0 then
      add(page, {text = "The bill is open", sub = "Until it is paid nothing new comes and nothing paid is sold", right = money(bill), tone = "warn"},
        button("Pay " .. money(bill), function() return answer(D.settleUp(k)) end, {why = A.busy() or A.have() < bill and "Not enough money" or nil}))
    end
    if trial and trial.k == k then add(page, {text = "You are trying a furnishing", sub = trial.plan.name, tone = "good", open = "dectry:" .. k}) end
    if A.decor_edit then add(page, button("Furnish this home", function() return answer(A.decor_edit.begin(h)) end, {why = A.decor_edit.why(h)})) end
    add(page, {text = "My pieces", sub = "Also those hidden behind others", right = tostring(c + #r.stock), open = "decmine:" .. k}, {text = "Layouts", sub = "Under a name, for this home or another", right = tostring(#plans), open = "declay:" .. k},
      {text = "As it was before", sub = "The last seven furnishings", right = tostring(#r.old), open = "decold:" .. k})
    if vh.has("mission") then add(page, text("The furniture stands there when you come home. It belongs to this save.")) end
    return page
  end
  function P.decmine(k, h)
    local r, page = D.of(k), {title = "My pieces"}
    local closed = r.wait and "One moment, the bank is busy" or D.editing and D.editing() and "Finish furnishing first" or trial and trial.k == k and "Decide about the furnishing you try first" or nil
    if #r.things + #r.stock == 0 then return add(page, text("Nothing yet.")) end
    local function row(t, i, list)
      local p, gone = D.piece(t.id), D.broken(t.id)
      local locked = closed or t.p and D.open(k) and "Pay the open bill first" or nil
      return {text = p and p.name or t.id, sub = not p and "Not in the list any more" or gone and "It does not load in your game" or p.group, right = t.p and money(D.back(t)) or "not paid", tone = gone and "warn" or nil, why = locked,
        confirm = not locked and (t.p and "Sell it for " .. money(D.back(t)) .. "?" or "Send it back? It is not paid yet.") or nil, on = not locked and function()
          if list[i] ~= t then return end
          if list == r.things then D.remember(k) else D.mark(k) end
          table.remove(list, i)
          if t.p then D.sell(r, t) end
          D.settleUp(k)
          D.keep(k)
        end or nil}
    end
    if #r.things > 0 then add(page, {kind = "section", text = "In the home"}) end
    for i, t in ipairs(r.things) do if #page < 110 then add(page, row(t, i, r.things)) end end
    if #r.stock > 0 then add(page, {kind = "section", text = "In your stock"}, text("Yours and paid. Take it from the list My pieces while you furnish.")) end
    for i, t in ipairs(r.stock) do if #page < 190 then add(page, row(t, i, r.stock)) end end
    return page
  end
  function P.decold(k)
    local r, page = D.of(k), {title = "As it was before", text("What stands now is kept here instead, and what does not belong to it goes into your stock. What is yours costs nothing. What you sold since then, or never paid, has to be paid.")}
    local closed = trial and "Decide about the furnishing you try first" or nil
    for i, o in ipairs(r.old) do
      local cost = D.backCost(k, i)
      add(page, {text = o.when, sub = cost > 0 and "Costs " .. money(cost) or nil, right = D.count(o.text) .. " things", why = closed, confirm = not closed and (cost > 0 and "Go back to this for " .. money(cost) .. "?" or "Go back to this?") or nil, on = not closed and function()
        if r.old[i] ~= o or D.backCost(k, i) ~= cost then return false, "It has changed: look again" end
        local why = D.goBack(k, i)
        if why then return answer(why) end
        why = cost > 0 and D.settleUp(k) or nil
        say("the furnishing is as it was" .. (why and ". The bill stays open: " .. why or ""))
      end or nil})
    end
    return #r.old > 0 and page or add(page, text("Nothing yet."))
  end
  function P.declay(k, h)
    local page = {title = "Layouts"}
    local at = select(2, A.me())
    local here = at and A.flat(at, h) <= 120
    add(page, {kind = "input", text = "Keep this one as", sub = "The name of the layout", value = "", max = 40, on = function(t) return answer(F.store(k, h, t)) end})
    for i, p in ipairs(plans) do
      local from = A.byId(p.home)
      add(page, {kind = "section", text = p.name}, {text = "Try it here", sub = (p.home == h.id and "Made for this home" or from and "From " .. short(from) or "From another place"), right = D.count(p.text) .. " things", why = not here and "Go there first" or nil,
          on = here and function() local why = F.try(k, h, p) if why then return answer(why) end say("nothing is paid yet: keep it or go back, on the page of this home") end or nil},
        {text = "Write a file to pass on", on = function() local name, why = F.export(p) if not name then return answer(why) end say("written: " .. name .. ", in the folder of the mod Better Life") end},
        {text = "Forget it", tone = "quiet", confirm = "Forget this layout?", on = function() if plans[i] == p then F.forget(i) end end})
    end
    add(page, {kind = "section", text = "A file from somebody else"}, text("Put it into the folder of the mod Better Life and write its name here. Only the places of things we know are read."),
      {kind = "input", text = "File", sub = "Such as furnishing-beach", value = file, max = 60, on = function(t)
        file = F.name(t)
        local p, why = F.import(t)
        if not p then return answer(why) end
        if not here then return answer("Go there first") end
        why = F.try(k, h, p)
        if why then return answer(why) end
        say("nothing is paid yet: keep it or go back, on the page of this home")
      end})
    return page
  end
  function P.dectry(k)
    local t = trial
    local page = {title = "Trying a furnishing"}
    if not t or t.k ~= k then return add(page, text("Nothing is being tried.")) end
    add(page, {kind = "head", text = t.plan.name, right = t.cost > 0 and money(t.cost) or "free"}, {text = "Things in it", right = tostring(t.things)}, {text = "Yours already", right = tostring(t.things - t.count)}, {text = "New", right = tostring(t.count)})
    if #t.new.stock > 0 then add(page, {text = "In your stock then", right = tostring(#t.new.stock), tone = "quiet"}) end
    if t.out > 0 then add(page, {text = "Do not fit here", sub = "They would stand outside your home", right = tostring(t.out), tone = "warn"}) end
    if t.strange + t.missing > 0 then add(page, {text = "Not in your game", right = tostring(t.strange + t.missing), tone = "warn"}) end
    if t.bad > 0 then add(page, {text = "Lines nobody can read", right = tostring(t.bad), tone = "warn"}) end
    return add(page, button("Keep it", function() return answer(F.keep()) end, {why = F.whyNot(), confirm = t.cost > 0 and "Pay " .. money(t.cost) .. " for it?" or nil}), button("Go back", F.back), button("Turn all of it a quarter", F.turn), text("Nothing is paid or kept yet."))
  end
  F.PATHS = {"decor", "decmine", "decold", "declay", "dectry"}
  function F.page(what, k, h)
    if not D.ready then D.need() return {title = "Furniture you place", text(D.WAIT .. ".")} end
    return P[what](k, h)
  end
  return F
end
