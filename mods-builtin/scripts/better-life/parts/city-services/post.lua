-- City services, the post: letters of all parts go through one place. Loaded by town.lua.
--   ordinary     goes on to the phone as "mail" (without Phone apps: a note, and the page of the mod asks). An answer comes back as "letter_answer"
--   registered   you find a slip in your mail. The letter itself is fetched at the post office, or read out on the phone for a fee. After
--                five days it is put through the door and counts as delivered
--   a day        a letter that wants an answer by a day stands in the planner, and the day before you are reminded
-- In: "letter" {from, id, sender, subject, text, due, answers = {{id, text}}, registered, app, path}, "letter_drop" {from, id}, and any "mail"
-- with a day in due. Out: "letter_kept" {from, id}, "letter_read" {from, id}, "letter_answer" {from, id, answer}, "letter_late" {from, id}.
-- Kept for each character. H: what main.lua shares; T: town.lua.

return function(vh, H, T)
  local S, ID, P = H.S, H.ID, {}
  local HOLD, READ_OUT, MOST = 5, 9, 20           -- days at the post office; dollars to have it read out; letters kept
  P.READ_OUT = READ_OUT
  local function log(...) H.log("post: " .. string.format(...)) end
  local function days(d) return d < 1 and "today" or d == 1 and "tomorrow" or "in " .. d .. " days" end
  local function list()                           -- of the one who is played
    local my = T.my()
    if not my then return {} end
    my.post = type(my.post) == "table" and my.post or {}
    for i = #my.post, 1, -1 do local l = my.post[i]; if type(l) ~= "table" or type(l.key) ~= "string" or type(l.subject) ~= "string" or not tonumber(l.no) then table.remove(my.post, i) end end
    return my.post, my
  end
  P.list = list
  local save = T.save
  local function find(what, v) for i, l in ipairs(list()) do if l[what] == v then return l, i end end end
  local function text(v, most) return (type(v) == "string" or type(v) == "number") and tostring(v) ~= "" and tostring(v):sub(1, most) or nil end
  local function dateOf(l)
    if l.state == "waits" then S.date("post:" .. l.no, "Fetch a registered letter", l.back, 17, H.office(P.WORDS))
    elseif l.state == "open" and l.due then S.date("post:" .. l.no, l.subject, l.due, 17) end
  end
  local function over(l)                          -- nothing is open about it any more
    if l.state == "over" then return end
    l.state, l.text, l.answers = "over", nil, nil
    S.undate("post:" .. l.no)
    save()
  end
  -- At a word, never in the middle of one ("What is decided hol" on 2026-12-26), and never in the middle of a letter of several bytes.
  local function short(text, most)
    if #text <= most then return text end
    return (text:sub(1, most - 3):gsub("%s+%S*$", "")) .. "..."
  end
  local function deliver(l, how)
    l.state = l.answers and "open" or "over"
    local by = l.due and l.answers and " Answer by the end of the day " .. (l.due <= S.day() and "today" or l.due == S.day() + 1 and "tomorrow" or "in " .. l.due - S.day() .. " days") .. "." or ""
    if H.runs("phone") then vh.emit("mail", {from = ID, id = "post:" .. l.no, sender = l.sender, subject = l.subject, text = (short(l.text, 440) .. by), app = l.app, path = l.path, replies = l.answers})
    else vh.note{kind = "info", title = l.sender, text = l.subject .. ": " .. short(l.text, 140) .. by, seconds = 12} end
    log("letter %d of %s, %s", l.no, l.from, how)
    vh.emit("letter_read", {from = l.from, id = l.id})
    if l.state == "open" then dateOf(l) else S.undate("post:" .. l.no); l.text = nil end
    save()
  end
  vh.on("letter", function(_, v)
    if type(v) ~= "table" or H.cfg.post == false then return end
    local from, id, subject, body = text(v.from, 40), text(v.id, 60), text(v.subject, 70), text(v.text, 500)
    local all, my = list()
    if not (from and id and subject and body and my) then return end
    vh.emit("letter_kept", {from = from, id = v.id})
    local old, at = find("key", from .. "|" .. id)
    if old then over(old); table.remove(all, at) end
    local answers
    for _, a in ipairs(type(v.answers) == "table" and v.answers or {}) do
      if type(a) == "table" and text(a.id, 40) and text(a.text, 60) and #(answers or {}) < 3 then answers = answers or {}; answers[#answers + 1] = {id = text(a.id, 40), text = text(a.text, 60)} end
    end
    my.letters = math.floor(tonumber(my.letters) or 0) + 1
    local due = math.tointeger(tonumber(v.due))
    local l = {no = my.letters, key = from .. "|" .. id, from = from, id = v.id, sender = text(v.sender, 40) or from, subject = subject, text = body, answers = answers, due = due and math.max(S.day(), due) or nil, app = text(v.app, 40), path = text(v.path, 60), day = S.day()}
    table.insert(all, 1, l)
    for i = #all, 1, -1 do if #all > MOST and all[i].state == "over" then table.remove(all, i) end end      -- open ones are never lost
    if v.registered ~= true then return deliver(l, "ordinary") end
    l.state, l.back = "waits", S.day() + HOLD
    save()
    dateOf(l)
    local slip = "Registered, from " .. l.sender .. ". Fetch it at the post office within " .. HOLD .. " days. Or have it read out to you on the phone for $" .. READ_OUT .. ": City app, Offices, Post office."
    if H.runs("phone") then vh.emit("mail", {from = ID, id = "post:" .. l.no, sender = "Post office", subject = "A registered letter for you", text = slip, app = ID .. ".city", path = "office:post", replies = {{id = "_read", text = "Read it out to me, $" .. READ_OUT}}})
    else vh.note{kind = "info", title = "Post office", text = "A registered letter from " .. l.sender .. " lies there for you", seconds = 12} end
    log("registered letter %d of %s waits until day %d", l.no, from, l.back)
    T.tell()
  end)
  function P.fetch(no, phone)                     -- -> what is said, whether it worked
    local l = find("no", tonumber(no))
    if not l or l.state ~= "waits" then return "There is nothing here for you any more.", false end
    local why = phone and T.pay(READ_OUT, "a letter read out") or nil
    if why then return "That was not paid: " .. why, false end
    vh.emit("office_case_drop", {from = ID, id = "post:" .. l.no})
    l.registered = true
    deliver(l, phone and "read out" or "fetched")
    return "From " .. l.sender .. ": " .. l.subject .. ". " .. (H.runs("phone") and "The letter is in your mail." or "Here it is."), true
  end
  function P.answer(l, what)
    local from, id = l.from, l.id
    local said
    for _, a in ipairs(l.answers or {}) do if a.id == what then said = a.text end end
    if l.state ~= "open" or not said then return false end
    over(l)
    log("letter %d answered: %s", l.no, what)
    vh.emit("letter_answer", {from = from, id = id, answer = what})
    return true
  end
  vh.on("mail_reply", function(_, v)
    local no = type(v) == "table" and v.from == ID and tostring(v.id):match("^post:(%d+)$")
    local l = no and find("no", tonumber(no))
    if not l then return end
    if v.reply == "_read" then local said, ok = P.fetch(no, true) if not ok then H.say(said .. " You can try again in the City app, Post office") end
    else P.answer(l, v.reply) end
  end)
  vh.on("letter_drop", function(_, v)
    local l = type(v) == "table" and find("key", tostring(v.from) .. "|" .. tostring(v.id))
    if l then over(l); vh.emit("office_case_drop", {from = ID, id = "post:" .. l.no}) end
  end)
  vh.on("mail", function(_, v)                    -- another part's mail that has to be answered or paid by a day
    if type(v) == "table" and v.from ~= ID and text(v.from, 40) and text(v.subject, 70) and math.tointeger(tonumber(v.due)) then S.date("mail:" .. v.from .. ":" .. tostring(v.id or v.subject):sub(1, 30), v.subject:sub(1, 70), math.tointeger(tonumber(v.due)), 17) end
  end)

  -- ---------------------------------------------------------------- at the counter, on the phone, and every day
  function P.waiting() local out = {} for _, l in ipairs(list()) do if l.state == "waits" then out[#out + 1] = l end end return out end
  function P.open() local out = {} for _, l in ipairs(list()) do if l.state == "open" then out[#out + 1] = l end end return out end
  function P.tell(case)
    for _, l in ipairs(P.waiting()) do case("post:" .. l.no, "Registered letter from " .. l.sender, "It lies here for you. Your name, please, and a signature.", {{act = "fetch", text = "Here is my card"}}, "post", l.back) end
  end
  function P.act(id, _, _, phone) return P.fetch(id:match("^post:(%d+)$"), phone) end
  function P.ask()                                -- without the phone: the first open letter as a panel
    local l = P.open()[1]
    if not l then
      local w = P.waiting()[1]
      return H.say(w and "a registered letter from " .. w.sender .. " lies at the post office" or "there is no letter that wants an answer")
    end
    local options = {}
    for i, a in ipairs(l.answers) do options[i] = {id = a.id, text = a.text} end
    vh.decide{title = l.sender .. ": " .. l.subject, text = short(l.text, 250), options = options, confirm = "Send the answer", cancel = "Later", on_answer = function(what) if what then P.answer(l, what) end end}
  end
  function P.rows(add)
    local waits, open = P.waiting(), P.open()
    if #waits > 0 then add({kind = "section", text = "Registered letters"}) end
    for _, l in ipairs(waits) do
      add({text = l.sender, sub = "It goes back " .. days(l.back - S.day()), right = "$" .. READ_OUT, tone = "warn", confirm = "Have it read out for $" .. READ_OUT .. "? At the counter it costs nothing.", on = function() H.say((P.fetch(l.no, true))) end})
    end
    if #open > 0 then add({kind = "section", text = "These want an answer"}) end
    for _, l in ipairs(open) do
      add({text = l.subject, sub = l.sender, right = l.due and days(l.due - S.day()) or nil, tone = l.due and l.due <= S.day() + 1 and "bad" or "warn"})
      for _, a in ipairs(l.answers) do add({kind = "button", text = a.text, on = function() P.answer(l, a.id) end}) end
    end
    if #waits + #open == 0 then add({kind = "text", text = "No letter waits for you."}) end
  end
  local told
  function P.day()                                -- once a day, and after a load
    local today = S.day()
    for _, l in ipairs(list()) do
      if l.day > today then                       -- an older save
        local back = l.day - today
        l.day, l.due, l.back = today, l.due and math.max(today, l.due - back), l.back and math.max(today, l.back - back)
        dateOf(l)
      end
      if l.state == "waits" and today >= l.back then l.registered = true; vh.emit("office_case_drop", {from = ID, id = "post:" .. l.no}); deliver(l, "put through the door")
      elseif l.state == "open" and l.due then
        if today > l.due then
          local from, id = l.from, l.id
          log("letter %d: the day is over", l.no)
          over(l)
          vh.emit("letter_late", {from = from, id = id})
        elseif today == l.due and not l.minded then
          l.minded = true
          save()
          vh.note{kind = "info", title = "Post office", text = l.sender .. " waits for your answer until tonight: " .. l.subject}
        end
      end
    end
    told = T.key()
  end
  local day
  function P.tick()                               -- every few seconds
    local today = T.my() and S.day()
    if not today or H.mission() then return end
    if day ~= today or told ~= T.key() then day = today; P.day() end
  end
  vh.on("date_ask", function() for _, l in ipairs(list()) do dateOf(l) end end)
  function P.forget() day = nil end
  return P
end
