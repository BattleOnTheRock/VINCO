-- Police duty, a suspect of ours in the patrol car that fetched them: looked after until the car has left with them, or is far from you.
-- Until 2026-12-30 they were let go the moment the car had them, and nobody saw it when they climbed out again.
-- R.watch(ped) -> true: somebody who sits in a car is looked after from here on and given back by us; false: they sit in none, not our business.
--   out of the car once: back onto their seat; out a second time, or too far from it: uncuffed and let go
--   one end for each of them, over(): the car has left with them, it is far from you, they are out, the car is lost, a time limit, R.stop()
-- H: n, log(text), release(ped) = lets them walk off and gives them back.

return function(vh, H)
  local n = H.n
  local LEFT, FAR, MOST = 60, 150, 90000         -- metres the car has driven; metres from you; ms
  local OUT_FOR, SIT, REACH = 500, 1500, 8       -- ms out before it counts; ms until they have to sit again; metres to the car
  local R, list, timer = {}, {}, nil

  local function there(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) and true or false end
  local function alive(e) return there(e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
  local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function carOf(p) return n("PED::GET_VEHICLE_PED_IS_USING", p, false) end

  local function over(r, why, free)              -- free: they are out of the car, nobody holds them any more
    if r.over then return end
    r.over = true
    for i, x in ipairs(list) do if x == r then table.remove(list, i) break end end
    if #list == 0 and timer then vh.cancel(timer) timer = nil end
    H.log("the one in the patrol car: " .. why)
    if not there(r.ped) then return end
    if free and alive(r.ped) and n("TASK::IS_PED_CUFFED", r.ped) then n("TASK::UNCUFF_PED", r.ped) end
    H.release(r.ped)
  end
  local function look(r, now)
    local p = r.ped
    if not alive(p) then return over(r, "they are gone") end
    if not there(r.car) then return over(r, "the car is gone", true) end
    local at, me = pos(r.car), n("PLAYER::PLAYER_PED_ID")
    if carOf(p) == r.car then
      if r.put then H.log(string.format("the one in the patrol car: they sit in it again after %.1f s", (now - r.put) / 1000)) end
      r.put, r.out = nil, nil
      if dist(at, r.from) > LEFT then return over(r, string.format("it has left with them, %.0f m, after %.0f s", dist(at, r.from), (now - r.since) / 1000)) end
      if me and dist(at, pos(me)) > FAR then return over(r, "it is far from you, and they sit in it") end
      if now - r.since > MOST then return over(r, "it still stands there, and they sit in it: left to it") end
      return
    end
    if now - r.since > MOST then return over(r, "they are out of it, and it took too long", true) end
    if r.put and now - r.put < SIT then return end
    r.out = r.out or now
    if now - r.out < OUT_FOR then return end
    if not r.again and dist(pos(p), at) < REACH and n("VEHICLE::IS_VEHICLE_SEAT_FREE", r.car, r.seat) then
      r.again, r.put = true, now
      H.log(string.format("the one in the patrol car: they got out %.0f s after it had them: put back", (now - r.since) / 1000))
      n("PED::SET_PED_INTO_VEHICLE", p, r.car, r.seat)
      return
    end
    over(r, "they got out of it, let go", true)
  end
  local function tick()
    if vh.has("paused") and vh.paused() then return end
    if vh.mission() == true then return R.stop("a mission") end
    local now = vh.ticks()
    for i = #list, 1, -1 do if list[i] then look(list[i], now) end end
  end
  function R.watch(p)
    local car = alive(p) and carOf(p)
    if not there(car) then return false end
    local seat = 2
    for i = 1, 2 do if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, i) == p then seat = i end end
    list[#list + 1] = {ped = p, car = car, seat = seat, from = pos(car), since = vh.ticks()}
    timer = timer or vh.every(250, tick)
    return true
  end
  function R.count() return #list end
  function R.stop(why) for i = #list, 1, -1 do over(list[i], why or "called off") end end
  return R
end
