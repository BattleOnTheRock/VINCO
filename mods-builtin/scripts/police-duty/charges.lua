-- Police duty, what somebody is charged with, and how well each charge stands. Only words and numbers, no game in here, so that a test can
-- run it a thousand times. duty.lua asks and pays (U.report, U.verdicts).
--   the facts      f: act (what the call was about, a word of CHARGES), what (the same as a sentence), car (a chase by car), ran, armed,
--                  attacked (they shot or stabbed first), found (a thing of search.lua), clear (a witness who does not waver), confessed,
--                  proof (a trace that says it was them), warrant, no (you know them from before)
--   three levels   2 backed up, 1 only your word, 0 nothing behind it; each with the reason in words, so that you see what is missing
--   the verdict    backed up holds. Only your word holds mostly the first time and less each time after that; a report without such a charge
--                  makes up for one. Nothing behind it always falls, and a heavy one like that costs standing
--   one deed       two charges for the same deed: only the heavier one that holds counts
-- The player as the accused has the same thing in the part Court: there law.lua shows what speaks against you before you answer.
return function()
  local C = {MOST = 5}
  C.CHARGES = {                                  -- weight 1 to 3; deed: charges with the same word are about the same thing
    {id = "theft", text = "Theft", weight = 1, deed = "act", fits = {goods = true, wallet = true}},
    {id = "cartheft", text = "Theft of a car", weight = 2, deed = "act", fits = {tools = true}},
    {id = "robbery", text = "Robbery", weight = 3, deed = "act", fits = {pistol = true, knife = true}},
    {id = "threat", text = "A threat with a weapon", weight = 2, deed = "act", fits = {pistol = true, knife = true}},
    {id = "hurt", text = "Hurting somebody", weight = 2, deed = "act", fits = {}},
    {id = "damage", text = "Breaking what is not theirs", weight = 1, deed = "act", fits = {tools = true}},
    {id = "race", text = "Reckless driving", weight = 1, deed = "drive", fits = {}},
    {id = "weapon", text = "Carrying a weapon", weight = 2, deed = "weapon", fits = {}},
    {id = "flight", text = "Running from the police", weight = 1, deed = "flight", fits = {}},
    {id = "attack", text = "An attack on an officer", weight = 3, deed = "attack", fits = {}},
    {id = "warrant", text = "An old warrant", weight = 2, deed = "warrant", fits = {}},
  }
  local BY = {}
  for _, c in ipairs(C.CHARGES) do BY[c.id] = c end
  function C.get(id) return BY[id] end
  C.LEVEL = {[0] = "nothing behind it", [1] = "only your word", [2] = "backed up"}

  -- How one charge stands. -> level, the reason
  function C.level(id, f)
    local c = BY[id]
    if id == "weapon" then
      if f.found == "knife" or f.found == "pistol" then return 2, "You found it on them" end
      if f.armed then return 2, "They had it in their hand" end
      return 0, "No weapon was seen or found"
    elseif id == "flight" then
      if f.car or f.ran then return 2, "You were right behind them" end
      return 0, "They did not run"
    elseif id == "attack" then
      if f.attacked then return 2, "They went for you first" end
      if f.armed then return 1, "They had a weapon, and nobody else saw the rest" end
      return 0, "Nobody attacked you"
    elseif id == "warrant" then
      if f.warrant then return 2, "The radio knows of it" end
      return 0, "There is none"
    elseif id == "race" then
      if f.car and f.act == id then return 2, "You drove behind them the whole way" end
      if f.car then return 1, "Only you saw how they drove" end
      return 0, "Nobody saw them drive"
    end
    if f.act == id then
      if f.confessed then return 2, "They said it was them" end
      if c.fits[f.found] then return 2, "What they carried fits" end
      if f.proof then return 2, "A trace at the place fits" end
      if id == "cartheft" and f.car then return 2, "They sat at the wheel of it" end
      if f.clear then return 2, "A witness is sure of it" end
      return 1, "A caller said so, and nobody else"
    end
    if c.fits[f.found] then return 1, "What they carried could mean that" end
    return 0, "Nothing points to it"
  end
  -- The list for the window, the best first, at most five. pick: chosen already. Below them a few that would be nice to have.
  function C.offer(f)
    local list = {}
    for i, c in ipairs(C.CHARGES) do
      local level, why = C.level(c.id, f)
      list[i] = {id = c.id, text = c.text, weight = c.weight, level = level, why = why, no = i, pick = level == 2 or level == 1 and c.id == f.act}
    end
    table.sort(list, function(a, b)
      if a.pick ~= b.pick then return a.pick end
      if a.level ~= b.level then return a.level > b.level end
      if a.weight ~= b.weight then return a.weight > b.weight end
      return a.no < b.no
    end)
    for i = #list, C.MOST + 1, -1 do list[i] = nil end
    return list
  end
  function C.chance(level, words)                 -- in percent; words: how many of the last ones were only your word
    return level == 2 and 100 or level == 1 and math.max(20, 80 - 10 * math.max(0, words or 0)) or 0
  end
  function C.words(list, had)                     -- the number to remember after this report
    local mine = 0
    for _, x in ipairs(list) do if x.level == 1 then mine = mine + 1 end end
    return math.max(0, math.min(10, (tonumber(had) or 0) + (mine > 0 and mine or -1)))
  end
  local DAYS = {4, 20, 90}
  -- What the court says. list: {{id, level}, ...} as it was filed; o: words, before (they were caught by you once already); dice() -> 1 to 100
  -- -> {guilty, held = {ids, the heaviest first}, fell = {ids}, days, share (of the pay of the arrest, on top), standing}
  function C.verdict(list, o, dice)
    local best, held, fell, empty, weak, seen = {}, {}, {}, 0, false, {}
    for _, x in ipairs(list) do
      local c = BY[x.id]
      if c and not seen[x.id] then
        seen[x.id] = true
        if x.level < 2 then weak = true end
        if dice() <= C.chance(x.level, o.words) then
          local other = best[c.deed]
          if not other or other.weight < c.weight then best[c.deed] = c end
        else
          fell[#fell + 1] = c.id
          if x.level == 0 and c.weight >= 2 then empty = empty + 1 end
        end
      end
    end
    for _, c in pairs(best) do held[#held + 1] = c end
    table.sort(held, function(a, b) if a.weight ~= b.weight then return a.weight > b.weight end return a.id < b.id end)
    local days = 0
    for i, c in ipairs(held) do days = days + DAYS[c.weight] * (i == 1 and 1 or 0.25) end
    local r = {guilty = #held > 0, held = {}, fell = fell, days = math.ceil(days * (o.before and 1.25 or 1))}
    for i, c in ipairs(held) do r.held[i] = c.id end
    r.share = r.guilty and math.max(0, math.min(0.6, 0.2 + 0.05 * held[1].weight + 0.1 * (#held - 1)) - 0.15 * empty) or 0
    r.standing = (not r.guilty and -3 or not weak and 3 or 0) - math.min(4, 2 * empty)
    return r
  end
  function C.clean(list)                          -- as it comes out of a save -> a list, or nil when there is nothing usable in it
    if type(list) ~= "table" then return nil end
    local out = {}
    for _, x in ipairs(list) do
      local level = type(x) == "table" and math.tointeger(tonumber(x.level)) or nil
      if type(x) == "table" and BY[x.id] and level and level >= 0 and level <= 2 and #out < C.MOST then out[#out + 1] = {id = x.id, level = level} end
    end
    return #out > 0 and out or nil
  end
  return C
end
