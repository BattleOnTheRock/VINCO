-- Outbreak: the undead in the city you know. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing: nothing of it has been seen in the game yet.
-- Off until you switch it on, and even then nothing begins before you press Start and say yes. While it runs it is a guest: borrowed.lua writes down
-- everything it changes, and every way out (Stop, overwhelmed, death, a load, a mission, an error, the mod switched off) goes through one place,
-- P.over in night.lua, and gives it back. Nobody of the story is touched, nothing is paid, nothing is put into your bag.
--   choices.lua   everything only the game can answer, in one place      borrowed.lua  what is taken and how it goes back
--   herd.lua      who of them there is, how many, how they go            senses.lua    noise and sight
--   dead.lua      what one of them does                                  night.lua     the engine, the short night, the end
--   sick.lua      your own infection                                     bag.lua       the mode's own bag
--   loot.lua      searching rooms and cars, loot.txt says what lies there
--   campaign.lua  the days, the morning, what losing costs               keep.lua      its three places on the disk
--   cast.lua      people of ours who are no undead                       people.lua    survivors, in the shelter and at your side
--   radio.lua, events.lua, rivals.lua   who calls, what falls from the sky, and who else wants it
--   warner.lua    your dog hears them before you do
--   shelter.lua   doors, windows, light and the store                    body.lua, fuel.lua   hunger, thirst, sleep; the tank
local ID = "outbreak"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
-- closing: called when it ends, whatever ended it, and must not wait; leaving: before that, behind the dark picture, may wait; ticking: ten times a second
local H = {S = S, closing = {}, leaving = {}, ticking = {}, rooms = {}}      -- rooms: called with a room you have just come into, still in the dark
function H.n(name, ...) return vh.native(name, ...) end
function H.log(...) vh.log("outbreak: " .. string.format(...)) end
local n = H.n
function H.now() return H.run and H.run.ms or 0 end      -- the time that was played, in ms: a pause does not count
function H.count(what)
  local r = H.run
  if not r then return end
  r.stats[what] = (r.stats[what] or 0) + 1
  if r.camp and r.camp.stats[what] then r.camp.stats[what] = r.camp.stats[what] + 1 end
end
function H.hard() local c = H.run and H.run.camp return c and c.hard or H.cfg.hard end      -- a campaign keeps the difficulty it was begun with
function H.onHit(m) H.sick.hit(m) end
function H.sound(kind, at, turn) if H.C.sounds then vh.emit("outbreak_sound", {kind = kind, x = at and at.x, y = at and at.y, z = at and at.z, turn = turn}) end end
function H.lying() local c = 0 for _, m in ipairs(H.herd.list) do if m.state == "down" then c = c + 1 end end return c end
function H.hidden(m) return H.run ~= nil and (H.run.inside ~= nil) ~= (m ~= nil and m.inside == true) end      -- in a room nobody of the street can follow you
local PEDALS = {bmx = true, cruiser = true, scorcher = true, tribike = true, tribike2 = true, tribike3 = true}
function H.pedals(car) return PEDALS[(vh.model_name(vh.model_key(car) or 0) or ""):match("%(([%w_]+)%)$") or ""] == true end
local function part(file) return load(vh.read_file(file .. ".lua"), "=" .. file)()(vh, H) end
H.C = load(vh.read_file("choices.lua"), "=choices")()
H.B = part("borrowed")
H.senses = part("senses")
H.herd = part("herd")
H.dead = part("dead")
H.cast = part("cast")
H.sick = part("sick")
H.bag = part("bag")
H.loot = part("loot")
local P = part("night")
H.play = P
H.keep = part("keep")
H.body = part("body")
H.fuel = part("fuel")
H.shelter = part("shelter")
H.people = part("people")
local M = part("campaign")
H.radio = part("radio")
H.rivals = part("rivals")
H.events = part("events")
part("warner")
local cfg

-- ---------------------------------------------------------------- where they are: small darts at the edge of the middle, for whoever sees you
vh.on_frame(function()
  local r = H.run
  if not r or r.ending or not cfg.hints or vh.paused() then return end
  local me = S.me()
  local cam = me and n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  if not cam then return end
  local here, drawn = S.pos(me), 0
  vh.draw_as("threat")
  local function dart(turn, size, colour)           -- turn: radians, 0 north
    local a = cam.z - turn                          -- clockwise from straight ahead
    vh.draw_mark(0.5 + math.sin(a) * 0.13, 0.5 - math.cos(a) * 0.23, size, math.deg(a), colour)
  end
  local function turnTo(p) return math.atan(here.x - p.x, p.y - here.y) end
  if r.horde then dart(r.horde.turn, 0.035, 0xFFB03CE0) end
  for _, m in ipairs(H.herd.list) do
    if drawn >= 5 then break end
    if m.up and m.sees and m.at and S.far(m.at, here) < 35 and not vh.world_to_screen(m.at.x, m.at.y, m.at.z) then
      drawn = drawn + 1
      dart(turnTo(m.at), 0.022, 0xFF5A46C8)
    end
  end
end)

