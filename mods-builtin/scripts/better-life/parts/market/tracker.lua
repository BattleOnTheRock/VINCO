-- Market apps, the app Locator: where your cars stand, to the metre, for those with a tracker.
--   from the factory   the game puts a tracker into some of its cars, as a part. Whoever has one is read from the parts of the real car,
--                      so it is the game that decides which models have it. Nothing is known before the car has stood in the world once
--   fitted later       at a workshop, dear on purpose. It is written in the papers only (car.fitted): the game's own part is never put
--                      on, as its workshops turn cars with one away
--   a theft            a tracker the thieves did not find goes on sending (car.stolen.trace). Then you fetch the car yourself, or the
--                      police go straight there. One with an alarm tells you at once
-- Nothing in here runs in a frame: H.lost asks once for each theft, the rest when the app is open.
return function(vh, H)
  local R = {}
  local S, C, Y, B, money, add = H.S, H.cars, H.yard, H.book, H.money, H.add
  local APP = "Locator"
  local SHOP = 45                                -- metres to a workshop that count as being there
  local FACTORY = {}                             -- the game's parts, by number: true, or "alarm"
  for _, name in ipairs({"basic_tracker", "integrated_tracker", "advanced_tracker", "military_tracker", "aircraft_tracker"}) do FACTORY[vh.joaat(name)] = true end
  FACTORY[vh.joaat("advanced_tracker_alarm")] = "alarm"
  local KINDS = {
    plain = {name = "Tracker", sub = "Shows where the car is", share = 0.06, least = 4000, found = 0.3},
    alarm = {name = "Tracker with alarm", sub = "Tells you at once when somebody takes it, and is hidden better", share = 0.11, least = 9000, found = 0.12},
  }
  R.KINDS, R.FACTORY = KINDS, FACTORY
  local function note(text, kind) H.note(APP, text, kind) end
  local function press(why) if why then note(why, "error") end end

  function R.of(c)                               -- "alarm", "plain" or nil; and "factory", "fitted", or "unknown" when nobody has looked yet
    if KINDS[c.fitted] then return c.fitted, "fitted" end
    if type(c.parts) ~= "table" then return nil, "unknown" end
    local kind
    for _, id in ipairs(c.parts) do
      local f = FACTORY[id]
      if f == "alarm" then return "alarm", "factory" elseif f then kind = "plain" end
    end
    return kind, kind and "factory" or "none"
  end
  function R.price(c, kind) local k, r = KINDS[kind], C.get(c.model) return S.cost(math.max(k.least, C.rounded((r and r.price or c.paid or 20000) * k.share))) end
  local function shopNear()
    local p = S.pos(S.me())
    local s = H.lost.near("repair", p)
    return s ~= nil and S.far(s, p) <= SHOP, s
  end
  function R.why(c, kind)                        -- why it cannot be fitted now
    local no = H.closed()
    if no then return no end
    local had, how = R.of(c)
    if had == "alarm" or had == kind then return "It has one already" end
    if how == "unknown" then return "Nobody has looked yet whether it has one" end
    if c.lease then return "It is not yours to change" end
    if c.lot or c.held then return "It is part of a deal" end
    local inside = Y.inside()
    if not inside or inside.car ~= c then return "Sit in it" end
    local there, shop = shopNear()
    if not there then return shop and "Drive it to a workshop first" or "No workshop known. Map markers has to be on" end
    return B.why(R.price(c, kind))
  end
  function R.fit(c, kind)
    local no = R.why(c, kind)
    if no then return no end
    return B.pay(R.price(c, kind), {kind = "tracker", id = c.id, fitted = kind, text = KINDS[kind].name .. ": " .. c.name})
  end
  B.DONE.tracker = function(d, ok)
    local c = Y.byId(d.id)
    if not c or not KINDS[d.fitted] then return end
    if not ok then return note("No tracker: the bank did not book the payment", "error") end
    c.fitted = d.fitted
    Y.save()
    H.log("%s: %s fitted for %d", c.model, d.fitted, d.sum)
    vh.note{kind = "receipt", title = APP, text = KINDS[d.fitted].name .. ", " .. c.name, amount = "- " .. money(d.sum)}
  end

  -- ---------------------------------------------------------------- a theft
  function R.taken(c, dice)                      -- from L.steal: do the thieves find it?
    local kind = R.of(c)
    if not kind then return end
    c.stolen.sends = dice() >= KINDS[kind].found
    H.log("%s has a tracker (%s): %s", c.model, kind, c.stolen.sends and "it goes on sending" or "they found it")
    c.stolen.alarm = kind == "alarm" or nil
  end
  function R.sends(c) return c.stolen ~= nil and c.stolen.sends == true and c.stolen.trace ~= nil end
  local triedAt = -1e9
  function R.tick(now)                           -- once a second, not in a mission: where the stolen one is
    if now - triedAt < 5000 then return end
    for _, c in ipairs(Y.cars) do
      local t = c.stolen
      if t and t.alarm and not t.rang then
        t.rang = true
        note("The alarm of your " .. c.name .. ": somebody is driving off with it in " .. S.area(c.at) .. "." .. (t.sends and " The app Locator shows where to." or " Then the signal is gone."), "alarm")
        H.lost.missing(c)
        Y.save()
      end
      if t and t.sends and not t.trace then
        triedAt = now
        local at, h = Y.spot(S.pos(S.me()), 600, 1100)
        if not at then return end
        t.trace = {x = at.x, y = at.y, z = at.z, h = h}
        H.log("%s sends from %.0f m away", c.model, S.far(at, S.pos(S.me())))
        Y.save()
      end
    end
  end
  function R.fetch(c)                            -- you go there yourself instead of asking the police. Answers why not
    local t = c.stolen
    if not R.sends(c) then return "No signal" end
    if t.told then return "The police are on their way there" end
    if H.closed() then return H.closed() end
    local at, d = t.trace, H.dice(c.id * 613 + S.day())
    c.state = math.max(20, math.floor((c.state or 100) - 3 - d() * 12))
    c.miles = (c.miles or 0) + math.floor(2 + d() * 9)
    Y.move(c, {kind = "road", name = "where its signal comes from", x = at.x, y = at.y, z = at.z, show = true})
    c.at = {x = at.x, y = at.y, z = at.z, h = at.h}
    Y.save()
    vh.emit("guide_to", {from = APP, name = c.name, x = at.x, y = at.y, z = at.z})
    note("They have left it standing there. Get your " .. c.name .. " back.")
  end

  -- ---------------------------------------------------------------- the map
  function R.marked(c) return c.trail == true and R.of(c) ~= nil end      -- Y.map asks
  local function away(at)
    local p = S.pos(S.me())
    local street = vh.has("street") and vh.street(at) or nil
    return (street and street .. ", " or "") .. S.area(at), H.dist(S.far(at, p))
  end

  -- ---------------------------------------------------------------- the app
  local function row(p, c)
    local kind, from = R.of(c)
    local how, at = Y.lives(c)
    local sub, right = nil, nil
    if from == "unknown" then sub = "Nobody has looked yet"
    elseif not kind then sub = "No tracker"
    elseif c.stolen and c.stolen.seen then sub = R.sends(c) and "Stolen, and it sends" or "Stolen, no signal"
    elseif how == "you" then sub = "You sit in it"
    elseif c.sunk or c.wreck or not at then sub = "No signal"
    else sub, right = away(at) end
    add(p, {text = c.name, sub = sub, right = right, tone = c.stolen and c.stolen.seen and "warn" or nil, open = "t:" .. c.id})
  end
  local function start()
    local p = {title = APP}
    local with, sends, without = 0, {}, {}
    for _, c in ipairs(Y.cars) do
      if R.of(c) then with = with + 1 sends[#sends + 1] = c else without[#without + 1] = c end
    end
    add(p, {kind = "head", text = "Trackers", right = tostring(with), sub = #Y.cars == 0 and "You have no car yet" or "of " .. #Y.cars .. (#Y.cars == 1 and " car" or " cars")})
    for _, c in ipairs(sends) do row(p, c) end
    if #without > 0 then
      add(p, {kind = "section", text = "Without a signal"})
      for _, c in ipairs(without) do row(p, c) end
    end
    add(p, {kind = "text", tone = "quiet", text = "Some newer cars have a tracker from the factory. Any other gets one at a workshop."})
    return p
  end
  local function pageCar(c)
    if not c then return {title = APP, {kind = "text", text = "That car is not yours any more."}} end
    local kind, from = R.of(c)
    local how, at = Y.lives(c)
    local p = {title = c.name}
    if from == "unknown" then add(p, {kind = "text", text = "Nobody has looked yet whether it has a tracker. That shows once it has stood on the road."})
    elseif not kind then add(p, {kind = "text", text = "It has no tracker. So you have to remember where you parked it."})
    else
      add(p, {kind = "text", tone = "quiet", text = KINDS[kind].name .. (from == "factory" and ", from the factory." or ", fitted later.")})
      if c.stolen and (c.stolen.seen or R.sends(c)) then
        if R.sends(c) then
          if not c.stolen.seen then H.lost.missing(c) end
          local where, far = away(c.stolen.trace)
          add(p, {kind = "text", tone = "warn", text = "It is not where you left it. The signal comes from " .. where .. ", " .. far .. " away."})
          add(p, {kind = "button", text = "Fetch it yourself", sub = "Leads you there", why = c.stolen.told and "The police are on their way there" or H.closed(), on = function() press(R.fetch(c)) end})
          add(p, {kind = "button", text = "Send the police there", sub = "They have it tomorrow", why = c.stolen.told and "They know already" or H.closed(), on = function() press(H.lost.report(c)) end})
        else add(p, {kind = "text", tone = "warn", text = c.stolen.sends and "It is moving. Try again in a moment." or "Stolen, and the signal is gone. They must have found the tracker."}) end
      elseif how == "you" then add(p, {kind = "text", text = "You sit in it."})
      elseif c.sunk or c.wreck or not at then add(p, {kind = "text", tone = "warn", text = "No signal."})
      else
        local where, far = away(at)
        add(p, {kind = "head", text = where, right = far})
        add(p, {kind = "button", text = "Lead me there", on = function() vh.emit("guide_to", {from = APP, name = c.name, x = at.x, y = at.y, z = at.z}) end})
        add(p, {text = c.trail and "Take it off the map" or "Show it on the map", sub = "Until you say otherwise", on = function() c.trail = not c.trail or nil Y.save() end})
      end
    end
    if from ~= "unknown" and kind ~= "alarm" and not c.stolen then
      add(p, {kind = "section", text = "At a workshop"})
      for _, id in ipairs({"plain", "alarm"}) do
        if id ~= kind then
          add(p, {text = KINDS[id].name, sub = KINDS[id].sub, right = money(R.price(c, id)), why = R.why(c, id), confirm = "Have it fitted for " .. money(R.price(c, id)) .. "?", on = function() press(R.fit(c, id)) end})
        end
      end
    end
    return p
  end
  if vh.has("phone_app") then
    vh.phone_app{id = "locator", name = APP, icon = "pin", colour = 0x3A7D5C, view = function(path)
      local id = path:match("^t:(%d+)$")
      local p = id and pageCar(Y.byId(math.tointeger(tonumber(id)))) or start()
      if B.busy() then table.insert(p, 1, {kind = "text", tone = "warn", text = "The bank is booking your payment."}) end
      return p
    end}
  end
  function R.line()
    local with = 0
    for _, c in ipairs(Y.cars) do if R.of(c) then with = with + 1 end end
    return #Y.cars == 0 and "you have no car yet" or with .. " of " .. #Y.cars .. " cars have a tracker"
  end
  return R
end
