-- What the jobs share: ranks, the events of the part Work, booking a wage, papers, a red light, a firm of your own. The same file lies in
-- City jobs, Courier jobs, Taxi fares, Air service and Harbour jobs. Needs stage.lua (S) and vouch.lua; a firm (J.firm) needs receipts.lua, too.
--   local J = load(vh.read_file("job.lua"), "=job")()(vh, S, "courier", {label = "Courier", names = {five}, opens = {five}, steps = {five}, count = fn})
--   ranks    J.rank() 1 to 5 by the number of jobs done, J.grown(before) says what a new one opens
--   money    J.book(what, sum, kind) pays into the wallet, or the account, or later, and tells Economy; J.over{...} tells Work that a job ended
--   work     J.offers(fn) answers "job_ask" with the list of fn, J.take(fn) starts what was picked there
--   papers   J.may("car" or "pilot" or "boat"): false and why, when a part says so. Nobody answers: everything counts as valid
--   register J.asks{id = {what, need}} asks the register about your jobs ("may_ask", need as there), J.let(id): true, or false, why, help
--   law      J.law(): "redlight" or "speed" once when it happens; from Traffic rules, or from the game itself when that is off

return function(vh, S, ID, o)
  local J = {label = o.label}
  local function n(name, ...) return vh.native(name, ...) end
  local V = load(vh.read_file("vouch.lua"), "=vouch")()(vh, ID)      -- bookings of the account
  J.account = V
  local STEPS = o.steps or {0, 8, 20, 40, 70}

  -- ---------------------------------------------------------------- ranks
  function J.rank()
    if o.rank then return o.rank() end
    local c, r = o.count(), 1
    for i = 2, 5 do if c >= STEPS[i] then r = i end end
    return r
  end
  function J.name(r) return o.names[r or J.rank()] end
  function J.next() local r = J.rank(); return r < 5 and (o.steps or STEPS)[r + 1] - o.count() or nil end
  function J.rankText()
    local left = J.next()
    return left and string.format("%d of 5, %s: %d more to the next", J.rank(), J.name(), left) or string.format("5 of 5, %s", J.name())
  end
  function J.grown(before)
    local r = J.rank()
    if r > before then vh.note{kind = "info", title = o.label, text = string.format("New rank: %s. %s", o.names[r], o.opens[r])} end
    return r > before
  end

  -- ---------------------------------------------------------------- money and the part Work
  local owed = vh.store.get("job_owed", {})      -- wages that neither the wallet nor the account took: {{what, sum, kind, who}}, the oldest first
  if type(owed) ~= "table" then owed = {} end
  local function put(what, sum, kind)
    local ok, why = vh.cash_add(sum)
    if not ok then ok, why = V.add(sum, what) end      -- a full wallet
    if ok then vh.emit("income", {from = ID, what = what, sum = sum, kind = kind or "wage", t = S.minute()}) end
    return ok, why
  end
  function J.book(what, sum, kind)               -- -> ok, why, the sum it was in the end. Not ok: not yet, it is owed to you and paid as soon as it can be
    sum = math.max(1, math.min(5000, S.wage(math.floor(sum))))
    local ok, why = put(what, sum, kind)
    if not ok then
      if #owed >= 20 then table.remove(owed, 1) end
      owed[#owed + 1] = {what = tostring(what), sum = sum, kind = kind, who = S.who()}
      vh.store.set("job_owed", owed)
      vh.log(string.format("%s: $%d not booked (%s), it is owed", ID, sum, tostring(why)))
    end
    return ok, why, sum
  end
  vh.every(10000, function()
    if #owed == 0 or not S.me() or vh.paused() then return end
    local who, at = S.who(), nil                  -- each of the two gets their own
    for i, x in ipairs(owed) do if type(x) ~= "table" or not x.who or x.who == who then at = i break end end
    if not at then return end
    local e = owed[at]
    local sum = type(e) == "table" and math.tointeger(tonumber(e.sum))
    if sum and sum >= 1 and sum <= 5000 then
      if not put(tostring(e.what), sum, e.kind) then return end
      vh.notify(string.format("%s: $%d that was still owed to you is paid", o.label, sum))
    end
    table.remove(owed, at)
    vh.store.set("job_owed", owed)
  end)
  function J.over(v)                             -- {id, title, pay, good, stars, since}
    vh.emit("job_over", {from = ID, id = v.id, title = v.title, pay = v.pay or 0, good = v.good == true, stars = math.max(0, math.min(5, v.stars or (v.good and 5 or 1))),
                         minutes = v.since and math.floor((vh.ticks() - v.since) / 60000 + 0.5) or 0, why = type(v.why) == "string" and v.why or nil})
  end
  function J.offers(fn)
    vh.on("job_ask", function()
      if vh.has("mission") and vh.mission() ~= false then return end      -- nil: it cannot be told
      for i, v in ipairs(fn() or {}) do
        if i > 3 then break end
        v.from, v.rank, v.ranks = ID, J.rank(), o.names
        if v.ok == nil then v.ok = true end
        if v.pay then v.pay = S.wage(math.floor(v.pay)) end
        vh.emit("job_offer", v)
      end
    end)
  end
  function J.take(fn) vh.on("job_take", function(_, v) if type(v) == "table" and v.from == ID then fn(tostring(v.id or "")) end end) end
  function J.night() local h = S.hour(); return h >= 22 or h < 6 end

  -- ---------------------------------------------------------------- papers
  local lic, licAt, eco = nil, -1e9, nil
  local ecoAt = -1e9
  vh.on("licence", function(_, v) if type(v) == "table" then lic, licAt = v, vh.ticks() end end)
  vh.on("economy", function(_, v) if type(v) == "table" and type(v.papers) == "table" then eco, ecoAt = v.papers, vh.ticks() end end)
  function J.points() return vh.ticks() - licAt < 60000 and tonumber(lic.points) or vh.ticks() - ecoAt < 60000 and tonumber(eco.points) or 0 end
  function J.may(kind)
    if vh.ticks() - licAt < 60000 and type(lic.kinds) == "table" and lic.kinds[kind] then
      local s = lic.kinds[kind]
      if s ~= "valid" then return false, s == "none" and "You have no licence for this" or s == "expired" and "Your licence has run out" or "Your licence is suspended" end
    elseif vh.ticks() - ecoAt < 60000 then
      if kind == "car" and eco.suspended then return false, "Your licence is suspended" end
      if kind == "car" and eco.licence == false then return false, "You have no licence for this" end
      if eco.kind == kind and eco.allowed == false then return false, "You have no licence for this" end
    end
    return true
  end

  -- ---------------------------------------------------------------- what your register says about a job
  -- Asked every 20 seconds and as soon as something in it changes, so the answer is there when it is needed. An answer older than 45
  -- seconds counts for nothing: nobody keeps a register any more, and then everything is allowed.
  local jobs, answers = nil, {}
  local function askAll() for id, q in pairs(jobs) do vh.emit("may_ask", {id = ID .. "." .. id, from = ID, what = q.what, need = q.need}) end end
  function J.asks(list)
    jobs = list
    vh.on("may", function(_, v)
      local id = type(v) == "table" and type(v.id) == "string" and v.id:sub(1, #ID + 1) == ID .. "." and v.id:sub(#ID + 2)
      if id and jobs[id] then answers[id] = {ok = v.ok ~= false, why = type(v.why) == "string" and v.why or "Your register says no", help = type(v.help) == "string" and v.help or nil, at = vh.ticks()} end
    end)
    vh.on("register_changed", function() vh.after(300, askAll) end)
    vh.every(20000, function() if not vh.paused() then askAll() end end)
    vh.after(1500, askAll)
  end
  function J.let(id)
    local a = answers[id]
    if not a or a.ok or vh.ticks() - a.at > 45000 then return true end
    return false, a.why, a.help
  end

  -- ---------------------------------------------------------------- the law at the wheel, for those who sit beside you
  local heard, last, quiet = {}, {}, false
  local fast = 0
  vh.on("traffic_offence", function(_, v)
    if type(v) == "table" and (v.what == "redlight" or v.what == "speed" or v.what == "fast") then heard[v.what == "fast" and "speed" or v.what] = vh.ticks() end
  end)
  -- Asked about twice a second, only while somebody rides along. The counter gives the ms since the last red light; it is believed
  -- once it was quiet, and a limit of -1 means the road has none.
  function J.law(car)
    local now, what = vh.ticks(), nil
    for k, at in pairs(heard) do heard[k] = nil; if now - at < 5000 then what = k end end
    if not what and car then
      local since = n("PLAYER::_0x1AD78A0216DC5A93", n("PLAYER::GET_PLAYER_INDEX"))
      if type(since) == "number" then
        if since > 5000 or since < 0 then quiet = true elseif quiet and since < 1000 then what = "redlight" end
      end
      local limit = n("_UNNAMED::_0x0E2EAF351DD42328", car, false)
      if type(limit) == "number" and limit > 3 and n("ENTITY::GET_ENTITY_SPEED", car) > limit * 1.35 then fast = fast + 1 else fast = 0 end
      if not what and fast >= 6 then what = "speed" end
    end
    if not what or now - (last[what] or -1e9) < 15000 then return nil end
    last[what] = now
    return what
  end

  -- ---------------------------------------------------------------- places and words
  function J.places(file)                        -- a file kind|x|y|z|name -> {kind = {{name, x, y, z}, ...}}
    local by = {}
    for line in (vh.read_file(file) or ""):gmatch("[^\r\n]+") do
      local kind, x, y, z, name = line:match("^([^#|][^|]*)|([^|]+)|([^|]+)|([^|]+)|(.+)$")
      x, y = tonumber(x), tonumber(y)
      if x and y then by[kind] = by[kind] or {}; table.insert(by[kind], {name = name, x = x, y = y, z = tonumber(z) or 0.0}) end
    end
    return by
  end
  function J.near(list, p, from, to)             -- those between FROM and TO metres, the nearest first; each is {place, metres}
    local hits = {}
    for _, q in ipairs(list or {}) do local d = S.far(p, q); if d >= (from or 0) and d <= (to or 1e9) then hits[#hits + 1] = {q, d} end end
    table.sort(hits, function(a, b) return a[2] < b[2] end)
    return hits
  end
  -- A place stands on a map, often in the middle of a building: the road beside it, when there is one within MOST metres.
  function J.kerb(p, side, most)
    local s, h = vh.road_near({x = p.x, y = p.y, z = p.z}, most or 80)      -- the game alone looks about 50 m far
    if not s or S.far(p, s) > (most or 80) then return {x = p.x, y = p.y, z = p.z}, false, 0 end
    local r = math.rad(h or 0)
    return {x = s.x + math.cos(r) * side, y = s.y + math.sin(r) * side, z = s.z}, true, r
  end
  function J.dist(d)
    if vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
    return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
  end
  function J.ask(text, name, yes, no, fn, ped)   -- yes or no, also at the wheel; without an answer it is a no
    return vh.call{text = text, name = name, yes = yes, no = no, ped = ped, seconds = 15, on_answer = function(id, why) fn(id == "yes", why) end}
  end

  -- ---------------------------------------------------------------- a firm of your own: drivers who work while you do something else
  -- f = {title, price = the trade licence, hire = to take somebody on, takes = a driver's day, wage, most = a number or a function, may() may it be opened}. Settled once a game
  -- day, at most three days at once; the takings lie in the office until you fetch them. Nothing of it stands in the world.
  -- The money balance: a firm opened while Economy balances the money costs and brings twice as much (my.by), one from before stays as
  -- it was. What the page says is what you pay and get. A day's takings want 40 minutes of play (my.lived counts them, three days at
  -- most): who sleeps through a week finds no more in the office than who works for one.
  function J.firm(f)
    local F = {}
    local my = vh.store.get("firm", {open = false, drivers = 0, till = 0, day = 0, days = 0})
    F.my = my
    local shops, saveAt = 1, 0
    vh.on("economy", function(_, v) if type(v) == "table" then shops = tonumber(v.shops) or 1 end end)
    local function by() return my.open and (my.by or 1) or shops > 1 and 2 or 1 end
    function F.price() return S.cost(f.price * by()) end
    function F.hiring() return S.cost(f.hire * by()) end
    function F.lived(seconds) my.lived = math.max(0, math.min(3, (my.lived or 3) + seconds / 2400)) end
    local function save() vh.store.set("firm", my) end
    local function say(text) vh.notify(f.title .. ": " .. text) end
    local function spend(sum, what)
      local ok, why
      if (sum > 20000 or (vh.cash() or 0) < sum) and vh.has("bank_take") then ok, why = V.take(sum, what) else ok, why = vh.cash_take(sum) end
      if ok then vh.emit("expense", {from = ID, what = what, sum = sum, kind = "invest", t = S.minute()}) else say("not paid - " .. tostring(why)) end
      return ok
    end
    local receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {      -- an older save gives the money back
      firm = {has = function() return my.open end, undo = function() my.open, my.by, my.till = false, nil, 0; save() end},
      driver = {has = function() return my.drivers > 0 end, undo = function() my.drivers = math.max(0, my.drivers - 1); save() end},
    })
    F.receipts = receipts
    local function most() return type(f.most) == "function" and f.most() or f.most end
    function F.open()
      if my.open then return say("it is yours already") end
      if not f.may() then return say("you need rank 4 for this") end
      local double = by()
      local sum = F.price()
      if not spend(sum, "a trade licence") then return end
      receipts.bought("firm", sum, f.title)
      my.open, my.day, my.by = true, S.day(), double
      save()
      vh.emit("mail", {from = ID, sender = "Trade office", subject = "your trade licence", text = "Your firm may take orders from today. Hire a driver on the page of the mod or in your contacts."})
      say("open for business")
      if f.opened then f.opened() end
    end
    function F.hire()
      if not my.open then return say("open the firm first") end
      if my.drivers >= most() then return say("there is no room for another driver") end
      local sum = F.hiring()
      if not spend(sum, "a driver hired") then return end
      receipts.bought("driver", sum, "A driver, " .. f.title)
      my.drivers = my.drivers + 1
      save()
      say("a driver starts today")
    end
    function F.fire()
      if my.drivers < 1 then return say("nobody works for you") end
      my.drivers = my.drivers - 1
      save()
      say("a driver leaves you")
    end
    function F.settle()                          -- once a game day; -> what the day brought, or nil
      local today = S.day()
      if not my.open or today == my.day then return end
      local days = today > my.day and math.min(3, today - my.day) or 0
      my.day = today
      local sum, broken, lived = 0, 0, math.min(days, my.lived or 3)
      my.lived = (my.lived or 3) - lived
      for i = 1, days do
        local one = 0
        for _ = 1, my.drivers do
          if math.random(100) <= (f.breaks or 8) then broken = broken + 1; one = one - f.wage - f.repair
          else one = one + math.floor(f.takes * (0.75 + math.random() * 0.5)) - f.wage end
        end
        one = (one + (f.extra and f.extra() or 0)) * by()
        sum = sum + math.floor(one * math.max(0, math.min(1, lived - i + 1)) + 0.5)
      end
      my.days, my.last, my.broken = my.days + days, sum, broken
      my.till = math.max(0, math.min(20000, my.till + sum))
      save()
      if days > 0 and my.drivers > 0 then
        vh.emit("day_line", {from = f.title, text = "$" .. sum .. (broken > 0 and ", one car broke down" or "")})
        vh.log(ID .. ": firm: " .. days .. " days, " .. my.drivers .. " drivers, $" .. sum .. ", breakdowns " .. broken)
      end
      return sum
    end
    function F.fetch()
      if my.till < 1 then return say("there is nothing to fetch") end
      local sum = my.till                        -- no S.wage here: BY is the balance of a firm
      local ok, why
      if sum <= 5000 and (vh.cash() or 0) + sum <= 20000 then ok, why = vh.cash_add(sum) else ok, why = V.add(sum, "takings of " .. f.title) end
      if ok then vh.emit("income", {from = ID, what = "takings of " .. f.title, sum = sum, kind = "shop", t = S.minute()}) end
      if not ok then return say("not paid - " .. tostring(why)) end
      my.till = math.max(0, my.till - sum)
      save()
      say("$" .. sum .. " fetched")
    end
    function F.text()
      if not my.open then return "not open" end
      return string.format("%d of %d drivers, $%d in the office%s", my.drivers, most(), my.till, my.last and ", yesterday $" .. my.last or "")
    end
    function F.rows(page)
      page:section(f.title)
      page:status("Your firm", F.text)
      page:status("What it costs", function()
        if not my.open then return string.format("$%d to open, $%d for each driver", F.price(), F.hiring()) end
        return string.format("$%d for a driver, then $%d a day; each brings about $%d", F.hiring(), f.wage * by(), f.takes * by())
      end)
      page:action("Open the firm", F.open)
      page:help(f.help)
      page:action("Hire a driver", F.hire)
      page:help("A driver brings more than he costs; now and then a car breaks down. A day's takings want 40 minutes of play: days you sleep through bring little.")
      page:action("Let a driver go", F.fire)
      page:action("Fetch the takings", F.fetch)
    end
    vh.on("contacts_ask", function()
      if not my.open then return end
      vh.emit("contacts", {from = ID, list = {{id = "firm", name = f.title, sub = F.text(), acts = {
        {act = "fetch", text = "Send me the takings", right = "$" .. my.till, why = my.till < 1 and "There is nothing to fetch" or nil},
        {act = "hire", text = "Hire a driver", right = "$" .. F.hiring(), confirm = "Hire a driver?", why = my.drivers >= most() and "There is no room for another driver" or nil},
        {act = "fire", text = "Let a driver go", confirm = "Let a driver go?", why = my.drivers < 1 and "Nobody works for you" or nil}}}}})
    end)
    vh.on("contact_call", function(_, v)
      if type(v) ~= "table" or v.from ~= ID or v.id ~= "firm" then return end
      local act = {fetch = F.fetch, hire = F.hire, fire = F.fire}
      if act[v.act] then act[v.act]() end
    end)
    vh.every(10000, function()
      if my.open and not vh.paused() then
        F.lived(10)
        if vh.ticks() > saveAt then saveAt = vh.ticks() + 60000; save() end
      end
      F.settle()
    end)
    return F
  end
  return J
end
