-- The radio: somebody sits in a room of the city and cannot get out. One call at a time, with a time by which it is too late.
return function(vh, H)
  local n, S, log = H.n, H.S, H.log
  local R = {}
  local function away(r, text)
    local c = r and r.call
    if not c then return end
    r.call = nil
    if c.mark then vh.marker_remove(c.mark) end
    if c.member then H.cast.leave(c.member) end
    if text then vh.notify("Outbreak: " .. text) end
  end
  R.away = away
  -- A room for it: far enough to be a way, near enough to be reached, not searched yet. Pure but for the dice.
  function R.where(rooms, here, dice, taken)
    local list = {}
    for _, q in ipairs(rooms) do local d = S.far(q, here) if d > 120 and d < 900 and not (taken and taken(q.id)) then list[#list + 1] = q end end
    return #list > 0 and list[dice(1, #list)] or nil
  end
  function R.new(r)                                 -- true: somebody calls
    if r.call or not r.camp or #r.camp.people >= H.people.MOST then return false end
    local me = S.me()
    local q = me and R.where(H.loot.rooms(), S.pos(me), math.random, H.loot.isEmpty)
    local at = q
    if not q then at = H.herd.place(150, 300) if not at then return false end end      -- without the rooms of Shops and counters: at a road
    local p = H.people.new(r.camp.people, math.random)
    if not p then return false end
    local till = math.min(H.camp.NIGHT, r.minute + 180)
    r.call = {room = q and q.id, at = {x = at.x, y = at.y, z = at.z}, person = p, till = till}
    r.call.mark = vh.marker_add(r.call.at, "objective")
    log("the radio: %s, %s", p.name, q and tostring(q.name) or "at a road")
    vh.note{kind = "info", title = "Radio", seconds = 12, text = string.format("This is %s, %s. I am stuck%s. I can hold out until %d:%02d", p.name, H.people.JOBS[p.job]:match("^%a+"), q and " at " .. tostring(q.name):sub(1, 60) or " beside a road", math.floor(till) // 60, math.floor(till) % 60)}
    return true
  end
  local function found(r, a)                        -- they stand before you
    local c = r.call
    c.member = a
    n("TASK::TASK_STAND_STILL", a.ped, -1)
    a.prompt = vh.prompt{text = "Come with me, " .. c.person.name, entity = a.ped, radius = 2.5, on_use = function()
      if H.run ~= r or r.call ~= c or a.gone then return end
      if a.prompt then vh.note_close(a.prompt) a.prompt = nil end
      if not H.people.join(c.person) then return vh.notify("Outbreak: your shelter is full") end
      c.member = nil
      away(r)
      vh.note{kind = "receipt", title = "Outbreak", seconds = 9, text = c.person.name .. " is with you: " .. H.people.JOBS[c.person.job] .. ". But: " .. H.people.FLAWS[c.person.flaw]}
      H.cast.leave(a)
      c.joined = true
      r.waiting = c.person                          -- beside you as soon as you are in the street
    end}
    a.onFell = function() if r.call == c then away(r, c.person.name .. " did not make it") end end
  end
  H.rooms[#H.rooms + 1] = function(r, room)         -- still behind the dark picture
    local c = r.call
    if not c or c.room ~= room.id or c.member then return end
    local at = room.spots.left or room.spots.back or room.spots.door
    local a = at and H.cast.make{models = H.people.models(c.person), at = at, way = at.h, kind = "caller", life = 60, inside = true}
    if a then if r.inside == room and r.call == c then found(r, a) else H.cast.leave(a) end end
  end
  function R.tick(r, here)                          -- twice a second
    if r.waiting and not r.inside and not r.hold then
      local p = r.waiting
      r.waiting = nil
      vh.after(0, function()
        if H.run ~= r then return end
        if H.cast.count("friend") < H.people.ALONG then H.people.along(p, H.herd.place(5, 20) or {x = here.x + 1.5, y = here.y, z = here.z - 1}) else vh.notify("Outbreak: " .. p.name .. " goes to your shelter") end
      end)
    end
    local c = r.call
    if not c then return end
    if c.member and c.room and not r.inside then H.cast.leave(c.member) c.member = nil end      -- you went out without them
    if not c.member and r.minute >= c.till then return away(r, "the radio is silent. " .. c.person.name .. " could not wait") end
    if not c.room and not c.member and not c.making and S.far(c.at, here) < 60 then
      c.making = true
      vh.after(0, function()
        local a = H.run == r and r.call == c and H.cast.make{models = H.people.models(c.person), at = c.at, kind = "caller", life = 60}
        c.making = nil
        if a then found(r, a) end
      end)
    end
  end
  H.closing[#H.closing + 1] = function(r) if r.call then away(r) end r.waiting = nil end
  return R
end
