-- The next day in the same street. Part of Street life (main.lua loads it).
-- What you did in front of people stays in that street for three days of the game: the worst and the best of each day, of every mod
-- ("deed" with a place). Come back on a later day, on foot, within 60 m of it, and two or three who stand there know you: they stop, turn to
-- you, film, cross their arms or raise a hand, and one of them says something (Conversations). Once a day for each place.
-- It is kept for Jason and for Lucia.
return function(H)
  local vh, S = H.vh, H.S
  local E = {}
  local DAYS, REACH, NEAR, MOST = 3, 60, 18, 3
  local list = H.get("echo") or {}               -- {x, y, z, day, points, seen = the day it was answered}
  if type(list) ~= "table" then list = {} end
  local function save() H.set("echo", list) end
  function E.reload() list = H.get("echo") or {} if type(list) ~= "table" then list = {} end end
  function E.count() return #list end

  vh.on("deed", function(_, v)
    if type(v) ~= "table" or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) or v.seen == nil or v.seen == "nobody" then return end
    local points, day = tonumber(v.points) or 0, S.day()
    if points > -3 and points < 4 then return end
    local me = S.me()
    if not me or S.far(v.at, S.pos(me)) > 150 then return end      -- a verdict, a letter: nothing that happened in this street
    for i, e in ipairs(list) do
      if e.day == day and S.far(e, v.at) < 120 and (e.points < 0) == (points < 0) then
        if math.abs(points) > math.abs(e.points) then e.points = points save() end
        return
      end
    end
    list[#list + 1] = {x = v.at.x, y = v.at.y, z = tonumber(v.at.z) or 0, day = day, points = points}
    while #list > 8 do table.remove(list, 1) end
    save()
  end)

  local function people(me)
    local out, here = {}, S.pos(me)
    for _, p in ipairs(vh.nearby_people(NEAR, 16)) do
      if #out < MOST and H.passer(p) and S.far(S.pos(p), here) > 3 then out[#out + 1] = p end
    end
    return out
  end
  function E.meet(e, me)                          -- how many know you
    local bad, k, who = e.points < 0, 0, nil
    for i, p in ipairs(people(me)) do
      local pose = bad and (i == 1 and "arms" or i == 2 and "phone" or "arms") or i == 1 and "cheer" or i == 2 and "phone" or nil
      if S.borrow(p, pose, 7000 + i * 1000) then k = k + 1 who = who or p end
    end
    if not who then return 0 end
    e.seen = S.day()
    save()
    if vh.better ~= nil and vh.better.running("conversations") == true then vh.after(1500, function() vh.emit("talk_say", {who = tostring(who), moment = bad and "there_bad" or "there_good"}) end) end
    vh.log(string.format("street-life: %d people here still know what you did %d days ago (%+d)", k, S.day() - e.day, e.points))
    return k
  end
  function E.look()                              -- once every three seconds
    local day, me = S.day(), S.me()
    for i = #list, 1, -1 do if day - list[i].day > DAYS or day < list[i].day then table.remove(list, i) save() end end
    if #list == 0 or not H.cfg().echo or not me or H.ev() or not H.onFoot(me) or not S.free() or S.engaged() then return end
    local here = S.pos(me)
    for _, e in ipairs(list) do
      if day > e.day and e.seen ~= day and S.far(e, here) <= REACH then return E.meet(e, me) end
    end
  end
  vh.every(3000, E.look)
  return E
end
