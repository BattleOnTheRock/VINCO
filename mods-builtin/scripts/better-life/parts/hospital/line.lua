-- Hospital, the emergency line: an ambulance for you does not start in the same second. How long it takes depends on the hour, a storm, other
-- calls of the city and how bad it is, and it is said as it is. Meanwhile somebody stays on the line and tells you what to do now, by what
-- Injuries knows of your wounds: press on it, keep off the leg, sit down, keep warm, keep talking.
--   doing it helps   "aid_line" {id, what} for Injuries (it bleeds less) and Bleeding out (more time), and the medics find you 5 % better for each
--   nothing is asked while you drive or are after something else; "I cannot" and no answer are fine: after two of those it only stays with you
-- Hears "storm_state", "incident_state" and "service_state" (who else needs one). The part's switch "Somebody stays on the line" is for all of it.
return function(vh, H)
  local S, n = H.S, H.n
  local L = {}
  local HOLD, GAIN, STEPS = 8, 0.05, 4           -- seconds to keep still; share of the health for each; the most of them that count
  local SAY, FIRST, BETWEEN = 25, 2500, 5000     -- seconds for an answer; ms to the first question and between two
  local WAY = 35                                 -- seconds the way itself takes, about
  local storm, others, body = nil, {}, nil
  vh.on("storm_state", function(_, v) if type(v) == "table" then storm = v.state == "on" and vh.ticks() or nil end end)
  vh.on("incident_state", function(_, v)
    if type(v) ~= "table" or v.id == nil then return end
    others[tostring(v.id)] = (v.state == "open" or v.state == "safe") and (tonumber(v.hurt) or 0) > 0 and vh.ticks() or nil
  end)
  vh.on("wounds", function(_, v) if type(v) == "table" then body = {at = vh.ticks(), count = tonumber(v.count) or 0, bleed = tonumber(v.bleed) or 0, leg = v.leg == true, arm = (tonumber(v.arm) or 0) > 0, dizzy = v.dizzy == true, kind = v.kind} end end)
  local function known() return body and vh.ticks() - body.at < 8000 and body or nil end

  -- How long until one starts, and why. Whoever is badly hurt goes before the others.
  function L.wait(c)
    local hour, seconds, why = S.hour(), 8, nil
    local rush = hour >= 7 and hour < 9 or hour >= 16 and hour < 18
    if rush then seconds, why = 18, "The roads are full at this hour." end
    if hour >= 22 or hour < 6 then seconds, why = 15, "At night only a few of them are on duty." end
    local busy = 0
    for id, at in pairs(others) do
      if vh.ticks() - at > 10000 then others[id] = nil elseif id ~= tostring(c.incident) then busy = busy + 1 end
    end
    if busy > 0 then seconds, why = seconds + 10 * math.min(2, busy), "They are needed somewhere else as well." end
    if storm and vh.ticks() - storm < 3600000 then seconds, why = seconds + 15, "The storm holds them up." end
    local b = known()
    local bad = c.lying or c.hurt >= 60 or b and b.bleed >= 1
    if bad then seconds = seconds * 0.4 end
    return math.floor(math.min(45, seconds)), why, bad and true or false
  end
  local function about(seconds)
    return seconds <= 45 and "in less than a minute" or seconds <= 65 and "in about a minute" or "in a minute or two"
  end

  -- What to do now, in its order: {id, text, yes, hold = seconds of keeping still, done = what is said then}
  local TALK = {{"Stay with me and keep talking. What is the first thing you will do when this is over?", "Eat something proper.", "Sleep for a week."},
    {"Do not hang up, talk to me. Is anybody with you?", "I am alone here.", "Somebody is around."},
    {"Keep your eyes open and tell me where you are.", "By the side of a road.", "I can see some houses."}}
  local function steps(c)
    local b, list = known(), {}
    local blood = b and b.bleed > 0 or not b and c.hurt >= 45
    local function put(id, text, yes, hold, done) list[#list + 1] = {id = id, text = text, yes = yes, hold = hold, done = done} end
    if blood then put("press", "You are losing blood. Press your hand on it, hard, and keep it there. Do not lift it to look.", "I press on it.", HOLD, "Good. Do not let go of it.") end
    if b and b.leg then put("still", "Do not walk on that leg, and do not try to straighten it. Stay where you are.", "I stay where I am.", HOLD, "Good. Leave it as it lies.")
    elseif b and b.dizzy then put("sit", "You sound dizzy. Sit down before you fall, and keep your head still.", "I keep still.", HOLD, "Good. No sudden moves now.")
    elseif c.hurt >= 60 and not c.lying then put("sit", "Lie down if you can, before you fall. If it helps, put your legs up on something.", "I keep still.", HOLD, "Good. Stay down.") end
    put("warm", "You lose warmth now, even on a warm day. Close your jacket, and get off the cold ground if you can.", "I keep warm.", nil, nil)
    local t = TALK[S.minute() % #TALK + 1]
    list[#list + 1] = {id = "talk", text = t[1], yes = t[2], no = t[3], both = true}
    if not blood and c.hurt < 45 then list[#list + 1] = {id = "food", text = "Do not eat or drink anything until they have seen you. Not even water, if you can wait.", yes = "I will wait."} end
    return list
  end

  local function still(p) return (n("ENTITY::GET_ENTITY_SPEED", p) or 0) < 0.5 end
  local function done(c, s)
    local q = c.line
    q.did[#q.did + 1] = s.id
    q.hold, q.next = nil, vh.ticks() + BETWEEN
    H.log("on the line: " .. s.id .. " done")
    vh.emit("aid_line", {id = c.id, what = s.id})
  end
  local function ask(c, now)
    local q = c.line
    local s = q.list[1]
    local before = q.told and "" or q.opening .. " "
    if q.last then before = before .. q.last .. " " end
    q.panel = vh.talk{urgent = true, name = "Emergency line", level = 4, seconds = SAY, text = before .. s.text,
      options = {{id = "yes", text = s.yes}, {id = "no", text = s.no or "I cannot."}}, on_answer = function(id)
        if c.line ~= q or q.over then return end
        q.panel = nil
        table.remove(q.list, 1)
        q.last, q.next = nil, vh.ticks() + BETWEEN
        if not id then
          q.silent = q.silent + 1
          if q.silent >= 2 then q.list = {} H.log("on the line: no answer twice, it only stays with you") end
          return
        end
        if id == "yes" and s.hold then q.hold = {s = s, left = s.hold, till = vh.ticks() + 40000}
        elseif id == "yes" or s.both then done(c, s) end
      end}
    if q.panel then q.told = true else q.next = now + 3000 end      -- something else is on the screen
  end

  -- start(): sends the ambulance. Called at once when the line is off.
  function L.begin(c, start)
    if not H.cfg.line then return start() end
    local seconds, why, first = L.wait(c)
    local q = {did = {}, silent = 0, since = vh.ticks(), start = vh.ticks() + seconds * 1000, go = start, next = vh.ticks() + FIRST, due = vh.ticks() + (seconds + WAY + 25) * 1000}
    q.said = about(seconds + WAY)
    q.opening = "An ambulance is with you " .. q.said .. "." .. (first and " You go before the others." or "") .. (why and " " .. why or "") .. " I stay on the line."
    if c.who == "player" and not c.lying then q.list = steps(c) else q.list = {} end      -- who lies there unconscious does not phone: somebody else has called
    c.line = q
    H.log(string.format("the ambulance starts in %d s, said: %s%s", seconds, q.said, why and ", " .. why or ""))
    return q.said .. (why and ". " .. why or "")
  end
  function L.step(c, now, dt)                    -- four times a second while it has not come; -> what the line at the top says, a share
    local q = c.line
    if not q or q.over then return end
    if q.go and now >= q.start then local go = q.go q.go = nil go() end
    local p = H.me()
    if not p or c.who ~= "player" then return q.go and "It comes " .. q.said or nil end
    if not q.late and now > q.due then
      q.late = true
      vh.notify("Emergency line: they are held up on the way. They are still coming to you")
    end
    local car = S.car(p)
    if q.hold then
      local h = q.hold
      if still(p) then h.left = h.left - dt else h.left = h.s.hold end
      if h.left <= 0 then q.last = h.s.done done(c, h.s)
      elseif now > h.till then q.hold, q.next = nil, now + BETWEEN
      else return h.s.id == "press" and "Press on it and keep still" or "Keep still", 1 - h.left / h.s.hold end
    elseif not q.panel and q.list[1] and now >= q.next and not (car and not still(p)) and S.free() ~= false then ask(c, now) end
    return q.go and "It comes " .. q.said or nil
  end
  function L.gain(c) return c.line and math.min(STEPS, #c.line.did) * GAIN or 0 end      -- what the medics find better
  function L.close(c)
    local q = c.line
    if not q or q.over then return end
    q.over, q.go = true, nil
    if q.panel then vh.note_close(q.panel) q.panel = nil end
  end
  function L.forget() others = {} storm = nil body = nil end
  return L
end
