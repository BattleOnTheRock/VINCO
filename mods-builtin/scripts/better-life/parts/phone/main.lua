-- Phone apps: Mail, Contacts, Browser and Documents on the game's phone, for everything the other parts of Better Life have to say.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing.
-- The game's phone itself is left alone: the menu shows its apps over the glass only while the phone is out (vh.phone_app).
-- This part knows nobody. Other mods talk to it with events:
--   a letter     vh.emit("mail", {sender = "Bank", subject = "...", text = "...", app = "economy.bank", path = "bills"})
--                with from = ID, id = "..." and replies = {{id = "yes", text = "I will come"}, ... up to three} it can be answered: "mail_reply"
--                {from, id, reply}, once. A letter thrown away or never answered sends nothing
--   contacts     on "contacts_ask" answer vh.emit("contacts", {from = ID, list = {{id = "...", name = "...", sub = "...",
--                acts = {{act = "...", text = "...", right = "$50", confirm = "...?", why = "Not now"}}}}}); a choice comes back as
--                "contact_call" {from = ID, id = "...", act = "..."}
--   a site       on "web_ask" answer vh.emit("web_site", {from = ID, id = "...", name = "...", about = "...", items = {...}}) with the
--                items of a phone page (kind, text, sub, right, confirm, why, act); a choice comes back as "web_do" {from, id, act}.
--                picture = the name or the key of a model, or the hash of a thing, on a row, a step or a card, and the kind "photo" for a
--                large one; the same in documents and for what a contact can do
--   documents    on "docs_ask" answer vh.emit("docs", {from = ID, list = {{id = "...", name = "...", group = "Money", sub = "...", tone = "good",
--                items = {...}, app = "economy.bank", path = "loan"}}}); an empty list when there are none any more. Items as for a site, and
--                also kind "card" (with fields, and face = true for a licence with a place for a face) and "button". A choice comes back as "doc_do" {from, id, act}. A letter leads to one with
--                app = "phone.docs", path = "d:" .. from .. "|" .. id. Groups: Home, Money, Insurance, Vehicles, Health, Work, or your own
--   more pages   a site may have some: pages = {prices = {...items...}}, and an item with open = "prices" leads there. An item of the kind
--                "step" with an act comes back with dir = -1 or 1. A contact may have say = "what they say when they pick up"
--   calls        "phone_call": see more.lua, where calendar, jobs, news, garage, notes and small ads are too
if not vh.has("phone_app") then
  local page = vh.page("Phone apps")
  page:info("This needs a newer menu: apps on the phone came with it.")
  return
end
local KEEP, ASK, OLD = 30, 3000, 30000            -- letters; milliseconds between two questions; an answer older than this is gone
local function n(name, ...) return vh.native(name, ...) end
local cfg
local who, mails, last = nil, {}, 0                -- last: the number of the newest letter, so that an open one stays itself
local contacts, sites, news, docs = {}, {}, {}, {}   -- from -> {at, list}; from.id -> {at, ...}; from -> {at, text}; from -> {at, from, list}
local nextAsk = {contacts = 0, web = 0, news = 0, docs = 0, dates = 0, jobs = 0, cars = 0}
local M                                            -- more.lua; without it the Browser has My day and the sites, as it was
local compile = load                               -- "load" is somebody else below

local function text(v, most) return type(v) == "string" and v ~= "" and v:sub(1, most) or type(v) == "number" and tostring(v) or nil end
local function picture(v)                         -- a model or a thing of the menu's libraries, as vh.phone_app takes it
  return math.type(v) == "integer" and v ~= 0 and v or type(v) == "string" and #v <= 60 and text(v, 60) or nil
end
local function replies(v)                         -- up to three answers to a letter
  local out = {}
  for _, r in ipairs(type(v) == "table" and v or {}) do if type(r) == "table" and text(r.id, 40) and text(r.text, 70) and #out < 3 then out[#out + 1] = {id = text(r.id, 40), text = text(r.text, 70)} end end
  return #out > 0 and out or nil
