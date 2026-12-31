-- Cases, the case out of the street: a real crime scene (heard as "crime_scene" and "crime_scene_find", whoever makes it) that nobody has
-- solved. The next day the family or a paper asks you to look again. The place, the day, the kind and the traces are the real ones; who it
-- was is thrown when the case begins, and has nothing to do with looks or names. Nobody of the game is accused, only people of the story.
-- Did you do it yourself, somebody pays you to find yourself. Then you can let it go cold or give yourself up, and blame nobody.
-- The stories are street-case.txt and street-self.txt; what they do not know stands in them as {blanks}, filled in here.
-- Told at the end: "crime_scene_result" {id, kind, state = "caught" or "cold", text, area, day}.
-- H: log(...), begin(id, blanks, marks, places, scene), record() the last answer to "record_ask".
return function(vh, S, M, H)
  local T = {}
  local MOST, DAYS = 3, 10                         -- so many are kept, and for so many days
  local list = vh.store.get("scenes", {})          -- the unsolved: {id, kind, at, area, day, dead, mine, finds = {{what, text, points, about}}, over, asked}
  if type(list) ~= "table" then list = {} end
  local fresh = {}                                 -- id -> the same, while it is still going on
  local function save() vh.store.set("scenes", list) end
  function T.list() return list end
  function T.fresh() return fresh end
  function T.set(l) list, fresh = l, {}; save() end      -- for the tests
  T.KINDS = {murder = "Somebody was killed", shooting = "Somebody shot at people", robbery = "Somebody was robbed", arson = "Somebody set a fire", hit_and_run = "Somebody was run over and left lying there",
    assault = "Somebody was beaten up"}
  -- For each trace: what is found with the one who did it. Things, never what somebody looks like.
  T.PROOF = {
    casings = "A box of cartridges of the same make. Some of them are missing.", blood = "A bandage in the bin, and a shirt that was washed more than once.",
    print = "The same print as in the street, clear and fresh.", tyre = "The same tyres, and a wing that was repaired in a hurry.",
    phone = "The number of that phone, on a note beside the calendar.", camera = "The jacket from the camera picture, at the very back of the locker.",
    cloth = "A photo inside the door. Somebody wears exactly this piece of clothing in it.",
  }
  T.WOMEN = {"Carla Menendez", "Joyce Miller", "Tamika Reed", "Linda Kowalski", "Mei Tran", "Rosalie Baptiste", "Nadia Haddad", "Beth Sorensen"}
  T.MEN = {"Raul Ortega", "Steve Hanley", "Marcus Bell", "Pete Novak", "Danny Wu", "Emile Laurent", "Omar Saleh", "Curtis Boyd"}
  local CHARGE = {murder = "killing somebody", shooting = "shooting at people", robbery = "a robbery", arson = "arson", hit_and_run = "hit and run", assault = "an assault"}
  local function str(v, most) if type(v) == "string" and v ~= "" and #v <= most and not v:find("[|{}]") then return v end end
  local function place(v) if type(v) == "table" and tonumber(v.x) and tonumber(v.y) then return {x = v.x + 0.0, y = v.y + 0.0, z = (tonumber(v.z) or 0) + 0.0} end end
  local function scene(id)                         -- the one we know under this number, new when there is none
    for _, s in ipairs(list) do if s.id == id then return s, true end end
    if not fresh[id] then
      local n, old = 0, nil
      for k, s in pairs(fresh) do n = n + 1; if not old or s.seen < fresh[old].seen then old = k end end
      if n >= 6 then fresh[old] = nil end          -- of scenes that never came to an end only the last ones stay
      fresh[id] = {id = id, finds = {}, seen = vh.ticks()}
    end
    return fresh[id]
  end
  local function drop(id)
    fresh[id] = nil
    for i, s in ipairs(list) do if s.id == id then table.remove(list, i); save() return true end end
  end
  local function keep(s)                           -- it is over and nobody was caught
    fresh[s.id], s.seen = nil, nil
    list[#list + 1] = s
    while #list > MOST do table.remove(list, 1) end
    save()
    H.log("street: %s in %s stays open, %d traces%s", s.kind, s.area, #s.finds, s.mine and ", yours" or "")
  end
  local function key(v) return type(v) == "table" and v.from ~= "cases" and (type(v.id) == "string" or type(v.id) == "number") and tostring(v.id) or nil end
  vh.on("crime_scene_ask", function(_, v)
    local id = key(v)
    if id and v.mine == true then scene(id).mine = true end
  end)
  vh.on("crime_scene", function(_, v)              -- every three seconds while you are near: only what is new is written down
    local id = key(v)
    if not id then return end
    if v.solved == true or v.state == "none" then if drop(id) then H.log("street: %s is solved", id) end return end
    local s, kept = scene(id)
    if kept then return end
    s.kind = T.KINDS[v.kind] and v.kind or s.kind
    s.at = s.at or place(v.at)
    s.area, s.day = str(v.area, 40) or s.area or s.at and S.area(s.at), tonumber(v.day) or s.day or S.day()
    s.dead = math.max(s.dead or 0, tonumber(v.dead) or 0)
    local good = 0                                 -- a trace that says next to nothing carries no case
    for _, f in ipairs(s.finds) do good = math.max(good, f.points) end
    if v.state == "over" then if s.kind and s.at and good > 5 then keep(s) else fresh[id] = nil end end
  end)
  vh.on("crime_scene_find", function(_, v)
    local id = key(v)
    local text = id and str(v.text, 160)
    if not text then return end
    local s, kept = scene(id)
    if v.about == "player" then s.mine = true end
    if #s.finds >= 6 then return end
    for _, f in ipairs(s.finds) do if f.text == text then return end end
    s.finds[#s.finds + 1] = {what = T.PROOF[v.what] and v.what or "print", text = text, points = tonumber(v.points) or 0, about = v.about == "player" and "player" or nil}
    if kept then save() end
  end)
  vh.on("crime_scene_result", function(_, v)       -- the police were quicker, or they have given up: then somebody asks you
    local id = key(v)
    if not id then return end
    if v.state == "caught" or v.state == "known" then if drop(id) then H.log("street: %s: %s without you", id, v.state) end return end
    for _, s in ipairs(list) do if s.id == id then s.cold = true; save() end end
  end)

  function T.due()                                 -- the next day, once the police have given up; when nobody says so, after three days. Turned down twice: never
    local today = S.day()
    for i = #list, 1, -1 do
      local s = list[i]
      if type(s) ~= "table" or type(s.finds) ~= "table" or not place(s.at) or today - (tonumber(s.day) or 0) > DAYS or today < (tonumber(s.day) or 0) then table.remove(list, i); save() end
    end
    for _, s in ipairs(list) do if today > s.day + (s.cold and 0 or 2) and today > (s.asked or 0) then return s end end
  end
  function T.story(s) return s.mine and "street-self" or "street-case" end
  function T.asked(s) s.asked, s.times = S.day(), (s.times or 0) + 1; if s.times >= 2 then drop(s.id) else save() end end      -- turned down: once more a day later
  function T.blanks(s)                             -- what the story gets to know. Pure, so that a test can look at it
    local finds = {}
    for _, f in ipairs(s.finds) do if s.mine or not f.about then finds[#finds + 1] = f end end
    table.sort(finds, function(a, b) if a.points ~= b.points then return a.points > b.points end return a.text < b.text end)
    if not finds[1] then finds = s.finds end
    local function pick(from) local l = {}; for i, x in ipairs(from) do l[i] = x end for i = #l, 2, -1 do local k = math.random(i); l[i], l[k] = l[k], l[i] end return l end
    local women, men = pick(T.WOMEN), pick(T.MEN)
    local paper = (s.dead or 0) == 0
    return {
      area = s.area or "the city", what = T.KINDS[s.kind], proof = T.PROOF[finds[1].what],
      find1 = finds[1].text, find2 = finds[2] and finds[2].text, find3 = finds[3] and finds[3].text,
      why = paper and "I write for a paper, and the police do not call me back." or "It was somebody from my family, and nobody tells us anything.",
      client = women[1], ana = women[2], ben = men[1], carl = men[2],
    }, {two = finds[2] ~= nil, three = finds[3] ~= nil}
  end
  function T.begin(s, told)                        -- told: the blanks the call was made with, so that the same person waits for you
    local blanks, more = T.blanks(s)
    blanks = told or blanks
    local marks = {}
    local who = math.random(3)                     -- one of three, each as likely as the others
    if who == 1 then marks.ana_did = true elseif who == 2 then marks.ben_did = true end
    if more.two then marks.two = true end
    if more.three then marks.three = true end
    H.log("street: %s in %s begins, %d traces", s.kind, tostring(s.area), #s.finds)
    H.begin(T.story(s), blanks, marks, {scene = {x = s.at.x, y = s.at.y, z = s.at.z, name = s.area or "the city"}}, {id = s.id, kind = s.kind, area = s.area, day = s.day, mine = s.mine, cold = s.cold})
  end
  T.drop = drop                                    -- it has really begun

  -- The end. "police": handed over; "self": you gave yourself up; everything else stays open for the city.
  local TEXT = {police = "Somebody was handed over to the police.", self = "Somebody walked into a station and said: it was me.", open = "The matter stays open. Nobody looks at it any more."}
  function T.over(s, label)
    if type(s) ~= "table" then return end
    local how = label:match("^police") and "police" or label == "self" and "self" or "open"
    if how ~= "open" or not s.cold then vh.emit("crime_scene_result", {id = s.id, from = "cases", kind = s.kind, state = how == "open" and "cold" or "caught", text = TEXT[how], area = s.area, day = S.day()}) end      -- that it is cold has been said once
    H.log("street: %s ends %s", tostring(s.id), how)
    if how == "self" then T.confess(s) end
  end
  function T.confess(s)                            -- what the police already have about that day, else a new entry
    local r = H.record()
    for _, e in ipairs(type(r) == "table" and type(r.last) == "table" and r.last or {}) do
      if type(e) == "table" and e.id ~= nil and e.state == "open" and tonumber(e.day) == tonumber(s.day) then
        vh.emit("record_set", {id = e.id, confessed = true, found = 30})
        return "record"
      end
    end
    vh.emit("offence", {id = "cases:" .. tostring(s.id), from = "cases", what = CHARGE[s.kind], grade = (s.kind == "robbery" or s.kind == "assault") and 2 or 3, seen = "nobody", evidence = 80, violent = s.kind ~= "arson" or nil, area = s.area, day = s.day})
    return "offence"
  end
  vh.on("player_spawned", function() fresh = {} end)
  return T
end
