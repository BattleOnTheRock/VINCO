-- The doctor's questions: how it happened, whether you were out for a moment, and whether you drank. The same file lies in Hospital and in
-- Injuries (tests/stage_copies_test.py).
--   local doctor = load(vh.read_file("doctor.lua"), "=doctor")()(vh)
--   doctor.ask{name, ped, kind, on_say, on_done}   on_done(r) once, also when you walk away or close it: r = {how, faint, drink, wrong, lied, clear}
--   doctor.close()                                 the question goes, nobody hears of it
-- kind: what the wound says ("shot", "stab", "blow", "fall", "sprain", "crash", "graze"), or nil when nobody knows.
-- clear: every question got a true answer. wrong: the wound says something else. lied: you drank and said no. What follows from it is for the
-- one who asks; nobody calls the police.
return function(vh)
  local D = {}
  local FITS = {shot = {shot = true}, stab = {fight = true}, blow = {fight = true, car = true, fall = true}, fall = {fall = true}, sprain = {fall = true}, crash = {car = true}, graze = {shot = true, fight = true}}
  local WORD = {shot = "a shot", fight = "a brawl", car = "a car crash", fall = "a fall"}
  local SOBER = 1800000                          -- ms: a drink counts for half an hour of play, six hours of the game
  local drankAt, open, turn = nil, nil, 0
  vh.on("fed", function(_, v) if type(v) == "table" and (tonumber(v.alcohol) or 0) > 0 then drankAt = vh.ticks() end end)
  function D.drank() return drankAt ~= nil and vh.ticks() - drankAt < SOBER end
  function D.word(how) return WORD[how] end
  function D.close()
    turn = turn + 1
    if open then vh.note_close(open) open = nil end
  end
  function D.ask(o)
    D.close()
    local mine, r, asked = turn, {}, 0
    local function over()
      if mine ~= turn then return end
      turn = turn + 1
      r.asked = asked
      r.clear = asked == 3 and r.how ~= nil and not r.wrong and not r.lied
      o.on_done(r)
    end
    local function question(text, options, fn)
      if mine ~= turn then return end
      open = vh.talk{name = o.name, ped = o.ped, text = text, options = options, seconds = 45, level = 4, on_answer = function(id)
        if mine ~= turn then return end
        open = nil
        if not id then return over() end
        asked = asked + 1
        fn(id)
      end}
      if not open then over() end                -- something else is on the screen: no questions then
    end
    local function next(fn) vh.after(250, fn) end
    local function third(before)
      question(before .. "Did you drink anything today? I ask because of the painkillers.", {{id = "yes", text = "I did."}, {id = "no", text = "Not a drop."}}, function(id)
        r.drink = id == "yes"
        r.lied = id == "no" and D.drank()
        over()
      end)
    end
    local function second(before)
      question(before .. "Were you out for a moment? Do you feel sick?", {{id = "yes", text = "For a moment, yes."}, {id = "no", text = "No, I remember everything."}}, function(id)
        r.faint = id == "yes"
        next(function() third(r.faint and "Then I would like to keep an eye on you. " or "Good. ") end)
      end)
    end
    question("Tell me how it happened. It stays in this room.", {{id = "fight", text = "A fight."}, {id = "car", text = "A car crash."}, {id = "fall", text = "I fell."}, {id = "shot", text = "Somebody shot at me."}, {id = "none", text = "I would rather not say."}}, function(id)
      if id ~= "none" then
        r.how = id
        r.wrong = o.kind ~= nil and FITS[o.kind] ~= nil and not FITS[o.kind][id] or nil
      end
      next(function() second(id == "none" and "As you like. " or r.wrong and "That does not look like " .. WORD[id] .. " to me. " or "I see. ") end)
    end)
  end
  return D
end
