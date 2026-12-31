-- Match day: is the league a league, and is the bet among friends a fair one? Thousands of matches with the part's own league.lua, plain Lua 5.4.
-- Run: lua tests/match_day_test.lua mods-builtin/scripts/match-day
local L = dofile(arg[1] .. "/league.lua")()
local failed, checks = 0, 0
local function expect(ok, what) checks = checks + 1 if not ok then failed = failed + 1 end print((ok and "ok    " or "FAIL  ") .. what) end

local met, home, ok = {}, {}, true
for r = 1, 10 do
  local seen = {}
  for _, g in ipairs(L.games(r)) do
    if seen[g[1]] or seen[g[2]] or g[1] == g[2] then ok = false end
    seen[g[1]], seen[g[2]] = true, true
    met[g[1] .. "-" .. g[2]] = (met[g[1] .. "-" .. g[2]] or 0) + 1
    home[g[1]] = (home[g[1]] or 0) + 1
  end
end
local pairs_, once = 0, true
for _, n in pairs(met) do pairs_ = pairs_ + 1 if n ~= 1 then once = false end end
expect(ok and pairs_ == 30 and once, "ten rounds: each club plays once a round, and each pair once at home and once away")
local even = true
for i = 1, 6 do even = even and home[i] == 5 end
expect(even, "five matches at home for each club")

local days, last = 0, nil
for d = 1000, 1069 do local s, r, i = L.when(d, d % 7) if s then days = days + 1 if last and i ~= last + 1 then ok = false end last = i end end
expect(ok and days == 20, "ten weeks are twenty match days, one after the other")
local s1, r1, i1 = L.when(1006, 1006 % 7)
expect(select(3, L.last(1007, 1007 % 7)) ~= nil and select(3, L.next(1006, 1006 % 7)) ~= nil, "there is always a last and a next one")

local a, b = L.game(5, 3, 4, 2), L.game(5, 3, 4, 2)
expect(#a.goals == #b.goals and L.score(a) == L.score(b), "the same match has the same result, however often one looks")
local t = L.table(5, 3, 10)
local points, played, balance = 0, 0, 0
for _, r in ipairs(t) do points, played, balance = points + r.points, played + r.played, balance + r.scored - r.got if r.won * 3 + r.drawn ~= r.points then ok = false end end
expect(ok and played == 60 and balance == 0 and points >= 60 and points <= 90, "the table adds up: " .. points .. " points")

-- chances against what really happens, from the start and from half time, and what a bet at 0.95 of the fair odds gives back
local N, won, drawn, goals, champions = 0, 0, 0, 0, {}
local sumH, sumD, put, back = 0, 0, 0, 0
for salt = 1, 700 do
  for r = 1, 10 do for i = 1, 3 do
    local g = L.game(salt, 1, r, i)
    local h, a = L.score(g)
    local p, e = L.chances(g.lh, g.la, 90, 0, 0)
    N, sumH, sumD, goals = N + 1, sumH + p, sumD + e, goals + h + a
    if h > a then won = won + 1 elseif h == a then drawn = drawn + 1 end
    local hh, ha = L.score(g, 45)
    local c = {L.chances(g.lh, g.la, 45, hh, ha)}
    local pick = salt % 3 + 1
    if c[pick] > 0.02 then put = put + 1 if (h > a and 1 or h == a and 2 or 3) == pick then back = back + 0.95 / c[pick] end end
  end end
  local best = L.table(salt, 1, 10)[1].n
  champions[best] = (champions[best] or 0) + 1
end
print(string.format("%d matches: %.2f goals each, home %.1f %% (computed %.1f), even %.1f %% (computed %.1f)", N, goals / N, won / N * 100, sumH / N * 100, drawn / N * 100, sumD / N * 100))
expect(goals / N > 2.3 and goals / N < 3, "between two and three goals a match")
expect(math.abs(won - sumH) / N < 0.012 and math.abs(drawn - sumD) / N < 0.012, "the chances are the true ones")
print(string.format("a bet at half time gives back %.1f %%", back / put * 100))
expect(back / put > 0.90 and back / put < 1.0, "a bet among friends is almost even, and no way to make money")
local fair = true
for i = 1, 6 do fair = fair and (champions[i] or 0) > 60 and champions[i] < 190 end
expect(fair, "every club can win the league")
print(string.format("%s match day: %d checks, %d failed", failed == 0 and "PASS" or "FAIL", checks, failed))
os.exit(failed == 0 and 0 or 1)
