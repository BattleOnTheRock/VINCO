-- Big jobs: three targets of our own for you and your crew, never one of the game's own heists. Plan, prepare, strike quietly, fast or
-- loudly, get away. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing: no job has been played yet.
--   the scene    stands at a road 500 to 1,300 m away, or as far as roads are known: at most three guards (S.room) and a few things, made when you come near and
--                gone when you leave. Nothing of the game's story, no place of the game's heists
--   prepare      a getaway car, a tool, photos, and the clothes you wear. None of them is needed, each one makes it easier; what you prepared stays until the job
--   strike       quiet (nights only, nobody may see you), fast (guards give up at gunpoint, the alarm comes later), loud (a fight). How many
--                stars that brings is said before you choose, and nobody else ever gives you any
--   the crew     Crew answers "crew_ask" with who is here and what they can do; without a crew you do it alone
--   the loot     event "loot" {id, what, value, from}: whoever buys it answers "loot_taken" {id} within 1.5 s (Backroom). No answer: a buyer
--                of our own pays, up to $5,000 in cash and the rest into the bank
-- Events: "loot", "income" (dirty), "crew_paid" {good, all}, "deed", "offence", "news", "police_called", "guide_to"; hears "photo", "crew_list".

local ID = "big-jobs"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local O = load(vh.read_file("onejob.lua"), "=onejob")()(vh, ID)      -- one job at a time: "job_on" while you strike
local F = load(vh.read_file("free.lua"), "=free")()(vh, S)      -- is there room for the scene, or does another car stand there
local page, cfg, build = nil, {}, nil
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("big jobs: " .. string.format(...)) end
local function say(text) vh.notify("Big job: " .. text) end
local function text(s, most) return #s <= most and s or s:sub(1, most) end

local GUARDS = {"s_f_x_aa_securityguardwarehouse_00", "s_m_x_aa_lplsecurity_00", "s_f_x_aa_securityguard_00"}
-- value from, to; guards; seconds at one piece without and with the tool; pieces; things: model, right and ahead of the spot in metres
local TARGETS = {
  {id = "crates", name = "The crates", text = "Three crates that are not on any list, waiting for somebody at a lonely road.", low = 8000, high = 14000, guards = 2, hold = {12, 6}, pieces = 3, piece = "a crate",
    things = {{{"prop_am_con_crate_01a", "prop_am_ammo_crate_01a"}, 0, 0}, {{"prop_am_con_crate_02a", "prop_am_ammo_crate_02a"}, 2.6, 0.6}, {{"prop_am_con_crate_01a", "prop_am_ammo_crate_03a"}, -2.4, 1.0}}},
  {id = "truck", name = "The courier truck", text = "A truck with a broken appointment. Take it, and bring it to the buyer.", low = 12000, high = 20000, guards = 2, hold = {10, 5}, pieces = 1, piece = "the truck", truck = {"benson", "bison"}, things = {}},
  {id = "safe", name = "The safe", text = "Somebody moves office and leaves the safe outside for one night too many.", low = 18000, high = 30000, guards = 3, hold = {40, 20}, pieces = 1, piece = "the safe",
    things = {{{"prop_am_rob_safe_large_keypad_01a", "prop_am_rob_safe_medium_keypad_01a"}, 0, 0}, {{"prop_am_toolbox_01a", "prop_am_toolbox_02a"}, 1.8, 0.4}, {{"prop_am_con_crate_01a", "prop_am_con_crate_02a"}, -2.4, 0.6}}},
}
local WAYS = {
  quiet = {name = "Quietly", say = "No stars, as long as nobody sees you", stars = 0, value = 1.0, alarm = nil, evidence = 25},
  fast = {name = "Fast", say = "Guards give up at gunpoint. 2 stars if you are still there after the alarm", stars = 2, value = 1.0, alarm = 60, evidence = 45},
  loud = {name = "Loudly", say = "They shoot. 3 stars at once, a fifth more money", stars = 3, value = 1.2, alarm = 0, evidence = 65},
}
local BY = {}
for i, t in ipairs(TARGETS) do BY[t.id] = i end

