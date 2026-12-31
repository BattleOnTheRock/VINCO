-- Outdoors, the hunting course of the rangers: six questions about animals and the woods, then three targets on a quiet field.
-- Passed, it tells "course_done" {id = "hunting"}. Gun permits has its own questions about guns; this one is about what you shoot at, and when not.
-- {question, {right, wrong, wrong}, what the ranger says to a wrong one}; they are mixed before they are shown.

return function(vh, H)
  local S, n, C = H.S, H.n, {}
  C.need, C.drawn, C.PRICE = 5, 6, 45
  C.QUESTIONS = {
    {"The wind blows from you to the deer. What does it know?", {"That you are here", "Nothing, as long as you are quiet", "Only that it will rain"}, "It smells you before it sees you. Walk round, then come against the wind."},
    {"A large cat steps out of the wood. Tawny, long tail. What is it?", {"A panther, and nobody shoots one", "A bobcat, in season", "A coyote, all year"}, "A bobcat has hardly a tail. There are few panthers left, and each one has a name with us."},
    {"You find tracks. Their edges are sharp, and a little water runs into them.", {"Fresh, it is not far", "From last week", "From a car"}, "Sharp edges and running water: minutes, not days."},
    {"It is the third duck today, and a fourth one flies up.", {"Three a day is the number. Let it go", "One more does not matter", "Give the fourth one to a friend"}, "The number is there so that there are ducks next year."},
    {"A tortoise sits in the middle of the path.", {"Leave it, and stay off its hole", "Take it home, it is slow", "Turn it round so that it goes back"}, "They are protected, and half the wood lives in their holes."},
    {"The deer stands in the field. Behind it runs the highway.", {"No shot, wait or go home", "Now, it stands so well", "Aim a little higher"}, "What is behind it counts more than what is in front. And sixty metres from any road."},
    {"You hit it, and it ran into the bushes.", {"Mark the place, wait, then follow it", "Look for another one", "Run after it and shout"}, "It is yours to look for now. If you cannot find it, ring us."},
    {"You shot one, and then you see that the season is over.", {"Ring the rangers yourself", "Bury it", "Quickly into the boot"}, "Who rings pays half. Who is found pays all of it, and I do not forget a face."},
    {"A heron stands in the reeds, a duck behind it.", {"No shot. The heron is protected", "The heron is in the way, first that one", "Both at once"}, "You answer for everything that you hit."},
    {"In the state park a boar runs across your way.", {"Watch it, nobody hunts in a park", "It is always open season for boars", "Only with a handgun"}, "In season, yes. In the park, never."},
  }
  local run                                      -- {ask, right, i, order} or {at, set, hits, shots, till}
  function C.running() return run end
  local function finish(ok, text)
    local r = run
    run = nil
    vh.task_line("outdoors-course")
    if r and r.set then S.strike(r.set) end
    if r and r.panel then vh.note_close(r.panel) end
    vh.note{kind = ok and "receipt" or "info", title = "Hunting course", text = text, seconds = 9}
    H.log("course: %s", text)
  end
  function C.why()
    if H.hunt.my().course then return "You have it already" end
    if run then return "It is running" end
    local me = S.me()
    local no = H.held(true)
    if no then return no end
    if S.car(me) then return "Get out of the vehicle first" end
  end
  local ask
  local function answer(id)
    local r = run
    if not r or not r.order then return end
    r.panel = nil
    if not id then return finish(false, "Broken off. What you paid still counts.") end
    local q = C.QUESTIONS[r.order[r.i]]
    if id == "1" then r.right = r.right + 1 else vh.notify("Ranger: " .. (vh.translate and vh.translate(q[3]) or q[3])) end
    r.i = r.i + 1
    if r.i <= #r.order then return vh.after(400, function() if run == r then ask() end end) end
    if r.right < C.need then return finish(false, "Not today: " .. r.right .. " of " .. #r.order .. ". Sleep on it and come back, it costs nothing more.") end
    H.hunt.my().theory = true
    H.hunt.save()
    finish(true, r.right .. " of " .. #r.order .. ". Now the field: three targets, on a quiet place away from roads and houses.")
  end
  function ask()
    local r = run
    local q = C.QUESTIONS[r.order[r.i]]
    local o, first = {}, (r.i * 7 + r.order[r.i]) % 3
    for k = 0, 2 do local i = (first + k) % 3 + 1 o[k + 1] = {id = tostring(i), text = q[2][i]} end
    r.panel = vh.talk{name = "Ranger Inez Calloway", text = q[1], right = r.i .. " / " .. #r.order, options = o, seconds = 90, on_answer = answer}
    if not r.panel then finish(false, "The phone is busy. Try it again.") end
  end
  function C.start()                             -- the questions
    local why = C.why()
    if why then return why end
    local my = H.hunt.my()
    if my.theory then return C.field() end
    if not my.paid then
      local sum = S.cost(C.PRICE)
      local ok, no = vh.cash_take(sum)
      if not ok then return tostring(no) end
      vh.emit("expense", {from = "outdoors", what = "The hunting course", sum = sum})
      H.receipts().bought("course", sum, "The hunting course", {})
      my.paid = true
      H.hunt.save()
    end
    local pool, order = {}, {}
    for i = 1, #C.QUESTIONS do pool[i] = i end
    for i = 1, C.drawn do order[i] = table.remove(pool, H.hunt.dice(#pool)) end
    run = {order = order, i = 1, right = 0}
    ask()
  end
  function C.placeWhy()
    local me = S.me()
    if not me then return H.held(true) end
    local p = S.pos(me)
    local at = H.range()
    if at and S.far(at, p) < 90 then return nil end      -- a real range may lie beside a road
    return H.hunt.place(p)
  end
  function C.field()                             -- three targets, six shots
    local why = C.why() or not H.hunt.my().theory and "The questions come first" or C.placeWhy()
    if why then return why end
    local me = S.me()
    local at, h = S.pos(me), n("ENTITY::GET_ENTITY_HEADING", me) or 0
    local r = {at = {x = at.x, y = at.y, z = at.z}, hits = 0, shots = 0, till = vh.ticks() + 300000, got = {}}
    run = r
    vh.after(0, function()
      local list = {}
      for i, d in ipairs({15, 22, 30}) do
        local a = h + (i - 2) * -0.2
        list[i] = {model = {"prop_am_display_target_deer_01a", "prop_am_range_target_01a"}, at = {x = at.x - math.sin(a) * d, y = at.y + math.cos(a) * d, z = at.z - 0.9}, heading = h}
      end
      local set = S.things(list)
      if run ~= r then return S.strike(set) end
      r.set = set and #set > 0 and set or nil
      H.log("course: %d targets stand", r.set and #r.set or 0)
      vh.note{kind = "info", title = "Hunting course", text = r.set and "Three targets ahead of you, six shots. Nobody in front of you, then one after the other." or "No targets could be put up. Three calm shots into the ground ahead, with nobody near.", seconds = 9}
    end)
  end
  local shotAt = -1e9
  function C.shot(now)                           -- five times a second
    local r, me = run, S.me()
    if not r or r.order then return end
    if not me or not S.alive(me) or vh.has("mission") and vh.mission() == true then return finish(false, "Broken off. The questions still count.") end
    if S.far(S.pos(me), r.at) > 40 or now > r.till then return finish(false, "Broken off. The questions still count.") end
    if n("PED::IS_PED_SHOOTING", me) == true and now - shotAt > 500 then
      shotAt = now
      local e = vh.aimed_entity(200)
      if e and n("ENTITY::IS_ENTITY_A_PED", e) == true then return finish(false, "You aimed at something alive. That was it for today.") end
      r.shots = r.shots + 1
      if not r.set then r.hits = r.hits + 1 end
    end
    for i, t in ipairs(r.set or {}) do
      if not r.got[i] and S.there(t) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", t, me, true, false) == true then r.got[i] = true r.hits = r.hits + 1 end
    end
    if r.hits >= 3 then
      local my = H.hunt.my()
      my.course, my.theory, my.paid = S.day(), nil, nil
      H.hunt.save()
      vh.emit("course_done", {from = "outdoors", id = "hunting", name = "Hunting course"})
      H.hunt.tell()
      vh.emit("diary_line", {from = "outdoors", text = "Passed the hunting course"})
      return finish(true, H.hunt.byLaw() and "Passed. Now apply for class J: app Gun permits." or "Passed. The card of the rangers is your licence.")
    end
    if r.shots >= 6 and now - shotAt > 1200 then return finish(false, r.hits .. " of 3. Breathe out before you press. Come back when you like.") end
    if now - (r.lineAt or -1e9) > 600 then r.lineAt = now vh.task_line("outdoors-course", {left = "Hunting course", mid = r.hits .. " of 3 hits", right = 6 - r.shots .. " shots left", progress = r.hits / 3}) end
  end
  function C.stop() if run then finish(false, "Broken off. What you paid still counts.") end end
  return C
end
