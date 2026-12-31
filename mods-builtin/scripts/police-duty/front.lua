-- Police duty, right in front of you (in testing). On duty you see what happens in the street, and it is your work:
--   what Street life and City traffic play there anyway (event "event_running": kind, at, who, car): a purse snatcher, a fight, a mugger, a car
--   thief, an angry driver, a quarrel. And what the game's own people do: somebody shoots, pulls a driver out of a car, or hits somebody
--   the question    one call with yes and no. Yes: whoever did it is yours ("event_take" -> "event_given"), and from there it is a hunt or a
--                   chase as every other one. No or no answer: it stays what it is without you
--   a quarrel       nobody is taken over: settle it as anybody would, and it stands in your duty book ("world_event_done")
--   a passer-by     now and then somebody waves at you when nothing goes on: they send you after somebody, or it is only a small thing
-- When: at most every so many minutes (a setting), never beside a call, a stop, a prisoner or in the minute after one. One at a time.
-- Nobody of the story, no officer and nobody another mod has is touched. We only look at the game's people, every two seconds.
-- The end: M.over(why), the only way out: farther than 90 m, three minutes, the event is over, a mission, a load, the end of duty.
return function(vh, H, S, U)
  local M = {}
  local cfg, n = H.cfg, H.n
  local FAR, MOST, CALM, SILENT, LOOK = 90, 180000, 60000, 9000, 2000      -- metres; ms for all of it; after a call; without a word of the event; between two looks
  local WHAT = {
    snatch = {text = "a purse snatcher in front of you", line = "Somebody runs off with a purse. Is it yours?", act = "theft", pay = 320, has = {"wallet", "wallet", "phone"}, nature = "runs"},
    fight = {text = "a fight in front of you", line = "Two people hit each other. Is it yours?", act = "hurt", pay = 300, has = {"phone", "nothing"}, nature = "drunk"},
    mugger = {text = "a mugger who picked the wrong one", line = "Somebody wants money, and picked an officer. Is it yours?", act = "threat", pay = 420, has = {"wallet", "phone"}, nature = "runs"},
    thief = {text = "a car thief in front of you", line = "Somebody races off in a stolen car. Is it yours?", act = "cartheft", pay = 700, has = {"tools"}, nature = "runs"},
    rage = {text = "an angry driver", line = "A driver gets out and goes for somebody. Is it yours?", act = "threat", pay = 300, has = {"phone", "nothing"}, nature = "drunk"},
    shots = {text = "somebody who shoots in the street", line = "Somebody shoots! Is it yours?", act = "threat", pay = 800, armed = "weapon_pistol", nature = "shoots"},
    jack = {text = "somebody who pulls a driver out", line = "Somebody pulls a driver out of a car. Is it yours?", act = "cartheft", pay = 500, has = {"tools", "phone"}, nature = "runs"},
    blows = {text = "a fight in front of you", line = "Somebody hits somebody. Is it yours?", act = "hurt", pay = 300, has = {"phone", "nothing"}, nature = "drunk"},
  }
  M.WHAT = WHAT
  local at                                        -- {id, kind, who, ped, car, since, seen, panel, taken, settle, prompt, wave}
  local nextAt, quietTill, lookAt = 0, 0, 0
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: in front of you: " .. string.format(text, ...)) end
  local function some(list) return list[math.random(#list)] end
  local function pause() nextAt = vh.ticks() + math.floor(cfg.front_every * 60000 * (0.8 + math.random() * 0.4)) end

  function M.on() return at ~= nil end
  function M.over(why)
    local v = at
    if not v then return end
    at = nil
    if v.panel then vh.note_close(v.panel) end
    if v.prompt then vh.note_close(v.prompt) end
    if v.wave then S.give(v.wave) end
    log("%s over: %s", v.kind, why)
  end
  local function busy() return not H.onDuty() or not U.free() or U.tired() or H.searching() or H.bringing() end
  local function may(now, danger)                 -- danger: shots do not wait for the clock
    return cfg.front and not at and now >= quietTill and (danger or now >= nextAt) and not busy() and vh.mission() ~= true
  end
  local function find(name, list) for _, e in ipairs(list) do if tostring(e) == name then return e end end end
  local function begin(kind, ped, car)            -- they are yours: from here on it is main.lua's
    local w, own = WHAT[kind], {}
    for k, x in pairs(w) do own[k] = x end
    own.line, own.clear = nil, true               -- you saw it yourself
    M.over("taken over")
    pause()
    if car then return H.chase(ped, car, own) end
    H.hunt(ped, own)
  end
  local function take(v)
    v.taken = vh.ticks()
    if v.id then return vh.emit("event_take", {id = v.id, kind = v.kind, from = "police-duty"}) end
    if not S.alive(v.ped) then M.over("they are gone") return say("they are gone") end
    local ok, why = vh.adopt(v.ped)
    if not ok then log("not taken: %s", tostring(why)) M.over("not ours") return say("they are gone") end
    begin(v.kind, v.ped)
  end
  vh.on("event_given", function(_, v)
    local w = at
    if type(v) ~= "table" or not w or not w.taken or v.id ~= w.id or v.kind ~= w.kind then return end
    local ped = find(v.who, vh.nearby_people(120, 48))
    local car = v.car and find(v.car, vh.nearby_vehicles(120, 32)) or nil
    if not ped and car then ped = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) end
    if not ped or tostring(ped) ~= v.who or not S.alive(ped) then M.over("nobody of that name") return say("they are gone") end
    if car then vh.adopt(car) end                 -- the car first: whoever sits in one of ours can be taken over, too
    local ok, why = vh.adopt(ped)
    if not ok then
      log("not taken: %s", tostring(why))
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, false)
      if car then vh.release(car) end
      M.over("not ours")
      return say("they are gone")
    end
    if not H.onDuty() or not U.free() then vh.release(ped) if car then vh.release(car) end return M.over("not now") end
    begin(v.kind, ped, car)
  end)
  local function ask(v)
    log("%s, %s", v.kind, v.id or "of the street itself")
    v.panel = vh.call{name = "Right in front of you", text = WHAT[v.kind].line, yes = "I take it", no = "Somebody else", seconds = 12, on_answer = function(id)
      v.panel = nil
      if at ~= v then return end
      if id == "yes" and not busy() then return take(v) end
      if not v.id and v.kind == "shots" then quietTill = vh.ticks() + CALM end
      M.over(id == "yes" and "not now" or "not yours")
      pause()
    end}
    if not v.panel then M.over("no room for a question") end
  end
  vh.on("event_running", function(_, v)
    if type(v) ~= "table" or type(v.kind) ~= "string" or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) then return end
    if at and at.id == v.id and at.kind == v.kind then at.seen = vh.ticks() at.at = v.at return end
    local quarrel = v.kind == "quarrel"
    if not (WHAT[v.kind] or quarrel) or cfg["front_" .. (v.kind == "rage" and "fight" or quarrel and "small" or v.kind == "mugger" and "snatch" or v.kind)] == false then return end
    local me, now = S.me(), vh.ticks()
    if not me or not may(now) or S.far(S.pos(me), v.at) > FAR then return end
    at = {id = v.id, kind = v.kind, who = v.who, at = v.at, since = now, seen = now}
    if quarrel then at.settle = true say("two people quarrel in front of you. Settle it, and it stands in your book") return end
    ask(at)
  end)
  vh.on("world_event_done", function(_, v)
    local w = at
    if type(v) ~= "table" or not w or v.kind ~= w.kind or not w.settle then return end
    M.over("settled")
    pause()
    U.judged(true, 60, "that is settled, and nobody had to go to the station")
    H.book.add("a quarrel in front of you", "right", 60)
  end)

  -- ---------------------------------------------------------------- what the game's own people do
  local function police(p) return (vh.outfit and (vh.outfit(p) or {}).uniform) or H.isOfficer(p) end
  function M.deed(p, me)                          -- what this one does just now, or nil
    if n("PED::IS_PED_SHOOTING", p) == true then return "shots" end
    if cfg.front_thief ~= false and n("PED::IS_PED_JACKING", p) == true then return "jack" end
    if cfg.front_fight ~= false and n("PED::IS_PED_IN_MELEE_COMBAT", p) == true and n("PED::IS_PED_IN_COMBAT", p, me) ~= true then return "blows" end
  end
  local function look(now, me)
    local shots = cfg.front_shots ~= false
    if not may(now, shots) then return end
    for _, p in ipairs(vh.nearby_people(60, 24)) do
      local what = M.deed(p, me)
      if what and (what ~= "shots" or shots) and (what == "shots" or now >= nextAt) and p ~= me and n("PED::IS_PED_HUMAN", p) == true and S.alive(p) and not S.taken(p) and not (vh.has("story_person") and vh.story_person(p))
        and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) ~= true and not police(p) then
        at = {kind = what, ped = p, at = S.pos(p), since = now, seen = now}
        return ask(at)
      end
    end
  end

  -- ---------------------------------------------------------------- somebody waves at you
  local SMALL = {
    {"My cat sits on that roof again. Oh. No, there she comes. Sorry!", "Good that she is back"}, {"Which bus goes to the beach?", "The next one, over there"},
    {"Somebody parked on my flowers! Well, they are gone now. The flowers, too.", "I write it down"}, {"I only wanted to say: thank you for being out here.", "Thank you"},
  }
  local function wave(now, me)
    if cfg.front_small == false or not may(now) or math.random(100) > 6 then return end
    local car = S.car(me)
    if (n("ENTITY::GET_ENTITY_SPEED", car or me) or 0) > (car and 9 or 3) then return end
    for _, p in ipairs(vh.nearby_people(30, 16)) do
      local d = S.far(S.pos(p), S.pos(me))
      if d > 12 and p ~= me and n("PED::IS_PED_HUMAN", p) == true and n("PED::IS_PED_ON_FOOT", p) == true and not police(p) and S.seen(S.pos(p)) and S.borrow(p, "cheer", 60000) then
        local v = {kind = "wave", wave = p, at = S.pos(p), since = now, seen = now}
        at = v
        v.prompt = vh.prompt{text = "What is it?", entity = p, radius = 3.5, on_use = function()
          if at ~= v or v.panel then return end
          local real = math.random(100) <= 55
          local t = some(SMALL)
          v.panel = vh.talk{ped = p, name = "Somebody", text = real and "Over there! Somebody took something from the shop and ran!" or t[1], seconds = 15, options = {{id = "ok", text = real and "I am on it" or t[2]}}, on_answer = function(id)
            v.panel = nil
            if at ~= v then return end
            M.over(id and "heard" or "no answer")
            pause()
            if real and id and U.free() then return H.dispatch() end
            if id then U.standing(1) end
          end}
        end}
        if not v.prompt then M.over("no key") return end
        say("somebody waves at you")
        return
      end
    end
  end

  function M.tick(now)                            -- once a second
    local me = S.me()
    if vh.paused() then return end
    if H.call() or U.case or U.stop or H.bringing() or H.searching() then quietTill = now + CALM end
    if not me or not S.alive(me) or vh.mission() == true or not H.onDuty() or not cfg.front then return M.over("not now") end
    local v = at
    if v then
      if v.taken and now - v.taken > 3000 then M.over("nobody gave them") return say("they are gone") end
      if v.wave and not S.alive(v.wave) then return M.over("they are gone") end
      if v.id and now - v.seen > SILENT then return M.over("it is over") end
      if S.far(S.pos(me), v.at) > FAR or now - v.since > (v.wave and 55000 or MOST) then return M.over("you are too far away") end
      if not v.settle and not v.taken and busy() then return M.over("something else") end
      return
    end
    if now - lookAt >= LOOK then lookAt = now look(now, me) if not at then wave(now, me) end end
  end
  function M.reset() M.over("a load") nextAt, quietTill = vh.ticks() + 60000, 0 end
  return M
end
