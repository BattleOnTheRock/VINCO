-- Police Supremacy, between the call and the patrol car. VINCO (PolyForm Noncommercial 1.0.0), own work.
--   the way here   a witness got through: the stars come when the police do. How long that takes says the street at the moment of the call:
--                  many people about means a busy quarter with patrols near, an empty road means a long way. Two stars are quicker, the night
--                  is slower. Far away by then, and no officer saw you: no stars, but the matter is written down all the same
--   the talk       within six metres of the witness you can talk instead of paying: ask, pay, or tell them what they did not see. Their call
--                  waits meanwhile, fifteen seconds at most. Nobody can be asked twice
--   a stolen car   is on the list of the police when its owner has noticed: after a minute or two when somebody watched you take it, else
--                  after four to nine minutes. Only then does an officer who passes know it
-- Everything here ends with a mission, a load, your death and the change of the one who is played: main.lua calls drop().
return function(vh, H, S)                         -- H: what main.lua lends
  local C = {}
  local n, cfg, log = H.n, H.cfg, H.log
  local AWAY, REACH, PAUSE, ASKED = 250, 6, 15000, 5000      -- metres from the place; metres to the witness; ms a talk may take; ms a no costs
  local LIST = 8                                  -- so many stolen cars are kept in mind
  local name = 50                                 -- what the streets think of you, 0 to 100 (event "reputation")
  vh.on("reputation", function(_, v) if type(v) == "table" then name = tonumber(v.value) or 50 end end)
  local function say(text) vh.notify("Police: " .. text) end

  -- ---------------------------------------------------------------- the way here
  function C.seconds(level, people, hour, luck)    -- luck: 80 to 120
    local s = people >= 12 and 15 or people >= 4 and 30 or 60
    if level >= 2 then s = s * 0.6 end
    if hour < 5 then s = s * 1.3 end
    return s * luck / 100
  end
  function C.expect(level)
    local ms = math.floor(C.seconds(level, #vh.nearby_people(80, 32), S.hour(), math.random(80, 120)) * 1000)
    C.coming = {level = level, total = ms, till = vh.ticks() + ms, place = H.pos(H.me())}
    say("the call went through. They are about " .. math.max(5, math.floor(ms / 5000 + 0.5) * 5) .. " s away")
    log(string.format("the call went through, %d star(s) in %.0f s", level, ms / 1000))
  end
  function C.left(now) return C.coming and math.max(0, math.ceil((C.coming.till - now) / 1000)) or nil end
  function C.draw(now)                            -- every frame
    local c = C.coming
    if c then vh.task_line("arrival", {left = "The police are on their way", mid = C.left(now) .. " s", progress = math.max(0, math.min(1, (c.till - now) / c.total)), warn = true}) end
  end
  function C.tick(now, level)                     -- twice a second, before anybody asks about witnesses
    local c = C.coming
    if not c then return end
    if level > 0 then                             -- the game gave stars meanwhile: those count, and the call is behind them
      C.coming = nil
      log("stars came before the patrol did")
      H.charge()
      return true
    end
    local gone = H.dist(H.pos(H.me()), c.place) > AWAY
    if gone and H.officer(H.me(), 60, false, true) then c.seen = true end
    if now < c.till then return end
    C.coming = nil
    if not gone or c.seen then return H.arrive(c.level) end
    H.charge()
    log("the patrol came, and you were gone")
    say("they came and found nobody. What the caller said is written down")
  end

  -- ---------------------------------------------------------------- the talk with the witness
  local prompt, panel
  function C.close()                              -- the prompt and the talk go
    if prompt then vh.note_close(prompt) prompt = nil end
    if panel then vh.note_close(panel) panel = nil end
  end
  function C.drop() C.coming = nil C.close() end
  function C.chance() return math.max(0, math.min(95, math.floor(30 + name / 4 - (H.violent() and 30 or 0)))) end
  local function no(h, text)                      -- they go on with the call, and it is five seconds shorter
    h.asked_them = tostring(h.who)
    h.till = h.till - ASKED
    say(text)
  end
  local function talk()
    local h = H.held()
    if not h or h.talk or panel or not H.there(h.who) or H.dead(h.who) then return end
    if H.dist(H.pos(h.who), H.pos(H.me())) > REACH + 1 then return end
    local who, now = h.who, vh.ticks()
    local done = h.asked_them == tostring(who) and "They have made up their mind" or nil
    local short = (vh.cash() or 0) < H.hush and "You have no $" .. H.hush .. " on you" or nil
    panel = vh.talk{ped = who, name = "Witness", seconds = PAUSE // 1000, level = 2, urgent = true, text = "I saw that! I am calling the police right now.", options = {
      {id = "please", text = "Please, it was a mistake", why = done}, {id = "pay", text = "$" .. H.hush .. " and you saw nothing", why = short},
      {id = "threat", text = "You did not see anything. Clear?", why = done, danger = true}, {id = "leave", text = "Never mind"}},
      on_answer = function(id)
        panel = nil
        if H.held() ~= h or not h.talk or tostring(h.who) ~= tostring(who) then return end      -- the call is over, or it is another one by now
        local at = vh.ticks()
        h.till, h.talk = at + h.talk.rest, nil
        if id == "pay" then return H.pay() end
        if id == "please" then
          if math.random(100) <= C.chance() then say("the witness puts the phone away") return H.silence(at, "talked round") end
          return no(h, "the witness shakes their head and goes on with the call")
        elseif id == "threat" then
          S.deed("threat", {points = -2, seen = "witness"})
          if math.random(100) <= 60 then return H.silence(at, "threatened") end
          return no(h, "the witness is not afraid of you")
        end
      end}
    if not panel then return end
    h.talk = {since = now, rest = math.max(0, h.till - now)}
    if not H.carOf(who) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", who) then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", who, H.me(), PAUSE, 0.0, 0.0, 0.0) end
  end
  function C.face(who)                            -- this one is calling now
    C.close()
    prompt = vh.prompt{text = "Talk to the witness", entity = who, radius = REACH, on_use = talk}
  end
  function C.wait(h, now)                         -- the call waits while you talk
    if not h.talk then return end
    if now - h.talk.since < PAUSE then h.till = now + h.talk.rest return end
    h.talk = nil
    if panel then vh.note_close(panel) panel = nil end
  end

  -- ---------------------------------------------------------------- stolen cars
  local list, nextLook = {}, 0                    -- {key, car, due, known, told}, the oldest first
  C.list = list
  local function entry(car) local key = tostring(car) for _, s in ipairs(list) do if s.key == key then return s end end end
  function C.forget() for i = #list, 1, -1 do list[i] = nil end nextLook = 0 end
  local function watched()                        -- somebody within 40 m looks on
    local at = H.pos(H.me())
    for _, group in ipairs({H.people(), H.cops()}) do
      for _, p in ipairs(group) do
        if H.there(p) and not H.dead(p) and H.dist(H.pos(p), at) <= 40 and n("PED::IS_PED_HUMAN", p) and H.sees(p, H.me()) then return true end
      end
    end
    return false
  end
  function C.drives(now)                          -- once a second while you are about in the street
    if not cfg.later or now < nextLook then return end
    nextLook = now + 1000
    local car = H.carOf(H.me())
    if car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == H.me() and not entry(car) and n("VEHICLE::IS_VEHICLE_STOLEN", car) == true then
      local seen = watched()
      for i = #list, 1, -1 do if not H.there(list[i].car) then table.remove(list, i) end end
      while #list >= LIST do table.remove(list, 1) end
      list[#list + 1] = {key = tostring(car), car = car, due = now + (seen and math.random(60, 120) or math.random(240, 540)) * 1000}
      log(seen and "somebody watched you take the car: reported in a minute or two" or "nobody saw you take the car: that gives you some minutes")
    end
    for _, s in ipairs(list) do
      if not s.known and now >= s.due then s.known = true H.again() log("a stolen car is on the list now") end
      if s.known and not s.told and car and s.key == tostring(car) then s.told = true say("the car you drive is on the list now") end
    end
  end
  function C.reported(car)                        -- would an officer know it
    if not cfg.later then return true end
    local s = entry(car)
    return s ~= nil and s.known == true
  end
  return C
end
