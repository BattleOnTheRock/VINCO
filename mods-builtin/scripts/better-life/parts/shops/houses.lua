-- What there is to do in the houses that are no shop: the church. A pew to kneel in, a box for money, a pastor to talk to, the floor to mop, and on
-- Sundays from ten to twelve a service with people in the pews. The court room is open to visitors, and it is quiet there: a hearing is the
-- matter of Record and court, which brings you in itself (rooms.lua, "inside_go"). The teacher of the evening school has a counter like the others.
return function(vh, H)
  local M = {}
  local S, R, n, my = H.S, H.rooms, H.n, H.my
  local PASTOR = {"Pastor Whitfield", "Reverend Ames"}
  local PEWS = {{-2.3, 15.8}, {-1.5, 13.8}, {2.4, 15.8}, {-2.6, 13.8}, {2.7, 13.8}, {2.0, 11.8}}      -- between the rows
  local BOX, OFTEN = 20, 12                       -- dollars; game hours until praying helps again
  local busy                                      -- {what, till}: you kneel or mop
  M.PEWS = PEWS
  function M.pastor() return PASTOR[S.day() % 2 + 1] end
  function M.service()                            -- is there one now
    if S.hour() < 10 or S.hour() >= 12 then return false end
    return n("CLOCK::GET_CLOCK_DAY_OF_WEEK") == 0
  end

  -- People in the pews, when the room is made (rooms.lua).
  function R.more(a, one)
    if a.r.use ~= "church" or not H.cfg.guests or not M.service() then return end
    local seed = H.mix(a.r.id, S.day())
    for i, p in ipairs(PEWS) do one(p[1], p[2], 0, H.rooms.GUESTS[(seed + i) % #H.rooms.GUESTS + 1], "wait", nil, true) end
    a.service = true
  end

  local function stop(done)                       -- up again
    local b = busy
    busy = nil
    if not b then return end
    local ped = S.me()
    if ped then S.still(ped) end
    if done then b.done() end
  end
  local function doing(what, pose, ms, done)
    local ped = S.me()
    if busy or not ped then return end
    local at = S.pos(ped)
    busy = {what = what, done = done, at = at}
    local b = busy
    S.pose(ped, pose)
    local till = vh.ticks() + ms
    local function look()
      if busy ~= b then return end
      local me = S.me()
      if not me or not select(2, R.now()) then busy = nil return end
      if S.far(S.pos(me), at) > 1.5 then stop() return H.say("you got up too early") end
      if vh.ticks() >= till then return stop(true) end
      vh.after(300, look)
    end
    vh.after(300, look)
  end
  M.busy = function() return busy ~= nil end

  function M.pray(service)
    doing("pray", "inspect", service and 20000 or 9000, function()
      local now = S.minute()
      local fresh = not my.prayed or now - my.prayed >= OFTEN * 60 or now < my.prayed
      if fresh then my.prayed = now; H.save(); vh.emit("calm", {by = service and 0.35 or 0.2}) end
      H.say(service and "you leave the service lighter than you came" or fresh and "it is quiet here, and so are you" or "it is quiet here")
    end)
  end
  function M.give()
    local sum = S.cost(BOX)
    if (vh.cash() or 0) < sum or not vh.cash_take(sum, "a donation") then return H.say("you do not have " .. H.money(sum) .. " on you") end
    vh.emit("expense", {from = H.ID, what = "a donation", sum = sum, kind = "fun", t = S.minute()})
    if my.gave ~= S.day() then                    -- the city hears of it once a day
      my.gave = S.day()
      S.deed("donation", {points = 1, seen = "witness"})
      vh.emit("calm", {by = 0.05})
    end
    H.save()
    H.say(H.money(sum) .. " in the box. Thank you")
  end
  -- Two places to mop, one after the other; no money for it, but the city hears of it.
  function M.help(step)
    M.job = step
    R.again()
  end
  local MOP = {{0, 11.0}, {-6.2, 9.0}}
  M.MOP = MOP
  local function mop()
    doing("mop", "mop", 8000, function()
      if M.job < #MOP then M.job = M.job + 1; H.say("and now the aisle at the wall") return R.again() end
      M.job, my.helped, my.mopped = nil, (my.helped or 0) + 1, S.day()
      H.save()
      S.deed("volunteer", {points = 2, seen = "witness"})
      vh.emit("volunteered", {kind = "church", place = R.general(R.houses.church), total = my.helped, day = S.day()})
      H.say("done. " .. M.pastor() .. " thanks you")
      R.again()
    end)
  end
  local SAID = {"Nobody here asks who you were yesterday. What brings you in?", "The door is open until ten. Sit wherever you like. What is it?", "You look as if you had not slept. Do you want to talk?"}
  function M.talk(a)
    if busy or M.panel then return end
    M.panel = vh.talk{ped = a.staff and a.staff.ped, name = M.pastor(), side = R.general(a.r), text = a.service and "We begin in a moment. Take a pew. Or is it urgent?" or SAID[S.day() % #SAID + 1], seconds = 30, options = {
      {id = "confess", text = "Say what weighs on you"}, {id = "help", text = "Ask whether there is something to do", why = my.mopped == S.day() and "You helped today" or a.service and "Not during the service" or M.job and "You are at it" or nil}, {id = "bye", text = "Only looking"}},
      on_answer = function(id)
        M.panel = nil
        if id == "confess" then
          local fresh = my.confessed ~= S.day()
          my.confessed = S.day()
          H.save()
          if fresh then vh.emit("calm", {by = 0.25}) end
          H.say(M.pastor() .. (fresh and ": \"It stays in this room. Now do the next thing right, and then the one after it.\"" or ": \"You told me. Go and do something about it.\""))
        elseif id == "help" then
          H.say(M.pastor() .. ": \"The floor would not mop itself. The bucket is in the middle aisle.\"")
          M.help(1)
        end
      end}
  end

  -- The keys in there, whenever rooms.lua sets its own.
  function R.extra(prompts, v, a)
    local r = v.r
    if r.use ~= "church" or busy then return end
    local function key(name, x, y, text, fn, radius, price) prompts[name] = vh.prompt{text = text, price = price, at = R.world(r, x, y, 1), radius = radius or 1.4, on_use = fn} end
    key("pray", r.plan.spots.aisle.x, r.plan.spots.aisle.y, a.service and "Join the service" or "Kneel and pray", function() M.pray(a.service) end)
    key("box", r.plan.spots.box.x, r.plan.spots.box.y, "Put something into the box", M.give, 0.9, H.money(S.cost(BOX)))
    if a.staff then key("pastor", r.plan.order[1], r.plan.order[2], "Talk to the pastor", function() M.talk(a) end, 1.6) end
    if M.job then key("mop", MOP[M.job][1], MOP[M.job][2], "Mop the floor", mop) end
  end
  function R.gone()                               -- you go out, or you are out already
    stop()
    if M.panel then vh.note_close(M.panel); M.panel = nil end
    M.job = nil
  end
  return M
end
