-- Test of Your channel (docs/mod-tests.md): from the event to the post, every sponsor kept and broken, anger of each kind, Pia, the street, the
-- phone, a mission and a load in the middle, the other character, thirty days.
-- As if nobody had come for a long time and no trouble was near: what the shared gap (stage.lua) keeps.
local function long_ago(chunk)
  for _, k in ipairs({"calledAt", "harmAt", "restAt", "sceneAt"}) do T.set(k, -1e9, chunk or "=stage") end
  T.set("turns", {}, chunk or "=stage")
end
local own = T.need("_ENV").vh
local W, S = T.need("W"), T.need("S")
local day, who, mission, luck, chosen
local function my() return T.need("my") end
local function clear() for _, k in ipairs({"my", "my_jason", "my_lucia", "my_taken"}) do own.store.delete(k) end end
local env = T.need("_ENV")
local function start()
  day, who, mission, luck, chosen = 300, "player_jason", false, 0.99, nil
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026)
  T.fake("CLOCK::GET_CLOCK_MONTH", function() return day // 28 % 12 end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day % 28 + 1 end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.fakeVh("mission", function() return mission end)
  T.fakeVh("model_name", function() return who end)
  local real = math
  env.math = setmetatable({random = function(a, b) if a then return b and a or 1 end return luck end}, {__index = real})
  T.later(function() env.math = real end)
  T.fakeVh("decide", function(o) chosen = o return 1 end)
  T.purse(3000, 1000)
  clear() T.need("whose").check() T.need("fetch")() my().day = S.day()
  T.later(function() clear() T.need("fetch")() T.need("fill")() end)
  T.mark()
end
local function next_(n) for _ = 1, n or 1 do day = day + 1 T.need("newDay")() end end
local function has(kind) for i, m in ipairs(my().moments) do if m.kind == kind then return i end end end

T.case("what really happened becomes a post, and nothing else does", function()
  start()
  T.emit("wanted_changed", {level = 1, was = 0}) T.emit("wanted_changed", {level = 3, was = 1}) T.emit("wanted_changed", {level = 0, was = 3})
  T.wait(4300)
  T.ok("a chase you got out of", has("escape") ~= nil and my().moments[1].v == 3)
  T.emit("wanted_changed", {level = 3, was = 0}) T.emit("player_died", {}) T.emit("wanted_changed", {level = 0, was = 3}) T.wait(4300)
  T.ok("one that ended in hospital is none", #my().moments == 1)
  T.emit("deed", {what = "rescue", points = 3, from = "hospital", area = "Port Gellhorn"})
  T.emit("deed", {what = "theft", points = -3, from = "shops"})
  T.emit("income", {from = "street-race", what = "won at a street race", sum = 500, kind = "prize"})
  T.emit("income", {from = "taxi", what = "a fare", sum = 50, kind = "wage"})
  T.emit("photo", {what = "place", mark = 5, area = "Downtown"})
  T.emit("riddle_solved", {id = "x", n = 1, own = true})
  T.wait(100)
  T.ok("saved, won, photographed; no theft, no fare, no riddle of your own", has("rescue") and has("race") and has("photo") and not has("case") and #my().moments == 4, #my().moments)
  mission = true T.emit("deed", {what = "volunteer", points = 3, from = "city-rhythm"}) T.wait(60)
  T.ok("in a mission nothing counts", not has("help"))
  mission = false
  T.need("askPost")(has("rescue"))
  T.ok("three ways to tell it", chosen ~= nil and #chosen.options == 4 and #chosen.text <= 260)
  local before = my().followers
  chosen.on_answer("honest")
  T.ok("posted: people come", my().followers > before and my().posts[1].kind == "rescue" and not has("rescue"), my().followers)
  local a = T.need("gain")({kind = "race", v = 3}, "loud") > T.need("gain")({kind = "race", v = 3}, "honest")
  T.ok("bigger brings more", a and T.need("gain")({kind = "race", v = 3}, "kind") < T.need("gain")({kind = "race", v = 3}, "honest"))
  T.ok("the same again brings less", T.need("gain")({kind = "rescue", v = 3}, "honest") < T.need("gain")({kind = "race", v = 3}, "honest"))
  next_(3)
  T.ok("after two days it is old", #my().moments == 0)
end)

T.case("a long jump is seen here", function()
  start()
  local up = false
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return vh.native("PLAYER::PLAYER_PED_ID") end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", true)
  T.fakeVh("scene", function() return "calm", "driving" end)
  T.fake("ENTITY::IS_ENTITY_IN_AIR", function() return up end)
  up = true T.wait(2200) up = false T.wait(2200)
  T.ok("2.2 s in the air", has("jump") ~= nil, #my().moments)
  my().moments = {} up = true T.wait(700) up = false T.wait(2200)
  T.ok("a kerb is no jump", not has("jump"))
  T.fakeVh("scene", function() return "calm", "flying" end)
  up = true T.wait(2600) up = false T.wait(2200)
  T.ok("nor is a helicopter", not has("jump"))
end)

T.case("a chase told aloud: the police reads it, and the lie comes out", function()
  start() my().followers = 900
  T.need("moment")("escape", 4)
  luck = 0
  T.need("askPost")(1) T.ok("it warns", chosen.note ~= nil) chosen.on_answer("loud")
  local n, v = T.sent("offence")
  T.ok("an entry, a small one", n == 1 and v.grade == 1 and v.seen == "camera" and v.what == "Bragging about a crime")
  T.ok("and they are angry", my().anger ~= nil and my().anger.cause == "lie" and my().anger.level == 3)
  T.need("askAnger")() T.ok("five answers", #chosen.options == 5)
  chosen.on_answer("sorry")
  T.ok("they are right: an apology helps", my().anger.level == 1)
  T.ok("one answer a day", T.need("answer")("silent") == false)
  local f = my().followers
  next_()
  T.ok("it costs followers and then it is over", my().followers < f and my().anger == nil, my().followers)
end)

T.case("anger that is not deserved, hitting back, giving money", function()
  start() my().followers = 5000
  T.need("storm")("rumour")
  T.need("answer")("sorry") T.ok("sorry for nothing does not help", my().anger.level == 2)
  next_() T.need("answer")("explain") T.ok("showing it does", my().anger == nil)
  T.need("storm")("crime") local mood = my().mood luck = 0.9
  T.need("answer")("fight") T.ok("hitting back: more people, less love", my().followers > 5000 * 0.94 and my().mood < mood and my().anger.level == 3)
  next_() local purse = T.purse() T.need("answer")("give") T.wait(100)
  T.ok("money: " .. purse - T.purse(), purse - T.purse() == 200 and my().anger == nil)
  T.need("storm")("lie") T.need("answer")("explain") T.ok("explaining a lie makes it worse", my().anger.level == 3)
  next_(3) T.ok("in the end it always passes", my().anger == nil)
end)

T.case("every sponsor: kept, paid; broken, taken back", function()
  start() my().followers = 7000 my().marks.gone = true
  for _, s in ipairs(W.SPONSORS) do
    T.ok(s.id .. " fits on the panel", #s.text + 8 <= 260)
    for _, keep in ipairs({true, false}) do
      my().deal, my().anger, my().offer, my().moments = nil, nil, {id = s.id}, {}
      T.purse(3000, 1000)
      T.need("askSponsor")() chosen.on_answer("yes") T.wait(100)
      local first = T.purse() - 3000
      T.ok(s.id .. ": a third at once", my().deal ~= nil and first == s.pay // 3, first)
      if keep then
        if s.need == "slogan" then for i = 1, s.n do T.need("moment")(({"rescue", "help", "photo"})[i]) T.need("askPost")(1) chosen.on_answer("slogan") end
        elseif s.need == "swim" then T.fake("PED::IS_PED_SWIMMING", true) T.wait(s.n * 1000 + 2500) T.fake("PED::IS_PED_SWIMMING", false)
        else next_(s.n) end
        T.wait(100)
        T.ok(s.id .. ": done and paid", my().deal == nil and T.purse() - 3000 >= s.pay, T.purse() - 3000)
      else
        if s.need == "calm" then T.emit("wanted_changed", {level = 1, was = 0}) T.wait(60) T.emit("wanted_changed", {level = 0, was = 1})
        elseif s.need == "slow" then T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return vh.native("PLAYER::PLAYER_PED_ID") end) T.fake("ENTITY::GET_ENTITY_SPEED", 40) T.wait(9000) T.fake("PED::GET_VEHICLE_PED_IS_USING", 0) T.fake("ENTITY::GET_ENTITY_SPEED", 0)
        else my().last = nil next_(s.days + 1) end
        T.wait(100)
        T.ok(s.id .. ": broken, and the third goes back", my().deal == nil and T.purse() == 3000 and my().anger ~= nil and my().anger.cause == "deal", T.purse() - 3000)
      end
    end
  end
end)

T.case("a full wallet, and an offer that was the other one's", function()
  start()
  T.fakeVh("cash_add", function() return false, "The wallet is full" end)
  local s = W.SPONSORS[1]
  my().followers, my().offer = 900, {id = s.id}
  local _, bank = T.purse()
  T.need("accept")()
  local _, now = T.purse()
  T.ok("the advance goes into the account", my().deal ~= nil and now - bank == my().deal.first, now - bank)
  my().deal = nil
  my().offer = {id = s.id} T.need("askSponsor")()
  local late = chosen
  who = "player_lucia" T.need("whose").check()
  my().followers, my().offer = 900, {id = W.SPONSORS[2].id}
  late.on_answer("yes")
  T.ok("a late yes to Jason's offer does not take hers", my().deal == nil and my().offer ~= nil, tostring(my().deal and my().deal.id))
end)

T.case("Pia: every message, every answer", function()
  start()
  for i, p in ipairs(W.PIA) do
    T.ok("message " .. i .. " fits", #p.text <= 260)
    for _, o in ipairs(p.options) do
      my().pia, my().marks, my().followers = i - 1, {}, p.at
      T.ok(o.id .. " has an answer", #o.reply <= 260 and #o.text <= 70 and T.need("reply")(o.id) == true and my().pia == i and (not o.mark or my().marks[o.mark]))
    end
  end
  my().pia, my().marks = 2, {gone = true} my().followers = 90000
  T.ok("whoever has gone does not write", T.need("letter")() == nil)
end)

T.case("in the street: a fan, somebody angry, and nobody while you drive or in a mission", function()
  start() my().followers = 3000
  local talk
  T.fakeVh("talk", function(o) talk = o return 1 end)
  T.fakeVh("nearby_people", function() return {vh.native("PLAYER::PLAYER_PED_ID")} end)
  T.fake("PED::IS_PED_HUMAN", true) T.fake("ENTITY::GET_ENTITY_SPEED", 1) T.fake("PED::GET_VEHICLE_PED_IS_USING", 0) T.fakeVh("story_person", function() return false end)
  T.ok("somebody is there", T.need("someone")() ~= nil)
  T.fakeVh("story_person", function() return true end) T.ok("the people of the story are left alone", T.need("someone")() == nil)
  T.fakeVh("story_person", function() return false end)
  T.ok("a fan", T.need("meet")(vh.native("PLAYER::PLAYER_PED_ID")) == "fan" and #talk.options == 3)
  talk.on_answer("talk") T.ok("has a wish", W.WISHES[my().wish] ~= nil, my().wish)
  local with = T.need("gain")({kind = my().wish, v = 2}, "honest") local wish = my().wish my().wish = nil
  T.ok("which counts more", with > T.need("gain")({kind = wish, v = 2}, "honest"))
  local f = my().followers talk.on_answer("photo") T.ok("a picture brings a few", my().followers > f)
  T.need("storm")("lie") luck = 0 T.ok("angry people are others", T.need("meet")(vh.native("PLAYER::PLAYER_PED_ID")) == "hater") talk.on_answer("sorry")
  local function minute() T.set("walked", 60) long_ago() end      -- as if you had been on foot for a minute and nobody had come for long
  talk = nil T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return vh.native("PLAYER::PLAYER_PED_ID") end) minute() T.wait(5000) T.ok("nobody while you drive", talk == nil)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", 0) mission = true minute() T.wait(5000) T.ok("nobody in a mission", talk == nil)
  mission = false minute() T.till(9000, function() return talk end) T.ok("without all that somebody comes", talk ~= nil)
end)

T.case("the page on the phone, a load, and the other one's channel", function()
  start() my().followers = 1000 T.need("moment")("race") T.need("moment")("escape", 2) T.need("storm")("rumour") my().offer = {id = "soup"}
  T.emit("web_ask", {}) T.wait(60)
  local n, v = T.sent("web_site")
  T.ok("everything stands there", n >= 1 and v.id == "channel" and v.pages.m1 ~= nil and v.pages.m2 ~= nil and #v.items >= 12, #v.items)
  T.emit("web_do", {from = "channel", id = "channel", act = "post:race:honest"}) T.wait(60)
  T.ok("posted from the phone", not has("race") and my().posts[1].kind == "race")
  T.emit("web_do", {from = "channel", id = "channel", act = "anger:explain"}) T.wait(60) T.ok("answered from the phone", my().anger == nil)
  T.emit("web_do", {from = "channel", id = "channel", act = "deal:yes"}) T.wait(60) T.ok("signed from the phone", my().deal ~= nil and my().deal.id == "soup")
  T.emit("web_do", {from = "channel", act = "post:nonsense:x"}) T.emit("web_do", {from = "channel", act = 7}) T.emit("web_do", {}) T.wait(60)
  local f = my().followers
  T.emit("save_loaded", {matched = true, older = false}) T.wait(60)
  T.ok("a load keeps it", my().followers == f and my().deal.id == "soup" and has("escape") ~= nil)
  who = "player_lucia" T.need("whose").check()
  T.ok("Lucia has her own", my().followers == 0 and my().deal == nil)
  T.need("moment")("help") T.need("post")(1, "kind") local hers = my().followers
  who = "player_jason" T.need("whose").check()
  T.ok("and Jason's is as he left it", my().followers == f and hers > 0)
  day = 280 T.need("newDay")() T.ok("an older clock pays nothing twice", my().day == S.day())
  T.need("fill")() T.shot("page")
end)

T.case("thirty days, a post or two a day: it grows, it pays less than work", function()
  start()
  local got, days = 0, 30
  local dice = 0
  env.math.random = nil
  for d = 1, days do
    T.purse(1000, 0)
    local kinds = {"jump", "photo", "rescue", "race", "help", "case", "escape"}
    T.need("moment")(kinds[d % #kinds + 1]) T.need("moment")(kinds[(d * 3 + 1) % #kinds + 1])
    while #my().moments > 0 do T.need("post")(1, d % 5 == 0 and "loud" or d % 3 == 0 and "kind" or "honest", my().deal and W.SPONSORS[1].id == my().deal.id and W.SPONSORS[1].slogan or nil) end
    if my().offer then T.need("accept")() end
    if my().anger then T.need("answer")("sorry") end
    if T.need("letter")() then T.need("reply")(T.need("letter")().options[1].id) end
    if d % 10 == 0 then T.emit("save_loaded", {matched = true, older = false}) T.wait(60) end
    next_()
    T.wait(60)
    got = got + T.purse() - 1000
  end
  T.value("followers after thirty days", my().followers) T.value("dollars in thirty days", got)
  T.ok("thousands of followers, not millions", my().followers > 1500 and my().followers < 150000, my().followers)
  T.ok("less than $1,500 a day of the game", got / days < 1500, got / days)
end)
T.case("they stop for you, and some know you from the phone", function()
  start() my().followers = 3000
  local me_, did, talk = vh.native("PLAYER::PLAYER_PED_ID"), {}, nil
  T.fakeVh("talk", function(o) talk = o return 1 end)
  for _, k in ipairs({"borrow", "give", "pose"}) do local was = S[k] S[k] = function(_, a) did[#did + 1] = k .. (type(a) == "string" and " " .. a or "") return true end T.later(function() S[k] = was end) end
  T.need("meet")(me_) T.ok("a fan stops and turns to you", did[1] == "borrow" and talk.name == "Passer-by", table.concat(did, ", "))
  talk.on_answer("photo") T.ok("and poses for the picture", did[2] == "pose photo", table.concat(did, ", ")) T.wait(6200) T.ok("then walks on", did[3] == "give", table.concat(did, ", "))
  did = {} T.need("meet")(me_) talk.on_answer("no") T.wait(1700) T.ok("not now: they go at once", did[2] == "give", table.concat(did, ", "))
  T.need("storm")("lie") luck, did = 0, {} T.need("meet")(me_) T.ok("somebody angry crosses the arms", did[1] == "borrow arms", table.concat(did, ", ")) talk.on_answer("sorry") T.wait(1700)
  T.mark() T.emit("talk_ready", {}) T.wait(60) local n, v = T.sent("talk_fact") T.ok("Conversations hears how many follow you", n >= 1 and v.name == "followers" and v.value == my().followers, v and v.value)
end)
T.case("money that is refused waits, an advance that never came is not asked back, and a load is no escape", function()
  start() local s = W.SPONSORS[1] my().followers, my().offer = 900, {id = s.id} local function owed() return my().owed or {} end
  local add, bank = vh.cash_add, vh.bank_add T.fakeVh("cash_add", function() return false, "full" end) T.fakeVh("bank_add", function() return false, "not now" end)
  T.mark() T.need("accept")() local first = my().deal and my().deal.first
  T.ok("neither the wallet nor the account takes the advance: it waits, and that is said", my().deal ~= nil and #owed() == 1 and (owed()[1] or {}).sum == first and T.told("your money waits") and T.sent("income") == 0 and T.purse() == 3000, T.notices())
  T.need("deal")("broken") T.ok("the deal breaks: an advance that never came is not taken back, and does not come later", T.purse() == 3000 and #owed() == 0 and T.sent("expense") == 0, T.purse())
  my().anger, my().offer = nil, {id = s.id} T.need("accept")() my().deal.n = s.n T.mark() T.need("deal")() T.ok("the deal is kept: advance and rest wait", my().deal == nil and #owed() == 2, #owed())
  my().last = S.day() next_(1) T.ok("so does the advertising of the day", #owed() == 3, #owed())
  local kept = own.store.get("my_jason") T.ok("it is in the store, for whoever is played", type(kept) == "table" and type(kept.owed) == "table" and #kept.owed == 3)
  T.fakeVh("cash_add", add) T.fakeVh("bank_add", bank) pcall(T.set, "owedAt", -1e9) T.mark() T.wait(2200) T.ok("the first comes when the wallet takes it", T.purse() == 3000 + first and #owed() == 2 and T.sent("income") == 1, T.purse() - 3000)
  T.wait(2200) T.ok("not everything at once, and nothing twice", T.purse() == 3000 + first) pcall(T.set, "owedAt", -1e9) T.wait(2200) pcall(T.set, "owedAt", -1e9) T.wait(2200)
  T.ok("then all of it", #owed() == 0 and T.purse() > 3000 + S.wage(s.pay), T.purse() - 3000)
  my().moments = {} T.emit("wanted_changed", {level = 3, was = 0}) T.emit("wanted_changed", {level = 0, was = 3}) T.emit("save_loaded", {}) T.emit("player_spawned", {}) T.wait(4300)
  T.ok("the stars went with a save that was loaded: that is no escape to post", has("escape") == nil, #my().moments)
  T.emit("wanted_changed", {level = 3, was = 0}) T.emit("wanted_changed", {level = 0, was = 3}) T.wait(60) who = "player_lucia" T.need("whose").check() T.wait(4300)
  T.ok("nor is it one for the other of the two", has("escape") == nil, #my().moments) who = "player_jason" T.need("whose").check()
  my().anger = {cause = "rumour", level = 3, day = S.day()} day = day + 5 T.need("newDay")() T.ok("five days asleep: the anger is over, not one day less of three", my().anger == nil)
  my().followers = 500 local got T.fakeVh("talk", function(o) got = o return 1 end) luck = 0.99 T.need("meet")(vh.native("PLAYER::PLAYER_PED_ID")) local f = my().followers
  who = "player_lucia" T.need("whose").check() local hers = my().followers if got then got.on_answer("photo") end
  T.ok("a fan who asked Jason does not add to Lucia's channel", got ~= nil and my().followers == hers, my().followers) who = "player_jason" T.need("whose").check()
end)
