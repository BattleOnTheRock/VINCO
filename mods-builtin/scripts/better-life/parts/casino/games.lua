-- The rules of the machines, of poker and of the small games, and nothing else: no money, no screen, no game. tests/casino_test.lua counts
-- every stop of every machine and plays the rest. Nothing is weighed: each stop, card, side and field comes from RANDOM(n), 1 to n.
return function(random)
  local R = {}

  -- ---------------------------------------------------------------- slot machines
  -- Each has three reels with 20 stops; every stop is as likely as any other. The window shows three rows. LINES: the rows that count on
  -- reel 1, 2 and 3 (1 top, 2 middle, 3 bottom). PAYS: times the stake of one line, for three of a kind; "two": two cherries from the left.
  local function strip(text) local out = {}; for w in text:gmatch("%a+") do out[#out + 1] = w end return out end
  R.MACHINES = {
    {id = "neon", name = "Neon 777", sub = "One line, big sevens", sign = "seven", lines = {{2, 2, 2}},
      reels = {strip "cherry bar bell star cherry seven bell star bar cherry star bell cherry bar star seven bell star cherry bar",
               strip "bar cherry star bell seven cherry bar star bell cherry star bar bell star cherry bar bell star seven cherry",
               strip "bell star bar cherry star seven bell bar star cherry bell star bar cherry bell star cherry bar star bell"},
      pays = {seven = 300, bar = 34, bell = 16, star = 8, cherry = 10}, two = {cherry = 2}},
    {id = "vice", name = "Vice Nights", sub = "Five lines, small wins often", sign = "palm", lines = {{2, 2, 2}, {1, 1, 1}, {3, 3, 3}, {1, 2, 3}, {3, 2, 1}},
      reels = {strip "palm sun coin cherry star sun cherry coin star cherry sun star coin cherry palm star sun cherry star coin",
               strip "sun palm star cherry coin star sun cherry star coin cherry star palm sun cherry coin star cherry sun coin",
               strip "coin cherry palm star sun cherry star coin sun star cherry coin star cherry sun palm cherry star coin sun"},
      pays = {palm = 150, sun = 28, coin = 26, cherry = 8, star = 12}, two = {cherry = 1}},
    {id = "rush", name = "Diamond Rush", sub = "A diamond stands for any sign and doubles", sign = "gem", lines = {{2, 2, 2}, {1, 1, 1}, {3, 3, 3}}, wild = "gem",
      reels = {strip "gem bell crown star bar bell star crown bar star bell bar star crown bell star bar bell star bar",
               strip "bell star gem bar crown star bell bar star bell crown star bar bell star bar crown bell star bar",
               strip "star bar bell star gem crown bar star bell bar star crown bell star bar bell star crown bar bell"},
      pays = {gem = 250, crown = 18, bar = 6, bell = 5, star = 3}, two = {}},
  }
  function R.shown(m, stops, reel, row)          -- the sign in this row of the window: the reels run down, so the one above is the next of the strip
    local s = m.reels[reel]
    return s[(stops[reel] - 1 + 2 - row) % #s + 1]
  end
  function R.line(m, a, b, c)                     -- times the stake of a line, and whether only the first two count
    local wild, first, twice = m.wild, nil, 1
    for _, sign in ipairs({a, b, c}) do
      if sign == wild then twice = twice * 2
      elseif first == nil then first = sign
      elseif first ~= sign then return a == b and m.two[a] or 0, true end
    end
    if not first then return m.pays[wild], false end
    return (m.pays[first] or 0) * twice, false
  end
  function R.payLines(m, stops)                   -- times the stake of a line, all lines together, and the lines that won
    local sum, won = 0, {}
    for i, rows in ipairs(m.lines) do
      local pays, two = R.line(m, R.shown(m, stops, 1, rows[1]), R.shown(m, stops, 2, rows[2]), R.shown(m, stops, 3, rows[3]))
      if pays > 0 then sum = sum + pays; won[#won + 1] = {line = i, pays = pays, two = two} end
    end
    return sum, won
  end
  function R.pull(m, stake)                       -- {stops, back, won}
    local stops = {random(20), random(20), random(20)}
    local times, won = R.payLines(m, stops)
    return {stops = stops, back = stake * times // #m.lines, won = won}
  end
  function R.keeps(m)                             -- what the machine gives back of a stake of 1, over all 8,000 ways it can stop
    local sum = 0
    for a = 1, 20 do for b = 1, 20 do for c = 1, 20 do sum = sum + R.payLines(m, {a, b, c}) end end end
    return sum / 8000 / #m.lines
  end

  -- ---------------------------------------------------------------- a pack of 52: a card is 1 to 52. Rank 1 to 13 (ace is 1), suit 1 to 4
  function R.rank(card) return (card - 1) % 13 + 1 end
  function R.suit(card) return (card - 1) // 13 + 1 end
  function R.pack()
    local p = {}
    for i = 1, 52 do p[i] = i end
    for i = 52, 2, -1 do local j = random(i); p[i], p[j] = p[j], p[i] end
    return p
  end
  R.HANDS = {"High card", "One pair", "Two pairs", "Three of a kind", "Straight", "Flush", "Full house", "Four of a kind", "Straight flush", "Royal flush"}
  -- The best five of up to seven cards, as one number: the higher one wins. And the kind of hand, 1 to 10.
  function R.value(cards)
    local count, suits, byRank = {}, {0, 0, 0, 0}, {}
    for r = 2, 14 do count[r] = 0 end
    for _, c in ipairs(cards) do
      local r, s = R.rank(c), R.suit(c)
      if r == 1 then r = 14 end
      count[r], suits[s] = count[r] + 1, suits[s] + 1
      byRank[#byRank + 1] = {r = r, s = s}
    end
    local function straight(has)                  -- its highest card, or nil. The ace also stands under the two
      local run = 0
      for r = 14, 1, -1 do
        run = has(r == 1 and 14 or r) and run + 1 or 0
        if run == 5 then return r + 4 end
      end
    end
    local function number(kind, list) local n = kind; for i = 1, 5 do n = n * 15 + (list[i] or 0) end return n, kind end
    for s = 1, 4 do if suits[s] >= 5 then
      local own, high = {}, {}
      for _, c in ipairs(byRank) do if c.s == s then own[c.r] = true end end
      local top = straight(function(r) return own[r] end)
      if top then return number(top == 14 and 10 or 9, {top}) end
      for r = 14, 2, -1 do if own[r] and #high < 5 then high[#high + 1] = r end end
      suits.flush = high
    end end
    local groups = {}
    for r = 14, 2, -1 do if count[r] > 0 then groups[#groups + 1] = {n = count[r], r = r} end end
    table.sort(groups, function(a, b) if a.n ~= b.n then return a.n > b.n end return a.r > b.r end)
    local function rest(n, skipA, skipB) local out = {}; for r = 14, 2, -1 do if count[r] > 0 and r ~= skipA and r ~= skipB and #out < n then out[#out + 1] = r end end return out end
    local a, b = groups[1], groups[2]
    if a.n == 4 then return number(8, {a.r, rest(1, a.r)[1]}) end
    if a.n == 3 and b and b.n >= 2 then return number(7, {a.r, b.r}) end
    if suits.flush then return number(6, suits.flush) end
    local top = straight(function(r) return count[r] > 0 end)
    if top then return number(5, {top}) end
    if a.n == 3 then local k = rest(2, a.r); return number(4, {a.r, k[1], k[2]}) end
    if a.n == 2 and b and b.n == 2 then return number(3, {a.r, b.r, rest(1, a.r, b.r)[1]}) end
    if a.n == 2 then local k = rest(3, a.r); return number(2, {a.r, k[1], k[2], k[3]}) end
    return number(1, rest(5))
  end

  -- ---------------------------------------------------------------- hold'em against three guests, with fixed bets
  -- UNIT: the bet before and after the first three cards, twice as much on the last two. In each round one bet and one raise, so nobody can
  -- lose more than 12 units in a hand. The house takes 5 % of a pot that has seen the first three cards. The guests know their own cards
  -- and the table, nothing else.
  R.MOST_UNITS, R.RAKE = 12, 0.05
  local function sayso(t, i, what, sum) t.said[#t.said + 1] = {who = i, what = what, sum = sum, street = t.street} end
  local function pay(t, i, sum) local p = t.players[i]; p.bet, p.all, t.pot = p.bet + sum, p.all + sum, t.pot + sum end
  local function live(t) local n, last = 0, nil; for i, p in ipairs(t.players) do if not p.out then n, last = n + 1, i end end return n, last end
  local function bet(t) return t.unit * (t.street >= 3 and 2 or 1) end
  function R.toCall(t) return t.high - t.players[1].bet end
  function R.toRaise(t) return t.high + bet(t) - t.players[1].bet end
  function R.mayRaise(t) return t.raises < 2 end
  local function open(t, street)                  -- a round of betting begins; 1 before the table, 2 after three cards, 3 and 4 with one more
    t.street, t.high, t.raises = street, 0, 0
    for _, p in ipairs(t.players) do p.bet, p.acted = 0, false end
    for _ = 1, street == 1 and 0 or street == 2 and 3 or 1 do t.board[#t.board + 1] = table.remove(t.pack) end
    t.at = t.button % #t.players + 1
  end
  function R.sit(unit, names, button)
    local t = {pack = R.pack(), unit = unit, button = button, board = {}, pot = 0, players = {}, said = {}, phase = "play", back = 0}
    for i = 1, #names + 1 do t.players[i] = {name = names[i - 1], cards = {}, all = 0, bet = 0, nerve = random(100)} end
    for _ = 1, 2 do for _, p in ipairs(t.players) do p.cards[#p.cards + 1] = table.remove(t.pack) end end
    open(t, 1)
    local small, big = t.at, t.at % #t.players + 1
    pay(t, small, unit // 2); sayso(t, small, "small", unit // 2)
    pay(t, big, unit); sayso(t, big, "big", unit)
    t.high, t.raises, t.at = unit, 1, big % #t.players + 1
    return R.on(t)
  end
  local function strength(t, p)                   -- 0 to 1: how good a guest thinks the hand is
    local a, b = R.rank(p.cards[1]), R.rank(p.cards[2])
    a, b = a == 1 and 14 or a, b == 1 and 14 or b
    if #t.board == 0 then
      local s = (a + b - 4) / 48 + (a == b and 0.30 + a / 60 or 0) + (R.suit(p.cards[1]) == R.suit(p.cards[2]) and 0.06 or 0) + (math.abs(a - b) == 1 and 0.05 or 0) + (math.max(a, b) == 14 and 0.08 or 0)
      return math.min(1, s)
    end
    local all = {p.cards[1], p.cards[2]}
    for _, c in ipairs(t.board) do all[#all + 1] = c end
    local mine, kind = R.value(all)
    local _, table_ = R.value(t.board)
    local s = ({0.16, 0.45, 0.66, 0.78, 0.86, 0.90, 0.95, 0.99, 1, 1})[kind]
    if kind == table_ then s = s * 0.55 end       -- everybody has that
    if kind == 1 or kind == 2 then
      local top = 0
      for _, c in ipairs(t.board) do local r = R.rank(c); top = math.max(top, r == 1 and 14 or r) end
      if kind == 2 and (a == top or b == top or a == b and a > top) then s = s + 0.12 end
      if kind == 1 then s = s + math.max(a, b) / 140 end
      if #t.board < 5 then
        local n = {0, 0, 0, 0}
        for _, c in ipairs(all) do n[R.suit(c)] = n[R.suit(c)] + 1 end
        if math.max(n[1], n[2], n[3], n[4]) == 4 then s = s + 0.16 end
      end
    end
    return math.min(1, s), mine
  end
  local function act(t, i, what)
    local p, call = t.players[i], t.high - t.players[i].bet
    p.acted = true
    if what == "fold" then p.out = true; sayso(t, i, "fold")
    elseif what == "raise" and t.raises < 2 then
      local sum = call + bet(t)
      local first = t.high == 0
      pay(t, i, sum); t.high, t.raises = p.bet, t.raises + 1
      for k, o in ipairs(t.players) do if k ~= i then o.acted = false end end
      sayso(t, i, first and "bet" or "raise", sum)
    elseif call > 0 then pay(t, i, call); sayso(t, i, "call", call)
    else sayso(t, i, "check") end
    t.at = i % #t.players + 1
  end
  local function settle(t)
    t.phase = "over"
    local n, last = live(t)
    local rake = #t.board >= 3 and math.floor(t.pot * R.RAKE) or 0
    local pot, best = t.pot - rake, -1
    t.rake, t.winners = rake, {}
    if n == 1 then t.winners = {last}
    else
      for i, p in ipairs(t.players) do if not p.out then
        local all = {p.cards[1], p.cards[2]}
        for _, c in ipairs(t.board) do all[#all + 1] = c end
        p.value, p.kind = R.value(all)
        if p.value > best then best, t.winners = p.value, {i} elseif p.value == best then t.winners[#t.winners + 1] = i end
      end end
      t.open = true
    end
    for _, i in ipairs(t.winners) do t.players[i].won = pot // #t.winners; if i == 1 then t.back = pot // #t.winners end end
  end
  function R.on(t)                                -- the guests play until it is your turn, or the hand is over
    for _ = 1, 200 do
      if live(t) == 1 then settle(t) return t end
      local p = t.players[t.at]
      local wants = false
      for _, o in ipairs(t.players) do if not o.out and (not o.acted or o.bet < t.high) then wants = true end end
      if not wants then
        if t.street == 4 then settle(t) return t end
        open(t, t.street + 1)
      elseif p.out or p.acted and p.bet == t.high then t.at = t.at % #t.players + 1
      elseif t.at == 1 then return t
      else
        local s, call = strength(t, p), t.high - p.bet
        s = s + (random(100) - 50) / 420 + (p.nerve - 50) / 700
        local price = call / (t.pot + call)
        if s > 0.74 and t.raises < 2 or t.high == 0 and s > 0.56 or t.high == 0 and random(100) <= 7 then act(t, t.at, "raise")
        elseif call == 0 or s > 0.24 + price * 0.75 then act(t, t.at, "call")
        else act(t, t.at, "fold") end
      end
    end
    settle(t)
    return t
  end
  function R.play(t, what)                        -- yours: fold, call (or check), raise
    if t.phase ~= "play" or t.at ~= 1 or what == "raise" and t.raises >= 2 then return false end
    act(t, 1, what)
    if what == "fold" then t.quit = true end
    R.on(t)
    return true
  end

  -- ---------------------------------------------------------------- video poker: five cards, keep what you like, once new ones
  R.VIDEO = {[10] = 800, [9] = 50, [8] = 25, [7] = 8, [6] = 5, [5] = 4, [4] = 3, [3] = 2, [2] = 1}      -- what comes back, times the stake; a pair only from jacks up
  function R.video()
    local pack = R.pack()
    local t = {cards = {}, rest = {}}
    for i = 1, 5 do t.cards[i], t.rest[i] = pack[i], pack[i + 5] end
    return t
  end
  function R.videoPays(cards)                     -- times the stake, and the kind of hand
    local _, kind = R.value(cards)
    if kind == 2 then
      local seen = {}
      for _, c in ipairs(cards) do local r = R.rank(c); if seen[r] then return (r == 1 or r >= 11) and 1 or 0, 2 end seen[r] = true end
    end
    return R.VIDEO[kind] or 0, kind
  end
  function R.videoDraw(t, held)
    for i = 1, 5 do if not held[i] then t.cards[i] = t.rest[i] end end
    t.times, t.kind = R.videoPays(t.cards)
    return t.times
  end

  -- ---------------------------------------------------------------- the small games: what comes back of a stake
  function R.dice(stake)                          -- two dice each. More: twice the stake; the same: half of it
    local d = {random(6), random(6), random(6), random(6)}
    local you, house = d[1] + d[2], d[3] + d[4]
    return {dice = d, you = you, house = house, back = you > house and stake * 2 or you == house and stake // 2 or 0}
  end
  function R.coin(stake, side)                    -- 1 heads, 2 tails: 95 cents for a dollar
    local got = random(2)
    return {side = got, back = got == side and stake * 195 // 100 or 0}
  end
  function R.ladder(card, higher)                 -- what the next step pays, times 1,000, or nil when it cannot be won. The same card loses
    local ways = higher and 13 - card or card - 1
    return ways > 0 and 13 * 960 // ways or nil
  end
  function R.step(card, higher) local got = random(13); return got, higher and got > card or not higher and got < card end
  -- A scratch card: nine fields; three of a sign win. TICKETS: of 1,000 cards, how many bring how many times the price
  R.TICKETS = {{50, 2, "gem"}, {10, 10, "crown"}, {5, 30, "seven"}, {3, 90, "coin"}, {2, 110, "cherry"}, {1, 130, "star"}}
  local SIGNS = {"gem", "crown", "seven", "coin", "cherry", "star"}
  function R.ticket()
    local n, prize = random(1000), nil
    for _, t in ipairs(R.TICKETS) do if n <= t[2] then prize = t break end n = n - t[2] end
    local fields, used = {}, {}
    if prize then for _ = 1, 3 do fields[#fields + 1] = prize[3] end used[prize[3]] = 3 end
    while #fields < 9 do local s = SIGNS[random(6)]; if (used[s] or 0) < 2 then used[s] = (used[s] or 0) + 1; fields[#fields + 1] = s end end
    for i = 9, 2, -1 do local j = random(i); fields[i], fields[j] = fields[j], fields[i] end
    return {fields = fields, times = prize and prize[1] or 0, sign = prize and prize[3] or nil}
  end
  R.FORTUNE = {0, 1, 0, 2, 0, 1, 0, 7, 0, 1, 2, 0, 1, 0, 1, 0, 2, 0, 1, 0}      -- the fields of the wheel, times the stake
  function R.fortune() return random(#R.FORTUNE) end
  return R
end
