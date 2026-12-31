-- Offices you walk into: what other parts of the city have to do with you, at a counter. Nothing is decided here: each part shows its matters
-- and does them itself, this one only asks, shows and passes on what you choose.
--   counter_ask     {kind}: a part that has something for such a counter answers "counter" {from, kind, name, items}. What you choose goes back
--                   as "counter_do" {from, kind, act, dir}, and "counter_said" {from, text, ok} is what the person says to it.
--                   kind: school, insurance, practice; a mod of your own can answer for any kind of counter in main.lua
--   others          the page a part has in the browser of the phone (job board, homes for sale), its paper (the court), the numbers in the
--                   contacts (evening school) and the matters of the city offices ("office_ask") are shown as they are
return function(vh, H)
  local O = {}
  local S, P = H.S, H.people
  local MAIN = {jobs = "Work", homes = "Home and sleep", school = "Driving licence", insurance = "Economy", practice = "Injuries", law = "Court", town = "City services"}
  -- ask -> what comes back, how it is told what you chose
  local ASK = {
    counter = function(kind) vh.emit("counter_ask", {kind = kind}) end, site = function() vh.emit("web_ask", {}) end,
    docs = function() vh.emit("docs_ask", {}) end, contacts = function() vh.emit("contacts_ask", {}) end,
  }
  local TELL = {
    counter = function(v) vh.emit("counter_do", v) end, site = function(v) vh.emit("web_do", v) end,
    docs = function(v) vh.emit("doc_do", v) end, contacts = function(v) vh.emit("contact_call", v) end,
  }
  -- which of it belongs to which counter: {way, from, id}; leave: whoever chooses something goes to do it
  local FROM = {
    jobs = {{"site", "work", "jobs", leave = true}, {"contacts", "city-careers", "office", leave = true}},
    homes = {{"site", "home", "homes", leave = true}},
    law = {{"docs", "court", "matter"}},
    school = {}, insurance = {}, practice = {}, town = {},
  }
  local OFFICES = {town = {town = true, tax = true, licence = true}, law = {court = true}}
  local GREET = {jobs = "Sit down. Let us see what there is for you.", homes = "You are looking for something of your own?", school = "Theory first, then the road.", insurance = "Nothing happens to most people. Are you most people?",
    practice = "The doctor has a moment. What is it?", law = "Say nothing to anybody but me.", town = "Take a number. No, I am joking. What is it about?"}
  O.FROM, O.OFFICES = FROM, OFFICES

  local got, cases = {}, {}                        -- "way|from|id" -> {items, pages, name, at}; "from|id" -> a matter of an office
  local askedAt = -1e9
  local function str(v, most) if type(v) == "number" then v = tostring(v) end return type(v) == "string" and v ~= "" and v:sub(1, most) or nil end
  local function keep(way, from, id, items, pages, name)
    if type(from) ~= "string" or type(items) ~= "table" then return end
    got[way .. "|" .. from .. "|" .. tostring(id)] = {way = way, from = from, id = id, items = items, pages = type(pages) == "table" and pages or {}, name = str(name, 40), at = vh.ticks()}
  end
  local function changed() if H.visit and FROM[H.visit.k.id] then H.refresh() end end
  local function wanted(way, from, id)
    for _, list in pairs(FROM) do for _, w in ipairs(list) do if w[1] == way and w[2] == from and w[3] == id then return true end end end
  end
  vh.on("web_site", function(_, v) if type(v) == "table" and wanted("site", v.from, v.id) then keep("site", v.from, v.id, v.items, v.pages, v.name) changed() end end)
  vh.on("docs", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    for _, d in ipairs(v.list) do if type(d) == "table" and wanted("docs", v.from, d.id) then keep("docs", v.from, d.id, d.items, nil, d.name) changed() end end
  end)
  vh.on("contacts", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    for _, c in ipairs(v.list) do if type(c) == "table" and wanted("contacts", v.from, c.id) then keep("contacts", v.from, c.id, c.acts, nil, c.name) changed() end end
  end)
  vh.on("counter", function(_, v) if type(v) == "table" and type(v.kind) == "string" then keep("counter", v.from, v.kind, v.items, v.pages, v.name) changed() end end)
  vh.on("counter_said", function(_, v) if type(v) == "table" and H.visit and str(v.text, 300) then H.tell(str(v.text, 300), v.ok == false and "bad" or nil) O.ask(H.visit, true) end end)
  vh.on("office_case", function(_, v)
    if type(v) ~= "table" or type(v.from) ~= "string" or v.id == nil or not str(v.title, 70) or type(v.acts) ~= "table" then return end
    cases[v.from .. "|" .. tostring(v.id)] = {from = v.from, id = v.id, office = v.office, title = str(v.title, 70), text = str(v.text, 400), acts = v.acts, due = tonumber(v.due), at = vh.ticks()}
  end)
  vh.on("office_case_drop", function(_, v) if type(v) == "table" and v.id ~= nil then cases[tostring(v.from) .. "|" .. tostring(v.id)] = nil end end)
  vh.on("office_said", function(_, v) if type(v) == "table" and H.visit and H.visit.waits == tostring(v.from) .. "|" .. tostring(v.id) then H.visit.waits = nil; H.tell(str(v.text, 300) or "That is done.", v.ok == false and "bad" or nil) O.ask(H.visit, true) end end)

  function O.ask(v, again)                         -- at most every five seconds, and at once after something was done
    if not again and vh.ticks() - askedAt < 5000 then return end
    askedAt = vh.ticks()
    local ways = {counter = true}
    for _, w in ipairs(FROM[v.k.id] or {}) do ways[w[1]] = true end
    for way in pairs(ways) do ASK[way](v.k.id) end
    if OFFICES[v.k.id] then vh.emit("office_ask", {}) end
  end
  local TONE, KIND = {good = 1, warn = 1, bad = 1, quiet = 1}, {head = 1, section = 1, text = 1, bar = 1, card = 1, button = 1, step = 1}
  local function row(v, g, a, leave)               -- what another part sent, as a row of this page: texts, and what goes back to them
    if type(a) ~= "table" then return end
    local kind = KIND[a.kind] and a.kind or nil
    local text = str(a.text, kind == "text" and 500 or 70)
    if not text or a.act == "way" then return end  -- "Lead me there" is for the phone
    local fields
    if kind == "card" then
      fields = {}
      for _, f in ipairs(type(a.fields) == "table" and a.fields or {}) do if #fields < 8 and type(f) == "table" and str(f[1], 40) and str(f[2], 40) then fields[#fields + 1] = {str(f[1], 40), str(f[2], 40)} end end
    end
    local does = a.act ~= nil and (not kind or kind == "button" or kind == "step")
    if not does and (kind == "button" or kind == "step") then kind = nil end
    local open = not does and not kind and str(a.open, 40)
    return {kind = kind, text = text, sub = str(a.sub, 90), right = str(a.right, 40), why = str(a.why, 90), confirm = str(a.confirm, 200), tone = TONE[a.tone] and a.tone or nil, value = tonumber(a.value), fields = fields, danger = a.danger == true or nil,
      open = open and g.pages[open] and g.way .. "|" .. g.from .. "|" .. tostring(g.id) .. "|" .. open or nil,
      on = does and function(d)
        if leave or a.leave == true then H.leave() end
        TELL[g.way]({from = g.from, id = g.id, kind = g.id, act = a.act, dir = d})
        if H.visit == v then vh.after(300, function() if H.visit == v then O.ask(v, true) end end) end
      end or nil}
  end
  local function rows(p, v, g, items, leave) for _, a in ipairs(items) do if #p >= 70 then break end p[#p + 1] = row(v, g, a, leave) end end
  local function fresh(g) return g and H.fresh(g.at, 15000) and g or nil end
  local function due(c) local d = c.due and c.due - S.day(); return d and (d < 0 and "late" or d == 0 and "today" or d == 1 and "until tomorrow" or d < 30 and "in " .. d .. " days") or nil end
  local function matters(kind)
    local list = {}
    for _, c in pairs(cases) do if OFFICES[kind] and OFFICES[kind][c.office] and H.fresh(c.at, 15000) then list[#list + 1] = c end end
    table.sort(list, function(a, b) if (a.due or 1e9) ~= (b.due or 1e9) then return (a.due or 1e9) < (b.due or 1e9) end return a.title < b.title end)
    return list
  end
  local function matter(v, key)                    -- one of them, with what can be done
    local c = cases[key]
    if not c then return {title = v.place.name, {kind = "text", text = "This is settled."}} end
    local p = {title = c.title:sub(1, 40), {kind = "text", text = c.text or c.title}}
    for _, a in ipairs(c.acts) do
      if type(a) == "table" and str(a.act, 80) and str(a.text, 70) and #p < 8 then
        p[#p + 1] = {kind = "button", text = str(a.text, 70), right = str(a.right, 40), why = str(a.why, 90) or v.waits and "One moment" or nil, danger = a.danger == true or nil, on = function()
          v.waits = key
          vh.emit("office_do", {from = c.from, id = c.id, act = a.act, clerk = v.who, kind = P.regular(P.of(v.place))})
          vh.after(1500, function() if H.visit == v and v.waits == key then v.waits = nil; H.tell("I cannot find that just now. Please come back later.", "bad") end end)
        end}
      end
    end
    return p
  end
  local function view(v, path)
    O.ask(v)
    local id = v.k.id
    if path:sub(1, 2) == "m:" then return matter(v, path:sub(3)) end
    local way, from, what, page = path:match("^(%l+)|([^|]+)|([^|]+)|(.+)$")
    if way then
      local g = got[way .. "|" .. from .. "|" .. what]
      local items = g and g.pages[page]
      local p = {title = g and g.name or v.place.name}
      local leave = false
      for _, w in ipairs(FROM[id]) do if w[1] == way and w[2] == from and w[3] == what then leave = w.leave end end
      if type(items) == "table" then rows(p, v, g, items.items or items, leave) end
      if #p == 0 then p[1] = {kind = "text", text = "This is settled."} end
      return p
    end
    local p = {title = v.place.name}
    local list = matters(id)
    local first = {}                               -- in the Harrelson Building: what is trade or a permit stands above the rest
    if v.place.trade then
      local rest = {}
      for _, c in ipairs(list) do local l = (c.from == "business" or c.id == "camp") and first or rest l[#l + 1] = c end
      if #first > 0 then p[1] = {kind = "section", text = "Trade and permits"} end
      list = first
      for _, c in ipairs(rest) do list[#list + 1] = c end
      first = #list - #rest
    else first = 0 end
    if #list > 0 and first == 0 then p[#p + 1] = {kind = "section", text = "Your matters"} end
    for i, c in ipairs(list) do
      if i == first + 1 and first > 0 then p[#p + 1] = {kind = "section", text = "Your matters"} end
      if #p < 30 then p[#p + 1] = {text = c.title, sub = c.text and c.text:sub(1, 90) or nil, right = due(c), tone = due(c) == "late" and "bad" or c.due and "warn" or nil, open = "m:" .. c.from .. "|" .. tostring(c.id)} end
    end
    local before = #p
    for _, w in ipairs(FROM[id]) do local g = fresh(got[w[1] .. "|" .. w[2] .. "|" .. w[3]]); if g then rows(p, v, g, g.items, w.leave) end end
    for _, g in pairs(got) do if g.way == "counter" and g.id == id and fresh(g) then rows(p, v, g, g.items) end end
    if #p == before and #list == 0 then
      local on = v.at and vh.ticks() - v.at > 1500
      p[1] = {kind = "text", text = not on and "One moment, please ..." or id == "town" and "There is nothing open with your name on it. Come back when a letter says so." or "Nobody has anything for you here today. The part \"" .. MAIN[id] .. "\" of Better Life brings what this counter is for."}
      if not on then vh.after(1600, function() if H.visit == v then H.refresh() end end) end
    end
    p[#p + 1] = P.talkRow(v)
    return p
  end
  for id in pairs(FROM) do
    local k = H.BY[id]
    k.view = view
    k.enter = function(v) O.ask(v, true) if not v.says or P.of(v.place).visits <= 1 then v.says = GREET[id] end end
  end
  O.got, O.cases = got, cases
  return O
end
