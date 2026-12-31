-- Bounty, the price that stands: after an escape you can leave the money on your head. It grows by a quarter each game day, three days at
-- most. Meanwhile there is a poster of you (a page of the Browser) with your clothes, your car and the part of town, and now and then two
-- hunters in a car who want to earn it. In other clothes and in another car the poster is worth nothing: nobody finds you.
return function(vh, S, P, H)                      -- H: cfg(), log(...), book(sum, what) -> ok, why
  local M = {}
  local DAYS = 3
  local HUNTERS = {"a_m_x_aa_criminalcity_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"}
  local s = vh.store.get("standing", nil)          -- {base, since (game minute), wears, looks, car, area, half}
  if type(s) ~= "table" or type(s.base) ~= "number" or type(s.since) ~= "number" then s = nil end
  local lastHunt = -1e9
  local stats = vh.store.get("hunters", {})
  stats = {met = tonumber(stats.met) or 0, away = tonumber(stats.away) or 0, beaten = tonumber(stats.beaten) or 0}

  local function save() vh.store.set("standing", s) end
  local function wears()                          -- the pieces you have on, as one text to compare
    local out = {}
    for i, id in ipairs(vh.wears(S.me()) or {}) do out[i] = tostring(id) end
    table.sort(out)
    return table.concat(out, ","):sub(1, 2000)
  end
  local function looks()                          -- the same in words, as a witness says it
    local o = vh.outfit(S.me())
    if type(o) ~= "table" then return "everyday clothes" end
    return o.uniform and "a uniform" or o.mask and "a mask" or o.jacket and "a jacket" or (tonumber(o.warm) or 1) < 0.3 and "light clothes" or "everyday clothes"
  end
  local function carName()
    local car = S.me() and S.car(S.me())
    return car and vh.model_name(vh.model_key(car) or 0) or nil
  end
  function M.is() return s ~= nil end
  function M.days() return s and math.max(0, math.min(DAYS, (S.minute() - s.since) // 1440)) or 0 end
  function M.sum() return s and math.floor(s.base * (1 + 0.25 * M.days())) or 0 end
  function M.start(sum, car)                      -- car: the name of the last one of the chase
    local more = s ~= nil
    s = {base = math.min(5000, sum + (s and s.base or 0)), since = s and s.since or S.minute(), wears = wears(), looks = looks(), car = car or carName(), area = S.area()}
    lastHunt = vh.ticks()                         -- the first ones need their time as well
    save()
    H.log("$%d stand from now on", s.base)
    if not more then
      S.date("standing", "The price on your head is paid", S.day() + DAYS, S.hour())
      S.news(string.format("The police put a price of $%d on a head", s.base), {kind = "police", big = sum >= 1500})
    end
  end
  function M.hidden()                             -- other clothes, and not in the car of the poster
    if not s then return false end
    local car = carName()
    return wears() ~= s.wears and (car == nil or car ~= s.car)
  end
  local later, told = 0, false                    -- the money was refused: when it is tried again, and that it was said
  function M.over() return s ~= nil and S.minute() - s.since >= DAYS * 1440 and vh.ticks() >= later and S.free() end      -- the three days are up
  function M.collect(why)
    if not s then return end
    local sum = M.sum()
    local ok, no = H.book(sum, "The price on your head")
    if not ok then
      local quiet = why == "three days" and told
      if why == "three days" then later, told = vh.ticks() + 300000, true end
      if not quiet then vh.notify("Bounty: not paid - " .. tostring(no)) end
      return false
    end
    P.stop("the bounty is paid")
    s, later, told = nil, 0, false
    save()
    S.undate("standing")
    H.log("$%d collected (%s)", sum, why or "by hand")
    vh.notify(string.format("Bounty: $%d paid. The poster comes down", sum))
    return true
  end
  function M.lose(why)
    if not s then return end
    s, later, told = nil, 0, false
    save()
    S.undate("standing")
    P.stop(why)
    H.log("the standing bounty is lost: %s", why)
    vh.notify("Bounty: the price on your head is gone")
  end

  -- ---------------------------------------------------------------- the hunters
  local function met()                            -- they stand before you
    local half = math.floor(M.sum() / 2)
    stats.met = stats.met + 1
    vh.store.set("hunters", stats)
    local first = P.running() and P.running().people[1]
    local shown = vh.talk{ped = first and first.ped, name = "Bounty hunter", urgent = true, seconds = 20,
      text = string.format("That is the face from the poster. $%d for you. Or we find another way.", M.sum()),
      options = {{id = "half", text = "Give them half", right = "$" .. half}, {id = "run", text = "Run for it"}, {id = "fight", text = "Fight them", danger = true}},
      on_answer = function(id)
        local u = P.running()
        if not u or not s then return end
        if id == "half" then
          s.base = math.max(1, math.floor(s.base / 2))
          save()
          H.log("half is given")
          P.leave(u, "left")
        elseif id == "fight" then P.fight(u)
        else                                      -- they get back in and come after you; 110 metres away for 12 seconds and they give up
          P.back(u)
        end
      end}
    if not shown and P.running() then P.leave(P.running(), "left") end
  end
  function M.mark()                               -- for Enemy bars and Threat arrows: who they are
    if s then                                      -- and for the Wanted display: what of the poster still fits you
      local car = carName()
      vh.emit("description", {from = "bounty", clothes = wears() == s.wears, car = car ~= nil and car == s.car})
    end
    local u = P.running()
    for _, q in ipairs(u and u.people or {}) do if S.alive(q.ped) then vh.emit("marked_person", {from = "bounty", who = tostring(q.ped), name = "Bounty hunter", kind = "hunter"}) end end
  end
  function M.hunt()                               -- from a timer
    lastHunt = vh.ticks()
    local u, why = P.send{model = HUNTERS, weapon = H.cfg().armed and "weapon_pistol" or nil, arrived = met, over = function(how)
      if how == "beaten" then stats.beaten = stats.beaten + 1 elseif how == "lost" then stats.away = stats.away + 1; vh.notify("Bounty: they have lost you") end
      vh.store.set("hunters", stats)
    end}
    if not u then                                  -- no good place just now: again in two minutes
      lastHunt = vh.ticks() - 1080000
      H.log("no hunters: %s", why)
      return false
    end
    S.called(true)
    H.log("hunters are coming")
    M.mark()
    return true
  end
  function M.watch()                              -- every five seconds
    M.mark()
    if not s then return end
    if S.minute() < s.since - 60 then s.since = S.minute() save() end      -- an older save
    if not H.cfg().hunters or P.running() or vh.ticks() - lastHunt < 1200000 or not S.mayCall(10) or not S.mayHarm(20) then return end
    if M.hidden() then lastHunt = vh.ticks() - 600000 H.log("nobody knows you in these clothes") return end
    vh.after(0, M.hunt)
  end

  -- ---------------------------------------------------------------- the poster
  function M.poster()                             -- items of a page
    if not s then return {{kind = "text", text = "Nobody is looking for you at the moment."}} end
    local items = {
      {kind = "head", text = "WANTED"}, {kind = "card", text = string.format("$%d", M.sum()), fields = {{"Wears", s.looks}, {"Car", s.car or "on foot"}, {"Last seen", s.area}, {"Days", string.format("%d of %d", M.days(), DAYS)}}},
      {kind = "text", text = M.hidden() and "In these clothes and without that car nobody knows you." or "You look just like on the poster. Other clothes and another car would help."},
      {kind = "button", text = "Collect it now", right = "$" .. M.sum(), act = "collect", confirm = "Take the money and have the poster taken down?"},
    }
    return items
  end
  function M.stats() return stats end
  function M.forget() stats = {met = 0, away = 0, beaten = 0}; vh.store.set("hunters", stats) end
  return M
end
