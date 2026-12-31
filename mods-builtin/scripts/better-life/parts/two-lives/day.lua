-- Two lives, what the other one did while you were not looking: three lines.
--   D.lines{who, other, hours, hour, facts} -> {line 1, line 2, line 3}
--   facts: {storm, holiday, wanted, slept, worked, near, owes} what is known; everything may be missing
-- Nothing here claims money, a deed or a scene of the story: only small things nobody could contradict.
return function(vh)
  local D = {}
  local DID = {
    jason = {
      morning = {"Got up late, burnt the toast and ate it anyway", "Was at the water before the sun, and nobody was there", "Fixed the tap. It drips again"},
      day = {"Spent an hour under the bonnet and came out happier than the car", "Sat in the shade and watched boats go by", "Drove around with the windows down, no aim at all"},
      evening = {"Lost at pool against somebody half their age", "Cooked for two and ate both plates", "Listened to a neighbour for an hour. It was about fish"},
      night = {"Could not sleep and swept the floor at three", "Fell asleep in front of a film, again", "Stood outside for a while, listening to the insects"},
    },
    lucia = {
      morning = {"Trained before breakfast, then slept through the alarm for it", "Had coffee standing up, twice", "Wrote a list. Crossed out half of it"},
      day = {"Won an argument about a parking space", "Tried on six pairs of shoes and bought none", "Walked along the beach until the phone was empty"},
      evening = {"Danced in the kitchen. The neighbours clapped", "Called home and said that all is well", "Beat somebody at cards and gave the money back"},
      night = {"Sat on the roof and counted planes", "Slept like a stone", "Read half a book and knows how it ends"},
    },
  }
  D.did = DID
  function D.part(hour) return hour >= 5 and hour < 11 and "morning" or hour >= 11 and hour < 17 and "day" or hour >= 17 and hour < 23 and "evening" or "night" end
  local function pick(list, seed) return list[seed % #list + 1] end
  function D.lines(o)
    local f, seed = o.facts or {}, (o.day or 0) * 7 + (o.hour or 0)
    local mine = DID[o.who] or DID.jason
    local out = {pick(mine[D.part(o.hour)], seed)}
    if f.storm then out[2] = "Carried the chairs inside when the wind came up"
    elseif f.wanted then out[2] = "Kept away from the windows. You left some trouble behind"
    elseif f.holiday then out[2] = "Had a day off, like everybody else"
    elseif f.worked then out[2] = "Is still tired from the last job"
    elseif (o.hours or 0) >= 48 then out[2] = "Asked twice where you were"
    else out[2] = pick({"Took the rubbish out without being asked", "Forgot to answer two messages", "Talked to nobody before noon"}, seed + 1) end
    if (f.owes or 0) > 0 then out[3] = "Has not forgotten the money"
    elseif (f.near or 50) >= 75 then out[3] = "Is glad to have you back"
    elseif (f.near or 50) < 30 then out[3] = "Does not say much. There is something between you two"
    else out[3] = "Is ready to go" end
    return out
  end
  return D
end
