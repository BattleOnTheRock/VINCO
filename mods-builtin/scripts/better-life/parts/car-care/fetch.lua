-- Car care, an empty tank: no can falls from the sky. You walk to the nearest station and carry one back, wait for the roadside service, or ask
-- somebody on the pavement, who knows the way or has a little fuel to sell.
--   M.ask()     the question at the wheel ("Fill up, or use a can" away from a station). False: nothing to choose from, the can of before it is
--   M.tick()    twice a second while you are at it. Nothing runs out: the car stays, and so does the can in your hand
--   the way out the same key or row once more, fuel from anywhere else, or 4 km between you and the car
-- H: {n, cfg, me, pos, cur, still, nearest, stations, pay, pour, poured, service, can, fuel, CAN, SHARE, SERVICE, price, log}
return function(vh, H)
  local n, M = H.n, {}
  local LINE, HERE, REACH, FAR = "car-care-fuel", 30, 5, 4000      -- m: a station, the car, too far from it
  local LITTLE, LITTLE_PRICE = 0.15, 30          -- what somebody on the street can spare
  local job                                      -- {car, key, mode = "walk" or "ask", carry, station, prompt, of, asked}
  local panel, empty                             -- the question; the prompt "Out of fuel" at the wheel
  M.luck = function(share) return math.random() < share end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function dist(d)
    if vh.has("units") and vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
    return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
  end
  local function near(p)
    local best, far
    for _, s in ipairs(H.stations()) do local d = flat(s, p) if not far or d < far then best, far = s, d end end
    return best, far
  end
  local function key(text, price, of, fn)         -- one prompt at a time; of: what it is about
    if job.of == of then return end
    if job.prompt then vh.note_close(job.prompt) end
    job.of, job.prompt = of, of and vh.prompt{text = text, price = price and "$" .. price or nil, entity = type(of) ~= "string" and of or nil, radius = type(of) ~= "string" and 3 or nil, on_use = fn} or nil
  end
  local function over(text)
    if not job then return end
    if job.prompt then vh.note_close(job.prompt) end
    if job.talk then vh.note_close(job.talk) end
    job = nil
    vh.task_line(LINE)
    vh.emit("guide_off", {from = "car-care"})
    if text then vh.notify("Car care: " .. text) end
  end
  function M.running() return job ~= nil end
  function M.stop()                               -- the part or the setting goes off, or you died on the way
    if panel then vh.note_close(panel) panel = nil end
    if empty then vh.note_close(empty) empty = nil end
    local j = job
    over()
    -- What you paid for is not gone with it (until 2026-12-26 it was): the fuel in your hand counts as poured in, without a word.
    if j and j.carry and there(j.car) then H.poured(j.key, j.carry) end
  end
  local function lead(p)
    local s, d = near(p)
    if not s then return end
    job.station, job.mode = s, "walk"
    vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = p.z, from = "car-care"})
    return s, d
  end
  local function begin(c, mode)
    over()
    job = {car = c.car, key = c.key, mode = mode, fuel = H.fuel(c.key)}
    H.log("fuel is fetched: " .. mode)
    if mode == "walk" then lead(H.pos(c.car)) vh.notify("Car care: buy a can at the station and carry it back. The car stays where it is") end
    if mode == "ask" then vh.notify("Car care: get out and ask somebody on the pavement") end
  end
  function M.ask()
    if job then over("never mind the can") return true end
    local c = H.cur()
    if not H.cfg.onfoot or not c or not vh.has("decide") then return false end
    local s, d = H.nearest()
    if not s then return false end                -- nobody knows a station: the can of before
    if panel then return true end
    local options = {{id = "walk", text = "Fetch a can on foot", right = dist(d)}, {id = "service", text = "Wait for the roadside service", right = "$" .. H.price(H.SERVICE)}, {id = "ask", text = "Ask somebody on the pavement"}}
    panel = vh.decide{title = "Fuel", text = "There is no fuel station here. What do you do?", note = s.name, options = options, confirm = "Do it", cancel = "Not now", seconds = 40, on_answer = function(id)
      panel = nil
      local now = H.cur()
      if not id or not now or now.key ~= c.key then return end
      if id == "service" then H.service() else begin(now, id) end
    end}
    return panel ~= nil
  end
  function M.empty(on)                            -- at the wheel with an empty tank: one key for the question
    if on and H.cfg.onfoot and not job and not panel then
      if not empty then empty = vh.prompt{text = "Out of fuel: what now?", on_use = function() vh.note_close(empty) empty = nil if not M.ask() then H.can() end end} end
    elseif empty then vh.note_close(empty) empty = nil end
  end
  local function sold()                           -- you have fuel in your hand
    job.mode, job.station = "back", nil
    vh.emit("guide_off", {from = "car-care"})
    key(nil, nil, nil)
  end
  local function talkTo(ped)
    local j = job
    key(nil, nil, nil)
    j.asked = j.asked or {}
    j.asked[tostring(ped)] = true
    local s, d = near(H.pos(H.me()))
    local sells = M.luck(0.35)
    j.talk = vh.talk{ped = ped, name = "Somebody", seconds = 20,
      text = sells and "Run dry? I have a little left in a bottle in my car. You can have it." or "Run dry? It happens to all of us." .. (s and " The next station is not far, I walk there myself." or ""),
      options = sells and {{id = "buy", text = "I will take it", right = "$" .. H.price(LITTLE_PRICE)}, {id = "no", text = "No, thanks"}} or {{id = "way", text = "Show me the way", right = s and dist(d) or nil}, {id = "no", text = "I will wait"}},
      on_answer = function(id)
        if job ~= j then return end
        j.talk = nil
        if id == "buy" then if H.pay(H.price(LITTLE_PRICE), "a little fuel") then j.carry = LITTLE sold() end
        elseif id == "way" then lead(H.pos(H.me())) end
      end}
  end
  local function answers(q)                       -- somebody who can: no dog, nobody of the story, nobody who runs or fights (until 2026-12-31 a dog could be asked)
    return n("PED::IS_PED_HUMAN", q) == true and not (vh.has("story_person") and vh.story_person(q)) and n("PED::IS_PED_FLEEING", q) ~= true and n("PED::IS_PED_IN_COMBAT", q, H.me()) ~= true
  end
  local function stranger(p)                      -- the nearest one on foot who was not asked yet
    for _, q in ipairs(vh.nearby_people(12, 12)) do
      if q ~= H.me() and there(q) and not n("ENTITY::IS_ENTITY_DEAD", q) and n("PED::IS_PED_ON_FOOT", q) == true and answers(q) and not (job.asked and job.asked[tostring(q)]) and flat(H.pos(q), p) < 10 then return q end
    end
  end
  function M.tick()
    local j = job
    if not j then return end
    local p = H.me()
    if vh.paused() or not p or n("ENTITY::IS_ENTITY_DEAD", p) then return end
    if not there(j.car) then return over("the car is not there any more") end
    if H.fuel(j.key) > math.min(0.97, j.fuel + 0.1) then return over() end      -- fuel came from somewhere else
    if vh.has("mission") and vh.mission() ~= false then key(nil, nil, nil) return vh.task_line(LINE) end
    local at, foot = H.pos(p), n("PED::IS_PED_ON_FOOT", p) == true
    local away = flat(at, H.pos(j.car))
    if away > FAR then return over("you are too far from the car. The can stays here") end
    if j.carry then
      vh.task_line(LINE, {left = "Fuel in your hand", mid = "Back to the car", right = dist(away)})
      return key("Pour it in", nil, foot and away < REACH and "car" or nil, function()
        local share = j.carry
        over()
        H.pour(j.car, j.key, share)
      end)
    end
    if j.mode == "ask" then
      vh.task_line(LINE, {left = "Out of fuel", mid = "Ask somebody on the pavement"})
      local q = foot and not j.talk and stranger(at) or nil
      return key("Ask about fuel", nil, q, function() talkTo(q) end)
    end
    local s = j.station
    if not s then j.mode = "ask" return end
    local d = flat(at, s)
    vh.task_line(LINE, {left = "Fetch fuel", mid = s.name, right = dist(d)})
    key("Buy a can of fuel", H.price(H.CAN), foot and d < HERE and "station" or nil, function() if H.pay(H.price(H.CAN), "a can of fuel") then j.carry = H.SHARE sold() end end)
  end
  return M
end
