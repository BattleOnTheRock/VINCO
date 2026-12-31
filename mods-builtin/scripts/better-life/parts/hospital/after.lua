-- Hospital, what comes after it: a sick note, tablets with a plan, the check-up that finds out whether you kept to it, a cast for a cracked bone,
-- and one way to give something back: your blood. The switch "What comes after the hospital" is for all of it. All of it is kept for each of the
-- two you play, and forgotten when an older save is loaded in which it has not happened yet.
--   sick note   "sick_note" {from, day, till, place}: Work takes it, the sick call is free then. Said again to "sick_note_ask" and every minute
--   tablets     four, one every twelve hours of the game: a yes or no. Later is fine once; then it counts as missed. Each one helps a little
--   check-up    asks whether you took them, and sees whether that is true. "medicine_plan" {from, left, missed, done} for the one of Injuries
--   cast        three days: do not run on it. Then it is taken off at any hospital; who ran a lot keeps it two days longer
--   blood       healthy, sober and not within five days: forty minutes, a tenth of your health, and a letter when it was used
return function(vh, H)
  local S, n = H.S, H.n
  local A = {}
  local DOSES, EVERY, LATE = 4, 720, 180         -- how many; minutes of the game between two; how long "later" lasts
  local CAST, LONGER, STRAINS = 3, 2, 2          -- days; days more; how often you may run on it
  local GIVE = 5                                 -- days between two donations
  local DAYS = {dress = 1, full = 2, night = 3}
  local me = {}                                  -- {note = {day, till, place}, plan = {left, next, missed, taken, day, place}, cast = {day, till, strain, place}, blood = {day, count, used}}
  local who
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function keep() H.whose.set("after", me) end
  local function read()                          -- somebody else is played, or an older save is there
    if who ~= H.whose.now() then
      who = H.whose.now()
      me = H.whose.get("after")
      if type(me) ~= "table" then me = {} end
    end
    local today = S.day()
    local gone
    for _, k in ipairs({"note", "plan", "cast", "blood"}) do
      local v = me[k]
      if v ~= nil and (type(v) ~= "table" or whole(v.day) > today or k == "note" and whole(v.till) < today or k == "plan" and today - whole(v.day) > 8 or k == "cast" and today - whole(v.till) > 2) then
        me[k], gone = nil, true
        if k == "cast" then S.undate("cast") end
      end
    end
    if gone then keep() end
    return me
  end

  -- ---------------------------------------------------------------- the sick note
  local toldAt = -1e9
  local function tellNote()
    toldAt = vh.ticks()
    local v = read().note
    if v then vh.emit("sick_note", {from = "hospital", day = v.day, till = v.till, place = v.place}) end
  end
  vh.on("sick_note_ask", tellNote)
  local function write(c)
    local days = c.v.op and 4 or DAYS[c.v.care] or 1
    me.note = {day = S.day(), till = S.day() + days - 1, place = c.h.name}
    keep()
    tellNote()
    vh.notify(c.h.doctor .. ": here is your sick note. " .. (days == 1 and "It is for today" or "It is for " .. days .. " days, today included"))
  end

  -- ---------------------------------------------------------------- tablets
  local function tellPlan(done)
    local p = me.plan
    vh.emit("medicine_plan", {from = "hospital", left = p and p.left or 0, missed = p and p.missed or 0, done = done == true or p ~= nil and p.left == 0})
  end
  function A.plan(place)                         -- a new box, whatever was left of the last one
    read()
    me.plan = {left = DOSES, next = S.minute() + EVERY, missed = 0, taken = 0, day = S.day(), place = place}
    keep()
    tellPlan()
    vh.notify("Hospital: four tablets, one every twelve hours. You are reminded")
  end
  local panel
  local function dose(p)
    local number = DOSES - p.left + 1
    p.due = nil
    panel = vh.call{name = "Your tablets", text = "It is time for number " .. number .. " of " .. DOSES .. ".", yes = "Take it", no = "Later", seconds = 20, on_answer = function(id)
      panel = nil
      if me.plan ~= p then return end
      if id ~= "yes" then
        if p.late then p.left, p.missed, p.late, p.next = p.left - 1, p.missed + 1, nil, p.next + EVERY H.log("a tablet missed")
        else p.late, p.next = true, S.minute() + LATE end
      else
        p.left, p.taken, p.late, p.next = p.left - 1, p.taken + 1, nil, S.minute() + EVERY
        vh.emit("medicine", {cold = 24})
        local ped = H.me()
        if H.drank() then vh.emit("calm", {by = -0.1}) vh.notify("Hospital: tablets and drink do not go together. You feel sick")
        elseif ped then H.gain(ped, 0.05) end
      end
      keep()
      tellPlan()
      if p.left == 0 then vh.notify("Hospital: that was the last tablet" .. (p.missed > 0 and ". You missed some" or "")) end
    end}
  end

  -- ---------------------------------------------------------------- the check-up asks for them
  function A.check(h, ped, good, name)           -- true: the question is asked here. good(text) ends it as before, with full health
    local p = read().plan
    if not H.cfg.after or not p or p.taken + p.missed == 0 then return false end
    local shown = vh.talk{name = name, ped = ped, level = 4, seconds = 30, text = "Before I look at it: did you take the tablets, all of them?",
      options = {{id = "yes", text = "Every one of them."}, {id = "no", text = "Not all, I must say."}}, on_answer = function(id)
        if id == nil or p.missed == 0 then
          me.plan = nil keep() tellPlan(true)
          H.clear()
          return good(p.missed == 0 and "you kept to the plan, and it shows. Full health, nothing to pay" or "the check-up looks good. Full health, nothing to pay")
        end
        if id == "yes" then
          vh.emit("calm", {by = -0.1})
          vh.notify(name .. ": your blood says something else. I need the truth, or I cannot help you")
        else vh.notify(name .. ": thank you for saying so. Then we begin again") end
        A.plan(h.name)
        good(id == "yes" and "a new box, and this time all of them" or "a new box, on the house. Full health, nothing to pay", id == "yes" and 0.85 or nil)
      end}
    return shown ~= nil
  end

  -- ---------------------------------------------------------------- the cast
  local function castDate() if me.cast then S.date("cast", "The cast comes off: any hospital", me.cast.till, 10, H.spot()) end end
  vh.on("date_ask", function() read() castDate() end)
  local ranFor = 0
  local function watchCast(p)
    local k = me.cast
    if not k then ranFor = 0 return end
    ranFor = n("TASK::IS_PED_SPRINTING", p) == true and ranFor + 1 or math.max(0, ranFor - 1)
    if ranFor < 6 then return end
    ranFor = -60                                 -- a minute until it counts again
    k.strain = k.strain + 1
    keep()
    H.log("ran on the cast: " .. k.strain)
    vh.notify("Hospital: " .. (k.strain == 1 and "do not run on that cast. It sets the bone back" or k.strain > STRAINS and "you ran on it too often. It will take longer" or "you run on the cast again"))
  end
  function A.cast(place)
    read()
    me.cast = {day = S.day(), till = S.day() + CAST, strain = 0, place = place}
    keep()
    castDate()
  end
  local function off(h)                          -- it is to come off
    local k = me.cast
    if k.strain > STRAINS and not k.longer then
      k.till, k.longer, k.strain = S.day() + LONGER, true, 0
      keep() castDate()
      return vh.notify(h.doctor .. ": you walked and ran on it as if nothing was. Two days more, and this time keep still")
    end
    me.cast = nil keep() S.undate("cast")
    local ped = H.me()
    if ped then H.gain(ped, 1.0) end
    vh.emit("calm", {by = 0.2})
    vh.notify(h.doctor .. ": it has grown together well. Thin, but yours. Nothing to pay")
  end

  -- ---------------------------------------------------------------- your blood
  local function bloodWhy()
    local ped = H.me()
    local b = me.blood
    if b and S.day() - whole(b.day) < GIVE then return "Not before " .. GIVE - (S.day() - whole(b.day)) .. " more days" end
    if H.drank() then return "Not after a drink" end
    if me.cast or me.plan and me.plan.left > 0 or me.note then return "Not while you are being treated" end
    if not ped or H.hurt(ped) > 20 then return "You need your blood yourself" end
  end
  local function give(h)
    local shown = vh.talk{name = h.doctor, ped = H.doctor(h), level = 4, seconds = 30, text = "That is kind of you. Forty minutes, then you sit for a while. Have you eaten today?",
      options = {{id = "yes", text = "Yes, go on."}, {id = "no", text = "Not yet."}, {id = "back", text = "Maybe another time."}}, on_answer = function(id)
        if id ~= "yes" and id ~= "no" then return end
        H.pass(h, "You give blood", 40, function(ped)
          if id == "no" then vh.emit("fed", {food = 0.3, drink = 0.3, kind = "food", what = "a sandwich"}) else vh.emit("fed", {food = 0.1, drink = 0.3, kind = "food", what = "a biscuit and juice"}) end
          H.take(ped, 0.1)
          me.blood = {day = S.day(), count = (me.blood and whole(me.blood.count) or 0) + 1}
          keep()
          S.deed("donation", {points = 3, seen = "witness"})
          vh.emit("calm", {by = 0.25})
          H.log("gave blood, number " .. me.blood.count)
          vh.notify(h.doctor .. ": thank you. Drink something, and do not run about today")
        end)
      end}
    if not shown then vh.notify("Hospital: not now") end
  end
  local USED = {"It went to somebody who was hurt in a crash. They are out of danger.", "It was used in an operation at night. It went well.", "A mother needed it after a birth. Both of them are fine."}
  local function letter()
    local b = me.blood
    if not b or b.used or S.day() - whole(b.day) < 2 or S.hour() < 10 then return end
    b.used = true
    keep()
    vh.emit("mail", {from = "hospital", id = "blood:" .. b.day, sender = "Blood bank", subject = "your donation", text = "Your blood was used. " .. USED[(whole(b.count) + whole(b.day)) % #USED + 1] .. " Thank you."})
  end

  -- ---------------------------------------------------------------- at the door, at the end of a visit, in the documents
  function A.door(h, options)                    -- more to choose at the entrance or in the hall
    read()
    if not H.cfg.after then return end
    if me.cast and S.day() >= me.cast.till then options[#options + 1] = {id = "cast", text = "Have the cast taken off", right = "free"} end
    if #options < 6 then options[#options + 1] = {id = "blood", text = "Donate blood", right = "40 minutes", why = bloodWhy()} end
  end
  function A.chose(h, id)
    if id == "cast" and me.cast then off(h) return true end
    if id == "blood" then give(h) return true end
  end
  function A.home(c, options)                    -- what you may take home besides; again after each, until nothing is left
    local v = c.v
    read()
    v.got = v.got or {}
    if v.found == "crack" and v.care ~= "dress" and not v.cast then v.cast = true A.cast(c.h.name) vh.notify(c.h.doctor .. ": the cast stays on for three days. Do not run on it") end
    options[#options + 1] = {id = "note", text = "A sick note for work", right = "free"}
    for i = #options, 1, -1 do if v.got[options[i].id] then table.remove(options, i) end end
  end
  function A.took(c, id)                         -- true: ask once more
    if not id or id == "go" then return false end
    c.v.got[id] = true
    if id == "note" then write(c) elseif id == "medicine" then A.plan(c.h.name) end
    return true
  end
  function A.papers(list)
    read()
    if me.note then
      list[#list + 1] = {id = "note", group = "Health", name = "Sick note", sub = me.note.place, items = {{kind = "text", text = "Not fit for work. Days left, today included: " .. me.note.till - S.day() + 1 .. "."}}}
    end
    if me.plan and me.plan.left > 0 then
      list[#list + 1] = {id = "plan", group = "Health", name = "Tablets", sub = me.plan.place, items = {{kind = "text", text = "One every twelve hours. Taken: " .. me.plan.taken .. ", missed: " .. me.plan.missed .. ", left: " .. me.plan.left .. "."}}}
    end
    if me.blood then list[#list + 1] = {id = "donor", group = "Health", name = "Blood donor card", sub = "Donations: " .. whole(me.blood.count), items = {{kind = "text", text = "You may give again " .. GIVE .. " days after the last time."}}} end
  end
  function A.tick(p)                             -- once a second
    if not H.cfg.after then return end
    read()
    if vh.ticks() - toldAt > 60000 then tellNote() end
    letter()
    watchCast(p)
    local d = me.plan
    if not d or d.left <= 0 or panel or S.minute() < d.next then return end
    if S.minute() - d.next > 1440 then           -- asleep, in prison, in a mission: the day is gone
      d.left, d.missed, d.next, d.late = d.left - 1, d.missed + 1, d.next + EVERY, nil
      keep() tellPlan()
      return
    end
    if S.free() and not H.case() and not H.busy() then dose(d) end
  end
  function A.stop() if panel then vh.note_close(panel) panel = nil end end
  function A.now() return read() end
  return A
end
