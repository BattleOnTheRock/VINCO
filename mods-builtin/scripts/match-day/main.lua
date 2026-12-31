-- Match day: an invented football league at the four stadiums of the map. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing: not seen in the game yet.
--   league.lua    clubs, rounds, results, table and chances; tests/match_day_test.lua proves them
--   the day       Wednesday 19:00 and Saturday 15:00, the hours City rhythm knows. "match_day" says where, so that its streets fill there
--   the match     runs with the clock of the game: 105 minutes, 3.5 real ones. With a ticket the score stands at the top while you are near
--   the stand     a screen: your neighbour, the other two matches, half time with a bet among friends, somebody on the fence
--   your club     of the one who is played. People in the street talk about it; three matches make a member; the members vote for next season
--   grounds.txt   the four stadiums
-- Results follow from one number in the store: a load or a day that was slept through changes none.
-- Heard: "night_friends", "save_loaded", "storm_state", "date_ask". Sent: "match_day", "night_ask", "storm_ask", "fed", "calm", "income", "expense", "untaxed", "deed", "news", "web_site".
-- A storm: the gates stay shut and the ticket is paid back, what was paid for it; money that is refused waits and is tried again. A ticket that
-- was paid back is none. Nobody says for two days of the game that the storm is over: it is.

local ID = "match-day"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local L = load(vh.read_file("league.lua"), "=league")()()
local cfg = {talk = true, fans = true, news = true, dates = true}
local page = vh.page("Match day")
local fill
local function log(...) vh.log("match-day: " .. string.format(...)) end
local function say(text) vh.notify("Match day: " .. text) end
local function n(name, ...) return vh.native(name, ...) end
local function money(v) return "$" .. math.floor(v + 0.5) end
local NEAR, GATE = 450, 90                       -- metres from the middle of the ground: you are there; the gate

local GROUND = {}
for line in (vh.read_file("grounds.txt") or ""):gmatch("[^\r\n]+") do
  local x, y, z, name = line:match("^stadium|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(.+)$")
  if x then GROUND[name] = {x = tonumber(x) + 0.0, y = tonumber(y) + 0.0, z = tonumber(z) + 0.0, name = name} end
end

-- ---------------------------------------------------------------------------------------------------- what is kept
local my, owner, league, dirty                    -- my: of the one who is played; league: {salt, extra, told}, the same for both
local function weekday() return math.tointeger(n("CLOCK::GET_CLOCK_DAY_OF_WEEK")) or 1 end
local function fetch()
  owner = whose.now()
  my = whose.get("my", function() return {} end)
  if type(my) ~= "table" then my = {} end
  my.visits, my.love = tonumber(my.visits) or 0, tonumber(my.love) or 0
  if my.club and not L.TEAMS[my.club] then my.club = nil end
  league = vh.store.get("league", nil)
  if type(league) ~= "table" or math.type(league.salt) ~= "integer" then league = {salt = math.random(1, 2000000000), told = select(3, L.last(S.day(), weekday()))}; vh.store.set("league", league) end      -- told: nobody reads old results on the first day
  league.extra = type(league.extra) == "table" and league.extra or {}
  dirty = true
end
local function save() whose.set("my", my, owner) vh.store.set("league", league) dirty = true end
fetch()
local function clock() return S.minute() % 1440 end
local function name(i) return L.TEAMS[i].name end
local function game(season, round, i) return L.game(league.salt, season, round, i, league.extra) end
local function mainOf(round, index)               -- the match it is about: your club's, else one after the other
  for i, g in ipairs(L.games(round)) do if my.club and (g[1] == my.club or g[2] == my.club) then return i end end
  return index % 3 + 1
end
local kept                                        -- of this day and this club: worked out once
local function today()
  local d, w = S.day(), weekday()
  local key = d .. "/" .. w .. "/" .. tostring(my.club) .. "/" .. league.salt
  if kept and kept.key == key then return kept.season and kept or nil end
  kept = {key = key}
  local season, round, index = L.when(d, w)
  if not season then return nil end
  local i = mainOf(round, index)
  kept.season, kept.round, kept.index, kept.i, kept.from, kept.day = season, round, index, i, w == 3 and 19 or 15, d
  kept.game = game(season, round, i)
  kept.at = GROUND[L.TEAMS[kept.game.home].ground]
  return kept.at and kept or nil
end
local function live(t) return L.minute(clock() - t.from * 60) end      -- minute, and what it is
local function result(g, minute) local h, a = L.score(g, minute); return name(g.home) .. " " .. h .. ", " .. name(g.away) .. " " .. a end
local function there(t, r) local me = S.me(); return me and S.far(S.pos(me), t.at) <= r end
local function busy() return vh.has("mission") and vh.mission() == true end

