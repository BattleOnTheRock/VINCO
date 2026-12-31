-- Police Supremacy, you in cuffs (in testing): while the car is on its way the officer beside you asks what happened. At most two questions, and
-- no answer is saying nothing. It is only about the fine of this arrest; other matters are the detective's (detective.lua).
--   say how it was   a fifth less                        say nothing   nothing changes, and once more, in the car, they ask again
--   a story          a third holds, a quarter less; else a quarter more. Whoever was shot down or held down is believed less
--   a lawyer         nobody asks you any more, here or in the car. A tenth less when they sit at the station with you
-- When: City services has said "cuffed" for three seconds (event "own_arrest_state"), and the second time "riding". What ends the arrest ends
-- the question: C.over(why) is the only way out. Your controls are never touched, and running stays possible as ever.
return function(vh, H)                            -- H: cfg, log(text), scene() -> the arrest that runs {sum, state} or nil, how() -> "given", "held" or "shot"
  local C = {}
  C.PART = {talk = 0.8, story = 0.75, broken = 1.25, lawyer = 0.9}
  local FIRST, SECOND = 3000, 15000              -- ms in cuffs; ms in the car
  local at                                       -- {scene, since, asked, state, panel, done}
  function C.over(why)
    local v = at
    if not v then return end
    at = nil
    if v.panel then vh.note_close(v.panel) end
    H.log("in cuffs: over, " .. why .. (v.said and ", you said: " .. v.said or ""))
  end
  function C.holds(how, dice) return dice <= (how == "given" and 35 or 15) end      -- does a story hold
  local function change(v, part, text)
    local s = v.scene
    local sum = math.floor((s.sum or 0) * part)
    if (s.sum or 0) > 0 then vh.notify("Police: " .. text .. ". The fine is $" .. sum .. " instead of $" .. s.sum) else vh.notify("Police: " .. text) end
    s.sum = sum
  end
  local function answer(v, id)
    v.said = id or "nothing"
    if id == "talk" then v.done = true change(v, C.PART.talk, "thank you. That makes it shorter for all of us")
    elseif id == "lawyer" then v.done = true change(v, C.PART.lawyer, "then we wait for the lawyer. Nobody asks you anything now")
    elseif id == "story" then
      v.done = true
      if C.holds(H.how(), math.random(100)) then change(v, C.PART.story, "that could be so. I write it down like this")
      else change(v, C.PART.broken, "that does not fit with what we saw") end
    elseif v.asked < 2 then vh.notify("Police: as you like. That is your right")
    else v.done = true end
  end
  local function ask(v)
    v.asked = v.asked + 1
    v.panel = vh.talk{urgent = true, name = "An officer", side = "You are in cuffs", text = v.asked == 1 and "It takes a while until the car is here. Do you want to tell me what happened?" or "Last chance before we are there. Is there something you want to say?", seconds = 25, options = {
      {id = "talk", text = "Say how it was"}, {id = "silent", text = "Say nothing"}, {id = "lawyer", text = "I want a lawyer"}, {id = "story", text = "Tell a story", danger = true}}, on_answer = function(id)
      v.panel = nil
      if at == v and H.scene() == v.scene then answer(v, id) end
    end}
    if not v.panel then v.done = true end
  end
  function C.tick(now)                            -- once a second
    local s = H.scene()
    if at and at.scene ~= s then C.over("the arrest is over") end
    if not s or not H.cfg.incuffs or vh.paused() then return end
    if not at then
      if s.state ~= "cuffed" then return end
      at = {scene = s, since = now, asked = 0, state = "cuffed"}
    end
    local v = at
    if v.done or v.panel then return end
    if s.state ~= v.state then v.state, v.since = s.state, now end
    if v.asked == 0 and s.state == "cuffed" and now - v.since > FIRST or v.asked == 1 and s.state == "riding" and now - v.since > SECOND then ask(v) end
  end
  return C
end
