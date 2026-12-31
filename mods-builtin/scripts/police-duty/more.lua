-- Police duty, two more calm calls (duty.lua loads this and gives it what its own calls use). VINCO (PolyForm Noncommercial 1.0.0), own work.
-- In testing.
--   noise   music in the middle of the night, only from 20 to 6 o'clock: hear both, then decide. A warning for whoever sees it, a ticket the third
--           time, and when somebody screams inside: look first, then take them in
--   drunk   somebody with the car key in their hand, beside a car that stands there. Ask, a breath test, then decide: the key and a taxi under
--           0.8, take them in from 0.8, let them drive only at 0.0. Nobody drives off: that would be a chase, and this is a calm call
return function(D)                                -- D: S, KINDS, TALK, talk(c, q, name, text, options, fn), done(c, good, sum, text), say(text), arrest(ped, kind)
  local S, talk, done, say = D.S, D.talk, D.done, D.say
  local M = {}
  M.NOISE = {
    {"Is it that loud? I am sorry, it is my birthday. I turn it down.", "It is the first time, I must say. But I have to get up at five.", right = "warn"},
    {"Not you again. It is my flat, and it is my music.", "That is the third time this month. Your colleagues wrote it down twice.", right = "ticket"},
    {"Everything is fine here. Only music. You can go again.", "Fine? Somebody is screaming in there, and then the music gets louder.", right = "take", screams = true},
  }
  M.DRUNK = {
    {"Nothing at all, officer. I only look for my key hole.", level = 0.0}, {"One beer with the meal. All right, two.", level = 0.4}, {"A glass or three. It is only round the corner.", level = 0.7},
    {"I drive better like this, ask anybody.", level = 1.1}, {"What car? Is that my car?", level = 1.6},
  }
  M.LIMIT = 0.8
  D.KINDS[#D.KINDS + 1] = {id = "noise", text = "loud music in the middle of the night", people = 2, pay = 180, late = true}
  D.KINDS[#D.KINDS + 1] = {id = "drunk", text = "somebody drunk stands at their car with the key", people = 1, pay = 260}
  function M.night(hour) return hour >= 20 or hour < 6 end
  function M.fits(kind) return not kind.late or M.night(S.hour()) end
  local function takeIn(c, q, kind)               -- a real arrest, as with the shoplifter: off the stage, but not given back to the game
    local ped = q.ped
    q.ped = nil; S.leave(q, "arrested", "stay"); q.ped = ped
    D.arrest(ped, kind)
  end
  function D.TALK.noise(c, q)
    c.heard = c.heard or {}
    local who = q.no
    if not (c.heard[1] and c.heard[2]) then
      return talk(c, q, who == 1 and "The one with the music" or "The neighbour", c.of[who], {{id = "ok", text = "I have heard you"}}, function(id)
        if id then c.heard[who] = true; say(c.heard[1] and c.heard[2] and "you have heard both. Talk to one of them again to decide" or "now the other one") end
      end)
    end
    local options = {{id = "warn", text = "A warning"}, {id = "ticket", text = "A ticket"}, {id = "look", text = "Look inside", why = c.looked and "You did" or nil}}
    if c.looked then options[4] = {id = "take", text = "Take them in"} end
    talk(c, q, "Your decision", c.looked and (c.of.screams and "In the back room somebody sits on the floor and holds their arm. They nod when you ask who it was." or "Bottles, a cake, eleven people. Nobody is hurt.") or "What do you do?", options, function(id)
      if not id then return end
      if id == "look" then c.looked = true; return say(c.of.screams and "you go in. Somebody is hurt in there. Talk to one of them again to decide" or "you go in. It is only a party. Talk to one of them again to decide") end
      local good = id == c.of.right
      local host = c.people[1]
      local taken = good and id == "take" and S.alive(host.ped)
      if taken then c.keep = host end
      done(c, good, good and c.kind.pay or 0, good and (id == "take" and "you looked, and it was right" or "it is quiet now") or c.of.screams and "somebody was hurt in there, and you left them" or "that was not the measure. They will complain")
      if taken then takeIn(c, host, {text = "somebody who hurt another one at home", pay = 150, has = {"phone", "nothing"}}) end
    end)
  end
  local SAYS = {                                   -- what is said of your decision, right or wrong
    drive = {good = "sober. They may drive", bad = "you let somebody drive who had been drinking"},
    key = {good = "the taxi is on its way, and the key waits at the station", bad = "that much is a matter for the court, not for a taxi"},
    take = {good = "far too much to drive. They come along", bad = "that was too hard for a glass or two"},
  }
  function M.verdict(level)                        -- which decision is right at this level
    if level == 0 then return "drive" end
    return level < M.LIMIT and "key" or "take"
  end
  function D.TALK.drunk(c, q)
    if not c.tested then
      return talk(c, q, c.asked and "The breath test" or "At the car", c.asked and c.of[1] or "Good evening, officer. I was just about to drive home.", c.asked and {{id = "test", text = "Blow into this, please"}} or {{id = "ask", text = "What did you have to drink?"}, {id = "test", text = "Blow into this, please"}}, function(id)
        if id == "ask" then c.asked = true; say("they answer. Talk to them again")
        elseif id == "test" then c.tested = true; say(string.format("the device says %.1f. Talk to them again to decide", c.of.level)) end
      end)
    end
    talk(c, q, "Your decision", string.format("The device says %.1f. The limit is %.1f.", c.of.level, M.LIMIT), {{id = "key", text = "Take the key and call a taxi"}, {id = "take", text = "Take them in"}, {id = "drive", text = "Let them drive"}}, function(id)
      if not id then return end
      local level = c.of.level
      if id == "key" and level == 0 then return done(c, nil, 100, "they were sober, but nobody is angry about a taxi") end
      local good = id == M.verdict(level)
      local taken = good and id == "take" and S.alive(q.ped)
      if taken then c.keep = q end
      local word = SAYS[id] or SAYS.take
      done(c, good, good and c.kind.pay or 0, good and word.good or word.bad)
      if taken then takeIn(c, q, {text = "somebody who wanted to drive drunk", pay = 150, has = {"phone", "nothing"}}) end
    end)
  end
  return M
end