-- ---------------------------------------------------------------------------------------------------- the ticket
local TICKETS = {{id = "stand", text = "Standing, in the noise", cost = 20}, {id = "seat", text = "A seat, with a cushion", cost = 45}, {id = "box", text = "The box, with people in jackets", cost = 150}}
local function price(k) return S.cost(k.cost * (my.club and league.dear and league.dear[tostring(my.club)] and 1.5 or 1)) end
local function has(t) return my.ticket and my.ticket.index == t.index and not my.ticket.back end      -- one that was paid back is none
local storm, stormAt, shut = false, 0, nil       -- while one blows they play without anybody in the stands, and tickets are paid back; shut: the match the city has heard it of
local function buy(id)
  local t = today()
  if not t or has(t) or busy() then return false end
  for _, k in ipairs(TICKETS) do
    if k.id == id then
      local sum = price(k) // 1
      local ok, why = vh.cash_take(sum)
      if not ok then say(why or "not enough money") return false end
      vh.emit("expense", {from = ID, what = "a match ticket", sum = sum, kind = "fun"})
      my.ticket = {index = t.index, id = id, stayed = 0, paid = sum}
      save()
      log("ticket %s for round %d", id, t.round)
      vh.note{kind = "receipt", title = "Match day", text = name(t.game.home) .. " against " .. name(t.game.away), amount = "-" .. money(sum), seconds = 8}
      return true
    end
  end
end
local function askTicket()
  local t = today()
  if not t then return say("no match today") end
  if storm then return say("they play behind closed gates. The storm") end
  local options = {}
  for i, k in ipairs(TICKETS) do options[i] = {id = k.id, text = k.text, right = money(price(k)), why = (vh.cash() or 0) < price(k) and "Not enough money" or nil} end
  vh.decide{title = name(t.game.home) .. " against " .. name(t.game.away), text = t.at.name .. ", " .. t.from .. ":00", options = options, on_answer = function(id) if id then buy(id) end end}
end

-- ---------------------------------------------------------------------------------------------------- the stand
-- SCENES: from which minute, what the neighbour says and what you can do. Each once a match. again: said by the same person later on
local NEIGHBOUR = {stand = {"Rosalind, with a drum", "If you do not shout, you stand in the wrong place!"}, seat = {"Mr Abernathy, season ticket since 1994", "I have seen worse. Not often, but I have."},
  box = {"A man with two phones", "Which ones are ours? The ones in the light shirts?"}}
local SCENES = {
  {id = "tease", from = 12, text = "Somebody in the colours of the others turns round: \"Do you always play like that, or only when people pay?\"", options = {
    {id = "laugh", text = "Only when you are looking", reply = "He laughs and offers you some of his nuts. For the rest of the half you suffer side by side.", love = 1, mark = "nuts"},
    {id = "loud", text = "Shout him down", reply = "Your row joins in. His row, too. Two stewards come and look at you, not at him.", love = 2, deed = -1},
    {id = "drink", text = "Buy him a lemonade", cost = 6, reply = "He does not know what to say. That was the plan.", love = 1, deed = 1, mark = "nuts"}}},
  {id = "fence", from = 67, text = "Somebody climbs the fence beside you, a flare in the hand. He is about twenty, and he is not thinking.", options = {
    {id = "hold", text = "Hold him by the jacket", reply = "He swears at you, then he sees the police behind the fence. \"Thanks\", he says very quietly.", love = 1, deed = 3},
    {id = "cheer", text = "Give him a leg up", reply = "The match is stopped for five minutes. The club pays a fine, and guess whose name stands on the camera.", love = -2, deed = -3, camera = true},
    {id = "look", text = "Look away", reply = "He gets to the penalty spot. There four stewards sit down on him.", love = 0}}},
}
local pals, screen, stake, spoken, sitting = {}, nil, 20, nil, false
vh.on("night_friends", function(_, v) if type(v) == "table" and type(v.list) == "table" then pals = v.list end end)
local function pal() local f = pals[1]; return type(f) == "table" and type(f.name) == "string" and f.name or "The row behind you" end
local function scene(t, minute)
  for _, s in ipairs(SCENES) do if minute >= s.from and minute < s.from + 23 and not (my.ticket.done and my.ticket.done[s.id]) then return s end end
end
local function act(s, o)
  if o.cost then
    local sum = S.cost(o.cost)
    local ok, why = vh.cash_take(sum)
    if not ok then return false, why or "Not enough money" end
    vh.emit("expense", {from = ID, what = "a lemonade", sum = sum, kind = "fun"})
  end
  my.ticket.done = my.ticket.done or {}
  my.ticket.done[s.id] = o.id
  my.love, spoken = my.love + o.love, o.reply
  if o.deed then S.deed("match", {points = o.deed, seen = o.camera and "camera" or "witness"}) end
  save()
  log("%s: %s", s.id, o.id)
