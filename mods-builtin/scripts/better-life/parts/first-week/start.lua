-- First week, the other way in: start from the beginning. better-life/begin.lua knows the steps and holds back what is not open yet; this file sees
-- that you have reached one, keeps the counter of the town hall and the stand-ins on the phone, and says what comes next.
--   the identity card   a matter at the town hall ("office_case", City services), or ordered on the phone: it is there the next morning. Free
--   the account         opened in the app Bank: it is the account the game has anyway, no money moves
--   the first pay       "job_over"      the licence   "licence"      a roof   "homes", or a night at a motel ("slept")      the car   "economy"
--   notices             one new thing a day of the game, in the morning, in one note

return function(vh, S, ID, log)
  local W, B = {}, vh.better and vh.better.begin
  if not B then return nil end
  local my = vh.store.get("start", {})
  if type(my) ~= "table" then my = {} end
  local function save() vh.store.set("start", my) end
  local rebuild = function() end
  local function tr(t) return vh.translate and vh.translate(t) or t end      -- before texts are put together
  function W.on() return B.on() end
  local function text(t, tone) return {kind = "text", text = t, tone = tone} end
  local function step(id) for _, s in ipairs(B.steps()) do if s.id == id then return s end end end
  local function open(id) local s = step(id) return s ~= nil and s.state == "open" end
  function W.nexts(most)                          -- the names of what can be done now
    local out = {}
    for _, s in ipairs(B.steps()) do if s.state == "open" and #out < (most or 2) then out[#out + 1] = tr(s.name) end end
    return out
  end
  local FELT = {id = "You have an identity card. The bank, work and the driving school are open to you", account = "You have an account. Rent, bills and homes come from now on, one after the other", job = "Your first own money",
                drive = "You may drive. From now on the traffic rules count", roof = "You have a roof over your head", car = "Your car has its papers"}
  local apps
  local function reached(id, skipped)
    if not open(id) then return end
    vh.after(0, function()                        -- not under the feet of whoever told it
      if not B.done(id) then return end
      if id == "id" then my.ordered = nil save() vh.emit("office_case_drop", {from = ID, id = "idcard"}) end
      local list = W.nexts(2)
      if not skipped then vh.note{kind = "info", title = "Start from the beginning", text = tr(FELT[id]) .. (#list > 0 and ". " .. tr("Next") .. ": " .. table.concat(list, ", ") or ""), seconds = 12} end
      log("start: %s%s", id, skipped and " left out" or "")
      apps() rebuild()
    end)
  end
  W.reached = reached

  -- ---------------------------------------------------------------- the town hall
  local function case()
    if not open("id") then return end
    vh.emit("office_case", {from = ID, id = "idcard", office = "town", title = "Your first identity card", text = "Name, address, a photo. It is free, and you can take it with you.", acts = {{act = "make", text = "Here is my photo", right = "free"}}})
  end
  vh.on("office_ask", case)
  vh.on("office_do", function(_, v)
    if type(v) ~= "table" or v.from ~= ID or v.id ~= "idcard" then return end
    local ok = open("id") and v.act == "make"
    vh.emit("office_said", {from = ID, id = "idcard", ok = ok, text = ok and "Here you are. Welcome to Leonida." or "That matter is settled."})
    if ok then reached("id") end
  end)
  local function order()                          -- by phone: there the next morning
    if not open("id") or my.ordered then return end
    my.ordered = S.day()
    save()
    vh.notify("Town hall: your identity card is there tomorrow morning")
    rebuild()
  end

  -- ---------------------------------------------------------------- what tells that you have it
  vh.on("job_over", function(_, v) if type(v) == "table" and v.good ~= false then reached("job") end end)
  vh.on("licence", function(_, v) local k = type(v) == "table" and type(v.kinds) == "table" and v.kinds if k and (k.car == "valid" or k.bike == "valid") then reached("drive") end end)
  vh.on("homes", function(_, v) if type(v) == "table" and (tonumber(v.count) or 0) > 0 then reached("roof") end end)
  vh.on("slept", function(_, v) if type(v) == "table" and (v.place == "motel" or v.place == "bed" or v.place == "home") and (tonumber(v.hours) or 0) >= 1 then reached("roof") end end)
  vh.on("economy", function(_, v) if type(v) == "table" and type(v.papers) == "table" and v.papers.mine == true then reached("car") end end)

  -- ---------------------------------------------------------------- on the phone
  local function row(s)
    local right = s.state == "done" and "done" or s.state == "open" and "now" or "later"
    return {text = s.name, sub = s.state == "waits" and s.why or s.state == "open" and s.how or nil, right = right, tone = s.state == "done" and "good" or s.state == "waits" and "quiet" or nil}
  end
  local function steps(path)                      -- "today": what can be done now, two at most, for the first page of Today
    local p = {title = "Next steps"}
    local brief, some = path == "today", 0
    if not B.on() then p[1] = text("Everything is open to you.") return p end
    for _, s in ipairs(B.steps()) do if not brief or s.state == "open" and some < 2 then
      some = some + 1
      p[#p + 1] = row(s)
      if s.id == "id" and s.state == "open" then
        p[#p + 1] = my.ordered and text("Ordered. It is there tomorrow morning.", "good") or {kind = "button", text = "Order it by phone", sub = "There tomorrow morning", on = order}
      elseif s.id == "account" and s.state == "open" then p[#p + 1] = {kind = "button", text = "Open an account", on = function() reached("account") end} end
    end end
    if brief then
      if some == 0 then p[1] = text("Nothing to do today. One new thing opens every morning.", "quiet") end
      p[#p + 1] = {text = "All steps", sub = "What you have, and what comes later", open = "all"}
    end
    return p
  end
  local STAND = {                                 -- the apps of parts that still wait: one sentence instead of silence
    {part = "economy", id = "bank", name = "Bank", icon = "bank", colour = 0x2F6F8F},
    {part = "licence", id = "wallet", name = "My wallet", icon = "card", colour = 0x2B6E73},
    {part = "home", id = "estate", name = "Homes", icon = "home", colour = 0x4C7A3D},
  }
  local shown = {}
  apps = function()
    if not vh.has("phone_app") then return end
    local on = B.on()
    if on and not shown.steps then shown.steps = vh.phone_app{id = "steps", name = "Next steps", icon = "note", colour = 0x4F6B8A, view = steps}
    elseif not on and shown.steps then vh.phone_remove("steps") shown.steps = nil end
    for _, a in ipairs(STAND) do
      local want = on and B.waits(a.part) and B.wanted(a.part)
      if want and not shown[a.id] then
        shown[a.id] = vh.phone_app{id = a.id, name = a.name, icon = a.icon, colour = a.colour, view = function()
          local _, why = B.open(a.part)
          local p = {title = a.name}
          if a.id == "bank" and open("account") then
            p[1] = text("Welcome. With your identity card you can open an account here. It is free, and your money stays where it is.")
            p[2] = {kind = "button", text = "Open an account", on = function() reached("account") end}
          else p[1] = text(tr(why or "It is open to you in a moment") .. ".", "quiet") end
          p[#p + 1] = {text = "Next steps", on = function() if vh.has("phone_open") then vh.phone_open("steps", "") end end}
          return p
        end}
      elseif not want and shown[a.id] then vh.phone_remove(a.id) shown[a.id] = nil end
    end
  end

  -- ---------------------------------------------------------------- the days
  function W.tick()                               -- once a second, from main.lua
    if not B.on() then if shown.steps then apps() rebuild() end return end
    if not shown.steps then apps() end
    if not S.me() then return end
    local day, hour = S.day(), S.hour()
    if my.ordered and (day > my.ordered and hour >= 8 or day < my.ordered) and open("id") then reached("id") return end
    if hour < 9 or hour >= 21 or not S.free() or S.engaged() then return end
    if my.told ~= day then
      my.told = day
      save()
      local part, over = B.next(day)
      local list = W.nexts(2)
      if part then vh.note{kind = "info", title = tr("New today") .. ": " .. tr(part.name), text = part.about, seconds = 14}
      elseif over then vh.note{kind = "info", title = "Start from the beginning", text = "You have settled in. Everything is open to you now", seconds = 14}
      elseif #list > 0 then vh.note{kind = "info", title = "Next steps", text = table.concat(list, ", ") .. ". " .. tr("More in the app Next steps on your phone"), seconds = 10} end
      apps() rebuild()
    end
  end
  function W.build(page, again)
    rebuild = again
    page:section("Start from the beginning")
    page:status("Next steps", function() local list = W.nexts(2) return #list > 0 and table.concat(list, ", ") or "one new thing a day" end)
    for _, s in ipairs(B.steps()) do
      page:status(s.name, function() local now = step(s.id) return not now and "done" or now.state == "waits" and now.why or now.state == "open" and "now" or now.state end)
      page:help(s.how)
    end
    if open("id") then page:action("Order the identity card by phone", order) page:help("It is there the next morning. At the counter of a town hall you have it at once.") end
    if open("account") then page:action("Open an account", function() reached("account") end) end
    local list = {}
    for _, s in ipairs(B.steps()) do if s.state == "open" then list[#list + 1] = s end end
    if list[1] then
      page:action(tr("Leave out") .. ": " .. tr(list[1].name), function() reached(list[1].id, true) end)
      page:help("You count as having it, and what belongs to it opens.")
    end
    page:action("End the start, open everything", function() vh.after(0, function() B.finish() apps() rebuild() end) end)
    page:help("From then on Better Life is as it always was. What you have reached stays.")
  end
  function W.stop() vh.emit("office_case_drop", {from = ID, id = "idcard"}) end
  vh.after(1500, function() apps() case() end)
  return W
end
