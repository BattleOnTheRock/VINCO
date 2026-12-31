-- People answer, your word back: what you can say to somebody who has just spoken to you, how they take it, and one more round. main.lua loads it.
--   first round    friendly, a joke, sorry, cheeky, cold. How they take it depends on what they said and on what they think of you
--   second round   ask how it is around here, wish them a good day, or really talk to them (part Conversations)
-- Everything stands in one panel beside them. Walking off or saying nothing costs nothing. H: what main.lua gives.
return function(H)
  local vh = H.vh
  local M = {}
  local MINE = {bumped = true, aimed = true, held = true, honk = true}      -- you did that to them: here sorry means something
  local function one(list) return list[math.random(#list)] end
  -- id, what you say, your voice, and how they take it: -> what they say, what it does to their opinion, their voice, and whether they stay
  M.TONES = {
    {id = "kindly", text = "Nice of you to say so", mine = "I did not mean to scare you", voice = "thanks", take = function(what)
      if what == "aimed" or what == "held" then return "Just ... stay where you are, okay?", 1, "scared", false end
      if MINE[what] then return one({"It's all right. Watch where you're going", "Fine. No harm done"}), 1, "agree", true end
      return one({"You're nice. That's rare around here", "Well, thank you. Have a good one", "See? People can be friendly"}), 1, "thanks", true
    end},
    {id = "joke", text = "Make a joke of it", mine = "Make a joke of it", voice = "agree", take = function(what, mood)
      if mood < 0 or what == "aimed" or what == "held" then return one({"Is that supposed to be funny?", "I'm not laughing"}), -1, "whatever", false end
      if math.random(100) <= 70 then return one({"Ha! That's a good one", "All right, that was funny"}), 1, "agree", true end
      return "I don't get it", 0, "whatever", true
    end},
    {id = "sorry", text = "Sorry, I have to go", mine = "Sorry, that was my fault", voice = "apology", take = function(what)
      if not MINE[what] then return "No problem. Take care", 0, "bye", false end
      if what == "aimed" or what == "held" then return "Just ... stay where you are, okay?", 1, "scared", false end
      return one({"It's all right. Watch where you're going", "Fine. No harm done"}), 2, "agree", true
    end},
    {id = "cheeky", text = "Nobody asked you", mine = "Get out of the way, then", danger = true, voice = "insult", take = function(_, mood)
      if mood > 0 then return "Ha. Same to you", 0, "agree", true end
      return one({"Very funny. Keep walking", "What a charming person"}), -1, "insult", false
    end},
    {id = "cold", text = "Say nothing and look at them", mine = "Say nothing and look at them", take = function(_, mood)
      if mood < 0 then return "What? ... Okay, okay. I'm going", 0, "scared", false end
      return one({"Okay ... never mind", "Not a talker. I see"}), 0, "whatever", false
    end},
  }
  local function around()                        -- how it is here: what this part of town thinks of you, and the news
    local town, news = H.town(), H.headline()
    if town == "admired" then return "Good. Since you are around, people sleep better" end
    if town == "shunned" then return "People lock their doors. You would know why" end
    if news then return H.tr("Did you see the news?") .. " " .. H.tr(news) end
    return one({"Quiet. Most days", "Loud, expensive and hot. I'd never leave", "Ask me again when the rent is paid"})
  end
  local panel, last                              -- the open one; {tone, reply} for the page
  function M.close() if panel then vh.note_close(panel); panel = nil end end
  function M.open() return panel ~= nil end
  local function show(p, text, options, hear, seconds)
    M.close()
    panel = vh.talk{ped = p, name = "Passer-by", text = text, options = options, seconds = seconds or 12, on_answer = function(id)
      panel = nil
      if id then hear(id) end
    end}
    return panel ~= nil
  end
  local function second(p, reply)
    local list = {{id = "ask", text = "How is it around here?"}, {id = "bye", text = "Have a good day"}}
    if H.runs("conversations") then table.insert(list, 1, {id = "talk", text = "Do you have a minute?"}) end
    show(p, reply, list, function(id)
      if not H.fits(p) then return end
      if id == "talk" then return vh.emit("talk_start", {who = tostring(p)}) end
      if id == "bye" then H.lift(p, 1); H.voice(p, "bye") return end
      show(p, around(), nil, function() end, 5)
    end)
  end
  function M.answer(o, id)                       -- O: {p, what}: who said what
    for _, t in ipairs(M.TONES) do
      if t.id == id then
        local mood = H.mood(o.p)
        local reply, by, line, stays = t.take(o.what, mood)
        if t.voice then H.mine(o.p, t.voice) end
        vh.log("people-talk: you answer " .. id .. " to " .. o.what .. ", they had " .. mood)
        last = id
        vh.after(1200, function()
          if not H.fits(o.p) then return end
          H.lift(o.p, by)
          H.voice(o.p, line)
          vh.emit("talked", {what = id, mood = H.mood(o.p), who = tostring(o.p), from = "people-talk"})
          if stays then second(o.p, reply) else show(o.p, reply, nil, function() end, 4) end
        end)
        return true
      end
    end
  end
  function M.ask(o)                              -- the panel with the five of them
    local list = {}
    for i, t in ipairs(M.TONES) do list[i] = {id = t.id, text = MINE[o.what] and t.mine or t.text, danger = t.danger} end
    if o.what == "dog" then table.insert(list, 1, {id = "pet", text = "Go ahead, it likes people"}) end
    return show(o.p, "They look at you.", list, function(id)
      if not H.fits(o.p) then return end
      if id == "pet" then H.lift(o.p, 2) last = "pet" vh.emit("pet_asked", {who = tostring(o.p)}) return end      -- Pet does the rest
      M.answer(o, id)
    end, 10)
  end
  function M.last() return last or "nothing yet" end
  return M
end
