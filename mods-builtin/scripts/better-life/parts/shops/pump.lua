-- The pump, the charging point and the car wash. Car care counts the fuel and the dirt; here is what you see and pay.
--   car_ask -> car_state     the car at the pump: fuel, dirt, whether it stands still. "pump_here" keeps Car care's own prompt away
--   filling                  goes on by itself twice a second until it is full, the money is at its end, you stop it or drive off
--   paying                   at the pump, inside, or (when you walk away) later. my.debt = {sum, what, place, at, warned, ran}
--   driving off              a warning first; then the station remembers it, and it is a deed with a camera and a report. Come back and pay
--                            what is open, and it is settled with them
return function(vh, H)
  local U = {}
  local my, S, cfg, T, P, G = H.my, H.S, H.cfg, H.till, H.people, H.goods
  local TANK, TANK_PRICE, BATTERY, KWH = 60, 90, 75, 0.45      -- litres; dollars for a full tank as in Car care; kilowatt hours and their price
  local GRADES = {{id = "regular", name = "Regular fuel", factor = 1.0, more = 1.0}, {id = "plus", name = "Plus", factor = 1.12, more = 1.02, sub = "Lasts a little longer"},
    {id = "premium", name = "Premium fuel", factor = 1.28, more = 1.05, sub = "Lasts five per cent longer"}}
  local FULL_IN, CHARGE_IN = 30, 90                -- seconds from empty to full
  local WASHES = {{id = "quick", name = "Quick rinse", price = 12, to = 0.2, secs = 5, sub = "The worst is gone"}, {id = "foam", name = "Foam and brushes", price = 25, to = 0, secs = 8, sub = "Clean"},
    {id = "wax", name = "Foam, underbody and wax", price = 45, to = 0, wax = 60, secs = 12, sub = "Clean, and dirt sticks half as fast for 60 km",
     miles = "Clean, and dirt sticks half as fast for 37 miles"}}
  local CAN, SHARE = 60, 0.5
  my.plug = type(my.plug) == "table" and my.plug or {}      -- key of a car -> it is electric
  local car, carAt = {}, -1e9
  local fill, washing                              -- {place, key, grade, charge, share, sum, at}; {till, secs, w}
  U.state = function() return fill, washing end

  local askedAt, firstAsk = -1e9, 0                -- the answer comes a moment later: until then nobody says that Car care is missing
  local function known() return H.fresh(carAt, 3000) end
  local function ask()
    if not H.fresh(askedAt, 3000) then firstAsk = vh.ticks() end
    askedAt = vh.ticks()
    vh.emit("car_ask", {from = H.ID})
  end
  vh.on("car_state", function(_, v)
    if type(v) ~= "table" then return end
    local new = not known()
    car, carAt = v, vh.ticks()
    if new and H.visit and H.visit.k.car then H.refresh() end
  end)
  function U.car() ask() return known() and car or nil end
  local function missing() return H.fresh(firstAsk, 1000) and "One moment" or "Needs the Car care part" end
  local function factor(place) return G.area(place) * ({0.75, 1, 1.35})[cfg.price] end
  function U.perShare(place, grade, charge)        -- dollars for a whole tank or battery
    return (charge and BATTERY * KWH or TANK_PRICE * grade.factor) * factor(place)
  end
  function U.amount(share, charge)                 -- in what the player reads
    if charge then return string.format("%.1f kWh", share * BATTERY) end
    local gallons = vh.has("units") and vh.units() == "imperial"
    return string.format(gallons and "%.1f gal" or "%.1f l", share * TANK * (gallons and 0.2642 or 1))
  end
  local function unitPrice(place, grade, charge)
    if charge then return string.format("$%.2f a kWh", U.perShare(place, grade, true) / BATTERY) end
    local gallons = vh.has("units") and vh.units() == "imperial"
    return string.format(gallons and "$%.2f a gallon" or "$%.2f a litre", U.perShare(place, grade) / TANK / (gallons and 0.2642 or 1))
  end

  -- ---------------------------------------------------------------- filling
  function U.fillWhy(charge)
    local c = U.car()
    if not c then return missing() end
    if not c.key then return "Drive a car to it first" end
    if not c.fuels then return "Car care does not count fuel: switch it on there" end
    if fill then return "It is running already" end
    if my.debt then return "Pay for the last one first" end
    if (c.far or 0) > 15 then return "Your car is too far away" end
    if not c.still then return "Stop the car first" end
    if (my.plug[c.key] == true) ~= (charge == true) then return charge and "This car has no plug" or "This car has no tank, it needs a charging point" end
    if c.fuel >= 0.98 then return charge and "The battery is full" or "The tank is full" end
    if math.max(T.funds("cash"), T.funds("card")) < 5 then return "You have no money for it" end
  end
  function U.start(v, grade, charge)
    local why = U.fillWhy(charge)
    if why then return H.tell(why, "bad") end
    fill = {place = v.place, key = car.key, grade = grade, charge = charge, share = 0, sum = 0, at = vh.ticks(), most = math.max(T.funds("cash"), T.funds("card"))}
    H.tell(charge and "Plugged in. It goes on while you have a coffee" or "It is running. Stop when you like")
  end
  function U.stop(why)
    local f = fill
    if not f then return end
    fill = nil
    vh.emit("car_fill", {key = f.key, share = 0.0001, from = H.ID, last = true})
    local sum = math.floor(f.sum + 0.5)
    H.log("%s: %s, %d dollars, %s", f.charge and "charged" or "filled", U.amount(f.share, f.charge), sum, why)
    if sum >= 1 then
      local p = f.place
      my.debt = {sum = sum, what = U.amount(f.share, f.charge) .. (f.charge and "" or " " .. f.grade.name), charge = f.charge, place = {kind = p.kind, name = p.name, x = p.x, y = p.y, z = p.z, key = p.key}, at = vh.ticks(), who = T.who()}
      H.save()
      H.tell(why .. ". " .. H.money(sum) .. " to pay")
    else H.tell(why) end
  end
  local function filling(now)
    local f = fill
    if not f then return end
    local dt = math.min(2, (now - f.at) / 1000)
    f.at = now
    ask()
    if not known() or car.key ~= f.key then return U.stop("The car is gone") end
    if not car.still then return U.stop("You drove off") end
    local full, per = f.charge and CHARGE_IN or FULL_IN, U.perShare(f.place, f.grade, f.charge)
    local add = math.min(dt / full, (1 - car.fuel) / f.grade.more)
    local dear = f.sum + add * per > f.most
    if dear then add = math.max(0, (f.most - f.sum) / per) end
    f.share, f.sum = f.share + add, f.sum + add * per
    if add > 0 then vh.emit("car_fill", {key = f.key, share = add * f.grade.more, from = H.ID}) end
    if dear then return U.stop("That is all your money is good for") end
    if car.fuel + add * f.grade.more >= 0.995 then return U.stop(f.charge and "Fully charged" or "The tank is full") end
    H.refresh()
  end

  -- ---------------------------------------------------------------- what is open
  local function late() return math.max(0, math.floor(tonumber(cfg.trouble) or 25)) end      -- for the trouble, after you drove off: a setting, $25 as before
  function U.debtSum() local d = my.debt return d and d.sum + (d.ran and late() or 0) or 0 end
  function U.pay(v)
    local d = my.debt
    if not d or v.paying then return end
    local sum = U.debtSum()
    v.paying = true
    local why = T.pay{sum = sum, what = d.charge and "Charging the car" or "Fuel", kind = "car", how = v.how, done = function(ok, no)
      v.paying = nil
      if not ok then return P.broke(v, no) end
      if my.debt == d then my.debt = nil end
      local lines = {{text = d.what, right = H.money(d.sum)}}
      if d.ran then
        if sum > d.sum then lines[2] = {text = "For the trouble", right = H.money(sum - d.sum)} end      -- what was booked, not what the setting says by now
        local m = P.of(d.place)
        m.angry, m.till = math.min(m.angry, 1), S.day() + 3
        S.deed("honest", {points = 2, seen = "witness"})
      end
      H.save()
      v.receipt = {title = d.place.name, lines = lines, total = H.money(sum)}
      vh.note{kind = "receipt", title = d.place.name, text = d.what, amount = "- " .. H.money(sum)}
      H.tell(d.ran and "You came back. That counts for something" or "Paid. Have a good trip")
    end}
    if why then v.paying = nil; return P.broke(v, why) end
    if v.paying then H.tell("The card is being checked ...") end
  end
  local farWas                                    -- how far from that pump you were at the last look
  local function runaway()
    local d = my.debt
    local p = S.me() and S.pos(S.me())
    if not d or d.ran or fill or not p then farWas = nil return end
    if d.who and d.who ~= T.who() then farWas = nil return end      -- the other one of the two: it waits for whoever filled up
    if H.inMission() then                         -- missions are free: nobody makes a thief of you there
      H.log("a mission began: %d dollars at the pump are forgotten", d.sum)
      my.debt = nil
      return H.save()
    end
    local far = S.far(p, d.place)
    -- Nobody drives 150 m in half a second, and nobody gets 200 m away without the warning at 70: the menu, a taxi or the other one of the
    -- two took you there. You did not drive off, so the station charges the card and nobody is made a thief.
    if not d.card and (farWas and far - farWas > 150 or not farWas and far > 200 and not d.warned) then
      d.card = true
      H.save()
      H.log("%.0f m from the pump at once: the station charges the card", far)
    end
    farWas = far
    if far > 70 and not d.warned then
      d.warned = true
      vh.note{kind = "info", title = d.place.name, text = cfg.runaway and not d.card and "You have not paid for the fuel yet. Turn round, or it is theft" or "You have not paid yet. The station charges your card", amount = H.money(d.sum)}
    elseif far > 200 and (not cfg.runaway or d.card) then
      if T.busy() then return end                 -- the bank is at another booking: at the next look
      my.debt = nil
      H.save()
      local how = T.funds("card") >= d.sum and "card" or "cash"
      local why = T.pay{sum = d.sum, what = "Fuel", kind = "car", how = how, done = function() end}
      H.log("driven off, the station takes %d dollars: %s", d.sum, why or "paid")
      if why and cfg.fuelbill ~= false and vh.better and vh.better.running("economy") then      -- neither the card nor the wallet has it: a bill, where somebody keeps them (a setting: off, the station gets nothing, as before 1.1)
        vh.emit("bill", {from = d.place.name, what = "fuel that was not paid at the pump", amount = d.sum, kind = "car"})
        vh.note{kind = "info", title = d.place.name, text = "Your card was declined. The station sends you a bill", amount = H.money(d.sum)}
      end
    elseif far > 200 and d.warned then
      d.ran = true
      H.save()
      P.wrong(d.place, 2, "driving off without paying")
      S.deed("theft", {points = -3, seen = "camera", at = {x = d.place.x, y = d.place.y, z = d.place.z or p.z}})
      vh.emit("offence", {id = H.ID .. ":" .. S.minute(), from = H.ID, what = "driving off without paying for fuel", grade = 1, seen = "camera", evidence = 55, who = d.place.name, fine = 150 + d.sum, area = S.area(), day = S.day()})
      S.news("A driver left " .. d.place.name .. " without paying. The camera has the number plate.", {kind = "crime"})
      vh.note{kind = "error", title = d.place.name, text = "You drove off without paying. They have you on camera. You can go back and settle it"}
    end
  end
  function U.useCan()
    if (my.cans or 0) < 1 then return H.say("you have no can. Fuel stations sell them") end
    local c = U.car()
    if not c or not c.key then return H.say(c and "sit in the car first" or "needs the Car care part") end
    if not c.fuels then return H.say("Car care does not count fuel: switch it on there") end
    if my.plug[c.key] then return H.say("this car has no tank") end
    if (c.far or 0) > 6 or not c.still then return H.say("stand at your car first, and let it stand still") end
    if c.fuel >= 0.9 then return H.say("the tank is nearly full") end
    my.cans = my.cans - 1
    H.save()
    vh.emit("car_fill", {key = c.key, share = SHARE, from = H.ID, last = true})
    H.say("half a tank from the can. " .. my.cans .. " left")
  end
  local function buyCan(v)
    if v.paying then return end
    v.paying = true
    local why = T.pay{sum = G.price(CAN, "pump", v.place), what = "a can of fuel", kind = "car", how = v.how, done = function(ok, no)
      v.paying = nil
      if not ok then return P.broke(v, no) end
      my.cans = (my.cans or 0) + 1
      H.save()
      H.receipts.bought("can", G.price(CAN, "pump", v.place), "A can of fuel", {})
      H.tell("A full can. It is on the part's page: Fill the car from a can")
    end}
    if why then v.paying = nil; P.broke(v, why) end
  end

  -- ---------------------------------------------------------------- the pages
  local pump, charge, wash = H.BY.pump, H.BY.charge, H.BY.wash
  pump.staff, charge.staff, wash.staff = false, false, false      -- machines; the shop inside is the page "shop"
  local function mine(place) return my.debt and my.debt.place.key == place.key and my.debt or nil end
  local function open(p, v)                        -- a debt of this station, or one of another
    local d = mine(v.place)
    if d then
      p[#p + 1] = {kind = "head", text = d.what, sub = d.ran and "You drove off with it. It is not too late" or "To pay", right = H.money(U.debtSum())}
      p[#p + 1] = {kind = "button", text = "Pay now", right = H.money(U.debtSum()), why = T.why(U.debtSum(), v.how), on = function() U.pay(v) end}
      p[#p + 1] = T.ways(v)
    elseif my.debt then p[#p + 1] = {kind = "text", tone = "warn", text = "You still owe " .. H.money(U.debtSum()) .. " at " .. my.debt.place.name .. "."} end
    return d
  end
  local function plug(p, c, now)
    if not c or not c.key then return end
    p[#p + 1] = {kind = "button", text = now and "This car is not electric" or "This car is electric", sub = "The game does not tell. It is remembered for this model", on = function() my.plug[c.key] = not now or nil; H.save(); H.refresh() end}
  end
  local function running(p, charged)
    p[#p + 1] = {kind = "head", text = U.amount(fill.share, fill.charge), sub = fill.charge and "Charging" or fill.grade.name, right = string.format("$%.2f", fill.sum)}
    p[#p + 1] = {kind = "bar", text = charged and "Battery" or "Tank", value = H.clamp(car.fuel or 0, 0, 1)}
    p[#p + 1] = {kind = "button", text = "Stop", on = function() U.stop("Stopped") end}
  end
  local function level(p, c, name)
    if c and c.key and c.fuels then p[#p + 1] = {kind = "bar", text = name, value = H.clamp(c.fuel, 0, 1), tone = c.fuel < 0.15 and "warn" or nil} end
  end
  function pump.view(v, path)
    if path ~= "" then                             -- the shop of the station
      local p = G.view(v, path == "shop" and "" or path)
      if path == "shop" then p.title = "Inside, " .. v.place.name end
      return p
    end
    local c, p = U.car(), {title = v.place.name}
    if fill then running(p) return p end
    if not open(p, v) then
      level(p, c, "Tank")
      for _, g in ipairs(GRADES) do
        p[#p + 1] = {kind = "button", text = g.name, sub = unitPrice(v.place, g) .. (g.sub and ". " .. g.sub or ""), why = U.fillWhy(),
          right = c and c.key and "full: " .. H.money(math.max(0, 1 - c.fuel) / g.more * U.perShare(v.place, g)) or nil, on = function() U.start(v, g) end}
      end
      plug(p, c, c and my.plug[c.key] == true)
    end
    p[#p + 1] = {kind = "section", text = "Inside"}
    p[#p + 1] = {text = "Snacks and drinks", open = "shop"}
    local can = G.price(CAN, "pump", v.place)
    p[#p + 1] = {kind = "button", text = "A can of fuel", sub = "Half a tank for later. You have " .. (my.cans or 0), right = H.money(can), why = (my.cans or 0) >= 2 and "Two are enough in one boot" or T.why(can, v.how), on = function() buyCan(v) end}
    if not mine(v.place) then p[#p + 1] = T.ways(v) end
    return p
  end
  function charge.view(v)
    local c, p = U.car(), {title = v.place.name}
    if fill then running(p, true) return p end
    if not open(p, v) then
      level(p, c, "Battery")
      p[#p + 1] = {kind = "button", text = "Plug in", sub = unitPrice(v.place, GRADES[1], true), why = U.fillWhy(true), on = function() U.start(v, GRADES[1], true) end}
      p[#p + 1] = {kind = "text", tone = "quiet", text = "It goes on when you leave this page and stretch your legs. Pay when you come back."}
      plug(p, c, c and my.plug[c.key] == true)
    end
    return p
  end
  local function offer(s, inCar)
    local d = mine(s)
    if d and not fill then return d.ran and "Settle the fuel" or "Pay for the fuel", H.money(U.debtSum()) end
    if fill and fill.place.key == s.key then return "Look at the pump" end
    local k = H.BY[s.kind]
    if not inCar or cfg.hours and s.open == false then return end
    return k.ask
  end
  pump.offer, charge.offer = offer, offer
  local function dry(what) local x = washing washing = nil if x then T.back(x.sum, what) end end      -- paid, and not washed yet
  local function drop() fill = nil dry("The car wash stopped") end
  -- A death, an arrest, a load: you are somewhere else and did not drive off. What you had run away from stays open; what was merely not paid
  -- yet goes on the card (runaway), and nobody is made a thief for it.
  pump.loaded, pump.stopped = function() drop() local d = my.debt if d and not d.ran then d.card = true H.save() end end, function() if fill then U.stop("Switched off") end end
  pump.enter = function(v) v.basket, v.stock = {}, nil end
  pump.fresh = G.fresh

  -- ---------------------------------------------------------------- the car wash
  function U.washWhy(w, v)
    local c = U.car()
    if not c then return missing() end
    if not c.key then return "Drive a car into it first" end
    if not c.dirts then return "Car care does not count dirt: switch it on there" end
    if washing then return "One car at a time" end
    if (c.far or 0) > 10 or not c.still then return "Let the car stand still in front of it" end
    if c.dirt < 0.05 and not (w.wax and (c.wax or 0) < 5) then return "The car is clean" end
    return T.why(G.price(w.price, "wash", v.place), v.how)
  end
  function U.wash(v, w)
    local why = U.washWhy(w, v)
    if why then return H.tell(why, "bad") end
    if v.paying then return end
    v.paying = true
    local sum, key = G.price(w.price, "wash", v.place), car.key
    why = T.pay{sum = sum, what = w.name, kind = "car", how = v.how, done = function(ok, no)
      v.paying = nil
      if not ok then return H.tell(no, "bad") end
      washing = {w = w, from = vh.ticks(), key = key, sum = sum}
      H.tell("Windows up. Stay in the car")
    end}
    if why then v.paying = nil; H.tell(why, "bad") end
  end
  local function washTick(now)
    local x = washing
    if not x then return end
    ask()
    if known() and (car.key ~= x.key or not car.still) then
      washing = nil
      T.back(math.floor(x.sum / 2 + 0.5), "Half of the wash back")
      return H.tell("You drove out of it. Half of the money back", "bad")
    end
    if now - x.from >= x.w.secs * 1000 then
      washing = nil
      vh.emit("car_clean", {key = x.key, to = x.w.to, wax = x.w.wax, from = H.ID})
      return H.tell("Done. It shines again")
    end
    H.refresh()
  end
  function wash.view(v)
    local c, p = U.car(), {title = v.place.name}
    if washing then
      p[1] = {kind = "head", text = washing.w.name, sub = "Please do not drive"}
      p[2] = {kind = "bar", text = "Washing", value = H.clamp((vh.ticks() - washing.from) / (washing.w.secs * 1000), 0, 1)}
      return p
    end
    if c and c.key and c.dirts then p[1] = {kind = "bar", text = "Dirt", value = H.clamp(c.dirt, 0, 1)} end
    for _, w in ipairs(WASHES) do
      p[#p + 1] = {kind = "button", text = w.name, sub = w.miles and vh.has("units") and vh.units() == "imperial" and w.miles or w.sub, right = H.money(G.price(w.price, "wash", v.place)), why = U.washWhy(w, v), on = function() U.wash(v, w) end}
    end
    p[#p + 1] = T.ways(v)
    return p
  end
  wash.stopped = function() dry("The car wash stopped") end
  wash.loaded = nil

  local told = -1e9
  H.tick[#H.tick + 1] = function(now)
    filling(now)
    washTick(now)
    runaway()
    if now - told > 3000 then                      -- our prompt at this pump, so Car care's stays away
      told = now
      local p = S.me() and S.pos(S.me())
      local s = p and cfg.on_pump and cfg.prompts and vh.has("screen_open") and H.nearest(p, 40, function(q) return q.kind == "pump" end)
      if s or U.here then U.here = s ~= nil and s ~= false; vh.emit("pump_here", {on = U.here, from = H.ID}) end
    end
  end
  return U
end
