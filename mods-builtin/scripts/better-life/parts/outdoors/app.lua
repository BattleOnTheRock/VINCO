-- Outdoors on the phone: hunting and the rangers, tracks, the hike, the bag, the logbook. Pages: "", "h" hunting, "s" seasons, "b" bag, "f" fishing, "p" stamps.
return function(vh, H)
  local S, X, C, T, Q = H.S, H.hunt, H.course, H.trail, H.site
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function doIt(fn) return function() local why = fn() if type(why) == "string" then H.say(why) end end end
  local function days(k) return k == 1 and "1 day" or k .. " days" end
  local V = {}
  V[""] = function()
    local p = {title = "Outdoors"}
    local function add(i) p[#p + 1] = i end
    local on, my = H.cfg().hunt == true, X.my()
    add{kind = "section", text = "Without a shot"}
    local t = T.running()
    if t then add{kind = "button", text = "Leave the trail", sub = t.a[2], on = function() T.stop("you let it go") end} else add{kind = "button", text = "Look for tracks", sub = "Slowly, and against the wind", right = T.windText(), on = doIt(T.start)} end
    local o, text, pay = T.order()
    add{text = "Wildlife office", sub = text, right = o.done and "done" or o.kind == "count" and o.n .. " of 5" or "$" .. pay, tone = o.done and "good" or nil}
    local hurt, why = T.hurt()
    add{kind = "button", text = "Report a hurt animal", sub = "The rangers look after it", why = not hurt and why or nil, on = doIt(T.help)}
    local w = Q.hiking()
    if w then add{kind = "button", text = "End the hike", sub = w.list[w.i].name, right = w.i .. " of 3", on = function() Q.stopHike("the hike is over") end} else add{kind = "button", text = "A hike with three stops", sub = "The nearest places in the open", on = doIt(Q.startHike)} end
    add{kind = "section", text = "Hunting"}
    if on then
      local l = X.licence()
      add{text = "Licence and rangers", right = l, tone = l == "valid" and "good" or "warn", open = "h"}
      add{text = "Seasons", sub = "What is open, and how many a day", open = "s"}
    else add{kind = "text", text = "Hunting has no rules here until you switch them on: MODS, Outdoors, Hunting has rules. Then there are seasons, a licence and rangers."} end
    add{text = "The bag", sub = "Meat and heads", right = X.portions() .. " portions", open = "b"}
    add{kind = "section", text = "Logbook"}
    add{text = "Fishing", sub = "Write down what you caught", open = "f"}
    local n = 0 for _ in pairs(my.stamps) do n = n + 1 end
    add{text = "Stamps of the hikes", right = tostring(n), open = "p"}
    add{kind = "button", text = "Mosquito spray", right = "$" .. S.cost(9), why = Q.spray() and "You smell of it already" or nil, on = doIt(Q.buySpray)}
    return p
  end
  V.h = function()
    local p = {title = "Hunting"}
    local function add(i) p[#p + 1] = i end
    local my, f = X.my(), X.fresh()
    if not (H.cfg().hunt == true) then add("Switched off: MODS, Outdoors, Hunting has rules") return p end
    local l, why = X.licence()
    add{text = "Hunting licence", sub = why, right = l, tone = l == "valid" and "good" or "warn"}
    if my.course then add{text = "Hunting course", right = "passed", tone = "good"}
    elseif C.running() then add{kind = "button", text = "Break off the course", on = function() C.stop() end}
    else
      add{kind = "button", text = my.theory and "The field: three targets" or "Take the hunting course", sub = my.theory and "On a quiet place, with your own gun" or "Six questions, then three targets", right = not my.paid and not my.theory and "$" .. S.cost(C.PRICE) or nil, why = C.why() or my.theory and C.placeWhy() or nil, on = doIt(C.start)}
    end
    if f and not f.clear and not f.done then
      add{kind = "section", text = f.a[2]}
      add{kind = "button", text = "That one was mine", sub = "Nobody holds it against you if you are not sure", on = function() X.claim() end}
      add{kind = "button", text = "No, or I do not know", on = function() X.forgetLast() end}
    end
    add{kind = "section", text = "The rangers"}
    for i, r in ipairs(X.RANGERS) do
      local m = X.like(i)
      add{text = r.name, sub = whole(m.met) == 0 and "You have not met" or "Met " .. whole(m.met) .. " times" .. (whole(m.fined) > 0 and ", fined " .. whole(m.fined) .. " times" or ""), right = m.like >= 2 and "likes you" or m.like < 0 and "watches you" or "", tone = m.like >= 2 and "good" or m.like < 0 and "bad" or nil}
    end
    add{kind = "section", text = "Best deer of this season"}
    for i, b in ipairs(X.board(select(2, X.cycle()))) do add{text = i .. ". " .. b.name, right = b.mark .. " of 5", tone = b.you and "good" or nil} end
    return p
  end
  V.s = function()
    local p = {title = "Seasons", {kind = "text", text = "They go round in four weeks. What is not on this list is protected, always. Nobody hunts in a park, within 60 m of a road or near houses."}}
    for _, a in ipairs(H.A.list) do
      local g = X.GAME[a[1]]
      if g then
        local open, left = X.season(a[1])
        p[#p + 1] = {text = a[2], sub = g[3] .. " a day" .. (X.today(a[1]) > 0 and ", " .. X.today(a[1]) .. " today" or ""), right = open and (left >= 28 and "open" or "open, " .. days(left)) or "in " .. days(left), tone = open and "good" or "quiet"}
      end
    end
    return p
  end
  V.b = function()
    local p = {title = "The bag"}
    local my, some = X.my(), false
    for word, c in pairs(my.meat) do if whole(c) > 0 then some = true p[#p + 1] = {text = X.name(word), right = whole(c) .. " portions"} end end
    if some then table.sort(p, function(a, b) return a.text < b.text end) else p[1] = {kind = "text", text = "No meat. At the camp it goes into the pan by itself, before the provisions."} end
    p[#p + 1] = {kind = "button", text = "Sell it to a kitchen", right = some and "$" .. X.worth() or nil, why = X.sellWhy(), on = doIt(X.sell)}
    p[#p + 1] = {kind = "button", text = "Take it home", sub = "Into the kitchen of the part Needs", why = not some and "You have no meat" or nil, on = doIt(X.home)}
    p[#p + 1] = {kind = "section", text = "Heads"}
    for _, h in ipairs(my.heads) do p[#p + 1] = {text = X.name(h.animal), sub = tostring(h.area), right = h.mark .. " of 5"} end
    if #my.heads == 0 then p[#p + 1] = "None" end
    return p
  end
  V.f = function()
    local p = {title = "Fishing", {kind = "text", text = "Fishing is the game's own, and it does not tell us what you caught. Choose it here, and the best one stays."}}
    for _, f in ipairs(Q.FISH) do
      local e = X.my().fish[f[1]]
      p[#p + 1] = {kind = "button", text = f[2], sub = e and Q.fishText(e) or nil, on = function() Q.fishTold(f[1]) end}
    end
    return p
  end
  V.p = function()
    local p = {title = "Stamps"}
    for name, day in pairs(X.my().stamps) do p[#p + 1] = {text = name, right = days(math.max(0, S.day() - whole(day))) .. " ago"} end
    table.sort(p, function(a, b) return a.text < b.text end)
    if #p == 0 then p[1] = "None yet. Each stop of a hike has one." end
    return p
  end
  local K = {view = function(path) return (V[path] or V[""])() end}
  if vh.has("phone_app") then vh.phone_app{id = "trails", name = "Outdoors", icon = "globe", colour = 0x3E6B3A, view = K.view} end
  return K
end
