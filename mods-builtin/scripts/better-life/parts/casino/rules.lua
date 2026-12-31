-- The rules of the two tables, and nothing else: no money, no screen, no game. tests/casino_test.lua plays a million rounds with this file.
-- Blackjack: six packs, dealt from the shoe until a quarter is left. The dealer draws to 16 and stands on every 17. A blackjack pays 3 to 2,
--   insurance 2 to 1. You may double on any two cards and split a pair once; split aces get one card each. The dealer looks for a blackjack first.
-- Roulette: 37 numbers with one zero. One number pays 35 to 1, a dozen or a column 2 to 1, red, black, odd, even, low and high 1 to 1.
-- Nothing is ever weighed for or against the player: every card and every number comes from RANDOM(n), a whole number from 1 to n.
return function(random)
  local C = {}
  local PACKS, CUT = 6, 78
  local NAMES = {"Ace", "2", "3", "4", "5", "6", "7", "8", "9", "10", "Jack", "Queen", "King"}
  C.PACKS, C.NAMES = PACKS, NAMES

  -- ---------------------------------------------------------------- blackjack: a card is its rank, 1 to 13. Suits decide nothing
  function C.shoe()
    local s = {}
    for _ = 1, PACKS * 4 do for r = 1, 13 do s[#s + 1] = r end end
    for i = #s, 2, -1 do local j = random(i); s[i], s[j] = s[j], s[i] end
    return s
  end
  function C.total(cards)                         -- the best total, and whether an ace still counts 11
    local sum, aces = 0, 0
    for _, r in ipairs(cards) do sum = sum + math.min(r, 10); if r == 1 then aces = aces + 1 end end
    if aces > 0 and sum <= 11 then return sum + 10, true end
    return sum, false
  end
  function C.natural(cards) return #cards == 2 and C.total(cards) == 21 end
  local function draw(t) t.shoe = t.shoe and #t.shoe > 0 and t.shoe or C.shoe(); return table.remove(t.shoe) end
  -- A round is a plain table that can lie in a store: {shoe, stake, hands = {{cards, stake, done}}, at, dealer, phase, insured, back, how}
  -- OTHERS: how much each of the others at the table stakes. They get cards from the same shoe and play by the usual table, after you.
  function C.deal(shoe, stake, others)
    local t = {shoe = shoe and #shoe > CUT and shoe or C.shoe(), stake = stake, at = 1, dealer = {}, phase = "play", insured = 0, back = 0}
    t.fresh = not shoe or shoe ~= t.shoe
    t.hands = {{cards = {}, stake = stake}}
    if others and #others > 0 then t.others = {}; for i, sum in ipairs(others) do t.others[i] = {cards = {}, stake = sum} end end
    for _ = 1, 2 do
      table.insert(t.hands[1].cards, draw(t))
      for _, o in ipairs(t.others or {}) do table.insert(o.cards, draw(t)) end
      table.insert(t.dealer, draw(t))
    end
    if t.dealer[1] == 1 then t.phase = "insure" else C.look(t) end      -- the first card of the dealer lies open
    return t
  end
  local onward
  function C.look(t)                              -- the dealer looks under a ten or an ace; a blackjack ends the round
    t.phase = "play"
    if C.natural(t.dealer) or C.natural(t.hands[1].cards) and not t.others then C.settle(t)
    elseif C.natural(t.hands[1].cards) then t.hands[1].done = true; onward(t) end
  end
  function C.insure(t, sum) t.insured = sum or 0; C.look(t) end      -- sum: half the stake, or nothing
  function onward(t)
    while t.hands[t.at] and t.hands[t.at].done do t.at = t.at + 1 end
    if t.hands[t.at] then return end
    local live = false
    for _, h in ipairs(t.hands) do if C.total(h.cards) <= 21 then live = true end end
    for _, o in ipairs(t.others or {}) do
      local as = {phase = "play", at = 1, hands = {o, o}, dealer = t.dealer}      -- two hands: nobody splits here
      for _ = 1, 12 do
        if C.total(o.cards) >= 21 then break end
        local what = C.advise(as)
        if what == "stand" then break end
        table.insert(o.cards, draw(t))
        if what == "double" then o.stake = o.stake * 2 break end
      end
      if C.total(o.cards) <= 21 then live = true end
    end
    while live do
      local sum = C.total(t.dealer)
      if sum >= 17 then break end
      table.insert(t.dealer, draw(t))
    end
    C.settle(t)
  end
  function C.can(t, what)                         -- hit, stand, double, split: may they; the money is the caller's business
    local h = t.phase == "play" and t.hands[t.at]
    if not h then return false end
    if what == "hit" or what == "stand" then return true end
    if #h.cards ~= 2 then return false end
    if what == "double" then return true end
    return what == "split" and #t.hands == 1 and math.min(h.cards[1], 10) == math.min(h.cards[2], 10)
  end
  function C.act(t, what)
    if not C.can(t, what) then return false end
    local h = t.hands[t.at]
    if what == "stand" then h.done = true
    elseif what == "split" then
      local ace = h.cards[1] == 1
      t.hands[2] = {cards = {table.remove(h.cards)}, stake = h.stake, split = true}
      h.split = true
      for _, o in ipairs(t.hands) do table.insert(o.cards, draw(t)); if ace or C.total(o.cards) == 21 then o.done = true end end
    else
      if what == "double" then h.stake, h.doubled, h.done = h.stake * 2, true, true end
      table.insert(h.cards, draw(t))
      if C.total(h.cards) >= 21 then h.done = true end
    end
    onward(t)
    return true
  end
  function C.settle(t)                            -- back: what goes from the table to the player, their stakes included
    local dealer, natural = C.total(t.dealer), C.natural(t.dealer)
    t.phase, t.back = "over", natural and t.insured * 3 or 0
    for _, h in ipairs(t.hands) do
      local sum = C.total(h.cards)
      local own = not h.split and C.natural(h.cards)
      h.done = true
      if sum > 21 then h.how, h.back = "bust", 0
      elseif own and not natural then h.how, h.back = "blackjack", h.stake + h.stake * 3 // 2
      elseif natural and not own then h.how, h.back = "lost", 0
      elseif own and natural or sum == dealer then h.how, h.back = "push", h.stake
      elseif dealer > 21 or sum > dealer then h.how, h.back = "won", h.stake * 2
      else h.how, h.back = "lost", 0 end
      t.back = t.back + h.back
    end
    C.others(t)
  end
  function C.others(t)                            -- how it ended for the others, once the round is over
    local dealer, natural = C.total(t.dealer), C.natural(t.dealer)
    for _, o in ipairs(t.others or {}) do
      local sum, own = C.total(o.cards), C.natural(o.cards)
      o.how = sum > 21 and "bust" or own and not natural and "blackjack" or natural and not own and "lost" or (sum == dealer or own and natural) and "push" or (dealer > 21 or sum > dealer) and "won" or "lost"
    end
  end
  function C.staked(t) local s = t.insured; for _, h in ipairs(t.hands) do s = s + h.stake end return s end

  -- What the usual table for these rules says. Dana gives it when somebody asks, and the test plays by it.
  function C.advise(t)
    local h = t.hands[t.at]
    local sum, soft = C.total(h.cards)
    local up = math.min(t.dealer[1], 10)
    if up == 1 then up = 11 end
    local two = #h.cards == 2
    if C.can(t, "split") then
      local r = math.min(h.cards[1], 10)
      if r == 1 or r == 8 then return "split" end
      if (r == 2 or r == 3 or r == 7) and up <= 7 or r == 6 and up <= 6 or r == 4 and (up == 5 or up == 6) or r == 9 and up <= 9 and up ~= 7 then return "split" end
    end
    if soft then
      if two and (sum == 18 and up >= 3 and up <= 6 or sum == 17 and up >= 3 and up <= 6 or (sum == 15 or sum == 16) and up >= 4 and up <= 6 or (sum == 13 or sum == 14) and up >= 5 and up <= 6) then return "double" end
      if sum >= 19 or sum == 18 and up <= 8 then return "stand" end
      return "hit"
    end
    if two and (sum == 11 and up <= 10 or sum == 10 and up <= 9 or sum == 9 and up >= 3 and up <= 6) then return "double" end
    if sum >= 17 or sum >= 13 and up <= 6 or sum == 12 and up >= 4 and up <= 6 then return "stand" end
    return "hit"
  end

  -- ---------------------------------------------------------------- roulette
  local RED = {}
  for _, k in ipairs({1, 3, 5, 7, 9, 12, 14, 16, 18, 19, 21, 23, 25, 27, 30, 32, 34, 36}) do RED[k] = true end
  C.BETS = {                                      -- id, name, what it pays to one, does it win with this number
    {id = "red", name = "Red", pays = 1, wins = function(k) return RED[k] == true end},
    {id = "black", name = "Black", pays = 1, wins = function(k) return k > 0 and not RED[k] end},
    {id = "odd", name = "Odd", pays = 1, wins = function(k) return k % 2 == 1 end},
    {id = "even", name = "Even", pays = 1, wins = function(k) return k > 0 and k % 2 == 0 end},
    {id = "low", name = "1 to 18", pays = 1, wins = function(k) return k >= 1 and k <= 18 end},
    {id = "high", name = "19 to 36", pays = 1, wins = function(k) return k >= 19 end},
    {id = "dozen1", name = "First dozen", pays = 2, wins = function(k) return k >= 1 and k <= 12 end},
    {id = "dozen2", name = "Second dozen", pays = 2, wins = function(k) return k >= 13 and k <= 24 end},
    {id = "dozen3", name = "Third dozen", pays = 2, wins = function(k) return k >= 25 end},
    {id = "column1", name = "First column", pays = 2, wins = function(k) return k > 0 and k % 3 == 1 end},
    {id = "column2", name = "Second column", pays = 2, wins = function(k) return k > 0 and k % 3 == 2 end},
    {id = "column3", name = "Third column", pays = 2, wins = function(k) return k > 0 and k % 3 == 0 end},
  }
  for k = 0, 36 do C.BETS[#C.BETS + 1] = {id = "n" .. k, name = tostring(k), pays = 35, number = k, wins = function(got) return got == k end} end
  C.BET = {}
  for _, b in ipairs(C.BETS) do C.BET[b.id] = b end
  function C.colour(k) return k == 0 and "green" or RED[k] and "red" or "black" end
  function C.spin() return random(37) - 1 end
  function C.payout(bets, number)                 -- bets: id -> stake; what comes back, the winning stakes included
    local back = 0
    for id, stake in pairs(bets) do local b = C.BET[id]; if b and b.wins(number) then back = back + stake * (b.pays + 1) end end
    return back
  end
  return C
end
