-- Photo mode, second file: the shutter. What is in the picture and how well, orders with a mark from 1 to 5, an album as a list, evidence
-- for other mods, and a famous person who does not want to be photographed. A mod cannot save a real picture: take that with your own key.
--   local P = load(vh.read_file("studio.lua"), "=photo-studio")()(vh, S, C)    C: what main.lua hands over, see there
-- Events: "photo" {what, who, x, y, z, area, mark, near} with every shutter: what is person, car, animal, crash, fight, body or place; near:
-- close enough to read a plate. "job_ask" -> "job_offer", "job_take", "job_over" (part Work), "docs_ask" -> "docs".
return function(vh, S, C)
  local P = {}
  local A = load(vh.read_file("animals.lua"), "=animals")()
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log("photo mode: " .. string.format(...)) end
  local say = C.say
  local PAY = {150, 300, 450, 650, 900}
  P.pay = PAY

  -- ---------------------------------------------------------------- what stands in the picture
  local function camera() local c = n("CAM::GET_FINAL_RENDERED_CAM_COORD"); if c and (c.x ~= 0 or c.y ~= 0) then return c end return S.pos(S.me()) end
  local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
  -- Where it is on the screen: {size = part of the picture's height, x, y, far}; nil: not in the picture.
  function P.frame(at, low, high, wide)
    local ax, ay = vh.world_to_screen(at.x, at.y, at.z + low)
    local bx, by = vh.world_to_screen(at.x, at.y, at.z + high)
    if not ax or not bx then return nil end
    local f = {x = (ax + bx) / 2, y = (ay + by) / 2, far = dist(at, camera())}
    f.size = math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2) * (wide or 1)
    if f.x < 0.02 or f.x > 0.98 or f.y < 0.02 or f.y > 0.98 then return nil end
    return f
  end
  local BODY = {person = {-0.95, 0.8}, body = {-0.4, 0.4, 2}, fight = {-0.95, 0.8}, animal = {-0.4, 0.5}, car = {-0.6, 0.9, 1.6}, crash = {-0.6, 0.9, 1.6}, place = {0, 8}}
  -- how large it should be for a good picture: too small below the first, best from the second to the third, cut off above the fourth
  local SIZE = {person = {0.12, 0.35, 0.85, 1.1}, body = {0.08, 0.2, 0.8, 1.2}, fight = {0.12, 0.3, 0.85, 1.1}, animal = {0.03, 0.1, 0.7, 1.0}, car = {0.08, 0.2, 0.7, 1.0}, crash = {0.08, 0.18, 0.8, 1.1}, place = {0.05, 0.15, 0.9, 1.4}}
  P.size = SIZE
  function P.judge(kind, f)                       -- -> 0 to 5 and what is wrong with it
    if not f then return 0, {"It is not in the picture"} end
    local s, mark, why = SIZE[kind], 5, {}
    if f.size < s[1] then return 1, {"Too small. Go closer"} end
    if f.size > s[4] then mark = mark - 2; why[#why + 1] = "It does not fit into the picture"
    elseif f.size > s[3] then mark = mark - 1; why[#why + 1] = "A little too close"
    elseif f.size < s[2] then mark = mark - (f.size < (s[1] + s[2]) / 2 and 2 or 1); why[#why + 1] = "Still too small" end
    local off = math.sqrt((f.x - 0.5) ^ 2 + (f.y - 0.5) ^ 2)
    if off > 0.33 then mark = mark - 2; why[#why + 1] = "At the edge of the picture" elseif off > 0.2 then mark = mark - 1; why[#why + 1] = "Not quite in the middle" end
    if f.hidden then mark = mark - 2; why[#why + 1] = "Something stands in front of it" end
    return math.max(1, mark), why
  end
  local function name(e) return string.lower(vh.model_name(vh.model_key(e) or 0) or "") end
  P.made = {}                                     -- people this mod made, by tostring: the menu counts whoever a script made as one of the story's
  local function ours(p) return P.made[tostring(p)] or P.star and P.star.q and P.star.q.ped == p end
  local function carName(v)                       -- the word of the model, as a name: "sultan" is a Sultan; one with a line in it is no name
    local s = vh.model_name(vh.model_key(v) or 0)
    return s and not s:find("_") and (s:gsub("^%l", string.upper)) or "A car"
  end
  function P.look()                               -- everything there is to photograph: {{what, who, e, at, f, mark, why, label}, ...}
    local me, list = S.me(), {}
    local function add(what, e, label)
      local at, b = S.pos(e), BODY[what]
      local f = P.frame(at, b[1], b[2], b[3])
      if not f or f.far > 250 then return end
      f.hidden = n("ENTITY::IS_ENTITY_OCCLUDED", e) == true
      local mark, why = P.judge(what, f)
      list[#list + 1] = {what = what, e = e, who = tostring(e), at = at, f = f, mark = mark, why = why, label = label}
    end
    for _, p in ipairs(vh.nearby_people(120, 48)) do
      if p ~= me and S.there(p) and not S.car(p) then
        local a = A.of(name(p))
        if a then add("animal", p, a[2])
        elseif not ours(p) and vh.story_person(p) then list.story = true
        elseif n("PED::IS_PED_HUMAN", p) then
          local dead = n("ENTITY::IS_ENTITY_DEAD", p)
          add(dead and "body" or n("PED::IS_PED_IN_MELEE_COMBAT", p) and "fight" or "person", p, P.star and P.star.q and P.star.q.ped == p and P.star.name or dead and "Somebody on the ground" or "A person")
        end
      end
    end
    for _, v in ipairs(vh.nearby_vehicles(120, 24)) do
      if v ~= S.car(me) or C.free() then
        local broken = (n("VEHICLE::GET_VEHICLE_BODY_HEALTH", v) or 1) < 0.7
        add(broken and "crash" or "car", v, broken and "A crashed car" or carName(v))
      end
    end
    table.sort(list, function(a, b) return a.mark * 10 + math.min(9, a.f.size * 10) > b.mark * 10 + math.min(9, b.f.size * 10) end)
    return list
  end

  -- ---------------------------------------------------------------- the orders
  local function night(h) return h >= 20 or h < 5 end
  local ORDERS = {
    {id = "street", client = "Vice Style", title = "Somebody with style", text = "One person from the street, from head to toe", what = "person", ok = function() return true end},
    {id = "night", client = "Vice Style", title = "The city at night", text = "A person between 20:00 and 5:00", what = "person", ok = function(s) return night(s.hour), "It has to be night" end},
    {id = "rain", client = "Leonida Weekly", title = "Somebody in the rain", text = "A person while it rains", what = "person", ok = function(s) return s.rain, "It has to rain" end},
    {id = "house", client = "Shoreline Homes", title = "A house that sells", text = "The marked building by day and without rain, the whole of it", what = "place", ok = function(s) return s.hour >= 7 and s.hour < 19 and not s.rain, "By day and dry" end},
    {id = "fast", client = "Redline Racing", title = "A car at speed", text = "A car faster than 60 {kph}, large in the picture", what = "car", ok = function(s) return (s.speed or 0) > 16.6, "The car is too slow" end},
    {id = "car", client = "Redline Racing", title = "Ten years of sheet metal", text = "Any car that stands still", what = "car", ok = function(s) return (s.speed or 0) < 1, "The car has to stand" end},
    {id = "animal", client = "Marshland Animal Park", title = "Something wild", text = "A wild animal, whichever", what = "animal", ok = function() return true end},
    {id = "early", client = "Marshland Animal Park", title = "Before anybody is up", text = "A wild animal between 5:00 and 9:00", what = "animal", ok = function(s) return s.hour >= 5 and s.hour < 9, "Between 5:00 and 9:00" end},
    {id = "star", client = "Vice Gossip", title = "The famous face", text = "A picture of somebody who does not want one. There is a bodyguard", what = "person", star = true, ok = function(s) return s.star, "That is not the famous one" end},
  }
  P.orders = ORDERS
  local BY = {}
  for _, o in ipairs(ORDERS) do BY[o.id] = o end
  local book = vh.store.get("orders", {})         -- {day, done = {id = day}, count, best}
  if type(book.done) ~= "table" then book.done = {} end
  book.count, book.sum = tonumber(book.count) or 0, tonumber(book.sum) or 0
  local job                                       -- {o, since, till, at, name, tries, mark, title}
  local spots = {}
  local lines = {}                                -- id -> the line at the top as it was told last, told again in between (P.retell)
  local function line(id, l) lines[id] = l vh.task_line(id, l) end
  function P.retell() for id, l in pairs(lines) do vh.task_line(id, l) end end
  function P.job() return job end
  function P.book() return book end
  vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == "photo-mode" and type(v.list) == "table" then spots = v.list end end)
  local function text(o) local t = o.text; if vh.units() == "imperial" then return (t:gsub("60 {kph}", "40 mph")) end return (t:gsub("{kph}", "kph")) end
  P.text = text
  function P.offers()                             -- three a game day, the same ones all day
    local list, day = {}, S.day()
    for i = 0, #ORDERS - 1 do
      local o = ORDERS[(day * 3 + i) % #ORDERS + 1]
      if #list < 3 and book.done[o.id] ~= day and not (o.what == "place" and #spots == 0) then list[#list + 1] = o end
    end
    return list
  end
  function P.why() if job then return "You have an order already" end if not S.free() then return "Not now" end end
  local function endJob(good, pay, stars, quiet)  -- quiet: another save is there already, its record hears nothing of this order
    local j = job
    job = nil
    if j.mark then vh.marker_remove(j.mark) end
    if j.panel then vh.note_close(j.panel) end
    line("photo")
    vh.emit("guide_off", {from = "photo-mode"})
    if j.o.star then P.endStar() end
    if not quiet then vh.emit("job_over", {from = "photo-mode", id = j.o.id, title = j.o.title, pay = pay or 0, good = good, stars = stars or 0, minutes = (vh.ticks() - j.since) // 60000}) end
    C.build()
  end
  function P.take(id)
    local o, why = BY[id], P.why()
    if not o then return end
    if why then return say(why) end
    job = {o = o, since = vh.ticks(), till = vh.ticks() + 1500000, tries = 0}
    if o.what == "place" then
      local s = spots[math.random(#spots)]
      if not s then job = nil return say("no building near you is for sale") end
      job.at, job.name = {x = s.x, y = s.y, z = tonumber(s.ground) or tonumber(s.z) or S.pos(S.me()).z}, s.name
      job.mark = vh.marker_add(job.at, "objective")
      vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = job.at.z, from = "photo-mode"})
    elseif o.star then
      if not P.startStar() then job = nil return end
    end
    log("order %s", id)
    say(o.client .. ": " .. text(o) .. ". 25 minutes")
    C.build()
  end
  function P.drop() if job then endJob(false, 0, 0); say("the order is given back") end end
  local function hand()                           -- the picture is sent
    local j = job
    if not j or not j.best then return end
    local mark = j.best
    local sum = S.wage(PAY[mark])
    local ok, why = vh.cash_add(math.min(5000, sum))
    if not ok then ok, why = vh.bank_add(math.min(5000, sum)) end      -- a full wallet: into the account
    if not ok then j.handAt = vh.ticks() + 30000 return say("not paid: " .. tostring(why)) end
    vh.emit("income", {from = "photo-mode", what = "a picture for " .. j.o.client, sum = sum, kind = "wage"})
    book.done[j.o.id], book.count, book.sum = S.day(), book.count + 1, book.sum + sum
    book.top = math.max(tonumber(book.top) or 0, mark)
    vh.store.set("orders", book)
    if mark == 5 then S.news(j.o.client .. " prints a picture everybody talks about: " .. j.o.title:lower(), {kind = "people"}) end
    say(j.o.client .. ": " .. mark .. " of 5, $" .. sum)
    endJob(true, sum, mark)
  end
  P.hand = hand

  -- ---------------------------------------------------------------- the shutter
  local album = vh.store.get("album", {})
  function P.album() return album end
  local WEEK = {"Clear", "Rain"}
  local function weather() return n("MISC::GET_RAIN_LEVEL") > 0.15 end
  -- where the camera stood, and where it looked (degrees): for the same picture once more
  function P.stand()
    local c, r = camera(), n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
    return c and {x = c.x, y = c.y, z = c.z, look = type(r) == "table" and tonumber(r.z) and math.deg(r.z) or nil} or nil
  end
  -- Before and after: a place from the album once more, at another time. pairs_ holds both sides, so that it outlives the album's thirty.
  local again = vh.store.get("again", nil)
  if type(again) ~= "table" or type(again.from) ~= "table" then again = nil end
  local sides = vh.store.get("pairs", {})
  function P.again() return again end
  function P.sides() return sides end
  function P.stopAgain()
    if again then again = nil; vh.store.set("again", nil); line("again"); vh.emit("guide_off", {from = "photo-mode"}) C.build() end
  end
  function P.goAgain(i)
    local a = album[i]
    if not a or type(a.from) ~= "table" then return say("the place of this picture was not kept. Take a new one") end
    if job then return say("finish your order first") end
    again = {what = a.what, area = a.area, day = a.day, hour = a.hour, wet = a.wet, mark = a.mark, from = a.from}
    vh.store.set("again", again)
    vh.emit("guide_to", {name = a.what, x = a.from.x, y = a.from.y, z = a.from.z, from = "photo-mode"})
    say("go back to where you stood, and press the shutter there")
    C.build()
  end
  local function other()                          -- is it another time or another weather than before?
    local h = math.abs(S.hour() - (tonumber(again.hour) or 0))
    return S.day() ~= again.day or math.min(h, 24 - h) >= 3 or weather() ~= (again.wet == true)
  end
  local function second()                         -- the shutter at the old place: true when the picture was meant for the pair
    local at = P.stand()
    local far = at and S.far(at, again.from) or 999
    if far > 60 then return false end
    if far > 8 then say("a little further: you stood " .. (vh.units() == "imperial" and math.floor(far * 1.0936) .. " yd" or math.floor(far) .. " m") .. " from here") return true end
    if at.look and again.from.look and math.abs((at.look - again.from.look + 180) % 360 - 180) > 30 then say("the place is right. Look the other way") return true end
    if not other() then say("nothing has changed yet. Come back three hours later, on another day or in the rain") return true end
    table.insert(sides, 1, {what = again.what, area = again.area, a = {day = again.day, hour = again.hour, wet = again.wet}, b = {day = S.day(), hour = S.hour(), wet = weather()}})
    sides[13] = nil
    vh.store.set("pairs", sides)
    log("before and after: %s, %d days between", again.what, S.day() - (tonumber(again.day) or 0))
    vh.emit("diary_line", {from = "photo-mode", text = "The same picture once more. Something is always different"})
    P.stopAgain()
    say("before and after: both stand side by side in the album")
    return true
  end
  function P.side(p)                              -- "12:00, clear | 21:00, rain, 3 days later"
    local function one(x) return string.format("%02d:00, %s", tonumber(x.hour) or 0, WEEK[x.wet and 2 or 1]:lower()) end
    local d = (tonumber(p.b.day) or 0) - (tonumber(p.a.day) or 0)
    return one(p.a) .. " | " .. one(p.b) .. ", " .. (d <= 0 and "the same day" or d == 1 and "one day later" or d .. " days later")
  end
  vh.on("save_loaded", function()
    album, sides, again = vh.store.get("album", {}), vh.store.get("pairs", {}), vh.store.get("again", nil)
    if type(again) ~= "table" or type(again.from) ~= "table" then again = nil end
    C.build()
  end)
  local function keep(shot, area)
    table.insert(album, 1, {what = shot.label, area = area, day = S.day(), hour = S.hour(), wet = weather(), mark = shot.mark, order = shot.order, from = P.stand()})
    album[31] = nil
    vh.store.set("album", album)
  end
  function P.line(a)
    local ago = S.day() - (tonumber(a.day) or 0)
    return string.format("%s, %s, %02d:00, %s, %d of 5", tostring(a.area), ago <= 0 and "today" or ago == 1 and "yesterday" or ago .. " days ago", tonumber(a.hour) or 0, WEEK[a.wet and 2 or 1]:lower(), tonumber(a.mark) or 0)
  end
  local lastShot = -1e9
  function P.shoot()
    local now, me = vh.ticks(), S.me()
    if not me or now - lastShot < 700 then return end
    lastShot = now
    if vh.has("mission") and vh.mission() == true then return say("not in a mission") end
    if again and not job and second() then return end
    local list = P.look()
    local best = list[1]
    local j = job
    if j then
      best = nil
      if j.at then
        local f = P.frame(j.at, BODY.place[1], BODY.place[2])
        if f and f.far > 120 then f.size = 0 end
        local mark, why = P.judge("place", f)
        if f then best = {what = "place", who = j.name, at = j.at, f = f, mark = mark, why = why, label = j.name} end
      else
        for _, x in ipairs(list) do
          if x.what == j.o.what and (not j.o.star or P.star and P.star.q and x.e == P.star.q.ped) then best = x break end
        end
      end
    end
    if not best then
      if list.story then return say("the people of the story do not want that, choose somebody else") end
      return say(j and "that is not what " .. j.o.client .. " wants: " .. text(j.o) or "nothing to see in this picture")
    end
    local area = S.area(best.at)
    vh.emit("photo", {what = best.what, who = best.who, x = best.at.x, y = best.at.y, z = best.at.z, area = area, mark = best.mark, near = best.f.far < 12, name = best.label})
    log("%s, %.0f m, size %.2f at %.2f, %.2f: %d of 5", best.what, best.f.far, best.f.size, best.f.x, best.f.y, best.mark)
    C.seen()
    if not j then keep(best, area); return say(best.label .. ", " .. best.mark .. " of 5" .. (best.why[1] and ". " .. best.why[1] or "")) end
    local ok, why = j.o.ok({hour = S.hour(), rain = weather(), speed = best.e and n("ENTITY::GET_ENTITY_SPEED", best.e) or 0, star = j.o.star and true or false})
    if not ok then return say(why) end
    j.tries, best.order = j.tries + 1, j.o.client
    keep(best, area)
    j.best = math.max(j.best or 0, best.mark)
    if j.o.star then P.star.got = math.max(P.star.got or 0, best.mark); return say("Got it, " .. best.mark .. " of 5. Now get away from the bodyguard") end
    if j.best == 5 then return hand() end
    j.ask = best.mark .. " of 5. " .. (best.why[1] or "Good") .. ". Your best one: " .. j.best .. " of 5, $" .. S.wage(PAY[j.best]) .. "."
    if not C.active() then P.ask() end               -- while photo mode hides everything the question waits
  end
  function P.ask()
    local j = job
    if not j or not j.ask then return end
    if j.panel then vh.note_close(j.panel) end
    j.panel = vh.call{name = j.o.client, text = j.ask, yes = "Send the best one", no = "Try again", seconds = 20,
      on_answer = function(id) if job ~= j then return end j.panel = nil; if id == "yes" then hand() end end}
    j.ask = nil
  end

  -- ---------------------------------------------------------------- the famous one: posed for you, with somebody who watches
  local FACES = {{"Lena Vox", "a_f_y_aa_nightlife_casual_mixed_mid_00"}, {"Rico Marlowe", "a_m_y_aa_localnightlife_casual_mixed_mid_00"}, {"Tam Delacroix", "a_m_y_aa_streetwear_casual_mixed_mid_00"}}
  function P.startStar()
    if S.room() < 2 then say("nobody famous is out just now, there are too many people around") return false end
    local p = S.pos(S.me())
    local spot, h
    for _ = 1, 10 do
      local a = math.random() * 2 * math.pi
      local r, turn = vh.road_near({x = p.x + math.cos(a) * 180, y = p.y + math.sin(a) * 180, z = p.z})
      if r and S.far(r, p) > 90 and S.far(r, p) < 320 then spot, h = r, math.rad(turn or 0) break end
    end
    if not spot then say("no road near you") return false end
    local f = FACES[math.random(#FACES)]
    P.star = {name = f[1], model = f[2], at = {x = spot.x + math.cos(h) * 6, y = spot.y + math.sin(h) * 6, z = spot.z}, h = h}      -- to the right of the road
    P.star.mark = vh.marker_add(P.star.at, "objective")
    vh.emit("guide_to", {name = f[1], x = spot.x, y = spot.y, z = spot.z, from = "photo-mode"})
    return true
  end
  function P.endStar()
    local s = P.star
    P.star = nil
    if not s then return end
    if s.mark then vh.marker_remove(s.mark) end
    if s.panel then vh.note_close(s.panel) end
    if s.q then S.leave(s.q, "over") end
    if s.guard then S.leave(s.guard, "over") end
  end
  local function deleteIt()
    if job then job.best = nil end
    if P.star then P.star.got, P.star.angry = nil, nil; S.pose(P.star.guard.ped, "guard") end
  end
  local function caught(s)
    if s.panel then return end
    s.panel = vh.talk{ped = s.guard.ped, name = "The bodyguard", text = "Delete that. Now.", seconds = 15, options = {
      {id = "delete", text = "Fine. It is gone"}, {id = "pay", text = "Would this change your mind?", right = "$" .. S.cost(120)}, {id = "no", text = "No"}}, on_answer = function(id)
      s.panel = nil
      if P.star ~= s then return end
      if id == "pay" then
        local ok, why = vh.cash_take(S.cost(120), "The bodyguard")
        if ok then s.paid = true; vh.emit("expense", {from = "photo-mode", what = "the bodyguard", sum = S.cost(120), kind = "dark"}); say("the bodyguard looks the other way"); return hand() end
        say("not paid: " .. tostring(why))        -- and the picture goes, as he asked
      end
      if id == "no" and not s.no then
        s.no, s.angry = true, vh.ticks()          -- half a minute to get 50 m away
        return say("run: 50 m away and the picture is yours")
      end
      deleteIt()
      say("the picture is deleted. You can try again")
    end}
  end
  local function starStep(now, me)
    local s = P.star
    if not s then return end
    local here = S.pos(me)
    if not s.q then
      if s.making or S.far(here, s.at) > 70 then return end
      s.making = true
      vh.after(0, function()
        local q, why = S.person{model = {s.model}, at = s.at, heading = s.h, pose = "phone", name = s.name}
        if P.star ~= s then if q then S.leave(q, "over", "now") end return end
        if not q then say("the famous one did not come (" .. tostring(why) .. ")"); if job then endJob(false, 0, 0) end return end
        vh.wait(400)
        s.q = q
        s.guard = S.person{model = {"s_m_x_privatesecuritybodyguard_00", "s_m_m_aa_bouncerhigh_00"}, at = {x = s.at.x + 1.6, y = s.at.y + 1.6, z = s.at.z}, heading = s.h, pose = "guard", name = "The bodyguard"}
        if s.mark then vh.marker_remove(s.mark); s.mark = nil end
        log("the famous one is there")
      end)
      return
    end
    if s.q.over then return endJob(false, 0, 0) end
    local g = s.guard
    if s.got and job then
      -- away from him: sent. When the money cannot be booked it is tried every half minute, not every second with a notice each time
      if not g or g.over or S.far(here, S.pos(g.ped)) > 50 then if now >= (job.handAt or 0) then hand() end return end
      if s.angry and now - s.angry > 30000 then deleteIt(); s.no = nil; return say("the bodyguard has you. The picture is gone") end
      if not s.after or now - s.after > 5000 then
        s.after = now
        n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", g.ped, me, {x = 0, y = 1.2, z = 0}, 2.6, -1, 1.0, true, false, false, false, false)
      end
      if S.far(here, S.pos(g.ped)) < 2.6 and not S.car(me) and not s.no then caught(s) end
    end
  end

  -- ---------------------------------------------------------------- once a second
  local askedAt = -1e9
  function P.step(now)
    local me = S.me()
    if not me then return end
    if now - askedAt > 90000 then askedAt = now; vh.emit("place_find", {["for"] = "photo-mode", kinds = {"hotel", "shop", "hospital", "civic"}, from = 60, to = 700, most = 12}) end
    if again and not job and not C.active() then
      local far = S.far(S.pos(me), again.from)
      if far < 150 and not (vh.has("mission") and vh.mission() == true) then line("again", {left = "Before and after: " .. tostring(again.what), right = vh.units() == "imperial" and math.floor(far * 1.0936) .. " yd" or math.floor(far) .. " m"}) else line("again") end
    elseif lines.again then line("again") end
    if not job then return end
    if not S.alive(me) or vh.has("mission") and vh.mission() == true then return endJob(false, 0, 0) end
    if now > job.till then say(job.o.client .. " did not wait any longer"); return endJob(false, 0, 0) end
    starStep(now, me)
    if job and job.ask and not C.active() then P.ask() end
    if job then line("photo", {left = job.o.client .. ": " .. text(job.o), right = math.max(0, (job.till - now) // 60000) .. " min"}) end
  end
  vh.on("job_ask", function()
    if vh.has("mission") and vh.mission() ~= false then return end
    for _, o in ipairs(P.offers()) do
      local why = P.why()
      vh.emit("job_offer", {from = "photo-mode", id = o.id, title = o.title, pay = S.wage(PAY[4]), minutes = 25, place = o.client, need = text(o), rank = 1, ranks = {"Photographer"}, ok = why == nil, why = why})
    end
  end)
  vh.on("job_take", function(_, v) if type(v) == "table" and v.from == "photo-mode" then P.take(tostring(v.id or "")) end end)
  vh.on("docs_ask", function()
    if #album == 0 then return end
    local items = {}
    for i = 1, math.min(20, #album) do items[i] = {kind = "text", text = album[i].what .. ": " .. P.line(album[i])} end
    if #sides > 0 then
      items[#items + 1] = {kind = "section", text = "Before and after"}
      for i = 1, #sides do items[#items + 1] = {kind = "text", text = sides[i].what .. ", " .. tostring(sides[i].area) .. ": " .. P.side(sides[i])} end
    end
    vh.emit("docs", {from = "photo-mode", list = {{id = "album", group = "Personal", name = "Photo album", sub = #album .. " pictures", items = items}}})
  end)
  vh.on("player_spawned", function() if job then endJob(false, 0, 0) end end)
  function P.stop(why)                            -- why: as vh.on_stop says it
    line("again")
    if job then endJob(false, 0, 0, why == "load" or why == "undo" or why == "fresh") end
    P.endStar()
  end
  return P
end
