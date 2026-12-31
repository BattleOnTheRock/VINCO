-- Plays a written conversation step by step. Plain Lua for any mod of this menu: copy this file into your mod's folder and
--   local play = load(vh.read_file("dialogue.lua"), "=dialogue")()(vh)
--   local talk, why = play{ped = someone, name = "Rosa", steps = {...}, on_over = function(how, choice) ... end}
-- (permissions = natives, files). VINCO, PolyForm Noncommercial 1.0.0. What a step can have, all of it optional:
--   who      "them" (the default), "you", or a name from people = {boss = ped}
--   text     what is said, on the panel beside that person. This is where new sentences go
--   say      a line of the game's own voice that goes with it (vh.say: "greet_friendly", "thanks", "insult" ...)
--   gesture  turn, wait, come, hands_up, cheer, phone, arms, leave or flee; not for "you"
--   wait     milliseconds: how long the text stands, or a pause without a text
--   choices  up to nine {text =, id =, go =, say =, right =, danger =, why =}: what the player can answer
--   label    a name for this step; go = "name" jumps to it, go = "end" ends the conversation. Works on a choice too
--   run      a function, called when the step begins; emit = "event" sends that event with {id, step}
-- The conversation is over once: on_over("done" | "closed" | "timeout" | "gone" | "scene" | "stopped" | "game", the last choice's id).
-- "game": a script of the game wants something of that person, and the panel made room for it.
-- Without a choice nothing was agreed: only "done" is a yes to anything. New sentences are never spoken, only shown.
local GESTURES = {cheer = 0x739EC644, phone = 0xA98783F1, arms = 0x240964F6}   -- the scenarios of ME > Emotes

return function(vh)
  local function n(name, ...) return vh.native(name, ...) end
  local function me() return n("PLAYER::PLAYER_PED_ID") end
  local function alive(p) return p and n("ENTITY::DOES_ENTITY_EXIST", p) and not n("ENTITY::IS_ENTITY_DEAD", p) end
  local open                                       -- the conversation that runs: one at a time

  local function check(d)                          -- what is wrong with it, or nil and where the labels are
    if type(d) ~= "table" or type(d.steps) ~= "table" or #d.steps == 0 then return "it needs steps" end
    if #d.steps > 200 then return "at most 200 steps" end
    local labels = {}
    for i, s in ipairs(d.steps) do
      if type(s) ~= "table" then return "step " .. i .. " is not a table" end
      if s.label ~= nil then
        if labels[s.label] or s.label == "end" then return "step " .. i .. ": the label " .. tostring(s.label) .. " is taken" end
        labels[s.label] = i
      end
    end
    local function goes(to) return to == nil or to == "end" or labels[to] ~= nil end
    for i, s in ipairs(d.steps) do
      local where = "step " .. i .. ": "
      if not goes(s.go) then return where .. "no step is called " .. tostring(s.go) end
      if s.text ~= nil and type(s.text) ~= "string" then return where .. "text is not a text" end
      if s.who ~= nil and s.who ~= "you" and s.who ~= "them" and not (d.people and d.people[s.who]) then return where .. "nobody is called " .. tostring(s.who) end
      if s.gesture ~= nil and not ({turn = 1, wait = 1, come = 1, hands_up = 1, leave = 1, flee = 1})[s.gesture] and not GESTURES[s.gesture] then
        return where .. "no gesture " .. tostring(s.gesture)
      end
      if s.choices ~= nil then
        if type(s.choices) ~= "table" or #s.choices < 1 or #s.choices > 9 then return where .. "one to nine choices" end
        for _, c in ipairs(s.choices) do
          if type(c) ~= "table" or type(c.text) ~= "string" or c.text == "" then return where .. "a choice without a text" end
          if not goes(c.go) then return where .. "no step is called " .. tostring(c.go) end
        end
      end
    end
    return nil, labels
  end
  local function hold(p, on)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, on)
    n("PED::SET_PED_KEEP_TASK", p, on)
  end
  local function games(p)                          -- somebody of the game's own story. Second: a script holds them or wants something of them just now
    if not vh.has("story_person") then return false end
    local is, how = vh.story_person(p)
    return is == true, how == "now"
  end
  local function back(p)                           -- to their own life
    if not alive(p) then return end
    if select(2, games(p)) then                    -- a script took them meanwhile: it says what they do
      if not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) then hold(p, false) end
      return
    end
    hold(p, false)
    n("TASK::CLEAR_PED_TASKS", p, false, false)
    n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
  end
  local function gesture(p, what)
    local you = me()
    if what == "turn" then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", p, you, 4000, 0.0, 0.0, 0.0)
    elseif what == "wait" then n("TASK::TASK_STAND_STILL", p, 60000)
    elseif what == "come" then n("TASK::TASK_GO_TO_ENTITY", p, you, -1, 1.5, 2.0)
    elseif what == "hands_up" then n("TASK::TASK_HANDS_UP", p, 6000, you, -1, 0)
    elseif what == "leave" then n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
    elseif what == "flee" then n("TASK::TASK_FLEE_PED", p, you, 0, 0)
    else n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", p, GESTURES[what], 0, true, 0, -1.0, false) end
  end

  local function over(t, how)
    if t.ended then return end
    t.ended = true
    if open == t then open = nil end
    if t.panel then vh.note_close(t.panel); t.panel = nil end
    local loaded = how == "loaded"                 -- a load, a death, the other one of the two: the numbers may be other people's now,
    if loaded then how = "gone" end                -- so nobody is given a task. Whoever asked hears "gone"
    for _, p in pairs(t.held) do
      if loaded then if alive(p) then hold(p, false) end
      elseif t.gone[tostring(p)] == "flee" and how ~= "stopped" then vh.after(15000, function() back(p) end)      -- stopped: no timer runs any more
      elseif alive(p) then
        if t.d.keep or t.gone[tostring(p)] then hold(p, false) else back(p) end
      end
    end
    if t.d.on_over then t.d.on_over(how, t.choice) end
  end
  local step
  local function jump(t, i, to)
    if to == "end" then return over(t, "done") end
    local next = to and t.labels[to] or i + 1
    vh.after(50, function() step(t, next) end)     -- never from inside a panel's answer, and a circle of steps does not hang the game
  end
  -- On, once the person has finished the line (or after four seconds at the latest: a voice must not hold up the story).
  local function finished(t, p, i, to, tries)
    if t.ended then return end
    if tries > 0 and alive(p) and vh.has("speaking") and vh.speaking(p) then
      return vh.after(250, function() finished(t, p, i, to, tries - 1) end)
    end
    jump(t, i, to)
  end
  step = function(t, i)
    if t.ended then return end
    local s = t.d.steps[i]
    if not s then return over(t, "done") end
    t.at = i
    if vh.has("mission") and vh.mission() == true and not t.d.in_mission then return over(t, "scene") end
    local you = s.who == "you"
    local p = you and me() or t.d.people and t.d.people[s.who] or t.d.ped
    if not alive(p) or not alive(me()) then return over(t, "gone") end
    if s.run then s.run() end
    if s.emit then vh.emit(s.emit, {id = t.d.id, step = s.label or i}) end
    if t.d.on_step then t.d.on_step(s.label or i) end
    if t.ended then return end                     -- one of these may have ended it
    if s.gesture and not you then
      if s.gesture == "leave" or s.gesture == "flee" then t.gone[tostring(p)] = s.gesture end
      gesture(p, s.gesture)
    end
    if s.say and vh.has("say") then vh.say(p, s.say) end
    if s.choices then
      local options = {}
      for k, c in ipairs(s.choices) do options[k] = {id = tostring(k), text = c.text, right = c.right, why = c.why, danger = c.danger} end
      t.panel = vh.talk{ped = p, name = s.name or t.d.name, text = s.text, level = s.level, options = options, seconds = s.wait and s.wait / 1000 or 0,
        on_answer = function(id, why)
          t.panel = nil
          if t.ended then return end
          local c = id and s.choices[tonumber(id)]
          if not c then return over(t, why or "closed") end
          t.choice = c.id or tonumber(id)
          if t.d.on_choice then t.d.on_choice(s.label or i, t.choice) end
          if c.say and vh.has("say") then
            vh.say(me(), c.say)
            return vh.after(500, function() finished(t, me(), i, c.go or s.go, 14) end)
          end
          jump(t, i, c.go or s.go)
        end}
    elseif s.text then
      t.panel = vh.talk{ped = p, name = you and "You" or s.name or t.d.name, text = s.text, level = not you and s.level or nil, seconds = s.wait and s.wait / 1000 or 0,
        on_answer = function(_, why)
          t.panel = nil
          if t.ended then return end
          if why ~= "read" and why ~= "timeout" then return over(t, why or "closed") end
          finished(t, p, i, s.go, 16)
        end}
    else
      return vh.after(math.max(50, math.min(60000, s.wait or (s.say and 700 or 50))), function() finished(t, p, i, s.go, s.say and 16 or 0) end)
    end
    if not t.panel then over(t, "closed") end      -- too many questions wait already
  end

  -- Starts it: a handle with :stop([how]) and :running(), or nil and why not.
  return function(d)
    local why, labels = check(d)
    if why then return nil, why end
    if open then return nil, "somebody is talking already" end
    if not vh.has("talk") then return nil, "this needs a newer menu" end
    if vh.has("mission") and vh.mission() == true and not d.in_mission then return nil, "a mission runs" end
    if not alive(d.ped) then return nil, "nobody to talk to" end
    local t = {d = d, labels = labels, held = {}, gone = {}, at = 0}
    open = t
    local function take(p)                         -- somebody of the game's own story keeps what they do
      if not alive(p) or n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) or games(p) then return end
      t.held[tostring(p)] = p
      hold(p, true)
      if not d.still then gesture(p, "turn") end
    end
    take(d.ped)
    for _, p in pairs(d.people or {}) do if p ~= d.ped then take(p) end end
    vh.after(100, function() step(t, 1) end)
    return {stop = function(_, how) over(t, how or "stopped") end, running = function() return not t.ended end}
  end
end
