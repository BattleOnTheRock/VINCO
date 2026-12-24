-- People who come back. Part of Street life (main.lua loads it).
-- Whom you helped looks for you one or two game days later: with a present, with a request, or with work. Whom you caught comes back
-- as well, angry or sorry. The look is kept (the model), so it is somebody you know. They come on foot, one at a time, never
-- during a mission, and only when nobody of another mod came in the last ten minutes. Walking away costs nothing.
return function(H)
  local vh, S, n = H.vh, H.S, H.n
  local B = {}
  local list = vh.store.get("back", {})          -- {key = "0x..", day, good, kind, tries}
  if type(list) ~= "table" then list = {} end
  local who                                      -- the one who is here now: {q, e, asked}
  local function save() vh.store.set("back", list) end
  local GOOD = {wallet = true, faint = true, tourist = true, hungry = true, dog = true, drunk = true, lost = true, key = true}

  function B.remember(key, good, kind)
    if not H.cfg().back or not key or key == "0x0" or math.random(100) > 60 then return end
    for _, e in ipairs(list) do if e.key == key then return end end      -- two with the same look would be one too many
    list[#list + 1] = {key = key, day = S.day() + math.random(1, 2), good = good, kind = kind}
    while #list > 6 do table.remove(list, 1) end
    save()
    vh.log(string.format("street-life: somebody will come back (%s, %s), day %d", kind, good and "helped" or "caught", list[#list].day))
  end
  function B.after(ev, deed)                     -- an event ended
    if ev.back then return B.remember(ev.back.key, false, ev.kind) end
    if deed and deed >= 5 and GOOD[ev.kind] and H.alive(ev.people[1]) then B.remember(S.keep(ev.people[1]), true, ev.kind) end
  end
  function B.count() return #list end
  local function forget(e) for i = #list, 1, -1 do if list[i] == e then table.remove(list, i) end end save() end

  local function leave(why, how)
    if not who then return end
    local w = who
    who = nil
    if w.panel then vh.note_close(w.panel) end
    if w.mark then vh.marker_remove(w.mark) end
    if how ~= "gone" then S.leave(w.q, why, how) end
  end
  local function spot(here)                      -- where somebody else stands now, out of sight: there is ground to stand on
    for _, p in ipairs(vh.nearby_people(70, 24)) do
      local at = H.pos(p)
      if S.far(at, here) > 18 and not S.car(p) and not S.seen(at) then return {x = at.x + 1, y = at.y, z = at.z} end
    end
    if not vh.has("road_near") then return nil end
    for i = 0, 5 do
      local a = i * math.pi / 3
      local at = vh.road_near({x = here.x + math.cos(a) * 45, y = here.y + math.sin(a) * 45, z = here.z})
      if at and S.far(at, here) > 20 and S.far(at, here) < 80 and math.abs(at.z - here.z) < 8 and not S.seen(at) then return at end
    end
  end
  local function come(e)
    local here = H.pos(S.me())
    local at = spot(here)
    if not at then return false, "no place out of sight" end
    local w = {e = e}
    local q, why = S.person{model = e.key, at = at, name = "Somebody you know", stay = 150000, gone = function(reason)
      if who == w then leave(reason, "gone") end
    end}
    if not q then
      if why == "model" then forget(e) end       -- this game no longer has that look
      return false, why
    end
    w.q, who = q, w
    w.mark = vh.marker_add_for(q.ped, "friendly")
    if w.mark and vh.has("marker_colour") then vh.marker_colour(w.mark, e.good and "green" or "yellow") end
    w.way = e.way or math.random(3)
    e.tries = (e.tries or 0) + 1
    if e.tries >= 2 then forget(e) else e.day = S.day() + 1; save() end      -- missed once, they try once more
    vh.notify(e.good and "Somebody you helped is looking for you" or "Somebody you caught is looking for you")
    vh.log("street-life: " .. (e.good and "helped" or "caught") .. " person is back (" .. e.kind .. ")")
    return true
  end

  local function over(w, text, how) forget(w.e); leave("done", how); if text then vh.notify(text) end end
  local function pay(w, sum, what)
    sum = S.wage(sum)
    local ok, why = vh.cash_add(math.max(1, math.min(5000, sum)))
    if ok then H.income(what, sum, "prize") end
    return ok, why, sum
  end
  local function fight(w)                        -- your choice: it comes to blows
    local ped = w.q.ped
    n("TASK::TASK_COMBAT_PED", ped, S.me(), 0, 2, 0, 0)
    w.fight = vh.ticks() + 30000
    forget(w.e)
    vh.notify("They swing at you")
  end
  local function talk(w)
    local spec = {ped = w.q.ped, seconds = 30}
    if w.e.good then
      spec.name = "Somebody you helped"
      if w.way == 1 then
        local sum = math.random(50, 200)
        spec.text = "\"There you are! I never thanked you properly. This is for you.\""
        spec.options = {{id = "take", text = "Take it", right = "$" .. sum}, {id = "keep", text = "Keep it, I'm fine"}}
        spec.on_answer = function(id)
          if id == "take" then
            local ok, why, got = pay(w, sum, "a present")
            over(w, ok and "$" .. got .. " from somebody who did not forget you" or "Your pockets are full: " .. tostring(why))
          elseif id == "keep" then S.deed("modest", {points = 2, seen = "witness"}); over(w, "They will tell others about you")
          else over(w) end
        end
      else
        local work = w.way == 3
        spec.text = work and "\"My boss needs somebody he can trust. One parcel, good money.\"" or "\"You helped me once. My sister needs this today, and I can't walk.\""
        spec.options = {{id = "yes", text = work and "I'll take it" or "I'll bring it to her", right = work and "paid" or nil}, {id = "no", text = "Not today"}}
        spec.on_answer = function(id)
          if id ~= "yes" then return over(w) end
          over(w)
          if not H.errand(work) then vh.notify("They have to do it themselves: something else is going on") end
        end
      end
    else
      spec.name = "Somebody you caught"
      if w.way == 2 then
        spec.text = "\"I gave everything back. I wash dishes now. I wanted you to know.\""
        spec.options = {{id = "good", text = "Good for you"}, {id = "cold", text = "We'll see"}}
        spec.on_answer = function(id)
          if id == "good" then S.deed("forgave", {points = 2, seen = "witness"}); over(w, "They shake your hand")
          else over(w) end
        end
      else
        spec.text = "\"You. Because of you I sat in a cell for two days.\""
        spec.options = {{id = "pay", text = "Something for the lost days", right = "$50"}, {id = "earned", text = "You earned it"}, {id = "go", text = "Say nothing"}}
        spec.on_answer = function(id)
          if id == "pay" then
            local ok = vh.cash_take(50)
            if ok then S.deed("made peace", {points = 1, seen = "witness"}); vh.emit("expense", {from = "street-life", what = "making up", sum = 50}) end
            over(w, ok and "You are even now" or "You have no $50. They leave, still angry")
          elseif id == "earned" and math.random(100) <= 50 then fight(w)
          else over(w, id == "earned" and "They think about it, and go" or nil) end
        end
      end
    end
    local say = spec.on_answer
    spec.on_answer = function(id) w.panel = nil; if who == w then say(id) end end
    w.asked, w.panel = true, vh.talk(spec)
  end

  vh.every(1000, function()                      -- the one who is here
    local w = who
    if not w then return end
    local p = S.me()
    if not p or not S.alive(p) or vh.has("mission") and vh.mission() == true then return leave("not now") end
    local d = S.far(S.pos(w.q.ped), S.pos(p))
    if w.fight then
      if vh.ticks() > w.fight or d > 60 then leave("enough", "flee") end
      return
    end
    if w.asked then return end
    if d < 3.5 and H.onFoot(p) then
      n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", w.q.ped, p, -1, 0.0, 0.0, 0.0)
      return talk(w)
    end
    if vh.ticks() >= (w.nextStep or 0) then w.nextStep = vh.ticks() + 4000; n("TASK::TASK_GO_TO_ENTITY", w.q.ped, p, -1, 1.8, 1.5) end
  end)
  local function due()                           -- is somebody due?
    if who or #list == 0 or not H.cfg().back or H.ev() or not S.mayCall() then return end
    local p = S.me()
    if not H.onFoot(p) then return end
    for _, e in ipairs(list) do
      if S.day() >= (tonumber(e.day) or 0) and S.room() > 0 then
        if come(e) then S.called() end
        return
      end
    end
  end
  vh.every(20000, due)
  B.due = due
  function B.now()                               -- the row: the first one comes at once
    if who then return vh.notify("They are on their way") end
    if #list == 0 then return vh.notify("Nobody has a reason to look for you yet") end
    vh.after(100, function()
      if who or not list[1] then return end
      local ok, why = come(list[1])
      if not ok then vh.notify("They can't come here: " .. (why == "full" and "too many people around" or tostring(why))) end
    end)
  end
  function B.stop() leave("stopped") end
  function B.clear() leave("stopped"); list = {}; save() end
  return B
end
