-- Receipts: what was bought from a mod, or sold to it, with the date and time of the game. The game's save holds your money and its own
-- clock, the store of a mod holds the thing: load a save from before, and the money is back while the thing is still yours. So each
-- purchase is written down here. When a save is loaded whose clock stands before it, you are asked once, for all mods together: undo
-- it, or pay for it. Without an answer nothing changes. The same file lies in every mod that sells something you keep, because a mod
-- reads only its own folder (tests/stage_copies_test.py keeps the copies equal). Needs stage.lua and the permissions files, natives, cash.
--   local R = load(vh.read_file("receipts.lua"), "=receipts")()(vh, "my-mod", S, KINDS)
--   R.bought(kind, sum, what, data, key)    you paid sum dollars for it. what: its name for the question; data: a small table for KINDS
--   R.sold(kind, sum, what, data, key)      you got sum dollars for it. key: the same text for buying and selling the same thing
--   KINDS[kind] = {has = fn(data) is it still there (left out: yes), undo = fn(data) take it away, or bring back what was sold}
-- How a load is told from a clock somebody set back:
--   a load        the clock stands earlier than a moment ago AND the game showed its loading screen, you have another body (no change of
--                 the character), your money changed in the same moment, or the mod has just started
--   set by hand   the clock alone: nothing is asked. What was bought "later" keeps a mark, and after the next load it is only asked
--                 about when at least half of its price has come back as well
--   paid in it    the money is to the dollar what it was after the purchase: then that is in this save, whatever the clock says
-- Since the menu keeps the stores of the mods for each save itself (vh.save_state), it brings the right one back or has asked already:
-- then nothing is asked here. While it is not sure yet, this waits. Its switch off, or an older menu: all as before.
-- Between the mods: "purchases_open" {from, who, list} says what a mod has found, "purchases_asked" {from} which of them asks,
-- "purchases_answer" {how = "undo", "paid" or "later", from, ids} what came of it. Whoever asks also takes the money.

