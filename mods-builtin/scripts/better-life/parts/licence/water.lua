-- Licence and wallet, fishing: the wildlife office looks at your fishing licence, and on duty with the police you look at the licences of
-- others. Both only with the setting on "Realistic"; on "Light" nobody asks for anything.
--   you fish   a rod in your hand (the game keeps it among the weapons), a fishing trip of Harbour jobs, or a catch you write into the log of
--              Outdoors (event "fishing"). After one to four minutes of it somebody may come, and then not again for twenty-five.
--              Only where water is within 18 m of you (vh.water_at): a rod carried through the city brings nobody
--   what then  valid: a good word. Without one a warning the first time, then a fine; the third fine withdraws it for a week. Never stars
--   on duty    "duty_role" police: beside somebody with a rod stands a prompt. Their paper is in order for two of three
-- H: {who, my, cfg, papers, economy, holder, changed, mission, log}

return function(vh, S, H)
  local M = {}
  local P = H.papers
  local ROD = 0xCCCA787D
  local FINE, BAN, MOST = 50, 7, 3
  local EVERY = 1500000                           -- ms between two visits
  local MODELS = {"s_m_x_aa_parkranger_00", "s_f_x_aa_parkranger_00", "s_m_x_aa_wildernessranger_00"}
  local function n(name, ...) return H.n(name, ...) end
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function off() return H.cfg.fishing == 1 end
  local function info(name, text) vh.note{kind = "info", title = name, text = text, seconds = 10} end

  -- ---------------------------------------------------------------- you fish
  local told, afloat = -1e9, false                -- another part says that you do
  local since, due, nextAt, visit = 0, nil, 0, nil
  vh.on("fishing", function(_, v)
    if type(v) ~= "table" or v.on == false then return end
    told, afloat = vh.ticks() + (v.caught and 60000 or 10000), v.boat == true
  end)
  local function rod(me) local w = vh.weapon(me) return math.type(w) == "integer" and w & 0xFFFFFFFF == ROD end
  function M.fishing(me, now) return now < told or not S.car(me) and rod(me) end

  function M.near(me)                             -- water beside you? nil: this menu cannot tell
    if n("ENTITY::IS_ENTITY_IN_WATER", me) == true then return true end
    if not vh.has("water_at") then return nil end
    local at = S.pos(me)
    for _, far in ipairs({5, 11, 18}) do
      for i = 0, 7 do
        local a = i * math.pi / 4 + far
        local high = vh.water_at({x = at.x + math.cos(a) * far, y = at.y + math.sin(a) * far, z = at.z})
        if high and high < at.z + 3 and high > at.z - 15 then return true, far end
      end
    end
    return false
  end
  local function fine(what)                       -- never more than is there; with Economy a bill
    local sum = S.cost(FINE)
    if H.economy() then vh.emit("bill", {from = "Wildlife office", what = what, amount = sum, kind = "fine"})
    else
      sum = math.min(sum, math.floor(vh.cash() or 0))
      if sum > 0 and vh.cash_take(sum) then vh.emit("expense", {from = "licence", what = what, sum = sum, kind = "law"}) end
    end
    return sum
  end
  function M.look()                               -- what they say to the paper you hold out, and what it cost
    local o = P.own()
    local w, s = o.water, (P.state(P.of("fishing")))
    w.checks = whole(w.checks) + 1
    if s == "valid" or s == "soon" or s == "provisional" then
      vh.emit("calm", {by = 0.05})
      return s == "soon" and "In order, but it runs out in a few days. Good luck today." or s == "provisional" and "The provisional paper will do. Good luck today." or "All in order. Good luck today.", 0
    end
    if s == "lost" then return "The register has you, so I believe you. Order a new card.", 0 end
    if not w.warned and s ~= "withdrawn" then
      w.warned = S.day()
      return (s == "expired" and "This one has run out." or "Without a licence nobody fishes here.") .. " You get one warning. It is on your phone, in the wallet.", 0
    end
    local sum = fine(s == "withdrawn" and "Fishing with a withdrawn licence" or "Fishing without a licence")
    w.fines = whole(w.fines) + 1
    if w.fines % MOST == 0 then
      if type(o.fishing) == "table" then o.fishing.hold = BAN else w.ban = BAN end
      return "That is the third time. $" .. sum .. ", and for a week you do not fish at all.", sum
    end
    return (s == "withdrawn" and "Yours is withdrawn, and you know it." or s == "expired" and "Still run out." or "Still no licence.") .. " That makes $" .. sum .. ".", sum
  end
  function M.walk()                               -- you leave them standing
    vh.emit("offence", {id = "fishing-walk-" .. S.minute(), from = "licence", what = "Walked away from a ranger", grade = 1, seen = "officer", evidence = 70, who = "you", fine = S.cost(80), area = S.area(), day = S.day()})
    vh.notify("Wildlife office: they write something down")
  end
  local function over(how)
    local v = visit
    visit = nil
    if not v then return end
    if v.panel then vh.note_close(v.panel) end
    if v.q then S.leave(v.q, "over", how or "walk") end
  end
  local function talk(v, name, open)
    local s = (P.state(P.of("fishing")))
    local have = s ~= "none" and s ~= "making"
    v.panel = vh.talk{ped = v.q and v.q.ped or nil, name = name, text = open, seconds = 60, options = {
      {id = "show", text = have and "Here you are" or "I do not have one"}, {id = "walk", text = "I have no time for this", danger = true}}, on_answer = function(id)
      if visit ~= v then return end
      v.panel = nil
      if id == "show" then local text = M.look() info(name, text) H.changed() elseif id == "walk" then M.walk() end
      over()
    end}
    if not v.panel and visit == v then over() end
  end
  function M.visit(boat)                          -- from a timer: somebody has to be made. True: they came
    if visit then return false end
    local me = S.me()
    if not me then return false end
    if boat then
      visit = {}
      talk(visit, "Boat of the wildlife office", "They come alongside. Good day. Your fishing licence, please.")
      return visit ~= nil
    end
    if S.room() == 0 then return false end
    local at, a = S.pos(me), math.random() * 2 * math.pi
    local q, why = S.person{model = MODELS, at = {x = at.x + math.cos(a) * 14, y = at.y + math.sin(a) * 14, z = at.z}, pose = "guard", name = "The ranger", stay = 240000}
    if not q then H.log("fishing: no ranger: %s", tostring(why)) return false end
    local v = {q = q}
    visit = v
    n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", q.ped, me, {x = 0, y = 2.0, z = 0}, 1.2, -1, 1.5, true, false, false, false, false)
    vh.wait(8000)
    if visit ~= v or q.over then return true end
    if not S.me() or S.far(S.pos(S.me()), S.pos(q.ped)) > 40 then over() return true end      -- they never reached you: nothing to hold against you
    talk(v, "The ranger", "Good day, wildlife office. Anything biting? Your fishing licence, please.")
    return true
  end

  -- ---------------------------------------------------------------- on duty: the licences of others
  local dutyAt, asked, stand = -1e9, {}, nil      -- stand: {ped, prompt, panel}
  local FISHING = {"stand_fishing", "sit_ledge_fishing"}
  vh.on("duty_role", function(_, v) if type(v) == "table" and v.role == "police" then dutyAt = v.on ~= false and vh.ticks() or -1e9 end end)
  function M.duty() return vh.ticks() - dutyAt < 8000 end
  function M.angler(ped)
    if not S.alive(ped) or S.car(ped) or S.taken(ped) or n("PED::IS_PED_HUMAN", ped) ~= true or vh.has("story_person") and vh.story_person(ped) then return false end
    if tostring(vh.model_name(vh.model_key(ped) or 0) or ""):lower():find("fishing", 1, true) then return true end
    for _, s in ipairs(FISHING) do if n("PED::IS_PED_USING_SCENARIO_HASH", ped, vh.joaat(s)) == true then return true end end
    return false
  end
  local PAPER = {                                  -- up to this of a hundred: the state, what you read
    {66, "valid", "Fishing licence, valid. The picture of a very large fish is stuck to the back."}, {78, "expired", "Fishing licence. It ran out some weeks ago."},
    {90, "none", "They look at the water. No licence, they say, only today, and nothing has bitten anyway."}, {96, "forged", "Fishing licence. The print is blurred, and Leonida has two e's too many."},
    {100, "withdrawn", "Fishing licence. The radio says it is withdrawn until next week."},
  }
  function M.paper(roll) for _, p in ipairs(PAPER) do if roll <= p[1] then return p[2], p[3] end end end
  local function drop()
    local s = stand
    stand = nil
    if not s then return end
    if s.prompt then vh.note_close(s.prompt) end
    if s.panel then vh.note_close(s.panel) end
    if s.claimed then S.claim(s.ped, false) end
  end
  function M.verdict(state, id)                   -- what comes of what you do
    local w, good = P.own().water, state == "valid"
    w.asked = whole(w.asked) + 1
    if id == "fine" and good then S.deed("bad_ticket", {points = -1, seen = "witness"}) return "There is nothing to write. They want your number, and somebody films it" end
    if id == "fine" then w.wrote = whole(w.wrote) + 1 S.deed("ticket", {points = 1, seen = "witness"}) return "The ticket is written, and the rod goes back into the car" end
    if id == "warn" then return good and "A warning for what? They shake their head" or "They thank you, and promise to buy one today" end
    return good and "They wish you a quiet shift" or "You let it go. They look after you for a long time"
  end
  function M.check(ped)
    local s = stand
    if not s or s.ped ~= ped or s.panel then return end
    if s.prompt then vh.note_close(s.prompt) s.prompt = nil end
    S.claim(ped) s.claimed = true
    asked[tostring(ped)] = true
    local state, text = M.paper(math.random(100))
    s.panel = vh.talk{ped = ped, name = "The angler", text = text, seconds = 60, options = {
      {id = "ok", text = "Thank you, have a good day"}, {id = "warn", text = "A warning this time"}, {id = "fine", text = "I write you a ticket", right = "$" .. S.cost(FINE)}}, on_answer = function(id)
      if stand ~= s then return end
      s.panel = nil
      if id then info("The angler", M.verdict(state, id)) H.changed() end
      drop()
    end}
    if not s.panel and stand == s then drop() end
  end
  local function shift(me)
    local here = S.pos(me)
    if stand then
      if not S.alive(stand.ped) or S.far(S.pos(stand.ped), here) > 12 then drop() end
      return
    end
    if S.car(me) then return end
    for _, p in ipairs(vh.nearby_people(10, 12)) do
      if not asked[tostring(p)] and M.angler(p) then
        stand = {ped = p}
        stand.prompt = vh.prompt{text = "Ask for the fishing licence", entity = p, radius = 2.5, on_use = function() M.check(p) end}
        return
      end
    end
  end

  -- ---------------------------------------------------------------- every two seconds
  function M.tick(now)
    local me = S.me()
    if not me or off() or H.mission() or not S.alive(me) then since, due = 0, nil over("stay") drop() return end
    if M.duty() then since, due = 0, nil return shift(me) end
    if stand then drop() end
    if visit or not M.fishing(me, now) then return end
    since = since + 2000
    due = due or math.random(60, 240) * 1000
    if since < due or now < nextAt or not S.free() then return end
    local boat = now < told and afloat
    if not boat then                              -- on a trip of Harbour jobs you are on the water. Else it is looked for, and again in 20 s
      local near = M.near(me)
      if near == false or near == nil and now >= told then since = due - 20000 return end
    end
    since, due, nextAt = 0, nil, now + EVERY
    vh.after(0, function() M.visit(boat) end)
  end
  function M.text() local w = P.own() and P.own().water or {} return whole(w.checks) .. " times, " .. whole(w.fines) .. " fines" end
  function M.asked() local w = P.own() and P.own().water or {} return whole(w.asked) .. " anglers, " .. whole(w.wrote) .. " tickets" end
  function M.stop() over("stay") drop() end
  function M.now() return visit, stand end
  return M
end
