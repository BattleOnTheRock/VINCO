-- Police duty, calls that turn out differently (in testing). The radio always sounds the same, and most calls go as ever: they run, you catch them.
-- Now and then one does not. What it is, is thrown when the call begins and never changed because you play well or badly.
--   gives    they see you and give up at once
--   stops    they stand still for two seconds, and then they run after all
--   drops    they throw something away and run on. Pick it up: with it the charge stands, and nothing is left for the search
--   knife    nobody said so, but they hold a knife. A short warning first. Only when armed suspects are allowed
--   tired    after a car chase: out of the car and out of breath, they do not run
--   gone     nobody is there any more           alarm    it was a mistake; both are paid like a short patrol
-- When: only within sight and near, so that you see it. Never after hands up. None of them needs another person.
-- Not twice the same kind of call and not twice the same turn, one after the other: the last four are kept.
-- M.pick is words and numbers only, so that a test can run it a thousand times. The end: whatever ends the call ends the turn (it lies on the
-- call); what was thrown away has a key of its own and M.over(), called on the next call, after 90 s, when you go, and on a load.
return function(vh, H, S, U)
  local M = {}
  local cfg, n = H.cfg, H.n
  local FOOT = {{"gives", 12}, {"stops", 12}, {"drops", 12}, {"knife", 6}, {"gone", 6}, {"alarm", 6}}      -- in a hundred; the rest goes as ever
  local CAR = {{"tired", 30}}
  local SMALL = 60                                -- $ for a call without anybody
  local HOLD, KEEP, FAR = 2200, 90000, 120        -- ms they stand still; ms the thing lies there; metres
  local THING = {goods = "a bag with goods from the shop", tools = "a flat bar and a bent wire", wallet = "a wallet", phone = "a phone", nothing = "a jacket"}
  local last = vh.store.get("twists", {})         -- {{text, turn}, ...}, the latest first
  if type(last) ~= "table" then last = {} end
  for i = #last, 1, -1 do if type(last[i]) ~= "table" or type(last[i][1]) ~= "string" then table.remove(last, i) end end
  local thing                                     -- {at, prompt, since, kind}: what lies there
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: turn: " .. string.format(text, ...)) end

  -- list: FOOT or CAR; may(id): is it allowed; before: the turn of the last call; dice: 1 to 100. -> an id or nil
  function M.pick(list, may, before, dice)
    for _, t in ipairs(list) do
      if dice <= t[2] then return may(t[1]) and t[1] ~= before and t[1] or nil end
      dice = dice - t[2]
    end
  end
  M.FOOT, M.CAR = FOOT, CAR
  local function may(id)
    if not cfg.twists then return false end
    if id == "knife" then return cfg.twists_armed and cfg.armed > 0 end
    if id == "gone" or id == "alarm" then return cfg.twists_empty end
    return true
  end
  local function before() for _, l in ipairs(last) do if l[2] ~= "" then return l[2] end end end      -- the latest turn, however many ordinary calls ago
  function M.kind(list)                           -- one of them, but not the one from before
    local k = list[math.random(#list)]
    if cfg.twists and #list > 1 and last[1] and last[1][1] == k.text then
      local rest = {}
      for _, o in ipairs(list) do if o ~= k then rest[#rest + 1] = o end end
      k = rest[math.random(#rest)]
    end
    return k
  end
  function M.roll(kind, car)                      -- once for each call. Somebody armed fights: that is turn enough
    local id = not kind.armed and M.pick(car and CAR or FOOT, may, before(), math.random(100)) or nil
    if kind.warrant and id == "alarm" then id = nil end      -- a warrant is no mistake of the caller
    table.insert(last, 1, {kind.text, id or ""})
    while #last > 4 do table.remove(last) end
    vh.store.set("twists", last)
    log("%s", id or "none")
    return id
  end

  -- ---------------------------------------------------------------- nobody there: a marker, one key, one word. It counts as a calm call (U.case)
  function M.empty(kind, id, spot, text)
    local c = {kind = {id = "visit", text = kind.text}, at = {x = spot.x, y = spot.y, z = spot.z}, people = {}, of = {}, since = vh.ticks()}
    U.case = c
    H.arc.told({what = kind}, "off")
    c.mark = vh.marker_add(c.at, "objective")
    if c.mark then vh.marker_colour(c.mark, "red") vh.marker_name(c.mark, "Suspect") end
    c.prompt = vh.prompt{text = "Look around", at = c.at, radius = 9, on_use = function()
      if U.case ~= c or c.looked then return end
      c.looked = true
      if c.prompt then vh.note_close(c.prompt) c.prompt = nil end
      say("you look around and ask")
      vh.after(2500, function()
        if U.case ~= c then return end
        local paid = U.judged(nil, SMALL, id == "gone" and "nobody is here any more. The others will keep their eyes open" or "it was a mistake. Everything is where it should be, and they are sorry")
        H.book.add(kind.text, id, paid)
        U.over(id)
      end)
    end}
    if not c.prompt then U.over("no key") return false end
    vh.notify("Dispatch: " .. kind.text .. ", " .. text .. " - marked on the map")
    return true
  end

  -- ---------------------------------------------------------------- what was thrown away
  function M.over(why)
    local t = thing
    if not t then return end
    thing = nil
    if t.prompt then vh.note_close(t.prompt) end
    log("what lay there: %s", why)
  end
  local function drop(c, s)
    M.over("another one")
    local p, id = S.pos(s), nil
    local has = c.kind.has or {"nothing"}
    id = has[math.random(#has)]
    c.kind.has = {"nothing"}
    local t = {at = {x = p.x, y = p.y, z = p.z}, since = vh.ticks(), kind = c.kind}
    t.prompt = vh.prompt{text = "Pick up what they threw away", at = t.at, radius = 2.5, on_use = function()
      if thing ~= t then return end
      M.over("picked up")
      if id ~= "nothing" then t.kind.proof = true U.standing(1) end
      say("you pick up " .. (THING[id] or THING.nothing))
    end}
    if t.prompt then thing = t end
    say("they throw something away and run on")
  end

  -- ---------------------------------------------------------------- on the way: main.lua asks four times a second while they run
  function M.tick(c, s, me, d, now)               -- true: main.lua leaves them alone this time
    if c.standsTill then                          -- they stand there and think about it
      if now < c.standsTill then return false end
      c.standsTill = nil
      local text
      if c.pulls then
        c.pulls = nil
        c.kind.armed, c.kind.act, c.kind.pay = "weapon_knife", "threat", c.kind.pay + 150
        vh.give_weapon(s, "weapon_knife")
      else text = "they run after all" end
      H.flee(s, me, text)
      return false
    end
    if not c.turn or d > 25 or n("ENTITY::IS_ENTITY_ON_SCREEN", s) ~= true then return false end
    local id = c.turn
    if id == "gives" then c.turn = nil H.up(s, me, now, "they see you and give up. Walk up to cuff them") return true end
    if d > 18 then return false end
    c.turn = nil
    if id == "drops" then drop(c, s) return false end
    if id == "stops" or id == "knife" then
      c.standsTill, c.pulls = now + (id == "knife" and 1500 or HOLD), id == "knife" or nil
      n("TASK::CLEAR_PED_TASKS", s, true, false)
      n("TASK::TASK_STAND_STILL", s, HOLD + 1000)
      n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", s, me, 1500, 0.0, 0.0, 0.0)
      say(id == "knife" and "watch out, they have a knife" or "they stop and look at you")
    end
    return false
  end
  function M.out(c, s, me, now)                   -- after a car chase, out of the car. true: they do not run
    if c.turn ~= "tired" then return false end
    c.turn = nil
    H.up(s, me, now, "they are out of the car and out of breath. Hands up. Walk up to cuff them")
    return true
  end
  function M.look(now)                            -- once a second
    if not thing then return end
    local me = S.me()
    if not me or now - thing.since > KEEP or S.far(S.pos(me), thing.at) > FAR then M.over("left there") end
  end
  return M
end
