-- The league, and nothing else: clubs, rounds, results, table, chances. Everything follows from a number (SALT) that is drawn once and kept, so
-- a load, a skipped week or a second look change no result. No game, no money: tests/match_day_test.lua plays thousands of matches with it.
return function()
  local L = {ROUNDS = 10, LENGTH = 105}            -- LENGTH: minutes from kick-off to the end, 15 of them are the break
  L.TEAMS = {
    {id = "comets", name = "Crystal Comets", ground = "Allied Crystal Stadium", colour = "blue"},
    {id = "jackals", name = "Capri City Jackals", ground = "Capri City Jackals Stadium", colour = "yellow"},
    {id = "foxes", name = "Field Foxes", ground = "Fleeca Field", colour = "orange"},
    {id = "scorpions", name = "Sahara Scorpions", ground = "Sahara Arena", colour = "red"},
    {id = "herons", name = "Harbour Herons", ground = "Fleeca Field", colour = "white"},
    {id = "bears", name = "Kalaga Bears", ground = "Allied Crystal Stadium", colour = "green"},
  }
  L.BY = {}
  for i, t in ipairs(L.TEAMS) do t.n = i; L.BY[t.id] = t end

  local function dice(...)                        -- a generator of its own for every match: the same words, the same numbers from 0 to 1
    local s = 0x9E3779B97F4A7C15
    for _, v in ipairs({...}) do s = (s ~ v) * 0x100000001B3; s = s ~ (s >> 29) end
    return function()
      s = s + 0x9E3779B97F4A7C15
      local z = s
      z = (z ~ (z >> 30)) * 0xBF58476D1CE4E5B9
      z = (z ~ (z >> 27)) * 0x94D049BB133111EB
      z = z ~ (z >> 31)
      return (z >> 11) / 9007199254740992.0
    end
  end
  L.dice = dice

  -- Wednesday (3) and Saturday (6) are match days. DAY counts days, WEEKDAY from Sunday = 0. Answers season and round, or nil.
  function L.when(day, weekday)
    if weekday ~= 3 and weekday ~= 6 then return nil end
    local i = ((day - weekday) // 7) * 2 + (weekday == 6 and 1 or 0)
    return i // L.ROUNDS, i % L.ROUNDS + 1, i
  end
  function L.last(day, weekday)                   -- the last match day before DAY
    for back = 1, 7 do local s, r, i = L.when(day - back, (weekday - back) % 7); if s then return s, r, i, day - back end end
  end
  function L.next(day, weekday)                   -- the next one after DAY
    for on = 1, 7 do local s, r, i = L.when(day + on, (weekday + on) % 7); if s then return s, r, i, day + on, (weekday + on) % 7 end end
  end
  function L.games(round)                         -- three pairs of clubs, the first plays at home; each pair twice a season
    local r, out = (round - 1) % 5, {}
    local ring = {}
    for i = 0, 4 do ring[i] = (i + r) % 5 + 1 end
    out[1] = r % 2 == 0 and {6, ring[0]} or {ring[0], 6}
    out[2], out[3] = {ring[1], ring[4]}, {ring[3], ring[2]}
    if round > 5 then for _, g in ipairs(out) do g[1], g[2] = g[2], g[1] end end
    return out
  end
  -- Strength around 1: drawn for each season. extra: {["season/team"] = more}, what the members voted for.
  function L.strength(salt, season, team, extra) return 0.8 + 0.45 * dice(salt, season, team, 77)() + (extra and tonumber(extra[season .. "/" .. team]) or 0) end
  function L.expect(salt, season, home, away, extra)      -- goals to be expected in 90 minutes
    local h, a = L.strength(salt, season, home, extra), L.strength(salt, season, away, extra)
    return 1.45 * h / a, 1.15 * a / h
  end
  function L.game(salt, season, round, i, extra)  -- {home, away, goals = {{minute, 1 or 2}}, lh, la}: minute 1 to 90
    local g = L.games(round)[i]
    local lh, la = L.expect(salt, season, g[1], g[2], extra)
    local d, goals = dice(salt, season, round, i), {}
    for m = 1, 90 do
      if d() < lh / 90 then goals[#goals + 1] = {m, 1} end
      if d() < la / 90 then goals[#goals + 1] = {m, 2} end
    end
    return {home = g[1], away = g[2], goals = goals, lh = lh, la = la}
  end
  function L.score(game, minute) local h, a = 0, 0; for _, g in ipairs(game.goals) do if g[1] <= (minute or 90) then if g[2] == 1 then h = h + 1 else a = a + 1 end end end return h, a end
  function L.minute(since)                        -- minutes since kick-off -> minute of the match, and what it is: before, first, break, second, over
    if since < 0 then return 0, "before" elseif since < 45 then return since, "first" elseif since < 60 then return 45, "break"
    elseif since < L.LENGTH then return since - 15, "second" end
    return 90, "over"
  end
  function L.table(salt, season, rounds, extra)   -- after so many rounds: a list of {n, played, won, drawn, lost, scored, got, points}
    local t = {}
    for i = 1, #L.TEAMS do t[i] = {n = i, played = 0, won = 0, drawn = 0, lost = 0, scored = 0, got = 0, points = 0} end
    for r = 1, rounds do for i = 1, 3 do
      local g = L.game(salt, season, r, i, extra)
      local h, a = L.score(g)
      for _, x in ipairs({{t[g.home], h, a}, {t[g.away], a, h}}) do
        local row = x[1]
        row.played, row.scored, row.got = row.played + 1, row.scored + x[2], row.got + x[3]
        if x[2] > x[3] then row.won, row.points = row.won + 1, row.points + 3 elseif x[2] == x[3] then row.drawn, row.points = row.drawn + 1, row.points + 1 else row.lost = row.lost + 1 end
      end
    end end
    table.sort(t, function(x, y)
      if x.points ~= y.points then return x.points > y.points end
      if x.scored - x.got ~= y.scored - y.got then return x.scored - x.got > y.scored - y.got end
      if x.scored ~= y.scored then return x.scored > y.scored end
      return x.n < y.n
    end)
    return t
  end
  function L.chances(lh, la, left, h, a)          -- home, draw, away, with LEFT minutes to go and this score
    local function spread(l) local out, p = {}, math.exp(-l); for k = 0, 12 do out[k] = p; p = p * l / (k + 1) end return out end
    local x, y, win, even = spread(lh * left / 90), spread(la * left / 90), 0, 0
    for i = 0, 12 do for j = 0, 12 do
      local p, dh, da = x[i] * y[j], h + i, a + j
      if dh > da then win = win + p elseif dh == da then even = even + p end
    end end
    return win, even, math.max(0, 1 - win - even)
  end
  return L
end
