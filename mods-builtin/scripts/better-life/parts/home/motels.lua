-- Motel rooms for a day: rooms the game has itself, behind a real door with a lock. You pay at the door, in cash or from the account, and
-- the room is yours for 24 hours of the game: sleep, shower, change your clothes. In testing. Part of parts/home (estate.lua loads it and
-- shares the table A). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   rooms     only those that were walked into on 26 December 2026: furnished, lit, the floor holds you, the game knows the lock. Left out:
--             the Starlet (boarded up, and number 06 is the safehouse of the story), Sweetbay Inn (rooms of a mission), a room at the Big
--             Day somebody sleeps in, one at the Sunlite with traces of a shooting, two at the Manatee that are stores
--   the door  is unlocked for you as long as the room is yours, and locked again once you are outside and the time is up. Nobody is ever
--             locked in. A door that is open already belongs to somebody else at that moment: a mission, the game. Then nothing is offered
--   strangers a room somebody is in is not let
return function(vh, A)
  local H, S, G = A.H, A.S, {}
  local DAY, REACH, TELL = 1440, 2.4, 60          -- minutes of the game; metres from the door; minutes before the end you are reminded
  -- Door, and the way in (reckoned by us from the game's files, checked in the game on 26 December 2026).
  G.ROOMS = {
    {id = "bigday103", motel = "Big Day Motel", nr = "103", area = "Ambrosia", x = -2780.90, y = 4542.80, z = 22.90, ix = 0.966, iy = -0.260, price = 60},
    {id = "bigday105", motel = "Big Day Motel", nr = "105", area = "Ambrosia", x = -2782.90, y = 4535.20, z = 22.90, ix = 0.966, iy = -0.260, price = 60},
    {id = "bigday109", motel = "Big Day Motel", nr = "109", area = "Ambrosia", x = -2787.00, y = 4519.90, z = 22.90, ix = 0.966, iy = -0.260, price = 60},
    {id = "easyinn", motel = "Easy Inn", area = "Port Gellhorn", x = -6104.90, y = 4371.60, z = 15.30, ix = 0.936, iy = -0.352, price = 40},
    {id = "velvetpalm", motel = "Velvet Palm Motel", area = "Vice City", x = -1132.90, y = -970.00, z = 4.30, ix = 0.349, iy = 0.937, price = 140},
  }
  local BY = {}
  for _, r in ipairs(G.ROOMS) do BY[r.id] = r end
  local function n(name, ...) return vh.native(name, ...) end
  local function on() return H.cfg().motels ~= false and vh.has("doors_near") and vh.has("door_lock") end
  local function cost(r) return S.cost(r.price) end
  local function title(r) return r.nr and r.motel .. ", " .. r.nr or r.motel end
  local my = vh.store.get("motel", nil)           -- {id, from, till = minutes of the game, told, late}
  if type(my) ~= "table" or not BY[my.id] or not tonumber(my.till) or not tonumber(my.from) then my = nil end
  local function save() if my then vh.store.set("motel", my) else vh.store.delete("motel") end end
  function G.mine() return my and BY[my.id], my end
  function G.left() return my and my.till - S.minute() or 0 end      -- minutes
  local function hours() local left = math.max(0, G.left()) // 1 return string.format("%d h %02d min", left // 60, left % 60) end

  -- ---------------------------------------------------------------- the room and its door
  local function roomOf(r) local v = n("INTERIOR::GET_INTERIOR_AT_COORDS", {x = r.x + r.ix * 2, y = r.y + r.iy * 2, z = r.z + 1.0}) return v and v ~= 0 and v or nil end
  local function within(r, ped) local room = roomOf(r) return room ~= nil and n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) == room end
  function G.inside()                             -- the room that is yours, while you are in it
    local ped = my and S.me()
    local r = ped and BY[my.id]
    return r and A.flat(S.pos(ped), r) < 15 and within(r, ped) and r or nil
  end
  local function doorOf(r)
    local best
    for _, d in ipairs(vh.doors_near(r.x, r.y, r.z, 2.0) or {}) do if d.lockable and not d.fixed and (not best or d.far < best.far) then best = d end end
    return best
  end
  local function somebody(r)
    local room = roomOf(r)
    for _, q in ipairs(room and vh.nearby_people(20, 24) or {}) do if n("INTERIOR::GET_INTERIOR_FROM_ENTITY", q) == room then return true end end
    return false
  end
  local opened, tries = nil, 0                    -- the door we unlocked: its id
  local loaded = vh.ticks()                       -- when the last save was loaded, or the menu began
  local shutBy = {}                               -- doors you locked yourself with the part Doors: they stay shut
  vh.on("door_set", function(_, v) if type(v) == "table" and v.id then shutBy[tostring(v.id)] = v.locked == true or nil end end)
  local function lock() if opened then vh.door_lock(opened, true) end opened, tries = nil, 0 end
  local function keepOpen(r, p)                   -- a script of the game may lock it again, so it is looked at while you are near
    if A.flat(p, r) > 60 then return lock() end
    local d = doorOf(r)
    if not d or shutBy[tostring(d.id)] then return end
    if not d.locked then
      opened = opened or d.id                     -- after a restart of the menu: it is still open from before
      tries = 0
    elseif tries < 40 then
      tries = tries + 1
      if vh.door_lock(d.id, false) then opened = d.id end
    end
  end

  -- ---------------------------------------------------------------- the key on offer
  local key                                       -- {id, what}
  local function close() if key then vh.note_close(key.id); key = nil end end
  local function offer(what, spec)
    if key and key.what == what then return end
    close()
    local id = vh.prompt(spec)
    if id then key = {id = id, what = what} end
  end

  -- ---------------------------------------------------------------- renting
  local function whyNot(r)                        -- asked again when you have chosen: a question may stay open for a while
    local ped = S.me()
    if not on() then return "it is switched off" end
    if not ped or not S.free() or S.engaged() or H.busy() or not n("PED::IS_PED_ON_FOOT", ped) then return "not just now" end
    local p, d = S.pos(ped), doorOf(r)
    if A.flat(p, r) > REACH + 2 then return "stand at the door for that" end
    if not d or not d.locked or not roomOf(r) then return "this room is not to let at the moment" end
    if somebody(r) then return "somebody is in this room" end
  end
  local function pay(r, pot, more)
    local why = A.pay(cost(r), {kind = "motel", k = r.id, text = "Motel room", pot = pot, more = more})
    if why then A.say("not paid - " .. why) end
  end
  function A.DONE.motel(d, ok)                    -- the money is there, or it never came
    local r = BY[d.k]
    if not r then return "back" end
    if not ok then return A.say("no room - the bank did not book the payment") end
    local now = S.minute()
    if my and my.id == r.id then my.till, my.told, my.late = math.max(my.till, now) + DAY, nil, nil
    elseif my then return "back"                  -- another one became yours meanwhile
    else my = {id = r.id, from = now, till = now + DAY} end
    save()
    close()
    vh.note{kind = "receipt", title = title(r), text = d.more and "One more night. The room stays yours" or "The room is yours for 24 hours. The door is open", amount = "- " .. A.money(d.sum)}
    if not d.more then vh.emit("diary_line", {from = "home", text = "A room at a motel: " .. r.motel}) end
  end
  local function panel(r)
    local sum, cash, b = cost(r), vh.cash() or 0, A.bank() or 0
    H.W.decide{title = title(r), window = {icon = "home", look = "counter", sub = "To let", right = "Account " .. A.money(b), facts = {{"A night", A.money(sum), tone = "good"}, {"Part of town", r.area}, {"In your wallet", A.money(cash)}, "A bed, a shower and a door that locks."}, says = false}, text = "A bed, a shower and a door that locks.", confirm = "Take the room", cancel = "Not now", seconds = 60,
      note = "Yours for 24 hours of the game's clock. When they are over the door is locked, but only once you are outside.",
      options = {{id = "cash", text = "Pay in cash", right = A.money(sum), why = cash < sum and "Not enough cash in your wallet" or nil},
        {id = "bank", text = "Pay from the account", right = A.money(sum), why = A.busy() or not vh.has("bank_take") and "The account can't be reached" or b <= sum and "Not enough in the account" or nil}},
      on_answer = function(id)
        if id ~= "cash" and id ~= "bank" then return end
        local why = my and "you have a room already" or whyNot(r)
        if why then return A.say(why) end
        pay(r, id)
      end}
  end
  local function inRoom(r)                        -- what there is to do in it
    local over, sum = G.left() <= 0 and "Your time is up" or nil, cost(r)
    H.W.decide{title = title(r), window = {icon = "home", look = "counter", sub = "Your room", says = false, facts = {over and {"Your time is up", "", tone = "warn"} or {"Yours for", hours(), tone = "good"}, {"A night", A.money(sum)}}}, text = over and "Your time is up. Pay for another night, or take your things and go." or "What would you like to do?", confirm = "Do it", cancel = "Nothing", seconds = 60,
      options = {{id = "rest", text = "Sleep", why = over}, {id = "shower", text = "Take a shower", why = over},
        {id = "clothes", text = "Change your clothes", why = over or not vh.has("open_wardrobe") and "This needs a newer menu" or nil},
        {id = "more", text = "One more night", right = A.money(sum), why = A.busy() or A.have() < sum and "Not enough money" or G.left() > DAY and "It is paid for two days already" or nil}},
      on_answer = function(id)
        if not id or G.inside() ~= r then return end
        if id == "more" then return pay(r, nil, true) end
        if G.left() <= 0 then return A.say("your time is up") end
        if id == "clothes" then if not vh.open_wardrobe() then A.say("not just now") end
        elseif H.actions[id] then H.actions[id]() end
      end}
  end

  -- ---------------------------------------------------------------- once a second
  local marks, shown                              -- where they are, below; what the map shows now
  local told                                      -- the room you were told about: somebody is in it
  local function over(r)                          -- the time is up and you are outside
    lock()
    my = nil
    save()
    close()
    vh.note{title = title(r), text = "Your time is up. The room is locked again"}
  end
  function G.tick()
    if shown ~= on() then marks() end             -- the settings are read after this file
    local ped = S.me()
    if not ped then return close() end
    if not on() then return G.postpone() end
    local p = S.pos(ped)
    if my then
      local r, inside = BY[my.id], G.inside()
      local back = my.from - S.minute()
      if back > 10 then
        if vh.ticks() - loaded < 60000 then       -- an older save: there this room was never paid for, and the money is back
          vh.log("home: the motel room is from a later save")
          local d = not inside and doorOf(r)
          if d and not d.locked then vh.door_lock(d.id, true) end      -- the door may still stand as it was before the load
          opened, tries = nil, 0
          my = nil
          save()
          return close()
        end
        my.from, my.till = my.from - back, my.till - back      -- somebody set the clock back: what is left of the time stays
        save()
      end
      local left = G.left()
      if left <= 0 and not inside then return over(r) end
      if left <= 0 and not my.late then
        my.late = true
        save()
        vh.note{title = title(r), text = "Your time is up. Pay for another night, or take your things and go"}
      elseif left > 0 and left <= TELL and not my.told then
        my.told = true
        save()
        vh.note{title = title(r), text = "Your room is yours for one more hour"}
      end
      keepOpen(r, p)
      if inside and vh.has("prompt") and not H.busy() and not H.wanted() then return offer("in", {text = "Your room", on_use = function() if G.inside() == r then inRoom(r) end end}) end
      return close()
    end
    if not vh.has("prompt") or not vh.has("decide") then return close() end
    for _, r in ipairs(G.ROOMS) do
      local d = A.flat(p, r)
      if d > 30 and told == r.id then told = nil end
      if d <= REACH and math.abs(p.z - r.z) < 2.5 and (p.x - r.x) * r.ix + (p.y - r.y) * r.iy < 0.3 then      -- in front of it, not behind the wall
        local why = whyNot(r)
        if not why then return offer(r.id, {text = "Rent this room", price = A.money(cost(r)), on_use = function() panel(r) end}) end
        if why:find("^somebody") and told ~= r.id then told = r.id; A.say(why) end
      end
    end
    close()
  end
  function G.postpone() close() if not G.inside() then lock() end end      -- a mission, or switched off: the door is the game's again
  function G.again() opened, tries, shutBy, loaded = nil, 0, {}, vh.ticks() end                  -- a load
  function G.private()                            -- the police take whoever is in there for a burglar
    local r = G.inside()
    return r ~= nil and G.left() > 0
  end
  vh.on_stop(function() if not G.inside() then lock() end end)

  -- ---------------------------------------------------------------- where they are
  marks = function()                              -- on the map of the pause menu, one for each motel
    shown = on()
    if not vh.has("map_places") then return end
    local list, seen = {}, {}
    for _, r in ipairs(on() and G.ROOMS or {}) do
      if not seen[r.motel] then
        seen[r.motel] = true
        list[#list + 1] = {name = r.motel, x = r.x, y = r.y, icon = "bed", colour = "purple", group = "Motel rooms to let", note = "a room for 24 hours, pay at the door", inside = true}
      end
    end
    vh.map_places("motels", #list > 0 and list or nil)
  end
  G.marks = marks
  vh.on("places_ask", function()
    if not on() then return end
    local list = {}
    for _, r in ipairs(G.ROOMS) do list[#list + 1] = {name = title(r), x = r.x, y = r.y, z = r.z} end
    vh.emit("places", {from = "Motels", list = list})
  end)
  function G.page(p)                              -- in the app Homes
    local page = {title = "Motel rooms", {kind = "text", text = "A room of your own for 24 hours of the game's clock: sleep, shower, change your clothes. You pay at its door, in cash or from the account."}}
    if my then
      page[#page + 1] = {kind = "head", text = title(BY[my.id]), sub = "Yours", right = hours()}
    end
    local list = {}
    for _, r in ipairs(G.ROOMS) do list[#list + 1] = {r, p and A.flat(p, r) or 0} end
    table.sort(list, function(a, b) return a[2] == b[2] and a[1].id < b[1].id or a[2] < b[2] end)
    for _, x in ipairs(list) do
      local r = x[1]
      page[#page + 1] = {text = title(r), sub = r.area .. (p and " · " .. H.far(x[2]) or ""), right = A.money(cost(r)), tone = my and my.id == r.id and "good" or nil, on = function()
        vh.emit("guide_to", {name = r.motel, x = r.x, y = r.y, z = r.z, from = "Homes"})
        A.say("the way to " .. r.motel .. " is shown")
      end}
    end
    return page
  end
  return G
end
