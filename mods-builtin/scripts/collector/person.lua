-- Collector, the collector in person: once a game day somebody waits at a pawn shop or a jeweller's and looks for one certain thing out of
-- your bag. Sell it, haggle, or swap it for something you are missing; now and then what they offer is a fake, so look at it first.
-- Off at first: whether the game really lets a mod take a collectable out of the bag and put one in has not been seen yet. So each deal is
-- checked with the game's own count: money only when the thing has really gone.
return function(vh, S, H)                         -- H: count(id), have() -> list of {id, group, name}, missing() -> list, log(...), name(id)
  local M = {}
  local PRICE = {cards = {40, 110}, finds = {150, 450}, reading = {30, 80}, films = {60, 150}, valuables = {200, 700}}      -- from, and so much more at most
  local LOOKS = {"s_m_x_aa_officeworkermid_00", "a_m_o_aa_genpopretireecasual_mixed_mixed_mid_00", "a_f_o_aa_genpopretireecasual_mixed_mixed_mid_00"}
  local shops = {}
  for line in (vh.read_file("places.txt") or ""):gmatch("[^\r\n]+") do
    local x, y, z, name = line:match("^pawn|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(.+)$")
    if x then shops[#shops + 1] = {x = x + 0.0, y = y + 0.0, z = z + 0.0, name = name} end
  end
  local today = vh.store.get("person", nil)       -- {day, id, price, other, fake, done, at = {x, y, z, name}}
  if type(today) ~= "table" or type(today.at) ~= "table" then today = nil end
  local q, busy, mark, tryAt = nil, false, nil, -1e9
  local haggled, looked

  local function save() vh.store.set("person", today) end
  local function unmark() if mark then vh.marker_remove(mark); mark = nil; vh.emit("guide_off", {from = "Collector"}) end end
  local function group(id) for _, i in ipairs(H.have()) do if i.id == id then return i.group end end end
  function M.close(why, how)
    unmark()
    if q then local was = q q = nil was.gone = nil S.leave(was, why, how) end
    haggled, looked = nil, nil
  end
  function M.today() return today end
  local found
  vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == "collector" and type(v.list) == "table" then found = v.list end end)
  local function choose()                          -- what and where today; from a timer
    busy = true
    found = nil
    vh.emit("place_find", {["for"] = "collector", kinds = {"pawn"}, from = 0, to = 6000, most = 20})
    vh.wait(500)
    busy = false
    local me, have = S.me(), H.have()
    if not me or #have == 0 then return end
    local here, best, bestD = S.pos(me), nil, 1e9
    for _, list in ipairs({found or {}, shops}) do
      for _, s in ipairs(list) do
        local d = tonumber(s.x) and tonumber(s.y) and S.far(s, here) or 1e9
        if d > 80 and d < bestD then best, bestD = s, d end
      end
    end
    if not best then return end
    local want = have[math.random(#have)]
    local span = PRICE[want.group] or PRICE.cards
    local missing = H.missing()
    today = {day = S.day(), id = want.id, price = S.wage(span[1] + math.random(0, span[2])), other = #missing > 0 and missing[math.random(#missing)].id or nil, fake = math.random(8) == 1,
             at = {x = best.x + 0.0, y = best.y + 0.0, z = (tonumber(best.ground) or tonumber(best.z) or here.z) + 0.0, name = best.name}}
    save()
    H.log("the collector looks for %s at %s, $%d%s", H.name(want.id), best.name, today.price, today.fake and ", with a fake" or "")
    H.build()
  end

  -- ---------------------------------------------------------------- the deal
  local function gone(id, before, give, done)      -- take one out; done(ok) once the game's own count has answered
    local ok, why = vh.take_item(id, 1)
    if not ok then H.log("not taken: %s", why) return done(false) end
    local tries = 0
    local function look()
      tries = tries + 1
      local now = H.count(id)
      if now and now < before then H.log("taken, seen after %d ms", tries * 300) return done(true) end
      if tries >= 10 then H.log("the count did not change: %s", tostring(now)) return done(false) end
      vh.after(300, look)
    end
    vh.after(300, look)
  end
  local function finish(text, amount)
    today.done = true
    save()
    vh.note{kind = amount and "receipt" or "info", title = "Collector", text = text, amount = amount, seconds = 8}
    M.close("done")
    H.build()
  end
  local function pay(sum, text)
    local ok, why = vh.cash_add(sum)
    if ok then vh.emit("income", {from = "collector", what = H.name(today.id), sum = sum, kind = "sale"}) finish(text, "$" .. sum)
    else H.log("not paid: %s", why) vh.give_item(today.id, 1) finish("Your wallet is full. You keep it.") end
  end
  local talk
  local function sell(sum)
    local before = H.count(today.id)
    if not before or before < 1 then return finish("You do not have it any more.") end
    busy = true
    gone(today.id, before, nil, function(ok)
      busy = false
      if not today then return end
      if ok then pay(sum, "Sold") else finish("The game does not let go of it. You keep it, and there is no money.") end
    end)
  end
  local function swap()
    local before = H.count(today.id)
    if not before or before < 1 then return finish("You do not have it any more.") end
    if today.fake then
      if looked then return finish("You leave the fake where it is.") end
      busy = true
      return gone(today.id, before, nil, function(ok) busy = false if ok then finish("It was a fake. Look closely next time.") else finish("The game does not let go of it. You keep it.") end end)
    end
    busy = true
    gone(today.id, before, nil, function(ok)
      busy = false
      if not today then return end
      if not ok then return finish("The game does not let go of it. You keep it.") end
      local was = H.count(today.other) or 0
      vh.give_item(today.other, 1)
      vh.after(1500, function()
        if (H.count(today.other) or 0) > was then finish("Swapped") else pay(today.price, "The swap did not work, so it was sold") end
      end)
    end)
  end
  talk = function()
    if busy or not q or not today or today.done then return end
    local name = H.name(today.id)
    local options = {{id = "sell", text = "Sell it", right = "$" .. today.price}}
    if not haggled then options[#options + 1] = {id = "more", text = "Ask for more"} end
    if today.other then options[#options + 1] = {id = "swap", text = "Swap it"} end
    if today.other and not looked then options[#options + 1] = {id = "look", text = "Look at theirs closely"} end
    options[#options + 1] = {id = "no", text = "I keep it"}
    local text = haggled == "up" and "All right, a little more. That is my last word." or haggled == "down" and "Too much. Now I pay less than before."
      or looked and (today.fake and "Look at it, yes. The print is blurred at the edge." or "Look at it, yes. It is real.") or "I am looking for one thing, and you have it."
    vh.talk{ped = q.ped, name = "Collector", text = text, options = options, seconds = 30, note = nil, on_answer = function(id)
      if not today or today.done then return end
      if id == "sell" then return sell(today.price) end
      if id == "swap" then return swap() end
      if id == "more" then
        haggled = math.random(100) <= 60 and "up" or "down"
        today.price = math.max(1, math.floor(today.price * (haggled == "up" and 1.25 or 0.85)))
        save()
        return vh.after(200, talk)
      end
      if id == "look" then looked = true return vh.after(200, talk) end
      if id == "no" then finish("You keep it. There is another day.") end
    end}
    H.log("offer: %s for $%d, or %s", name, today.price, today.other and H.name(today.other) or "nothing")
  end

  function M.way()
    if not today or today.done then return vh.notify("Collector: nobody is waiting today") end
    unmark()
    mark = vh.marker_add(today.at, "friendly")
    vh.emit("guide_to", {name = today.at.name, x = today.at.x, y = today.at.y, z = today.at.z, from = "Collector"})
  end
  function M.tick()                                -- every two seconds while the switch is on
    local me = S.me()
    if not me or busy then return end
    if today and today.day ~= S.day() and not q then today = nil end
    if q and (not S.free() or S.hour() < 9 or S.hour() >= 20) then return M.close("closed") end
    if not today then if S.free() then vh.after(0, choose) end return end
    if today.done then return end
    local d = S.far(S.pos(me), today.at)
    if d < 20 then unmark() end
    if q or d > 80 or not S.free() or S.hour() < 9 or S.hour() >= 20 or vh.ticks() - tryAt < 8000 then return end
    tryAt = vh.ticks()
    vh.after(0, function()
      if q or not today then return end
      local r, deg = vh.road_near(today.at)
      local at = today.at
      if r then                                    -- on the pavement: between the road and the door
        local away = S.far(r, at)
        if away > 7 then at = {x = r.x + (at.x - r.x) / away * 6.5, y = r.y + (at.y - r.y) / away * 6.5, z = r.z}
        else local h = math.rad(deg or 0) at = {x = r.x + math.cos(h) * 6.5, y = r.y + math.sin(h) * 6.5, z = r.z} end
      end
      local why
      q, why = S.person{model = LOOKS[S.day() % #LOOKS + 1], at = at, heading = math.random() * 6.28, pose = "wait", name = "Collector", text = "Talk to the collector",
        on_use = function() vh.after(0, talk) end, gone = function() q = nil end}
      H.log("the collector %s", q and "waits" or "did not come: " .. tostring(why))
    end)
  end
  function M.text()                                -- for the page
    if not today then return "nobody yet" end
    if today.done then return "was there today" end
    return H.name(today.id) .. " - " .. tostring(today.at.name)
  end
  return M
end
