-- Harbour jobs, the catch: which fish it is, the ice box, what a harbour pays today, and the book of your best ones.
--   a species   has a weight, a price for each kilogram, an hour (day, night or any) and how far from the jetties it lives
--   the price   goes by harbour, species and day: between 70 and 130 % of the usual one, the same for everybody who asks again that day
--   freshness   whole for three hours of the game, then less each hour, 40 % after fifteen. Nothing goes bad for good
--   the game    knows nothing of all this: these are our fish, and nothing goes into the bag of the game
return function(vh, S, H)                         -- H: log(...), say(text), quays() the jetties at the sea, near(list, p, from, to), dist(metres)
  local F = {}
  F.LIST = {
    {id = "snapper", name = "Yellowtail snapper", low = 1, high = 3, price = 7, from = 0, weight = 5},
    {id = "mackerel", name = "Spanish mackerel", low = 1, high = 5, price = 4, from = 0, weight = 5},
    {id = "barracuda", name = "Barracuda", low = 4, high = 18, price = 3, from = 0, weight = 3},
    {id = "lionfish", name = "Lionfish", low = 1, high = 2, price = 14, from = 300, weight = 2},
    {id = "grouper", name = "Red grouper", low = 3, high = 14, price = 8, from = 500, weight = 4, when = "day"},
    {id = "mahi", name = "Mahi-mahi", low = 4, high = 16, price = 7, from = 900, weight = 4, when = "day"},
    {id = "tuna", name = "Blackfin tuna", low = 6, high = 20, price = 9, from = 1200, weight = 3},
    {id = "wahoo", name = "Wahoo", low = 8, high = 30, price = 8, from = 1800, weight = 2, when = "day"},
    {id = "cobia", name = "Cobia", low = 8, high = 30, price = 7, from = 500, weight = 2, when = "night"},
    {id = "swordfish", name = "Swordfish", low = 20, high = 40, price = 11, from = 1500, weight = 2, when = "night"},
  }
  local BY = {}
  for _, f in ipairs(F.LIST) do BY[f.id] = f end
  local FRESH, STALE, LEAST = 180, 900, 0.4        -- minutes of the game
  local box, book, asked, panel
  function F.fetch()
    box, book = vh.store.get("box", nil), vh.store.get("book", nil)
    if type(box) ~= "table" or type(box.fish) ~= "table" then box = {fish = {}} end
    if type(book) ~= "table" then book = {} end
    asked = nil
  end
  F.fetch()
  function F.box() return box end
  function F.book() return book end
  local function save() vh.store.set("box", box) vh.store.set("book", book) end

  local function night() local h = S.hour(); return h >= 20 or h < 6 end
  function F.bites(from)                          -- what lives there at this hour, with its weight in the draw
    local list, sum = {}, 0
    for _, f in ipairs(F.LIST) do
      if from >= f.from and (not f.when or (f.when == "night") == night()) then list[#list + 1] = f; sum = sum + f.weight end
    end
    return list, sum
  end
  local function draw(from, most)
    local list = F.bites(from)
    local fits, sum = {}, 0
    for _, f in ipairs(list) do if f.low <= most then fits[#fits + 1] = f; sum = sum + f.weight end end
    local x = math.random(sum)
    for _, f in ipairs(fits) do x = x - f.weight; if x <= 0 then return f end end
  end
  -- KG kilograms came on board at a spot FROM metres off the jetties: which fish they were. -> list of {id, kg}, the names in one line
  function F.catch(kg, from, area)
    local got, names, record = {}, {}, nil
    for _ = 1, 60 do
      if kg < 1 then break end
      local f = draw(from, kg)
      if not f then break end
      local w = math.min(kg, math.random(f.low, f.high))
      kg = kg - w
      got[#got + 1] = {id = f.id, kg = w}
      if #names < 4 then names[#names + 1] = string.format("%s, %d kg", vh.translate(f.name), w) end
      local b = type(book[f.id]) == "table" and book[f.id] or {n = 0, best = 0}
      b.n = (tonumber(b.n) or 0) + 1
      if w > (tonumber(b.best) or 0) then
        if b.n > 1 then record = f end
        b.best, b.day, b.area = w, S.day(), area
      end
      book[f.id] = b
    end
    vh.store.set("book", book)
    if #got > #names then names[#names + 1] = vh.translate(string.format("and %d more", #got - #names)) end
    return got, table.concat(names, " · "), record
  end
  function F.load(list)                           -- into the ice box: the time counts from the oldest one
    if #list == 0 then return end
    if #box.fish == 0 then box.since = S.minute() end
    for _, x in ipairs(list) do if #box.fish < 60 then box.fish[#box.fish + 1] = x end end
    asked = nil
    save()
  end
  function F.kg() local kg = 0; for _, x in ipairs(box.fish) do kg = kg + (tonumber(x.kg) or 0) end return kg end
  function F.fresh()                              -- 1 down to 0.4
    local age = S.minute() - (tonumber(box.since) or S.minute())
    if age < 0 then box.since, age = S.minute(), 0 end      -- an older save
    return math.max(LEAST, 1 - (1 - LEAST) * math.max(0, age - FRESH) / (STALE - FRESH))
  end
  function F.factor(quay, id, day)                -- 0.7 to 1.3, the same all day
    local h = 17
    for c in (quay .. "|" .. id .. "|" .. (day or S.day())):gmatch(".") do h = (h * 31 + c:byte()) % 1000003 end
    return 0.7 + h % 61 / 100
  end
  function F.worth(quay)
    local sum = 0
    for _, x in ipairs(box.fish) do local f = BY[x.id]; if f then sum = sum + x.kg * f.price * F.factor(quay, x.id) end end
    return math.max(1, math.min(5000, S.wage(math.floor(sum * F.fresh()))))
  end
  function F.best(p)                              -- of the six nearest: where the most is paid
    local q, sum, far
    for i, v in ipairs(H.near(H.quays(), p, 0, 20000)) do
      if i > 6 then break end
      local w = F.worth(v[1].name)
      if not sum or w > sum then q, sum, far = v[1], w, v[2] end
    end
    return q, sum, far
  end
  function F.sell(quay)
    if #box.fish == 0 then return H.say("there is nothing on ice") end
    local sum, kg = F.worth(quay), F.kg()
    local ok, why = vh.cash_add(sum)
    if not ok then return H.say("not paid - " .. tostring(why)) end
    H.log("sold %d kg at %s for $%d, fresh %.0f %%", kg, quay, sum, F.fresh() * 100)
    vh.emit("income", {from = "harbour", what = "Fish", sum = sum, kind = "sale", t = S.minute()})
    vh.note{kind = "receipt", title = "The catch is sold", text = string.format("%d kg at %s", kg, quay), amount = "+$" .. sum, seconds = 10}
    box = {fish = {}}
    save()
    return sum
  end
  function F.offer(q, p)                          -- the buyer at the jetty: once for each place you come to
    if #box.fish == 0 or panel or asked == q.name then return end
    asked = q.name
    local sum = F.worth(q.name)
    local other, more, far = F.best(p)
    local text = string.format("%d kg, freshness %d %%.", F.kg(), math.floor(F.fresh() * 100 + 0.5))
    if other and other.name ~= q.name and more > sum then text = vh.translate(text) .. " " .. vh.translate(string.format("At %s they pay $%d today, %s from here.", other.name, more, H.dist(far))) end
    panel = vh.talk{name = "The fish buyer", side = q.name, text = text, seconds = 30, options = {{id = "sell", text = "Sell it here", right = "$" .. sum}, {id = "keep", text = "Keep it on ice"}}, on_answer = function(id)
      panel = nil
      if id == "sell" then F.sell(q.name) end
    end}
    if not panel then asked = nil end             -- no room for a talk just now: the buyer asks as soon as there is
  end
  function F.away(p)                              -- far from the last jetty: it asks again there
    if not asked then return end
    for _, q in ipairs(H.quays()) do if q.name == asked and S.far(q, p) > 300 then asked = nil end end
  end
  function F.close() if panel then vh.note_close(panel); panel = nil end end
  function F.text()
    if #box.fish == 0 then return "nothing" end
    return string.format("%d kg, freshness %d %%", F.kg(), math.floor(F.fresh() * 100 + 0.5))
  end
  function F.page(page)
    page:section("Your catch")
    page:status("On ice", F.text)
    page:help("Fresh for three hours of the game, then it is worth less each hour. Stop at a marina or a boat ramp and the buyer asks you.")
    page:action("Where they pay the most", function()
      local p = S.me() and S.pos(S.me())
      if #box.fish == 0 or not p then return H.say("there is nothing on ice") end
      local q, sum, far = F.best(p)
      if not q then return H.say("there is no jetty near here") end
      vh.emit("guide_to", {name = q.name, x = q.x, y = q.y, z = q.z, from = "harbour"})
      H.say(string.format("%s pays $%d, %s from here", q.name, sum, H.dist(far)))
    end)
    page:section("Fishing book")
    for _, f in ipairs(F.LIST) do
      page:status(f.name, function()
        local b = book[f.id]
        return type(b) == "table" and (tonumber(b.n) or 0) > 0 and string.format("%d caught, the best %d kg", b.n, b.best) or "not yet"
      end)
    end
    page:help("What bites goes by the hour and by how far out you are.")
  end
  return F
end
