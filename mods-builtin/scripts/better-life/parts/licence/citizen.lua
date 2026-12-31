-- Licence and wallet, the citizen file: one page about yourself. Name, address, work, licences, register, credit, who vouches for you, and
-- what is open to you now or closed, with the reason. The values come from the parts that keep them, by their events; what a part does not
-- say is left out, never shown as nothing.
-- Heard: "work", "job_over", "economy", "register", "gun_law", "tone", "vouch", "may". Asked: "register_ask", "vouch_ask", "may_ask".

return function(vh, S, H)
  local C = {}
  local heard = {}                                -- event -> {at, value}
  local FRESH = {work = 60000, economy = 30000, register = 30000, gun_law = 30000, tone = 60000}
  for name in pairs(FRESH) do vh.on(name, function(_, v) if type(v) == "table" then heard[name] = {at = vh.ticks(), v = v} end end) end
  local function said(name) local h = heard[name] return h and vh.ticks() - h.at < FRESH[name] and h.v or nil end
  C.said = said
  local job                                      -- the last work that was finished: {title, day}
  vh.on("job_over", function(_, v) if type(v) == "table" and v.good == true and type(v.title) == "string" then job = {title = v.title:sub(1, 40), day = S.day()} end end)
  local function days(d) return H.days(d) end
  local function upper(t) return (t:gsub("^%l", string.upper)) end

  -- What everybody wants to know. need: as in "may_ask"; part: only when somebody is there for whom it matters.
  local ASK = {
    {id = "road", what = "Drive a car", need = {licence = "car"}},
    {id = "boat", what = "Steer a boat", need = {licence = "boat"}},
    {id = "pilot", what = "Fly", need = {licence = "pilot"}},
    {id = "gun", what = "Carry a gun", need = {gun = "carry", licence = "gun"}},
    {id = "police", what = "Work for the police", need = {clean = true}, part = "police-duty"},
    {id = "guard", what = "Guard work and cash transport", need = {grade = 1}},
    {id = "rescue", what = "Rescue service and school bus", need = {grade = 2}},
    {id = "taxi", what = "Taxi, courier and city jobs", need = {licence = "car"}},
    {id = "loan", what = "The full loan of the bank", need = {grade = 2}, part = "economy"},
    {id = "home", what = "A home without a guarantor", need = {grade = 2}, part = "home"},
  }
  local answers, askedAt, nextVouch = {}, -1e9, -1e9
  local vouch, round = nil, 0
  local function there(part) return part == nil or vh.better == nil or vh.better.running == nil or vh.better.running(part) == true end
  function C.ask()                               -- at most every ten seconds, while the page is looked at
    local now = vh.ticks()
    if now - askedAt >= 10000 then
      askedAt, round = now, round + 1
      vh.emit("register_ask", {})
      for _, a in ipairs(ASK) do if there(a.part) then vh.emit("may_ask", {id = "file:" .. a.id, from = "licence", what = a.what, need = a.need}) end end
    end
    if now - nextVouch >= 60000 then nextVouch, vouch = now, vouch or {}; vh.emit("vouch_ask", {id = "file:people", ["for"] = "your file", n = 3}) end
  end
  vh.on("may", function(_, v) if type(v) == "table" and type(v.id) == "string" and v.id:find("^file:") then answers[v.id:sub(6)] = {at = vh.ticks(), ok = v.ok == true, why = v.why, help = v.help} end end)
  vh.on("vouch", function(_, v)
    if type(v) ~= "table" or v.id ~= "file:people" or type(v.list) ~= "table" then return end
    vouch = vouch or {}
    for _, p in ipairs(v.list) do if type(p) == "table" and type(p.name) == "string" then vouch[p.name:sub(1, 40)] = {at = vh.ticks(), from = tostring(p.from or ""), against = p.against == true or (tonumber(p.trust) or 100) < 30} end end
  end)
  function C.people()
    local out = {}
    for name, p in pairs(vouch or {}) do if vh.ticks() - p.at < 180000 then out[#out + 1] = {name, p.from, p.against} end end
    table.sort(out, function(a, b) if a[3] ~= b[3] then return not a[3] end return a[1] < b[1] end)
    return out
  end
  function C.forget() answers, vouch, askedAt, nextVouch, job, heard.register = {}, nil, -1e9, -1e9, nil, nil end
  function C.open()                              -- {{what, ok, why, help}}: only what somebody answered
    local out = {}
    for _, a in ipairs(ASK) do
      local x = answers[a.id]
      if x and vh.ticks() - x.at < 60000 then out[#out + 1] = {a.what, x.ok, x.why, x.help} end
    end
    return out
  end

  local WORDS = {relaxed = "Relaxed", serious = "Serious", strict = "Strict"}
  function C.items()
    local p, my = {}, H.my()
    local function add(it) p[#p + 1] = it end
    local reg, work, eco, guns = said("register"), said("work"), said("economy"), said("gun_law")
    if reg and reg.who ~= nil and reg.who ~= H.who() then reg = nil end
    local fields = {{"Name", H.holder()}}
    local own = my and H.papers.own()
    if own and (own.town or own.home) then fields[#fields + 1] = {"Address", H.papers.address()} end
    if job then fields[#fields + 1] = {"Last work", job.title} end
    if work and tonumber(work.reliability) then fields[#fields + 1] = {"Reliability", math.floor(work.reliability) .. " of 100"} end
    if eco and tonumber(eco.score) then fields[#fields + 1] = {"Credit", tostring(math.floor(eco.score))} end
    if reg and tonumber(reg.standing) then fields[#fields + 1] = {"Your standing", math.floor(reg.standing) .. " of 100"} end
    local tone = said("tone")
    if tone and WORDS[tone.value] then fields[#fields + 1] = {"Life is", WORDS[tone.value]} end
    add{kind = "card", paper = true, text = "Citizen file", sub = H.holder(), right = reg and ((tonumber(reg.convictions) or 0) > 0 and "convicted" or (tonumber(reg.open) or 0) > 0 and "open matter" or "clean") or nil,
        tone = reg and ((tonumber(reg.convictions) or 0) > 0 or (tonumber(reg.open) or 0) > 0) and "warn" or "good", fields = fields}
    if my and my.mode then
      add{kind = "section", text = "Licences"}
      for _, k in ipairs(H.ORDER) do local s = H.status(k) if s ~= "none" then add{text = H.CLASSES[k].name, right = H.WORD[s], tone = s == "valid" and "good" or "bad"} end end
      if guns and type(guns.ban) == "table" then add{text = "Gun ban", right = tonumber(guns.ban.left) and days(math.floor(guns.ban.left)) or "until a pardon", tone = "bad"} end
      if p[#p].kind == "section" then add{text = "No licence yet", tone = "quiet"} end
    end
    if reg and type(reg.entries) == "table" then
      add{kind = "section", text = "Register"}
      local shown = 0
      for _, e in ipairs(reg.entries) do
        if type(e) == "table" and type(e.what) == "string" and shown < 5 then
          shown = shown + 1
          local left = tonumber(e.till) and math.max(0, e.till - S.day())
          add{text = upper(e.what):sub(1, 70), sub = e.level == "conviction" and "A conviction" or e.level == "note" and "A note" or "In the record", right = left and days(left) or (e.state == "open" or e.state == "court") and "open" or "no end", tone = e.level == "conviction" and "warn" or "quiet"}
        end
      end
      if shown == 0 then add{text = "Nothing stands in it", right = "clean", tone = "good"} end
      add{text = "Clean days", right = tostring(math.floor(tonumber(reg.clean_days) or 0)), tone = "quiet"}
    end
    local people = C.people()
    if #people > 0 then
      add{kind = "section", text = "Who vouches for you"}
      local shown = 0
      for _, x in ipairs(people) do
        if shown < 6 then shown = shown + 1 add{text = x[1], sub = x[3] and "Speaks against you" or nil, tone = x[3] and "bad" or nil, right = ({friends = "a friend", work = "from work", home = "a neighbour", neighbour = "a neighbour", neighbours = "a neighbour", prison = "your officer"})[x[2]] or nil} end
      end
    end
    local yes, no = {}, {}
    for _, x in ipairs(C.open()) do table.insert(x[2] and yes or no, x) end
    if #yes > 0 then add{kind = "section", text = "Open to you now"} for _, x in ipairs(yes) do add{text = x[1], right = "yes", tone = "good"} end end
    if #no > 0 then add{kind = "section", text = "Closed, and why"} for _, x in ipairs(no) do add{text = x[1], sub = (tostring(x[3] or "Not now") .. (x[4] and ". " .. x[4] or "")):sub(1, 90), tone = "warn"} end end
    return p
  end
  return C
end
