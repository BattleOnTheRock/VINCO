-- Work, sixth file: the job centre. Six community centres of the map have a counter, and the same pages stand on the Job board of the phone:
-- your steady job, the firms that suit you, the courses, and money for a time without work.
--   unemployment pay   after four working days within twenty, for six days. You have to do something for it each day: an application, a course, or
--                      a visit to the counter. Handed in your notice yourself: it begins three days later. She asks whether you worked; a lie
--                      may come out two days later, and then it is all paid back
--   a fresh start      the week after prison: the firms that ask no questions come first, one course is free, and Prison's own help stays as it is
-- Without the look of a counter (vh.screen) the page on the phone does everything.
return function(vh, S, E, R, J, C)               -- J: steady.lua, C: courses.lua
  local M = {}
  local say, log, money = E.say, E.log, E.money
  local AFTER, WITHIN, TIMES, WAIT, SHARE = 4, 20, 6, 3, 260
  local function whole(v) return math.floor(tonumber(v) or 0) end

  -- ---------------------------------------------------------------- where
  local PLACES = {}
  for line in (vh.read_file("centres.txt") or ""):gmatch("[^\r\n]+") do
    local x, y, z, name = line:match("^centre|([^|]+)|([^|]+)|([^|]+)|(.+)$")
    if tonumber(x) and tonumber(y) then PLACES[#PLACES + 1] = {x = tonumber(x), y = tonumber(y), z = tonumber(z) or 0.0, name = name} end
  end
  M.PLACES = PLACES
  local function kerb(p)                          -- beside the road in front of it
    local road, h = vh.road_near({x = p.x, y = p.y, z = p.z}, 120)
    if not road or S.far(road, p) > 120 then return {x = p.x, y = p.y, z = p.z, r = 0.0, open = true, name = p.name} end      -- too far away to know its road: R.go does it later
    local r = math.rad(h or 0)
    local at = S.beside(road, nil, h, 5)
    return {x = at.x, y = at.y, z = at.z, r = r, name = p.name}
  end
  local function nearest()
    local here, best, far = S.pos(S.me()), nil, 1e9
    for _, p in ipairs(PLACES) do local d = S.far(p, here) if d < far then best, far = p, d end end
    return best, far
  end
  M.nearest = nearest
  function M.near(most)                           -- for a course: the nearest centre, or a yard in this part of town
    local p, far = nearest()
    if p and far <= most then return kerb(p) end
    local at, r = R.spot(150, 350, 5)
    return {x = at.x, y = at.y, z = at.z, r = r, open = at.open, name = "the training yard"}
  end
  function M.show()
    if not S.me() or #PLACES == 0 then return end
    local p = nearest()
    local at = kerb(p)
    vh.emit("guide_to", {name = "Job centre, " .. p.name, x = at.x, y = at.y, z = at.z, from = "Work"})
    say("the nearest job centre: " .. p.name .. ", " .. R.dist(S.far(at, S.pos(S.me()))) .. " from here")
  end

  -- ---------------------------------------------------------------- unemployment pay
  function M.read(my, s)
    my.worked = {}
    for _, d in ipairs(type(s.worked) == "table" and s.worked or {}) do if tonumber(d) and #my.worked < 20 then my.worked[#my.worked + 1] = whole(d) end end
    local d = s.dole
    if type(d) == "table" and tonumber(d.from) then my.dole = {from = whole(d.from), left = math.max(0, math.min(TIMES, whole(d.left))), last = tonumber(d.last), did = tonumber(d.did), side = d.side == true or nil, lie = tonumber(d.lie), sum = math.max(0, whole(d.sum)), base = math.max(0, whole(d.base))} end
    my.barred, my.notice = tonumber(s.barred), tonumber(s.notice)
  end
  function M.over(good, pay)                      -- work was done and paid
    local my = E.my()
    if not good or pay < 1 then return end
    local today = S.day()
    if my.worked[1] ~= today then table.insert(my.worked, 1, today) while #my.worked > 20 do table.remove(my.worked) end end
    if my.dole then my.dole.side = true end
  end
  local function days() local c = 0 for _, d in ipairs(E.my().worked) do if S.day() - d < WITHIN and S.day() >= d then c = c + 1 end end return c end
  M.days = days
  function M.did(what)                            -- you did something for it today
    local d = E.my() and E.my().dole
    if d and d.did ~= S.day() then d.did = S.day() log("unemployment pay: %s today", what) E.save() end
  end
  function M.noDole()                             -- why you cannot have it
    local my = E.my()
    if my.steady then return "You have a job" end
    if my.dole then return "You get it already" end
    if my.barred and S.day() < my.barred then return string.format("Not for %d more days, after the last time", my.barred - S.day()) end
    if days() < AFTER then return string.format("After %d working days, you have %d", AFTER, days()) end
  end
  function M.begin()
    local no = M.noDole()
    if no then return say("unemployment pay: " .. no) end
    local my = E.my()
    local own = my.notice and S.day() - my.notice <= WAIT
    my.dole = {from = S.day() + (own and WAIT or 0), left = TIMES, sum = 0, base = SHARE, did = S.day()}
    my.worked = {}
    E.save()
    log("unemployment pay from day %d", my.dole.from)
    say(string.format("unemployment pay: %s a day for %d days%s. Do something for it each day: apply, learn, or come by", money(S.wage(SHARE)), TIMES, own and ", from the fourth day on, because you left by yourself" or ""))
  end
  function M.noPay()
    local d = E.my().dole
    if not d then return "You do not get any" end
    if S.day() < d.from then return string.format("It begins in %d days", d.from - S.day()) end
    if d.last == S.day() then return "You had today's" end
    if d.did ~= S.day() then return "First apply somewhere, learn something, or come to the counter" end
  end
  local function close(why) local my = E.my() my.dole = nil E.save() say("unemployment pay ends: " .. why) end
  function M.pay()
    local no = M.noPay()
    if no then return say("unemployment pay: " .. no) end
    local d = E.my().dole
    local function give()
      local my = E.my()
      if my.dole ~= d or d.last == S.day() then return end
      local sum = S.wage(d.base)
      local ok, why = vh.cash_add(sum)
      if not ok then return say("not paid: " .. tostring(why)) end
      vh.emit("income", {from = E.ID, what = "Unemployment pay", sum = sum, kind = "gift"})
      d.last, d.left, d.sum, d.side = S.day(), d.left - 1, d.sum + sum, nil
      E.save()
      vh.note{kind = "receipt", title = "Job centre", text = string.format("Unemployment pay, %d more days", d.left), amount = "+ " .. money(sum)}
      if d.left < 1 then close("the six days are over") end
    end
    if not d.side then return give() end
    vh.call{name = E.desk.ADVISER, text = "I have to ask: did you earn anything since the last time?", yes = "Yes, I did", no = "No", seconds = 25, on_answer = function(a)
      if not E.my() or E.my().dole ~= d or not a then return end
      if a == "yes" then
        d.side, d.last, d.left = nil, S.day(), d.left - 1
        E.save()
        say("nothing for today, then. Thank you for saying so")
        if d.left < 1 then close("the six days are over") end
        return
      end
      if not d.lie and math.random(100) <= 40 then d.lie = S.day() + 2 log("unemployment pay: a lie, it comes out on day %d", d.lie) end
      give()
    end}
  end
  local bill = load(vh.read_file("billed.lua"), "=billed")()(vh)
  local function fraud(my, d)
    my.dole, my.barred = nil, S.day() + 20
    E.save()
    E.desk.change(-6, "Worked while you got unemployment pay")
    log("unemployment pay: found out, $%d back", d.sum)
    bill({from = E.ID, what = "Unemployment pay, paid back", amount = math.max(50, d.sum), kind = "fine"})
    vh.emit("offence", {id = "work:dole:" .. S.day(), from = E.ID, what = "benefit fraud", grade = 1, evidence = 90, seen = "witness", day = S.day(), area = S.area()})
    vh.note{kind = "alarm", title = "Job centre", text = "You worked and said you did not. The money has to be paid back, and it goes to the police.", seconds = 12}
  end

  -- ---------------------------------------------------------------- the week after prison
  local since, heard = nil, 0                     -- since when you are locked up; when Prison last said so (every three seconds)
  vh.on("custody", function(_, v)
    if type(v) ~= "table" then return end
    if v.on == true then
      if since and vh.ticks() - heard > 30000 then since = nil end      -- that sentence ended without a word (a load): this is a new one
      since, heard = since or vh.ticks(), vh.ticks()
    elseif v.on == false and since then
      local long = vh.ticks() - since >= 300000
      since = nil
      local my = E.my()
      if long and my then
        my.fresh, my.gift = S.day(), nil
        E.save()
        log("a fresh start, seven days")
        vh.emit("mail", {from = E.ID, sender = E.desk.ADVISER .. ", Job centre", subject = "when you are out", text = "Come by, or look at the Job board. For seven days I put those first who do not ask about the past, and one course costs you nothing. Your officer has more."})
      end
    end
  end)

  -- ---------------------------------------------------------------- every few seconds
  local key, prompt, at                           -- the screen, the key in front of the counter
  local function open()
    if not key then return end
    M.did("a visit")
    local ok, why = vh.screen_open(key)
    if ok == false then say("the counter: " .. tostring(why or "not now") .. ". The Job board on your phone has the same pages") end
  end
  function M.tick()
    local my = E.my()
    if not my then return end
    local d = my.dole
    if d then
      if my.steady then log("unemployment pay ends: a job") my.dole = nil E.save()
      elseif d.lie and S.day() >= d.lie then fraud(my, d)
      elseif S.day() - (d.last or d.from) > 6 then close("you did not come for a week") end
    end
    local p, far = nearest()
    local story = vh.has("mission") and vh.mission() ~= false
    if p and far < 200 and not story and not R.now() and E.cfg().centre ~= false then
      if not at or at.name ~= p.name then at = kerb(p) end
      local d2 = S.far(at, S.pos(S.me()))
      if d2 < 30 and not prompt then prompt = vh.prompt{text = "Job centre", at = {x = at.x, y = at.y, z = at.z}, radius = 4, on_use = function()
        if S.hour() < 8 or S.hour() >= 18 then return say("the counter is open from eight to six") end
        if S.car(S.me()) then return say("get out of the car first") end
        open()
      end}
      elseif d2 >= 40 and prompt then vh.note_close(prompt) prompt = nil end
    elseif prompt then vh.note_close(prompt) prompt = nil end
  end

  -- ---------------------------------------------------------------- the pages, for the phone and for the counter
  function M.pages()                              -- -> rows for the first page, {path = page}
    local my = E.my()
    local first, pages = {}, {}
    local j = my.steady
    first[1] = {text = "Your steady job", sub = j and J.BY[j.id].title .. ", " .. J.BY[j.id].firm or "You have none", right = j and J.next() or nil, open = "steady"}
    first[2] = {text = "Firms that suit you", sub = J.fresh() and "Those who ask no questions come first" or "An application, three questions", open = "suits"}
    first[3] = {text = "Courses", sub = "Ten minutes each", right = #my.courses > 0 and #my.courses .. " done" or nil, open = "courses"}
    first[4] = {text = "Unemployment pay", sub = my.dole and string.format("%d more days", my.dole.left) or M.noDole() or "You can have it", open = "dole"}
    -- your job
    if j then
      local f = J.BY[j.id]
      pages.steady = {{kind = "head", text = f.title, sub = f.firm, right = J.next()}, {text = "Your boss", sub = J.TEMPER[f.temper].word, right = f.boss},
        {text = "Shifts done", right = tostring(j.done), sub = j.trial and "Trial: " .. j.trial .. " shifts" or nil}, {text = "Missed, and warnings", right = j.missed .. ", " .. j.warned, tone = j.warned > 0 and "bad" or j.missed > 0 and "warn" or "good"}, {text = "Agreed on top", right = j.raise .. " %"},
        {kind = "button", text = "Call in sick", act = "sick", why = J.why("sick"), right = J.sickLeft() .. " left"}, {kind = "button", text = "Take a day off", act = "off", why = J.why("off"), right = J.offLeft() .. " left"},
        {kind = "button", text = "Talk about your pay", act = "raise", why = J.why("raise")}, {kind = "button", text = "Hand in your notice", act = "quit", danger = true, confirm = "Leave " .. f.firm .. "?"}}
    else pages.steady = {{kind = "head", text = "No steady job"}, {kind = "text", text = "With one you get sick pay, days off and a boss who may pay more. You can also lose it."}, {text = "Firms that suit you", open = "suits"}} end
    for _, r in ipairs(my.refs) do pages.steady[#pages.steady + 1] = {text = r.firm, sub = r.text:sub(1, 88), right = r.done .. (r.done == 1 and " shift" or " shifts"), tone = r.good and "good" or nil} end
    -- firms
    local list = J.suits()
    pages.suits = {{kind = "head", text = "Firms that suit you", sub = J.fresh() and "The week after prison: yard, bins, cabs and parcels do not ask" or nil}}
    for i, x in ipairs(list) do
      if i == 4 then pages.suits[#pages.suits + 1] = {kind = "section", text = "And these"} end
      local f = x.f
      local pay = J.payOf(f)
      pages.suits[#pages.suits + 1] = {text = f.title, sub = x.why or f.firm, right = pay > 0 and money(pay) or nil, tone = x.why and "quiet" or nil, open = "f" .. f.id}
      pages["f" .. f.id] = {{kind = "head", text = f.title, sub = f.firm, right = pay > 0 and money(pay) .. " a shift" or nil}, {text = "Boss", sub = J.TEMPER[f.temper].word, right = f.boss}, {text = "The past", right = f.ask and "they ask" or "seldom asked"},
        {kind = "text", text = (f.per or 1) > 1 and string.format("%d jobs there count as one shift. Three shifts in a week.", f.per) or "One whole shift at a time. Three shifts in a week."}, {kind = "button", text = "Apply here", act = "apply:" .. f.id, why = x.why}}
    end
    if #list == 0 then pages.suits[2] = {kind = "text", text = "Asking around. Look again in a moment."} end
    -- courses
    pages.courses = {{kind = "head", text = "Courses", sub = E.free() and not my.gift and "The first one is free for you" or nil}}
    for _, c in ipairs(C.LIST) do
      local why = C.why(c)
      local cost = C.price(c)
      pages.courses[#pages.courses + 1] = {text = c.name, sub = why or c.teacher, right = C.has(c.id) and "done" or cost > 0 and money(cost) or "free", tone = C.has(c.id) and "good" or why and "quiet" or nil, open = "c" .. c.id}
      pages["c" .. c.id] = {{kind = "head", text = c.name, sub = c.teacher}, {kind = "text", text = c.about}, {text = "Takes about", right = "10 min"}, {kind = "button", text = "Begin the course", act = "course:" .. c.id, right = cost > 0 and money(cost) or "free", why = why}}
    end
    -- unemployment pay
    local d = my.dole
    pages.dole = {{kind = "head", text = "Unemployment pay", right = money(S.wage(SHARE)) .. " a day"}, {kind = "text", text = "After four working days within twenty, for six days. Each day you do something for it: an application, a course, or a visit here. Who worked has to say so."},
      d and {kind = "button", text = "Today's money", act = "dole:pay", why = M.noPay(), right = d.left .. " left"} or {kind = "button", text = "Ask for it", act = "dole:on", why = M.noDole()}}
    return first, pages
  end
  function M.act(act)                             -- a button of these pages; -> was it one of ours
    local what, id = act:match("^(%l+):?(.*)$")
    if what == "sick" then J.sick() elseif what == "off" then J.off() elseif what == "raise" then J.raise() elseif what == "quit" then J.quit()
    elseif what == "apply" then J.apply(id) elseif what == "course" then C.start(id)
    elseif what == "dole" then if id == "on" then M.begin() else M.pay() end
    elseif what == "centre" then M.show()
    else return false end
    return true
  end
  local TAB = {suits = "Free places", steady = "My job", courses = "Courses", dole = "Benefits"}
  local NAMED = {["Firms that suit you"] = true, ["Courses"] = true}
  local function mine(page)                       -- beside the free places: what a firm sees of you
    local my = E.my()
    local j = my.steady
    page[1] = {kind = "section", text = "What they see of you"}
    page[2] = {text = "Your steady job", sub = j and J.BY[j.id].firm or nil, right = j and J.BY[j.id].title or "none yet"}
    page[3] = {text = "Courses", right = #my.courses > 0 and #my.courses .. " done" or "none yet"}
    for i, r in ipairs(my.refs) do if i <= 3 then page[#page + 1] = {text = r.firm, sub = r.text:sub(1, 88), right = r.done .. (r.done == 1 and " shift" or " shifts"), tone = r.good and "good" or nil} end end
    page[#page + 1] = {kind = "section", text = ""}
    return page
  end
  local STORY = {apply = true, course = true, raise = true}      -- somebody talks to you then: the counter closes first
  key = vh.has("screen") and vh.screen{id = "centre", name = "Job centre", look = "counter", icon = "note", view = function(path)
    if not E.my() then return {title = "Job centre", {kind = "text", text = "One moment."}} end
    local first, pages = M.pages()
    -- What the phone has on its first page are the tabs here, and the counter opens with the places that are free.
    if not (path and pages[path]) then path = "suits" end
    local list, tab = pages[path], pages[path] and (path:match("^f") and "suits" or path:match("^c%a") and path ~= "courses" and "courses") or path
    local page = {title = "Job centre", sub = "Open until 18:00", right = money(vh.cash() or 0), person = {name = E.desk.ADVISER, says = E.desk.remark()}, groups = {}}
    for i, n in ipairs({2, 1, 3, 4}) do page.groups[i] = {id = first[n].open, text = TAB[first[n].open], open = first[n].open, on = first[n].open == tab} end
    if path == "suits" then page = mine(page) end
    for i, it in ipairs(list) do
      local row = {}
      for k, v in pairs(it) do row[k] = v end
      if it.act then
        row.act = nil
        row.on = function()
          if STORY[it.act:match("^%l+")] then vh.screen_close(key) vh.after(300, function() M.act(it.act) end) else M.act(it.act) end
        end
      end
      if not (i == 1 and row.kind == "head" and NAMED[row.text] and not row.sub) then page[#page + 1] = row end      -- the tab says it already
    end
    return page
  end} or nil
  M.open = open
  vh.on_stop(function() if prompt then vh.note_close(prompt) end end)
  return M
end
