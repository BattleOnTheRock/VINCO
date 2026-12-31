-- City rhythm, volunteering: food bank, animals, cleaning the beach. No money. The city hears of it ("deed" volunteer), and after
-- three times they give their word for you, before a judge, too ("vouch_ask" -> "vouch").
--   V.sign(kind)   you say that you come: the nearest place of that kind, a mark, a date for the planner. Between nine and five, today or tomorrow
--   V.tick(ped)    once a second: the way there, the prompt, the work
--   V.off(why)     you do not come after all; nothing is lost
-- H: {S, n, log, day = function, hour = function}
return function(vh, H)
  local S = H.S
  local V = {}
  local PLACES = {}
  for line in (vh.read_file("volunteer.txt") or ""):gmatch("[^\r\n]+") do
    local kind, name, x, y = line:match("^(%l+)|([^|]+)|(%-?[%d%.]+)|(%-?[%d%.]+)%s*$")
    if kind then PLACES[#PLACES + 1] = {kind = kind, name = name, x = tonumber(x), y = tonumber(y)} end
  end
  V.places = PLACES
  local KIND = {
    bank = {name = "Food bank", thanks = "Forty families eat tonight because of you", steps = {{"Carry boxes", "box_up", 5}, {"Fill the shelves", "shelf", 6}, {"Hand out bags", "counter", 6}},
      ask = {"Somebody at the table: \"I know it is one bag each. We are six at home.\"", {"Give them two", 1, "They cannot speak for a moment"}, {"One bag each, I am sorry", 0, "They nod. Rules are rules"}, {"One bag, and my own lunch", 2, "They will tell others about you"}}},
    shelter = {name = "Animal shelter", thanks = "Eleven tails are wagging", steps = {{"Clean the boxes", "sweep", 6}, {"Fill the bowls", "squat", 5}, {"Fill in the forms", "clipboard", 5}},
      ask = {"An old dog looks at you and does not look away.", {"Sit down beside it", 2, "It puts its head on your knee"}, {"Promise to come back", 1, "It believes you"}, {"Go on, there is work", 0, "It goes on looking"}}},
    beach = {name = "Cleaning the beach", thanks = "You can see the sand again", steps = {{"Rake the sand", "rake", 6}, {"Pick up rubbish", "litter", 6}, {"Carry the bags away", "box_down", 5}},
      ask = {"A child holds up a shell. \"Is this rubbish, too?\"", {"No. That one is yours", 2, "It runs off, shouting"}, {"Put it back in the water", 1, "It does, very carefully"}, {"Everything goes into the bag", 0, "It thinks about it, and does it"}}},
  }
  V.kinds = KIND
  V.total = tonumber(vh.store.get("helped", 0)) or 0
  local job                                      -- {kind, at, name, day, mark, prompt, step, till, bonus}
  function V.job() return job end
  local function clear()
    if not job then return end
    if job.mark then vh.marker_remove(job.mark) end
    if job.prompt then vh.note_close(job.prompt) end
    if job.panel then vh.note_close(job.panel) end
    if job.pose and S.me() then S.still(S.me()) end
    vh.task_line("volunteer")
    S.undate("volunteer")
    vh.emit("guide_off", {from = "City rhythm"})
    job = nil
  end
  function V.off(why)
    if not job then return vh.notify("You have not promised to help anywhere") end
    H.log("volunteering ends: %s", tostring(why))
    clear()
    if why then vh.notify(why) end
  end
  function V.why()                               -- why you cannot sign up now, or nil
    if job then return "You have promised to help already" end
    if vh.store.get("last", 0) == H.day() then return "Once a day is enough" end
    if not S.me() or not S.free() then return "Not now" end
  end
  function V.sign(kind)
    local no = V.why()
    if no then return vh.notify(no) end
    local here, best = S.pos(S.me()), nil
    for _, p in ipairs(PLACES) do if p.kind == kind and (not best or S.far(p, here) < S.far(best, here)) then best = p end end
    if not best then return vh.notify("Nobody needs help there") end
    local day = H.hour() < 16 and H.day() or H.day() + 1
    job = {kind = kind, name = best.name, at = {x = best.x, y = best.y, z = here.z}, day = day, step = 0, bonus = 0, from = math.max(9, day == H.day() and H.hour() or 9)}
    job.mark = vh.marker_add(job.at, "objective")
    if job.mark then vh.marker_name(job.mark, KIND[kind].name) end
    V.date()
    vh.emit("guide_to", {name = best.name, x = best.x, y = best.y, z = here.z, from = "City rhythm"})
    H.log("volunteers: %s at %s, day %d", kind, best.name, day)
    vh.note{kind = "info", title = KIND[kind].name, text = "They expect you between nine and five at " .. best.name .. (day == H.day() and "" or ", tomorrow"), seconds = 10}
  end
  function V.date() local j = job if j then S.date("volunteer", KIND[j.kind].name .. ": " .. j.name, j.day, j.from or 9, j.at) end end      -- also when the Planner asks
  function V.spawned()                           -- you were down or arrested, or another save was loaded: the promise stands, the work in hand begins again
    local j = job
    if not j then return end
    if j.panel then vh.note_close(j.panel) j.panel = nil end
    if j.prompt then vh.note_close(j.prompt) j.prompt = nil end
    if j.till then j.till, j.step, j.pose = nil, j.step - 1, nil end
    vh.task_line("volunteer")
  end
  local function done()
    local j, k = job, KIND[job.kind]
    V.total = V.total + 1
    vh.store.set("helped", V.total)
    vh.store.set("last", H.day())
    clear()
    S.deed("volunteer", {points = 3 + j.bonus, seen = "witness"})
    vh.emit("volunteered", {kind = j.kind, place = j.name, total = V.total, day = H.day()})
    vh.emit("calm", {by = 0.2})
    vh.note{kind = "info", title = k.name, text = k.thanks, seconds = 10}
    H.log("volunteered: %s, %d times so far", j.kind, V.total)
  end
  local nextStep
  local function ask()
    local j, q = job, KIND[job.kind].ask
    job.panel = vh.decide{title = KIND[job.kind].name, text = q[1], options = {{id = "2", text = q[2][1]}, {id = "3", text = q[3][1]}, {id = "4", text = q[4][1]}}, confirm = "Choose", cancel = "Say nothing", seconds = 40, on_answer = function(id)
      if job ~= j then return end
      j.panel = nil
      local a = q[tonumber(id)]
      if a then j.bonus = a[2] vh.notify(a[3]) end
      nextStep()
    end}
    if not job.panel then nextStep() end
  end
  function nextStep()
    local j = job
    j.step = j.step + 1
    local s = KIND[j.kind].steps[j.step]
    if not s then return done() end
    j.pose, j.since, j.till, j.where = s[2], vh.ticks(), vh.ticks() + s[3] * 1000, S.pos(S.me())
    S.pose(S.me(), s[2])
  end
  function V.tick(ped)
    local j = job
    if not j then return end
    if not S.alive(ped) then return clear() end
    if vh.has("mission") and vh.mission() == true then return V.off("Another time. They understand") end
    if H.day() > j.day or H.day() < j.day - 1 then return V.off("They managed without you. Nothing is lost") end
    local here = S.pos(ped)
    if j.till then                               -- at work
      local s = KIND[j.kind].steps[j.step]
      if S.far(here, j.where) > 3 then j.till, j.step = nil, j.step - 1 S.still(ped) j.pose = nil return end
      vh.task_line("volunteer", {left = s[1], progress = math.min(1, (vh.ticks() - j.since) / (s[3] * 1000))})
      if vh.ticks() < j.till then return end
      j.till, j.pose = nil, nil
      S.still(ped)
      vh.task_line("volunteer")
      if j.step == 2 and not j.asked then j.asked = true return ask() end
      return nextStep()
    end
    if j.panel then return end
    if not j.spot and S.far(here, j.at) < 220 then      -- the road in front of it: the middle of a building is no place to stand
      local r = vh.road_near and vh.road_near({x = j.at.x, y = j.at.y, z = here.z}, 150)
      j.spot = r and S.far(r, j.at) < 150 and {x = r.x + (j.at.x - r.x) * 0.2, y = r.y + (j.at.y - r.y) * 0.2, z = r.z} or {x = j.at.x, y = j.at.y, z = here.z}
      if j.mark then vh.marker_remove(j.mark) end
      j.mark = vh.marker_add(j.spot, "objective")
    end
    local at = j.spot and S.far(here, j.spot) < 9 and not S.car(ped)
    local open = H.day() == j.day and H.hour() >= 9 and H.hour() < 17
    if at and open and S.free() then
      if not j.prompt then
        j.prompt = vh.prompt{text = j.step > 0 and "Go on helping" or "Lend a hand", at = {x = j.spot.x, y = j.spot.y, z = j.spot.z + 1.0}, radius = 9, on_use = function()
          if job ~= j then return end
          vh.note_close(j.prompt)
          j.prompt = nil
          nextStep()
        end}
      end
    else
      if j.prompt then vh.note_close(j.prompt) j.prompt = nil end
      if at and not open and not j.toldHours then j.toldHours = true vh.notify("They are here from nine to five") end
    end
  end
  vh.on("vouch_ask", function(_, v)              -- after three times they give their word for you, for two weeks after the last one
    local ago = H.day() - (tonumber(vh.store.get("last", 0)) or 0)
    if type(v) ~= "table" or V.total < 3 or ago < 0 or ago > 14 then return end
    vh.emit("vouch", {id = v.id, list = {{name = "Helping hands", from = "city-rhythm", trust = math.min(90, 50 + 5 * V.total)}}})
  end)
  function V.stop() clear() end
  return V
end
