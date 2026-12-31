-- Police duty, the search after the cuffs: for 20 seconds a key beside the suspect says "Search them". What they carry goes by what they
-- were wanted for. It belongs into the evidence bag; money you may keep, and a third of the times somebody notices.
--   while it lasts   they stand still in their cuffs and nobody fetches them yet: the patrol car is asked, or your backup leads them
--                    off, as soon as it is over (arrest.lua). It is over when they were searched, after the 20 seconds, or when you go
--   what it brings   a fourth question in the report. Without a search the report is as it always was
--   the end          Q.over(why, cut), the only way out: it closes the key and the question and calls done(found, cut), once. cut: a load, a
--                    cell, or the mod stops, so no report comes after it
-- Everything found is a word of ours: the game's own people carry nothing we could read. A dead suspect is not searched.
return function(vh, H, S)                         -- H: n, say(text), log(text, ...), standing(by)
  local n = H.n
  local Q = {}
  local LAST, LOOK, ANSWER, HOLD = 20000, 2500, 40000, 8000      -- ms: the key; the search itself; the question; standing still
  local AWAY = 12                                 -- metres
  Q.THINGS = {
    {id = "knife", name = "A knife", text = "A knife, in the inside pocket."},
    {id = "pistol", name = "A pistol", text = "A pistol, tucked under the shirt."},
    {id = "wallet", name = "A wallet that is not theirs", text = "A wallet, and the name in it is not theirs. It holds $%d.", money = true},
    {id = "goods", name = "Stolen goods", text = "Two pairs of headphones, the price tags still on."},
    {id = "tools", name = "Tools for breaking in", text = "A flat bar and a bent wire. Nobody needs those for a walk."},
    {id = "phone", name = "A phone", text = "A phone, locked. Somebody calls it all the time."},
    {id = "nothing", name = "Nothing"},
  }
  local BY = {}
  for _, t in ipairs(Q.THINGS) do BY[t.id] = t end
  local WEAPON = {weapon_knife = "knife", weapon_pistol = "pistol"}
  local ANY = {"wallet", "goods", "tools", "phone", "nothing"}
  function Q.carry(kind)                          -- kind.has: what somebody like this has on them
    if kind.armed then return WEAPON[kind.armed] or "knife" end
    local list = kind.has or ANY
    return list[math.random(#list)]
  end

  local run                                       -- {who, thing, sum, since, looks, found, done, prompt, panel}
  local timer
  function Q.busy() return run ~= nil end
  function Q.waits() if run and not run.looks then return run.who, run.thing.id end end      -- for the dog (k9.lua)
  function Q.over(why, cut)
    local r = run
    if not r then return end
    run = nil
    if timer then vh.cancel(timer); timer = nil end
    if r.prompt then vh.note_close(r.prompt) end
    if r.panel then vh.note_close(r.panel) end
    H.log("search over: %s, found: %s", why, r.found or "not searched")
    r.done(r.found, cut)
  end
  local function answered(r, id)
    if id == "keep" then
      local ok, why = vh.cash_add(r.sum)
      if not ok then H.say("the money goes into the evidence bag: " .. tostring(why))
      else
        vh.emit("income", {from = "police-duty", what = "kept from a search", sum = r.sum, kind = "dirty", t = S.minute()})
        if math.random(3) == 1 then
          H.standing(-15)
          H.say("somebody saw you take the money. Your standing drops by 15")
        else H.say(string.format("you keep $%d. Nobody saw it", r.sum)) end
      end
    else H.say("it is in the evidence bag") end      -- no answer: what is right
    Q.over("done")
  end
  local function show(r)
    r.found = r.thing.id                          -- from now on they were searched, whatever comes
    if r.found == "nothing" then H.say("they have nothing on them") return Q.over("done") end
    local options = {{id = "bag", text = "Into the evidence bag"}}
    if r.sum then options[2] = {id = "keep", text = "Keep the money", right = "$" .. r.sum, danger = true} end
    r.panel = vh.talk{ped = r.who, name = "What they carry", text = r.sum and string.format(r.thing.text, r.sum) or r.thing.text, seconds = 30, options = options, on_answer = function(id)
      r.panel = nil
      if run == r then answered(r, id) end
    end}
    if not r.panel and run == r then answered(r) end
  end
  local function look(r)
    if run ~= r or r.looks then return end
    if r.prompt then vh.note_close(r.prompt); r.prompt = nil end
    r.looks = vh.ticks()
    n("TASK::TASK_STAND_STILL", r.who, LOOK + ANSWER)
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", S.me(), r.who, 1500, 0.0, 0.0, 0.0)
    vh.after(LOOK, function() if run == r and S.alive(r.who) then show(r) end end)
  end
  local function tick()
    local r, now, me = run, vh.ticks(), S.me()
    if not r or vh.paused() then return end
    if not S.alive(r.who) then return Q.over("they are gone") end
    if not me or not S.alive(me) or vh.mission() == true then return Q.over("not now") end
    if S.car(me) or S.far(S.pos(me), S.pos(r.who)) > AWAY then return Q.over("you left them") end
    if now - (r.looks or r.since) > (r.looks and ANSWER or LAST) then return Q.over("time") end
    if not r.looks and now - r.heldAt > HOLD then r.heldAt = now; n("TASK::TASK_STAND_STILL", r.who, HOLD + 4000) end
  end
  -- done(found, cut) is called once, later, never from in here; found: the id of a thing, nil when they were not searched. false: no search.
  function Q.begin(who, kind, done)
    Q.over("somebody else")
    local r = {who = who, thing = BY[Q.carry(kind)], since = vh.ticks(), heldAt = vh.ticks(), done = done}
    if r.thing.money then r.sum = math.random(4, 22) * 10 end
    r.prompt = vh.prompt{text = "Search them", entity = who, radius = 3, on_use = function() look(r) end}
    if not r.prompt then return false end
    run = r
    timer = vh.every(500, tick)
    return true
  end
  return Q
end
