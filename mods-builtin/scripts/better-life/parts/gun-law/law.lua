-- The rules of Gun permits, without a single call into the game: main.lua tells them what happens and asks how things stand, and
-- tests/gun_law_test.lua lets 200 days go by with them. All times are minutes of a clock of our own ("clock"), which runs with the
-- game's and stands still while an older save is loaded, so that nothing ends early or twice.
--   my          one drawer for each character, plain data: L.fresh()
--   at          what is known about you: {wanted, warrant, open, probation, convictions, worst, violent, job}
-- A gun is never taken away here. "locked" is only a word; what follows from it is decided in hands.lua and by the officers.

return function(rnd)
  rnd = rnd or math.random
  local DAY = 1440
  local L = {DAY = DAY, VALID = 28, HITS = 10, VISITS = 3, KEPT = 10, wait = 1, bans = true, menuFree = true}
  L.ORDER = {"own", "carry", "hunting", "guard", "collector"}
  L.INFO = {
    own = {name = "Handgun permit", short = "Own a handgun", letter = "H", fee = 97, days = 1, course = "hand", allows = "Pistols and revolvers: at home, in the car, at a range"},
    carry = {name = "Carry permit", short = "Carry a handgun", letter = "C", fee = 60, days = 0.5, allows = "A handgun on you, in the holster"},
    hunting = {name = "Hunting permit", short = "Hunting guns", letter = "J", fee = 80, days = 1, course = "hunt", allows = "Shotguns, hunting and precision rifles"},
    guard = {name = "Guard permit", short = "Armed guard", letter = "W", fee = 0, days = 0, allows = "A handgun in the open while you are on duty"},
    collector = {name = "Collector permit", short = "Collector", letter = "S", fee = 1200, days = 4, allows = "Submachine guns, assault and tactical rifles, machine guns"},
  }
  L.RENEW, L.COURSE = 25, {hand = 45, hunt = 60, calm = 90}      -- dollars
  L.REASONS = {{"protection", "Protection"}, {"sport", "Sport"}, {"hunting", "Hunting"}, {"job", "My job"}}
  local WAIT = {own = 0.5, hunting = 0.5, collector = 1}          -- days until a new gun is released
  local function days(d) d = math.max(1, math.ceil(d)); return d == 1 and "1 day" or d .. " days" end
  L.days = days
  local function left(my, t) return t and (t - my.clock) / DAY or 0 end
  L.left = left
  local function text(s, max) return type(s) == "string" and s ~= "" and s:sub(1, 1):upper() .. s:sub(2, max or 80) or nil end

  function L.fresh()
    return {clock = 0, permit = {}, app = {}, course = {}, tries = {}, hits = 0, visits = 0, lastVisit = -99, guns = {}, warned = -99999, contacts = {}, crimes = {}, matter = -99999, ver = {}}
  end

  -- ---------------------------------------------------------------- the papers
  function L.banned(my) return my.ban ~= nil and (my.ban.till == "good" or my.ban.till > my.clock) end
  function L.banDays(my) return L.banned(my) and (my.ban.till == "good" and "good" or math.max(1, math.ceil(left(my, my.ban.till)))) or nil end
  function L.state(my, k)                         -- "none", "applied", "valid", "rests" or "expired", and why
    local p = my.permit[k]
    if not p then return my.app[k] and "applied" or "none" end
    if L.banned(my) then return "rests", my.ban.why end
    if my.rest then return "rests", my.rest.why end
    if p.till and p.till <= my.clock then return "expired" end
    if k == "carry" and my.carryOff and my.carryOff > my.clock then return "rests", "You carried openly or threatened somebody" end
    if k == "carry" or k == "guard" or k == "collector" then
      local own = L.state(my, "own")
      if own ~= "valid" then return own == "expired" and "expired" or "rests", "It needs a valid handgun permit" end
    end
    return "valid"
  end
  function L.valid(my, k) return L.state(my, k) == "valid" end
  local function any(my) for _, k in ipairs(L.ORDER) do if L.valid(my, k) then return k end end end
  L.any = any

  -- ---------------------------------------------------------------- applying
  -- Why you cannot apply now, and what helps; nil: you can. A conviction is not in it: you are asked about that.
  function L.why(my, k, at)
    local s = L.state(my, k)
    if L.banned(my) then return my.ban.till == "good" and "You have a gun ban for good" or "You have a gun ban for " .. days(L.banDays(my)), my.ban.till == "good" and "Ask for a pardon" or "Wait, or have it shortened" end
    if my.rest then return my.rest.kind == "charge" and "A charge for violence is open" or "Your permits rest until the appointment", my.rest.kind == "charge" and "Wait for the verdict" or "Go to the appointment" end
    if s == "valid" or s == "rests" then return "You have it" end
    if s == "expired" then return "It has run out", "Renew it, without a test" end
    if s == "applied" then return "They are looking at it" end
    if my.block and my.block > my.clock then return "You lied to them. The next one in " .. days(left(my, my.block)), "Wait" end
    if at.wanted then return "Not while the police are after you", "Lose them first" end
    if at.warrant then return "The police are looking for you", "Settle that first" end
    if (at.probation or 0) > 0 then return "You are on probation: " .. days(at.probation), "Wait until it is over" end
    if (at.open or 0) > 0 then return "Something about you is still open", "Pay it or wait for the verdict" end
    local info = L.INFO[k]
    if info.course and not my.course[info.course] then return "The course is missing", info.course == "hand" and "Take the handgun course" or "Take the hunting course" end
    if k ~= "own" and k ~= "hunting" and not L.valid(my, "own") then return "It needs a valid handgun permit", "Apply for that one first" end
    if k == "carry" and my.hits < L.HITS then return string.format("Practice is missing: %d of %d hits", my.hits, L.HITS), "Practise at a shooting range" end
    if k == "guard" and not at.job then return "You have no job as a guard", "Get a contract as a guard first" end
    if k == "collector" then
      local held = (my.clock - (my.permit.own.since or 0)) / DAY
      if held < L.KEPT then return "Hold your handgun permit for ten days first", "Another " .. days(L.KEPT - held) end
      if my.visits < L.VISITS then return string.format("Visits to a range: %d of %d", my.visits, L.VISITS), "Practise on different days" end
    end
  end
  local function convicted(at) return (at.convictions or 0) > 0 and ((at.worst or 0) >= 2 or at.violent == true) end
  L.convicted = convicted
  local function against(my, k, at)               -- what a conviction means for this one: a reason, or nil
    if convicted(at) then return "You have a conviction" .. (at.convictedDays and " that counts for " .. days(at.convictedDays) .. " more" or "") end
    if k == "collector" and (at.convictions or 0) > 0 then return "Collectors must not have any conviction" end
  end
  -- claim: what you say about convictions, "none" or "some". Answers "sent", or "no" and the reason: then it costs nothing.
  function L.apply(my, k, reason, claim, at)
    local why, help = L.why(my, k, at)
    if why then return "no", why, help end
    local bad = against(my, k, at)
    if bad and claim ~= "none" then return "no", bad, "Wait until it is out of the register" end
    my.app[k] = {sent = my.clock, due = my.clock + math.floor(L.INFO[k].days * DAY * (k == "guard" and 0 or L.wait)), reason = reason, lie = bad ~= nil or nil}
    return "sent"
  end
  local QUERY = {
    own = {hunting = {"You write hunting, but you ask for a handgun. What is it for?", {"It stays in the holster, for my own safety", true}, {"For deer, what else", false}}},
    carry = {sport = {"For sport you need not carry it in the street. Why do you want to?", {"I walk to the range, with the gun in the holster", true}, {"So that people see it", false}}},
    hunting = {protection = {"A shotgun for protection? Where would you keep it?", {"Locked away at home, unloaded", true}, {"Loaded, beside the door", false}}},
    collector = {protection = {"Nobody collects machine guns for protection. Once more: why?", {"They interest me, and they stay in the cabinet", true}, {"You never know who comes", false}}},
  }
  local function grant(my, k)
    my.permit[k] = {since = my.clock, till = k ~= "guard" and my.clock + L.VALID * DAY or nil}
    my.app[k] = nil
    if k == "own" or k == "carry" then my.fake = nil end
  end
  L.grant = grant
  function L.answer(my, k, i)                      -- to the question back; true: that will do
    local a = my.app[k]
    local q = a and a.asked and QUERY[k] and QUERY[k][a.reason]
    if not q then return nil end
    a.asked, a.query, a.answered = nil, nil, true
    if q[i + 1][2] then a.due = my.clock return true end
    my.app[k] = nil
    return false
  end
  function L.question(my, k) local a = my.app[k]; return a and a.asked and QUERY[k] and QUERY[k][a.reason] or nil end
  function L.renewWhy(my, k)
    local p = my.permit[k]
    if not p or not p.till then return "There is nothing to renew" end
    if L.banned(my) or my.rest then return "Not now: your permits rest" end
    if left(my, p.till) > 5 then return "Not before the last five days" end
  end
  function L.renew(my, k)
    if L.renewWhy(my, k) then return false end
    local p = my.permit[k]
    p.till, p.told = my.clock + L.VALID * DAY, nil
    return true
  end

  -- ---------------------------------------------------------------- the guns
  local function wait(my, class) return math.floor((WAIT[class] or 0) * DAY * L.wait) end
  function L.waitDays(class) return (WAIT[class] or 0) * L.wait end
  function L.gunState(my, e)                      -- "free", "waiting" or "locked"; why; minutes left
    if e.from == "menu" and L.menuFree then return "free", "taken from the menu" end
    if e.lost then return "locked", "reported " .. e.lost end
    if e.stored then return "locked", "handed in" end
    if e.seized and e.seized > my.clock then return "locked", "seized", e.seized - my.clock end
    if L.banned(my) then return "locked", "gun ban" end
    if e.old then return "free", "registered at the start" end
    if e.class == "forbidden" then return "locked", "forbidden" end
    local s = L.state(my, e.class)
    if s ~= "valid" then return "locked", s == "expired" and "the permit has run out" or s == "rests" and "the permit rests" or "no permit for it" end
    if e.class == "own" and L.valid(my, "carry") then return "free" end
    local ready = e.since + wait(my, e.class)
    if ready > my.clock then return "waiting", "not released yet", ready - my.clock end
    return "free"
  end
  function L.add(my, key, name, class, from)      -- a gun that was not on the list; answers its entry
    local id = string.format("%X", key)
    local e = {name = name, class = class, since = my.clock, from = from}
    my.guns[id] = e
    e.told = L.gunState(my, e)
    return e
  end
  function L.entry(my, key) return my.guns[string.format("%X", key)] end
  function L.list(my)                             -- as the event has it
    local out = {}
    for id, e in pairs(my.guns) do
      local s, why, mins = L.gunState(my, e)
      out[#out + 1] = {key = tonumber(id, 16), name = e.name, class = e.class, since = e.since, state = s, why = why, left = mins, gone = e.gone ~= nil or nil}
    end
    table.sort(out, function(a, b) return a.name < b.name end)
    return out
  end
  -- May you buy one of this class: ok, or false with the reason and what to do; days until it is released.
  function L.buy(my, class)
    if class == nil or class == "free" then return true, nil, 0 end
    if L.banned(my) then return false, "You have a gun ban. Nobody may sell you one: wait until it is over", 0 end
    if class == "forbidden" then return false, "Nobody gets a permit for this one", 0 end
    if not L.INFO[class] then return true, nil, 0 end
    local s = L.state(my, class)
    if s ~= "valid" then
      local name = L.INFO[class].name
      return false, s == "expired" and name .. " has run out: renew it" or s == "rests" and name .. " rests at the moment" or s == "applied" and name .. ": they are still looking at it" or name .. " needed: apply for it at a gun shop or on your phone", 0
    end
    return true, nil, class == "own" and L.valid(my, "carry") and 0 or L.waitDays(class)
  end
  function L.report(my, key, how)                 -- "lost" or "stolen"
    local e = L.entry(my, key)
    if not e or e.lost then return false end
    e.lost, e.gone = how, e.gone or my.clock
    return true
  end
  function L.back(my, e)                          -- it is with you again
    local was = e.lost
    e.gone, e.lost, e.reminded = nil, nil, nil
    return was
  end

  -- ---------------------------------------------------------------- what an officer makes of a gun
  -- on: {hand, place = "home"/"range"/"shop", duty, drunk, closely}. Answers {what, ok, grade, fine, say, todo}. what is one of
  --   ok, hand, no_carry, waiting, expired, rests, wrong_class, none, forged, forbidden, banned, seized
  local SAY = {
    ok = {ok = true, say = "Your papers for the gun are in order."},
    hand = {grade = 1, fine = 100, say = "Put that away. A permit is for the holster, not for the hand.", todo = "Put it away"},
    no_carry = {grade = 1, fine = 120, say = "You may own that one. You may not carry it in the street.", todo = "Get a carry permit, or leave it at home"},
    waiting = {grade = 1, fine = 80, say = "This one is not released yet. It should still be locked away.", todo = "Wait until it is released"},
    expired = {grade = 1, fine = 120, say = "Your permit has run out. Renew it, today.", todo = "Renew the permit"},
    rests = {grade = 2, fine = 250, say = "Your permit rests. So you must not have this on you.", todo = "Settle what it rests for"},
    wrong_class = {grade = 2, fine = 250, say = "Your permit is not for a gun like this.", todo = "Apply for the right class"},
    none = {grade = 2, fine = 250, say = "No permit? Then this is a matter for the court.", todo = "Apply for a permit"},
    forged = {grade = 2, fine = 500, say = "This permit was never issued by anybody.", todo = "Apply for a real one"},
    seized = {grade = 2, fine = 300, say = "This one was seized. Why is it in your hands?", todo = "Leave it alone until it is given back"},
    forbidden = {grade = 3, fine = 1000, say = "Nobody may have one of these. Hands where I can see them.", todo = "Do not touch it again"},
    banned = {grade = 3, fine = 1000, say = "You have a gun ban, and you carry a gun.", todo = "Hand your guns in"},
  }
  L.SAY = SAY
  local RANK = {}
  for i, w in ipairs({"ok", "hand", "waiting", "no_carry", "expired", "rests", "wrong_class", "none", "seized", "forged", "forbidden", "banned"}) do RANK[w] = i end
  function L.judge(my, key, name, class, on)
    local e = L.entry(my, key) or {name = name, class = class, since = my.clock}
    local what
    if not class or class == "free" then return nil end
    if e.from == "menu" and L.menuFree then what = "ok"
    elseif L.banned(my) then what = "banned"
    elseif e.seized and e.seized > my.clock then what = "seized"
    elseif e.old then what = on.hand and not on.place and not on.duty and "hand" or "ok"
    elseif class == "forbidden" then what = "forbidden"
    else
      local s = L.state(my, class)
      if s ~= "valid" and my.fake and class ~= "collector" then what = on.closely and "forged" or on.hand and not on.place and "hand" or "ok"
      elseif s == "expired" or s == "rests" then what = s
      elseif s ~= "valid" then what = any(my) and "wrong_class" or "none"
      elseif L.gunState(my, e) == "waiting" and not on.place then what = "waiting"
      elseif on.place then what = "ok"
      elseif class == "own" and on.duty and L.valid(my, "guard") then what = "ok"
      elseif on.hand then what = "hand"
      elseif class == "own" and not L.valid(my, "carry") then what = "no_carry"
      else what = "ok" end
    end
    local s = SAY[what]
    return {what = what, ok = s.ok == true, grade = s.grade, fine = s.fine, say = s.say, todo = s.todo, key = key, name = e.name, class = class, hand = on.hand == true, hot = e.hot or nil, forged = my.fake and what ~= "ok" and what == "forged" or nil}
  end
  function L.worse(a, b) if not a or b and (RANK[b.what] > RANK[a.what] or b.what == a.what and b.hot and not a.hot) then return b end return a end

  -- ---------------------------------------------------------------- losing it
  -- o: {days, good, why, id, soft, more}. more: the entry behind this ban stood still for so many days, the ban lasts as much longer. soft: the permits come back by themselves; else they are gone when a long ban is over, only the
  -- courses count on. Answers "new", "longer" or nil.
  function L.ban(my, o)
    if not L.bans then return nil end
    local till = o.good and "good" or my.clock + math.max(1, math.min(120, math.floor(tonumber(o.days) or 10))) * DAY
    local b, more = my.ban, tonumber(o.more)
    if more then                                 -- nothing is begun anew by it: what was taken off stays off, and a ban that is over stays over
      if not L.banned(my) or b.till == "good" then return nil end
      if o.id ~= nil and o.id == b.id then
        more = math.max(0, math.min(60, math.floor(more))) * DAY
        b.till, b.length = b.till + more, (b.length or 0) + more
        return more > 0 and "longer" or nil
      end
    end
    if L.banned(my) then
      if o.exact and o.id ~= nil and o.id == b.id and till ~= "good" and (b.till == "good" or till < b.till) then b.till = till return "shorter" end      -- the entry behind it goes sooner now, or goes at all
      if b.till == "good" or till ~= "good" and till <= b.till + DAY // 2 then return nil end
      b.till, b.why, b.id, b.length = till, text(o.why) or b.why, o.id or b.id, till ~= "good" and till - my.clock or nil
      b.soft = b.soft and o.soft or nil
      b.cut = {}
      return "longer"
    end
    my.ban = {till = till, why = text(o.why) or "A verdict against you", id = o.id, from = my.clock, length = till ~= "good" and till - my.clock or nil, hand = my.clock + DAY, cut = {}, soft = o.soft or nil}
    my.app = {}
    return "new"
  end
  function L.again(my)                             -- caught with a gun meanwhile: it begins anew
    local b = my.ban
    if not L.banned(my) then return false end
    if b.till ~= "good" then b.till = my.clock + math.max(3 * DAY, b.length or 0) end
    b.from, b.cut = my.clock, {}
    return true
  end
  local function over(my, all)                     -- all: lifted, so everything is as before
    local b = my.ban
    my.ban = nil
    if not b then return false end
    if not all and not b.soft and (b.till == "good" or (b.length or 0) >= 10 * DAY) then
      for _, k in ipairs(L.ORDER) do my.permit[k] = nil end
    end
    for _, e in pairs(my.guns) do e.stored, e.seized = nil, nil end
    return true
  end
  function L.lift(my) return over(my, true) end
  function L.handIn(my)                            -- all guns, at a dealer's or at a station; how many
    local c = 0
    for _, e in pairs(my.guns) do if not e.stored and not e.gone and not (e.from == "menu" and L.menuFree) then e.stored, c = true, c + 1 end end
    if my.ban then my.ban.handed = true end
    return c
  end
  -- What a verdict means when no register tells: {what, grade, violent, gun, days = how long it stands there, id}.
  function L.sentence(my, v)
    local grade = tonumber(v.grade) or 1
    for i = #my.crimes, 1, -1 do if my.clock - my.crimes[i] > 60 * DAY then table.remove(my.crimes, i) end end
    if grade >= 3 then
      my.crimes[#my.crimes + 1] = my.clock
      if grade >= 4 or #my.crimes >= 2 then return L.ban(my, {good = true, why = v.what, id = v.id}) end
      return L.ban(my, {days = (tonumber(v.days) or 20) + 5, why = v.what, id = v.id})
    elseif grade == 2 and (v.violent or v.gun) then return L.ban(my, {days = 10, why = v.what, id = v.id}) end
  end
  -- Shortening: "course" two days, "vouch" one for each of at most three people, "court" half of what is left, "pardon" ends it.
  function L.cutWhy(my, how, at)
    local b = my.ban
    if not L.banned(my) then return "There is no ban" end
    if b.cut[how] and how ~= "pardon" then return "Done already for this ban" end
    if b.asked then return "The court is looking at it" end
    if how == "pardon" then
      if b.till ~= "good" then return "Only for a ban for good" end
      local since = my.clock - math.max(b.from, my.matter)
      if since < (at and at.pardon or 20) * DAY then return "Stay clean first: another " .. days((at and at.pardon or 20) - since / DAY) end
      return nil
    end
    if b.till == "good" then return "A ban for good ends with a pardon only" end
    if how == "court" and my.clock < b.from + (b.till - b.from) / 2 then return "After half of the time: in " .. days(left(my, b.from + (b.till - b.from) / 2)) end
  end
  function L.cut(my, how, count)
    if L.cutWhy(my, how, {pardon = 0}) then return false end
    local b = my.ban
    b.cut[how] = true
    if how == "course" then b.till = math.max(my.clock + 60, b.till - 2 * DAY)
    elseif how == "vouch" then b.till = math.max(my.clock + 60, b.till - math.min(3, count or 1) * DAY)
    else b.asked = {how = how, due = my.clock + DAY} end
    return true
  end

  function L.rest(my, kind, id)                    -- "charge": until the verdict; "contacts": until the appointment
    if my.rest then return false end
    my.rest = {kind = kind, id = id, since = my.clock, till = my.clock + (kind == "charge" and 14 or 7) * DAY,
               why = kind == "charge" and "A charge for violence" or "Three matters with the police in seven days"}
    return true
  end
  function L.wake(my, kind, id)                    -- the verdict is there, or you have been to the appointment
    local r = my.rest
    if not r or r.kind ~= kind or id and r.id and id ~= r.id then return false end
    my.rest = nil
    if kind == "contacts" then my.contacts = {} end
    return true
  end
  function L.contact(my, id)                       -- a matter with the police; true: that was the third
    for _, c in ipairs(my.contacts) do if c[1] == id then return false end end
    my.matter = my.clock
    my.contacts[#my.contacts + 1] = {id, my.clock}
    for i = #my.contacts, 1, -1 do if my.clock - my.contacts[i][2] > 7 * DAY then table.remove(my.contacts, i) end end
    return #my.contacts >= 3 and any(my) ~= nil and L.rest(my, "contacts")
  end
  function L.warn(my)                              -- carried openly, threatened, drunk with a gun: "warning", then "carry" gone, or "seen" without one to lose
    local before = my.clock - my.warned <= 14 * DAY
    my.warned = my.clock
    if not before then return "warning" end
    if not L.valid(my, "carry") then return "seen" end
    my.carryOff, my.warned = my.clock + 5 * DAY, -99999
    return "carry"
  end

  -- ---------------------------------------------------------------- time goes by
  -- What happened since the last look: a list of {what, k or entry, more}. rnd decides only about a lie and a lost gun.
  function L.tick(my, at)
    local out = {}
    local function say(...) out[#out + 1] = {...} end
    if (at.probation or 0) > 0 and L.bans then
      local how = L.ban(my, {days = at.probation, why = "You are on probation", id = "probation", soft = true})
      if how then say("ban", how) end
    end
    local b = my.ban
    if b and b.asked and b.asked.due <= my.clock then
      local how = b.asked.how
      b.asked = nil
      if my.matter > b.from then b.cut[how], b.from = nil, how == "pardon" and my.clock - 15 * DAY or b.from; say("court_no", how)
      elseif how == "pardon" then over(my, true) say("ban_over", "pardon") b = nil
      else b.till = my.clock + math.max(60, (b.till - my.clock) // 2); say("court_yes") end
    end
    if b and b.till ~= "good" and b.till <= my.clock then over(my) say("ban_over", "time", next(my.permit) == nil) b = nil end
    if b and not b.handed and not b.late and b.hand <= my.clock then b.late = true; say("late") end
    if my.rest and my.rest.till <= my.clock then local kind = my.rest.kind; L.wake(my, kind); say("rest_over", kind) end
    if my.carryOff and my.carryOff <= my.clock then my.carryOff = nil; if my.permit.carry then say("carry_back") end end
    for _, k in ipairs(L.ORDER) do
      local a = my.app[k]
      if a and a.asked and my.clock - a.asked > 2 * DAY then my.app[k] = nil; say("refused", k, "You did not answer our question")
      elseif a and not a.asked and a.due <= my.clock then
        if at.warrant or (at.open or 0) > 0 or my.rest then if not a.waits then a.waits = true; say("waits", k) end
        elseif a.lie then
          if rnd() < 1 / 3 then grant(my, k) say("granted", k)
          else my.app[k] = nil; my.block = my.clock + 3 * DAY; say("lie", k) end
        elseif against(my, k, at) then my.app[k] = nil; say("refused", k, against(my, k, at))
        elseif k == "guard" and not at.job then my.app[k] = nil; say("refused", k, "You have no job as a guard any more")
        elseif not a.answered and QUERY[k] and QUERY[k][a.reason] then a.asked = my.clock; say("query", k)
        else grant(my, k) say("granted", k) end
      end
      local p = my.permit[k]
      if k == "guard" and p and not at.job then my.permit[k] = nil; say("guard_over")
      elseif p and p.till then
        if p.till <= my.clock then if p.told ~= "over" then p.told = "over"; say("expired", k) end
        elseif left(my, p.till) <= 3 and p.told ~= "soon" then p.told = "soon"; say("soon", k, math.ceil(left(my, p.till))) end
      end
    end
    for id, e in pairs(my.guns) do
      local s = L.gunState(my, e)
      if s ~= e.told then if s == "free" and e.told == "waiting" then say("free", e) end e.told = s end
      if e.gone and not e.lost then
        local d = (my.clock - e.gone) / DAY
        if d >= 1 and not e.reminded then e.reminded = true; say("missing", e, tonumber(id, 16))
        elseif d >= 3 then my.guns[id] = nil; if rnd() < 1 / 3 then say("turned_up", e) end end
      elseif e.lost and my.clock - (e.gone or my.clock) > 20 * DAY then my.guns[id] = nil end
    end
    return out
  end

  -- What to do next for this permit: the one step that leads on, in words. There always is one.
  function L.next(my, k, at)
    local s = L.state(my, k)
    if s == "valid" then return "Nothing, it is valid" end
    if L.banned(my) then
      if not my.ban.handed and next(my.guns) then return "Hand your guns in" end
      if my.ban.till == "good" then return L.cutWhy(my, "pardon", at) or "Ask for a pardon" end
      return "The ban ends in " .. days(L.banDays(my))
    end
    local why, help = L.why(my, k, at)
    if s == "expired" and (k == "own" or k == "hunting" or L.valid(my, "own")) then return "Renew it" end
    if s == "rests" and k == "carry" and my.carryOff and not my.rest then return "Wait " .. days(left(my, my.carryOff)) end
    if s == "applied" then return my.app[k].asked and "Answer their question" or "Wait for the letter" end
    return help or why or "Apply for it"
  end

  -- ---------------------------------------------------------------- the one permit of 1.0.0, as permit.lua has it
  function L.paper(my)
    local have = next(my.permit) ~= nil
    local a, own, hold, why = my.app.own, my.permit.own or my.permit.carry or my.permit.hunting, 0, nil
    if L.banned(my) then hold, why = my.ban.till == "good" and 60 or L.banDays(my), my.ban.why
    elseif my.rest then hold, why = math.max(1, math.ceil(left(my, my.rest.till))), my.rest.why end
    return {have = have, fake = my.fake == true, check = a and not have and math.max(1, math.ceil(left(my, a.due))) or 0, hold = hold, why = why,
            age = own and math.floor((my.clock - own.since) / DAY) or 0, over = have and hold == 0 and any(my) == nil or nil, ver = my.ver}
  end
  function L.take(my, p)                           -- out of 1.0.0: nobody loses what they had
    if p.have and next(my.permit) == nil then
      for _, k in ipairs({"own", "carry", "hunting"}) do my.permit[k] = {since = my.clock - (p.age or 0) * DAY, till = my.clock + L.VALID * DAY} end
      my.course.hand, my.course.hunt, my.hits = my.course.hand or my.clock, my.course.hunt or my.clock, math.max(my.hits, L.HITS)
    elseif (p.check or 0) > 0 and not p.have and not my.app.own and not my.permit.own then
      my.course.hand = my.course.hand or my.clock
      my.app.own = {sent = my.clock, due = my.clock + p.check * DAY, reason = "protection"}
    end
    if p.fake and not L.valid(my, "own") then my.fake = true end
    if (p.hold or 0) > 0 then L.ban(my, {days = p.hold, why = p.why or "Your permit was withdrawn", soft = true}) end
  end
  return L
end
