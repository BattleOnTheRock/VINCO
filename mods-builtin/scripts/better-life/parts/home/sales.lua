-- Selling a home by yourself: buyers who come to the door, what you tell them, offers with a condition, asking for more, and a list of
-- what you sold. The agency sells as it always did (estate.lua). Part of parts/home (estate.lua loads it and shares the table A).
-- VINCO (PolyForm Noncommercial 1.0.0), own work.
--   yourself   no 3 % for the agent, but fewer people hear of it, and nobody offers without having seen it: a date with you at the door.
--              Who is not there gets a lower offer or none
--   honest     say what is broken and the price is lower, but it holds. Say nothing and half of them find it: then they want it
--              repaired first, or go
--   more       once for each offer you may ask for more. Their limit was set with the offer: a little above it costs nothing, far
--              above it and they are gone
return function(vh, A)
  local H, S, X = A.H, A.S, {}
  local sale = A.sale
  local sold = vh.store.get("sold", {})           -- the last ones first: {name, area, offer, sum, bank, fee, paid, day, taken}
  local NAMES = {"Irene Falk", "Desmond Hale", "Rosa Quint", "Peter Lund", "Yara Salem", "Gus Whitcomb", "Nora Beck", "Emil Draper"}
  local function keep() A.save("sale", sale) end
  local function broken(h) return A.looks and h.id and A.looks.sum(h) or 0 end
  function X.days(ask) return math.max(1, math.floor(100 / A.CHANCE[ask] + 0.5)) end      -- until an offer, on average
  function X.start(k, ask)                        -- on the market, by yourself
    local h = A.byKey(k)
    if not h or sale[k] then return end
    sale[k] = {ask = ask, own = true}
    keep()
    A.say(A.short(h) .. " - on the market now. Whoever wants to see it writes to you")
  end
  function X.stop(k)
    sale[k] = nil
    keep()
    S.undate("buyer-" .. k)
    A.badge()
  end
  function X.offer(k, share, cond)                -- SHARE of what you ask; cond: "repair", "bank" or nil
    local s, h = sale[k], A.byKey(k)
    if not s or not h then return end
    s.visit = nil
    s.offer = A.rounded((A.value(h) + (cond == "repair" and broken(h) or 0)) * A.ASK[s.ask] / 100 * share)
    s.days, s.cond, s.tried, s.limit = 3, cond, nil, math.floor(s.offer * (1 + math.random() * 0.06))
    keep()
    A.badge()
    A.letter(A.w(h, "an offer for your home", "an offer for your property"), A.short(h) .. ": " .. A.money(s.offer) .. " are offered. The buyer waits three days for your answer.", "my:" .. k)
    A.say(A.short(h) .. " - an offer of " .. A.money(s.offer))
  end
  function X.day(k, s, h)                         -- noon; true: nothing more to do for the agency
    if s.wait then
      if S.day() < s.wait then return true end
      s.wait = nil
      if math.random(100) <= 20 then
        s.offer, s.cond = nil, nil
        A.letter("the bank said no", A.w(h, A.short(h) .. ": the buyer did not get the loan. The home is still for sale.", A.short(h) .. ": the buyer did not get the loan. It is still for sale."), "my:" .. k)
      else
        s.cond, s.days = nil, 2
        A.letter("the bank said yes", A.short(h) .. ": the buyer has the money. Confirm the sale in the app within two days.", "my:" .. k)
      end
      return true
    end
    if not s.own or s.offer then return false end
    if s.visit then
      if S.day() <= s.visit.day then return true end
      if S.engaged() == "custody" or S.engaged() == "hospital" then      -- in a cell, or in a bed: they come a day later
        s.visit.day = S.day() + 1
        S.date("buyer-" .. k, "Buyer: " .. s.visit.name, s.visit.day, s.visit.hour, h)
        return true
      end
      S.undate("buyer-" .. k)
      if math.random(100) <= 50 then X.offer(k, 0.85) else
        A.say(s.visit.name .. " stood at a closed door and has bought something else")
        s.visit = nil
      end
      return true
    end
    if math.random(100) <= A.CHANCE[s.ask] * 0.8 then
      s.visit = {day = S.day() + 1, hour = math.random(11, 18), name = NAMES[math.random(#NAMES)]}
      S.date("buyer-" .. k, "Buyer: " .. s.visit.name, s.visit.day, s.visit.hour, h)
      A.letter("somebody wants to see it", string.format("%s: %s comes tomorrow at %02d:00. Be at the door, or the offer gets smaller.", A.short(h), s.visit.name, s.visit.hour), "my:" .. k)
      A.say(string.format("%s wants to see %s, tomorrow at %02d:00", s.visit.name, A.short(h), s.visit.hour))
    end
    return true
  end
  vh.on("date_ask", function() for k, s in pairs(sale) do if type(s) == "table" and s.visit then S.date("buyer-" .. k, "Buyer: " .. s.visit.name, s.visit.day, s.visit.hour, A.byKey(k)) end end end)
  function X.show(k, how)                         -- "honest", "quiet" or "plain" (there is nothing to tell)
    local s, h = sale[k], A.byKey(k)
    if not s or not h or not s.visit then return end
    local name = s.visit.name
    S.undate("buyer-" .. k)
    if how == "quiet" and math.random(100) <= 50 then
      if math.random(100) <= 50 then
        s.visit = nil
        keep()
        A.say(name .. " has found what you did not say, and goes")
        return "I have seen the walls. Good day."
      end
      X.offer(k, 0.97, "repair")
      return "I have seen the walls. Have that repaired first, then we can talk."
    end
    X.offer(k, (how == "honest" and 0.98 or 0.95) + math.random() * 0.04, math.random(100) <= 35 and "bank" or nil)
    return how == "honest" and "Good that you say it. Then I know what I am buying." or "I like it. You will hear from me."
  end
  function X.meet(k, h)
    local s = sale[k]
    s.visit.met = true
    local name = s.visit.name
    local function talk(q)
      local options = broken(h) > 0 and {{id = "honest", text = "There is something you should know"}, {id = "quiet", text = "Everything is in order"}} or {{id = "plain", text = "Come in and look around"}}
      vh.talk{ped = q and not q.over and q.ped or nil, name = name, level = 3, seconds = 60, text = "Hello. You are the owner? May I have a look?", options = options,
        on_answer = function(id)
          local text = X.show(k, id or "plain")
          if text then vh.after(50, function() vh.talk{ped = q and not q.over and q.ped or nil, name = name, level = 3, seconds = 12, text = text, options = {{id = "bye", text = "Goodbye"}}, on_answer = function() if q then S.leave(q, "done") end end} end) end
        end}
    end
    vh.after(0, function()
      local at = h.land and A.grounds and A.grounds.footing(h) or nil
      local q = H.cfg().people ~= false and (at or not h.land) and A.P.stands(h, "buyer", {at = at, pose = "wait", text = "Talk to " .. name, name = name, stay = 240000, on_use = function(who) S.offer(who); talk(who) end,
        gone = function(why)                       -- they looked round alone (time, far, lost): an offer. Dead: none. A load or the end of the mod: they come again
          local v = why ~= "done" and sale[k] and sale[k].visit
          if not v then return end
          if why == "time" or why == "far" or why == "lost" then return X.show(k, "plain") end
          if why ~= "dead" then v.met = nil return end
          sale[k].visit = nil
          S.undate("buyer-" .. k)
          keep()
          A.say(name .. " will not buy a home any more")
        end})
      if q then A.say(name .. " is at the door: " .. A.short(h)) else talk() end
    end)
  end
  function X.tick()
    if H.busy() then return end
    for k, s in pairs(sale) do
      local v = type(s) == "table" and s.visit
      if v and not v.met and S.day() == v.day and S.hour() >= v.hour - 1 and S.hour() <= v.hour + 1 then
        local h, ped, p = A.byKey(k), A.me()
        local at = h and p and (h.land and h or H.door(h))
        if at and A.flat(p, at) < (h.land and 60 or 30) and math.abs(p.z - at.z) <= 10 and not S.car(ped) and S.free() then return X.meet(k, h) end
      end
    end
  end
  function X.postpone()                               -- a mission: they come a day later
    for k, s in pairs(sale) do
      local v = type(s) == "table" and s.visit
      if v and not v.met and (S.day() > v.day or S.day() == v.day and S.hour() >= v.hour) then v.day = S.day() + 1; keep(); S.date("buyer-" .. k, "Buyer: " .. v.name, v.day, v.hour, A.byKey(k)) end
    end
  end
  function X.again()
    for _, s in pairs(sale) do
      if type(s) == "table" and s.visit then s.visit.met = nil; s.visit.day = math.min(s.visit.day, S.day() + 1) end
      if type(s) == "table" and s.wait then s.wait = math.min(s.wait, S.day() + 2) end
    end
    keep()
  end

  X.COND = {repair = "Everything broken is repaired first", bank = "The buyer still needs a loan"}
  function X.waits(k, s, h)                       -- you accept: true when it can't be sold today
    if s.wait then A.say("the buyer waits for the bank") return true end
    if s.cond == "repair" and broken(h) > 0 then A.say("first the repairs, " .. A.money(broken(h))) return true end
    if s.cond == "bank" then
      s.wait, s.days = S.day() + 2, 5
      keep()
      A.say("agreed. The buyer's bank answers in two days")
      return true
    end
    return false
  end
  function X.more(k, percent)                     -- once for each offer -> "yes", "last" or "gone"
    local s, h = sale[k], A.byKey(k)
    if not s or not h or not s.offer or s.tried or s.wait then return end
    s.tried = true
    local want, limit = A.rounded(s.offer * (1 + percent / 100)), s.limit or s.offer
    local how = want <= limit and "yes" or want <= limit * 1.04 and "last" or "gone"
    if how == "yes" then s.offer = want elseif how == "gone" then s.offer, s.cond = nil, nil end
    keep()
    A.badge()
    A.say(A.short(h) .. (how == "yes" and " - agreed, " .. A.money(want) or how == "last" and " - no, that was the last word. The offer stands" or " - that was too much, the buyer is gone"))
    return how
  end
  function X.done(h, d)                           -- it is about to go: for the list
    table.insert(sold, 1, {name = A.short(h), area = h.area or "", offer = d.offer or d.sum, sum = d.sum, bank = d.bank or 0, fee = d.fee or 0, paid = H.paid(h), day = S.day(), taken = d.taken})
    sold[21] = nil
    A.save("sold", sold)
    S.undate("buyer-" .. H.keyOf(h))
  end
  function X.sold() return sold end
  function X.undone(h)                            -- an older save: it was not sold after all
    for i, r in ipairs(sold) do if r.name == A.short(h) then table.remove(sold, i); A.save("sold", sold); return end end
  end
  return X
end
