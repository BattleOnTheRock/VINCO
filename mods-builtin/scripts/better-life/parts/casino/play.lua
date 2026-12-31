-- The machines, poker and the small games at the table: what is staked, what comes back, what lies open when you get up. The rules are in
-- games.lua, the money is in main.lua (G.why, G.put, G.get), the pictures are in views.lua.
return function(G)
  local R, P = G.R, {}
  local FOLD = {fold = "folds", call = "calls", check = "checks", raise = "raises", bet = "bets", small = "small blind", big = "big blind"}
  P.WORDS = FOLD
  P.machine, P.stake, P.last = 1, {bj = 20, slot = 10, poker = 10, video = 10, small = 10}, {}
  P.STAKES = {slot = {5, 10, 25, 50, 100}, poker = {10, 20, 50}, video = {5, 10, 25, 50, 100}, small = {10, 20, 50, 100, 200}}
  P.NAMES = {"Rosa", "Walt", "Inez", "Duke", "Pearl", "Hank", "Mabel", "Cruz"}

  local function done(game, stake, back, words) G.record(game, stake, back, words) G.save() end
  local function begin(stake)                     -- nil when it is taken, else why not
    local no = G.why(stake)
    if no then return no end
    G.hold() G.put(stake)
  end
  -- ---------------------------------------------------------------- machines
  function P.pull()
    local m, stake = R.MACHINES[P.machine], P.stake.slot
    if #m.lines == 5 and stake % 5 ~= 0 then stake = stake - stake % 5 end
    if #m.lines == 3 then stake = math.max(3, stake - stake % 3) end      -- whole dollars on every line
    local no = begin(stake)
    if no then return false, no end
    local was = P.last.slot and P.last.slot.m == m and P.last.slot.stops or {random = 0, 3, 9, 14}
    local r = R.pull(m, stake)
    G.get(r.back)
    P.last.slot = {m = m, stops = r.stops, was = was, back = r.back, won = r.won, stake = stake}
    G.play(2500)
    done("slots", stake, r.back, r.back >= stake * 20 and "The bells ring for you" or nil)
  end
  function P.lineStake() local m, s = R.MACHINES[P.machine], P.stake.slot; return #m.lines == 3 and math.max(3, s - s % 3) or s end

  -- ---------------------------------------------------------------- hold'em
  function P.reserved() local my = G.my(); return my.poker and my.poker.t.unit * R.MOST_UNITS - my.poker.paid or 0 end
  local button = 0
  local function follow(from)                     -- the money moves after the cards: what you have put in, and the end of the hand
    local my = G.my()
    local h = my.poker
    local t, now = h.t, h.t.players[1].all
    G.put(now - h.paid)
    h.paid, h.from = now, from
    G.play(500 + (#t.said - from) * 520 + (t.phase == "over" and 900 or 0))
    if t.phase == "over" then
      my.poker = nil
      G.get(t.back)
      P.last.poker = h
      done("poker", now, t.back, t.winners[1] == 1 and t.open and "You win: " .. R.HANDS[t.players[1].kind] or nil)
    else G.save() end
  end
  function P.sit()
    local my, unit = G.my(), P.stake.poker
    if my.poker then return false, "A hand is open" end
    local no = G.why(unit * R.MOST_UNITS)
    if no then return false, no == "Not enough chips" and "You need " .. G.money(unit * R.MOST_UNITS) .. " in chips" or no end
    G.hold()
    button = button % 4 + 1
    local names, i = {}, G.day() % #P.NAMES
    for k = 1, 3 do names[k] = P.NAMES[(i + k * 3) % #P.NAMES + 1] end
    my.poker, P.last.poker = {t = R.sit(unit, names, button), paid = 0, from = 0}, nil
    follow(0)
  end
  function P.poker(what)
    local h = G.my().poker
    if not h then return false, "No hand is open" end
    local from = #h.t.said
    G.hold()
    if not R.play(h.t, what) then return false, "Not now" end
    follow(from)
  end

  -- ---------------------------------------------------------------- video poker
  function P.videoDeal()
    if G.my().video then return false, "A hand is open" end
    local stake = P.stake.video
    local no = begin(stake)
    if no then return false, no end
    local v = R.video()
    v.stake, v.held = stake, {false, false, false, false, false}
    G.my().video, P.last.video = v, nil
    G.play(900) G.save()
  end
  function P.hold(i) local v = G.my().video; if not v then return false, "Not now" end v.held[i] = not v.held[i] end
  function P.videoDraw()
    local v = G.my().video
    if not v then return false, "Not now" end
    G.hold()
    v.new = {}
    for i = 1, 5 do v.new[i] = not v.held[i] end
    local back = R.videoDraw(v, v.held) * v.stake
    G.my().video, P.last.video, v.back = nil, v, back
    G.get(back)
    G.play(1100)
    done("video", v.stake, back, back > 0 and R.HANDS[v.kind] or nil)
  end

  -- ---------------------------------------------------------------- the small games
  local function small(name, ms, fn)
    local stake = P.stake.small
    local no = begin(stake)
    if no then return false, no end
    local r = fn(stake)
    r.stake, P.last[name] = stake, r
    G.get(r.back)
    G.play(ms)
    done(name, stake, r.back)
  end
  function P.dice() return small("dice", 1700, R.dice) end
  function P.coin(side) return small("coin", 1700, function(stake) local r = R.coin(stake, side); r.wanted = side; return r end) end
  function P.fortune()
    local from = P.last.fortune and P.last.fortune.turn or 0
    return small("fortune", 4600, function(stake)
      local n = R.fortune()
      return {field = n, times = R.FORTUNE[n], back = stake * R.FORTUNE[n], from = from % 360, turn = 360 * 5 - (n - 1) * 360 / #R.FORTUNE}
    end)
  end
  function P.ladderStart()
    if G.my().ladder then return false, "Your card lies open" end
    local stake = P.stake.small
    local no = begin(stake)
    if no then return false, no end
    G.my().ladder = {card = math.random(13), sum = stake, stake = stake, steps = 0, suit = math.random(4)}
    P.last.ladder = nil
    G.play(500) G.save()
  end
  function P.ladderPays(higher) local l = G.my().ladder; local k = l and R.ladder(l.card, higher); return k and l.sum * k // 1000 end
  function P.ladderStep(higher)
    local l = G.my().ladder
    local next_ = l and P.ladderPays(higher)
    if not next_ then return false, "That cannot be" end
    G.hold()
    local got, good = R.step(l.card, higher)
    l.before, l.beforeSuit, l.card, l.suit, l.steps = l.card, l.suit, got, math.random(4), l.steps + 1
    G.play(900)
    if good then
      l.sum = next_
      if l.sum >= l.stake * 20 then return P.ladderTake() end      -- high enough: it is paid out by itself
      G.save()
    else
      G.my().ladder, P.last.ladder, l.back = nil, l, 0
      done("ladder", l.stake, 0)
    end
  end
  function P.ladderTake()
    local l = G.my().ladder
    if not l then return false, "Nothing lies there" end
    G.my().ladder, P.last.ladder, l.back, l.taken = nil, l, l.sum, true
    G.get(l.sum)
    done("ladder", l.stake, l.sum)
  end
  function P.ticketBuy()
    if G.my().ticket then return false, "Scratch this one first" end
    local stake = P.stake.small
    local no = begin(stake)
    if no then return false, no end
    local t = R.ticket()
    t.stake, t.open, t.left = stake, {false, false, false, false, false, false, false, false, false}, 9
    G.my().ticket, P.last.ticket = t, nil
    G.play(300) G.save()
  end
  function P.scratch(i)                           -- one field, or all of them
    local t = G.my().ticket
    if not t then return false, "Buy a card first" end
    G.hold()
    t.fresh = {}                                  -- a list without gaps: the card lies in the save
    for k = 1, 9 do
      t.fresh[k] = (not i or k == i) and not t.open[k]
      if t.fresh[k] then t.open[k], t.left = true, t.left - 1 end
    end
    G.play(i and 260 or 700)
    if t.left > 0 then return G.save() end
    t.back = t.stake * t.times
    G.my().ticket, P.last.ticket = nil, t
    G.get(t.back)
    done("ticket", t.stake, t.back)
  end

  -- You get up. A drawn card and a won step are yours. A hand of poker is folded, unless it was not you who ended it: then the stakes go back.
  function P.settle(mine)
    local my = G.my()
    if my.ticket then local t = my.ticket; my.ticket = nil; G.get(t.stake * t.times); G.record("ticket", t.stake, t.stake * t.times) end
    if my.ladder then local l = my.ladder; my.ladder = nil; G.get(l.sum); if l.steps > 0 then G.record("ladder", l.stake, l.sum) end end
    if my.video then local v = my.video; my.video = nil; local back = R.videoPays(v.cards) * v.stake; G.get(back); G.record("video", v.stake, back) end
    if my.poker then local h = my.poker; my.poker = nil; if mine then G.record("poker", h.paid, 0) else G.get(h.paid) end end
    G.save()
  end
  function P.open() local my = G.my(); return my.ticket or my.ladder or my.video or my.poker end
  return P
end
