-- The flight test: the questions and the tasks. The same file lies in Licence and wallet and in My plane, which holds a test of its own
-- when nobody else does (tests/stage_copies_test.py keeps the copies equal).
--   local F = load(vh.read_file("flight.lua"), "=flight")()(vh)
--   F.questions            {topic, q, {right, wrong, wrong}, why}: ten are drawn, eight have to be right
--   F.PLAN, F.TASKS        make(r) answers the task; tick(r, t, s) answers "done", or "missed" and why. r.base: where it stood at the start
--                          s: {speed, dt, pos, heading, far}. t.must: without this one the test is failed
--   F.lesson(id)           the row of tasks for one lesson: you have to be up first
--   F.why(car)             why it cannot begin now, or nil: it begins standing, on the ground or on the water
-- Heights are counted from the place where it began, so it needs no word of the game about the ground. Planes and helicopters alike.
return function(vh)
  local function n(name, ...) return vh.native(name, ...) end
  local F = {}
  local UP, CLIMB, BAND, HOLD, HOME = 15, 100, 25, 20, 700      -- metres, metres, metres, seconds, metres
  F.questions = {
    {topic = "air", q = "Which way do you take off when there is wind?",
     {"Into the wind", "With the wind behind you", "The wind does not matter"},
     why = "Into the wind the wings carry sooner, and you need less runway."},
    {topic = "air", q = "The nose is high and the plane gets slower and slower. What do you do?",
     {"Nose down and more power", "Pull the nose up further", "Lower the wheels"},
     why = "Without speed the wings carry nothing. Nose down and power give it back."},
    {topic = "air", q = "Who has the right of way: the one landing or the one waiting to take off?",
     {"The one landing", "The one waiting", "The faster one"},
     why = "Whoever is landing has little speed and little time. The runway is theirs."},
    {topic = "air", q = "You come in to land, and something stands on the runway.",
     {"Full power, climb, once more round", "Land beside it", "Land and brake hard"},
     why = "Going round costs a minute. Nobody has ever been blamed for it."},
    {topic = "air", q = "Two aircraft fly straight at each other. Where do you turn?",
     {"Both to the right", "Both to the left", "Nobody turns"},
     why = "Both to the right, always. Then nobody has to guess."},
    {topic = "air", q = "How do you touch down?",
     {"Slowly, and sinking gently", "Fast, so that it sticks", "With the nose first"},
     why = "The gentler you sink, the longer the wheels last. A plane touches down on the main wheels."},
    {topic = "air", q = "What do you do before you start the engine?",
     {"Walk round the aircraft once", "Call a friend", "Put the lights out"},
     why = "What is loose, bent or leaking you see on the ground, not in the air."},
    {topic = "air", q = "Where does a helicopter come down?",
     {"On a level, open place", "Between two lamp posts", "Wherever it is shortest to walk"},
     why = "The rotor is wider than it looks, and a slope tips it over."},
    {topic = "air", q = "The weather closes in and you can no longer see the ground.",
     {"Turn round while you still see something", "Fly on, it will clear", "Go lower and look for a road"},
     why = "Most accidents begin with flying on. Behind you it was clear a moment ago."},
    {topic = "air", q = "Where may you walk on an airfield?",
     {"Where you are let in with a pass", "Anywhere, it is all concrete", "On the runway when it is empty"},
     why = "The gate wants to see your pass. The runway belongs to the aircraft."},
    {topic = "air", q = "How high do you fly over a town?",
     {"So high that you can still get to an open place", "Just above the roofs", "Between the towers"},
     why = "When the engine stops you need height to choose where you come down."},
    {topic = "air", q = "You have parked your plane. What is left to do?",
     {"Engine off, stand clear of the taxiway", "Leave the engine running", "Leave it on the runway"},
     why = "The next one wants to land. An aircraft belongs on a stand."},
    {topic = "air", q = "How do you turn a plane gently?",
     {"Lean it a little and hold the height", "Lean it as far as it goes", "With the wheels"},
     why = "The steeper you lean, the more height you lose."},
    {topic = "air", q = "You have had two beers. When do you fly?",
     {"Tomorrow", "In half an hour", "Now, but slowly"},
     why = "What is forbidden at the wheel is forbidden up there, too."},
  }

  local function turned(a, b) return math.abs((a - b + math.pi) % (2 * math.pi) - math.pi) end      -- radians, 0 to pi
  function F.height(m) return vh.units() == "imperial" and string.format("%d ft", math.floor(m * 3.28084 + 0.5)) or string.format("%d m", math.floor(m + 0.5)) end
  local function up(r, s) return s.pos.z - r.base.z end
  F.TASKS = {
    takeoff = {name = "Take off", make = function() return {say = "Take off", time = 180, must = true} end, tick = function(r, t, s)
        t.right, t.progress = F.height(math.max(0, up(r, s))), math.max(0, math.min(1, up(r, s) / UP))
        return up(r, s) >= UP and "done"
      end},
    climb = {name = "Climb", make = function() return {say = "Climb to " .. F.height(CLIMB), time = 150} end, tick = function(r, t, s)
        t.right, t.progress = F.height(math.max(0, up(r, s))), math.max(0, math.min(1, up(r, s) / CLIMB))
        return up(r, s) >= CLIMB and "done"
      end},
    level = {name = "Hold your height", make = function() return {say = "Hold this height", held = 0, time = 120} end, tick = function(r, t, s)
        if up(r, s) < UP * 2 then t.want, t.held, t.say, t.right, t.progress = nil, 0, "Climb a little first", nil, 0 return end
        if not t.want or math.abs(s.pos.z - t.want) > BAND then t.want, t.held = s.pos.z, 0 end      -- from here on, once more
        t.held = t.held + s.dt
        t.say, t.right, t.progress = "Hold this height", string.format("%d s", math.max(0, math.ceil(HOLD - t.held))), math.min(1, t.held / HOLD)
        return t.held >= HOLD and "done"
      end},
    back = {name = "Turn round in the air", make = function() return {say = "Turn round, calmly", time = 90} end, tick = function(r, t, s)
        if up(r, s) < UP then t.from, t.say = nil, "Climb a little first" return end
        t.from, t.say = t.from or s.heading, "Turn round, calmly"
        return turned(s.heading, t.from) > math.rad(150) and "done"
      end},
    land = {name = "Land", make = function(r) return {say = "Land where you took off", home = r.base, held = 0, sink = 0, low = 0, time = 420, must = true} end, tick = function(r, t, s)
        local d = math.sqrt((s.pos.x - r.base.x) ^ 2 + (s.pos.y - r.base.y) ^ 2)
        t.sink = t.z and s.dt > 0 and math.max(t.sink * 0.6, (t.z - s.pos.z) / s.dt) or t.sink      -- the fastest of the last moments
        t.z = s.pos.z
        t.right = d < 1000 and string.format(vh.units() == "imperial" and "%d yd" or "%d m", (vh.units() == "imperial" and d * 1.0936 or d) // 1) or string.format(vh.units() == "imperial" and "%.1f mi" or "%.1f km", d / (vh.units() == "imperial" and 1609.344 or 1000))
        t.hardest = math.max(t.hardest or 0, up(r, s) < 12 and t.sink or 0)
        t.held = s.speed < 1 and math.abs(up(r, s)) < 12 and t.held + s.dt or 0
        t.say = t.held > 0 and d > HOME and "Down, but not where you took off" or t.held > 0 and "Now stand still" or "Land where you took off"
        if t.held < 1.5 or d > HOME then return end
        vh.log(string.format("flight test: landed %.0f m from the start, sinking %.1f m/s at the most", d, t.hardest))
        return "done"
      end},
  }
  F.PLAN = {"takeoff", "climb", "level", "back", "land"}
  function F.lesson(id) return id == "takeoff" and {id} or {"takeoff", id} end
  function F.why(car)
    if (n("ENTITY::GET_ENTITY_SPEED", car) or 0) > 1.5 then return "Stand still first" end
    if n("ENTITY::IS_ENTITY_IN_WATER", car) ~= true and (n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false) or 0) > 5 then return "Land first" end
  end
  return F
end
