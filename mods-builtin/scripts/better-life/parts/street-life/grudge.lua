-- Street life, people from your work with the police (Police duty tells of them with "duty_memory"). Part of back.lua: it keeps them on its one
-- list and sends them; here is only how heated somebody is, what they say, and what that comes to. Nothing here asks the game.
--   how        ticket, arrest, hurt (you shot them), dead (somebody of the family comes), mercy (you let them go: thanks, and a hint)
--   heat       0 to 100. It starts with what happened, whether it was fair and their temper. Listening cools, most at the beginning. To explain
--              helps only after that, and more when it was fair. To send them away works with the calm, and with an officer beside you
--   20         settled for good
--   100        too much: words only for a ticket, blows after an arrest, a gun only after blood. As the setting allows (HARM), with days between
--   TURNS      after so many answers they go. Still angry, they come once more, more heated, and never again
return function()
  local G = {TURNS = 6, FISTS = 4, GUN = 10}       -- the last two: days between two of them
  local SEV = {ticket = 1, mercy = 1, arrest = 2, hurt = 3, dead = 3}
  local START = {ticket = 35, arrest = 50, hurt = 65, dead = 70}
  local REST = {ticket = {1, 3}, mercy = {1, 3}, arrest = {3, 6}, hurt = {4, 8}, dead = {2, 5}}      -- days until they come
  local CHANCE = {ticket = 30, mercy = 50, arrest = 45, hurt = 70, dead = 70}
  function G.sev(how) return SEV[how] end
  function G.days(how) return REST[how][1], REST[how][2] end
  function G.chance(how) return CHANCE[how] end
  function G.clean(d)                              -- what came with an event or out of the store, or nil
    if type(d) ~= "table" or not SEV[d.how] then return nil end
    local function text(v, most) return type(v) == "string" and v ~= "" and v:sub(1, most) or nil end
    return {how = d.how, what = text(d.what, 80), area = text(d.area, 40) or "Vice City", fair = d.fair ~= false, hot = d.hot == true, kin = d.kin == true or d.how == "dead", again = d.again == true or nil}
  end
  function G.start(d)
    return math.min(90, (START[d.how] or 0) + (d.fair and 0 or 15) + (d.hot and 10 or 0) + (d.again and 10 or 0))
  end
  -- t: {heat, turns, heard, said}; act: listen, explain, away or nil (no answer); near: an officer stands beside you. -> "settled", "goes", "acts" or nil
  function G.step(d, t, act, near)
    t.turns = (t.turns or 0) + 1
    if act == "listen" then
      t.heard = (t.heard or 0) + 1
      t.heat = t.heat - ({26, 16, 8})[t.heard] or t.heat - 4
    elseif act == "explain" then
      if (t.heard or 0) == 0 then t.heat = t.heat + 8
      else t.heat, t.said = t.heat - (d.fair and 18 or 5) / (t.said and 2 or 1), true end
    elseif act == "away" then
      if near or not d.hot and t.heat < 60 then return "goes" end
      t.heat = t.heat + (d.hot and 22 or 10)
    else t.heat = t.heat + 10 end
    if t.heat <= 20 then return "settled" end
    if t.heat >= 100 then return "acts" end
    return t.turns >= G.TURNS and "goes" or nil
  end
  -- What it comes to. harm: 1 only words, 2 without weapons, 3 everything; since: {fists, gun}, days since the last one. -> "words", "fists" or "gun"
  function G.acts(d, harm, since)
    if harm < 2 or SEV[d.how] < 2 or since.fists < G.FISTS then return "words" end
    if harm > 2 and SEV[d.how] > 2 and d.hot and since.gun >= G.GUN then return "gun" end
    return "fists"
  end
  -- The first sentence says who it is and what it is about: the look alone is not enough, two people may look the same.
  local FIRST = {
    ticket = "\"%s, remember? You gave me a ticket in %s. Do you know what that costs me?\"",
    arrest = "\"%s, remember? You put the cuffs on me in %s, in front of everybody.\"",
    hurt = "\"%s, remember? You shot me in %s. I still feel it when it rains.\"",
    mercy = "\"%s, remember? You let me go in %s. Nobody ever did that for me.\""}
  function G.first(d, name)
    local area = d.area
    if d.how == "dead" then return string.format("\"You are the one from the police. %s was family, and died in %s. You were there.\"", name, area) end
    if d.kin then return string.format("\"You are the one from the police. %s is family, and sits in a cell now, because of that day in %s.\"", name, area) end
    return string.format(FIRST[d.how], name, area)
  end
  local LATER = {
    listen = {"\"I have not slept well since. And nobody asks.\"", "\"All right. At least somebody listens.\"", "\"I think that was all of it.\""},
    fair = "\"I know. I know what I did. It still hurts.\"", unfair = "\"You know yourself that it was not right.\"",
    early = "\"You explain it to me? You have not even heard me!\"", away = "\"You do not send me away. Not again!\"", none = "\"Say something! Are you listening at all?\""}
  function G.answer(d, t, act)
    if act == "listen" then return LATER.listen[math.min(3, t.heard)] end
    if act == "explain" then return t.said and (d.fair and LATER.fair or LATER.unfair) or LATER.early end
    return act == "away" and LATER.away or LATER.none
  end
  function G.mood(heat) return heat >= 80 and "They shake with anger" or heat >= 55 and "They are angry" or heat >= 35 and "They calm down" or "They are almost through" end
  return G
end