local my = vh.store.get("my", {})                -- {next = day, done = {id = times}, sum, tool, plan = {id, at, h, photo}}
if type(my.done) ~= "table" then my.done = {} end
my.next, my.sum = tonumber(my.next) or 0, tonumber(my.sum) or 0
local REST = 7200                                -- the three days have to be lived: seconds of play since the last job, else a week in bed is two safes
my.lived = tonumber(my.lived) or REST
if type(my.plan) ~= "table" or not BY[my.plan.id] or type(my.plan.at) ~= "table" then my.plan = nil end
if type(my.loot) ~= "table" then my.loot = nil end      -- {value, what, asked, cashed, told}: what a buyer still owes you
local car                                        -- the getaway car, an entity: only until the game is loaded again
local scene                                      -- the people and things: {guards = {q}, set, truck, building}
local job                                        -- while you strike: {way, since, took, holding, alarmAt, out, value, crew, trades}
local crew, crewAt = {}, -1e9
local mark
local function save() vh.store.set("my", my) end
local function target() return my.plan and TARGETS[BY[my.plan.id]] end

vh.on("crew_list", function(_, v)
  if type(v) ~= "table" or type(v.members) ~= "table" then return end
  crew, crewAt = {}, vh.ticks()
  for _, m in ipairs(v.members) do if m.here then crew[#crew + 1] = m end end
end)
local function has(trade)                        -- somebody of the crew who is here and can do this
  if vh.ticks() - crewAt > 60000 then return nil end
  for _, m in ipairs(crew) do if m.trade == trade or m.second == trade then return m.name or "One of your crew" end end
end
local function here() return vh.ticks() - crewAt < 60000 and #crew or 0 end

-- ---------------------------------------------------------------------------------------------------- the plan
local function refuse()
  if vh.has("mission") and vh.mission() ~= false then return "not in a mission" end
  if my.plan then return "you are planning one already" end
  local left = math.max(my.next - S.day(), math.ceil((REST - my.lived) / 2400))
  if left > 0 then return left == 1 and "the city is still talking. Tomorrow" or "the city is still talking. " .. left .. " days" end
  return nil
end
local function unmark() if mark then vh.marker_remove(mark); mark = nil end vh.emit("guide_off", {from = ID}) end
local function show()
  unmark()
  local p = my.plan
  if not p then return end
  mark = vh.marker_add(p.at, "objective")
end
-- The game knows its roads about 400 m around you. Further away it is a real place of Map markers, and its road is looked for on the way
-- there (plan.open); without one it is a road as far off as they are known.
local KNOWN = 380
local function side(r, h) h = math.rad(h or 0) return {x = r.x + math.cos(h) * 11, y = r.y + math.sin(h) * 11, z = r.z}, h end      -- to the right of the road
local function planned(id, at, h, open)
  my.plan = {id = id, h = h, at = at, open = open}
  save(); show()
  log("planned: %s at %.0f, %.0f%s", id, at.x, at.y, open and ", its road comes later" or "")
  say(target().name .. ". Have a look at the place, it is on your map")
  return build()
end
local function roadAway(from, to, least, most)
  local p = S.me() and S.pos(S.me())
  for _ = 1, p and 24 or 0 do
    local a, far = math.random() * 2 * math.pi, from + math.random() * (to - from)
    local r, h = vh.road_near({x = p.x + math.cos(a) * far, y = p.y + math.sin(a) * far, z = p.z})
    if r and S.far(r, p) > least and S.far(r, p) < most then return r, h end
  end
end
local wish, found                                -- the job a place is looked for, and what Map markers answered
vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == ID and type(v.list) == "table" then found = v.list end end)
local function plan(id)
  local no = refuse()
  if no then return say(no) end
  if not S.me() then return end
  local r, h = roadAway(600, 1200, 500, 1300)
  if r then return planned(id, side(r, h)) end
  wish, found = id, nil
  vh.emit("place_find", {["for"] = ID, kinds = {"garage", "repair", "service", "parking", "gas", "gang"}, from = 550, to = 1250, most = 20})
  vh.after(1200, function()
    if wish ~= id then return end
    wish = nil
    if refuse() or not S.me() then return end
    local good = {}
    for _, q in ipairs(found or {}) do if type(q) == "table" and tonumber(q.x) and tonumber(q.y) then good[#good + 1] = q end end
    if #good > 0 then
      local q = good[math.random(#good)]
      return planned(id, {x = q.x, y = q.y, z = tonumber(q.ground) or S.pos(S.me()).z}, 0.0, true)
    end
    r, h = roadAway(300, 400, 240, 500)
    if r then return planned(id, side(r, h)) end
    say("no good place near you. Try it somewhere else")
  end)
end
local function settle()                          -- near enough to know the road there
  local p = my.plan
  p.open = nil
  local r, h = vh.road_near({x = p.at.x, y = p.at.y, z = p.at.z})
  if r and S.far(r, p.at) < 150 then p.at, p.h = side(r, h) end
  save(); show()
  log("its road is known: %.0f, %.0f", p.at.x, p.at.y)
end

-- ---------------------------------------------------------------------------------------------------- the scene
local function place(at, h, right, ahead, up) return {x = at.x + math.cos(h) * right - math.sin(h) * ahead, y = at.y + math.sin(h) * right + math.cos(h) * ahead, z = at.z + (up or 0)} end
local function clear(how)                        -- everybody and everything of the scene
  local s = scene
  scene = nil
  if not s then return end
  if s.prompt then vh.note_close(s.prompt) end
  for _, q in ipairs(s.guards) do S.leave(q, "over", how or "walk") end
  if s.set then S.strike(s.set) end
  if s.truck and S.there(s.truck) then vh.release(s.truck) end
  log("the scene is gone")
end
local full, lookAt = false, 0                    -- no room there: said once; when to look again
local function roomy(p)                          -- the whole scene goes to a free piece beside the same road
  if F.at(p.at) then full = false return true end
  local r = p.h
  local at, h, _, taken = F.near({x = p.at.x - math.cos(r) * 11, y = p.at.y - math.sin(r) * 11, z = p.at.z}, r, 11, 40)
  if at then
    p.at, p.h, full = {x = at.x, y = at.y, z = at.z}, h, false
    save()
    if mark then vh.marker_move(mark, p.at) end
    log("the place was taken, the scene goes %.0f m on", math.abs(S.far(at, S.pos(S.me()))))
    return true
  end
  lookAt = vh.ticks() + 3000
  if not full then
    full = true
    log("%s", tostring(taken))
    say("no room there now, other cars are in the way. It begins as soon as there is room")
  end
  return false
end
local function make()
  local p, t = my.plan, target()
  if not roomy(p) then return end
  scene = {guards = {}, building = true, since = vh.ticks()}
  local this = scene
  vh.after(0, function()
    local list = {}
    for i, x in ipairs(t.things) do list[i] = {model = x[1], at = place(p.at, p.h, x[2], x[3], -0.2), heading = p.h} end
    if #list > 0 then
      local set = S.things(list)
      if scene ~= this then return S.strike(set) end
      this.set = set
      for _, e in ipairs(set or {}) do n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", e, true) end
    end
    if t.truck then
      local key = S.model(t.truck)
      local e = key and vh.spawn_vehicle(key, {x = p.at.x, y = p.at.y, z = p.at.z + 0.5}, p.h)
      if scene ~= this then if e then vh.release(e) end return end
      this.truck = e
    end
    for i = 1, t.guards do
      vh.wait(700)
      if scene ~= this or S.room() == 0 then break end
      local q, why = S.person{model = GUARDS, at = place(p.at, p.h, ({-3.2, 3.6, 0})[i], ({2.6, -2.4, 5.5})[i]), heading = p.h + ({0.6, -2.4, 3.1})[i], pose = ({"guard", "phone", "smoke"})[i], name = "A guard"}
      if not q then log("a guard did not come: %s", tostring(why)) break end
      if scene ~= this then S.leave(q, "over", "now") return end
      this.guards[#this.guards + 1] = q
    end
    if scene ~= this then return end
    this.building = nil
    this.ok = (this.set and #this.set > 0) or this.truck ~= nil
    log("the scene: %d guards, %d things, truck %s", #this.guards, this.set and #this.set or 0, tostring(this.truck ~= nil))
    if not this.ok then
      clear("now")
      my.plan = nil; save(); unmark(); build()
      return say("the scene could not be built. Is experimental spawning on? Nothing is lost")
    end
  end)
end

-- ---------------------------------------------------------------------------------------------------- the end
local function over(good, words)                 -- good: true paid, false failed, nil called off
  local j, t = job, target()
  if not j then return end
  job = nil
  if j.prompt then vh.note_close(j.prompt) end
  vh.task_line(ID)
  clear(good and "walk" or "flee")
  unmark()
  if good ~= nil then
    my.next, my.lived = S.day() + 3, 0
    my.plan, my.tool = nil, nil
    car = nil
  end
  save()
  log("%s, %s: %s", t.id, j.way, good and "done" or good == false and "failed" or "called off")
  if good == false then vh.emit("crew_paid", {good = false, all = true}) end
  if words then say(words) end
  if good == nil and my.plan then show() end
  build()
end
local taken
vh.on("loot_taken", function(_, v) if type(v) == "table" then taken = v.id end end)
local selling = false
local TAKES = {["the crates"] = "Backroom takes the crates for you", ["the courier truck"] = "Backroom takes the courier truck for you", ["what was in the safe"] = "Backroom takes what was in the safe for you"}
local function sell()                            -- the buyer; called from a timer. What he owes is kept (my.loot) until it is paid: the account takes one booking
  local l = my.loot                              -- at a time and may refuse, and the mod may end in the middle
  if selling or type(l) ~= "table" or type(l.what) ~= "string" or (tonumber(l.value) or 0) <= 0 then return end
  selling = true
  if not l.asked then                            -- once: does Backroom take it
    local id = ID .. S.minute() .. math.random(999)
    taken = nil
    vh.emit("loot", {id = id, what = l.what, value = l.value, from = ID})
    vh.wait(1500)
    if my.loot ~= l then selling = false return end      -- a load, or the mod began anew
    l.asked = true
    if taken == id then my.loot = nil save() selling = false return say(TAKES[l.what] or TAKES["the crates"]) end
  end
  local first, cash = not l.told and not l.cashed, 0
  if not l.cashed then                           -- up to $5,000 into the wallet, once; when it is full, all of it into the bank
    l.cashed = true
    cash = math.min(5000, l.value)
    if not vh.cash_add(cash) then cash = 0 end
  end
  local rest = l.value - cash
  local ok, why = true, nil
  if rest > 0 then ok, why = vh.bank_add(rest) end
  if not ok then rest = 0 end
  l.value = l.value - cash - rest
  if cash + rest > 0 then
    vh.emit("income", {from = ID, what = l.what, sum = cash + rest, kind = "dirty", t = S.minute()})
    if first then say("a buyer pays $" .. cash + rest .. (rest > 0 and ", most of it into your account" or "")) else say("the buyer pays the rest, $" .. cash + rest) end
  end
  if l.value > 0 then
    if not l.told then l.told = true say(string.format("the buyer still owes you $%d - %s. He pays as soon as it works", l.value, tostring(why or "the account did not take it"))) end
    log("the buyer still owes $%d: %s", l.value, tostring(why))
  else my.loot = nil end
  save()
  selling = false
end
vh.every(10000, function() if my.loot and not selling and S.me() and not vh.paused() then vh.after(0, sell) end end)      -- also after a load, or when the mod is switched on again
local function win()
  local j, t = job, target()
  local w = WAYS[j.way]
  local value = math.floor(S.wage(math.min(30000, j.value * w.value)) * j.took / t.pieces / 100) * 100      -- by Economy's money balance
  local share = j.crew > 0 and math.floor(value * math.min(0.3, 0.1 * j.crew) / 100) * 100 or 0
  my.done[t.id] = (tonumber(my.done[t.id]) or 0) + 1
  my.sum = my.sum + value - share
  local at, area = my.plan.at, S.area(my.plan.at)
  local masked = vh.outfit and (vh.outfit(S.me()) or {}).mask
  local seen = j.seen and "witness" or "nobody"
  S.deed("big_job", {points = j.way == "quiet" and -2 or j.way == "fast" and -5 or -8, seen = seen, at = at, area = area})
  vh.emit("offence", {id = ID .. S.minute(), from = ID, what = "Robbery: " .. t.name:lower(), masked = masked == true, grade = 3, seen = seen, evidence = math.max(25, w.evidence - (masked and 15 or 0)), who = "you", fine = S.cost(2500), area = area, day = S.day()})
  S.news(({quiet = "Something is missing in " .. area .. ", and nobody noticed when", fast = "A robbery in " .. area .. " took less than two minutes", loud = "Shots in " .. area .. ": robbers get away"})[j.way], {kind = "crime", big = true, area = area})
  if value - share > 0 then my.loot = {value = value - share, what = ({crates = "the crates", truck = "the courier truck", safe = "what was in the safe"})[t.id]} end      -- kept with the store by over()
  over(true, share > 0 and string.format("away with it. $%d for the crew, the rest is yours", share) or "away with it")
  if share > 0 then vh.emit("crew_paid", {good = true, all = true}) end
  vh.after(0, sell)
end

-- ---------------------------------------------------------------------------------------------------- the strike
local function stars(count)
  if job.starred or count == 0 then return end
  job.starred = true
  vh.emit("police_called", {from = ID})
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) < count then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", S.me(), count) end
  log("%d stars, as announced", count)
end
local function fight()
  for _, q in ipairs(scene and scene.guards or {}) do
    if not q.over and not q.up and S.alive(q.ped) then
      S.still(q.ped)
      vh.give_weapon(q.ped, "weapon_pistol")
      n("TASK::TASK_COMBAT_PED", q.ped, S.me(), 0, 0, 0, 0)
    end
  end
end
local function start(way)
  local t, w = target(), WAYS[way]
  if not scene or scene.building or job then return end
  if scene.prompt then vh.note_close(scene.prompt); scene.prompt = nil end
  local now = vh.ticks()
  job = {way = way, since = now, took = 0, held = 0, crew = here(), value = math.random(t.low // 100, t.high // 100) * 100, carOk = car ~= nil and S.there(car)}
  if w.alarm then job.alarmAt = now + (w.alarm + (way == "fast" and my.plan.photo and 20 or 0)) * 1000 end
  if has("talker") and way == "quiet" then job.talkTill = now + 60000; say(has("talker") .. " asks the guards for the way. One minute") end
  log("strike: %s, %s, crew %d, tool %s, photos %s, car %s", t.id, way, job.crew, tostring(my.tool == true), tostring(my.plan.photo == true), tostring(job.carOk))
  if way == "loud" then fight(); stars(w.stars) end
  if way ~= "quiet" then job.seen = true end
  O.look()                                       -- the others hear of it at once: no fare, no parcel, no visitor meanwhile
  say(way == "quiet" and "keep out of their sight" or way == "fast" and "aim at the guards, then to " .. t.piece or "go")
  build()
end
local function ask()
  local t = target()
  if not scene or scene.building or job then return end
  if O.why() then return say(O.why()) end  -- a fare in the car, a parcel on the seat: first that
  vh.emit("crew_ask", {})
  local h = S.hour()
  local dark = h >= 22 or h < 5
  vh.after(300, function()
    if not scene or job or scene.panel then return end
    local this = scene
    local options = {}
    for i, id in ipairs({"quiet", "fast", "loud"}) do options[i] = {id = id, text = WAYS[id].name, right = WAYS[id].stars == 0 and "no stars" or "up to " .. WAYS[id].stars .. " stars", why = id == "quiet" and not dark and "Only between 22:00 and 5:00" or nil} end
    this.panel = vh.decide{title = t.name, text = "Quietly: nobody may see you. Fast: 2 stars if you are still here after the alarm. Loudly: they shoot, 3 stars at once, a fifth more money.",
      note = here() > 0 and here() .. " of your crew are with you." or "You are alone.", options = options, confirm = "Go", cancel = "Not yet", seconds = 60, on_answer = function(id)
      this.panel = nil
      if id and scene == this then start(id) end
    end}
  end)
end
-- What you wear (in testing): among guards somebody in a guard's clothes is one of them, an officer or a fire fighter has a reason to be there.
-- Closer than "near" they look twice, and it takes "times" as long until they are sure. With a weapon in the hand it helps nothing.
local CLOTHES = {guard = {name = "a guard", near = 4, times = 3}, police = {name = "the police", near = 7, times = 2}, fire = {name = "the fire service", near = 7, times = 2}}
local function clothes() local o = vh.outfit and vh.outfit(S.me()) return type(o) == "table" and CLOTHES[o.uniform] or nil end
-- Quiet: does one of them see you? In front of them to 14 m, behind them to 3; a weapon in the hand doubles it.
local function seesYou(q, p)
  local g = S.pos(q.ped)
  local d = S.far(g, p)
  local h = n("ENTITY::GET_ENTITY_HEADING", q.ped)
  local front = d > 0.1 and ((p.x - g.x) * -math.sin(h) + (p.y - g.y) * math.cos(h)) / d > 0.2
  local weapon = vh.weapon(S.me())
  local armed = weapon and weapon ~= 0 and weapon ~= vh.joaat("weapon_unarmed") and weapon ~= 0x5595784F
  local worn = not armed and clothes() or nil
  local reach = (front and (worn and worn.near or 14) or 3) * (armed and 1.6 or 1)
  if job.talkTill and vh.ticks() < job.talkTill then reach = reach * 0.4 end
  return d < reach and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", q.ped, S.me(), true, false) == true, 4 * (worn and worn.times or 1)      -- and how many seconds until they are sure
end
local function guards(now, p)
  local free = 0
  local me = S.me()
  for _, q in ipairs(scene.guards) do
    if not q.over and S.alive(q.ped) and not q.up then
      free = free + 1
      if job.way == "quiet" then
        local sees, sure = seesYou(q, p)
        q.doubt = sees and (q.doubt or 0) + 1 or 0
        if q.doubt == 1 then say(sure > 4 and "a guard looks at your clothes. Do not stand there for long" or "a guard looks over. Out of sight, now") end
        if q.doubt >= sure then
          job.seen, job.way = true, "fast"
          job.alarmAt = now + 45000
          say("they have seen you. The alarm comes in 45 seconds, then 2 stars")
          log("seen")
          return free
        end
      elseif job.way == "fast" and S.far(S.pos(q.ped), p) < 20 and n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), q.ped) then
        q.up = true
        S.still(q.ped)
        vh.hands_up(q.ped, -1, me)
        log("a guard gives up")
      end
    end
  end
  return free
end
local function strikeStep(now, me, p)
  local j, t = job, target()
  local d = S.far(p, my.plan.at)
  local function line(left, right, part, warn) vh.task_line(ID, {left = text(left, 90), right = right, progress = part, warn = warn}) end
  if not j.out then
    local free = guards(now, p)
    if j.alarmAt and now >= j.alarmAt and d < 150 then stars(WAYS[j.way].stars) end
    local alarm = j.alarmAt and not j.starred and math.max(0, (j.alarmAt - now) // 1000) or nil
    if d > 200 then
      if j.took > 0 then j.out = true else return over(false, "you left without anything") end
    elseif j.took < t.pieces then
      local need = t.hold[my.tool and 2 or 1]
      local close
      if t.truck then
        close = scene.truck and S.car(me) == scene.truck
        if not S.there(scene.truck) then return over(false, "the truck is gone") end
        need = 1
      else
        local x = t.things[t.id == "safe" and 1 or j.took + 1]
        close = S.far(p, place(my.plan.at, my.plan.h, x[2], x[3])) < 3.2 and not S.car(me)
      end
      local blocked = j.way ~= "quiet" and free > 0 and not t.truck
      if close and not blocked then
        if j.held == 0 and not t.truck then S.pose(me, "box_down") end
        j.held = j.held + 1
        if j.held >= need then
          j.held, j.took = 0, j.took + 1
          if not t.truck then S.still(me) end
          log("piece %d of %d", j.took, t.pieces)
          if j.took < t.pieces then say(j.took .. " of " .. t.pieces .. ". You may leave whenever you like")
          else j.out = true; j.outAt = now; say(t.truck and "bring it 800 m away and lose everybody" or "that is everything. Get away") end
        end
      else j.held = 0 end
      line(blocked and "Guards still in the way: " .. free or "Get " .. t.piece, alarm and "alarm " .. alarm .. " s" or j.took .. " of " .. t.pieces, j.held / need, alarm and alarm < 20)
    end
    if not j.out then return end
    j.outAt = j.outAt or now
  end
  -- away: far enough, and nobody behind you
  local wanted = n("PLAYER::GET_PLAYER_WANTED_LEVEL", me)
  local far = t.truck and 800 or 500
  if j.alarmAt and not j.starred and now >= j.alarmAt and d < 150 then stars(WAYS[j.way].stars) end
  if d > 130 and scene and #scene.guards > 0 then for _, q in ipairs(scene.guards) do S.leave(q, "over") end scene.guards = {} end
  if t.truck then
    if not scene or not S.there(scene.truck) then return over(false, "the truck is gone") end
    if S.car(me) ~= scene.truck then
      j.lost = j.lost or now
      if S.far(S.pos(scene.truck), p) > 250 or now - j.lost > 180000 then return over(false, "the truck stayed behind") end
    else j.lost = nil end
  end
  local limit = (420 + (j.carOk and 120 or 0) + (has("driver") and 60 or 0)) * 1000
  if now - j.outAt > limit then return over(false, "it took too long. The buyer has gone") end
  line(wanted > 0 and "Lose the police" or "Get away: " .. math.max(0, math.floor(far - d)) .. " m", math.ceil((limit - (now - j.outAt)) / 60000) .. " min", math.min(1, d / far), wanted > 0)
  if d > far and wanted == 0 and (not t.truck or S.car(me) == scene.truck) then win() end
end

-- ---------------------------------------------------------------------------------------------------- once a second
local watched, crewAsked = 0, -1e9
local function photographed(how)
  if not my.plan or my.plan.photo then return end
  my.plan.photo = true
  save()
  say(how .. ". You know where they stand, and the alarm comes later")
  build()
end
vh.on("photo", function(_, v)
  if type(v) == "table" and my.plan and not job and tonumber(v.x) and tonumber(v.y) and scene and S.far(v, my.plan.at) < 25 then photographed("good photos") end
end)
local gunsAt = -1e9
local function tick(now)
  local me = S.me()
  if not me or not my.plan then return end
  if vh.has("mission") and vh.mission() ~= false then
    if job then over(nil, "called off: you have something else to do") elseif scene then clear("walk") end
    return
  end
  if job and not S.alive(me) then return over(false, "it is over. The city will talk for three days") end
  local p = S.pos(me)
  if my.plan.open and S.far(p, my.plan.at) < KNOWN then settle() end
  local d = S.far(p, my.plan.at)
  if job then
    if now - gunsAt > 3000 then gunsAt = now; vh.emit("guns_free", {from = ID}) end      -- a job asks for no gun permit
    if now - crewAsked > 15000 then crewAsked = now; vh.emit("crew_ask", {}) end
    return strikeStep(now, me, p)
  end
  if not scene then
    if d > 170 then full = false end
    if d < 95 and now >= lookAt and S.free() then make() end
    return
  end
  if scene.building then return end
  if d > 170 then return clear("now") end
  local lost = 0
  for _, q in ipairs(scene.guards) do if q.over then lost = lost + 1 end end
  if lost > 0 and d > 100 then return clear("now") end      -- built again when you come back
  if d < 60 and not scene.prompt then scene.prompt = vh.prompt{text = "Plan the strike", on_use = ask}
  elseif d > 80 and scene.prompt then vh.note_close(scene.prompt); scene.prompt = nil end
  if d > 15 and d < 60 and not my.plan.photo then            -- without Photo mode: half a minute of looking
    watched = watched + 1
    if watched >= 30 then watched = 0; photographed("you have watched them long enough") end
  else watched = 0 end
end

-- ---------------------------------------------------------------------------------------------------- the page
page = vh.page("Big jobs")
local receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {      -- an older save gives the money back
  tool = {has = function() return my.tool == true end, undo = function() my.tool = nil; save(); build() end},
})
local priced                                     -- S.cost(1000) when the rows were written
build = function()
  priced = S.cost(1000)
  page:clear()
  local t = target()
  page:section("The job")
  page:status("Now", function()
    if job then return target().name .. ", " .. WAYS[job.way].name:lower() end
    if my.plan then return target().name .. " is planned" end
    return refuse() or "nothing planned"
  end)
  if job then
    page:action("Call it off", function() over(nil, "called off. Nothing is lost") end)
  elseif t then
    page:info(t.text)
    page:status("Getaway car", function() return car and S.there(car) and "ready" or "none. Two minutes more with one" end)
    page:status("Tool", function() return my.tool and "ready" or "none. It halves the work" end)
    page:status("Photos", function() return my.plan and my.plan.photo and "ready" or "none. Take one there, or watch for half a minute" end)
    page:status("Clothes", function() local c = clothes() return c and "ready: you look like " .. c.name or "none. A guard's uniform helps most, the police or the fire service a little" end)
    page:help("For the quiet way: guards look twice only when you are close, and they take longer to be sure. A weapon in your hand spoils it.")
    page:status("Your crew", function() return here() == 0 and "nobody here" or here() .. " here, a tenth each" end)
    if not my.tool then
      page:action("Buy the tool, $" .. S.cost(400), function()
        local ok, no = vh.cash_take(S.cost(400))
        if not ok then return say("not bought: " .. tostring(no)) end
        vh.emit("expense", {from = ID, what = "a tool for a big job", sum = S.cost(400), kind = "dark", t = S.minute()})
        my.tool = true; save(); say("the tool is in the bag"); build()
        receipts.bought("tool", S.cost(400), "The tool for big jobs")
      end)
    end
    page:action("This is the getaway car", function()
      local v = S.me() and S.car(S.me())
      if not v then return say("sit in it first") end
      car = v
      say("noted. It has to last until you are away")
    end)
    page:action("Show me the way", function() local a = my.plan and my.plan.at; if a then vh.emit("guide_to", {name = target().name, x = a.x, y = a.y, z = a.z, from = ID}) end end)
    page:action("Strike", function() if scene and not scene.building then ask() else say("go there first") end end)
    page:help("Or use the prompt at the place. How many stars each way brings is said before you choose.")
    page:action("Drop the plan", function() clear("walk"); my.plan = nil; save(); unmark(); say("dropped. The tool stays yours"); build() end)
  else
    for _, x in ipairs(TARGETS) do
      page:action(x.name, function() plan(x.id) end)
      page:help(x.text .. string.format(" $%d to $%d, %d guards.", x.low, x.high, x.guards))
    end
  end
  page:section("Record")
  for _, x in ipairs(TARGETS) do page:status(x.name .. ", done", function() return (tonumber(my.done[x.id]) or 0) .. " times" end) end
  page:status("Your share so far", function() return "$" .. my.sum end)
  page:info("Once in three game days, with two hours of play in between. Less money while Economy balances it. The loot goes through Backroom when it buys, otherwise through a buyer of our own. In testing: no job has been played in the game yet.")
end
build()
if my.plan then show() end
vh.every(1000, function() tick(vh.ticks()) end)
vh.every(1000, function() if S.cost(1000) ~= priced then build() end end)      -- what life costs changes with Economy, and the tool has its price on the row
vh.every(30000, function() if my.lived < REST and not vh.paused() then my.lived = my.lived + 30; save() end end)
vh.every(30000, function() if my.plan and not job then vh.emit("crew_ask", {}) end end)
vh.every(300000, function() if not my.plan then build() end end)
vh.on("day_ask", function() if my.next == S.day() and my.lived >= REST then vh.emit("day_line", {from = "Big jobs", text = "the city has calmed down. A big job is possible again"}) end end)
vh.on("custody", function(_, v)                  -- in a cell: the strike is over, a plan waits outside
  if type(v) == "table" and v.on == true then if job then over(false, "they have you. The city will talk for three days") else clear("now") end end
end)
vh.on("player_spawned", function()
  car = nil
  if job then over(nil) else clear("now") end
end)
vh.on_stop(function() if job then over(nil) end clear("walk") unmark() end)
O.watch(function() return job ~= nil end, "strike")
