-- Market apps, a car that somebody shows you: car and seller stand near you, you look it over, drive it for three minutes and bring it back.
-- One at a time. Bought: it is yours right where it stands (Y.keep in yard.lua).

return function(vh, H)
  local Y = H.yard
  local S = H.S
  local out                                      -- {e, key, kind = "view", car, marker, prompt, seller, home, way, on, quiet, test, last, ...}
  local making = false
  function Y.out() return out end

  local function clean(o)
    if o.marker then vh.marker_remove(o.marker); o.marker = nil end
    if o.prompt then vh.note_close(o.prompt); o.prompt = nil end
    if o.test then vh.task_line("test"); o.test = nil end
  end
  local function look(o) o.prompt = vh.prompt{text = "Look the car over", entity = o.e, radius = 3.5, on_use = function() o.on.looked() end} end
  local function stand(o)                        -- the seller beside the car; made again when you come back, for nobody is kept beyond 120 m
    local h, at, seller = o.way, o.home, o.car.seller
    o.seller = S.person{model = H.faces.seller(seller), at = {x = at.x + math.cos(h) * 2.4, y = at.y + math.sin(h) * 2.4, z = at.z}, heading = h + math.pi / 2,
      pose = "wait", name = seller, text = "Talk to " .. seller, radius = 3, on_use = function() o.on.talk() end,
      gone = function(why) o.seller = nil; if why == "dead" or why == "lost" then o.alone = true end end}
  end
  -- ON: {looked(), talk(), driven(), back(lost), over(why)}: why = "left", "kept", "back" or "off"; lost: how much of it is dented, 0 to 100
  -- quiet: the seller stands somewhere else, and whoever asked for it says what there is to say (garage.lua)
  function Y.view(car, seller, on, quiet)
    local why = H.closed() or H.locked and "Not while you are locked up" or making and "One moment" or out and "You are looking at another car" or not S.free() and ((tonumber(H.n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me())) or 0) > 0 and "Not while the police are after you" or "Not now")
      or not quiet and S.room() < 1 and "Too many people are about, try again in a minute" or S.car(S.me()) and "Get out of your car first"
      or (not vh.has("road_near") or not vh.has("spawn_vehicle")) and "This needs a newer menu"
    if why then return why end
    local at, h = Y.spot(S.pos(S.me()), 20, 45)
    if not at then return h end
    making = true
    vh.after(0, function()                       -- from a timer
      making = false
      local e, key = Y.make(car, at, h)
      if not e then on.over("off") return H.note("Forecourt", key, "error") end
      local o = {e = e, key = key, kind = "view", car = car, since = vh.ticks(), last = S.pos(e), home = {x = at.x, y = at.y, z = at.z}, way = h, on = on, quiet = quiet}
      Y.measure(o)
      o.marker = vh.marker_add_for(e, "friendly")      -- not one of yours: it is there for you to find it
      if o.marker then vh.marker_colour(o.marker, "yellow") end
      out = o
      look(o)
      if quiet then return on.here(S.pos(e)) end
      stand(o)
      H.note("Forecourt", seller .. " waits with the car, " .. H.dist(S.far(at, S.pos(S.me()))) .. " from you")
    end)
  end
  function Y.viewing(car) return out ~= nil and out.car == car end
  function Y.testDrive()
    if not out or out.test then return end
    out.test = {till = H.live() + 180, metres = 0}
    if out.prompt then vh.note_close(out.prompt); out.prompt = nil end
    H.note("Forecourt", "Three minutes. Bring it back to where " .. out.car.seller .. " waits.")
  end
  local function over(why)
    local o = out
    out = nil
    clean(o)
    if o.seller then S.leave(o.seller, "over") end
    if S.there(o.e) then vh.release(o.e) end
    H.log("%s given back: %s", o.car.model, why)
    return o
  end
  function Y.endView(why)
    if not out then return end
    over(why).on.over(why)
  end
  function Y.bought(car)                         -- the car of the viewing is yours now
    local o = out
    if not o then return end
    out = nil
    clean(o)
    if o.seller then S.leave(o.seller, "sold"); o.seller = nil end
    Y.keep(car, o)
    H.log("%s is yours where it stands", car.model)
  end
  local function viewing(o, me)
    local p, at = S.pos(me), S.pos(o.e)
    local inside = S.car(me) == o.e
    if H.closed() or H.locked or not S.alive(o.e) or o.alone then return Y.endView("off") end
    if not o.quiet and not o.seller and not o.calling and S.far(p, o.home) < 100 and S.room() > 0 then
      o.calling = true
      vh.after(0, function() if out == o then stand(o) end o.calling = nil end)
    end
    local t = o.test
    if not t then
      if inside then return Y.testDrive() end      -- sitting down in it is the start of the drive
      if S.far(p, at) > 90 then Y.endView("left") end
      return
    end
    local d = S.far(at, o.last)
    if inside and d < 150 then t.metres = t.metres + d end
    o.last = {x = at.x, y = at.y}
    if t.metres > 400 and not t.felt then t.felt = true; o.on.driven() end
    local left, off = t.till - H.live(), S.far(at, o.home)
    if off < 45 and not inside and t.metres > 100 then
      vh.task_line("test")
      o.test = nil
      look(o)
      if o.on.back then
        local body = Y.health(o.e)
        return o.on.back(H.clamp((o.body - body) / math.max(o.fullBody, 0.001) * 100, 0, 100))
      end
      return H.note("Forecourt", "Back in one piece. " .. o.car.seller .. " wants to know what you think.")
    end
    if left < -90 or off > 1800 then
      if off < 150 then return Y.endView("left") end
      S.deed("theft", {points = -4, seen = "witness", who = o.car.seller})
      return Y.endView("kept")
    end
    vh.task_line("test", {left = "Test drive: " .. o.car.name, mid = left > 0 and "Bring it back in time" or "Bring it back now", right = left > 0 and H.time(left) or "too late", warn = left < 30, progress = H.clamp(left / 180, 0, 1)})
  end
  function Y.showTick(me)
    local o = out
    if not o then return end
    if not S.there(o.e) or vh.has("model_key") and o.key and vh.model_key(o.e) and vh.model_key(o.e) ~= o.key then      -- a load took it, or the game did
      return Y.endView("off")
    end
    viewing(o, me)
  end
end
