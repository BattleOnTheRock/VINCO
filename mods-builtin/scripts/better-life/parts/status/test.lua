-- Test of Status display (docs/mod-tests.md): the menu's Status widget comes and goes with the part; without the menu two bars of its own.
local ID, BUNDLE = "status", "@better-life/main.lua"
local WIDGET, LAYOUT = "Status widget", "Status widget layout"
local HP, MOST, BREATH, FULL = "ENTITY::GET_ENTITY_HEALTH", "ENTITY::GET_ENTITY_MAX_HEALTH", "PED::_GET_PED_STAMINA", "PED::_GET_PED_MAX_STAMINA"
local TRACK, RED = 0xFFFFFF30, 0xFF6B6BFF                    -- what lies behind a bar; a bar under a quarter
local function runs() return T.need("running", BUNDLE)[ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end
local function menu(stands)                                  -- the menu's rows answer from here instead of the player's own
  local m = {stands = stands, pressed = {}}
  T.fakeVh("row_state", function(_, row) if m.stands[row] == nil then return nil, "no such row" end return true, m.stands[row] end)
  T.fakeVh("row", function(_, row, v) m.pressed[#m.pressed + 1] = row .. " = " .. tostring(v) m.stands[row] = v return true, v end)
  local was, widget = T.need("before"), T.need("widget")
  T.set("before", {})
  T.later(function() T.set("before", was) T.set("widget", widget) vh.store.set("status.cfg.before", next(was) and was or nil) end)
  T.fakeVh("shown", function(v, tell) m.told = v == "values" and tell or m.told return m.theirs == true and v == "health" end)
  return m
end

T.case("the menu's widget: on, and its three layouts", function()
  local m = menu({[WIDGET] = false, [LAYOUT] = 5})
  for i, name in ipairs({"Rows", "Compact", "Rings"}) do
    T.choose("Layout", i)
    T.ok(name, m.stands[WIDGET] == true and m.stands[LAYOUT] == i, table.concat(m.pressed, ", "))
  end
  T.later(function() if not runs() then turn(true) end end)
  turn(false)
  T.ok("the part off: both rows go back", m.stands[WIDGET] == false and m.stands[LAYOUT] == 5, table.concat(m.pressed, ", "))
end)

T.case("the widget was on already", function()
  local m = menu({[WIDGET] = true, [LAYOUT] = 2})
  T.choose("Layout", 2)
  T.ok("nothing to press", #m.pressed == 0, table.concat(m.pressed, ", "))
  T.need("menuBack")()
  T.ok("and it stays on", m.stands[WIDGET] == true and m.stands[LAYOUT] == 2)
end)

-- without the menu's widget: its own two bars
local function bars()
  local seen, rect, text = {}, vh.draw_rect, vh.draw_text
  T.fakeVh("draw_rect", function(x, y, w, h, c) seen[#seen + 1] = {x = x, y = y, w = w, colour = c} return rect(x, y, w, h, c) end)
  T.fakeVh("draw_text", function(s, x, y, ...) seen[#seen + 1] = {label = s, x = x, y = y} return text(s, x, y, ...) end)
  return seen
end
local function look(seen)                                    -- what stands on the screen now: label -> {share, colour, x, y}
  T.wait(1100)
  for k in pairs(seen) do seen[k] = nil end
  T.wait(120)
  local out, bar, full = {}, nil, nil
  for _, s in ipairs(seen) do
    if s.label then bar = {share = 0, x = s.x, y = s.y} out[s.label] = bar
    elseif bar and s.colour == TRACK then full = s.w
    elseif bar and full then bar.share, bar.colour = s.w / full, s.colour end
  end
  return out
end
T.case("without the menu: two plain bars", function()
  local m = menu({})                                         -- no such rows: the widget can't come
  T.choose("Layout", 1)
  T.ok("no widget there", T.need("widget") == false)
  local seen, hp, breath = bars(), 200, 100.0
  T.fake(HP, function() return hp end) T.fake(MOST, 200) T.fake(BREATH, function() return breath end) T.fake(FULL, 100.0)
  for _, v in ipairs({{200, 100, "full"}, {100, 40, "half"}, {40, 10, "low"}, {0, 0, "empty"}, {260, 130, "more than full"}}) do
    hp, breath = v[1], v[2] + .0
    local b = look(seen)
    local h, s = b.Health, b.Stamina
    local wantH, wantS = math.min(1, v[1] / 200), math.min(1, v[2] / 100)
    T.ok("health and stamina " .. v[3], h and s and math.abs(h.share - wantH) < .01 and math.abs(s.share - wantS) < .01,
      h and s and string.format("%.2f and %.2f, wanted %.2f and %.2f", h.share, s.share, wantH, wantS) or "a bar is missing")
    if v[3] == "low" then T.ok("a low bar is red", h and h.colour == RED and s and s.colour == RED, h and string.format("0x%08X", h.colour or 0)) end
    if v[3] == "full" then T.ok("a full bar is not, and health is on top", h and h.colour ~= RED and h.y < s.y, h and string.format("0x%08X", h.colour or 0)) end
  end
  T.fake(FULL, 0.0)
  local b = look(seen)
  T.ok("no answer about the stamina: only health", b.Stamina == nil and b.Health ~= nil)
  T.real(HP) T.real(MOST) T.real(BREATH) T.real(FULL)
  T.shot("own-bars")
  m.theirs = true T.ok("the menu's own is on after all: no second bars", next(look(seen)) == nil) m.theirs = nil
  local cfg = T.keep(T.need("cfg"))
  for i, p in ipairs({{"bottom left", 0, .3, .7, 1}, {"top left", 0, .3, 0, .3}, {"bottom centre", .3, .6, .7, 1}}) do
    cfg.place = i
    local h = look(seen).Health
    T.ok("place " .. p[1], h and h.x >= p[2] and h.x < p[3] and h.y > p[4] and h.y < p[5], h and string.format("%.3f, %.3f", h.x, h.y) or "nothing drawn")
  end
end)

-- ---- 0.4.0: only what is missing
T.case("only what is missing: each value good and bad", function()
  local m = menu({[WIDGET] = true, [LAYOUT] = 2})
  T.keep(T.need("cfg"))
  local level = {food = 1, drink = 1, rest = 1} local hp, breath = 200, 100.0
  T.fakeVh("better", {level = function(id) return level[id] end, running = function() return true end})
  T.fake(HP, function() return hp end) T.fake(MOST, 200) T.fake(BREATH, function() return breath end) T.fake(FULL, 100.0)
  T.set("body", {}) T.set("probation", 0)
  T.later(function() T.set("body", {}) T.set("told", {}) T.set("probation", 0) T.set("lines", {}) T.toggle("Only what is missing", false) end)
  T.toggle("Only what is missing", true)
  T.ok("the menu's widget is put away", m.stands[WIDGET] == false and T.need("widget") == false, table.concat(m.pressed, ", "))
  local lines = function() T.wait(1100) local out = {} for _, l in ipairs(T.need("lines")) do out[l[1]] = l end return out, #T.need("lines") end
  local _, count = lines() T.ok("all is well: nothing is on the screen", count == 0, tostring(count)) T.shot("good")
  for _, v in ipairs({{"Health", function(x) hp = 200 * x end}, {"Stamina", function(x) breath = 100.0 * x end}, {"Food", function(x) level.food = x end}, {"Water", function(x) level.drink = x end}, {"Rest", function(x) level.rest = x end}}) do
    v[2](.3) local bad, n = lines() v[2](.4) local still = lines() v[2](1) local _, after = lines()
    T.ok(v[1] .. ": there under 35 %, stays until 45 %, then gone", bad[v[1]] and math.abs(bad[v[1]][2] - .3) < .01 and n == 1 and still[v[1]] ~= nil and after == 0, tostring(n))
  end
  level.food, hp = .05, 20
  T.emit("body", {stress = 60, sore = 5}) T.emit("record", {from = "court", probation = 12}) T.emit("record", {from = "police-supremacy"})
  T.ok("the menu knows that the values stand here", m.told == true, tostring(m.told))
  m.theirs = true local other, few = lines() T.ok("the menu's own is on after all: no bars, only the signs", few == 3 and other.Health == nil and other.Food == nil and other.Mood ~= nil, tostring(few)) m.theirs = nil
  local l, n = lines()
  T.ok("signs for mood, training and probation", n == 5 and l.Mood[3] == "nervous" and l.Training[3] == "sore, 5 h" and l["On probation"][3] == "12 days more", tostring(n)) T.shot("bad")
  local seen = bars() T.wait(150) local drawn = {} for _, s in ipairs(seen) do if s.label then drawn[s.label] = s.y end end
  T.ok("they are drawn, one under the other", drawn.Health and drawn.Food and drawn.Mood and drawn.Health < drawn.Food and drawn.Food < drawn.Mood and drawn.Mood < 1, tostring(drawn.Mood))
  T.toggle("Signs for training, mood and probation", false) l, n = lines() T.ok("without the signs", n == 2 and l.Mood == nil, tostring(n))
  T.toggle("Only what is missing", false) T.ok("off: the widget is back", m.stands[WIDGET] == true and T.need("widget") == true, table.concat(m.pressed, ", "))
  T.toggle("Signs for training, mood and probation", true)
end)

T.case("switched off, the player's own rows are back", function()
  local was = {[WIDGET] = T.need("before")[WIDGET], [LAYOUT] = T.need("before")[LAYOUT]}
  local _, on = vh.row_state("View", WIDGET)
  T.game("the menu's status widget is on", on == true, tostring(on))
  T.shot("status-widget")
  T.later(function() if not runs() then turn(true) end end)
  turn(false)
  for _, row in ipairs({WIDGET, LAYOUT}) do
    local good, state = vh.row_state("View", row)
    T.ok("off: " .. row .. " as before", not runs() and good and state == was[row], tostring(state) .. ", before " .. tostring(was[row]))
  end
  turn(true)
  T.ok("the part is on again", runs() and T.need("before")[WIDGET] == was[WIDGET])
  T.ok("and has written down how they stood", (vh.store.get("status.cfg.before") or {})[LAYOUT] == was[LAYOUT] and was[LAYOUT] ~= nil and vh.store.get("status.before") == nil, vh.json.encode(vh.store.get("status.cfg.before") or {}))
  turn(false) vh.store.set("status.before", {[WIDGET] = "kept"}) turn(true)      -- the game ended without a goodbye
  T.ok("the next start knows it, also as 1.0.0 kept it", T.need("before")[WIDGET] == "kept" and vh.store.get("status.before") == nil and (vh.store.get("status.cfg.before") or {})[WIDGET] == "kept", tostring(T.need("before")[WIDGET]))      -- L6-24
  T.need("before")[WIDGET] = was[WIDGET] vh.store.set("status.cfg.before", T.need("before"))
end)