-- ---------------------------------------------------------------- what the game says
vh.on("player_spawned", function(_, v)
  if type(v) == "table" and v.why == "death" then return P.over("dead", "You died. The mode is over, your ammunition comes back in a moment.") end
  if type(v) == "table" and v.why == "switch" then return P.over("switch") end      -- the same world, only the other one of the two
  if H.run then P.over("loaded") end
  H.B.loading(type(v) == "table" and v.why == "load")
  H.B.lookAgain()
end)
vh.on("save_loaded", function(_, v)
  if H.run then P.over("loaded") end
  H.B.settled(v)
  H.B.lookAgain()
end)
vh.on_stop(function(why)
  local loaded = why == "load" or why == "undo" or why == "fresh"
  if H.run then P.over(loaded and "loaded" or why == "error" and "error" or "off") end
  if loaded then H.B.gone() end                     -- the store that comes now is another one: only the menu can say that a mark in it counts
end)
local wrongAt, told, round = nil, false, 0
vh.every(1000, function()                            -- a night that was broken off: put right what it still owes
  if H.run or H.starting then wrongAt, told = nil, false return end
  local hour, minute = H.B.wrong()
  wrongAt = hour and (wrongAt or vh.ticks()) or nil
  if wrongAt and vh.ticks() - wrongAt < 60000 then  -- the clock is still that of the night: nobody may miss a hearing for it
    told = true
    vh.emit("mode_on", {from = "outbreak", on = true, hour = hour, minute = minute})
  elseif told then told = false vh.emit("mode_on", {from = "outbreak", on = false}) end
  round = round + 1
  if round % H.C.back ~= 0 then return end
  local what = H.B.recover()
  if what == "save" then vh.notify("Outbreak: a save from the middle of the mode. Time, weather, health and weapons are back")
  elseif what == "streets" then vh.notify("Outbreak: traffic and people are as before") end
end)

-- ---------------------------------------------------------------- the page
local function ask()                                -- nothing begins without a yes
  local why = P.whyNot()
  if why then return vh.notify("Outbreak: " .. why) end
  vh.decide{title = "Outbreak", text = "One night with the undead, here and now. Save by hand first: then nothing can be lost. The game may save by itself while it runs.",
    facts = {{"Length", ({"5 minutes", "10 minutes", "15 minutes"})[cfg.length]}, {"Difficulty", ({"Film", "Normal", "Hard"})[cfg.hard]}, {"At once", tostring(P.number())}},
    note = "Stop on this panel ends it at any time. Clock, weather, streets, police, health, weapons and ammunition come back. A vest that is shot to pieces does not, and what you pick up stays with you.", confirm = "Start tonight", cancel = "Not now", seconds = 40,
    on_answer = function(id) if id then P.begin(P.night) end end}