end
local function unread() local c = 0; for _, m in ipairs(mails) do if not m.read then c = c + 1 end end return c end
local function sign() vh.phone_badge("mail", unread()) end
local function save() if who then vh.store.set("mail_" .. who, mails) end; sign() end
local function load()                             -- each character has letters of their own
  local ped = n("PLAYER::PLAYER_PED_ID")
  if not ped or ped == 0 then return end
  local key = string.format("%X", vh.model_key(ped) or 0)
  if M then M.load(key) end
  if key == who then return end
  who, mails = key, {}
  local s = vh.store.get("mail_" .. key, nil)
  for _, m in ipairs(type(s) == "table" and s or {}) do
    if type(m) == "table" and text(m.subject, 70) and #mails < KEEP then
      last = last + 1
      mails[#mails + 1] = {no = last, sender = text(m.sender, 40) or "Somebody", subject = text(m.subject, 70), text = text(m.text, 500) or "", app = text(m.app, 40), path = text(m.path, 60), read = m.read == true, at = text(m.at, 20),
        from = text(m.from, 40), id = text(m.id, 60), replies = replies(m.replies), said = text(m.said, 70), part = m.part == true or nil}
    end
  end
  sign()
end
local function ask(what, event, value, every)    -- every: ms until the next question, when it is not the usual three seconds
  local now = vh.ticks()
  if now < nextAsk[what] then return end
  nextAsk[what] = now + (every or ASK)
  vh.emit(event, value or {})
