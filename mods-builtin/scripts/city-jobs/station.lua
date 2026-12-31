-- City jobs, the fire station: a firefighter's shift can begin and end where it does in life, with a station officer who has the sheet.
--   who        while your job is firefighter and one of the 17 stations of the map (stations.txt) is near. They stand inside when the doors are open
--              and there is a safe place, else in front of the house (indoors.lua); nobody can be made: a key at the entrance opens the same talk
--   what for   a shift that begins and ends there is signed off: a tenth of its pay on top. Where it began does not matter for anything else
--   the end    a shift from a station does not stop on the road when its hours are over: no more calls, and ten minutes to bring the sheet back
-- Seen in the game on 25 December 2026: the doors of station 35 of Vice-Dale County are open. In testing.
-- H: {ID, S, J, D, log, barred(), cfg(), job(), working(), sheet(), busy(), start(), stop(), earned(sum)}
return function(vh, H)
  local S, J, D = H.S, H.J, H.D
  local R, LIST = {}, J.places("stations.txt").fire or {}
  local NEAR, BACK, SHARE, MOST = 45, 600000, 0.1, 400      -- m; ms to come back; what is added, and at most
  local MODELS = {"s_m_x_pg_firefighterstation_00", "s_m_x_aa_officeworkermid_00", "s_f_x_aa_officeworkermid_00"}
  local here, mark                               -- the station you are at; the marker of the way back
  for i, q in ipairs(LIST) do q.id = "station" .. i D.add(q.id, q) end

  local function nearest()
    local me = S.me()
    local hit = me and J.near(LIST, S.pos(me))[1]
    if hit then return hit[1], hit[2] end
  end
  local function unmark() if mark then vh.marker_remove(mark) mark = nil end end
  local function sign()                          -- the sheet is handed in: what is added, and the words for it
    local s = H.sheet()
    local more = s and s.station and s.pay > 0 and math.min(MOST, math.floor(s.pay * SHARE + 0.5)) or 0
    if more < 1 then return nil end
    local ok, why = vh.cash_add(more)             -- a share of what was booked: it is weighed already
    if not ok then ok, why = J.account.add(more, "Shift signed off at the station") end      -- a full wallet
    if not ok then H.log("station: not paid: " .. tostring(why)) return nil end
    vh.emit("income", {from = H.ID, what = "Shift signed off at the station", sum = more, kind = "wage", t = S.minute()})
    s.pay = s.pay + more
    H.earned(more)                                -- the page's "Earned" too: until 2026-12-26 it left this out, and the sheet did not
    return more
  end
  local function talk(q)
    local s, no, help = H.sheet(), H.barred()
    local on = H.working()
    local ped = q and S.alive(q.ped) and q.ped or nil
    local text = on and (s and s.calls > 0 and "Back in one piece. " .. s.calls .. (s.calls == 1 and " call" or " calls") .. " on your sheet. Are you done for today?" or "You are on duty. The first call will not be long.")
      or no and "I cannot put you on the engine. " .. no .. "." or "You are on the rota. Do you begin now?"
    local options = {}
    if on then options[1] = {id = "stop", text = "Hand in the sheet and go off duty", right = s and s.station and s.pay > 0 and "a tenth on top" or nil, why = H.busy() and "Finish your call first" or nil}
    else options[1] = {id = "start", text = "Begin the shift", why = no and (help or no) or nil} end
    options[2] = {id = "no", text = "Not now"}
    vh.talk{ped = ped, name = "Station officer", side = here and here.name or nil, text = text, seconds = 40, options = options, on_answer = function(id)
      if id == "start" and not H.working() then
        H.start()
        local new = H.sheet()
        if H.working() and new then new.station = true H.log("station: the shift begins at " .. (here and here.name or "a station")) end
      elseif id == "stop" and H.working() and not H.busy() then
        local sum = sign()
        H.log("station: the shift ends at " .. (here and here.name or "a station") .. (sum and ", $" .. sum .. " on top" or ""))
        H.stop()
        if sum then vh.notify("City jobs: signed off, $" .. sum .. " on top") end
      end
    end}
  end
  -- The hours of a shift are over. true: it began at a station, so the sheet goes back there first; false: it ends here, as ever
  function R.over(now)
    local s = H.sheet()
    if not H.cfg().station or not s or not s.station or H.job() ~= 1 then return false end
    if s.back then return now - s.back < BACK end
    local q, d = nearest()
    if not q or d > 4000 then return false end
    s.back = now
    unmark()
    mark = vh.marker_add({x = q.x, y = q.y, z = q.z}, "objective")
    if mark then vh.marker_name(mark, q.name) vh.marker_colour(mark, "light_blue") end
    vh.notify("City jobs: your shift is over. Bring the sheet back to " .. q.name .. ", " .. J.dist(d) .. " away")
    return true
  end
  R.leave = unmark                               -- the shift ended, however
  function R.stop() unmark() here = nil D.stop() end
  function R.tick()                              -- once a second
    local q, d = nil, nil
    if H.cfg().station and H.job() == 1 and S.free() then q, d = nearest() end
    if q and d > NEAR then q = nil end
    if here and here ~= q then D.drop(here.id) here = nil end
    if not q then return end
    here = q
    D.host(q.id, {model = MODELS, pose = "clipboard", name = "Station officer", text = "Talk to the station officer", radius = 3, on_use = talk}, {inside = true, outside = true, radius = 12})
  end
  function R.near() return nearest() end
  function R.text()
    local q, d = nearest()
    return q and q.name .. ", " .. J.dist(d) or "-"
  end
  return R
end
