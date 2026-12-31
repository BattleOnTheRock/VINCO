-- What happens in the campaign besides the undead: a radio call, a supply drop, a bell that draws them all, the last patrol, a silent night.
-- One thing a day at most, and a call on the radio.
return function(vh, H)
  local n, S, log = H.n, H.S, H.log
  local E = {}
  local COPS = {"s_m_x_ca_policeambient_00", "s_f_x_ca_policeambient_00"}
  local BOX = {"prop_am_ammo_crate_01a", "prop_am_con_crate_01a"}
  -- What a day brings: "drop", "bell", "patrol", "still" or nil. dice 0 to 1. Pure.
  function E.plan(day, dice)
    if day < 2 then return nil end
    if dice < 0.32 then return "drop" elseif dice < 0.52 then return "bell" elseif dice < 0.68 then return "patrol" elseif dice < 0.74 and day >= 5 then return "still" end
  end
  local function mark(r, at) local e = r.event e.at = at e.mark = vh.marker_add({x = at.x, y = at.y, z = at.z}, "objective") end
  local function clear(r)
    local e = r and r.event
    if not e then return end
    r.event = nil
    if e.mark then vh.marker_remove(e.mark) end
    if e.prompt then vh.note_close(e.prompt) end
    if e.box and S.there(e.box) then vh.release(e.box) end
  end
  E.clear = clear
  local function where(near, far)
    local me = S.me()
    local at = H.herd.place(near, far)
    return at, at and me and H.play.points(math.atan(S.pos(me).x - at.x, at.y - S.pos(me).y)) or "north"
  end

  local START = {}
  function START.drop(r)
    local at, side = where(140, 280)
    if not at then return false end
    local key
    for _, name in ipairs(BOX) do key = key or vh.find_model(name) end
    r.event = {kind = "drop"}
    local e = r.event
    mark(r, at)
    H.senses.make(at, 130, 40, "the drop")
    vh.note{kind = "info", title = "Outbreak", seconds = 10, text = "A supply drop came down to the " .. side .. ". You are not the only one who heard it"}
    e.key, e.till = key, r.minute + 120
    return true
  end
  function START.bell(r)
    local at, side = where(110, 220)
    if not at then return false end
    r.event = {kind = "bell", at = at, till = r.minute + 14}
    vh.note{kind = "info", title = "Outbreak", seconds = 10, text = "A church bell rings to the " .. side .. ". All of them go there. Keep away, or use the time"}
    return true
  end
  function START.patrol(r)
    local at, side = where(90, 160)
    if not at then return false end
    r.event = {kind = "patrol", till = r.minute + 40, beaten = r.stats.beaten}
    mark(r, at)
    vh.note{kind = "info", title = "Outbreak", seconds = 10, text = "Two officers still hold a crossing to the " .. side .. ". They will not hold it long"}
    return true
  end

  local TICK = {}
  function TICK.drop(r, e, here)
    local d = S.far(e.at, here)
    if r.minute > e.till and d > 60 then vh.notify("Outbreak: the supply drop is gone") return clear(r) end
    if d < 90 and not e.made and not r.inside then
      e.made = true
      vh.after(0, function()
        if H.run ~= r or r.event ~= e then return end
        e.box = e.key and vh.spawn_object(e.key, {x = e.at.x, y = e.at.y, z = e.at.z + 0.2}) or nil
        if H.run ~= r or r.event ~= e then if e.box and S.there(e.box) then vh.release(e.box) end return end
        if e.box and S.there(e.box) then n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", e.box, true) end
        local share = 1
        if r.camp.day >= 11 and math.random() < 0.6 then
          e.gang = true
          H.rivals.meet(r, e.at, function(how)
            e.gang = nil
            if how == "share" then share = 0.5 elseif how == "go" then vh.notify("Outbreak: they take it") clear(r) end
            e.share = share
          end)
        end
      end)
    end
    if d < 3.5 and not e.gang and not e.prompt and not r.search and e.made then
      e.prompt = vh.prompt{text = "Open the supply drop", at = {x = e.at.x, y = e.at.y, z = e.at.z + 1}, radius = 3.5, on_use = function()
        if e.gang or r.event ~= e then return end
        vh.note_close(e.prompt) e.prompt = nil
        H.loot.search{at = e.at, ms = 5000, reach = 30, name = "Opening the drop", done = function()
          local list = H.loot.roll("drop", math.random)
          if e.share == 0.5 then for k, v in pairs(list) do list[k] = math.ceil(v / 2) end end
          H.loot.give(list)
          clear(r)
        end}
      end}
    elseif e.prompt and d > 6 then vh.note_close(e.prompt) e.prompt = nil end
  end
  function TICK.bell(r, e)
    if r.minute > e.till then vh.notify("Outbreak: the bell is silent") return clear(r) end
    if not e.rangAt or r.ms - e.rangAt > 5000 then e.rangAt = r.ms H.senses.make(e.at, 260, 8, "bell") end
  end
  function TICK.patrol(r, e, here)
    local d = S.far(e.at, here)
    if not e.made then
      if r.minute > e.till then vh.notify("Outbreak: the last patrol has fallen") return clear(r) end
      if d < 80 and not r.inside then
        e.made, e.left = true, 0
        vh.after(0, function()
          for i = 1, 2 do
            if H.run ~= r or r.event ~= e then return end
            local a = H.cast.make{models = COPS, at = {x = e.at.x + i * 2 - 3, y = e.at.y, z = e.at.z}, kind = "patrol", life = 90, gun = "weapon_pistol"}
            if a then
              e.left = e.left + 1
              a.step = function(q) if not H.cast.fight(q, 30) and q.task ~= "stand" then q.task = "stand" n("TASK::TASK_STAND_STILL", q.ped, -1) end end
              a.onFell = function() e.left = e.left - 1 if e.left <= 0 and r.event == e then vh.notify("Outbreak: the last patrol has fallen") clear(r) end end
              a.onLeft = function() e.left = e.left - 1 if e.left <= 0 and r.event == e then clear(r) end end
            end
            vh.wait(300)
          end
          if e.left == 0 and r.event == e then return clear(r) end
          e.from, e.beaten = r.ms, r.stats.beaten
          for _ = 1, 4 do                           -- the ones they hold off
            if H.run ~= r or r.event ~= e then return end
            local a = math.random() * 2 * math.pi
            local m = H.herd.count() < H.herd.cap() and H.herd.make("shambler", {x = e.at.x + math.cos(a) * 22, y = e.at.y + math.sin(a) * 22, z = e.at.z})
            if m then H.dead.up(m) end
            vh.wait(400)
          end
        end)
      end
      return
    end
    if e.from and d < 35 and (r.stats.beaten - e.beaten >= 3 or r.ms - e.from > 90000) then
      vh.note{kind = "receipt", title = "The last patrol", seconds = 10, text = "Thank you. We pull out now. Take this, and stay off the main roads"}
      H.loot.give{ammo = 2, medicine = 1, water = 1}
      for _, a in ipairs(H.cast.list) do if a.kind == "patrol" then a.onFell = nil a.step = function(q) if q.task ~= "go" then q.task = "go" n("TASK::TASK_WANDER_STANDARD", q.ped, 10.0, 0) end end end end
      clear(r)
    elseif d > 200 then H.cast.clear("patrol") clear(r) end
  end

  -- ---------------------------------------------------------------- called by the campaign
  function E.begin(r)                               -- a new day, or the campaign goes on
    r.today = E.plan(r.camp.day, math.random())
    r.eventAt, r.callAt = r.minute + 25 + math.random(40), r.minute + 10 + math.random(60)
    r.wantsCall = math.random() < (#r.camp.people == 0 and 0.9 or 0.55)
    r.still = nil
  end
  function E.morning(r, again)                     -- again: the same day once more (Film), so nobody was at your store
    clear(r)
    H.radio.away(r)
    r.news = nil
    if not again and r.camp.day >= 12 and math.random() < 0.15 and not H.helped("guard") then      -- a gang was at your store
      local c = 0
      for k, v in pairs(r.camp.store) do local by = math.floor(v * 0.15) r.camp.store[k] = v - by c = c + by end
      if c > 0 then r.news = "Somebody was at your store. A guard would have heard them" end
    end
    E.begin(r)
  end
  function E.part(r, part)
    if part ~= "night" then return end
    if r.today == "still" then r.still, r.today = true, nil vh.note{kind = "info", title = "Outbreak", seconds = 10, text = "It is quiet tonight. Not one of them. Why?"} end
    H.radio.away(r, r.call and "the radio is silent")
  end
  function E.tick(r)
    local me = S.me()
    if not me then return end
    if not r.eventAt then E.begin(r) end
    local here = S.pos(me)
    H.radio.tick(r, here)
    if r.wantsCall and r.minute >= r.callAt and r.minute < H.camp.EVENING and not r.inside then r.wantsCall = false H.radio.new(r) end
    if r.today and START[r.today] and r.minute >= r.eventAt and not r.event and not r.inside then
      local kind = r.today
      r.today = nil
      if not START[kind](r) then log("no place for: %s", kind) end
    end
    local e = r.event
    if e then TICK[e.kind](r, e, here) end
  end
  H.closing[#H.closing + 1] = clear
  return E
end
