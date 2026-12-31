-- Test of Match day (docs/mod-tests.md): a whole match from the ticket to the final whistle, the bet, loads and a mission in the middle, the
-- club, the vote, the street, the other character, thirty days. The league itself is proven in tests/match_day_test.lua.
local own = T.need("_ENV").vh
local L, S = T.need("L"), T.need("S")
local day, minute, who, mission, at, chosen
local function my() return T.need("my") end
local function league() return T.need("league") end
local function clear() for _, k in ipairs({"my", "my_jason", "my_lucia", "my_taken", "league"}) do own.store.delete(k) end end
local BASE
local function start()
  day, minute, who, mission, chosen = 0, 720, "player_jason", false, nil
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026)
  T.fakeVh("ray", function(a, b) return {x = b.x, y = b.y, z = b.z, nx = 1, ny = 0, nz = 0, far = 4} end)
  T.fake("CLOCK::GET_CLOCK_MONTH", function() return day // 28 % 12 end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day % 28 + 1 end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return minute // 60 end)
  T.fake("CLOCK::GET_CLOCK_MINUTES", function() return minute % 60 end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_WEEK", function() return S.day() % 7 end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("ENTITY::GET_ENTITY_SPEED", 0) T.fake("PED::GET_VEHICLE_PED_IS_USING", 0)
  at = {x = 9000.0, y = 9000.0, z = 5.0}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = at.x, y = at.y, z = at.z} end)
  T.fakeVh("mission", function() return mission end)
  T.fakeVh("model_name", function() return who end)
  T.fakeVh("decide", function(o) chosen = o return 1 end)
  T.fakeVh("nearby_people", function() return {} end)
  T.purse(3000, 1000)
  clear() T.need("whose").check() T.set("kept", nil) T.need("fetch")() league().salt = 4711
  T.later(function() if T.need("sitting") then T.screen_close() end T.set("kept", nil) clear() T.need("fetch")() end)
  T.mark()
end
local function toMatch(club)                      -- the next match day of this club, at its ground
  if club then T.need("choose")(club) end
  repeat day = day + 1 until T.need("today")() ~= nil
  local t = T.need("today")()
  minute = t.from * 60 - 30
  at = {x = t.at.x, y = t.at.y, z = t.at.z}
  T.wait(1100)
  return t
end
local function go(m) local t = T.need("today")() minute = t.from * 60 + m T.wait(1100) return t end
local function use(path, text)
  for _, it in ipairs((T.screen("stand", path))) do
    if type(it) == "table" and it.text == text then
      if it.why then return false, it.why end
      local ok, why = it.on() T.wait(60) return ok ~= false, why
    end
  end
  error("no button " .. text, 2)
end