end
local function odds(t) local h, a = L.score(t.game, 45); return {L.chances(t.game.lh, t.game.la, 45, h, a)} end
local PICK = {function(g) return name(g.home) end, function() return "Nobody, it stays even" end, function(g) return name(g.away) end}
local function bet(t, pick)
  local _, phase = live(t)
  if phase ~= "break" then return false, "Only at half time" end
  if my.bet then return false, "One bet is enough" end
  local p = odds(t)[pick]
  if p < 0.05 then return false, "Nobody holds against that" end
  local ok, why = vh.cash_take(stake)
  if not ok then return false, why or "Not enough money" end
  vh.emit("untaxed", {amount = stake, what = "a bet among friends"})
  my.bet = {season = t.season, round = t.round, i = t.i, index = t.index, day = t.day, pick = pick, stake = stake, pays = math.floor(stake * 0.95 / p + 0.5)}
  spoken = pal() .. ": \"It is on. And do not walk off before the end.\""
  save()
  log("a bet: %d on %d, pays %d", stake, pick, my.bet.pays)
end
local function settle()                           -- also days later: the result does not wait for anybody
  local b = my.bet
  if not b then return end
  my.bet = nil
  local g = game(b.season, b.round, b.i)
  local h, a = L.score(g)
  local won = (h > a and 1 or h == a and 2 or 3) == b.pick
  if won then
    local ok, why = vh.cash_add(math.min(5000, b.pays))
    if not ok then ok, why = vh.bank_add(math.min(5000, b.pays)) end      -- a full wallet
    if not ok then my.bet = b log("not paid yet: %s", why) return end
    vh.emit("untaxed", {amount = b.stake, what = "a bet among friends"})
    if b.pays > b.stake then vh.emit("income", {from = ID, what = "a bet among friends", sum = b.pays - b.stake, kind = "prize"}) end
  else vh.emit("expense", {from = ID, what = "a bet among friends", sum = b.stake, kind = "fun", free = true}) end
  vh.note{kind = "receipt", title = "The bet among friends", text = result(g) .. (won and ". You were right." or ". They were right."), amount = won and "+" .. money(b.pays) or "-" .. money(b.stake), seconds = 10}
  save()
