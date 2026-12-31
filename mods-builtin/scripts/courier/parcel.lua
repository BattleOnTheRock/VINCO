-- Courier jobs, the box one can see: it stands at the shop, you carry it, it lies in the car, you ring, and the customer takes it along.
-- Own switch, off, in testing: nobody has seen in the game yet how it sits in the arms. A pallet stays out of this.
--   job.box = {at = "shop", "hands", "car" or "gone", e = the box in somebody's arms, set = the one at the shop}
-- When the game does not make a box, the run goes on without one, as ever.
-- C: {job = function, cfg = function, car = function (the last one you drove), loaded = function, log}
return function(vh, S, C)
  local P = {}
  local MODELS = {{"prop_am_box_cardboard_02a", "prop_am_box_cardboard_01a"}, {"prop_am_box_cardboard_01a", "prop_am_box_cardboard_05a"}}
  local AT = {x = 0.0, y = 0.42, z = -0.10}       -- before the belly, from the middle of the body; at 0.12 it hung at the chest (pictures of 2026-12-26)
  local BOOT = 5
  P.models, P.offset = MODELS, AT
  local shown                                     -- the one key: {id, what}
  local function n(name, ...) return vh.native(name, ...) end
  local function hide() if shown then local s = shown shown = nil vh.note_close(s.id) end end
  local function show(what, o)
    if shown and shown.what == what then return end
    hide()
    local id = vh.prompt(o)
    if id then shown = {id = id, what = what} end
  end
  local function delete(e) if S.there(e) then vh.delete(e) end end

  function P.on(job) return C.cfg().real and job ~= nil and job.box ~= nil and not job.box.none end
  function P.begin(job)                           -- a run begins; the shop comes later (main.lua)
    if C.cfg().real and not (job.size and job.size.needs) then job.box = {at = job.from and "shop" or "start"} end
  end
  local function hold(b, ped)                     -- the box into somebody's arms; from a timer
    if not S.there(b.e) then
      local key = S.model(MODELS[C.job() and C.job().size and C.job().size.rank == 2 and 2 or 1])
      local at = S.pos(ped)
      b.e = key and vh.spawn_object(key, {x = at.x, y = at.y, z = at.z + 0.3}, 0) or nil
      if not b.e then
        b.none = true
        C.log("the game makes no box: this run goes on without it")
        return false
      end
      n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", b.e, true, true)
      n("ENTITY::SET_ENTITY_COLLISION", b.e, false, false, false)
    end
    n("ENTITY::ATTACH_ENTITY_TO_ENTITY", b.e, ped, 0, AT, {x = 0.0, y = 0.0, z = 0.0}, false, false, false, false, 2)
    return true
  end
  P.hold = hold
  local function take(b, pose)                    -- lift it
    b.at, b.busy = "hands", vh.ticks() + 1800
    hide()
    if S.canPose("box_up") and pose then S.pose(S.me(), "box_up") end
    vh.after(1500, function()
      if not C.job() or C.job().box ~= b or b.at ~= "hands" then return end
      S.still(S.me())
      hold(b, S.me())
    end)
  end
  local function putIn(b, car, sat)               -- into the boot; sat: you sat down with it, so it simply is there
    b.at, b.car = "car", car
    hide()
    if sat then delete(b.e) b.e = nil return end
    n("VEHICLE::SET_VEHICLE_DOOR_OPEN", car, BOOT, false, false)
    vh.after(900, function() if b.at == "car" then delete(b.e) b.e = nil end end)
    vh.after(1800, function() if S.there(car) then n("VEHICLE::SET_VEHICLE_DOOR_SHUT", car, BOOT, false) end end)
  end
  local function takeOut(b, car)
    n("VEHICLE::SET_VEHICLE_DOOR_OPEN", car, BOOT, false, false)
    vh.after(2400, function() if S.there(car) then n("VEHICLE::SET_VEHICLE_DOOR_SHUT", car, BOOT, false) end end)
    take(b, true)
  end

  -- Twice a second while a run lasts. true: the shop is ours, main.lua waits for the box to be lifted
  function P.tick(me, at)
    local job = C.job()
    local b = job and job.box
    if not b then return false end
    if b.none or not C.cfg().real then hide() if b.set then S.strike(b.set) b.set = nil end return false end
    local sits, car = S.car(me), C.car()
    if b.at == "start" then                       -- a run without a shop: you have it already
      if sits then b.at, b.car = "car", sits else take(b, false) end
      return false
    end
    if b.at == "shop" then
      local f = job.from
      if not f then b.at = "hands" return false end
      if not b.made and S.far(at, f) < 60 then
        b.made = true
        vh.after(0, function()
          if C.job() ~= job or not job.from then return end
          local r = job.size and job.size.rank == 2 and 2 or 1
          b.set = S.things({{model = MODELS[r], at = {x = f.x, y = f.y, z = f.z}, heading = 0.4}})
          if not b.set or not b.set[1] then b.none = true C.log("no box at the shop: the old way") return end
          n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", b.set[1], true, true)
          b.where = S.pos(b.set[1])
        end)
      end
      if b.where and not sits and S.far(at, b.where) < 4 then
        show("lift", {text = "Pick up the box", at = b.where, radius = 3, on_use = function()
          if C.job() ~= job or b.at ~= "shop" then return end
          if not C.loaded() then return end       -- a van is needed, say
          take(b, true)
          vh.after(1500, function() if b.set then S.strike(b.set) b.set = nil end end)
        end})
      else
        hide()
        if b.where and sits and S.far(at, b.where) < 15 and not b.told then b.told = true vh.notify("Courier: get out, the box stands at the door") end
      end
      return true
    end
    if b.busy and vh.ticks() < b.busy then return false end
    if b.at == "hands" then
      if sits then putIn(b, sits, true)
      elseif car and S.there(car) and S.far(at, S.pos(car)) < 5 and not job.rung then show("in", {text = "Put the box into the car", entity = car, radius = 5, on_use = function() if C.job() == job and b.at == "hands" then putIn(b, car) end end})
      elseif shown and shown.what == "in" then hide() end
    elseif b.at == "car" then
      if sits then b.car = sits hide()
      elseif not S.there(b.car) then vh.notify("Courier: the car is gone, but you saved the box") take(b, false)
      elseif S.far(at, S.pos(b.car)) < 5 then show("out", {text = "Take the box out of the car", entity = b.car, radius = 5, on_use = function() if C.job() == job and b.at == "car" then takeOut(b, b.car) end end})
      else hide() end
    end
    return false
  end
  -- The bell: the customer comes when you have rung. true: not yet
  function P.bell(me, at)
    local job = C.job()
    if not P.on(job) then return false end
    local key = string.format("%.0f %.0f", job.x, job.y)
    if job.rung == key then return vh.ticks() < job.rungAt + 2500 end
    if S.car(me) or job.box.at ~= "hands" then
      if job.box.at == "car" and not S.car(me) and S.far(at, job) < 12 and not job.box.hint then job.box.hint = true vh.notify("Courier: the box is still in the car") end
      return true
    end
    if S.far(at, job) < 7 then
      show("bell", {text = "Ring the bell", at = {x = job.x, y = job.y, z = at.z}, radius = 7, on_use = function()
        if C.job() ~= job then return end
        hide()
        job.rung, job.rungAt = key, vh.ticks()
        vh.notify("Courier: somebody is coming")
      end})
    elseif shown and shown.what == "bell" then hide() end
    return true
  end
  function P.out(who, me)                         -- they come to you instead of standing there
    if P.on(C.job()) then n("TASK::TASK_GO_TO_ENTITY", who, me, -1, 2.0, 1.2) end
  end
  function P.spot(job)                            -- where they come out: some metres off, when nobody looks there
    if not P.on(job) then return job.x, job.y end
    for _, d in ipairs({{9, 6}, {-9, 6}, {6, -9}, {-6, -9}}) do
      local at = {x = job.x + d[1], y = job.y + d[2], z = job.z}
      if not S.seen(at) then return at.x, at.y end
    end
    return job.x, job.y
  end
  function P.ready(job)                           -- can it change hands?
    return not P.on(job) or job.box.at == "hands" and not (job.box.busy and vh.ticks() < job.box.busy)
  end
  function P.give(job)                            -- the customer has it and walks off with it
    local b = job.box
    if not P.on(job) or not S.there(b.e) then return end
    local e = b.e
    b.e, b.at = nil, "gone"
    if job.recipient and S.alive(job.recipient) then
      n("ENTITY::ATTACH_ENTITY_TO_ENTITY", e, job.recipient, 0, AT, {x = 0.0, y = 0.0, z = 0.0}, false, false, false, false, 2)
      P.last = e
      vh.after(20000, function() delete(e) if P.last == e then P.last = nil end end)
    else delete(e) end
  end
  function P.clear(job)
    hide()
    local b = job and job.box
    if not b then return end
    if b.set then S.strike(b.set) end
    delete(b.e)
    b.set, b.e, b.at = nil, nil, "gone"
  end
  function P.stop() hide() if P.last then delete(P.last) P.last = nil end end
  function P.text(job)
    if not P.on(job) then return "-" end
    return ({shop = "at the shop", start = "with you", hands = "in your arms", car = "in the car", gone = "handed over"})[job.box.at]
  end
  return P
end