return function(vh, ID, S, KINDS)
  local R = {}
  local MOST, NEAR = 60, 10                       -- entries kept; minutes of the game a load may already have run on
  local LAG, CALM, HAND = 5000, 4, 9000           -- ms the known money is behind; seconds a load has to be over; ms a sign of one may come late
  local QUIET, RANK = 5000, 20000                 -- ms until all mods have spoken; ms the next one waits for the one before it
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log(ID .. ", receipts: " .. string.format(...)) end
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function money(v)
    return "$" .. tostring(math.floor(math.abs(v) + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "")
  end

  -- ---------------------------------------------------------------- the book
  -- list: {no, kind, who, t = minute of the game, sum (below 0: you sold it), what, key, data, before = your money before it,
  --        hand = the clock was set back past it, open = not in the save that runs, unpaid = and the money is back for certain}
  -- money: character -> {sum, no = the last entry it counts}; seen: the last minute of the game
  local book = vh.store.get("receipts", nil)
  book = type(book) == "table" and book or {}
  local list = {}
  for _, e in ipairs(type(book.list) == "table" and book.list or {}) do
    if type(e) == "table" and KINDS[e.kind] and tonumber(e.t) and whole(e.sum) ~= 0 and type(e.who) == "string" then
      e.no, e.sum, e.what, e.data = whole(e.no), whole(e.sum), tostring(e.what), type(e.data) == "table" and e.data or {}
      list[#list + 1] = e
    end
  end
  book.list, book.no, book.seen, book.money = list, whole(book.no), tonumber(book.seen), type(book.money) == "table" and book.money or {}
  local changed, saveAt = false, 0
  local function save() changed, saveAt = false, vh.ticks() + 30000; vh.store.set("receipts", book) end
  R.list = list
  local function character()
    local p = S.me()
    local key = p and vh.model_key(p)
    return p and string.format("%X", math.type(key) == "integer" and key or 0), p
  end
  local function total()                          -- nil: not known right now
    local c, b = vh.cash(), 0
    if vh.has("bank") and vh.bank then b = vh.bank() end
    return c and b and c + b or nil
  end

  local later                                     -- the entry whose "before" is not known yet, and when to look
  local function note(kind, sum, what, data, key)
    local who = character()
    sum = whole(sum)
    if not who or sum == 0 then return end
    if #list == 0 then book.seen = S.minute() end      -- nobody looked at the clock while there was nothing in the book
    book.no = book.no + 1
    local e = {no = book.no, kind = kind, who = who, t = S.minute(), sum = sum, what = tostring(what):sub(1, 40), key = key and tostring(key) or nil, data = data or {}}
    list[#list + 1] = e
    while #list > MOST do table.remove(list, 1) end
    later = {e = e, at = vh.ticks() + 3000, alone = later == nil}
    save()
  end
  function R.bought(kind, sum, what, data, key) note(kind, math.max(0, whole(sum)), what, data, key) end
  function R.sold(kind, sum, what, data, key) note(kind, -math.max(0, whole(sum)), what, data, key) end
  local function drop(e) for i, x in ipairs(list) do if x == e then table.remove(list, i) return end end end
  local function has(e) local f = KINDS[e.kind].has; if e.sum < 0 or not f then return true end return f(e.data) and true or false end

  -- ---------------------------------------------------------------- what one load means
  local judged                                    -- the character whose entries were looked at since the last load
  local got, gotAt, asking, panel, tries = {}, nil, false, nil, 0
  local host = vh.has("save_state") and vh.save_state      -- nil: an older menu
  local function done(v) return type(v) == "table" and (v.matched or v.asked) and true or false end
  local quiet = host and done(host()) or false    -- the menu has settled the last load
  local loads = 0                                 -- how often a load began: who still pays for the last one stops
  local function forget() if panel then vh.note_close(panel) end got, gotAt, asking, panel, tries = {}, nil, false, nil, 0 end
  local function open()                           -- of the one you are, the last first
    local who, out = character(), {}
    for i = #list, 1, -1 do if list[i].unpaid and list[i].open and list[i].who == who then out[#out + 1] = list[i] end end
    return out
  end
  local function clear() forget(); for _, e in ipairs(list) do if e.open then e.open, e.unpaid = nil, nil end end save() end
  local function tell()
    local all = open()
    if #all == 0 then return end
    local say = {}
    for i, e in ipairs(all) do say[i] = {id = e.no, sum = e.sum, what = e.what} end
    vh.emit("purchases_open", {from = ID, who = all[1].who, list = say})
  end
  local function judge(who, now, clock)           -- NOW: your money after the load
    judged = who
    local was, some = book.money[who], false
    for i = #list, 1, -1 do
      local e = list[i]
      if e.open and e.who == who and not e.unpaid then
        local back = was and now and (now - was.sum) * (e.sum < 0 and -1 or 1)      -- how much of it came back
        if was and now == was.sum and e.no <= was.no then e.open, e.hand, e.t = nil, nil, math.min(e.t, clock); log("%s: paid in this save, the clock was set", e.what)
        elseif e.hand and not (back and back * 2 >= math.abs(e.sum)) then e.open = nil; log("%s: not clear, left as it is", e.what)
        else e.unpaid = true end
      end
    end
    local first, last = {}, {}                    -- bought and sold again after that save: nothing is left to settle
    for _, e in ipairs(list) do if e.key and e.open and e.unpaid and e.who == who then first[e.key] = first[e.key] or e; last[e.key] = e end end
    for i = #list, 1, -1 do
      local e = list[i]
      if e.open and e.unpaid and e.who == who then
        if e.key and first[e.key].sum > 0 and last[e.key].sum < 0 or not has(e) then table.remove(list, i); log("%s: not there any more, nothing to settle", e.what)
        else some = true; log("%s, %d dollars: not in this save", e.what, e.sum) end
      end
    end
    save()
    if some then tell() end
  end
  local function near(e, clock, who, now) return e.before ~= nil and now == e.before and e.who == who and e.t <= clock and e.t > clock - NEAR end
  local function decide(d, who, now)
    local fell = book.seen and d.clock < book.seen
    local moved = fell and d.was and d.sum and d.was ~= d.sum
    if fell and not d.sign and not moved then     -- somebody set the clock
      for _, e in ipairs(list) do if e.t > d.clock then e.hand = true end end
      log("the clock went back %d minutes, and nothing was loaded", book.seen - d.clock)
      return
    end
    local real = fell or d.real
    for _, e in ipairs(list) do real = real or not e.open and near(e, d.clock, who, now) end      -- else only another body: back from the hospital
    if real and quiet then return log("a save was loaded, the menu has seen to it") end
    if real then
      if gotAt and vh.ticks() - gotAt > 15000 then forget() end      -- of the load before
      local c = 0
      for _, e in ipairs(list) do
        e.open = (e.t > d.clock or near(e, d.clock, who, now)) and true or nil
        if e.open then c = c + 1 end
      end
      log("a save was loaded, its clock %d minutes %s, %d of %d later than it", book.seen and math.abs(d.clock - book.seen) or 0, fell and "back" or "on", c, #list)
      judge(who, now, d.clock)
    end
  end

  -- ---------------------------------------------------------------- once a second: the clock, the money, the body
  local doubt = {sign = true, real = true, at = vh.ticks(), calm = 0}      -- something happened, and it is not clear yet what. The start is one
  local body, switchAt, samples = nil, -1e9, {}
  local function known(who)                       -- your money as it was LAG ago: what a load brings may come before we see that it is one
    local now = vh.ticks()
    while samples[2] and now - samples[2].at >= LAG do table.remove(samples, 1) end
    local s = samples[1]
    if s and s.who == who and now - s.at >= LAG and not (book.money[who] and book.money[who].sum == s.sum and book.money[who].no == s.no) then
      book.money[who] = {sum = s.sum, no = s.no}
      changed = true
    end
  end
  local function loading(now)                     -- a load begins: a question of the last one is over
    doubt = doubt or {at = now, was = samples[#samples] and samples[#samples].sum}
    if not doubt.sign then loads = loads + 1; forget() end
    doubt.sign, doubt.calm, quiet = true, 0, false
  end
  local function look()
    local now = vh.ticks()
    if #list == 0 then                            -- nothing to watch over
      doubt, body, samples, later, changed = nil, nil, {}, nil, false
      return
    end
    if n("DLC::GET_IS_LOADING_SCREEN_ACTIVE") == true then
      loading(now)
      doubt.real, doubt.clock = true, nil
      return
    end
    if n("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") == true then switchAt = now; if doubt then doubt.calm = 0 end return end
    local who, p = character()
    if not p then if doubt then doubt.calm = 0 end return end
    local clock, sum = S.minute(), total()
    if body and body ~= tostring(p) and now - switchAt > 3000 then loading(now) end
    body = tostring(p)
    if not doubt and book.seen and clock < book.seen then quiet = false; doubt = {at = now, calm = 0, clock = clock, sum = sum, was = samples[#samples] and samples[#samples].who == who and samples[#samples].sum or nil} end
    if doubt then
      local d = doubt
      if not d.clock or d.last and (clock < d.last or clock > d.last + NEAR) then d.clock, d.calm = clock, 0 end      -- the clock came after the body
      d.last, d.sum, d.calm = clock, d.sum or sum, d.calm + 1
      if d.calm < CALM or not sum or not d.sign and now - d.at < HAND then return end
      doubt, samples = nil, {}
      decide(d, who, sum)
      book.seen = clock
    end
    if judged and judged ~= who then judge(who, sum, clock) end      -- the other character: theirs is looked at when you are them
    book.seen = clock
    if sum then samples[#samples + 1] = {at = now, who = who, sum = sum, no = later and later.e.no - 1 or book.no} end
    known(who)
    if later and now >= later.at then
      if sum and later.alone and later.e.who == who then later.e.before = sum + later.e.sum end
      later = nil
      save()
    end
    if now >= saveAt + (changed and 0 or 270000) then save() end      -- the clock alone is written every five minutes
  end

  -- ---------------------------------------------------------------- one question for all
  local function forMe(v) local who = character(); return type(v) == "table" and v.who == who end
  vh.on("purchases_open", function(_, v)
    if quiet or not forMe(v) or type(v.from) ~= "string" or type(v.list) ~= "table" then return end
    got[v.from], gotAt = v, vh.ticks()
    if panel then                                 -- one more has found something: asked anew, for all of it
      vh.note_close(panel)
      panel, asking = nil, false
      vh.emit("purchases_asked", {from = ID})
    end
  end)
  vh.on("purchases_asked", function(_, v) if type(v) == "table" and v.from ~= ID then got, gotAt = {}, nil end end)
  local function settle(e) e.t, e.open, e.unpaid, e.hand, e.before = S.minute(), nil, nil, nil, nil; book.no = book.no + 1; e.no = book.no end
  vh.on("purchases_answer", function(_, v)
    if type(v) ~= "table" then return end
    if v.how == "undo" then
      for _, e in ipairs(open()) do
        local ok, done = pcall(KINDS[e.kind].undo, e.data)
        if ok and done ~= false then drop(e); log("%s: undone", e.what) else log("%s: could not be undone, %s", e.what, tostring(done)); vh.notify("Not undone: " .. e.what) end
      end
      save()
    elseif v.how == "later" then                  -- nothing more about them until the next load
      for _, e in ipairs(open()) do e.open = nil end
      save()
    elseif v.how == "paid" and v.from == ID and type(v.ids) == "table" then
      for _, no in ipairs(v.ids) do for _, e in ipairs(list) do if e.no == no and e.open then settle(e); log("%s: settled", e.what); break end end end
      save()
    end
  end)
  -- One sum through the wallet or the account; true when it is there. Called where vh.wait may be.
  local function transfer(sum, what)
    local size = math.abs(sum)
    local wallet = sum > 0 and size <= 20000 and (vh.cash() or 0) >= size or sum < 0 and size <= 5000
    local read = wallet and vh.cash or vh.bank
    if not wallet and not (vh.has("bank") and vh.has(sum > 0 and "bank_take" or "bank_add")) then return false end
    for _ = 1, 5 do                               -- the game books one thing at a time
      local from = read()
      if not from or sum > 0 and from < size + (wallet and 0 or 1) then return false end      -- the account keeps its last dollar
      local ok, why = (sum > 0 and (wallet and vh.cash_take or vh.bank_take) or wallet and vh.cash_add or vh.bank_add)(size)
      log("%s, %d: %s", what, sum, tostring(why))
      if ok then
        for _ = 1, 90 do
          local is = read()
          if is and (sum > 0 and from - is or is - from) * 2 >= size then vh.emit("untaxed", {amount = -sum, what = what, t = S.minute()}); return true end
          vh.wait(500)
        end
        return false
      end
      vh.wait(2000)
    end
    return false
  end
  local function pay(all, who)                    -- what you sold first: it may pay for the rest
    local list, short, sum = {}, 0, 0
    for from, v in pairs(all) do for _, e in ipairs(v.list) do if type(e) == "table" and whole(e.sum) ~= 0 then list[#list + 1] = {from = from, id = e.id, sum = whole(e.sum), what = tostring(e.what)} end end end
    table.sort(list, function(a, b) return a.sum < b.sum end)
    local load = loads
    for _, e in ipairs(list) do
      if load == loads and character() == who and transfer(e.sum, e.what) then sum = sum + e.sum; vh.emit("purchases_answer", {how = "paid", from = e.from, ids = {e.id}}) else short = short + 1 end
    end
    if load ~= loads then return end
    vh.emit("purchases_answer", {how = "later"})  -- what could not be booked
    vh.note{kind = "receipt", title = "An older save", text = short == 0 and "All of it is settled" or string.format("%d of %d could not be booked. They are asked about again after the next load", short, #list), amount = sum ~= 0 and (sum > 0 and "- " or "+ ") .. money(sum) or nil}
  end
  local function ask()
    local bought, sold, much, back, names, all = 0, 0, 0, 0, {}, got
    for _, v in pairs(all) do
      for _, e in ipairs(v.list) do
        local sum = type(e) == "table" and whole(e.sum) or 0
        if sum > 0 then bought, much = bought + 1, much + sum elseif sum < 0 then sold, back = sold + 1, back - sum end
        if sum ~= 0 then names[#names + 1] = {sum = math.abs(sum), text = tostring(e.what):sub(1, 32)} end
      end
    end
    table.sort(names, function(a, b) return a.sum > b.sum end)
    local text = {}
    for i = 1, math.min(3, #names) do text[i] = names[i].text .. " (" .. money(names[i].sum) .. ")" end
    local who, net = character(), much - back
    local facts = {}                              -- the numbers of it; a menu from before 2026-12-26 shows the text alone
    if bought > 0 then facts[1] = {"Bought since then", string.format("%d, %s", bought, money(much))} end
    if sold > 0 then facts[#facts + 1] = {"Sold since then", string.format("%d, %s", sold, money(back))} end
    facts[#facts + 1] = {"Your money now", money(total() or 0)}
    local id
    id = vh.decide{title = "An older save", facts = facts,
      text = (sold == 0 and "You bought this after it was saved. The money is back, the things are still here: " or bought == 0 and "You sold this after it was saved. The money is gone, and so are the things: " or "You bought and sold this after it was saved: ")
        .. table.concat(text, ", ") .. (#names > 3 and " and " .. #names - 3 .. " more" or ""),
      note = "Did you only set the clock back? Then choose \"Not now\", and everything stays as it is.",
      options = {{id = "undo", text = sold == 0 and "Give the things back" or bought == 0 and "Take the things back" or "Undo all of it", right = tostring(#names)},
                 {id = "pay", text = net >= 0 and "Keep it so and pay" or "Keep it so, for the money", right = money(net), why = net > 0 and (vh.cash() or 0) < net and (vh.has("bank") and vh.bank() or 0) <= net and "Not enough money" or nil}},
      confirm = "Do it", cancel = "Not now",
      on_answer = function(answer, why)
        if panel ~= id then return end
        panel = nil
        if not answer and (why == "scene" or why == "unseen") and tries < 5 then asking, gotAt = false, vh.ticks() + 20000 return end
        got, gotAt, asking = {}, nil, false
        if character() ~= who then return end
        if answer == "pay" then vh.after(0, function() pay(all, who) end)
        else
          vh.emit("purchases_answer", {how = answer == "undo" and "undo" or "later"})
          if answer == "undo" then vh.note{kind = "info", title = "An older save", text = "It is as it was when you saved"} end
        end
      end}
    tries = tries + 1
    if not id then gotAt = vh.ticks() + 10000 return end      -- no panel now: once more in a while
    panel, asking = id, true
    vh.emit("purchases_asked", {from = ID})
  end
  local function turn()                           -- the first of those with something open asks; the next one when it does not come to it
    if not gotAt or asking then return end
    if not S.free() or host and host() == nil then gotAt = math.max(gotAt, vh.ticks() - QUIET + 1000) return end
    local rank, mine = 0, got[ID] ~= nil
    for from in pairs(got) do if from < ID then rank = rank + 1 end end
    if mine and vh.ticks() - gotAt >= QUIET + rank * RANK then ask() end
  end

  vh.on("save_loaded", function(_, v)
    quiet = done(v)
    if quiet then clear() end
  end)
  vh.every(1000, function() look(); turn() end)
  vh.on_stop(function() forget(); if changed or later then save() end end)
  return R
end