end
local function view(path)
  local t = today()
  if not t or not has(t) then return {title = "Match day", {kind = "text", text = "The stadium is empty. Tomorrow somebody sweeps it."}} end
  local minute, phase = live(t)
  local who = NEIGHBOUR[my.ticket.id] or NEIGHBOUR.stand
  local p = {title = result(t.game, minute), sub = t.at.name .. ", round " .. t.round, right = phase == "before" and "from " .. t.from .. ":00" or phase == "break" and "Half time" or phase == "over" and "Full time" or minute .. "'", person = {name = who[1], says = spoken or who[2]}}
  if path == "bet" then
    p.person = {name = pal(), says = spoken or "Well? What do you say? Among friends, no more than fifty."}
    if my.bet then p[1] = {kind = "text", text = "Your " .. money(my.bet.stake) .. " lie on: " .. PICK[my.bet.pick](t.game) .. ". That would make " .. money(my.bet.pays) .. "."} return p end
    p[#p + 1] = {kind = "section", text = "How much"}
    for _, s in ipairs({10, 20, 50}) do p[#p + 1] = {kind = "button", text = money(s), right = s == stake and "chosen" or nil, on = function() stake = s end} end
    p[#p + 1] = {kind = "section", text = "Who wins"}
    for i, c in ipairs(odds(t)) do
      p[#p + 1] = {kind = "button", text = PICK[i](t.game), right = c >= 0.05 and "makes " .. money(stake * 0.95 / c) or nil, why = phase ~= "break" and "Only at half time" or c < 0.05 and "Nobody holds against that" or nil, on = function() return bet(t, i) end}
    end
    return p
  end
  local s = (phase == "first" or phase == "second") and scene(t, minute)
  if s then
    p[#p + 1] = {kind = "section", text = "Beside you"}
    p[#p + 1] = {kind = "text", text = s.text}
    for _, o in ipairs(s.options) do p[#p + 1] = {kind = "button", text = o.text, right = o.cost and money(S.cost(o.cost)) or nil, on = function() return act(s, o) end} end
  end
  p[#p + 1] = {kind = "section", text = "On the pitch"}
  local any = false
  for _, g in ipairs(t.game.goals) do if g[1] <= minute then any = true; p[#p + 1] = {text = "Goal for " .. name(g[2] == 1 and t.game.home or t.game.away), right = g[1] .. "'", tone = my.club == (g[2] == 1 and t.game.home or t.game.away) and "good" or nil} end end
  if not any then p[#p + 1] = {kind = "text", text = phase == "before" and "They are still warming up." or "No goal yet."} end
  p[#p + 1] = {kind = "section", text = "The others"}
  for i = 1, 3 do if i ~= t.i then p[#p + 1] = {kind = "text", text = result(game(t.season, t.round, i), minute)} end end
  if phase == "break" or my.bet then p[#p + 1] = {text = "A bet among friends", sub = my.bet and "It is on" or pal(), open = "bet", icon = "note"} end
  p[#p + 1] = {kind = "button", text = "A hot dog", right = money(S.cost(9)), why = my.ticket.ate and "One is enough" or nil, on = function()
    local ok, why = vh.cash_take(S.cost(9))
    if not ok then return false, why end
    vh.emit("expense", {from = ID, what = "a hot dog", sum = S.cost(9), kind = "food"})
    vh.emit("fed", {food = 0.35, kind = "snack", what = "a hot dog"})
    my.ticket.ate, spoken = true, "With mustard? In this heat? Respect."
    save()
  end}
  return p
end
if vh.has("screen") then screen = vh.screen{id = "stand", name = "Match day", look = "counter", icon = "note", colour = "green", view = view, on_close = function() sitting, spoken = false, nil end} end
local function watch()
  local t = today()
  if not t or not has(t) then return say("you need a ticket for today") end
  if not there(t, NEAR) then return say("go to the stadium first: " .. t.at.name) end
  if not screen then return say("this version of VINCO has no screens yet. The score stands at the top") end
  vh.emit("night_ask", {})
  local ok, why = vh.screen_open(screen, "")
  if ok then sitting = true else say(why or "not now") end
end

-- ---------------------------------------------------------------------------------------------------- after the match
local after                                      -- {at = ticks, spot, won, lost}: the crowd goes home, for five minutes
local last                                       -- what the others hear, said again when they ask
local function tellOver(just)
  if last and last.day == S.day() then vh.emit("match_over", {name = last.name, x = last.x, y = last.y, text = last.text, mine = last.mine, just = just or nil}) end
end
vh.on("talk_ready", function() tellOver() end)
local backAt = -1e9
local function shutGates()                        -- a storm on the day of a match: said once for each match, and the ticket goes back. Tried again while it is refused
  local t = storm and not busy() and today()
  if not t or select(2, live(t)) == "over" then return end
  if shut ~= t.index then
    shut = t.index
    if cfg.news then S.news("The match at " .. t.at.name .. " is played behind closed gates. Nobody comes in, and nobody gets out", {kind = "sport"}) end
  end
  if not has(t) or my.ticket.stayed >= 40 then return end      -- whoever saw less than that has not been to the match (over)
  backAt = vh.ticks()
  local sum = tonumber(my.ticket.paid)
  for _, k in ipairs(TICKETS) do if not sum and k.id == my.ticket.id then sum = price(k) // 1 end end      -- a ticket from before 0.2.1 does not say what it cost
  if not sum or sum <= 0 then return end
  if vh.cash_add(sum) or vh.bank_add(sum) then
    my.ticket.back = true
    vh.emit("untaxed", {amount = sum, what = "a ticket paid back"})
    vh.note{kind = "receipt", title = "Match day", text = "The gates stay shut in the storm. Your ticket is paid back", amount = "+" .. money(sum), seconds = 8}
    save()
  else log("the ticket is not paid back yet: neither the wallet nor the account takes $%d", sum) end
end
vh.on("storm_state", function(_, v)
  if type(v) ~= "table" then return end
  storm, stormAt = v.state == "on", S.minute()
  shutGates()
end)
vh.after(5000, function() vh.emit("storm_ask", {from = ID}) end)      -- switched on in the middle of a storm: Storm season says it again
local function over(t)                            -- once, when it is over
  my.over = t.index
  local g, h, a = t.game, L.score(t.game)
  local mine = my.club and (g.home == my.club or g.away == my.club)
  local won = mine and (g.home == my.club and h > a or g.away == my.club and a > h)
  if has(t) and my.ticket.stayed >= 40 then
    if mine then
      my.visits = my.visits + 1
      my.love = my.love + 2
      if my.visits == 3 then say("three matches: you are a member of " .. name(my.club) .. " now"); vh.emit("diary_line", {from = ID, text = "I am a member of " .. name(my.club) .. " now. With a card and everything"}) end
    end
    vh.emit("calm", {by = won and 0.12 or mine and h ~= a and -0.05 or 0.05})
    vh.note{kind = "info", title = "Full time", text = result(g) .. (won and ". The whole row falls on your neck." or mine and h ~= a and ". The way home is quiet." or "."), seconds = 12}
  end
  last = {day = S.day(), name = t.at.name, x = t.at.x, y = t.at.y, text = result(g), mine = won and "won" or mine and h ~= a and "lost" or mine and "drawn" or nil}
  local just = clock() - (t.from * 60 + 105) < 60 and not storm
  if just then after = {at = vh.ticks(), spot = t.at, won = won, lost = mine and h ~= a and not won} end
  tellOver(just)
  settle()
  save()
end
local function results(season, round, day)        -- once for the city
  local index = season * L.ROUNDS + round - 1
  if (league.told or -1) >= index then return end
  league.told = index
  local i = mainOf(round, index)
  if cfg.news then S.news(result(game(season, round, i)), {kind = "sport", area = S.area(GROUND[L.TEAMS[game(season, round, i).home].ground])}) end
  if round == L.ROUNDS then
    local best = L.table(league.salt, season, L.ROUNDS, league.extra)[1].n
    if cfg.news then S.news(name(best) .. " win the league", {kind = "sport", big = true}) end
    if best == my.club then vh.emit("diary_line", {from = ID, text = name(best) .. " have won the league. I have no voice left"}) end
  end
  save()
end
-- The members vote once a season, after the last round. More love, more people who follow you.
local VOTES = {{id = "soup", text = "Name the stand after a soup, take the money"}, {id = "youth", text = "Build a pitch for the children"}, {id = "coach", text = "A new coach, nobody knows her"}}
local function vote(id, season)
  local mine = my.love >= 12 or math.random() < 0.4 + my.love * 0.03
  if not mine then local others = {} for _, o in ipairs(VOTES) do if o.id ~= id then others[#others + 1] = o.id end end id = others[math.random(#others)] end
  local club, e = my.club, league.extra
  local function more(s, v) local k = s .. "/" .. club; e[k] = (tonumber(e[k]) or 0) + v end
  league.dear = league.dear or {}
  league.dear[tostring(club)] = nil
  local text
  if id == "soup" then more(season + 1, 0.14) league.dear[tostring(club)] = true text = "The soup pays for two new players. Tickets cost half as much again, and the drum has a label."
  elseif id == "youth" then more(season + 1, -0.03) more(season + 2, 0.12) more(season + 3, 0.08) text = "Nothing changes this season. But on Sundays there is shouting behind the stadium, two heads lower than usual."
  else local d = math.random() < 0.55 and 0.13 or -0.1 more(season + 1, d) text = "She lets them run until it is dark. Whether it helps, the next season will show." end
  my.voted = season
  vh.note{kind = "info", title = mine and "Your side has won the vote" or "The others were more", text = text, seconds = 14}
  if id == "youth" and mine then S.deed("match", {points = 2, seen = "witness"}) end
  log("vote after season %d: %s", season, id)
  save()
end
local function voteOpen()                         -- the season they vote about, or nil
  if not my.club or my.visits < 3 then return nil end
  local season, round = L.last(S.day() + 1, (weekday() + 1) % 7)
  local t = today()
  if t and select(2, live(t)) ~= "over" then season, round = L.last(S.day(), weekday()) end
  return round == L.ROUNDS and my.voted ~= season and season or nil
end
local function askVote()
  local season = voteOpen()
  if not season then return say("there is nothing to vote about") end
  vh.decide{title = "The members decide", text = "What do we do with next season? The older ones look at you.", options = VOTES, on_answer = function(id) if id and voteOpen() == season then vote(id, season) end end}
end
local function choose(i)
  if i == my.club then return end
  local season = L.next(S.day() - 1, (weekday() - 1) % 7)
  if my.club then
    my.love, my.visits = 0, 0
    my.turned = season                            -- people know it until the season is over
    say("people will talk about it")
  end
  my.club = i
  save()
  log("the club is %s", L.TEAMS[i].id)
end

local function pick(i)                            -- on the page: another club wipes what you have with yours, so it asks first
  local was = my.club
  if not was or was == i or my.visits == 0 and my.love == 0 then return choose(i) end
  vh.decide{title = "Change to " .. name(i) .. "?", text = "Your matches and your members' card with your old club are gone then, and people will talk about it until the season is over.", confirm = "Change club", cancel = "Leave it",
    on_answer = function(id) if id == "yes" and my.club == was then choose(i) end end}
end

-- ---------------------------------------------------------------------------------------------------- the street
local function talkLine()                         -- what somebody says about your club, and what you can answer
  local d, w = S.day(), weekday()
  local t, club = today(), name(my.club)
  local season, round = L.last(d, w)
  local answers = {{id = "yes", text = "We will see each other there"}, {id = "tip", text = "Who is strong this year?"}, {id = "no", text = "Another time"}}
  if my.turned == season then return "Weren't you for the others last month? Colours do not come out in the wash, you know.", {{id = "sorry", text = "People change"}, {id = "loud", text = "Better late than never"}, {id = "no", text = "Another time"}} end
  if t and select(2, live(t)) == "before" and (t.game.home == my.club or t.game.away == my.club) then return "Tonight, then! " .. name(t.game.home) .. " against " .. name(t.game.away) .. ". I have not slept. Have you slept?", answers end
  for i = 1, season and 3 or 0 do
    local g = game(season, round, i)
    if g.home == my.club or g.away == my.club then
      local h, a = L.score(g)
      local diff = g.home == my.club and h - a or a - h
      if diff > 0 then return club .. "! " .. h .. " to " .. a .. "! I hugged a policeman!", answers
      elseif diff < 0 then return h .. " to " .. a .. ". I do not want to talk about it. How could they stand like that at the back?", answers end
      return "Even again. " .. club .. " play as if they were paid by the draw.", answers
    end
  end
  return "You are with " .. club .. " too? Then you are used to waiting.", answers
end
local function meet(ped)
  S.called()
  S.borrow(ped, nil, 21000)
  local text, options = talkLine()
  vh.talk{ped = ped, name = "Passer-by", text = text, seconds = 20, options = options, on_answer = function(id)
    if id == "yes" or id == "sorry" then my.love = my.love + 1 vh.emit("calm", {by = 0.03}) say("they raise a thumb")
    elseif id == "loud" then my.love = my.love + 2 say("they have to laugh")
    elseif id == "tip" then
      local season = L.next(S.day() - 1, (weekday() - 1) % 7)
      local best, much
      for i = 1, #L.TEAMS do local s = L.strength(league.salt, season, i, league.extra); if i ~= my.club and (not much or s > much) then best, much = i, s end end
      vh.note{kind = "info", title = "Passer-by", text = "Watch out for " .. name(best) .. ". They run as if somebody had stolen something from them.", seconds = 10}
    end
    save()
    vh.after(1500, function() S.give(ped) end)
  end}
end
local isPolice = load(vh.read_file("police.lua"), "=police")()(vh)      -- by the model and by the group COP
local function someone(far)
  for _, p in ipairs(vh.nearby_people(far or 9, 16)) do
    local m = string.lower(vh.model_name(vh.model_key(p) or 0) or "")
    if S.alive(p) and n("PED::IS_PED_HUMAN", p) and not S.car(p) and not S.taken(p) and not isPolice(p) and not m:find("police") and not m:find("cop") and not m:find("^cs") and not (vh.has("story_person") and vh.story_person(p)) and (n("ENTITY::GET_ENTITY_SPEED", p) or 0) < 2 then return p end
  end
end
local fans, fansAt = {}, -1e9                     -- two of ours at the gate, one after the other, out of sight
local function clearFans(why) for i = #fans, 1, -1 do local q = fans[i]; fans[i] = nil; S.leave(q, why, "walk") end end
local function bringFans(t)
  if #fans >= 2 or vh.ticks() - fansAt < 6000 or S.room() == 0 then return end
  fansAt = vh.ticks()
  local r, deg = vh.road_near(t.at)
  if not r or S.far(r, t.at) > 200 then return end
  local at = S.beside(r, t.at, deg, 7)
  at.x = at.x + #fans * 1.6
  if S.seen(at) or S.far(S.pos(S.me()), at) > 110 then return end
  local model = S.passer(120)
  if not model then return end
  local q, why
  q, why = S.person{model = model, at = at, heading = math.atan(-(r.x - at.x), r.y - at.y), pose = #fans == 0 and "cheer" or "drink", name = "Supporter", text = "Talk to the supporter", gone = function(_, x) for i = #fans, 1, -1 do if fans[i] == x then table.remove(fans, i) end end end,
    on_use = function()
      local c = {L.chances(t.game.lh, t.game.la, 90, 0, 0)}
      vh.note{kind = "info", title = "Supporter", text = c[1] > 0.5 and name(t.game.home) .. " win this. My knee says so, and my knee was right in April." or c[3] > 0.4 and "I say it quietly: " .. name(t.game.away) .. ". Do not tell the drum." or "It could go either way. That is why I have not eaten.", seconds = 9}
    end}
  if q then fans[#fans + 1] = q else log("no supporter: %s", why) end
end

local cheerAt = 0
local function goingHome(me)                      -- after the whistle: around the stadium some cheer and some do not
  if vh.ticks() - after.at > 300000 then after = nil return end
  if vh.ticks() < cheerAt or not cfg.fans or not S.free() or S.far(S.pos(me), after.spot) > 250 then return end
  cheerAt = vh.ticks() + 9000
  local p = someone(25)
  if p and not S.car(me) then S.borrow(p, (after.won or not after.lost and math.random() < 0.5) and "cheer" or "arms", 8000) end
end

-- ---------------------------------------------------------------------------------------------------- the clock
local prompt, stillAt, told, walked, datedAt = nil, nil, -1e9, 0, nil
local function noPrompt() if prompt then vh.note_close(prompt); prompt = nil end end
local function dates()                            -- the next match of your club, for the planner
  if not (cfg.dates and my.club) then if datedAt then datedAt = nil S.undate("match") end return end
  local season, round, index, day, w = L.next(S.day(), weekday())
  local key = index .. "/" .. my.club
  if datedAt == key then return end
  datedAt = key
  local g = game(season, round, mainOf(round, index))
  S.date("match", name(g.home) .. " against " .. name(g.away), day, w == 3 and 19 or 15, GROUND[L.TEAMS[g.home].ground])
end
-- Do you stand at a building? The points on the map were set by people, most on the roof of the house: the ground is
-- 150 m wide. So near it, and a wall within REACH metres of you (2026-12-30).
local function atWall(p, reach)
  if not vh.has("ray") then return true end
  for i = 0, 7 do
    local x, y = math.cos(i * math.pi / 4) * reach, math.sin(i * math.pi / 4) * reach
    local hit = vh.ray({x = p.x, y = p.y, z = p.z + 0.3}, {x = p.x + x, y = p.y + y, z = p.z + 0.3}, {what = "world"})
    if hit and math.abs(hit.nz or 0) < 0.5 then return true end
  end
  return false
end
vh.every(1000, function()
  if dirty then dirty = false fill() end
  local me = S.me()
  if not me or vh.paused() then return end
  local t, now = today(), vh.ticks()
  local minute, phase
  if t then minute, phase = live(t) end
  if my.bet and (not t or t.index ~= my.bet.index or phase == "over") then settle() end
  if t and now - told > 60000 then
    told = now
    vh.emit("match_day", {name = t.at.name, x = t.at.x, y = t.at.y, from = t.from, till = t.from + 2, home = name(t.game.home), away = name(t.game.away)})
  end
  if t and phase == "over" then
    if my.over ~= t.index then over(t) end
    if clock() < 1430 then results(t.season, t.round, t.day) end
  else local s, r, i = L.last(S.day(), weekday()); if s then results(s, r) end end
  dates()
  if storm and (S.minute() - stormAt > 2880 or S.minute() < stormAt) then storm = false log("nobody said that the storm is over: the gates open") end
  if storm and my.ticket and not my.ticket.back and now - backAt > 20000 then shutGates() end      -- money that was refused
  if busy() or not S.alive(me) then vh.task_line("score") noPrompt() clearFans("a mission") return end
  if after then goingHome(me) end
  local close = t and not storm and there(t, NEAR)
  if close and has(t) and phase ~= "before" and phase ~= "over" then
    if clock() ~= my.ticket.at then my.ticket.stayed, my.ticket.at = my.ticket.stayed + 1, clock() end
    local s = phase ~= "break" and scene(t, minute)
    if s and my.ticket.said ~= s.id and not sitting then my.ticket.said = s.id say("something happens beside you. Look at the match") end
    local h, a = L.score(t.game, minute)
    if my.ticket.goals and h + a > my.ticket.goals then say("goal! " .. result(t.game, minute)) end
    my.ticket.goals = h + a
    if not sitting then vh.task_line("score", {left = name(t.game.home) .. " " .. h, mid = name(t.game.away) .. " " .. a, right = phase == "break" and "Half time" or minute .. "'", progress = minute / 90}) end
  else vh.task_line("score") end
  if close and cfg.fans and clock() >= t.from * 60 - 60 and phase ~= "over" and S.free() then bringFans(t) elseif #fans > 0 and (not t or phase == "over") then clearFans("the match is over") end
  -- the gate
  local open = close and phase ~= "over" and clock() >= t.from * 60 - 120 and minute < 75 and S.free() and not S.car(me) and not sitting and there(t, has(t) and 200 or GATE + 60)
  if not open or (n("ENTITY::GET_ENTITY_SPEED", me) or 0) > 0.6 then stillAt = nil noPrompt()
  else
    stillAt = stillAt or now
    if not prompt and now - stillAt >= 800 and not atWall(S.pos(me), 6) then stillAt = now + 700      -- asked again in a while
    elseif not prompt and now - stillAt >= 800 then
      if not has(t) then prompt = vh.prompt{text = "Buy a ticket", at = S.pos(me), radius = 5, on_use = function() noPrompt() askTicket() end}
      elseif phase ~= "before" then prompt = vh.prompt{text = "Look at the match", at = S.pos(me), radius = 5, on_use = function() noPrompt() watch() end} end
    end
  end
  -- the street
  if not cfg.talk or not my.club or close or S.car(me) or not S.mayCall(15) then walked = 0 return end      -- small talk: whoever has a reason comes first
  walked = walked + 1
  if walked >= 60 and walked % 5 == 0 and math.random() < 0.08 then local p = someone(); if p then walked = 0 meet(p) end end
end)

-- ---------------------------------------------------------------------------------------------------- the pages
local function played()                           -- season and rounds that are over
  local t = today()
  if t and select(2, live(t)) == "over" then return t.season, t.round end
  local season, round = L.last(S.day(), weekday())
  local on = L.next(S.day() - 1, (weekday() - 1) % 7)
  if on ~= season then return on, 0 end           -- between two seasons the new table is empty
  return season, round
end
local tableKey, tableNow                         -- the table is the same until a round is over or the members have voted: 30 matches are not played again for every look
local function standing(season, round)
  local key = league.salt .. "/" .. season .. "/" .. round .. "/" .. vh.json.encode(league.extra)
  if key ~= tableKey then tableKey, tableNow = key, L.table(league.salt, season, round, league.extra) end
  return tableNow
end
local function rows()
  local season, round = played()
  local out = {}
  for i, r in ipairs(standing(season, round)) do out[i] = {text = i .. ". " .. name(r.n), sub = string.format("%d played, %d to %d", r.played, r.scored, r.got), right = r.points .. " points", tone = r.n == my.club and "good" or nil} end
  return out, round
end
local function nextText()
  local t = today()
  if t and select(2, live(t)) ~= "over" then return "today " .. t.from .. ":00, " .. t.at.name end
  local season, round, index, day, w = L.next(S.day(), weekday())
  local g = game(season, round, mainOf(round, index))
  return (w == 3 and "Wednesday 19:00, " or "Saturday 15:00, ") .. L.TEAMS[g.home].ground
end
function fill()
  page:clear()
  page:section("The match")
  page:status("Next match", nextText)
  page:status("Who plays", function()
    local t = today()
    if t then local m, phase = live(t); return phase == "before" and name(t.game.home) .. " against " .. name(t.game.away) or result(t.game, m) end
    local season, round, index = L.next(S.day(), weekday())
    local g = game(season, round, mainOf(round, index))
    return name(g.home) .. " against " .. name(g.away)
  end)
  page:action("Show me the way", function()
    local t = today()
    local g = t and t.game
    if not g then local season, round, index = L.next(S.day(), weekday()) g = game(season, round, mainOf(round, index)) end
    local at = GROUND[L.TEAMS[g.home].ground]
    vh.emit("guide_to", {name = at.name, x = at.x, y = at.y, z = at.z, from = ID})
  end)
  page:action("Look at the match", watch)
  page:section("Your club")
  page:status("Club", function() return my.club and name(my.club) or "none" end)
  page:status("Matches seen", function() return my.visits .. (my.visits >= 3 and ", member" or " of 3 for the members' card") end)
  for i, t in ipairs(L.TEAMS) do page:action(t.name, function() pick(i) end) page:help(t.ground) end
  if voteOpen() then page:action("The members vote", askVote) end
  page:section("The table")
  local list, round = rows()
  page:info("After round " .. round .. " of " .. L.ROUNDS .. ".")
  for _, r in ipairs(list) do page:status(r.text, function() return r.right end) end
  page:section("Settings")
  cfg = page:settings({
    {id = "talk", label = "People talk about your club", default = true, help = "In the street, at most one in ten minutes, never while you drive."},
    {id = "fans", label = "Supporters at the gate", default = true, help = "Two people of ours in front of the stadium."},
    {id = "news", label = "Results in the news", default = true},
    {id = "dates", label = "Your next match in the planner", default = true},
  })
end
vh.on("web_ask", function()
  local list, round = rows()
  local items = {{kind = "head", text = "The league", sub = "After round " .. round .. " of " .. L.ROUNDS}}
  for _, r in ipairs(list) do items[#items + 1] = r end
  items[#items + 1] = {kind = "section", text = "Next match"}
  items[#items + 1] = {kind = "text", text = nextText()}
  local season = played()
  if round > 0 then
    items[#items + 1] = {kind = "section", text = "Last round"}
    for i = 1, 3 do items[#items + 1] = {kind = "text", text = result(game(season, round, i))} end
  end
  if voteOpen() then items[#items + 1] = {kind = "button", text = "The members vote", act = "vote"} end
  vh.emit("web_site", {from = ID, id = "league", name = "Leonida Football League", about = "Table, results and the next match", items = items})
end)
vh.on("web_do", function(_, v) if type(v) == "table" and v.from == ID and v.act == "vote" then askVote() end end)
fill()
whose.turn(function() if sitting and screen then vh.screen_close(screen) end kept = nil fetch() end)
vh.on("save_loaded", function() kept, datedAt, storm, shut = nil, nil, false, nil noPrompt() vh.task_line("score") fetch() vh.emit("storm_ask", {from = ID}) end)      -- another sky: Storm season says it again
vh.on("date_ask", function() datedAt = nil end)   -- the Planner asks: the next match is said again
vh.on("player_spawned", function() fans = {} noPrompt() end)
local function goesOff() noPrompt() vh.task_line("score") clearFans("stopped") S.undate("match") vh.emit("guide_off", {from = ID}) end      -- by its name, so that the test can end the mod in the middle
vh.on_stop(function() goesOff() end)
