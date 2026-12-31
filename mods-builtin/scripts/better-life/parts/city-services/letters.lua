-- Letters, visits and claims: how a part writes to the player, asks for an appointment and opens a small claim. The same file lies in every
-- part that does so, because a part reads only its own folder (tests/stage_copies_test.py keeps the copies equal).
--   local L = load(vh.read_file("letters.lua"), "=letters")()(vh, "my-part", S)
--   L.send{id, sender, subject, text, due, answers = {{id, text}}, registered, app, path}      due: a day of S.day(); at most three answers
--       City services keeps the post ("letter"): a registered letter is fetched there, a day to answer by stands in the planner. Without it
--       ("letter_kept" stays away) the same goes out as ordinary "mail", with its answers, and the day goes to the planner from here
--   L.answered(fn)      fn(id, answer, name): once for each letter
--   L.drop(id)          nobody waits for an answer any more
--   L.visit(id, title, day, hour, at)      an appointment: on that day, or the next one on which nobody else has one. -> the day
--   L.unvisit(id)
--   L.claim{id, against, about, sum, proof, kind, at, by}      by: they want it from you. -> false when nobody looks after small claims
-- Everything goes by events, so it works with every other part switched off.

return function(vh, ID, S)
  local L = {}
  local function runs(part) return vh.better ~= nil and vh.better.running ~= nil and vh.better.running(part) == true end
  L.runs = runs

  -- ---------------------------------------------------------------- letters
  local waits, fn, closed = {}, nil, {}           -- id -> letter nobody has taken yet; what to do with an answer; who|id -> answered already
  local function mine(id) return (S.who() or "you") .. "|" .. id end      -- both of them may get the same letter
  local function alone(o)                         -- no post office: the phone's mail, as before
    local replies
    for i, a in ipairs(type(o.answers) == "table" and o.answers or {}) do if i <= 3 then replies = replies or {}; replies[i] = {id = a.id, text = a.text} end end
    vh.emit("mail", {from = ID, id = replies and "l:" .. o.id or nil, sender = o.sender, subject = o.subject, text = o.text, app = o.app, path = o.path, replies = replies})
    if o.due then S.date("letter:" .. o.id, o.subject, o.due, 17) end
  end
  function L.send(o)
    o.id = tostring(o.id):sub(1, 50)
    waits[o.id], closed[mine(o.id)] = o, nil
    vh.emit("letter", {from = ID, id = o.id, sender = o.sender, subject = o.subject, text = o.text, due = o.due, answers = o.answers, registered = o.registered == true or nil, app = o.app, path = o.path})
    vh.after(700, function() if waits[o.id] == o then waits[o.id] = nil; alone(o) end end)
  end
  vh.on("letter_kept", function(_, v) if type(v) == "table" and v.from == ID then waits[tostring(v.id)] = nil end end)
  local function answer(id, what)
    id = tostring(id)
    if closed[mine(id)] or type(what) ~= "string" then return end
    closed[mine(id)] = true
    S.undate("letter:" .. id)
    if fn then fn(id, what) end
  end
  vh.on("letter_answer", function(_, v) if type(v) == "table" and v.from == ID then answer(v.id, v.answer) end end)
  vh.on("mail_reply", function(_, v)
    local id = type(v) == "table" and v.from == ID and tostring(v.id):match("^l:(.+)$")
    if id then answer(id, v.reply) end
  end)
  function L.answered(f) fn = f end
  function L.drop(id)
    id = tostring(id):sub(1, 50)
    waits[id], closed[mine(id)] = nil, true
    vh.emit("letter_drop", {from = ID, id = id})
    S.undate("letter:" .. id)
  end

  -- ---------------------------------------------------------------- at most one appointment a day, whoever asks for it
  local taken = {}                                -- from|id -> day. What has to be fetched or answered by a day is no appointment
  local function visits(v) return v.visit == true or v.from == "court" and (v.id == "hearing" or v.id == "jury") end
  vh.on("date_add", function(_, v) if type(v) == "table" and v.id ~= nil and tonumber(v.day) and visits(v) then taken[tostring(v.from) .. "|" .. tostring(v.id)] = tonumber(v.day) end end)
  vh.on("date_drop", function(_, v) if type(v) == "table" then taken[tostring(v.from) .. "|" .. tostring(v.id)] = nil end end)
  function L.free(day, id)                        -- the first day from this one on that nobody has taken
    for _ = 1, 14 do
      local full = false
      for k, d in pairs(taken) do if d == day and k ~= ID .. "|" .. tostring(id) then full = true end end
      if not full then return day end
      day = day + 1
    end
    return day
  end
  function L.visit(id, title, day, hour, at)
    day = L.free(day, id)
    L.again(id, title, day, hour, at)
    return day
  end
  function L.again(id, title, day, hour, at)      -- the day is fixed: only said once more ("date_ask")
    taken[ID .. "|" .. tostring(id)] = day
    vh.emit("date_add", {from = ID, id = id, title = title, day = day, hour = hour, visit = true, at = at and {x = at.x, y = at.y, z = at.z or 0.0} or nil})
  end
  function L.unvisit(id) taken[ID .. "|" .. tostring(id)] = nil; S.undate(id) end
  local askedAt
  vh.on("date_ask", function() askedAt = vh.ticks() end)
  vh.after(3000, function() if not askedAt then vh.emit("date_ask", {}) end end)      -- the planner is off: nobody else asks for them

  -- ---------------------------------------------------------------- small claims
  function L.claim(o)
    local sum, proof = math.max(1, math.floor(o.sum)), math.max(0, math.min(100, math.floor(o.proof or 0)))
    if runs("court-office") then
      vh.emit("claim_open", {from = ID, id = o.id, against = o.by and "you" or o.against, by = o.by, about = o.about, sum = sum, proof = proof, kind = o.kind, at = o.at})
    elseif runs("court") then                     -- Record and court has a short way of its own
      vh.emit("claim", {from = ID, id = o.id, who = o.by or o.against, what = o.about, sum = sum, mine = o.by == nil, proof = proof // 34})
    else return false end
    return true
  end
  return L
end
