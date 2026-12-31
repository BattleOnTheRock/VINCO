-- Casino night: are the rules right and the odds true? A million hands and a million spins with the part's own rules.lua, then the machines,
-- poker and the small games of games.lua, in plain Lua 5.4.
-- Run: lua tests/casino_test.lua mods-builtin/scripts/better-life/parts/casino
local folder = arg[1]
local failed, checks = 0, 0
local function expect(ok, what) checks = checks + 1 if not ok then failed = failed + 1 end print((ok and "ok    " or "FAIL  ") .. what) end
local make = dofile(folder .. "/rules.lua")
math.randomseed(20261225, 7)
local C = make(math.random)

-- the shoe: 24 of each rank, shuffled fairly: every rank lies on top equally often
local shoe, count = C.shoe(), {}
for _, r in ipairs(shoe) do count[r] = (count[r] or 0) + 1 end
local even = #shoe == 312
for r = 1, 13 do even = even and count[r] == 24 end
expect(even, "a shoe has 312 cards, 24 of each rank")
local top = {}
for _ = 1, 13000 do local r = C.shoe()[312]; top[r] = (top[r] or 0) + 1 end
local chi = 0
for r = 1, 13 do chi = chi + ((top[r] or 0) - 1000) ^ 2 / 1000 end
expect(chi < 32.9, string.format("the shuffle is even: chi square %.1f of 12, limit 32.9", chi))      -- one in a thousand fair shuffles is worse

