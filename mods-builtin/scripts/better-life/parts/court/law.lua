-- Record and court, the arithmetic: how likely a conviction is, and what follows. No game in here, only numbers, so that a test can
-- run it a thousand times. Every number the player sees comes from the same function that decides.

local L = {}
L.BASE = {officer = 70, camera = 60, witness = 50, nobody = 25}      -- who saw it; nobody: a suspicion only
L.LAWYER = {[0] = 0, [1] = -15, [2] = -30}
L.PRICE = {[1] = 2500, [2] = 9000}
L.SUM = {150, 600, 2500}                         -- what a small, a middle and a severe matter costs at least
-- A severe matter is one of three: a crime, a killing, and several dead or an officer. from, to: minutes of prison you play yourself; share:
-- of the money you have; least: what it costs whoever has little; days: of probation afterwards. "Strict" makes share and days half as much again.
L.SEVERE = {{from = 3, to = 5, share = 0.05, least = 0, days = 6}, {from = 6, to = 8, share = 0.15, least = 10000, days = 15}, {from = 8, to = 10, share = 0.25, least = 20000, days = 25}}
L.MOST = 10                                      -- minutes at a stretch, whatever comes together
function L.killing(c) return c.worst == true or c.dead == true or (tonumber(c.grade) or 1) >= 3 and tostring(c.what):find("^killing ") ~= nil end
function L.level(c) return c.worst and 3 or L.killing(c) and 2 or 1 end

-- c: {seen, against (a photo shows you), confessed, others (more matters in the last 20 days), lawyer 0 to 2, damage (made good),
--     witness ("persuaded", "bribed" or "blown"), proper (in time, clean, no gun in the hand), late (late, or only the lawyer came),
--     speaks (the name of somebody who knows you and speaks for you)}
-- Answers the chance in percent, 5 to 95, and what it is made of: {{text, points}, ...}
function L.chance(c)
  local parts, sum = {}, 0
  local function add(text, p) if p ~= 0 then parts[#parts + 1] = {text, p}; sum = sum + p end end
  local seen = L.BASE[c.seen] and c.seen or "nobody"
  add(({officer = "An officer saw it", camera = "A camera saw it", witness = "A witness saw it", nobody = "Only a suspicion"})[seen], L.BASE[seen])
  if c.confessed then add("You said it was you", 20) elseif c.against then add("A photo shows you", 20) end
  if c.found and not c.confessed then add("What the detective found out", c.found) end
  add("Other matters", math.min(20, 5 * math.max(0, math.floor(tonumber(c.others) or 0))))
  add(c.lawyer == 2 and "A top lawyer" or "A good lawyer", L.LAWYER[c.lawyer or 0] or 0)
  if c.own then add("The other one began", -20) end
  if c.damage then add("The damage is paid", -10) end
  if c.witness == "persuaded" then add("The witness thought again", -20) elseif c.witness == "bribed" then add("The witness was paid", -25)
  elseif c.witness == "blown" then add("The bribe came out", 30) end
  if c.speaks then add("Somebody speaks for you", -10) end
  if c.proper then add("In time, clean and unarmed", -5) end
  if c.late then add("Late, or without you", 10) end
  return math.max(5, math.min(95, sum)), parts
end

-- What the judge says when you are guilty. ask: "less", "work", "chance" or nil; o: {prison = is the part Prison there, traffic, strict}
-- -> {result, sum, days, parts, minutes, share, after, rest, also}      also: a list of what comes beside it
--    share   this part of your money instead of the sum, when it is more; after: days of probation once the prison is over
--    rest    {minutes, share}: what you serve when you are convicted again before the probation ends
-- c.rest: you were on probation when it happened, and this is what was left over from then. It comes on top.
local function plain(c, ask, o)
  local g = math.max(1, math.min(3, c.grade or 1))
  if c.often and g == 2 then g = 3 end             -- the third offence within twelve days counts like a crime
  local sum = math.max(tonumber(o.fine or c.fine) or 0, L.SUM[g])      -- o.fine: the fine of the matter before prices were weighed
  if c.confessed then sum = sum * 0.7 end
  if c.sorry then sum = sum * 0.85 end
  sum = math.floor(sum + 0.5)
  if g == 1 then
    if o.traffic and ask == "work" then return {result = "course", sum = 0, days = 5} end
    return {result = "fine", sum = ask == "less" and math.floor(sum * 0.8) or sum, days = 0, parts = 1}
  elseif g == 2 then
    if ask == "work" then return {result = "community", sum = 0, days = 6} end
    if ask == "chance" and not c.rest then return {result = "probation", sum = 0, days = math.min(6, 3 + (c.others or 0)), rest = {minutes = 3, share = 0.025}} end
    if ask ~= "less" and o.traffic then return {result = "driving_ban", sum = 0, days = 3} end
    return {result = "fine", sum = sum, days = 0, parts = 3}
  end
  local v, hard = L.SEVERE[L.level(c)], o.strict and 1.5 or 1
  local mild = (c.confessed and 0.7 or 1) * (c.sorry and 0.85 or 1)
  local minutes = (v.from + v.to) // 2 + ((c.others or 0) > 0 and 1 or 0) - ((c.confessed or c.sorry) and 1 or 0) - (c.lawyer == 2 and 1 or 0)
  minutes = math.max(v.from, math.min(v.to, minutes))
  local share, days = v.share * hard * mild, math.ceil(v.days * hard)
  local money = {result = "fine", sum = math.max(math.min(20000, sum * 2), math.floor(v.least * mild)), share = share, days = 0, parts = 3}
  local rest = {minutes = math.max(3, math.ceil(minutes / 2)), share = share / 2}
  if o.prison then return {result = "prison", sum = 0, days = 1, minutes = minutes, after = days, rest = rest, also = {money}} end
  money.rest, money.also = rest, {{result = "probation", sum = 0, days = days}}
  return money
end
function L.sentence(c, ask, o)
  local v, r = plain(c, ask, o), c.rest
  if not r or (c.grade or 1) < 2 then return v end      -- a small matter does not call the rest in
  v.also, v.called = v.also or {}, true
  if o.prison then
    if v.result == "prison" then v.minutes = math.min(L.MOST, v.minutes + r.minutes)
    else table.insert(v.also, {result = "prison", sum = 0, days = 1, minutes = math.max(3, math.min(L.MOST, r.minutes))}) end
  elseif v.result == "fine" then v.sum, v.share, v.parts = v.sum + L.SUM[3], (v.share or 0) + r.share, 3
  else table.insert(v.also, {result = "fine", sum = L.SUM[3], share = r.share, days = 0, parts = 3}) end
  return v
end
-- What a fine is in the end. money: what you have; weigh: a sum as it costs here; most: the highest a share may come to, or nil
function L.amount(r, money, weigh, most)
  local sum = (r.sum or 0) > 0 and weigh(r.sum) or 0
  if r.share then sum = math.max(sum, math.min(most or math.huge, math.floor(math.max(0, money) * r.share + 0.001))) end
  return sum
end
return L
