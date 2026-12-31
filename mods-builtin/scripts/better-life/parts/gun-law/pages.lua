-- Gun permits on the phone: a page in the Browser (the permits, the course, the list, a ban), the list and the cards in Documents, and the
-- office in the Contacts. All of it comes with the part Phone apps; without it the clerks and the mod's page do the same.

return function(vh, S, H)
  local L, cfg = H.L, H.cfg
  local W = H.people
  local PG = {}
  local COURSE = W.COURSE
  local KEY = H.ID .. "|permits"
  local WORD = {none = "none", applied = "being checked", valid = "valid", soon = "runs out soon", rests = "withdrawn", expired = "run out"}      -- the same words as on the cards of the wallet
  local TONE = {none = "quiet", applied = "warn", valid = "good", soon = "warn", rests = "bad", expired = "bad"}
  local GUN = {free = "free", waiting = "waiting", locked = "locked"}
  local GUNTONE = {free = "good", waiting = "warn", locked = "bad"}
  local days = H.days
  local form = {}                                  -- the application you are filling in: {k, reason}
  function PG.go(path)
    if not (vh.has("phone_open") and vh.phone_open("phone.web", "site:" .. KEY .. (path and path ~= "home" and "#" .. path or ""))) then H.say("this page is in the Browser of the phone, with the part Phone apps") end
  end
  local function add(p, ...) for _, it in ipairs({...}) do p[#p + 1] = it end return p end
  local function text(t, tone) return {kind = "text", text = t, tone = tone} end
  local function button(t, act, o) o = o or {}; return {kind = "button", text = t, act = act, right = o.right, why = o.why, confirm = o.confirm} end
  local function money(sum) return sum > 0 and "$" .. S.cost(sum) or "free" end
  local function minutes(left) local m = H.real(left) return m == 1 and "about one real minute" or "about " .. m .. " real minutes" end

  local function card(k)
    local my, i = H.my(), L.INFO[k]
    local s, why = L.state(my, k)
    local p = my.permit[k]
    local fields = {{"Class", i.letter}, {"Allows", i.allows:sub(1, 40)}, {"Runs out", not p and "-" or not p.till and "with your contract" or p.till <= my.clock and "it has run out" or "in " .. days(L.left(my, p.till))}, {"Issued by", H.OFFICE}}
    if why then fields[#fields + 1] = {"Reason", why:sub(1, 40)} end
    local w = s == "valid" and p and p.till and L.left(my, p.till) <= 3 and "soon" or s
    return {kind = "card", paper = true, text = i.name, right = WORD[w], tone = TONE[w], fields = fields}, s
  end
  local function forged() return {kind = "card", paper = true, text = L.INFO.own.name, right = "valid", tone = "good", fields = {{"Class", "H"}, {"Issued by", H.OFFICE}}} end

  local function home()
    local my, p = H.my(), {}
    if not my.begun then
      return add(p, text("From now on guns need a permit. Shall what you have be registered, or do you want to begin at nothing? No gun is ever taken away."),
        button("Register what is there", "begin:list"), button("Begin at nothing", "begin:zero"))
    end
    local d = L.banDays(my)
    if d then add(p, {text = d == "good" and "Gun ban for good" or "Gun ban: another " .. days(d), sub = my.ban.why, tone = "bad", open = "ban"}) end
    if my.rest then
      add(p, {kind = "text", text = "Your permits rest: " .. my.rest.why .. ". " .. (my.rest.kind == "contacts" and "Go to the gun desk of a police station, or have the talk here." or "The verdict ends it, after fourteen days it ends by itself."), tone = "bad"})
      if my.rest.kind == "contacts" then add(p, button("Have the talk on the phone", "appointment", {right = money(40), confirm = "An officer calls you, and you go through the three matters. It costs " .. money(40) .. ", at a station it is free."})) end
    end
    for _, k in ipairs(L.ORDER) do
      local s = L.state(my, k)
      add(p, {text = L.INFO[k].name, sub = s ~= "valid" and L.next(my, k, H.facts()):sub(1, 90) or nil, right = WORD[s], tone = TONE[s], open = k})
    end
    if my.fake then add(p, {text = "The other one", sub = "Bought, not issued. One officer in four looks closely", right = "forged", tone = "warn"}) end
    local c = 0
    for _ in pairs(my.guns) do c = c + 1 end
    if W.lesson() then add(p, {text = "Go on with the course", tone = "warn", open = "course"}) end
    return add(p, {text = "Your guns", right = tostring(c), open = "list"}, {text = "Courses", sub = "Marlene Okafor tells, and you decide", open = "course"}, {text = "The rules", open = "rules"},
      button("Lead me to a gun shop", "guide:gun"), button("Lead me to a shooting range", "guide:range"))
  end
  local function permit(k)
    local my, at = H.my(), H.facts()
    local c, s = card(k)
    local p, i = {c}, L.INFO[k]
    local q = L.question(my, k)
    if q then return add(p, text(q[1], "warn"), button(q[2][1], "answer:" .. k .. ":1"), button(q[3][1], "answer:" .. k .. ":2")) end
    if s == "applied" then return add(p, text("They are looking at it. The letter comes in " .. days((my.app[k].due - my.clock) / L.DAY) .. " of the game." .. (my.app[k].waits and " It waits, because something about you is still open." or ""))) end
    if my.permit[k] and my.permit[k].till then
      local why = L.renewWhy(my, k)
      add(p, button("Renew it", "renew:" .. k, {right = money(L.RENEW), why = why, confirm = "Renew it for " .. money(L.RENEW) .. "? There is no test."}))
    end
    if s ~= "none" then return p end
    add(p, text(({own = "Pistols and revolvers. It takes the handgun course and a day for the check. With it you own them: at home, in the car, at a range.",
      carry = "To have a handgun on you in the street. It takes a handgun permit and ten hits at a shooting range. New handguns are released at once then.",
      hunting = "Shotguns and hunting guns. It takes the hunting course and a day for the check.",
      guard = "A handgun in the open while you work as a guard. It takes a handgun permit and a contract as a guard, and it ends with the contract.",
      collector = "Submachine guns, rifles, machine guns. It takes a handgun permit for ten days, three visits to a range on different days, and no conviction at all."})[k]))
    local why, help = L.why(my, k, at)
    if why then return add(p, text(why .. ". " .. (help and help .. "." or ""), "warn"), i.course and not my.course[i.course] and {text = "To the course", open = "course"} or nil) end
    if form.k ~= k then form = {k = k} end
    if not form.reason then
      add(p, {kind = "section", text = "What is it for?"})
      for _, r in ipairs(L.REASONS) do add(p, {text = r[2], act = "reason:" .. r[1]}) end
      return p
    end
    return add(p, {kind = "section", text = "Do you have any convictions?"}, text("They look it up. Whoever lies gets through one time in three. Else it is an offence of its own, and three days without an application."),
      button("No, none", "send:none", {right = money(i.fee), confirm = "Send the application" .. (i.fee > 0 and " for " .. money(i.fee) or "") .. "?"}), button("Yes, there is something", "send:some", {right = L.convicted(at) and "free" or money(i.fee)}))
  end
  local function course()
    local my, p, z = H.my(), {}, W.lesson()
    if z then
      local e = z.list[z.at]
      add(p, {kind = "bar", text = COURSE.title[z.kind], right = z.at .. " of " .. #z.list, value = (z.at - 1) / #z.list}, text(z.word or z.before > 0 and COURSE.again or COURSE.open[z.kind], "quiet"), text(e.q[1]))
      for i, a in ipairs(e.order) do add(p, {text = e.q[2][a], act = "reply:" .. i}) end
      return add(p, {text = "Break it off", tone = "quiet", act = "quit", confirm = "Break it off? You can begin again for nothing."})
    end
    local r = W.last
    if r then add(p, {kind = "head", text = COURSE.title[r.kind], right = r.right .. " of " .. r.total, tone = r.ok and "good" or "bad"}, text(r.word), text(r.text)) end
    add(p, text("Marlene Okafor tells what happened to her people, and you say what you would have done. Four of five have to be right."))
    for _, k in ipairs({"hand", "hunt", "calm"}) do
      if k ~= "calm" or L.banned(my) then
        local cost = W.coursePrice(k)
        add(p, my.course[k] and k ~= "calm" and {text = COURSE.title[k], right = "passed", tone = "good"} or
          button(COURSE.title[k], "enrol:" .. k, {right = money(cost), why = W.courseWhy(k), confirm = cost > 0 and "Take the course for " .. money(cost) .. "? If it goes wrong, you may repeat it for nothing." or nil}))
      end
    end
    return p
  end
  local PAGED = 20                                 -- guns with a page of their own: an event holds 32 KiB. The missing ones come first
  local function paged(l)
    local out, c = {}, 0
    for pass = 1, 2 do for _, g in ipairs(l) do if c < PAGED and (g.gone == true) == (pass == 1) then out[g.key], c = true, c + 1 end end end
    return out
  end
  local function list()
    local my, p = H.my(), {}
    local l = L.list(my)
    local own = paged(l)
    if #l == 0 then return add(p, text("There is no gun on your list. Knives, tools and flare guns do not belong on it.")) end
    for _, g in ipairs(l) do
      add(p, {text = g.name, sub = L.INFO[g.class] and L.INFO[g.class].short or "Forbidden", right = g.gone and "not with you" or GUN[g.state], tone = g.gone and "warn" or GUNTONE[g.state], open = own[g.key] and "g" .. string.format("%X", g.key) or nil})
    end
    return p
  end
  local function gun(id)
    local my = H.my()
    local e = my.guns[id]
    if not e then return {text("This gun is not on the list any more.")} end
    local s, why, left = L.gunState(my, e)
    local p = {{kind = "card", text = e.name, right = GUN[s], tone = GUNTONE[s], fields = {{"Class", L.INFO[e.class] and L.INFO[e.class].short or "Forbidden"}, {"On the list since", "day " .. math.floor(e.since / L.DAY) + 1},
      {"From", ({start = "registered at the start", menu = "the menu", found = "not known", shops = "a gun shop", market = "a seller on the phone", backroom = "you would rather not say"})[e.from] or tostring(e.from):sub(1, 40)}, {"State", why and why:sub(1, 40) or "released"}}}}
    if left then add(p, text("Released in " .. minutes(left) .. ".")) end
    if e.lost then return add(p, text("You reported it " .. e.lost .. ". If it is found with somebody else, that is not your fault. When you have it again, the report is taken back.")) end
    if e.gone then add(p, text("It seems you do not have this one any more. Report it, else it is your fault if it turns up somewhere.", "warn")) end
    return add(p, button("Report it lost", "lost:" .. id, {why = not e.gone and "It is still with you" or nil}), button("Report it stolen", "stolen:" .. id, {why = not e.gone and "It is still with you" or nil}))
  end
  local function ban()
    local my, p = H.my(), {}
    local b, d = my.ban, L.banDays(my)
    if not d then return add(p, text("There is no gun ban.")) end
    add(p, {kind = "head", text = d == "good" and "For good" or "Another " .. days(d), sub = b.why, tone = "bad"})
    add(p, text(b.handed and "Your guns are handed in. You get them back when it is over." or b.late and "The day to hand your guns in is over. If one is found on you, the ban begins again. You can still hand them in." or "You have until tomorrow to hand your guns in, at a gun shop or the gun desk of a police station."))
    add(p, button("Lead me to a police station", "guide:police"))
    if not b.handed then add(p, button("Have them fetched", "fetched", {right = money(35), confirm = "Somebody comes and fetches all your guns for " .. money(35) .. "? You get them back after the ban."})) end
    add(p, {kind = "section", text = "Make it shorter"})
    if d == "good" then
      local why = L.cutWhy(my, "pardon", H.facts())
      return add(p, text("Only a pardon ends it. You ask for one after some weeks without a new matter, and hear a day later."), button("Ask for a pardon", "cut:pardon", {right = money(250), why = why, confirm = "Send the request for " .. money(250) .. "?"}))
    end
    return add(p, button("The course against violence", "enrol:calm", {right = money(W.coursePrice("calm")), why = W.courseWhy("calm"), confirm = "Take the course? It takes two days off."}),
      button("Ask somebody to vouch for you", "vouch", {why = L.cutWhy(my, "vouch")}),
      button("Write to the court", "cut:court", {right = money(120), why = L.cutWhy(my, "court"), confirm = "Ask the court to let you off half of what is left, for " .. money(120) .. "?"}))
  end
  local function rules()
    local m = H.mode()
    return {text(m == "consequences" and "You can use every gun. Officers, witnesses and checks react to it." or m == "locked" and "A gun without a permit goes away again. When somebody attacks you, you may defend yourself, and it stands in the record afterwards." or "A gun without a permit goes away again, always."),
      {kind = "section", text = "Free"}, text("Knives, clubs, sport, tools, flare and stun guns."),
      {kind = "section", text = "Forbidden"}, text("Launchers, grenades and bombs. Having one is a crime."),
      {kind = "section", text = "In the street"}, text("A handgun belongs in the holster, and it takes the carry permit. In the hand, or pointed at somebody, it brings a warning, and the second time five days without the right to carry."),
      {kind = "section", text = "How you lose it"}, text("Three matters with the police in seven days: your permits rest until an appointment. A charge for violence: until the verdict. A conviction with violence or a gun: ten days of gun ban. A crime: as long as it stands in the register, and five days more. A second crime: for good, until a pardon."),
      {kind = "section", text = "Missions"}, text("In missions, in the arena and in the fights of other mods everything is free.")}
  end
  local function pages()
    local out = {list = list(), course = course(), ban = ban(), rules = rules()}
    for _, k in ipairs(L.ORDER) do out[k] = permit(k) end
    for key in pairs(paged(L.list(H.my()))) do local id = string.format("%X", key); out["g" .. id] = gun(id) end
    return out
  end
  PG.home, PG.pages = home, pages

  -- ---------------------------------------------------------------- what is pressed
  local function paid(sum, what, fn) if H.pay(sum, what) then fn() H.changed() end end
  local ACT = {
    begin = function(how) if how == "list" or how == "zero" then H.begin(how) end end,
    guide = function(kind) W.guide(kind) end,
    reason = function(r) form.reason = r end,
    send = function(claim)
      if not form.k or not form.reason then return end
      local ok, words = W.apply(form.k, form.reason, claim)
      form = {}
      vh.note{kind = ok and "receipt" or "info", title = H.OFFICE, text = words, seconds = 9}
    end,
    answer = function(k, i)
      if not L.INFO[k] then return end
      local ok = L.answer(H.my(), k, tonumber(i) or 2)
      if ok == nil then return end
      vh.note{kind = ok and "receipt" or "alarm", title = H.OFFICE, text = ok and "That is what we wanted to know. The answer comes in a moment." or "That was the wrong answer. Your application is refused, and you can send another one at any time.", seconds = 9}
      H.changed()
    end,
    renew = function(k) if L.INFO[k] and not L.renewWhy(H.my(), k) then paid(L.RENEW, L.INFO[k].name .. ", renewed", function() L.renew(H.my(), k) S.undate("renew." .. k) H.say(L.INFO[k].name .. ": renewed") end) end end,
    enrol = function(k) if COURSE.title[k] and W.enrol(k) then PG.go("course") end end,
    reply = function(i) W.reply(tonumber(i)) end,
    quit = function() W.quit() end,
    lost = function(id) if L.report(H.my(), tonumber(id, 16) or 0, "lost") then H.say("reported lost. If it turns up, it is not your fault") H.changed() end end,
    stolen = function(id) if L.report(H.my(), tonumber(id, 16) or 0, "stolen") then H.say("reported stolen. If it turns up, it is not your fault") H.changed() end end,
    appointment = function() if H.my().rest and H.my().rest.kind == "contacts" then paid(40, "a talk about your gun permits", H.appointment) end end,
    fetched = function()
      local my, some = H.my(), false
      if not L.banned(my) then return end
      for _, e in pairs(my.guns) do if not e.stored and not e.gone and not (e.from == "menu" and L.menuFree) then some = true end end
      if not some then H.handIn() return H.changed() end      -- nobody comes for nothing, and nothing is paid for it
      paid(35, "guns fetched", function() H.handIn() end)
    end,
    vouch = function() W.vouch() end,
    cut = function(how)
      if how ~= "court" and how ~= "pardon" or L.cutWhy(H.my(), how, H.facts()) then return end
      paid(how == "court" and 120 or 250, how == "court" and "request to the court" or "request for a pardon", function() if L.cut(H.my(), how) then H.say("your request is on its way. You hear tomorrow") end end)
    end,
  }
  function PG.act(act)
    if not H.my() then return end
    local name, a, b = tostring(act or ""):match("^(%a+):?([^:]*):?(.*)$")
    if ACT[name] and (H.my().begun or name == "begin" or name == "guide") then ACT[name](a, b) end
  end
  vh.on("web_ask", function()
    if H.my() then vh.emit("web_site", {from = H.ID, id = "permits", name = "Gun permits", about = "Permits, courses, your guns", items = home(), pages = H.my().begun and pages() or nil}) end
  end)
  vh.on("web_do", function(_, v) if type(v) == "table" and v.from == H.ID then PG.act(v.act) end end)
  vh.on("docs_ask", function()
    local my, out = H.my(), {}
    if not my or not my.begun then return end
    for _, k in ipairs(L.ORDER) do
      if my.permit[k] then
        local c = card(k)
        out[#out + 1] = {id = k, group = "ID and licences", name = L.INFO[k].name, sub = c.right, tone = c.tone, items = {c}, app = "phone.web", path = "site:" .. KEY .. "#" .. k}
      end
    end
    if my.fake and not L.valid(my, "own") then out[#out + 1] = {id = "other", group = "ID and licences", name = L.INFO.own.name, sub = "valid", tone = "good", items = {forged()}} end
    local l, items = L.list(my), {}
    for _, g in ipairs(l) do
      if #items < 36 then items[#items + 1] = {text = g.name, sub = (L.INFO[g.class] and L.INFO[g.class].short or "Forbidden") .. ", since day " .. math.floor(g.since / L.DAY) + 1 .. (g.why and ", " .. g.why or ""), right = g.gone and "not with you" or GUN[g.state], tone = g.gone and "warn" or GUNTONE[g.state]} end
    end
    if #l == 0 then items[1] = text("There is no gun on your list.") end
    out[#out + 1] = {id = "list", group = "ID and licences", name = "Your guns", sub = #l == 1 and "1 gun" or #l .. " guns", items = items, app = "phone.web", path = "site:" .. KEY .. "#list"}
    if L.banned(my) then out[#out + 1] = {id = "ban", group = "ID and licences", name = "Gun ban", sub = my.ban.why, tone = "bad", items = ban(), app = "phone.web", path = "site:" .. KEY .. "#ban"} end
    vh.emit("docs", {from = H.ID, list = out})
  end)
  vh.on("doc_do", function(_, v) if type(v) == "table" and v.from == H.ID then PG.act(v.act) end end)
  vh.on("contacts_ask", function()
    vh.emit("contacts", {from = H.ID, list = {{id = "office", name = H.OFFICE, sub = "Permits, renewals, reports", say = "Gun permit office. Whatever it is, it takes a form.", acts = {{act = "home", text = "Open their page"}, {act = "list", text = "Report a gun"}, {act = "shop", text = "Where is the nearest gun shop?"}}}, 
      {id = "course", name = "Marlene Okafor", sub = "Courses", say = "Yes? I am at the range. Speak up!", acts = {{act = "course", text = "About a course"}}}}})
  end)
  vh.on("contact_call", function(_, v)
    if type(v) ~= "table" or v.from ~= H.ID then return end
    if v.act == "shop" then W.guide("gun") else PG.go(v.act) end
  end)
  return PG
end
