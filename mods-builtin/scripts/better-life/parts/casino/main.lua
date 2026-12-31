-- Casino night: a hall of our own with blackjack, roulette, machines, poker and small games, a dealer, three guests, and a limit that holds. Built-in mod of VINCO
-- (PolyForm Noncommercial 1.0.0), a part of Better Life, off until you switch it on. In testing: not seen in the game yet.
--   rules.lua     blackjack and roulette and nothing else; games.lua the same for the machines, poker and the small games.
--                 tests/casino_test.lua proves the rules and the odds of all of them
--   play.lua      what a press does at the machines, at poker and at the small games
--   views.lua     the pages; draw.lua how they look
--   people.lua    Dana and the guests, what they say and what your answers do
--   the money     the game's only. Chips are bought from the wallet and paid out by themselves when the page closes; what could not be
--                 paid stays in chips and is tried again. A hand that is left open is ended by standing
--   the limit     the most that both together can lose in a day of the game. Lower at once, higher from the next day on. It is asked before
--                 every stake, doubling and splitting included. "Stop" closes the door for a day or a week, for both, and nothing opens it.
--                 The day of the tables goes from noon to noon: they are open from 18:00 to 4:00, and midnight is the middle of a night
--   the house     sends you home when you are $25,000 up in a day
-- Heard: "save_loaded", "ledger_new". Sent: "untaxed", "income", "expense", "deed", "diary_line".

