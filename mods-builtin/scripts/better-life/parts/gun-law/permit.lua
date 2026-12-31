-- The gun permit: one permit and one set of rules for the two parts that know it. The same file lies in Licence and wallet and in
-- Economy & money balancer. Licence and wallet keeps the permit while it is on and you have chosen there, Economy only shows it then;
-- without the wallet Economy keeps it. Each writes down what the other tells ("licence" and "economy" carry it), so either of them can
-- go on alone.
--   local P = load(vh.read_file("permit.lua"), "=permit")()()
-- A permit: {have, fake, check = days the check still takes, hold = days it is withdrawn, why = the reason, age = days since it was
-- given, ver = {licence = n, economy = n}}. Whoever changes one counts its own number in "ver" up (P.touch). So P.join can tell the newer
-- one from the older one, and when both went on alone it puts them together and nothing is lost.
-- While Gun permits runs (event "gun_law", every ten seconds) that part keeps the permits, one for each class, and tells what they come to
-- as this one: P.hear(event, now), and P.runs(now). The two others show it then and count nothing themselves. "over": it has run out, which only Gun permits knows;
-- without that part it counts as valid, as it always did.

return function()
  local P = {MOST = 60, FRESH = 60000, LAW = 25000}      -- days it can be withdrawn for; how long a word of the police and of Gun permits counts, ms
  local function whole(v) return math.max(0, math.floor(tonumber(v) or 0)) end
  local function days(d) return d == 1 and "1 day" or d .. " days" end

  function P.read(t)                              -- out of an event or a store, made whole
    t = type(t) == "table" and t or {}
    local p = {have = t.have == true, fake = t.fake == true, check = math.min(7, whole(t.check)), hold = math.min(P.MOST, whole(t.hold)), age = whole(t.age), over = t.over == true or nil, ver = {}}
    p.why = p.hold > 0 and type(t.why) == "string" and t.why ~= "" and t.why:sub(1, 80) or nil
    for k, v in pairs(type(t.ver) == "table" and t.ver or {}) do if type(k) == "string" and whole(v) > 0 then p.ver[k] = whole(v) end end
    return p
  end
  function P.empty(p) return not p.have and not p.fake and p.check == 0 and p.hold == 0 end
  function P.touch(p, id) p.ver[id] = (p.ver[id] or 0) + 1 return p end
  local function same(a, b) return a.have == b.have and a.fake == b.fake and a.check == b.check and a.hold == b.hold and a.why == b.why and a.over == b.over end
  local function ahead(a, b) for k, v in pairs(a.ver) do if v > (b.ver[k] or 0) then return true end end return false end
  function P.join(mine, theirs)                   -- the permit both go on with, and whether that changes mine
    local newer, older = ahead(theirs, mine), ahead(mine, theirs)
    if newer and not older then return P.read(theirs), true end
    if older and not newer or same(mine, theirs) and not newer then return mine, false end
    local p, longer = P.read(mine), theirs.hold > mine.hold or theirs.hold == mine.hold and (theirs.why or "") > (mine.why or "")
    p.have = mine.have or theirs.have
    p.age = math.max(mine.have and mine.age or 0, theirs.have and theirs.age or 0)
    p.check = p.have and 0 or math.max(mine.check, theirs.check)
    if longer then p.hold, p.why = theirs.hold, theirs.why end
    p.fake = (mine.fake or theirs.fake) and not (p.have and p.hold == 0)
    p.over = mine.over and theirs.over
    for k, v in pairs(theirs.ver) do p.ver[k] = math.max(v, p.ver[k] or 0) end
    return p, newer or not same(p, mine)
  end

  -- What the record says: a small matter without violence does not count here, a middle one, a severe one and violence do.
  function P.past(r)
    if type(r) ~= "table" then return nil end
    local c = type(r.convicted) == "table" and r.convicted or nil
    if c and ((tonumber(c.grade) or 1) >= 2 or c.violent == true) then
      return string.format("Convicted: %s.", tostring(c.what or "an offence"):sub(1, 40)) .. (whole(c.days) > 0 and " " .. whole(c.days) .. (whole(c.days) == 1 and " more day" or " more days") or "")
    end
    if whole(r.probation) > 0 then return "On probation: " .. whole(r.probation) .. (whole(r.probation) == 1 and " more day" or " more days") end
  end
  -- Why you cannot apply now, or nil. at: {wanted, fines, record}
  function P.against(p, at)
    if p.have and p.hold == 0 then return "You have it" end
    if p.check > 0 then return "They are checking your past" end
    if p.hold > 0 then return "Withdrawn for " .. days(p.hold) end
    if at.wanted then return "Not while the police are after you" end
    local r = at.record
    if at.fines or r and (r.warrant or whole(r.open) > 0) then return "Pay your fines first" end
    return P.past(r)
  end
  function P.valid(p) return p.have and p.hold == 0 end
  -- The permit out of the event "gun_law", or nil. In the store of the other two it is joined with theirs like any other. With "off" it is
  -- the last word of that part, and the two go on alone.
  local lawAt = -1e9
  function P.hear(v, now)
    if type(v) ~= "table" or type(v.permit) ~= "table" then return nil end
    lawAt = v.off == true and -1e9 or now
    return P.read(v.permit)
  end
  function P.runs(now) return now - lawAt < P.LAW end

  -- Taking it away for some days. Nil: nothing new. Else "letter", or "quiet" when there was no permit to take: then nobody gets one so long.
  function P.suspend(p, d, why)
    d = math.min(P.MOST, whole(d))
    if d <= p.hold then return nil end
    p.hold, p.why = d, type(why) == "string" and why ~= "" and why:sub(1, 1):upper() .. why:sub(2, 80) or "The office has decided it"
    return (p.have or p.check > 0) and "letter" or "quiet"
  end
  function P.forged(p)                            -- a paper from the back room; whoever has a valid one needs none
    if P.valid(p) or p.fake then return false end
    p.fake = true
    return true
  end
  -- A day goes by. Nil: nothing; "less": it only counts on; "back": it is valid again; "granted". A check waits as long as something speaks
  -- against you, its fee is not lost.
  function P.day(p, r)
    if p.hold > 0 then
      p.hold = p.hold - 1
      if p.hold > 0 then return "less" end
      p.why = nil
      if not p.have then return "less" end
      p.fake = false
      return "back"
    end
    if p.check == 0 or type(r) == "table" and r.warrant or P.past(r) then return nil end
    p.check = p.check - 1
    if p.check > 0 then return "less" end
    p.have, p.fake, p.age = true, false, 0
    return "granted"
  end
  -- The words of the office: subject, letter, notice.
  function P.withdrawn(p)
    return "Your gun permit is withdrawn", string.format("Reason: %s. It does not count for %s of the game. After that it is valid again by itself, without a new application.", p.why, days(p.hold)),
      string.format("Motor vehicle office: your gun permit is withdrawn for %s", days(p.hold))
  end
  function P.back()
    return "Your gun permit counts again", "The time is over. Your gun permit is valid again.", "Motor vehicle office: your gun permit counts again"
  end
  return P
end