end
local page = vh.page("Outbreak")
page:section("Tonight")
page:status("Now", function() local r = H.run return not r and "not running" or r.camp and M.line(r).left .. ", " .. M.line(r).mid or P.phase(r.len and r.ms / r.len or 0).name end)
page:status("Undead near you", function() return H.run and tostring(H.herd.count()) or "none" end)
page:status("Last night", function()
  local l = H.last
  return not l and "none yet" or string.format("%s, beaten: %d, saved: %d", P.left(l.ms), l.beaten, l.saved)
end)
page:status("Your bag", H.bag.text)
page:status("Infection", function() return not H.run and "none" or H.sick.text(H.sick.level(), H.bag.count("medicine") > 0, H.bag.count("antidote") > 0) end)
page:action("Start tonight", ask)
page:help("Outside and on foot. You are asked once more. You bring your own weapons, and the ammunition you use comes back, also a weapon you throw away. One you pick up stays with you. A vest that is shot to pieces is gone.")
page:action("Stop", function() P.over("stopped", "The mode ends ...") end)
page:help("Ends it at once and puts everything back: clock, weather, streets, police, weapons, ammunition, health.")
page:section("The campaign")
for i = 1, 3 do page:status("Place " .. i, function() return M.text(i) end) end
page:action("Go on with the campaign", function() M.ask(false) end)
page:help("The place is chosen further down. Every day has a day, an evening and a night, and there is no last one.")
page:action("Begin a new campaign", function() M.ask(true) end)
page:status("Your body", H.body.text)
page:status("Fuel in this car", H.fuel.text)
page:status("Shelter", H.shelter.text)
page:status("In store", H.shelter.stored)
page:status("Your people", H.people.text)
page:action("Take somebody along", H.people.pick)
page:help("At the front of your shelter. Two at most. Whoever dies outside is dead for good.")
page:action("Send them back to the shelter", H.people.home)
page:action("Make this my shelter", H.shelter.take)
page:help("At one of your homes, in a room you have entered, at your camper, or a camp in the open, which holds the least.")
page:action("Sleep until the morning", M.sleep)
page:help("From 19:00 on, at your shelter. What you were heard doing by day decides how many come.")
page:action("Repair doors or windows", H.shelter.repair)
page:help("Takes one material.")
page:action("Light on or off", H.shelter.light)
page:help("With light you sleep better, and they see it.")
page:action("Put everything into the store", H.shelter.put)
page:action("Pack for the day", H.shelter.fetch)
page:section("Use something out of the bag")
page:action("Take medicine", function() H.bag.use("medicine") end)
page:help("Lowers the infection by 25, stops it for two minutes, and gives some health.")
page:action("Take the antidote", function() H.bag.use("antidote") end)
page:help("Heals the infection completely. Rare: pharmacies, practices, supply drops.")
page:action("Load ammunition", function() H.bag.use("ammo") end)
page:help("24 rounds for the weapon in your hand. After the mode you have what you had before.")
page:action("Eat something", function() H.bag.use("food") end)
page:action("Drink something", function() H.bag.use("water") end)
page:action("Fill up a car", function() H.bag.use("fuel") end)
local list = {
  {id = "hard", label = "Difficulty", section = "The undead", options = {"Film", "Normal", "Hard"}, default = 2,
   help = "Film: they take little. Normal: the head counts twice. Hard: only the head stops them, and there are more."},
  {id = "number", label = "How many at once", options = {"by difficulty", "10", "16", "20", "24", "30"}, default = 1, help = "Fewer come by themselves when the picture gets slower than it was before the start."},
  {id = "runners", label = "Runners", default = true, help = "A few run as long as they see you. Off: all of them are slow."},
  {id = "special", label = "Special kinds", default = true, help = "Callers bring the others, tanks wear a helmet and vest, and some lie there like dead until you are close."},
  {id = "beasts", label = "Infected animals", default = false, help = "Coyotes, boars, raccoons and alligators that have caught it. They are fast and fall easily. Not seen in the game yet."},
  {id = "infect", label = "You can be infected", default = true, help = "A hit starts it, medicine lowers it, the antidote heals it. Never on Film."},
  {id = "spread", label = "They infect passers-by", default = true, help = "Whoever they catch goes down and gets up as one of them, unless you help in time. Everybody is given back at the end."},
  {id = "hordes", label = "Hordes", default = true},
  {id = "length", label = "Length of the night", options = {"5 minutes", "10 minutes", "15 minutes"}, default = 3},
  {id = "dog", label = "Your dog warns you", default = true, help = "With the mod Pet dog: it turns to those you cannot see and growls. The undead leave it alone."},
  {id = "place", label = "Place of the campaign", section = "Campaign", options = {"1", "2", "3"}, default = 1},
  {id = "day", label = "A day lasts", options = {"40 minutes", "an hour", "an hour and a half"}, default = 1},
  {id = "hunger", label = "Hunger, thirst and sleep", default = true},
  {id = "fuel", label = "Cars need fuel", default = true},
  {id = "events", label = "Radio calls and events", default = true, help = "Survivors who call for help, supply drops, a bell that draws them all, the last patrol, other groups."},
  {id = "sky", label = "Fog", section = "Picture", default = true},
  {id = "blood", label = "Blood on them", options = {"none", "some", "much"}, default = 2},
  {id = "look", label = "Sick colours", options = {"none", "a little", "strong"}, default = 2, help = "The picture's one place for such looks. While Body feedback uses it, it is left alone."},
  {id = "hints", label = "Show who hunts you", default = true, help = "Small darts round the middle for those who see you and are not in the picture, and for a horde."},
  {id = "still", label = "They stand while you take pictures", section = "Photos and films", default = true, help = "In the free camera (also that of Photo mode) everybody stands still, the time of the mode too, and nobody touches you."},
  {id = "tame", label = "They do not see you", default = false, help = "For filming: they walk about and follow noises, and do nothing to you. Such a night sets no best mark."},
  {id = "after", label = "When it is over", options = {"I stay where I am", "back to where I started"}, default = 2, help = "Overwhelmed, you always wake up where you started."},
}
cfg = page:settings(list)
H.cfg = cfg
H.page = page
