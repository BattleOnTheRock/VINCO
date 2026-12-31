-- Planner, the money: what a day brought and cost, and a goal of your own, both read from the account book of the menu (vh.ledger). In
-- testing. Nothing is counted here: after loading an older save the book is the one of that save, and so is what stands here.
--   earned   what each mod paid you, less what you paid it. A deposit, a loan or something given back is no income that way
--   spent    what you paid to those who brought you nothing. What you buy in the game itself is not in the book
return function(vh, S, H)                        -- H: log(...), line(text), done(text, sum)
  local M = {}
  local on = vh.has("ledger") and type((select(2, vh.ledger{max = 0}))) == "table"
  M.on = on
  local QUIET = {economy = true, home = true}    -- the bank, taxes and mortgages; the safe at home. Neither work nor shopping
  local FOR = {needs = "food", ["night-out"] = "going out", market = "the market", ["car-care"] = "the car", ["car-trade"] = "a car", rides = "getting around", injuries = "doctors", hospital = "doctors", court = "the court",
               ["traffic-law"] = "fines", ["traffic-stop"] = "fines", outdoors = "going out", pet = "the pet", friends = "friends", partner = "love", backroom = "things nobody asks about"}
  function M.money(v) return "$" .. (tostring(math.floor(math.abs(v) + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "")) end

  local function look(ask)                       -- earned, spent, what most of it was for
    ask.max = 2000
    local by, came, went, most = {}, 0, 0, nil
    for _, e in ipairs((vh.ledger(ask))) do
      if (e.pot == "cash" or e.pot == "bank") and not QUIET[e.mod] then by[e.mod] = (by[e.mod] or 0) + e.sum end
    end
    for id, sum in pairs(by) do
      if sum > 0 then came = came + sum else
        went = went - sum
        if FOR[id] and (not most or sum < by[most] or sum == by[most] and id < most) then most = id end
      end
    end
    return came, went, most and -by[most] * 2 >= went and FOR[most] or nil
  end
  function M.day(day)                            -- {came, went, what}; nil: the book has nothing of that day
    if not on then return nil end
    local came, went, what = look{since = day, to = day}
    return came + went > 0 and {came = came, went = went, what = what} or nil
  end

  -- ---------------------------------------------------------------- a goal of your own
  M.SUMS, M.TIMES = {1000, 2500, 5000, 10000, 25000, 50000, 100000}, {3, 7, 14, 30}
  local goal = vh.store.get("money", nil)        -- {sum, at = minute it was set, till = the last day}
  if type(goal) ~= "table" or not tonumber(goal.sum) or not tonumber(goal.at) or not tonumber(goal.till) or goal.sum < 1 then goal = nil end
  local function save() if goal then vh.store.set("money", goal) else vh.store.delete("money") end end
  local had, hadAt = 0, -1e9                     -- what the book said at the last look, and when: above M.set, which must be able to throw it away
  function M.goal() return goal end
  function M.why() return not on and "This needs the account book of the menu" or goal and "You have a goal already" or nil end
  function M.set(sum, days)
    if M.why() then return M.why() end
    goal = {sum = math.floor(sum), at = S.minute(), till = S.day() + math.floor(days)}
    hadAt = -1e9
    save()
    H.log("money goal: %d until day %d", goal.sum, goal.till)
  end
  function M.leave() goal = nil save() end
  function M.have()
    if not goal or not on then return 0 end
    had, hadAt = (look{since = goal.at / 1440}), vh.ticks()
    return had
  end
  function M.about() if goal and on and vh.ticks() - hadAt < 3000 then return had end return M.have() end      -- for a page that asks with every picture: the book is read at most every three seconds
  function M.title() return goal and "Earn " .. M.money(goal.sum) end
  function M.left() local d = goal and goal.till - S.day() or 0 return d < 1 and "the last day" or d == 1 and "1 day left" or d .. " days left" end
  function M.look()                              -- every two seconds: reached, or its time is over
    if not goal or not on then return end
    if M.have() >= goal.sum then
      local sum = goal.sum
      M.leave()
      H.log("money goal: %d reached", sum)
      H.done("Earn " .. M.money(sum))
    elseif S.day() > goal.till then
      H.line("Not earned yet: " .. M.money(goal.sum))      -- it costs nothing
      M.leave()
    end
  end
  return M
end