-- single rounds with chosen cards. A shoe is dealt from its end: player, dealer, player, dealer, then as they come
local function round(cards, stake)
  local s = {}
  for _ = 1, 100 do s[#s + 1] = 5 end
  for i = #cards, 1, -1 do s[#s + 1] = cards[i] end
  return C.deal(s, stake or 100)
end
local t = round({1, 9, 13, 8}) expect(t.phase == "over" and t.back == 250 and t.hands[1].how == "blackjack", "a blackjack pays 3 to 2")
t = round({1, 13, 13, 1}) expect(t.phase == "over" and t.back == 100 and t.hands[1].how == "push", "two blackjacks: the stake comes back")
t = round({10, 13, 9, 1}) expect(t.phase == "over" and t.back == 0, "a dealer with a ten looks under it: a blackjack ends the round at once")
t = round({10, 1, 9, 13}) expect(t.phase == "insure", "an open ace: insurance is offered") C.insure(t, 50) expect(t.phase == "over" and t.back == 150 and C.staked(t) == 150, "insurance pays 2 to 1: nothing lost")
t = round({10, 1, 9, 7}) C.insure(t, 50) expect(t.phase == "play", "no blackjack: the round goes on") C.act(t, "stand") expect(t.dealer[3] == nil and t.back == 200 and C.staked(t) == 150, "ace and seven are a soft 18 and stand; the insurance is lost")
t = round({10, 6, 7, 1, 13}) C.act(t, "stand") expect(#t.dealer == 2 and C.total(t.dealer) == 17 and t.back == 100, "the dealer stands on a soft 17")
t = round({10, 10, 6, 6, 5}) C.act(t, "stand") expect(#t.dealer == 3 and C.total(t.dealer) == 21 and t.back == 0, "the dealer draws to 16")
t = round({10, 10, 6, 6, 10}) C.act(t, "hit") expect(t.phase == "over" and #t.dealer == 2 and t.hands[1].how == "bust", "above 21 is lost, and the dealer draws no more")
t = round({5, 10, 6, 7, 10}) C.act(t, "double") expect(t.back == 400 and C.staked(t) == 200 and #t.hands[1].cards == 3, "doubling: one card, twice the stake")
t = round({8, 10, 8, 7, 3, 13, 10, 5}) C.act(t, "split") expect(#t.hands == 2 and C.staked(t) == 200 and not C.can(t, "split"), "a pair is split once") C.act(t, "double") C.act(t, "stand")
expect(t.phase == "over" and t.hands[1].stake == 200 and t.back == 400 + 200, "both hands are paid by themselves")
t = round({1, 6, 1, 10, 13, 13, 10}) C.act(t, "split") expect(t.phase == "over" and t.hands[1].how == "won" and t.back == 400, "split aces: one card each, and 21 is no blackjack then")
expect(not C.can(round({5, 10, 9, 7}), "split") and C.can(round({13, 10, 11, 7}), "split"), "only a pair is split; king and jack are one")

-- the long run: by the usual table the house keeps about half a percent
local HANDS = tonumber(arg[2]) or 1000000
local put, back, first, won, push, bj = 0, 0, 0, 0, 0, 0
local s = nil
for _ = 1, HANDS do
  local r = C.deal(s, 10)
  if r.phase == "insure" then C.insure(r, 0) end
  while r.phase == "play" do C.act(r, C.advise(r)) end
  s = r.shoe
  first, put, back = first + 10, put + C.staked(r), back + r.back
  if r.back > C.staked(r) then won = won + 1 elseif r.back == C.staked(r) then push = push + 1 end
  if r.hands[1].how == "blackjack" then bj = bj + 1 end
end
local edge = (put - back) / first
print(string.format("blackjack: %d hands, the house keeps %.3f %% of the first stakes (known for these rules: about 0.4 to 0.6)", HANDS, edge * 100))
expect(edge > 0.0005 and edge < 0.0095, string.format("the edge is the one of the rules: %.3f %%", edge * 100))      -- four standard deviations around 0.5 %
expect(math.abs(won / HANDS - 0.433) < 0.006 and math.abs(push / HANDS - 0.087) < 0.006, string.format("won %.1f %%, even %.1f %%", won / HANDS * 100, push / HANDS * 100))
expect(math.abs(bj / HANDS - 0.0453) < 0.0015, string.format("a blackjack comes %.2f %% of the time (known: 4.75 %% less those the dealer has too)", bj / HANDS * 100))
local bust, rounds = 0, 0                          -- the dealer alone: the player stands on whatever comes
for _ = 1, 300000 do
  local r = C.deal(s, 10)
  s = r.shoe
  if not C.natural(r.hands[1].cards) then
    if r.phase == "insure" then C.insure(r, 0) end
    if r.phase == "play" then C.act(r, "stand") end
    rounds = rounds + 1
    if C.total(r.dealer) > 21 then bust = bust + 1 end
  end
end
expect(math.abs(bust / rounds - 0.2816) < 0.0035, string.format("the dealer goes bust %.2f %% of the time (known for this rule: 28.16 %%)", bust / rounds * 100))

-- insurance is a bad bet, and it is the true one: 2 to 1 on a chance of 4 in 13
local iput, iback, n = 0, 0, 0
for _ = 1, 400000 do local r = C.deal(nil, 10) if r.phase == "insure" then n = n + 1 iput = iput + 5 if C.natural(r.dealer) then iback = iback + 15 end end if n >= 30000 then break end end
print(string.format("insurance: %d times, the house keeps %.1f %% (known: 7.4 %%)", n, (1 - iback / iput) * 100))
expect(math.abs(1 - iback / iput - 0.074) < 0.035, "insurance costs what it costs")

-- roulette: exactly, by looking at all 37 numbers, and then by spinning
expect(#C.BETS == 12 + 37, "49 bets")
local exact = true
for _, b in ipairs(C.BETS) do
  local sum = 0
  for k = 0, 36 do sum = sum + C.payout({[b.id] = 1}, k) end
  if sum ~= 36 then exact = false print("      " .. b.id .. " gives back " .. sum .. " of 37") end
end
expect(exact, "every single bet gives back 36 of 37: 2.70 % stay with the house, on each of them alike")
local reds = 0
for k = 1, 36 do if C.colour(k) == "red" then reds = reds + 1 end end
expect(reds == 18 and C.colour(0) == "green", "18 red, 18 black, one green")
local hits, SPINS, paid = {}, HANDS, 0
for _ = 1, SPINS do local k = C.spin() hits[k] = (hits[k] or 0) + 1 paid = paid + C.payout({red = 10, n7 = 1, dozen2 = 5}, k) end
chi = 0
for k = 0, 36 do chi = chi + ((hits[k] or 0) - SPINS / 37) ^ 2 / (SPINS / 37) end
expect(chi < 68, string.format("every number comes equally often: chi square %.1f of 36, limit 68", chi))
print(string.format("roulette: %d spins, the house keeps %.2f %% (exact: 2.70)", SPINS, (1 - paid / SPINS / 16) * 100))
expect(math.abs(1 - paid / SPINS / 16 - 1 / 37) < 0.004, "and the long run agrees")

-- the others at the table: from the same shoe, by the usual table, and nothing about your own round changes in its rules
t = C.deal((function(cards) local s = {} for _ = 1, 100 do s[#s + 1] = 5 end for i = #cards, 1, -1 do s[#s + 1] = cards[i] end return s end)({10, 9, 10, 7, 9, 2, 10}), 100, {20})
C.act(t, "stand")
expect(t.others[1].how == "lost" or t.others[1].how == "won" or t.others[1].how == "push" or t.others[1].how == "bust", "a guest at the table has an end of his own: " .. tostring(t.others[1].how))
local gput, gback, oput = 0, 0, 0
s = nil
for _ = 1, HANDS // 4 do
  local r = C.deal(s, 10, {10, 20, 10})
  if r.phase == "insure" then C.insure(r, 0) end
  while r.phase == "play" do C.act(r, C.advise(r)) end
  s = r.shoe
  gput, gback, oput = gput + 10, gback + r.back - C.staked(r) + 10, oput + #r.others
  for _, o in ipairs(r.others) do if not o.how then oput = -1e9 end end
end
expect(oput == HANDS // 4 * 3, "every guest's hand ends")
expect(math.abs(1 - gback / gput - 0.005) < 0.0115, string.format("with guests at the table the house keeps the same: %.2f %%", (1 - gback / gput) * 100))

-- ---------------------------------------------------------------- games.lua
local R = dofile(folder .. "/games.lua")(math.random)
for _, m in ipairs(R.MACHINES) do                   -- exactly: all 8,000 ways a machine can stop
  local keeps, hits, signs = R.keeps(m), 0, true
  for a = 1, 20 do for b = 1, 20 do for c = 1, 20 do if R.payLines(m, {a, b, c}) > 0 then hits = hits + 1 end end end end
  for i = 1, 3 do signs = signs and #m.reels[i] == 20 for _, w in ipairs(m.reels[i]) do signs = signs and (m.pays[w] ~= nil) end end
  expect(signs, m.name .. ": three reels with 20 stops, and every sign pays")
  expect(keeps > 0.93 and keeps < 0.97, string.format("%s gives back %.2f %%, something comes %.0f %% of the time", m.name, keeps * 100, hits / 80))
end
local put2, back2 = 0, 0
for _ = 1, 400000 do local r = R.pull(R.MACHINES[2], 10) put2, back2 = put2 + 10, back2 + r.back end
expect(math.abs(back2 / put2 - R.keeps(R.MACHINES[2])) < 0.03, "and pulling it says the same")

local function cards(text) local out = {} for r, k in text:gmatch("(%w+)([cdhs])") do out[#out + 1] = (({A = 1, J = 11, Q = 12, K = 13, T = 10})[r] or tonumber(r)) + 13 * (("cdhs"):find(k) - 1) end return out end
local order, right = {"2c 5d 9h Js Kc", "2c 2d 9h Js Kc", "3c 3d 9h 9s Kc", "9c 9d 9h Js Kc", "Ac 2d 3h 4s 5c", "6c 7d 8h 9s Tc", "2c 6c 9c Jc Kc", "9c 9d 9h Js Jc", "9c 9d 9h 9s Kc", "Ac 2c 3c 4c 5c", "Tc Jc Qc Kc Ac"}, true
for i = 2, #order do right = right and R.value(cards(order[i])) > R.value(cards(order[i - 1])) end
expect(right, "the hands of poker stand in their order, and the ace also under the two")
expect(select(2, R.value(cards("2c 2d Tc Jc Qc Kc Ac"))) == 10 and R.value(cards("Ac Ad 9h 5s 3c")) > R.value(cards("Ah As 9c 5d 2c")), "the best five of seven, and the lower cards decide")

local sound, most, seats, got, stake = true, 0, 0, 0, 0
for n = 1, 40000 do                                 -- every hand ends, nobody loses more than was said, and no dollar comes from nowhere
  local t = R.sit(10, {"a", "b", "c"}, n % 4 + 1)
  for _ = 1, 40 do if t.phase == "over" then break end local k = math.random(10) if not R.play(t, k == 1 and "fold" or k > 7 and R.mayRaise(t) and "raise" or "call") then sound = false end end
  local all, paid = 0, t.rake or 0
  for _, p in ipairs(t.players) do all, paid = all + p.all, paid + (p.won or 0) end
  sound = sound and t.phase == "over" and all == t.pot and paid <= all and all - paid < 4
  most, stake, got = math.max(most, t.players[1].all), stake + t.players[1].all, got + t.back
end
expect(sound, "40,000 hands of hold'em end, and every pot adds up")
expect(most <= 10 * R.MOST_UNITS, "nobody loses more than " .. R.MOST_UNITS .. " bets in a hand: at most " .. most / 10)
expect(got / stake < 1, string.format("playing blindly loses: %.1f %% come back", got / stake * 100))

put2, back2 = 0, 0
for _ = 1, 150000 do                                -- video poker with a simple plan: what pays, pairs, four of a suit, high cards
  local v = R.video()
  local _, kind = R.value(v.cards)
  local held, n, suits, any = {}, {}, {0, 0, 0, 0}, false
  for _, c in ipairs(v.cards) do n[R.rank(c)] = (n[R.rank(c)] or 0) + 1 suits[R.suit(c)] = suits[R.suit(c)] + 1 end
  for i, c in ipairs(v.cards) do if kind >= 5 or n[R.rank(c)] > 1 then held[i], any = true, true end end
  if not any then for i, c in ipairs(v.cards) do if suits[R.suit(c)] == 4 then held[i], any = true, true end end end
  if not any then local k = 0 for i, c in ipairs(v.cards) do if k < 2 and (R.rank(c) == 1 or R.rank(c) > 10) then held[i], k = true, k + 1 end end end
  put2, back2 = put2 + 1, back2 + R.videoDraw(v, held)
end
expect(back2 / put2 > 0.90 and back2 / put2 < 0.99, string.format("video poker gives back about %.1f %% to somebody who plays simply", back2 / put2 * 100))

local sum = 0                                       -- the small games, exactly
for a = 1, 6 do for b = 1, 6 do for c = 1, 6 do for d = 1, 6 do sum = sum + (a + b > c + d and 2 or a + b == c + d and 0.5 or 0) end end end end
expect(math.abs(sum / 1296 - 0.9437) < 0.0005, string.format("dice give back %.2f %%", sum / 12.96))
local step = true
for card = 1, 13 do for _, higher in ipairs({true, false}) do
  local pays, ways = R.ladder(card, higher), higher and 13 - card or card - 1
  step = step and (ways == 0 and pays == nil or ways > 0 and pays * ways / 13000 <= 0.96 and pays * ways / 13000 > 0.955)
end end
expect(step, "every step of the ladder gives back 96 %, and what cannot be is not offered")
sum = 0 local ways = 0
for _, k in ipairs(R.TICKETS) do sum, ways = sum + k[1] * k[2], ways + k[2] end
expect(sum == 970 and ways < 1000, "scratch cards give back 97 %")
local fair = true
for _ = 1, 20000 do                                 -- a card shows three of a sign exactly when it wins
  local c, n = R.ticket(), {}
  for _, f in ipairs(c.fields) do n[f] = (n[f] or 0) + 1 end
  for sign, k in pairs(n) do if k >= 3 and (c.sign ~= sign or k > 3) then fair = false end end
  if #c.fields ~= 9 or c.sign and n[c.sign] ~= 3 or (c.times > 0) ~= (c.sign ~= nil) then fair = false end
end
expect(fair, "what the card shows is what it pays")
sum = 0 for _, k in ipairs(R.FORTUNE) do sum = sum + k end
expect(sum / #R.FORTUNE == 0.95, "the wheel of fortune gives back 95 %")
put2, back2 = 0, 0
for _ = 1, 300000 do put2, back2 = put2 + 100, back2 + R.coin(100, 1).back end
expect(math.abs(back2 / put2 - 0.975) < 0.008, "the coin gives back 97.5 %")
print(string.format("%s casino: %d checks, %d failed", failed == 0 and "PASS" or "FAIL", checks, failed))
os.exit(failed == 0 and 0 or 1)