local ID = "casino"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local C = load(vh.read_file("rules.lua"), "=rules")()(function(n) return math.random(n) end)
local R = load(vh.read_file("games.lua"), "=games")()(function(n) return math.random(n) end)
local PEOPLE = load(vh.read_file("people.lua"), "=people")()
local look = {speed = 1, felt = 1, back = 1}      -- how the hall looks: kept under cfg, so an older save leaves it
do local got = vh.store.get("cfg.look", nil); if type(got) == "table" then for k in pairs(look) do look[k] = math.max(1, math.min(5, math.tointeger(tonumber(got[k])) or 1)) end end look.speed = math.min(3, look.speed) end
local function pace() return ({1, 0.5, 0})[look.speed] end
local D = load(vh.read_file("draw.lua"), "=draw")()(pace)
local P, G                                        -- play.lua, and what the pages may use of this file: both once the money is there
local LIMITS, HOUSE, MOST_CHIPS, MOST_TABLE, MOST_NUMBER = {50, 100, 250, 500, 1000, 2500, 5000}, 25000, 20000, 1000, 100
local cfg = {prompts = true, hours = true, pause = true}
local page = vh.page("Casino night")
local function log(...) vh.log("casino: " .. string.format(...)) end
local function say(text) vh.notify("Casino: " .. text) end
local function money(v) local s = tostring(math.floor(math.abs(v) + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", ""); return (v < 0 and "-$" or "$") .. s end

-- ---------------------------------------------------------------------------------------------------- what is kept
local my, book, rule, owner                       -- my: of the one who is played; book: today, of both; rule: the limit and the closed door
local function save() whose.set("my", my, owner) vh.store.set("book", book) end
local function saveRule() vh.store.set("cfg.rule", rule) end      -- under cfg: an older save does not bring back a higher limit
local function fetch()
  owner = whose.now()
  my = whose.get("my", function() return {} end)
  if type(my) ~= "table" then my = {} end
  my.chips, my.bought = math.max(0, math.tointeger(tonumber(my.chips)) or 0), math.max(0, math.tointeger(tonumber(my.bought)) or 0)
  my.guests = type(my.guests) == "table" and my.guests or {}
  if type(my.hand) ~= "table" or type(my.hand.hands) ~= "table" then my.hand = nil end
  for _, k in ipairs({"poker", "video", "ladder", "ticket"}) do if type(my[k]) ~= "table" then my[k] = nil end end
  local st = type(my.stats) == "table" and my.stats or {}
  my.stats = st
  for _, k in ipairs({"rounds", "won", "net", "run", "best", "most"}) do st[k] = math.tointeger(tonumber(st[k])) or 0 end
  st.games, st.notes, st.marks = type(st.games) == "table" and st.games or {}, type(st.notes) == "table" and st.notes or {}, type(st.marks) == "table" and st.marks or {}
  book = vh.store.get("book", nil)
  if type(book) ~= "table" then book = {} end
  book.day, book.lost = tonumber(book.day) or -1, tonumber(book.lost) or 0
  rule = vh.store.get("cfg.rule", nil)
  if type(rule) ~= "table" then rule = {} end
  rule.limit = tonumber(rule.limit) or 1000
end
fetch()
local function night() return (S.minute() - 720) // 1440 end      -- the day of the tables, from noon to noon; its number is that of the day it began on
local function today()                            -- a new day: the book begins anew, and a higher limit counts now
  local d = night()
  if d > book.day then book.day, book.lost = d, 0
  elseif d < book.day then book.day = d end       -- the clock went back: what was lost today stays lost until a day is over
  if rule.want and d < (rule.asked or 0) then rule.asked = d; saveRule() end      -- an older save: the wait begins again
  if rule.want and d > (rule.asked or 0) and not my.hand then rule.limit, rule.want, rule.asked = rule.want, nil, nil; saveRule(); log("the limit is $%d now", rule.limit) end
  if rule.shut then
    if rule.shut - d > (rule.days or 7) then rule.shut = d + (rule.days or 7); saveRule() end      -- the same: the clock went back, the wait does not grow
    if d >= rule.shut then rule.shut = nil; saveRule() end
  end
  return d
end
local function isShut() local d = today(); return rule.shut ~= nil and d < rule.shut end
local function shutDoor(days) rule.shut, rule.days = today() + days, days; saveRule(); log("shut for %d days", days) end
local function setLimit(sum)
  today()
  if sum < rule.limit then rule.limit, rule.want, rule.asked = sum, nil, nil; say("no more than " .. money(sum) .. " a day, from now on")
  elseif sum == rule.limit then rule.want, rule.asked = nil, nil
  else rule.want, rule.asked = sum, night(); say("the higher limit counts from tomorrow") end
  saveRule()
end
local function left() today(); return math.max(0, rule.limit - book.lost) end      -- what may still be lost today
local function why(stake)                         -- why this stake is not taken, or nil
  if isShut() then return "You asked not to play" end
  if book.lost <= -HOUSE then return "The house has had enough for today" end
  local kept = P and P.reserved() or 0            -- an open hand of poker may still need them
  if stake > left() - kept then return "Your limit for today" end
  if stake > my.chips - kept then return "Not enough chips" end
end
local function put(stake) my.chips, book.lost = my.chips - stake, book.lost + stake end
local function get(back) my.chips, book.lost = my.chips + back, book.lost - back end

-- ---------------------------------------------------------------------------------------------------- your numbers, and what is told
local LEVELS = {{0, "Guest"}, {25, "Regular"}, {100, "Night owl"}, {250, "High roller"}, {600, "House legend"}}      -- rounds, not money: nothing you could buy
local function level()
  local n, st = 1, my.stats
  for i, l in ipairs(LEVELS) do if st.rounds >= l[1] then n = i end end
  local next_ = LEVELS[n + 1]
  return {n = n, name = LEVELS[n][2], rounds = st.rounds, next = next_ and next_[1], after = next_ and next_[2], part = next_ and (st.rounds - LEVELS[n][1]) / (next_[1] - LEVELS[n][1]) or 1}
end
local function post(sign, title, text)            -- on the page Messages, the newest first
  table.insert(my.stats.notes, 1, {sign = sign, title = title, text = text, night = night()})
  my.stats.notes[13] = nil
end
local GAMES = {cards = "Blackjack", wheel = "Roulette", slots = "Slots", poker = "Hold'em", video = "Video poker", dice = "Dice duel", coin = "Coin flip", ladder = "Higher or lower", ticket = "Scratch card", fortune = "Wheel of fortune"}
local MARKS = {{"first", "First round", "You sat down.", function(st) return st.rounds >= 1 end}, {"three", "Three in a row", "Three rounds won, one after the other.", function(st) return st.run >= 3 end},
  {"seven", "Seven in a row", "The table beside you has stopped talking.", function(st) return st.run >= 7 end}, {"big", "A big one", "$1,000 or more won in one round.", function(st) return st.most >= 1000 end},
  {"all", "Around the house", "You have tried every game.", function(st) for k in pairs(GAMES) do if not st.games[k] then return false end end return true end}}
local function record(game, stake, back, words)
  local st, was, net = my.stats, level().n, back - stake
  local g = type(st.games[game]) == "table" and st.games[game] or {n = 0, net = 0}
  g.n, g.net, st.games[game] = g.n + 1, g.net + net, g
  st.rounds, st.net = st.rounds + 1, st.net + net
  if net > 0 then st.won, st.run, st.most = st.won + 1, st.run + 1, math.max(st.most, net) elseif net < 0 then st.run = 0 end
  st.best = math.max(st.best, st.run)
  if net >= math.max(250, stake * 5) then post("crown", "A great win", (words and words .. ": " or "") .. money(net) .. ", " .. GAMES[game]) end
  for _, m in ipairs(MARKS) do if not st.marks[m[1]] and m[4](st) then st.marks[m[1]] = true; post("trophy", m[2], m[3]) end end
  local now = level()
  if now.n > was then post("star", "New level: " .. now.name, "A new colour for the table and the cards. You find it under Look and speed") end
end

-- ---------------------------------------------------------------------------------------------------- what moves on the stage
-- The result is drawn before anything moves; the picture tells it slowly. Until then the old number of chips is shown.
local clock, here = 0, ""                         -- a number of its own for every movement; the page that is open
local anim = {clock = 0, run = false, quiet = true, ends = 0, page = ""}
local held                                        -- the numbers before the press: the strip tells nothing before the stage does
local refresh
local function busy() return anim.run and vh.ticks() < anim.ends end
local function numbersNow()
  local st = my.stats
  return {chips = my.chips, net = st.net, rounds = st.rounds, won = st.won, best = st.best, notes = #st.notes, left = left(), level = level()}
end
local function hold() held = numbersNow() end
local function calm(quiet) clock = clock + 1; anim = {clock = clock, run = false, quiet = quiet ~= false, ends = 0, page = here}; held = nil end
local function play(ms, more)
  clock = clock + 1
  local k = pace()
  anim = {clock = clock, run = k > 0, quiet = false, ends = vh.ticks() + ms * k, page = here, was = held or numbersNow()}
  for name, v in pairs(more or {}) do anim[name] = v end
  held = nil
  if k > 0 then vh.after(math.floor(ms * k) + 30, function() refresh() end) end
end

-- ---------------------------------------------------------------------------------------------------- chips
local boughtAt = -1e9                             -- when chips were bought last, ms
local function buy(sum)
  local no = isShut() and "You asked not to play" or sum + my.chips > left() and "Your limit for today" or my.chips + sum > MOST_CHIPS and "Play these first" or nil
  if no then return false, no end
  local ok, reason = vh.cash_take(sum, "Chips")
  if not ok then return false, reason or "Not enough money" end
  vh.emit("untaxed", {amount = -sum, what = "chips"})      -- money that went: with a plus Economy took the chips for shopping and taxed them
  my.chips, my.bought, boughtAt = my.chips + sum, my.bought + sum, vh.ticks()
  save()
end
local won = 0                                     -- of this visit
local function cashOut()                          -- true when nothing is left at the desk
  local sum = my.chips
  if sum > 0 then
    local ok, reason = false, nil
    if sum <= 5000 then ok, reason = vh.cash_add(sum, "Chips paid out") end
    if not ok then ok, reason = vh.bank_add(sum, "Chips paid out") end
    if not ok then log("not paid out: %s", reason) return false, reason end
  elseif my.bought == 0 then return true end
  local result = sum - my.bought
  won = won + result
  if math.min(sum, my.bought) > 0 then vh.emit("untaxed", {amount = math.min(sum, my.bought), what = "chips"}) end
  if result > 0 then vh.emit("income", {from = ID, what = "Casino night", sum = result, kind = "prize"})
  elseif result < 0 then vh.emit("expense", {from = ID, what = "Casino night", sum = -result, kind = "fun", free = true}) end
  log("paid out %d for %d bought", sum, my.bought)
  my.chips, my.bought = 0, 0
  save()
  vh.note{kind = "receipt", title = "Casino night", text = result > 0 and "You go home with more than you came with." or result < 0 and "The house thanks you." or "You go home as you came.", amount = (result < 0 and "-$" or "$") .. math.abs(result), seconds = 10}
  return true
end

-- The game may take a booking and not carry it out after all: the wallet was full by then, or the player said no to the question about
-- the save. The account book of the menu tells that with an entry "did not go through" (in testing). Chips that were paid out and never
-- arrived lie at the desk again and are tried again; chips for money that was never taken go back.
vh.on("ledger_new", function(_, v)
  local sum = type(v) == "table" and v.mod == ID and v.why == "did not go through" and (v.pot == "cash" or v.pot == "bank") and math.tointeger(tonumber(v.sum))
  if not sum or sum == 0 or not my then return end
  if sum < 0 then
    my.chips, my.bought = my.chips - sum, my.bought - sum      -- as many bought as there are: the visit was told to Economy already
    log("a payout of %d did not go through, the chips lie at the desk again", -sum)
  elseif vh.ticks() - boughtAt < 60000 then
    local back = math.min(sum, my.chips, my.bought)
    my.chips, my.bought = my.chips - back, my.bought - back
    vh.emit("untaxed", {amount = back, what = "chips"})
    log("%d for chips were never taken, %d chips go back", sum, back)
  else return end
  save()
end)

-- ---------------------------------------------------------------------------------------------------- the tables
local screen, spoken, talkedAt = nil, nil, 0
local function speak(kind) local list = PEOPLE.dealer[kind]; spoken = type(list) == "table" and list[math.random(#list)] or list end
function refresh() if screen then vh.screen_refresh(screen) end end
local shoe, lastHand, advice = nil, nil, nil
local V                                           -- views.lua
local function showCards(t, seen) local times, all = V.cardTimes(t, seen); play(all + (t.phase == "over" and 200 or 0), {times = times, over = all, fresh = not seen}) end
local function handOver(quiet)
  local t = my.hand
  my.hand, lastHand, advice = nil, t, nil
  shoe = t.shoe
  get(t.back)
  record("cards", C.staked(t), t.back, t.hands[1].how == "blackjack" and "Blackjack" or nil)
  local how = #t.hands == 1 and t.hands[1].how or t.back > C.staked(t) and "won" or t.back == C.staked(t) and "push" or "lost"
  if not quiet then speak(how) end
  if book.lost <= -HOUSE then speak("closed") end
  save()
end
local function deal(stake)
  if my.hand then return false, "A hand is open" end
  local no = why(stake)
  if no then return false, no end
  hold() put(stake)
  local tab, others = V.TABLES[P.table or 1], {}
  for i = 1, tab.others do others[i] = tab.stakes[math.random(#tab.stakes)] end
  my.hand = C.deal(shoe, stake, others)
  my.hand.seed = math.random(1000)
  spoken = my.hand.fresh and "New cards. I shuffle six packs." or nil
  showCards(my.hand)
  if my.hand.phase == "over" then handOver() else save() end
end
local function act(what)
  local t = my.hand
  if not t or not C.can(t, what) then return false, "Not now" end
  local seen = V.cardsSeen(t)
  hold()
  if what == "double" or what == "split" then
    local stake = t.hands[t.at].stake
    local no = why(stake)
    if no then return false, no end
    put(stake)
  end
  spoken, advice = nil, nil
  C.act(t, what)
  showCards(t, seen)
  if t.phase == "over" then handOver() else save() end
end
local function insure(yes)
  local t = my.hand
  if not t or t.phase ~= "insure" then return false, "Not now" end
  local half, seen = t.stake // 2, V.cardsSeen(t)
  hold()
  if yes then local no = why(half); if no then return false, no end put(half) end
  C.insure(t, yes and half or 0)
  spoken = t.phase == "play" and "No blackjack here. We go on." or nil
  showCards(t, seen)
  if t.phase == "over" then handOver() else save() end
end
local function finishHand()                       -- whoever gets up stands
  local t = my.hand
  if not t then return end
  if t.phase == "insure" then C.insure(t, 0) end
  while t.phase == "play" do C.act(t, "stand") end
  handOver(true)
  log("the open hand was ended by standing")
end
local bets, chip, rolling, numbers = {}, 5, nil, {}      -- roulette: id -> stake; the chip in the hand; {number, back, at}; the last ones
local lastBets, lastSpin, turn, turnFrom = nil, nil, 0, 0      -- what lay there last time; what it brought; how the wheel stands
local function onTable() local s = 0; for _, v in pairs(bets) do s = s + v end return s end
local function lay(id)
  if rolling then return false, "The ball is rolling" end
  local all = onTable() + chip
  local no = why(all) or all > MOST_TABLE and "No more than $" .. MOST_TABLE .. " a spin" or C.BET[id].number and (bets[id] or 0) + chip > MOST_NUMBER and "No more than $" .. MOST_NUMBER .. " on a number" or nil
  if no then return false, no end
  bets[id] = (bets[id] or 0) + chip
  if lastSpin then lastSpin = nil calm() end
end
local function reveal()
  if not rolling then return end
  local r = rolling
  rolling = nil
  hold() get(r.back)
  lastSpin = r
  record("wheel", r.all, r.back)
  my.owed = nil
  table.insert(numbers, 1, r.number)
  numbers[9] = nil
  spoken = string.format("%d, %s.", r.number, C.colour(r.number))
  if book.lost <= -HOUSE then speak("closed") end
  save()
end
local function spin()
  local all = onTable()
  if all == 0 or rolling then return false, "Nothing lies on the table" end
  local no = why(all)
  if no then return false, no end
  hold() put(all)
  local number = C.spin()
  lastBets, lastSpin = bets, nil
  turnFrom, turn = turn % 360, turn % 360 + 360 * 2 + math.random(360)
  rolling = {number = number, back = C.payout(bets, number), all = all, won = {}}
  play(5300)
  my.owed = rolling.back                          -- the number is drawn: a load or the end of the mod changes nothing about it
  bets, spoken = {}, "No more bets."
  save()
  local mine = rolling
  vh.after(math.max(60, math.floor(5100 * pace())), function() if rolling == mine then reveal() refresh() end end)
end
local function sameBets()
  if rolling or not lastBets then return false, "There is no last time" end
  local all = 0
  for _, v in pairs(lastBets) do all = all + v end
  local no = why(all)
  if no then return false, no end
  bets = {}
  for k, v in pairs(lastBets) do bets[k] = v end
  if lastSpin then lastSpin = nil calm() end
end
local function wheelNow()
  local r = rolling or lastSpin
  return {number = r and r.number, turn = turn, from = turnFrom, numbers = numbers, bets = rolling and lastBets or bets, all = rolling and rolling.all or onTable(), chip = chip, again = lastBets ~= nil, last = r}
end
local function skip()                             -- who does not want to watch
  if rolling then reveal() end
  local was = anim.page
  calm(false) anim.page = was
end

-- ---------------------------------------------------------------------------------------------------- the guests
local function scene(g)                           -- today's scene of this guest, or nil and why
  local k = my.guests[g.id] or {n = 0, v = 0, marks = {}}
  if k.gone then return nil, k.said end
  if k.day == night() then return nil, k.said end
  return g.scenes[k.n + 1], k.n >= #g.scenes and (k.said or "") or nil
end
local function answer(g, o)
  local k = my.guests[g.id] or {n = 0, v = 0}
  if o.cost then
    local sum = S.cost(o.cost)
    local ok, reason = vh.cash_take(sum, g.name)
    if not ok then return false, reason or "Not enough money" end
    vh.emit("expense", {from = ID, what = g.name, sum = sum, kind = "fun"})
    if o.mark == "lent" then k.lent = sum end
  end
  k.n, k.v, k.day, k.said = k.n + 1, k.v + (o.v or 0), night(), o.reply
  if o.mark then my.marks = my.marks or {}; my.marks[o.mark] = true end
  if o.deed then S.deed("guest", {points = o.deed}) end
  if o.diary then vh.emit("diary_line", {from = ID, text = o.diary}) end
  if o.gone then k.gone = true end
  if o.back and k.lent then                       -- Otto pays his debts when the book is out
    if vh.cash_add(k.lent, g.name) or vh.bank_add(k.lent, g.name) then vh.emit("untaxed", {amount = k.lent, what = g.name}); k.said = o.reply .. " And here is your " .. money(k.lent) .. "."
    else                                          -- neither the wallet nor the account takes it now: he leaves it at the desk, where it is tried again
      my.chips, my.bought = my.chips + k.lent, my.bought + k.lent      -- as many bought as there are: it is no win and no loss of this visit
      k.said = o.reply .. " And he leaves your " .. money(k.lent) .. " at the desk, in chips."
    end
    k.lent = nil
  end
  my.guests[g.id] = k
  save()
  log("%s, evening %d: %s", g.id, k.n, o.text)
end

-- ---------------------------------------------------------------------------------------------------- the pages of the screen
local function head(title, sub)                    -- a page to read: no stage, a list
  local p = V.leaf("", title, sub)
  p.person = {name = PEOPLE.dealer.name, says = PEOPLE.dealer.hello[S.day() % 3 + 1]}
  return p
end
local VIEW = {}
VIEW[""] = function() return V.lobby() end
VIEW.lobby = VIEW[""]
VIEW.cards = function() return V.cards() end
VIEW.wheel = function() return V.wheel() end
VIEW.slots = function() return V.slots() end
VIEW.poker = function() return V.poker() end
VIEW.games = function() return V.games() end
VIEW.desk = function()
  local p = head("Cash desk", "In your wallet: " .. money(vh.cash() or 0))
  p[#p + 1] = {kind = "section", text = "Buy chips"}
  for _, sum in ipairs({20, 50, 100, 200, 500, 1000}) do
    p[#p + 1] = {text = "Chips for " .. money(sum), on = function() return buy(sum) end,
      why = sum + my.chips > left() and "Your limit for today" or my.chips + sum > MOST_CHIPS and "Play these first" or (vh.cash() or 0) < sum and "Not enough money" or nil}
  end
  p[#p + 1] = {kind = "section", text = "Give them back"}
  p[#p + 1] = {kind = "button", text = "Pay out " .. money(my.chips), why = my.chips == 0 and "You have no chips" or (my.hand or rolling or P.open()) and "Not while a game runs" or nil,
    on = function() local ok, no = cashOut(); if not ok then return false, no end end}
  p[#p + 1] = {kind = "text", text = "Lost today: " .. money(math.max(0, book.lost)) .. " of " .. money(rule.limit) .. ". The limit is set on the page of this part in the menu."}
  return p
end
VIEW.odds = function()
  local p = head("The odds", "The same for everybody, every day")
  for _, line in ipairs({"Roulette keeps $2.70 of every $100 you stake, on every bet alike. There is one zero, and that is all it needs.",
    "The machines keep between $4 and $6 of $100. Neon 777 keeps the least and pays the rarest. Every stop is as likely as any other.",
    "Hold'em is played against the guests. They know their own cards and the table, nothing else. The house takes 5 % of a pot after the flop.",
    "Video poker keeps about $4 of $100 when you play well. Dice $5.60, the coin $2.50, a step of the ladder $4, the scratch card $3, the wheel of fortune $5.",
    "Blackjack keeps about 50 cents of $100 when you play by the book, and two or three dollars when you play by feeling.",
    "Insurance keeps about $7 of $100. Dana offers it because she has to.",
    "A red number after seven black ones is as likely as before. The ball has no memory.",
    "Every card and every number is drawn by chance. Nothing is weighed for you or against you.",
    "This is the game's money. If playing for real money ever stops being fun, talk to somebody about it. It helps, and it costs nothing."}) do p[#p + 1] = {kind = "text", text = line} end
  return p
end
VIEW.stats = function()
  local p, st = head("Your numbers", "Level " .. level().n .. ": " .. level().name), my.stats
  p.person = nil
  p[#p + 1] = {kind = "section", text = "All visits"}
  p[#p + 1] = {text = "Won and lost, all in all", right = money(st.net), tone = st.net > 0 and "good" or st.net < 0 and "bad" or nil}
  p[#p + 1] = {text = "Rounds", right = tostring(st.rounds)}
  p[#p + 1] = {text = "Longest streak", right = tostring(st.best)}
  p[#p + 1] = {text = "Most in one round", right = money(st.most)}
  p[#p + 1] = {kind = "section", text = "By game"}
  local list = {}
  for k, name in pairs(GAMES) do local g = st.games[k]; if type(g) == "table" then list[#list + 1] = {name = name, n = g.n, net = g.net} end end
  table.sort(list, function(a, b) return a.n > b.n or a.n == b.n and a.name < b.name end)
  for _, g in ipairs(list) do p[#p + 1] = {text = g.name, sub = g.n .. (g.n == 1 and " round played" or " rounds played"), right = money(g.net), tone = g.net > 0 and "good" or g.net < 0 and "bad" or nil} end
  if #list == 0 then p[#p + 1] = {kind = "text", text = "You have not played yet."} end
  p[#p + 1] = {kind = "section", text = "Done"}
  for _, m in ipairs(MARKS) do p[#p + 1] = {text = m[2], sub = m[3], right = st.marks[m[1]] and "done" or "open", tone = st.marks[m[1]] and "good" or "quiet"} end
  return p
end
VIEW.messages = function()
  local p = head("Messages", "What the house has to tell you")
  for _, n in ipairs(my.stats.notes) do if type(n) == "table" then local ago = night() - (tonumber(n.night) or 0); p[#p + 1] = {text = tostring(n.title), sub = tostring(n.text), right = ago <= 0 and "tonight" or ago == 1 and "last night" or ago .. " nights ago"} end end
  if #my.stats.notes == 0 then p[#p + 1] = {kind = "text", text = "Nothing yet. The house is patient."} end
  return p
end
local BACKS = {{"Mint", 0x0F5A52}, {"Red", 0x8E1B2D}, {"Blue", 0x1D3F87}, {"Violet", 0x55307F}, {"Black", 0x1C242B}}
local function dress() D.back = BACKS[look.back][2] end
dress()
VIEW.look = function()
  local p, most = head("Look and speed", "Each level brings a new colour"), level().n
  p.person = nil
  local function step(text, key, list, top, sub)
    p[#p + 1] = {kind = "step", text = text, sub = sub, right = list[look[key]], on = function(by)
      look[key] = (look[key] - 1 + (by == -1 and -1 or 1)) % top + 1
      vh.store.set("cfg.look", look) dress()
    end}
  end
  local felts, backs = {}, {}
  for i, f in ipairs(D.FELTS) do felts[i], backs[i] = f[1], BACKS[i][1] end
  step("Speed", "speed", {"As at a table", "Quick", "Nothing moves"}, 3, "How long cards, wheels and reels take")
  step("The felt", "felt", felts, most, "Its colour")
  step("The cards", "back", backs, most, "The colour of their backs")
  return p
end
local function guestPage(g)
  local p = V.leaf("", g.name, g.sub)
  local s, said = scene(g)
  p.person = {name = g.name, says = s and s.text or said or "Not today."}
  for _, o in ipairs(s and s.options or {}) do
    p[#p + 1] = {text = o.text, right = o.cost and money(S.cost(o.cost)) or nil, why = o.cost and (vh.cash() or 0) < S.cost(o.cost) and "Not enough money" or nil, on = function() return answer(g, o) end}
  end
  if not s then p[#p + 1] = {kind = "text", text = my.guests[g.id] and my.guests[g.id].n >= #g.scenes and "There is nothing more to say, and it is said well." or "Tomorrow, maybe."} end
  return p
end
local sitting = nil                               -- since when, in ms
local function view(path)
  today()
  if sitting and cfg.pause and vh.ticks() - talkedAt > 20 * 60000 then talkedAt = vh.ticks(); speak("late") end
  if path == "lobby" then path = "" end
  if anim.page ~= path then here = path calm() end
  here = path
  local small = path:match("^games/(%w+)$")
  if small and V.GAME[small] then return V.GAME[small]() end
  local id = path:match("^guest/(%w+)$")
  if id then for _, g in ipairs(PEOPLE.guests) do if g.id == id then return guestPage(g) end end end
  return (VIEW[path] or VIEW[""])()
end
-- Out of the door at night with a lot of money: the doorman offers you a cab. On foot somebody may have seen it ("rich_walk", Street life).
local homes, homesAt, door = {}, -1e9, nil
vh.on("places", function(_, v) if type(v) == "table" and type(v.list) == "table" and v.from == "Homes" then homes, homesAt = v.list, vh.ticks() end end)
local function wayHome()
  local sum, hour, me = won, S.hour(), S.me()
  if sum < 500 or not (hour >= 20 or hour < 6) or not cfg.way or not me then return end
  vh.emit("places_ask", {})
  vh.after(2500, function()
    me = S.me()
    if sitting or not me or not S.free() or S.car(me) or door then return end
    local here, goal = S.pos(me), nil
    for _, h in ipairs(vh.ticks() - homesAt < 60000 and homes or {}) do
      if type(h) == "table" and tonumber(h.x) and tonumber(h.y) and not tostring(h.name):find("^For sale") and (not goal or S.far(h, here) < S.far(goal, here)) then goal = h end
    end
    local options, cab = {}, goal and vh.better ~= nil and vh.better.running("rides") == true
    if cab then options[1] = {id = "cab", text = "Call me a cab", right = tostring(goal.name)} end
    options[#options + 1] = {id = "walk", text = "I'll walk. I like the air"}
    door = vh.decide{title = "The doorman", text = "A good evening, I hear. Half the street hears it, too.", options = options, confirm = "Choose", seconds = 20, on_answer = function(id)
      door = nil
      if id == "cab" then vh.emit("ride_ask", {name = goal.name, x = goal.x, y = goal.y, z = tonumber(goal.z) or here.z})
      else vh.emit("rich_walk", {from = ID, sum = sum}) end
      log("won %d, the way home: %s", sum, tostring(id))
    end}
  end)
  if sum >= 1000 then S.news("Somebody walked out of the casino with a bag full of money last night", {kind = "people"}) end
end
local function leave(reason)                      -- everything that lies on the table is settled, and the chips are paid out
  sitting = nil
  reveal()
  finishHand()
  P.settle(reason == "closed")
  bets, lastSpin, lastHand = {}, nil, nil
  G.calm()
  cashOut()
  if my.chips > 0 then say("your chips stay at the desk. They are paid out as soon as it works") end
  log("left: %s", reason)
  wayHome()
end
-- Once a night the house puts ten dollars in chips into your hand. They count like a win.
local function gift() if my.gift == night() then return "You had it tonight" elseif isShut() then return "You asked not to play" end end
local function takeGift()
  local no = gift()
  if no then return false, no end
  my.gift = night()
  my.chips = my.chips + 10
  post("gift", "On the house", "Ten dollars in chips")
  save()
end
G = {R = R, my = function() return my end, stats = function() return my.stats end, level = level, look = look, money = money, day = function() return S.day() end,
  why = why, put = put, get = get, left = left, lost = function() return book.lost end, limit = function() return rule.limit end, save = save, record = record,
  play = play, hold = hold, busy = busy, skip = skip, calm = calm, anim = function() return anim end, shown = function() return busy() and anim.was or numbersNow() end,
  spoken = function() return spoken or PEOPLE.dealer.hello[S.day() % 3 + 1] end, gift = gift, takeGift = takeGift, isShut = isShut, shutFor = function() return rule.shut and rule.shut - today() or 0 end,
  shut = function(days) shutDoor(days) spoken = days == 1 and "Good night. The lights stay on without you." or "I write it down. See you in a week, or not." end,
  guestNew = function(g) return scene(g) ~= nil end, lastHand = function() return lastHand end, forgetHand = function() lastHand = nil calm() end, deal = function(sum) return deal(sum) end, act = function(what) return act(what) end, insure = function(yes) return insure(yes) end,
  askBook = function() advice = C.advise(my.hand); spoken = ({hit = "The book takes another card.", stand = "The book stands.", double = "The book doubles. The book has more money than you.", split = "The book splits them."})[advice] end,
  wheel = wheelNow, lay = function(id) return lay(id) end, setChip = function(sum) chip = sum end, clearBets = function() bets = {} end, sameBets = sameBets, spin = function() return spin() end}
P = load(vh.read_file("play.lua"), "=play")()(G)
V = load(vh.read_file("views.lua"), "=views")()(G, D, P, C, R, PEOPLE)
if vh.has("screen") then
  screen = vh.screen{id = "house", name = "Casino night", look = "hall", icon = "card", colour = 0x8E5BD6, view = view, on_close = leave}
end

-- ---------------------------------------------------------------------------------------------------- the door
local places = {}
for line in (vh.read_file("places.txt") or ""):gmatch("[^\r\n]+") do
  local x, y, z, name = line:match("^%a+|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(.+)$")
  if x then places[#places + 1] = {x = tonumber(x) + 0.0, y = tonumber(y) + 0.0, z = tonumber(z) + 0.0, name = name} end
end
-- Do you stand at a building? The points on the map were set by people, most on the roof of the house: 45 m around one was half the
-- block. So near the point, and a wall within REACH metres of you (2026-12-30).
local function atWall(p, reach)
  if not vh.has("ray") then return true end
  for i = 0, 7 do
    local x, y = math.cos(i * math.pi / 4) * reach, math.sin(i * math.pi / 4) * reach
    local hit = vh.ray({x = p.x, y = p.y, z = p.z + 0.3}, {x = p.x + x, y = p.y + y, z = p.z + 0.3}, {what = "world"})
    if hit and math.abs(hit.nz or 0) < 0.5 then return true end
  end
  return false
end
local function isOpen() local h = S.hour(); return not cfg.hours or my.marks and my.marks.owner or h >= 18 or h < 4 end
local function noEntry()                          -- why the door stays shut, or nil
  if not screen then return "this version of VINCO has no screens yet" end
  if vh.has("mission") and vh.mission() ~= false then return "not during a mission. Come back afterwards" end
  if isShut() then local d = rule.shut - today(); return d == 1 and "you asked not to play. The door opens again tomorrow" or string.format("you asked not to play. The door opens again in %d days", d) end
  if not isOpen() then return "open from 18:00 to 4:00" end
end
local function enter()
  local no = noEntry()
  if not no then
    spoken = nil
    local ok, reason = vh.screen_open(screen, "")
    if ok then won = 0 sitting, talkedAt = vh.ticks(), vh.ticks() my.visits = (my.visits or 0) + 1 save() log("in, visit %d", my.visits) return true end
    no = reason or "not now"
  end
  say(no)
  return false
end
local prompt, stillAt, toldAt = nil, nil, -1e9
local function noPrompt() if prompt then vh.note_close(prompt); prompt = nil end end
vh.every(500, function()
  local me = S.me()
  if not me or vh.paused() then return end
  if not sitting and (my.hand or my.owed or P.open()) then    -- a load or the end of the mod came in between
    if my.owed then get(my.owed); my.owed = nil; save() end
    finishHand()
    P.settle(false)
  end
  if not sitting and my.chips > 0 and vh.ticks() - toldAt > 60000 then toldAt = vh.ticks(); cashOut() end
  if not cfg.prompts or sitting or not S.free() or S.car(me) then stillAt = nil return noPrompt() end
  local p, near = S.pos(me), nil
  for _, s in ipairs(places) do if S.far(p, s) < 45 and math.abs(p.z - s.z) < 25 then near = s end end
  if not near or (vh.native("ENTITY::GET_ENTITY_SPEED", me) or 0) > 0.6 then stillAt = nil return noPrompt() end
  stillAt = stillAt or vh.ticks()
  if prompt or vh.ticks() - stillAt < 800 then return end
  if not atWall(p, 5) then stillAt = vh.ticks() + 700 return end      -- asked again in a while
  local shut = noEntry()
  prompt = vh.prompt{text = shut and "Casino: closed" or "Go into the casino", at = p, radius = 3.5, on_use = function() noPrompt() enter() end}
end)

-- ---------------------------------------------------------------------------------------------------- the page in the menu
page:section("Tonight")
page:status("Limit for today", function() today() return money(rule.limit) .. (rule.want and ", from tomorrow " .. money(rule.want) or "") end)
page:status("Lost today", function() today() return book.lost > 0 and money(book.lost) or "nothing" end)
page:status("The door", function() return noEntry() or "open" end)
page:action("Collect your chips", function() if sitting then say("you are at the table") elseif my.chips == 0 then say("no chips of yours lie at the desk") elseif not cashOut() then say("it does not work now. It is tried again by itself") end end)
page:section("The most you can lose in a day")
for _, sum in ipairs(LIMITS) do page:action(money(sum) .. " a day", function() if sitting then say("not while you play") else setLimit(sum) end end) end
page:info("Both of you together, in a day of the game, counted from noon to noon. Lower counts at once, higher from tomorrow on.")
page:action("Stop for seven days", function()
  vh.decide{title = "Seven days without games?", text = "The door stays shut for both of you. Nobody can open it earlier.", confirm = "Shut the door", cancel = "Leave it", on_answer = function(a) if a == "yes" then shutDoor(7); say("the door is shut for seven days") end end}
end)
page:section("Settings")
cfg = page:settings({
  {id = "prompts", label = "Show the key at the door", default = true, help = "When you stand still in front of one of the three casinos of the map."},
  {id = "hours", label = "Opening hours", default = true, help = "18:00 to 4:00. Off: always open."},
  {id = "way", label = "The way home after a big win", default = true, help = "At night the doorman offers you a cab. On foot somebody may be waiting for you (Street life)."},
  {id = "pause", label = "Remind me of the time", default = true, help = "Dana says something after 20 real minutes at the table."},
})
whose.turn(function()                       -- the other one: what lies on the table belongs to the first
  reveal() finishHand()                           -- into their chips; they are paid out when they are played again
  fetch()
  if sitting and screen then vh.screen_close(screen) end
end)
vh.on("save_loaded", function()
  if door then vh.note_close(door) end
  sitting, bets, rolling, lastHand, shoe, door, won = nil, {}, nil, nil, nil, nil, 0
  noPrompt() fetch()
end)
-- Switched off at the table: the chips are paid out. But this also runs when the menu ends every mod after a load, to start it with the
-- store of that save, and the chips of the game before the load are not owed to that save. The menu says which it is. One from before
-- 2026-12-26 does not: there nothing is paid for half a minute after a new body, the chips stay at the desk and are paid out when the
-- part runs again.
local spawnedAt = -1e9
vh.on("player_spawned", function() spawnedAt = vh.ticks() noPrompt() end)
local function ended(why)
  noPrompt()
  if why == "load" or why == "undo" or why == "fresh" then return end      -- another save: its chips are in its own store
  reveal() finishHand()
  if sitting and (why ~= nil or vh.ticks() - spawnedAt >= 30000) then cashOut() end
end
vh.on_stop(function(why) ended(why) end)
