-- Police duty, what kind of person somebody is: what you can see of it, and what your words do. Only words and numbers, no game in here, so
-- that a test can run it a thousand times.
--   seven kinds    gives (gives up), afraid, drunk, hides, runs, knife (holds one and does not want to use it), shoots
--   the signs      one line before you have to choose. Some of them fit two kinds, so looking helps and is no answer sheet. It is always
--                  what somebody does, never what they look like
--   three words    calm, order, warn. What works on one kind makes another one run. A gun in your hand, distance, your backup, how you came
--                  and what you did to them before change it; whoever is spoken to calmly a second time is easier to reach
return function()
  local N = {KINDS = {"gives", "afraid", "drunk", "hides", "runs", "knife", "shoots"}, WORDS = {"calm", "order", "warn"}}
  -- How likely somebody gives up, in percent.
  N.BASE = {
    gives = {calm = 90, order = 80, warn = 60}, afraid = {calm = 85, order = 40, warn = 15}, drunk = {calm = 70, order = 30, warn = 15},
    hides = {calm = 50, order = 75, warn = 60}, runs = {calm = 25, order = 45, warn = 55}, knife = {calm = 60, order = 35, warn = 55}, shoots = {calm = 20, order = 15, warn = 45},
  }
  local GUN = {gives = -5, afraid = -30, drunk = -20, hides = 5, runs = 5, knife = 10, shoots = 15}
  -- What they do when it did not work. Three times nothing: whoever is no danger gives in, everybody else runs.
  local ELSE = {
    gives = {calm = "again", order = "again", warn = "run"}, afraid = {calm = "again", order = "again", warn = "run"}, drunk = {calm = "again", order = "again", warn = "run"},
    hides = {calm = "again", order = "run", warn = "run"}, runs = {calm = "run", order = "run", warn = "run"}, knife = {calm = "again", order = "draw", warn = "draw"}, shoots = {calm = "again", order = "shoot", warn = "shoot"},
  }
  N.SOFT = {gives = true, afraid = true, drunk = true}      -- they talk when they give up
  -- o: gun (in your hand), stun, mate (your backup stands near), far (metres), rough (they saw you come running, with the siren or a gun),
  --    round (1 the first), before ("fair" or "hurt": they know you), out (the knife is out)
  function N.chance(kind, word, o)
    local c = N.BASE[kind][word]
    if o.gun then c = c + GUN[kind] elseif o.stun then c = c + (kind == "knife" and 15 or kind == "afraid" and -10 or 5) end
    if o.mate then c = c + (kind == "afraid" and -5 or 15) end
    if (o.far or 3) > 9 then c = c - 15 elseif (o.far or 3) < 1.6 and (kind == "knife" or kind == "shoots" or kind == "afraid") then c = c - 15 end
    if o.rough then c = c - 15 end
    if word == "calm" then c = c + 12 * ((o.round or 1) - 1) end
    if o.before == "fair" then c = c + 20 elseif o.before == "hurt" then c = c - 20 end
    if o.out then c = c - 10 end
    return math.max(5, math.min(95, c))
  end
  -- What comes of it: "up", "again", "run", "draw" (the knife) or "shoot". dice: 1 to 100
  function N.next(kind, word, o, dice)
    if dice <= N.chance(kind, word, o) then return "up" end
    local e = ELSE[kind][word]
    if kind == "knife" and o.out then e = word == "calm" and "again" or "stab" end
    if e == "again" and (o.round or 1) >= 3 then return N.SOFT[kind] and "up" or kind == "shoots" and "shoot" or "run" end
    return e
  end
  N.SIGNS = {
    gives = {"Their shoulders drop when they see you.", "They have stopped, as if they had waited for somebody to come."},
    afraid = {"Their hands shake, and they take a step back.", "They look at your belt, not at you, and breathe fast."},
    drunk = {"They sway a little and smell of beer.", "They need a moment to find your face."},
    hides = {"They turn their face away and look at something that is not there.", "They answer quietly and keep to the wall."},
    runs = {"They look past you, for a way out.", "Their weight is on the front foot."},
    knife = {"One hand stays in the pocket.", "They stand side on, and one hand is out of sight."},
    shoots = {"One hand stays in the pocket.", "They stand side on, and one hand is out of sight."},      -- as with the knife: that is the point
  }
  N.AGAIN = {
    gives = {"Is that about me? I... yes. Give me a second."}, afraid = {"Please do not shout. I do not know what I should do.", "Don't come closer. Please."},
    drunk = {"You are not my mother.", "Say that once more. Slowly."}, hides = {"You want somebody else. I was only going home."},
    runs = {"I have to go."}, knife = {"Leave me alone, and nothing happens."}, shoots = {"Walk away. I mean it."},
  }
  function N.some(list) return list[math.random(#list)] end
  return N
end
