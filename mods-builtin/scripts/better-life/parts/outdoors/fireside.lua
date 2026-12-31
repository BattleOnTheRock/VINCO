-- Outdoors, the evening and the morning: talks by the fire, somebody on foot who asks for a seat, and what you do with the first light.
--   F.talk()      three topics; whoever is with you answers, and one of them stays with you
--   F.hiker(now)  once a camp, by the fire: somebody comes out of the trees. Uninvited, so it waits its turn (S.mayCall)
--   F.morning()   after a night: coffee, a stretch, or straight on
-- H: {S, n, camp = function, with = function -> count, name, dog, near = function, say, log, food = function, eat = function, cfg = function}
return function(vh, H)
  local S = H.S
  local F = {}
  local function sit() local me = S.me() if me and S.free() and S.canPose("sit") then S.pose(me, "sit") H.camp().sit = true end end
  local function diary(text) vh.emit("diary_line", {from = "outdoors", text = text}) end

  local TOPICS = {
    {id = "past", text = "What was the best summer you had?", say = {"The one without a phone. Nobody knew where I was.", "I was nine, and the lake was as warm as a bath.", "You would laugh. I sold ice cream."}, line = "Talked about old summers by the fire"},
    {id = "plans", text = "Where do you see yourself in five years?", say = {"In a house with a porch. And a chair on it.", "Somewhere they do not know my name.", "Honestly? Here. With better coffee."}, line = "Made plans by the fire"},
    {id = "truth", text = "Is there something you never told anybody?", say = {"I once took the money and let somebody else explain it.", "I am scared of the dark. That is why I like the fire.", "There is a letter I never sent."}, line = "Heard a secret by the fire, and keep it"},
  }
  F.topics = TOPICS
  function F.talk()
    local c = H.camp()
    if not c or c.panel or not H.near() then return end
    local count, name = H.with()
    if count == 0 or not name then return false end      -- alone, or with the dog: the story of before
    if c.told and vh.ticks() - c.told < 300000 then H.say("one story after the other") return true end
    c.told = vh.ticks()
    sit()
    local options = {}
    for i, t in ipairs(TOPICS) do options[i] = {id = t.id, text = t.text} end
    options[#options + 1] = {id = "quiet", text = "Say nothing and look into the fire"}
    c.panel = vh.talk{name = name, text = "You are quiet tonight.", options = options, seconds = 40, level = 4, on_answer = function(id)
      if H.camp() ~= c then return end
      c.panel = nil
      if not id then return end
      if id == "quiet" then vh.emit("calm", {by = 0.12}) return H.say("nobody needs to say anything") end
      for _, t in ipairs(TOPICS) do
        if t.id == id then
          local words = t.say[(S.day() + #name) % #t.say + 1]
          vh.notify(name .. ": \"" .. (vh.translate and vh.translate(words) or words) .. "\"")
          vh.emit("calm", {by = 0.18})
          diary(t.line)
          H.log("by the fire: %s", id)
        end
      end
    end}
    return true
  end

  local NAMES = {"Dana", "Kit", "Lee", "Nico", "Sage", "Toni", "Wren"}
  function F.hiker()                             -- called from the clock of the camp
    local c = H.camp()
    if not c or c.hiker ~= nil or not c.fire or c.panel or c.ranger or c.thief or c.park and not c.permit or not H.cfg().hiker then return end
    if vh.ticks() - c.since < 90000 or not H.near() or (H.with()) > 1 or S.room() == 0 or not S.mayCall() then return end
    c.hiker = false
    S.called()
    vh.after(0, function()
      local a = math.random() * 2 * math.pi
      local name = NAMES[S.day() % #NAMES + 1]
      local q, why = S.person{model = {"a_m_x_aa_camperrvpark_casual_mixed_mid_00", S.passer()}, at = {x = c.at.x + math.cos(a) * 16, y = c.at.y + math.sin(a) * 16, z = c.at.z}, name = name, stay = 300000}
      if not q then return H.log("nobody on foot: %s", tostring(why)) end
      if H.camp() ~= c then return S.leave(q, "over") end
      c.hiker = q
      H.n("TASK::TASK_GO_TO_COORD_ANY_MEANS", q.ped, c.fireAt, 1.0, nil, false, 0, -1.0)
      H.log("somebody on foot comes to the fire")
      vh.wait(9000)
      if H.camp() ~= c or q.over or c.panel then if H.camp() == c then c.hiker = false end return S.leave(q, "over") end
      local model = S.keep(q.ped)
      c.panel = vh.talk{ped = q.ped, name = name, text = "I saw the light. Is there a seat left? My feet are done.", seconds = 45, options = {
        {id = "sit", text = "Sit down, it is warm here"}, {id = "eat", text = "Sit down, and take a plate", why = H.food() <= 0 and "You have nothing left" or nil}, {id = "no", text = "I would rather be alone"}}, on_answer = function(id)
        if H.camp() ~= c then return end
        c.panel = nil
        if id ~= "sit" and id ~= "eat" then c.hiker = false S.leave(q, "over", "walk") return H.say("they nod and walk on") end
        S.pose(q.ped, id == "eat" and "eat" or "sit")
        sit()
        if id == "eat" then H.eat() S.deed("shared_food", {points = 2, seen = "nobody"}) end
        vh.emit("calm", {by = 0.15})
        vh.emit("known_add", {from = "outdoors", who = tostring(q.ped), name = name, model = model, note = id == "eat" and "ate at your fire" or "sat at your fire"})
        diary(name .. " sat at my fire for a while")
        H.say(name .. " tells of the way here, and where the good places are")
        vh.after(60000, function() if c.hiker == q then c.hiker = false end S.leave(q, "over", "walk") end)
      end}
      if not c.panel and c.hiker == q then c.hiker = false S.leave(q, "over") end
    end)
  end
  function F.over(c) if c.hiker then S.leave(c.hiker, "over") c.hiker = false end end

  function F.morning(wet)
    local c = H.camp()
    if not c or c.panel or not H.near() then return end
    local _, name = H.with()
    c.panel = vh.talk{name = name or "Morning", text = wet and "Everything is damp, but it is light again." or name and "Did you hear the birds? They started at four." or "First light. The camp smells of smoke and wet grass.", seconds = 30, options = {
      {id = "coffee", text = "Coffee over the fire", why = not c.fire and "The fire is out" or nil}, {id = "stretch", text = "Stretch the stiff bones"}, {id = "go", text = "Off we go"}}, on_answer = function(id)
      if H.camp() ~= c then return end
      c.panel = nil
      local me = S.me()
      local pose = id == "coffee" and "drink" or id == "stretch" and "stretch"
      if not pose or not me or not S.free() then return end
      S.pose(me, pose)
      H.rest(7000)
      vh.after(7000, function() if S.me() == me then S.still(me) end end)
      if id == "coffee" then vh.emit("fed", {food = 0, drink = 0.25, kind = "coffee", what = "coffee from the fire"}) end
      vh.emit("calm", {by = 0.1})
    end}
  end
  return F
end
