-- Street race, fair opponents: everything that decides how fast somebody is. Plain sums without the game, so that tests/street_race_test.lua
-- can race two hundred times. Nothing in here ever hears where YOU are: a plan is made before the start and only read afterwards.
--   F.plan(o)      who comes: how quick this driver is today, how long they take at the start, at which arrows they make a mistake
--   F.car(plan)    the same once their car is known: the speed to drive, and how strong they are, 1 to 100
--   F.stuck(s)     somebody stands still: told again, put back where nobody sees it, or they give up
--   F.time(...)    when somebody who still drives would have been through the finish, by their own way so far
-- random: gives a number from 0 to 1 (tests bring their own).
return function(random)
  local F = {}
  -- By "How good". slip: how often in a hundred arrows; react: seconds at the start, from and to; worth: what of a prize or a stake is paid
  local LEVELS = {{slip = 15, react = {0.5, 1.1}, worth = 0.5}, {slip = 8, react = {0.3, 0.7}, worth = 0.75}, {slip = 3, react = {0.15, 0.4}, worth = 1}}
  -- The mistakes: braked far too early, or off the throttle for a moment. share: of their speed; seconds: from and to
  local MISTAKES = {{share = 0.55, seconds = {1.4, 2.4}}, {share = 0.78, seconds = {2.5, 4.0}}}
  local USUAL = 50                                -- m/s: a car of this top speed drives as the difficulty says
  local MOVED, AGAIN, BACK, OUT, LOST, BACKS = 6, 6000, 20000, 45000, 90000, 2      -- metres; ms; how often somebody is put back
  F.HOLD = 4000                                   -- ms somebody stands after being put back
  local function between(a, b) return a + (b - a) * random() end
  local function number(v, a, b) return type(v) == "number" and v == v and v >= a and v <= b and v or nil end
  function F.worth(skill) return (LEVELS[skill] or LEVELS[2]).worth end

  -- o: skill, speed (m/s of the difficulty), pace (of the driver, about 1), hard (added risk), arrows (to pass in all), metres
  function F.plan(o)
    local level = LEVELS[o.skill] or LEVELS[2]
    local plan = {base = o.speed * (number(o.pace, 0.5, 1.5) or 1), metres = number(o.metres, 1, 1e6) or 1000, react = math.floor(between(level.react[1], level.react[2]) * 1000), slips = {}, many = 0, lost = 0}
    local chance, last = level.slip * (1 + math.max(-0.5, math.min(1, o.hard or 0))) / 100, 0
    for i = 1, o.arrows - 1 do                    -- the last one is the finish
      if i > last + 1 and random() < chance then
        local m = MISTAKES[random() < 0.5 and 1 or 2]
        local seconds = between(m.seconds[1], m.seconds[2])
        plan.slips[i], last = {share = m.share, ms = math.floor(seconds * 1000)}, i
        plan.many, plan.lost = plan.many + 1, plan.lost + seconds * (1 - m.share)
      end
    end
    return F.car(plan)
  end
  -- most: the top speed of their car in m/s as the game names it; nil or nonsense: a usual car
  function F.car(plan, most)
    most = number(most, 10, 200)
    local by = most and math.max(0.9, math.min(1.06, 1 + (most - USUAL) / USUAL * 0.3)) or 1
    plan.speed = math.min(plan.base * by, (most or 1e9) * 0.95)
    local mean = plan.metres / (plan.metres / plan.speed + plan.lost + plan.react / 1000)      -- with what the mistakes will cost
    plan.strength = math.max(1, math.min(100, math.floor((mean - 15) / 35 * 100 + 0.5)))
    return plan
  end

  -- s: {x, y, at, told, passed, backs}, all of it theirs; passed: when they came through their last arrow. hidden(): would nobody see
  -- it? Asked only when it matters. -> nil, "again", "back" or "out"
  function F.stuck(s, now, p, hidden)
    if now - s.passed >= LOST then return "out" end      -- it drives, but not to the finish
    if not s.x or math.sqrt((p.x - s.x) ^ 2 + (p.y - s.y) ^ 2) > MOVED then
      s.x, s.y, s.at, s.told = p.x, p.y, now, now
      return
    end
    local still = now - s.at
    if still >= OUT then return "out" end
    if still >= BACK then
      if (s.backs or 0) >= BACKS then return "out" end
      if hidden() then
        s.backs, s.x = (s.backs or 0) + 1, nil
        return "back"
      end
    end
    if now - s.told >= AGAIN then s.told = now return "again" end
  end

  -- elapsed: ms since the start; metres: of the whole race; rest: what is left of it for them
  function F.time(plan, elapsed, metres, rest)
    local driven = metres - rest
    local mean = driven > 200 and elapsed > 5000 and driven / (elapsed / 1000) or plan.speed * 0.55      -- too early to say: as the league reckons
    return elapsed + rest / math.max(3, mean) * 1000
  end
  return F
end
