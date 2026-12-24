-- Record and court, the arithmetic: how likely a conviction is, and what follows. No game in here, only numbers, so that a test can
-- run it a thousand times. Every number the player sees comes from the same function that decides.

local L = {}
L.BASE = {officer = 70, camera = 60, witness = 50, nobody = 25}      -- who saw it; nobody: a suspicion only
L.LAWYER = {[0] = 0, [1] = -15, [2] = -30}
L.PRICE = {[1] = 2500, [2] = 9000}
L.SUM = {150, 600, 2500}                         -- what a small, a middle and a severe matter costs at least

-- c: {seen, against (a photo shows you), confessed, others (more matters in the last 20 days), lawyer 0 to 2, damage (made good),
--     witness ("persuaded", "bribed" or "blown"), proper (in time, clean, no gun in the hand), late (late, or only the lawyer came)}
-- Answers the chance in percent, 5 to 95, and what it is made of: {{text, points}, ...}
function L.chance(c)
  local parts, sum = {}, 0
  local function add(text, p) if p ~= 0 then parts[#parts + 1] = {text, p}; sum = sum + p end end
  local seen = L.BASE[c.seen] and c.seen or "nobody"
  add(({officer = "An officer saw it", camera = "A camera saw it", witness = "A witness saw it", nobody = "Only a suspicion"})[seen], L.BASE[seen])
  if c.confessed then add("You said it was you", 20) elseif c.against then add("A photo shows you", 20) end
  add("Other matters", math.min(20, 5 * math.max(0, math.floor(tonumber(c.others) or 0))))
  add(c.lawyer == 2 and "A top lawyer" or "A good lawyer", L.LAWYER[c.lawyer or 0] or 0)
  if c.damage then add("The damage is paid", -10) end
  if c.witness == "persuaded" then add("The witness thought again", -20) elseif c.witness == "bribed" then add("The witness was paid", -25)
  elseif c.witness == "blown" then add("The bribe came out", 30) end
  if c.proper then add("In time, clean and unarmed", -5) end
  if c.late then add("Late, or without you", 10) end
  return math.max(5, math.min(95, sum)), parts
end

-- What the judge says when you are guilty. ask: "less", "work", "chance" or nil; o: {prison = is the part Prison there, traffic, minutes}
-- -> {result, sum, days, parts, minutes, also}      also: a second one beside it
function L.sentence(c, ask, o)
  local g = math.max(1, math.min(3, c.grade or 1))
  local sum = math.max(tonumber(c.fine) or 0, L.SUM[g])
  if c.confessed then sum = sum * 0.7 end
  if c.sorry then sum = sum * 0.85 end
  sum = math.floor(sum + 0.5)
  if g == 1 then
    if o.traffic and ask == "work" then return {result = "course", sum = 0, days = 5} end
    return {result = "fine", sum = ask == "less" and math.floor(sum * 0.8) or sum, days = 0, parts = 1}
  elseif g == 2 then
    if ask == "work" then return {result = "community", sum = 0, days = 6} end
    if ask == "chance" then return {result = "probation", sum = 0, days = math.min(6, 3 + (c.others or 0))} end
    if ask ~= "less" and o.traffic then return {result = "driving_ban", sum = 0, days = 3} end
    return {result = "fine", sum = sum, days = 0, parts = 3}
  end
  if o.prison then
    local minutes = math.min(25, 10 + 5 * math.min(3, c.others or 0) + ((c.confessed or c.sorry) and -3 or 0) + (c.lawyer == 2 and -5 or 0))
    return {result = "prison", sum = 0, days = math.max(1, math.ceil(minutes / 10)), minutes = math.max(5, minutes)}
  end
  return {result = "fine", sum = math.min(20000, sum * 2), days = 0, parts = 3, also = {result = "probation", days = 6}}
end
return L
