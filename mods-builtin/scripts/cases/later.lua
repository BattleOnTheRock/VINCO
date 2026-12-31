-- Cases, how it went on: an end can have a line "later: rosa, 3 days, What she says." When the days are over and it suits, she comes up to
-- you in the street, or calls when nobody can come. Whoever took money to keep quiet can still tell the police then.
-- H: tr(id, text), log(...), sooner(minutes), on() is it wanted, busy() a case is running.
return function(vh, S, M, H)
  local L = {}
  local list = vh.store.get("later", {})           -- {id, label, name, look, text, places = {gap = name}, day, bought, misled}
  if type(list) ~= "table" then list = {} end
  local visit                                      -- {q, o, since, asking}
  local function n(name, ...) return vh.native(name, ...) end
  local function save() vh.store.set("later", list) end
  function L.list() return list end
  function L.visit() return visit end
  function L.note(id, story, step, places)         -- a case is over: somebody of it will turn up
    local l = step.later
    if not l then return end
    local p = story.people[l.who]
    local gaps = {}
    for gap in l.text:gmatch("{([%w_]+)}") do gaps[gap] = places and places[gap] and places[gap].name or nil end
    for i = #list, 1, -1 do if list[i].id == id then table.remove(list, i) end end
    list[#list + 1] = {id = id, label = step.label, name = p.name, look = p.look, text = l.text, places = gaps, day = S.day() + l.days, bought = step.pay ~= nil and (step.deed or 0) < 0 or nil, good = (step.deed or 0) > 0 or nil}
    local o = list[#list]
    if o.bought and not (story.suspects or {})[l.who] then o.bought, o.misled = nil, #(story.suspects or {}) > 0 or nil end      -- not the one who paid you: the one you kept it from
    while #list > 6 do table.remove(list, 1) end
    save()
    H.log("%s turns up again on day %d", l.who, list[#list].day)
  end
  function L.due() for i, o in ipairs(list) do if type(o) == "table" and S.day() >= (tonumber(o.day) or 0) then return o, i end end end
  local function text(o) return (H.tr(o.id, o.text):gsub("{([%w_]+)}", function(k) return type(o.places) == "table" and o.places[k] or k end)) end
  local function finish(why, how)
    local v = visit
    visit = nil
    if v and v.asking then vh.note_close(v.asking) end
    local killed = v and v.q and not S.alive(v.q.ped) and S.byYou(v.q.ped)
    if v and v.q then v.q.gone = nil; S.leave(v.q, why, how) end
    if v and why ~= "said" and why ~= "by phone" and not killed then      -- nothing was said yet: they try it again tomorrow
      v.o.day = S.day() + 1
      list[#list + 1] = v.o
      save()
    end
    if v then H.log("later: %s: %s", v.o.id, why) end
  end
  local function answered(o, id)
    if id == "tell" then
      S.deed("case", {points = 2})
      vh.note{kind = "info", title = H.tr(o.id, o.name), text = "Then that is how it is. I would have done the same, I think.", seconds = 10}
    elseif id == "sorry" then
      S.deed("case", {points = 1})
      vh.note{kind = "info", title = H.tr(o.id, o.name), text = "You could have said so then. But thank you for saying it now.", seconds = 10}
    elseif id == "good" and o.good then
      H.sooner(30)
      vh.note{kind = "info", title = H.tr(o.id, o.name), text = "I know somebody who could use your help. They will get in touch.", seconds = 10}
    end
    H.log("later: %s: answer %s", o.id, tostring(id))
  end
  local function speak()
    local v = visit
    local options = {{id = "good", text = "Good to see you"}, {id = "no", text = "I have no time"}}
    if v.o.bought then options = {{id = "good", text = "I have said nothing"}, {id = "tell", text = "I am going to the police after all"}}
    elseif v.o.misled then options = {{id = "sorry", text = "I should have told you"}, {id = "no", text = "I have no time"}} end
    v.asking = vh.talk{ped = v.q and v.q.ped or nil, name = H.tr(v.o.id, v.o.name), text = text(v.o), options = options, seconds = 45, on_answer = function(id)
      if visit ~= v then return end
      v.asking = nil
      answered(v.o, id)
      finish("said")
    end}
    if not v.asking then finish("no room for a talk") end
  end
  local function call(o)                           -- nobody can come: by phone
    vh.call{name = H.tr(o.id, o.name), text = text(o), yes = o.misled and "I should have told you" or "Good to hear from you", no = "Hang up", seconds = 30, on_answer = function(a) if a == "yes" then answered(o, o.misled and "sorry" or "good") end end}
  end
  function L.come()                                -- the first one who is due; from a timer
    local o, i = L.due()
    if not o then return false end
    table.remove(list, i)
    save()
    S.called()
    local me = S.me()
    local here = S.pos(me)
    if S.car(me) then call(o) return true end
    local at
    for k = 1, 8 do                                -- 30 to 55 metres off, beside a road, not before your eyes
      local a, d = math.random() * 6.28, 30 + k * 3
      local r, deg = vh.road_near({x = here.x + math.sin(a) * d, y = here.y + math.cos(a) * d, z = here.z})
      local p = r and S.beside(r, nil, deg, 6.5)
      if p and S.far(p, here) > 22 and S.far(p, here) < 75 and math.abs(p.z - here.z) < 8 and not S.seen(p) then at = p break end
    end
    local looks = o.look == "passer" and S.passer() or M.LOOKS[o.look] and M.LOOKS[o.look][1] and M.LOOKS[o.look] or M.LOOKS.man
    local q, why
    if at then q, why = S.person{model = looks, at = at, name = H.tr(o.id, o.name), gone = function() if visit and visit.o == o then visit.q = nil; finish("gone") end end} end
    if not q then H.log("later: %s calls (%s)", o.id, at and why or "no place") call(o) return true end
    visit = {q = q, o = o, since = vh.ticks(), taskAt = -1e9}
    H.log("later: %s comes, %.0f m", o.id, S.far(at, here))
    return true
  end
  function L.tick(me, now)                         -- twice a second
    local v = visit
    if not v or v.asking then return end
    if not v.q or not S.alive(v.q.ped) then return finish("gone") end
    if S.car(me) or not S.free() or now - v.since > 90000 then
      local o = v.o
      local free = S.free()
      finish(free and "by phone" or "did not reach you")
      if free then call(o) end
      return
    end
    local d = S.far(S.pos(me), S.pos(v.q.ped))
    if d < 3.5 then
      S.still(v.q.ped)
      n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", v.q.ped, me, 1500, 0.0, 0.0, 0.0)
      return speak()
    end
    if now - v.taskAt > 4000 then v.taskAt = now; n("TASK::TASK_GO_TO_ENTITY", v.q.ped, me, -1, 2.0, 1.4) end
  end
  function L.stop(why, how) if visit then finish(why, how) end end
  function L.set(l) list = l; save() end           -- for the tests
  return L
end
