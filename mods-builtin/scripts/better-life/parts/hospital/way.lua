-- Hospital, the way through: the desk, what the examination finds, the big treatment that needs your yes, the night on the ward, and what
-- comes of leaving too early. main.lua asks the questions as before (visit); this file says what is in them. The switch "The long way through
-- the hospital" is for all of it; off, the visit is the three questions of old.
--   desk          sorts you by how bad it is: that is your wait. Whoever waits may be asked to let somebody go first
--   examination   there may be more than you see (v.hidden). A look finds a rib and a concussion, an X-ray the bone, a splinter, a bleeding
--                 inside. Not found but suspected: the doctor asks for a picture. Not found at all: you may hear of it the next day
--   operation     for a splinter or a bleeding: what can go wrong is said before your yes. Drink counts, and so does what you told the doctor
--   night         two small things happen on the ward: the next bed, the nurse, the television with what the paper says, whoever you once brought
--   against       leaving with something open: "relapse" in the store of the one you play: hours later it opens again, slowly, never below 35 %
return function(vh, H)
  local S, n = H.S, H.n
  local W = {}
  local FLOOR, DRAIN = 0.35, 0.25                -- a relapse takes a quarter of your health, a percent a second, and stops at this share
  local OP = {piece = true, inside = true}
  local LOOK, XRAY = {rib = true, head = true}, {rib = true, crack = true, piece = true, inside = true}
  local FROM = {shot = {"piece", "inside"}, stab = {"inside", "piece"}, blow = {"head", "rib"}, fall = {"crack", "head", "rib"}, sprain = {"crack"}, crash = {"rib", "head", "inside"}, graze = {"piece"}}
  local ANY = {"rib", "head", "crack"}
  local FOUND = {
    rib = "One rib is cracked. It heals by itself, but it will hurt when you laugh.", crack = "There is a fine crack in the bone. It needs a cast.",
    head = "You have a concussion. Somebody should look after you for a night.", piece = "There is still a splinter in the wound. It has to come out.",
    inside = "You are bleeding inside. That does not stop by itself."}
  local WITHOUT = {piece = "Left inside, it will fester.", inside = "Without it you will be back tomorrow, and worse."}
  local AGAIN = {rib = "The rib hurts with every breath", crack = "It hurts more with every step. There was more to it", head = "Your head is spinning again",
    piece = "The wound is hot and swollen", inside = "You feel weak and cold. It bleeds inside", wound = "The wound has opened again"}
  local function roll() return math.random() end
  local function pick(list) return list[math.min(#list, 1 + math.floor(roll() * #list))] end
  local television
  vh.on("news", function(_, v) if type(v) == "table" and type(v.text) == "string" and #v.text > 3 then television = v.text:sub(1, 160) end end)

  -- ---------------------------------------------------------------- the desk
  function W.desk(c, k, wounds)                  -- -> {first, minutes, text}; k: how many are before you
    if c.hurt >= 60 or wounds > 1 or c.lying then return {first = true} end
    local again = W.old() ~= nil
    if c.hurt >= 30 or again then return {minutes = math.min(60, 15 * k), text = "The desk: that should not wait long."} end
    return {minutes = math.min(120, 30 * k), text = "The desk: that can wait a little.", late = true}
  end
  local function say(c, o, fn)                   -- somebody says something to you; nothing on the screen: as if you had not answered
    o.level, o.seconds = 4, 25
    o.on_answer = function(id) if H.case() ~= c then return end c.panel = nil fn(id) end
    c.panel = vh.talk(o)
    if not c.panel then fn(nil) end
  end
  function W.meanwhile(c)                        -- your turn has come: true when something is asked first
    local v = c.v
    if not v.late or v.asked or roll() >= 0.5 then v.asked = true return false end
    v.asked = true
    say(c, {name = "The desk", text = "It would be your turn. But somebody with pain in the chest has just come in. May they go first?", options = {{id = "yes", text = "Of course."}, {id = "no", text = "I have waited long enough."}}}, function(id)
      if id ~= "yes" then return H.visit(c) end
      S.deed("favour", {points = 1, seen = "witness"})
      vh.emit("calm", {by = 0.1})
      H.room(c, "You wait a little longer", 25, function() end)
    end)
    return true
  end

  -- ---------------------------------------------------------------- what the examination finds
  local function whole(c)                        -- is there more than you see? Settled once
    local v = c.v
    if v.hidden ~= nil then return end
    local old = W.old()
    if old then v.hidden, v.again = FOUND[old.why] and old.why or false, true return end
    v.hidden = roll() < 0.2 + c.hurt / 200 and pick(FROM[H.kind() or ""] or ANY) or false
  end
  function W.look(c)                             -- after an examination, and again after you told what happened
    local v = c.v
    whole(c)
    local x = v.hidden
    if not x or v.found then return end
    local told = v.told
    if v.again or (v.exam == "xray" and XRAY or LOOK)[x] or x == "head" and told and told.faint then
      v.found, v.hint = x, nil
      return H.log("found: " .. x)
    end
    if v.exam ~= "xray" and (told and told.clear or v.sense == nil and roll() < 0.5) then v.hint = true end
    v.sense = true
  end
  function W.text(c)                             -- what the doctor says of it, or nil: then as always
    local v = c.v
    W.look(c)
    local lied = v.told and v.told.lied and " And I can smell the drink." or ""
    if v.found then return (v.again and "There you are again. " or "") .. FOUND[v.found] .. lied end
    if v.hint then return "Something does not fit. I would like a picture of it." .. lied end
  end
  function W.paper(c) return c.v.found and FOUND[c.v.found] or nil end      -- for the discharge letter
  function W.keeps(c) return c.v.found == "head" end
  function W.offer(c, options, right)            -- right(k): a price as text
    local v = c.v
    if OP[v.found] then
      options[2] = {id = "op", text = "An operation, and a night in bed", right = right("night")}
      table.remove(options, 3)
    elseif v.found == "crack" then options[2].text = "A cast and full treatment, 90 minutes" end
    if v.exam ~= "xray" and not v.found then table.insert(options, {id = "picture", text = "An X-ray first, 30 minutes", right = right("xray")}) end
    return options
  end
  local function open(c)                         -- something is left that ought to be treated: how likely it comes back
    local v = c.v
    if v.care == "night" or v.op then return 0 end
    if OP[v.found] then return 0.8, v.found end
    if v.care == "full" then return v.hidden and not v.found and 0.35 or v.broke and 0.4 or 0, v.hidden or "wound" end
    if v.found == "head" or c.hurt >= 60 or v.care == nil and c.hurt >= 30 then return 0.5, v.found or "wound" end
    return v.hidden and 0.35 or 0, v.hidden or "wound"
  end
  function W.against(c)                          -- would you go against the doctor's advice with only a dressing?
    local v = c.v
    return OP[v.found] or v.found == "head" or c.hurt >= 60
  end

  -- ---------------------------------------------------------------- your yes
  local function operate(c)
    local v, drunk = c.v, c.v.told and (c.v.told.drink or c.v.told.lied)
    local wait = v.told and v.told.drink and 360 or 0
    H.add(c, "operation and a night in bed", H.price("night"))
    H.room(c, "You sleep while they operate", 120 + wait, function(ped)
      v.op, v.care = true, "full"
      v.trouble = roll() < W.risk(c)
      H.cure(c, "op", ped)
      H.log(string.format("operated: %s, trouble afterwards: %s, drink: %s", tostring(v.found), tostring(v.trouble), tostring(drunk)))
      W.night(c, 600 + (v.trouble and 1440 or 0))
    end)
  end
  function W.risk(c)
    local r = c.v.told
    return r and r.lied and 0.25 or r and r.clear and 0.04 or 0.1
  end
  local CHANCE = {[0.25] = "One in four", [0.04] = "One in twenty-five", [0.1] = "One in ten"}
  local function consent(c)
    local v = c.v
    H.ask(c, {title = c.h.name, text = c.h.doctor .. ": It takes two hours, and you sleep through it. " .. CHANCE[W.risk(c)] .. " has a fever afterwards and stays a day longer." .. (v.told and v.told.drink and " We wait six hours, until the drink is gone." or ""),
      note = WITHOUT[v.found] .. " " .. (v.told and v.told.clear and "You told the doctor everything: that makes it safer." or "What you tell the doctor makes it safer."), confirm = "Choose", cancel = "Back",
      options = {{id = "yes", text = "Yes, do it", right = "$" .. H.price("night")}, {id = "no", text = "Let me think about it"}}}, function(id)
        if id == "yes" then operate(c) else H.visit(c) end
      end)
  end
  local function sign(c)
    local v = c.v
    H.ask(c, {title = c.h.name, text = c.h.doctor .. ": I advise against it. " .. (WITHOUT[v.found] or "Somebody should look after you tonight."), note = "Sign here if you leave all the same. You can come back at any time.", confirm = "Choose", cancel = "Back",
      options = {{id = "stay", text = "All right, what do you suggest?"}, {id = "sign", text = "Only the dressing. I sign", right = "$" .. H.price("dress")}}}, function(id)
        if id == "sign" then v.signed = true return H.treat(c, "dress") end
        H.visit(c)
      end)
  end
  function W.chose(c, id)                        -- an answer of the treatment that is this file's: true
    local v = c.v
    if id == "op" then consent(c) return true end
    if id == "dress" and not v.signed and W.against(c) then sign(c) return true end
    if id == "picture" then
      H.add(c, "an X-ray", H.price("xray"))
      H.room(c, "They take a picture", 30, function() v.exam, v.hint = "xray", nil end)
      return true
    end
  end

  -- ---------------------------------------------------------------- the night on the ward
  local BEDS = {{"First time in here? I have been looking at that lamp for nine days.", "Tell me about it.", "I need to sleep now."},
    {"They took my appendix. Do you want to see the scar?", "Go on, then.", "Please do not."}, {"My sister brings soup tomorrow. She always brings too much.", "Keep me a bowl.", "I only want some quiet."}}
  local EVENTS = {}
  function EVENTS.bed(c)
    local t = pick(BEDS)
    return {name = "The next bed", text = t[1], options = {{id = "yes", text = t[2]}, {id = "no", text = t[3]}}}, function(id, w)
      if id == "yes" then vh.emit("calm", {by = 0.15}) w.good = w.good - 0.1 end
    end
  end
  function EVENTS.nurse(c)
    local drink = c.v.told and c.v.told.drink
    return {name = "The night nurse", text = "I look in every few hours. Does it still hurt?", options = {{id = "yes", text = "Yes, it does."}, {id = "no", text = "It is all right."}}}, function(id, w)
      if id == "yes" then
        if drink then vh.notify("The night nurse: with the drink I can only give you something light") end
        w.good = math.min(1, w.good + (drink and 0 or 0.1))
      elseif id == "no" then w.good = w.good - 0.1 end
    end
  end
  function EVENTS.window()
    return {name = "The bed by the window", text = "Somebody snores there, loud enough for the whole floor.", options = {{id = "yes", text = "Throw a slipper"}, {id = "no", text = "Pull the pillow over your ears"}}}, function(id, w)
      if id == "yes" then vh.emit("calm", {by = 0.05}) else w.good = w.good - 0.15 end
    end
  end
  function EVENTS.news()
    if not television then return end
    return {name = "The television in the corner", text = television, options = {{id = "yes", text = "Turn it up"}, {id = "no", text = "Turn it off"}}}, function(id, w)
      if id == "yes" then w.good = w.good - 0.05 else w.good = math.min(1, w.good + 0.05) end
    end
  end
  function EVENTS.visit()
    local name = H.friend()
    if not name then return end
    return {name = name, text = "I heard that you are here. Last time it was me in the bed, and you brought me. How are you?", options = {{id = "yes", text = "Better, now that you ask."}, {id = "no", text = "Tired. But thank you for coming."}}}, function(id)
      vh.emit("calm", {by = id and 0.25 or 0.1})
    end
  end
  function W.night(c, minutes)                   -- called while it is dark, or before a first piece of the night
    local list, left = {}, {"bed", "nurse", "window", "news"}
    if H.friend() then list[1] = "visit" end
    while #list < 2 do
      local k = table.remove(left, math.min(#left, 1 + math.floor(roll() * #left)))
      if k ~= "news" or television then list[#list + 1] = k end
    end
    c.v.ward = {list = list, part = math.floor(minutes / 3), good = 1, minutes = minutes, trouble = c.v.trouble}
  end
  function W.ward(c)                             -- the next piece: some hours, then something that happens; from visit()
    local w = c.v.ward
    if w.passed and w.list[1] then
      w.passed = nil
      local k = table.remove(w.list, 1)
      local o, fn = EVENTS[k](c)
      if not o then return W.ward(c) end
      H.log("on the ward: " .. k)
      return say(c, o, function(id) fn(id, w) W.ward(c) end)
    end
    if not w.list[1] and w.trouble then w.trouble = nil vh.notify(c.h.doctor .. ": you had a fever after the operation. It is over, but we kept you a day longer") end
    H.room(c, c.v.op and "You lie in bed and heal" or "A night in the hospital", w.part, function(ped)
      w.passed = true
      if not c.v.op and not w.begun then H.cure(c, "full", ped) end
      w.begun = true
      if w.list[1] then return end
      c.v.ward = nil
      H.cure(c, "night", ped, math.max(0.5, math.min(1, w.good)), w.minutes)
      c.v.care = "night"
    end)
  end

  -- ---------------------------------------------------------------- you leave, and what comes of it
  local old, who = nil, nil                      -- the store of the one you play, looked at again when it is somebody else
  local function kept()
    if who ~= H.whose.now() then who, old = H.whose.now(), H.whose.get("relapse") end
    return type(old) == "table" and old or nil
  end
  local function keep(v) old = v H.whose.set("relapse", v) end
  function W.old() local r = kept() return r and r.done and S.minute() - r.at < 4320 and S.minute() >= r.at and r or nil end      -- it came back: for three days
  function W.left(c)                             -- the visit ends: -> a word for it, or nil
    local v = c.v or {}
    if not v.exam then                           -- hurt, and gone again without letting anybody look at it
      if c.hurt >= 45 and not v.care then keep({at = S.minute() + 480 + math.floor(roll() * 720), why = "wound", hurt = c.hurt}) H.log("left without an examination: it comes back") end
      return
    end
    if v.ward then v.ward, v.care, v.broke = nil, v.care or "full", true end      -- in the middle of the night
    W.look(c)
    local risk, why = open(c)
    if (v.care == "full" or v.care == "night") and risk == 0 then keep(nil) return end
    if risk > 0 then                             -- always, since 2026-12-29: until then it was a matter of luck
      keep({at = S.minute() + 480 + math.floor(roll() * 720), why = why or "wound", hurt = c.hurt})
      H.log(string.format("left with %s open: it comes back in %d minutes of the game", tostring(why), kept().at - S.minute()))
    end
    if v.signed or v.broke or v.care == nil and (OP[v.found] or c.hurt >= 60) then return "against the doctor's advice" end
  end
  -- What was left half done costs more in the end than all of it at once would have: the treatment, and what has become of it meanwhile.
  local MORE = {dress = 4.5, full = 1.8, night = 1.5}
  function W.dearer(k) return W.old() and MORE[k] or 1 end
  function W.clear() keep(nil) end               -- the check-up went well
  local said, taken = nil, 0
  function W.tick(p)                             -- once a second
    local r = kept()
    if not r then return end
    local now = S.minute()
    if r.done then if now - r.at > 4320 or now < r.at then keep(nil) end return end
    if r.at - now > 1440 or now - r.at > 2880 then return keep(nil) end      -- an older save, or too long ago
    if now < r.at or H.case() or H.busy() or not S.free() or not H.cfg.way then return end
    local h, max = H.life(p)
    if said ~= r then
      if h < max * (FLOOR + 0.1) then return end      -- you have worse to do
      said, taken = r, 0
      H.log("it comes back: " .. r.why)
      vh.note{kind = "alarm", title = "You left the hospital too early", text = (AGAIN[r.why] or AGAIN.wound) .. ". A doctor should look at it.", seconds = 12}
    end
    local step = math.max(1, math.floor(max * 0.01))
    if taken >= DRAIN * max or h - step < max * FLOOR then r.done, r.at = true, now keep(r) return end
    taken = taken + step
    n("ENTITY::SET_ENTITY_HEALTH", p, h - step, nil, false, false)
    vh.emit("health_taken", {by = step})
  end
  return W
end
