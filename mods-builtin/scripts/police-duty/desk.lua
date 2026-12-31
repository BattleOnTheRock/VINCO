-- Police duty, the duty desk: everything about your work with the police on one window. The rows of the mod's page stay as they are; this
-- shows the same things and calls the same functions, so that nothing can happen here that cannot happen there.
--   now        the call that runs, and what you can do about it, or one to begin with
--   shift      how it goes, the way to a station, the end
--   cases      your duty book: the latest eight, and the awards
--   wanted     who got away from you, and the way to somebody who was seen again
-- H is main.lua's table, U duty.lua. H.rows = {{text, what it says, rank it needs, fn, tone}}: what can be done now, written by main.lua.
return function(vh, H, U)
  local D = {}
  local key
  local function say(text) vh.notify("Police duty: " .. text) end

  -- What a shift is about, for the question at the desk of a station; shift: the one that ends.
  function D.facts(shift, minutes, pay)
    local out = {{"Rank", H.ranks[H.rank()]}, {kind = "bar", text = "Standing", right = U.my.standing .. " of 100", value = U.my.standing / 100, tone = U.my.standing < 30 and "warn" or nil}}
    if not shift then
      out[#out + 1] = {"It takes", minutes .. " min"}
      out[#out + 1] = {"Pay for it", "$" .. pay}
      return out
    end
    out[#out + 1] = {"On duty", math.min(minutes, (vh.ticks() - shift.since) // 60000) .. " of " .. minutes .. " min"}
    out[#out + 1] = {"Arrests", tostring(H.arrests() - shift.arrests)}
    out[#out + 1] = {"Calls well done", tostring(shift.good), tone = shift.good > 0 and "good" or nil}
    out[#out + 1] = {"Mistakes", tostring(shift.bad), tone = shift.bad > 0 and "warn" or nil}
    return out
  end

  local TABS = {{"now", "Calls"}, {"shift", "Shift"}, {"cases", "Duty book"}, {"wanted", "Who got away"}}
  local PAGE = {}
  local function act(p, text, o, fn)              -- the window goes first: what you begin here happens on the street
    p[#p + 1] = {text = text, sub = o.sub, why = o.why, tone = o.tone, confirm = o.confirm, on = function() vh.screen_close(key) vh.after(300, fn) end}
  end
  function PAGE.now(p)
    p[#p + 1] = {kind = "section", text = "Right now"}
    for _, l in ipairs(H.words()) do p[#p + 1] = l end
    p[#p + 1] = {kind = "section", text = ""}
    for _, r in ipairs(H.rows()) do act(p, r[1], {sub = r[2], why = r[3], tone = r.tone, confirm = r.confirm}, r[4]) end
  end
  function PAGE.shift(p)
    local s = U.shift()
    if s then for _, f in ipairs(D.facts(s, 15, 0)) do p[#p + 1] = f[1] and {text = f[1], right = f[2], tone = f.tone} or f end
    else p[#p + 1] = {kind = "text", text = "No shift runs. It begins and ends at a police station and lasts 15 real minutes. It pays by the minute, on top of the calls."} end
    p[#p + 1] = {kind = "section", text = "Since your first day"}
    for _, l in ipairs(H.sums()) do p[#p + 1] = l end
    p[#p + 1] = {kind = "section", text = ""}
    act(p, "Way to the nearest station", {}, H.way)
    act(p, "End the shift here", {why = not s and "You are not on a shift" or nil}, U.finish)
  end
  function PAGE.cases(p)
    local any = false
    for i = 1, 8 do local c = H.book.at(i) if c then any = true p[#p + 1] = c end end
    if not any then p.empty = {title = "Your duty book is empty", text = "Arrests, calm calls and traffic stops are written into it.", icon = "note"} return end
    p[#p + 1] = {kind = "section", text = "Awards"}
    p[#p + 1] = {kind = "text", text = H.book.awards()}
  end
  function PAGE.wanted(p)
    local any, seen = false, H.known.next()
    for i = 1, 4 do local e = H.known.at(i) if e then any = true p[#p + 1] = e end end
    if not any then p.empty = {title = "Nobody has got away from you", text = "Whoever does stands here, and turns up again.", icon = "shield"} return end
    act(p, "Way to somebody who got away", {why = not seen and "Nobody has seen them yet" or nil}, H.known.lead)
  end
  local function view(path)
    if not PAGE[path] then path = "now" end
    local s = U.shift()
    local p = {title = "Police duty", sub = vh.translate(H.ranks[H.rank()]) .. ", " .. vh.translate(s and "on a shift" or H.onDuty() and "on duty" or "off duty"), groups = {}}
    for i, t in ipairs(TABS) do p.groups[i] = {id = t[1], text = t[2], open = t[1], on = t[1] == path} end
    PAGE[path](p)
    return p
  end
  function D.open()
    if not (vh.has("screen") and vh.has("screen_open")) then return say("this needs a newer VINCO. Everything is on the page of the mod as well") end
    key = key or vh.screen{id = "desk", name = "Police duty", look = "counter", icon = "shield", view = view}
    if not key then return say("not now: try again in a moment") end      -- there are more windows than the program takes
    local ok, why = vh.screen_open(key)
    if ok == false then say("not now: " .. tostring(why or "try again in a moment")) end
  end
  function D.close() if key then vh.screen_close(key) end end
  return D
end