end
local function fresh(list) for k, v in pairs(list) do if vh.ticks() - v.at > OLD then list[k] = nil end end return list end
local function sorted(list) local out = {}; for _, v in pairs(list) do out[#out + 1] = v end; table.sort(out, function(a, b) return a.name < b.name end); return out end

-- ---------------------------------------------------------------------------------------------------- mail
vh.on("mail", function(_, v)
  if type(v) ~= "table" or not text(v.subject, 70) then return end
  load()
  if not who then return end
  last = last + 1
  local m = {no = last, sender = text(v.sender, 40) or "Somebody", subject = text(v.subject, 70):gsub("^%l", string.upper), text = text(v.text, 500) or "", app = text(v.app, 40), path = text(v.path, 60), read = false,
             from = text(v.from, 40), id = text(v.id, 60), replies = text(v.from, 40) and text(v.id, 60) and replies(v.replies) or nil,
             at = string.format("%02d:%02d", n("CLOCK::GET_CLOCK_HOURS") or 0, n("CLOCK::GET_CLOCK_MINUTES") or 0)}
  m.part = m.from and M and M.runs(m.from) or nil      -- a part of Better Life that runs: when it is off later, nobody reads an answer
  table.insert(mails, 1, m)
  while #mails > KEEP do table.remove(mails) end
  save()
  if cfg.tell and not (M and M.story()) then vh.note{kind = "info", title = "Mail", text = m.sender .. ": " .. m.subject} end      -- in a mission the number on the app says it
end)
vh.on("player_spawned", load)                     -- another character: the number on the app is theirs
local function mailView(path)
  load()
  local no = tonumber(path:match("^letter:(%d+)$"))
  if no then
    local m
    for _, x in ipairs(mails) do if x.no == no then m = x end end
    if not m then return {title = "Mail", {kind = "text", text = "This letter is gone."}} end
    if not m.read then m.read = true; save() end
    local p = {title = m.sender, {kind = "section", text = m.subject}, {kind = "text", text = m.text ~= "" and m.text or m.subject}}
    if m.said then p[#p + 1] = {kind = "section", text = "You wrote back"}; p[#p + 1] = {kind = "text", text = m.said}
    elseif m.replies then
      p[#p + 1] = {kind = "section", text = "Write back"}
      local off = M and M.rests(m.part, m.from) and "Nobody reads it now: that part is switched off" or nil      -- an answer nobody hears would be lost
      for _, r in ipairs(m.replies) do p[#p + 1] = {text = r.text, why = off, on = function()
        if m.said or M and M.rests(m.part, m.from) then return end
        m.said, m.replies = r.text, nil
        save()
        vh.log("phone: letter answered, " .. m.from .. " " .. r.id)
        vh.emit("mail_reply", {from = m.from, id = m.id, reply = r.id})
      end} end
    end
    if m.app then p[#p + 1] = {kind = "button", text = "Open the app", on = function() if not vh.phone_open(m.app, m.path) then vh.notify("Mail: this app is not there now") end end} end
    p[#p + 1] = {text = "Delete this letter", danger = true, confirm = "Delete this letter?", on = function()
      for k, x in ipairs(mails) do if x == m then table.remove(mails, k) break end end
      save()
      vh.phone_open("mail")
    end}
    return p
  end
  local answer = path == "answer"                 -- only those that wait for an answer
  local p = {title = answer and "To answer" or "Mail"}
  for _, m in ipairs(mails) do if not answer or m.replies and not m.said then p[#p + 1] = {text = m.sender, sub = m.subject, right = m.read and (m.at or "") or "new", tone = not m.read and "good" or "quiet", open = "letter:" .. m.no} end end
  if answer then
    if #p == 0 then p[1] = {kind = "text", text = "No letter waits for an answer."} end
    return p
  end
  if #mails == 0 then return {title = "Mail", {kind = "text", text = "No letters. Bills, reminders and answers of the offices come here."}} end
  p[#p + 1] = {text = "Delete all letters", danger = true, confirm = "Delete all " .. #mails .. " letters?", on = function() mails = {}; save() end}
  return p
end

-- ---------------------------------------------------------------------------------------------------- contacts
vh.on("contacts", function(_, v)
  if type(v) == "table" and text(v.from, 40) and type(v.list) == "table" then contacts[v.from] = {at = vh.ticks(), from = v.from, list = v.list} end
end)
local function item(a, on, base)                 -- what another mod sent, as an item of a page: only texts are taken over. base: the site it may lead within
  if type(a) ~= "table" then return nil end
  local kind = ({head = 1, section = 1, text = 1, bar = 1, card = 1, photo = 1, notice = 1})[a.kind] and a.kind or nil
  local name = text(a.text, kind == "text" and 500 or 70)
  if not name then return nil end
  local fields
  if kind == "card" then
    fields = {}
    for _, f in ipairs(type(a.fields) == "table" and a.fields or {}) do
      if #fields < 8 and type(f) == "table" and text(f[1], 40) and text(f[2], 40) then fields[#fields + 1] = {text(f[1], 40), text(f[2], 40)} end
    end
  end
  if (a.kind == "button" or a.kind == "step") and a.act ~= nil then kind = a.kind end
  local does = not kind or kind == "button" or kind == "step" or kind == "photo"
  return {kind = kind, picture = picture(a.picture), face = kind == "card" and a.face == true or nil, paper = kind == "card" and a.paper == true or nil, half = (not kind or kind == "button") and a.half == true or nil, fields = fields, danger = a.danger == true or nil, text = name, sub = text(a.sub, 90), right = text(a.right, 40), why = text(a.why, 80), confirm = text(a.confirm, 200), value = tonumber(a.value) or 0,
          tone = ({good = 1, warn = 1, bad = 1, quiet = 1})[a.tone] and a.tone or nil, on = does and a.act ~= nil and on or nil, open = base and (not kind or kind == "photo") and a.act == nil and text(a.open, 40) and base .. text(a.open, 40) or nil}
end
local function contactView(path)
  load()
  local own = M and M.contactPage(path)
  if own then return own end
  ask("contacts", "contacts_ask")
  local from, id = path:match("^c:(.-)|(.+)$")
  local list = {}
  for _, g in pairs(fresh(contacts)) do
    for _, c in ipairs(g.list) do
      if type(c) == "table" and text(c.name, 40) and text(c.id, 40) then
        if from == g.from and id == text(c.id, 40) then
          local p = {title = text(c.name, 40)}
          if text(c.sub, 200) then p[1] = {kind = "text", text = text(c.sub, 200)} end
          if text(c.say, 300) then p[#p + 1] = {kind = "text", text = text(c.say, 300)} end
          for _, a in ipairs(type(c.acts) == "table" and c.acts or {}) do p[#p + 1] = item(a, function() vh.emit("contact_call", {from = from, id = id, act = a.act}); nextAsk.contacts = 0 end) end
          return p
        end
        list[#list + 1] = {name = text(c.name, 40), sub = text(c.sub, 90), open = "c:" .. g.from .. "|" .. text(c.id, 40)}
      end
    end
  end
  if from then return {title = "Contacts", {kind = "text", text = "This number does not answer any more."}} end
  table.sort(list, function(a, b) return a.name < b.name end)
  local p = {title = "Contacts"}
  if M then M.contactRows(p) end
  for _, c in ipairs(list) do p[#p + 1] = {text = c.name, sub = c.sub, open = c.open} end
  if #p == 0 then p[1] = {kind = "text", text = "Nobody to call yet. Car care, Injuries, Friends, Home and Small businesses put their numbers here."} end
  return p
end

-- ---------------------------------------------------------------------------------------------------- browser
vh.on("web_site", function(_, v)
  if type(v) == "table" and text(v.from, 40) and text(v.id, 40) and text(v.name, 40) and type(v.items) == "table" then
    sites[v.from .. "|" .. v.id] = {at = vh.ticks(), key = v.from .. "|" .. v.id, from = v.from, id = v.id, name = text(v.name, 40), about = text(v.about, 90), items = v.items, pages = type(v.pages) == "table" and v.pages or nil}
  end
end)
vh.on("day_line", function(_, v) if type(v) == "table" and text(v.from, 40) and text(v.text, 120) then news[v.from] = {at = vh.ticks(), name = text(v.from, 40), text = text(v.text, 120)} end end)
local function webView(path)
  if path == "news" then
    ask("news", "day_ask", {peek = true})
    local p = {title = "My day"}
    for _, l in ipairs(sorted(fresh(news))) do p[#p + 1] = {text = l.name, sub = l.text} end
    if #p == 0 then p[1] = {kind = "text", text = "Nothing to report."} end
    return p
  end
  -- The first page and a site show what the sites say now: asked every three seconds. A page of the phone's own (garage, notes, small ads)
  -- only needs to know which sites there are: every fifteen seconds keeps them known (OLD) and spares every site its answer, City news its pages.
  local page = path:match("^(%a+):")
  local mine = page ~= nil and page ~= "site"
  if not mine and nextAsk.web - vh.ticks() > ASK then nextAsk.web = 0 end      -- back from such a page: at once
  ask("web", "web_ask", nil, mine and 15000 or nil)
  load()
  local own = M and M.view(path)
  if own then return own end
  local key, inside = path:match("^site:([^#]+)#?(.*)$")
  local s = fresh(sites)[key or ""]
  local items = s and (inside == "" and s.items or s.pages and s.pages[inside])
  if type(items) == "table" then
    local p = {title = s.name}
    for _, a in ipairs(items) do if #p < 80 then p[#p + 1] = item(a, function(dir) vh.emit("web_do", {from = s.from, id = s.id, act = a.act, dir = tonumber(dir) or nil}); nextAsk.web = 0 end, "site:" .. key .. "#") end end
    return p
  end
  if path ~= "" then return {title = "Browser", {kind = "text", text = "This page can't be reached."}} end
  local p = {title = "Browser", {text = "My day", sub = "Money, homes, shops and friends at a glance", open = "news"}}
  if M then M.homeRows(p) end
  for _, x in ipairs(sorted(sites)) do p[#p + 1] = {text = x.name, sub = x.about, open = "site:" .. x.key} end
  return p
end

-- ---------------------------------------------------------------------------------------------------- documents
local GROUPS = {"ID and licences", "Home", "Money", "Insurance", "Vehicles", "Health", "Work"}
vh.on("docs", function(_, v)
  if type(v) == "table" and text(v.from, 40) and type(v.list) == "table" then docs[v.from] = {at = vh.ticks(), from = v.from, name = v.from, list = v.list} end
end)
local docsSince                                    -- when nobody had answered yet
local function docsView(path)
  ask("docs", "docs_ask")
  local from, id = path:match("^d:(.-)|(.+)$")
  local by, more, count, now = {}, {}, 0, vh.ticks()
  for _, g in ipairs(sorted(fresh(docs))) do
    for _, d in ipairs(g.list) do
      local name = type(d) == "table" and text(d.id, 40) and text(d.name, 60)
      if name and g.from == from and text(d.id, 40) == id then
        local p = {title = name}
        for _, a in ipairs(type(d.items) == "table" and d.items or {}) do
          if #p < 40 then p[#p + 1] = item(a, function() vh.emit("doc_do", {from = from, id = id, act = a.act}); nextAsk.docs = 0 end) end
        end
        if text(d.app, 40) then p[#p + 1] = {kind = "button", text = "Open the app", on = function() if not vh.phone_open(text(d.app, 40), text(d.path, 60)) then vh.notify("Documents: this app is not there now") end end} end
        return p
      elseif name then
        local group = text(d.group, 30) or "Other"
        if not by[group] then by[group] = {}; more[#more + 1] = group end
        table.insert(by[group], {text = name, sub = text(d.sub, 60), tone = ({good = 1, warn = 1, bad = 1, quiet = 1})[d.tone] and d.tone or nil, open = "d:" .. g.from .. "|" .. text(d.id, 40)})
        count = count + 1
      end
    end
  end
  docsSince = count == 0 and (docsSince or now) or nil
  if docsSince and now - docsSince < 2500 then return {title = "Documents", {kind = "text", text = "Fetching your documents ..."}} end
  if from then return {title = "Documents", {kind = "text", text = "This document is not valid any more."}} end
  if count == 0 then return {title = "Documents", {kind = "text", text = "No documents yet. Economy, Home, Small businesses, Injuries and Police Supremacy keep theirs here."}} end
  table.sort(more)
  local p, done = {title = "Documents"}, {}
  local function add(group)
    if done[group] or not by[group] then return end
    done[group] = true
    p[#p + 1] = {kind = "section", text = group}
    for _, d in ipairs(by[group]) do p[#p + 1] = d end
  end
  for _, g in ipairs(GROUPS) do add(g) end
  for _, g in ipairs(more) do add(g) end
  return p
end

local more, common
if vh.read_file then more, common = vh.read_file("more.lua"), vh.read_file("stage.lua") end
if more and common then
  M = compile(more, "=more")()(vh, compile(common, "=stage")()(vh, "phone"), {text = text, item = item, ask = ask, fresh = fresh, sorted = sorted, load = load, docs = docs, contacts = contacts,
    sites = function() return fresh(sites) end, cfg = function() return cfg or {calls = true} end})
end
vh.phone_app{id = "mail", name = "Mail", icon = "mail", colour = 0x9A4F5C, view = mailView}
vh.phone_app{id = "contacts", name = "Contacts", icon = "call", colour = 0x3B8B6E, view = contactView}
vh.phone_app{id = "web", name = "Browser", icon = "globe", colour = 0x44617F, view = webView}
vh.phone_app{id = "docs", name = "Documents", icon = "note", colour = 0x7A6A55, view = docsView}

local page = vh.page("Phone apps")
page:section("On the phone")
page:info("Tap the key (ME > View > Phone apps key, K at first): the phone comes out of your pocket with these apps.")
page:status("Letters", function() return #mails .. (unread() > 0 and ", " .. unread() .. " new" or "") end)
local rows = {{id = "tell", label = "Tell me about new letters", default = true}}
if M then
  page:status("Missed calls", function() return tostring(#M.my().missed) end)
  page:status("Things from the small ads", function() return tostring(#M.my().things) end)
  rows[2] = {id = "calls", label = "Let people ring", default = true, help = "Calls of buyers, jobs and dates. Off: all of them go to the mailbox, and you ring back when you like."}
end
cfg = not page.settings and {tell = true, calls = true} or page:settings(rows)
page:section("Try it")
page:action("Test: send me a letter", function()
  vh.emit("mail", {sender = "Post office", subject = "A letter to try it out", text = "If you can read this on your phone, the Mail app works. The button below leads to your contacts.", app = "phone.contacts"})
end)
if M then
  page:action("Test: somebody rings", function()
    vh.emit("phone_call", {from = "phone-test", id = "try", name = "Post office", text = "Just a try. Can you hear us?", voice = "We only wanted to try the line. Good day.", answers = {{id = "yes", text = "Loud and clear"}, {id = "so", text = "So so"}, {id = "no", text = "Not a word"}}})
  end)
  page:help("Three answers, or let it ring: then it is under Missed calls in Contacts, with a message in the mailbox.")
end
load()