T.case("a match from the ticket to the final whistle", function()
  start()
  T.ok("four grounds from the map", T.need("GROUND")["Fleeca Field"] ~= nil and T.need("GROUND")["Sahara Arena"] ~= nil)
  local t = toMatch(3)
  T.ok("your club plays today", t.game.home == 3 or t.game.away == 3)
  T.till(3000, function() return T.need("prompt") end)
  T.ok("at the gate the key is shown", T.need("prompt") ~= nil)
  do
    local shown, gone, close = nil, nil, vh.note_close
    T.need("noPrompt")() T.fakeVh("prompt", function(o) shown = o return 900013 end) T.fakeVh("note_close", function(id) if id == 900013 then gone = true return true end return close(id) end)
    T.till(3000, function() return shown end) if shown then shown.on_use() end
    T.ok("the key was pressed: its hint goes, and it asks which ticket", shown and gone == true and chosen ~= nil) chosen = nil T.fakeVh("prompt", vh.prompt) T.fakeVh("note_close", close)
  end
  T.need("told") T.set("told", -1e9) T.wait(1100)
  local _, v = T.sent("match_day")
  T.ok("City rhythm hears where and when", v ~= nil and v.name == t.at.name and v.from == t.from and v.home == L.TEAMS[t.game.home].name)
  T.need("watch")() T.ok("no way in without a ticket", T.told("you need a ticket"))
  T.need("askTicket")() T.ok("three tickets", #chosen.options == 3)
  local purse = T.purse() chosen.on_answer("stand") T.wait(200)
  T.ok("paid once", purse - T.purse() == 20 and T.need("buy")("seat") == false, purse - T.purse())
  for m = 0, 44, 4 do go(m) end
  local _, line = T.task("score")
  T.ok("the score stands at the top", line ~= nil and line.right == "44'", line and line.right)
  T.need("watch")() T.wait(200) T.ok("the stand opens", T.need("sitting") == true) T.shot("stand")
  go(20) T.ok("somebody beside you", use("", "Only when you are looking") == true and my().ticket.done.tease == "laugh")
  go(50)
  local g = t.game
  use("bet", "$50")
  local bet = false
  for i = 1, 3 do local ok = use("bet", T.need("PICK")[i](g)) if ok then bet = true break end end
  T.ok("a bet at half time", bet and my().bet ~= nil and my().bet.stake == 50)
  T.ok("only one", T.need("bet")(t, 1) == false)
  T.emit("save_loaded", {matched = true, older = false}) T.wait(1100)
  T.ok("a load keeps ticket and bet", my().bet ~= nil and my().ticket.index == t.index)
  go(85) T.ok("somebody on the fence", use("", "Hold him by the jacket") == true) T.ok("a hot dog, one", use("", "A hot dog") and select(2, use("", "A hot dog")) == "One is enough")
  my().ticket.stayed = 60 purse = T.purse()
  local b = my().bet local h, a = L.score(g) local won = (h > a and 1 or h == a and 2 or 3) == b.pick
  go(106) T.wait(1200)
  T.ok("the bet is settled by itself", my().bet == nil and T.purse() - purse == (won and b.pays or 0), T.purse() - purse)
  T.ok("one match seen", my().visits == 1)
  local n, news = T.sent("news")
  T.ok("the result is in the news, once", n == 1 and news.kind == "sport", n)
  go(110) T.ok("and not again", (T.sent("news")) == 1 and my().visits == 1)
end)

T.case("a bet won with a full wallet", function()
  start() toMatch(1)
  local t = T.need("today")()
  local h, a = L.score(t.game)
  T.fakeVh("cash_add", function() return false, "The wallet is full" end)
  my().bet = {season = t.season, round = t.round, i = t.i, index = t.index, day = t.day, pick = h > a and 1 or h == a and 2 or 3, stake = 20, pays = 45}
  local _, bank = T.purse()
  go(125) T.wait(2100)
  local _, now = T.purse()
  T.ok("the winnings go into the account, once", my().bet == nil and now - bank == 45, now - bank)
end)

T.case("a mission in the middle, and walking away", function()
  start() local t = toMatch(1) T.need("buy")("seat") go(10)
  T.ok("the score is there", T.task("score") ~= nil)
  mission = true T.wait(1200) T.ok("a mission takes the line away", T.task("score") == nil and T.need("prompt") == nil and T.need("buy")("box") == false)
  mission = false T.wait(1200) T.ok("afterwards it is back", T.task("score") ~= nil)
  T.need("bet") go(48) T.need("bet")(t, 1) if not my().bet then T.need("bet")(t, 3) end
  at = {x = 9000.0, y = 9000.0, z = 5.0} go(90) T.ok("far away nothing stands at the top", T.task("score") == nil)
  day = day + 1 T.wait(1200)
  T.ok("the bet is settled the next day as well", my().bet == nil)
  T.ok("who did not stay has not seen it", my().visits == 0)
end)

T.case("member, vote, and a next season that is different", function()
  start() T.need("choose")(5)
  for _ = 1, 200 do day = day + 1 local s, r = L.when(S.day(), S.day() % 7) if r == 10 then break end end
  minute = 1300 T.set("kept", nil) T.wait(1200)
  T.ok("no vote for whoever is not a member", T.need("voteOpen")() == nil)
  my().visits, my().love = 3, 20
  local season = T.need("voteOpen")()
  T.ok("after the last round the members vote", season ~= nil)
  local before = L.strength(4711, season + 1, 5, league().extra)
  T.need("askVote")() chosen.on_answer("soup")
  T.ok("the soup makes them stronger", L.strength(4711, season + 1, 5, league().extra) > before + 0.1)
  T.ok("and the tickets dearer", T.need("price")(T.need("TICKETS")[1]) == 30)
  T.ok("once a season", T.need("voteOpen")() == nil)
  my().voted = nil T.need("vote")("youth", season) T.ok("the children count two years later", league().extra[season + 2 .. "/5"] == 0.12 and T.need("price")(T.need("TICKETS")[1]) == 20)
  my().voted = nil T.need("vote")("coach", season) T.ok("the coach is a chance", league().extra[season + 1 .. "/5"] ~= nil)
  local n = L.table(4711, season, 10, {}) local m = L.table(4711, season, 10, league().extra)
  T.ok("what is over stays as it was", n[1].n == m[1].n and n[6].points == m[6].points)
end)

T.case("the street knows your club", function()
  start() T.need("choose")(2)
  T.fake("PED::IS_PED_HUMAN", true)
  T.ok("no last match in reach is no fault", type(T.need("talkLine")()) == "string")
  local t = toMatch() local text = T.need("talkLine")()
  T.ok("on the day they talk about tonight", text:find("Tonight", 1, true) ~= nil, text)
  day = day + 1 minute = 720 text = T.need("talkLine")()
  T.ok("afterwards about the result", text:find("Tonight", 1, true) == nil and #text <= 260, text)
  local talk T.fakeVh("talk", function(o) talk = o return 1 end)
  T.need("meet")(vh.native("PLAYER::PLAYER_PED_ID")) talk.on_answer("tip") T.ok("a tip", T.told("Watch out for"))
  T.need("choose")(4) T.ok("changing sides is noticed", T.need("talkLine")():find("wash", 1, true) ~= nil)
  T.ok("and begins at nothing", my().visits == 0)
  for _, list in ipairs({T.need("SCENES")}) do for _, s in ipairs(list) do for _, o in ipairs(s.options) do if #s.text > 260 or #o.reply > 260 or #o.text > 70 then T.fail("too long", o.text) end end end end
end)

T.case("another club on the page: it asks first", function()
  start() T.need("fill")() chosen = nil T.press(L.TEAMS[1].name) T.ok("the first one without a question", my().club == 1 and chosen == nil)
  T.press(L.TEAMS[2].name) T.ok("nothing seen yet: nothing to lose, no question", my().club == 2 and chosen == nil)
  my().visits, my().love = 4, 3 T.press(L.TEAMS[1].name) T.ok("a member is asked", chosen ~= nil and my().club == 2 and my().visits == 4, my().club)
  chosen.on_answer(nil) T.ok("no answer: all as it was", my().club == 2 and my().visits == 4) chosen.on_answer("yes") T.ok("yes: the new club, from the beginning", my().club == 1 and my().visits == 0)
end)

T.case("Lucia has another club, the league is the same", function()
  start() T.need("choose")(1) local best = L.table(league().salt, 3, 10)[1].n
  who = "player_lucia" T.need("whose").check()
  T.ok("no club yet", my().club == nil) T.need("choose")(6)
  T.ok("the same results", L.table(league().salt, 3, 10)[1].n == best)
  who = "player_jason" T.need("whose").check() T.ok("Jason's is still his", my().club == 1)
  T.need("fill")() T.emit("web_ask", {}) T.wait(60)
  local _, v = T.sent("web_site") T.ok("the table on the phone", v ~= nil and v.id == "league" and #v.items >= 9)
  T.shot("page")
end)

T.case("thirty days: every match told once, a bet each time, the wallet stays in reason", function()
  start() T.need("choose")(3) T.purse(3000, 0)
  local seen, spent = 0, 0
  for d = 1, 30 do
    day = day + 1 minute = 600 T.set("kept", nil) T.wait(1100)
    local t = T.need("today")()
    if t then
      seen = seen + 1 at = {x = t.at.x, y = t.at.y, z = t.at.z}
      T.need("buy")("stand") spent = spent + 20
      go(50) for i = 1, 3 do if T.need("bet")(t, i) ~= false then break end end
      if d % 3 == 0 then T.emit("save_loaded", {matched = true, older = false}) T.wait(60) end
      my().ticket.stayed = 50 go(106)
    end
    minute = 1200 T.wait(1100)
  end
  T.ok("eight or nine match days", seen >= 8 and seen <= 9, seen)
  T.ok("each told once", (T.sent("news")) >= seen and (T.sent("news")) <= seen + 2, T.sent("news"))
  T.ok("all of them seen, member", my().visits == seen, my().visits)
  local change = T.purse() - 3000 + spent
  T.value("the bets of a month", change)
  T.ok("no riches", change < 1500 and change >= -50 * seen, change)
end)
T.case("the way home, and what the others hear", function()
  start() toMatch(1) T.mark() go(130)
  local n, v = T.sent("match_over") T.ok("everybody hears how it ended", n == 1 and v.just == true and type(v.text) == "string" and (v.mine == "won" or v.mine == "lost" or v.mine == "drawn") and v.x ~= nil, v and tostring(v.mine))
  T.ok("the crowd is on its way", T.need("after") ~= nil)
  T.mark() T.emit("talk_ready", {}) T.wait(60) n, v = T.sent("match_over") T.ok("said again when somebody asks, not as news", n == 1 and v.just == nil)
  day = day + 1 T.mark() T.emit("talk_ready", {}) T.wait(60) T.ok("not on the next day", T.sent("match_over") == 0) T.set("after", nil)
end)
T.case("a storm on the day of the match", function()
  start() toMatch(1) T.need("buy")("seat") my().ticket.stayed = 45 local paid = T.purse()
  T.emit("storm_state", {state = "on", level = 3}) T.wait(60) T.ok("half of it seen: that was the match", T.purse() == paid) T.emit("storm_state", {state = "over", level = 3}) T.wait(60)
  my().ticket.stayed = 12 T.set("shut", nil) T.mark()      -- in the seat for twelve minutes when it comes
  T.emit("storm_state", {state = "on", level = 3}) T.wait(60)
  T.ok("the ticket is paid back", T.purse() > paid, T.purse() - paid) local _, v = T.sent("news") T.ok("the city hears of it", v and v.text:find("closed gates", 1, true) ~= nil, v and v.text)
  local before = T.purse() T.emit("storm_state", {state = "on", level = 3}) T.wait(60) T.ok("once", T.purse() == before)
  chosen = nil T.need("askTicket")() T.ok("nobody gets in", chosen == nil)
  T.emit("storm_state", {state = "over", level = 3}) T.wait(60) T.ok("afterwards the gate is open again", T.need("storm") == false)
end)
T.case("a storm: said once, the money waits when it is refused, and a ticket that was paid back is none", function()
  start() pcall(T.set, "shut", nil) local t = toMatch(1) T.need("buy")("seat") local cost = 3000 - T.purse() T.mark()
  local add, bank = vh.cash_add, vh.bank_add T.fakeVh("cash_add", function() return false, "full" end) T.fakeVh("bank_add", function() return false, "not now" end)
  T.emit("storm_state", {state = "on", level = 3}) T.wait(60) T.ok("neither the wallet nor the account takes it: the ticket is not gone", my().ticket.back == nil and T.purse() == 3000 - cost, T.purse())
  league().dear = {["1"] = true}                               -- the members made tickets dearer meanwhile: what was paid comes back, not what one costs now
  T.fakeVh("cash_add", add) T.fakeVh("bank_add", bank) pcall(T.set, "backAt", -1e9) T.wait(1200) T.ok("then it comes back, what was paid", my().ticket.back == true and T.purse() == 3000, T.purse()) league().dear = nil
  T.emit("storm_state", {state = "on", level = 3}) T.wait(60) T.emit("storm_state", {state = "on", level = 3}) T.wait(60) T.ok("the city hears of the closed gates once, however often the storm is told", T.sent("news") == 1, T.sent("news"))
  T.emit("storm_state", {state = "over", level = 3}) T.wait(60) go(20) T.mark() T.need("watch")() T.ok("after the storm: the ticket that was paid back lets nobody in", not T.need("has")(t) and T.told("you need a ticket"), T.notices())
  T.ok("a new one can be bought", T.need("buy")("stand") == true and T.need("has")(t))
  T.emit("storm_state", {state = "on", level = 2}) T.wait(60) pcall(T.set, "stormAt", S.minute() - 3000) T.wait(1200) T.ok("nobody says for two days that it is over: the gates open", T.need("storm") == false)
  T.emit("storm_state", {state = "on", level = 2}) T.wait(60) T.ok("a storm again", T.need("storm") == true) T.mark() T.emit("storm_state", {state = "calm", level = 0}) T.wait(60) T.ok("Storm season says calm: the gates are open, and nothing is told or paid for it", T.need("storm") == false and T.sent("news") == 0 and T.notices() == "", T.notices())
  T.mark() T.emit("date_ask", {}) T.wait(1200) local n, d = T.sent("date_add") T.ok("the Planner asks: the next match is said again", n == 1 and d.id == "match", n)
  T.emit("storm_state", {state = "on", level = 2}) T.wait(60) T.mark() T.emit("save_loaded", {}) T.wait(60) T.ok("another save: no storm is taken along, and Storm season is asked", T.need("storm") == false and T.sent("storm_ask") == 1, T.sent("storm_ask"))
end)
T.case("switched off in the middle of a match: the line and the date go, the ticket stays yours, nothing is paid or taken", function()
  start() local t = toMatch(1) T.need("buy")("seat") go(10)
  local purse = T.purse() T.mark() T.need("goesOff")()
  local n, d = T.sent("date_drop")
  T.ok("the score is gone from the top, and the planner hears that the date is off", T.task("score") == nil and n >= 1 and d.id == "match", n)
  T.ok("no money moved", T.purse() == purse and T.sent("income") == 0 and T.sent("expense") == 0, T.purse() - purse)
  local kept = vh.store.get("my_jason")
  T.ok("the ticket is in the store when the mod is off", type(kept) == "table" and type(kept.ticket) == "table" and kept.ticket.back == nil, vh.json.encode(kept and kept.ticket or "no store"))
  T.set("kept", nil) T.need("whose").check() T.need("fetch")() T.wait(1100)      -- as after a start: what is known comes out of the store
  local mine = T.need("my").ticket
  T.ok("on again: the ticket of today is still yours", type(mine) == "table" and mine.back == nil and T.purse() == purse, vh.json.encode(T.need("my")):sub(1, 200))
end)
