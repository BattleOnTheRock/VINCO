-- City services, more desks: a new name, a permit for a stall, and what stands in the register. Loaded by town.lua.
--   a name       at the counter it counts at once, by phone from tomorrow on. The papers of Licence and wallet follow by themselves ("name_set")
--   a stall      seven days a table on the pavement ("city_permit" {kind = "stall"}): Small businesses has the stall
--   register     Police Supremacy or Record and court keep it. The ways out of it are theirs; the clerk of the court office and of the town
--                hall reads them out ("docs") and passes on what you choose ("doc_do"), the same as you do in Documents, Register

return function(vh, H, T)
  local S, ID, D = H.S, H.ID, {}
  local NAME, NAME_PHONE, STALL, STALL_PHONE, STALL_DAYS, AGAIN = 60, 85, 45, 60, 7, 10
  D.NAME, D.STALL = NAME, STALL
  local SOME = {"Alex Rivera", "Robin Hale", "Dana Whitlock", "Kit Moreno", "Jo Castell", "Sam Delgado"}
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function log(...) H.log("desk: " .. string.format(...)) end

  -- ---------------------------------------------------------------- what the register says
  local reg, regAt = nil, -1e9
  vh.on("register", function(_, v) if type(v) == "table" and type(v.from) == "string" then reg, regAt = v, vh.ticks() end end)
  local function register() return reg and vh.ticks() - regAt < 60000 and reg or nil end
  local function open() local r = register() return r and (r.warrant == true or whole(r.open) > 0) or false end
  local ways, about, readAt = {}, nil, -1e9       -- act -> its row in the paper of the register; the entry they are about
  local function worst()                          -- the heaviest conviction, open to everybody
    local r, best = register(), nil
    for _, e in ipairs(r and type(r.entries) == "table" and r.entries or {}) do
      if type(e) == "table" and e.level == "conviction" and type(e.id) == "string" and (not best or whole(e.grade) > whole(best.grade)) then best = e end
    end
    return best
  end
  local function press(act) vh.emit("doc_do", {from = reg.from, id = "register", act = act}) end
  vh.on("docs", function(_, v)
    if not about or not reg or type(v) ~= "table" or v.from ~= reg.from or type(v.list) ~= "table" then return end
    for _, d in ipairs(v.list) do
      if type(d) == "table" and d.id == "register" and type(d.items) == "table" then
        local found, card = {}, d.items[1]
        for _, i in ipairs(d.items) do local act = type(i) == "table" and type(i.act) == "string" and i.act:match("^way:(%l+)$"); if act then found[act] = i end end
        if next(found) or type(card) == "table" and card.sub == "A conviction" then ways, readAt = found, vh.ticks() end
      end
    end
  end)
  local looking = false
  function D.look(fn)                             -- reads the ways out of the worst entry; fn once they are there
    if looking then return end
    looking = true
    vh.emit("register_ask", {})
    vh.after(200, function()
      about = worst()
      if not about then looking, ways = false, {} if fn then fn() end return end
      press("entry:" .. about.id:sub(1, 80))
      vh.emit("docs_ask", {})
      vh.after(250, function() looking = false; press("back"); if fn then fn() end end)
    end)
  end
  local SAID = {pardon = "I pass it on. The town hall answers in three days, by letter.", seal = "The certificate comes tomorrow. Then the judge wants a word with you.", good = "It is entered: a third shorter. Keep it up.",
                course = "Three sessions on three days. Be on time.", appeal = "The matter goes before the court again."}
  local TALKS = {session = true, judge = true}    -- the register talks on by itself
  function D.way(act, fn)                         -- fn(text, ok, more)
    local w = ways[act]
    if not w or not about or not register() then return fn("I do not find that in your file any more.", false) end
    if w.why then return fn(tostring(w.why) .. ".", false) end
    press("entry:" .. about.id:sub(1, 80))
    press("way:" .. act)
    if TALKS[act] then vh.after(300, function() press("back") end) return fn("The judge is waiting for you.", true, true) end
    ways = {}
    vh.emit("docs_ask", {})
    vh.after(500, function()
      local still = ways[act]
      press("back")
      vh.emit("register_ask", {})
      local ok = not (still and not still.why)
      log("%s for %s: %s", act, tostring(about and about.what), ok and "taken" or "not taken")
      fn(ok and SAID[act] or "That did not go through. The money, perhaps?", ok)
      D.look(T.tell)
    end)
  end

  -- ---------------------------------------------------------------- a new name
  local function clean(text)
    text = tostring(text or ""):gsub("%c", ""):gsub("%s+", " "):gsub("^ ", ""):gsub(" $", "")
    while #text > 28 or #text > 0 and not utf8.len(text) do text = text:sub(1, -2) end
    return #text >= 2 and text or nil
  end
  local function whyName(my)
    if my.newname then return "Your new name counts from tomorrow on" end
    if my.named and S.day() - whole(my.named) < AGAIN and S.day() >= whole(my.named) then return "Again in " .. AGAIN - (S.day() - whole(my.named)) .. " days" end
    if not my.address then return "First register your address" end
    if open() then return "Something is open in your register: settle it first" end
  end
  D.whyName = whyName
  local function named(my, name)
    my.name, my.named, my.newname = name, S.day(), nil
    T.save()
    vh.emit("name_set", {from = ID, name = name})
    S.deed("new_name", {points = 0})
    log("a new name")
    T.tell()
  end
  function D.name(text, phone)                    -- -> what is said, whether it worked
    local my, name = T.my(), clean(text)
    if not my then return "Not now.", false end
    local price = phone and NAME_PHONE or NAME
    local why = whyName(my) or not name and "That is no name" or T.pay(price, "a change of name")
    if why then return why .. ".", false end
    if T.bought then T.bought("name", price, "A change of name", {was = my.name}) end
    if phone then
      my.newname, my.named = name, S.day()
      T.save()
      T.tell()
      return "From tomorrow on you are " .. name .. ". The papers follow.", true
    end
    named(my, name)
    return "Good day, " .. name .. ". Your old papers count until the new ones are there.", true
  end
  local function typed(phone) vh.ask_text("Your new name", "", function(text) H.say((D.name(text, phone))) end) end
  vh.on("name_ask", function() local my = T.my() if my and my.name then vh.emit("name_set", {from = ID, name = my.name}) end end)

  -- ---------------------------------------------------------------- the stall
  function D.stall(my) return my.stall ~= nil and my.stall >= S.day() and my.stall <= S.day() + STALL_DAYS end
  local function stallPrice(phone) return T.rule("stalls") and 0 or phone and STALL_PHONE or STALL end
  local function tellStall(my) vh.emit("city_permit", {kind = "stall", till = my.stall}) end
  vh.on("city_permit_ask", function() local my = T.my() if my and D.stall(my) then tellStall(my) end end)

  -- ---------------------------------------------------------------- at the counters
  function D.tell(my, case, drop)
    if not D.stall(my) then my.stall = nil end
    if my.newname and my.named ~= S.day() then named(my, my.newname) end
    case("name", "Change your name", "What shall it be? It costs $" .. NAME .. ", and your licence and your wallet follow. The police keep the old name in your file.",
      {{act = "type", text = "I have one in mind", right = "$" .. NAME, why = whyName(my)}, {act = "some1", text = SOME[S.day() % #SOME + 1], right = "$" .. NAME, why = whyName(my)}, {act = "some2", text = SOME[(S.day() + 2) % #SOME + 1], right = "$" .. NAME, why = whyName(my)}})
    if H.runs("business") then
      local sum = stallPrice()
      case("stall", "Permit for a street stall", "A table on the pavement for " .. STALL_DAYS .. " days, today included. Between 8 and 20, and no alcohol.", {{act = "buy", text = "I take it", right = sum > 0 and "$" .. sum or "free", why = D.stall(my) and "You have one" or nil}})
    else drop("stall") end
    local e, r = about, register()
    if not r or not e then drop("pardon") return drop("ways") end
    local p = ways.pardon
    if p then case("pardon", "Ask for a pardon", ("It is about " .. e.what .. ". " .. tostring(p.sub or "")):sub(1, 250), {{act = "pardon", text = "I ask for it", right = p.right, why = p.why}}) else drop("pardon") end
    local acts = {}
    for _, act in ipairs({"judge", "session", "seal", "good", "course", "appeal"}) do local w = ways[act]; if w and #acts < 4 then acts[#acts + 1] = {act = act, text = tostring(w.text), right = w.right, why = w.why} end end
    if #acts > 0 then case("ways", "What stands in my register", "It says: " .. e.what .. ". There is something you can do about it.", acts, "court") else drop("ways") end
  end
  D.kinds = {
    name = {has = function() local my = T.my() return my ~= nil and (my.name or my.newname) ~= nil end, undo = function(d) local my = T.my() if my then my.newname, my.named, my.name = nil, nil, type(d) == "table" and d.was or nil; T.save(); vh.emit("name_set", {from = ID, name = my.name or ""}) end end},
    stall = {has = function() local my = T.my() return my ~= nil and D.stall(my) end, undo = function() local my = T.my() if my then my.stall = nil; T.save(); vh.emit("city_permit", {kind = "stall", till = S.day() - 1}) end end},
  }
  function D.act(id, act, _, phone, said)         -- -> text, ok, more; nil: said(text, ok, more) comes a moment later
    local my = T.my()
    if id == "name" then
      if act == "type" then local why = whyName(my) if why then return why .. ".", false end typed(phone) return "Write it down for me, please.", true, true end
      local i = act == "some1" and 1 or act == "some2" and 3
      return D.name(i and SOME[(S.day() + i - 1) % #SOME + 1], phone)
    elseif id == "stall" then
      local price = stallPrice(phone)
      local why = D.stall(my) and "You have one" or T.pay(price, "a permit for a stall")
      if why then return why .. ".", false end
      my.stall = S.day() + STALL_DAYS - 1
      T.save()
      tellStall(my)
      if T.bought and price > 0 then T.bought("stall", price, "A permit for a stall") end
      T.tell()
      return "Seven days. Keep it with you: somebody will ask for it.", true
    elseif id == "pardon" or id == "ways" then D.way(act, said) return nil end
    return "I cannot do that here.", false
  end

  -- ---------------------------------------------------------------- on the phone
  function D.rows(o, my, add, button)
    if o.id == "hall" then
      add({text = "Your name", right = my.newname or my.name or "as it always was", sub = my.newname and "From tomorrow on" or nil})
      if vh.has("phone_call") then add({kind = "input", text = "Change your name", sub = "By phone it costs $" .. NAME_PHONE, max = 28, why = whyName(my), on = function(text) if clean(text) then H.say((D.name(text, true))) end end})      -- written in the phone
      else button("Change your name", NAME_PHONE, "name", "type", whyName(my)) end
      if H.runs("business") then button("Permit for a street stall", stallPrice(true), "stall", "buy", D.stall(my) and "You have one" or nil) end
    end
    if o.id == "hall" or o.id == "court" then
      local r = register()
      if vh.ticks() - readAt > 8000 then readAt = vh.ticks(); D.look(T.tell) end
      add({kind = "section", text = "Your register"})
      if not r then return add({kind = "text", tone = "quiet", text = "Nobody keeps a register: it comes with Police Supremacy or Record and court."}) end
      add({text = about and about.what:gsub("^%l", string.upper):sub(1, 70) or open() and "Something is open" or "Clean", right = about and "convicted" or open() and "open" or "clean", tone = (about or open()) and "warn" or "good"})
      add({text = "What you can do about it", sub = "Sealing, good conduct, a course, a pardon", on = function() H.go("phone.docs", "d:" .. r.from .. "|register", "Phone apps") end})
    end
  end
  function D.docs(my, put, left)
    if my.name then put("name", "Certificate of a new name", my.name, {{"Name", my.name}, {"Since", "day " .. whole(my.named) % 1000}}) end
    if D.stall(my) then put("stall", "Permit for a stall", "A table on the pavement", {{"Runs out", left(my.stall)}}) end
  end
  return D
end
