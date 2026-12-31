-- Test of charges.lua (docs/mod-tests.md): what somebody is charged with, how it stands, and what the court makes of it.
return function(T, C)
  C.outside("casework: how well a charge stands", function()
    local X = T.need("LAW", "=duty")
    local function of(f) local r = {} for _, x in ipairs(X.offer(f)) do r[x.id] = x end return r end
    local r = of{act = "theft", ran = true, found = "goods"}
    T.ok("a thief who ran, with the goods: both backed up and chosen", r.theft.level == 2 and r.theft.pick and r.flight.level == 2 and r.flight.pick and not r.warrant)
    r = of{act = "theft"} T.ok("only a caller: your word, chosen all the same", r.theft.level == 1 and r.theft.pick and r.theft.why == "A caller said so, and nobody else")
    r = of{act = "robbery", armed = true, attacked = true} T.ok("a gun and an attack", r.attack.level == 2 and r.weapon.level == 2 and r.robbery.level == 1)
    T.ok("a witness who is sure, what they said, a trace", X.level("hurt", {act = "hurt", clear = true}) == 2 and X.level("hurt", {act = "hurt", confessed = true}) == 2 and X.level("damage", {act = "damage", proof = true}) == 2)
    local most, reasons = 0, true
    for _, c in ipairs(X.CHARGES) do for _, f in ipairs{{}, {act = c.id}, {act = c.id, car = true, armed = true, warrant = true, found = "tools"}} do local level, why = X.level(c.id, f) reasons = reasons and X.LEVEL[level] and #why > 5 most = math.max(most, #X.offer(f)) end end
    T.ok("a reason for every one, a handful at most", reasons and most == 5)
    local function dice(v) return function() return v end end
    local v = X.verdict({{id = "theft", level = 2}, {id = "robbery", level = 0}}, {}, dice(1))
    T.ok("nothing behind it falls, whatever the dice say, and costs standing", v.guilty and v.held[1] == "theft" and v.fell[1] == "robbery" and v.standing == -2)
    v = X.verdict({{id = "theft", level = 2}, {id = "robbery", level = 2}}, {}, dice(100)) T.ok("two for one deed: the heavier one", #v.held == 1 and v.held[1] == "robbery")
    v = X.verdict({{id = "theft", level = 1}}, {words = 0}, dice(80)) local w = X.verdict({{id = "theft", level = 1}}, {words = 3}, dice(80)) T.ok("only your word: less each time", v.guilty and not w.guilty and w.standing == -3)
    T.ok("a report without it makes up for one", X.words({{id = "theft", level = 1}}, 2) == 3 and X.words({{id = "theft", level = 2}}, 2) == 1 and X.words({}, 0) == 0)
    v, w = X.verdict({{id = "attack", level = 2}, {id = "weapon", level = 2}}, {}, dice(1)), X.verdict({{id = "attack", level = 2}}, {}, dice(1)) T.ok("the heaviest counts in full, the others less", v.days > w.days and v.days < w.days + 20)
    T.ok("the save is looked at", X.clean("x") == nil and X.clean({{id = "nonsense", level = 2}, {id = "theft", level = 9}, 5}) == nil and #X.clean({{id = "theft", level = 1.0}, {level = 2}}) == 1)
    -- A thousand cases: does careful work pay more than guessing, and more than taking everything?
    local seed = 7 local function rnd(n) seed = (seed * 1103515245 + 12345) % 2147483648 return seed // 65536 % n + 1 end
    local acts, things = {"theft", "cartheft", "robbery", "threat", "hurt", "damage", "race"}, {"knife", "pistol", "wallet", "goods", "tools", "phone", "nothing"}
    local sum, stand, words = {careful = 0, all = 0, guess = 0}, {careful = 0, all = 0, guess = 0}, {careful = 0, all = 0, guess = 0}
    for _ = 1, 1000 do
      local f = {act = acts[rnd(#acts)], found = things[rnd(#things)], car = rnd(4) == 1, ran = rnd(2) == 1, armed = rnd(4) == 1, clear = rnd(3) == 1, confessed = rnd(5) == 1, warrant = rnd(8) == 1}
      f.attacked = f.armed and rnd(2) == 1
      local offer = X.offer(f)
      for how in pairs(sum) do
        local list = {} for _, x in ipairs(offer) do if how == "all" or how == "careful" and x.pick or how == "guess" and rnd(2) == 1 then list[#list + 1] = {id = x.id, level = x.level} end end
        local r = X.verdict(list, {words = words[how]}, function() return rnd(100) end)
        words[how], sum[how], stand[how] = X.words(list, words[how]), sum[how] + r.share, stand[how] + r.standing
      end
    end
    local text = string.format("share %.2f, all %.2f, guess %.2f; standing %d, %d, %d", sum.careful / 1000, sum.all / 1000, sum.guess / 1000, stand.careful, stand.all, stand.guess)
    T.ok("careful work pays more than taking everything and than guessing", sum.careful > sum.all * 1.1 and sum.careful > sum.guess * 1.2 and stand.careful > 0 and stand.all < stand.careful and stand.guess < stand.careful, text)
  end)

  C.outside("casework: the charges after an arrest, and the verdict", function()
    C.town() local U = C.U()
    T.toggle("A report after an arrest", true) T.toggle("Choose the charges", true)
    U.my.words = 0
    local S = T.need("S") local clock, minutes = S.minute, S.minute() S.minute = function() return minutes end T.later(function() S.minute = clock end)
    local function options() local r = {} for _, o in ipairs(T.panel() and T.panel().options or {}) do r[o.id] = o end return r end
    local function catch(f) C.radio() C.call().kind = f C.arrest() T.till(1500, function() return T.panel() ~= nil end) return T.panel() end
    local thief = {text = "a pickpocket working the crowd", act = "theft", pay = 320, has = {"wallet"}}
    T.ok("one window instead of the questions", catch(thief) and T.panel().name == "Your report" and options().file and options().theft and not options().a, T.panel() and T.panel().text)
    T.ok("chosen already, and how it stands", options().theft.text:find("only your word", 1, true) and options().theft.right == "charged" and options().flight.text:find("backed up", 1, true) and options().robbery and options().robbery.right ~= "charged")
    C.say("robbery") T.ok("one more", options().robbery.right == "charged") C.say("robbery") T.ok("and not after all", options().robbery.right ~= "charged")
    C.luck(0) T.mark() C.say("file") local r = U.my.reports[1]
    T.ok("filed as it stands, and kept so", r and #r.charges == 2 and r.at == minutes + 120 and T.told("the charges are filed"), T.notices())
    minutes = minutes + 121 T.mark() local had, was = C.paid(), U.my.standing
    T.fakeVh("mission", function() return false end) C.radio() U.verdicts() T.ok("not while a call runs", #U.my.reports == 1) T.need("close")()
    U.verdicts() T.ok("guilty: what holds, how long, and a part of the pay", #U.my.reports == 0 and C.paid() > had and U.my.standing == was and T.told("guilty") and T.told("Running from the police"), T.notices())
    catch(thief) C.say(nil) T.ok("no answer: what was suggested", #U.my.reports == 1 and #U.my.reports[1].charges == 2) U.my.reports = {}
    catch(thief) C.say("theft") C.say("flight") T.mark() C.say("file") T.ok("nothing at all: no report", #U.my.reports == 0 and T.told("no report"), T.notices())
    catch(thief) C.say("theft") C.say("flight") C.say("robbery") C.say("file") minutes = minutes + 121 was = U.my.standing T.mark() U.verdicts()
    T.ok("nothing behind it: free, and it costs you", U.my.standing == was - 5 and T.told("not guilty"), T.notices())
    U.my.reports = {{at = minutes, charges = "broken", right = 3, pay = 100}} T.mark() U.verdicts() T.ok("an old report, or a broken one: the old rule", #U.my.reports == 0 and T.told("Your report held"), T.notices())
    catch(thief) T.emit("player_spawned", {}) T.wait(60) T.ok("a load in the middle: gone", T.panel() == nil and T.get("report", "=duty") == nil)
    T.toggle("Choose the charges", false) catch(thief) T.ok("switched off: the three questions", T.panel() and T.panel().text == "What were they wanted for?") C.say("stop")
    T.toggle("A report after an arrest", false)
  end)
end
