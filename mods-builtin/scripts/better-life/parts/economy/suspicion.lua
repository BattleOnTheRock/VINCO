-- Economy, what the car insurance thinks of your reports. VINCO (PolyForm Noncommercial 1.0.0), own work. In testing.
-- 0 to 100. Each report of your own fault: 25; the same car as the one before it within ten days: 15 more; an accident slower than 25 km/h in
-- which nobody was hurt: 10 more. Five quiet days take 15 off. Over 40 the expert asks before there is money. Found out: what was paid in the last
-- ten days comes back as a bill, no car insurance for a week, and it goes into the record. One report now and then is never asked about.
return function(vh, S, E)
  local W = {ASK = 40, DAYS = 10, BARRED = 7}
  local function whole(v) return math.floor(tonumber(v) or 0) end
  function W.fresh(my, s)
    local d = type(s.doubt) == "table" and s.doubt or {}
    my.doubt = {n = math.max(0, math.min(100, whole(d.n))), day = tonumber(d.day) and whole(d.day) or nil, car = type(d.car) == "string" and d.car or nil, barred = tonumber(d.barred) and whole(d.barred) or nil, paid = {}}
    for i, p in ipairs(type(d.paid) == "table" and d.paid or {}) do if i <= 8 and type(p) == "table" then my.doubt.paid[#my.doubt.paid + 1] = {day = whole(p.day), sum = math.max(0, whole(p.sum))} end end
  end
  function W.now() return E.my().doubt.n end
  function W.would(car, slow)                     -- with one more report
    local my = E.my()
    local d = my.doubt
    local near = d.day and my.days - d.day <= W.DAYS
    return math.min(100, d.n + 25 + (near and car and d.car == car and 15 or 0) + (slow and 10 or 0))
  end
  local function pay(sum)
    local d = E.my().doubt
    table.insert(d.paid, 1, {day = E.my().days, sum = sum}) d.paid[9] = nil
  end
  function W.count(car, slow, sum, again)         -- a report was paid; again: the same accident, counted already
    local my = E.my()
    local d = my.doubt
    if not again then d.n = W.would(car, slow) end
    d.day, d.car = my.days, car or d.car
    if sum and sum > 0 then pay(sum) end
  end
  function W.day()                                -- a new day
    local my = E.my()
    local d = my.doubt
    if d.day and my.days > d.day and (my.days - d.day) % 5 == 0 then d.n = math.max(0, d.n - 15) end
    for i = #d.paid, 1, -1 do if my.days - d.paid[i].day > W.DAYS then table.remove(d.paid, i) end end
    if d.barred and my.days >= d.barred then d.barred = nil end
  end
  function W.truth() local d = E.my().doubt; d.n = d.n // 2 end
  function W.barred() local d = E.my().doubt; return d.barred and math.max(1, d.barred - E.my().days) or nil end
  function W.why()                                -- why there is no new contract
    local left = W.barred()
    return left and (left == 1 and "Not before tomorrow. They remember you" or "Not for another " .. left .. " days. They remember you") or nil
  end
  function W.caught()                             -- found out
    local my, back = E.my(), 0
    local d = my.doubt
    for _, p in ipairs(d.paid) do if my.days - p.day <= W.DAYS then back = back + p.sum end end
    d.paid, d.barred, d.n = {}, my.days + W.BARRED, 100
    my.carInsured, my.signed.carins = false, nil
    if back > 0 then E.bill("Car insurance", "what was paid for your reports", back) end
    vh.emit("offence", {id = "economy:fraud:" .. S.minute(), from = "economy", what = "a false report to the car insurance", key = "insurance_fraud", grade = 2, seen = "officer", evidence = 65, who = "you", fine = S.cost(1200), area = S.area(), day = S.day()})
    E.mail("Car insurance: your policy has ended", "Our expert compared your last reports. We do not insure you for the next seven days" .. (back > 0 and ", and we want back what we paid." or "."), "bank", "insurance")
    E.book("car insurance: found out, no policy for a week")
    E.save()
    return back
  end
  return W
end
