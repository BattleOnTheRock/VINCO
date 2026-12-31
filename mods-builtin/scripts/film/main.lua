-- Film: camera rides for clips. Set points, look at the ride, record it, with the displays or without. The recording itself is done by the
-- player's own program. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), own work, off until it is switched on in MODS > Library.
--   edit.lua   setting, showing and taking          shots.lua   ready shots          share.lua   a ride as a few lines of text
-- The menu moves the camera (vh.play_camera), not this mod: a mod misses pictures. Nothing of this was seen in the game yet.
local function part(name) return load(vh.read_file(name .. ".lua"), "=film-" .. name)() end
local C = {LIMIT = {points = 20, reach = 150, rides = 30, slow = 0.25}, BARS = {[2] = 1.85, [3] = 2.39}, SHOWS = {[2] = "displays", [3] = "all"}}
local share, shots = part("share")(C.LIMIT), part("shots")()
local page = vh.page("Film")
local rides = {}                                  -- {name, text}, kept as text and read as strictly as a file
for _, r in ipairs(type(vh.store.get("cfg.rides", nil)) == "table" and vh.store.get("cfg.rides") or {}) do
  if type(r) == "string" and #rides < C.LIMIT.rides then local ride = share.read(r) if ride then rides[#rides + 1] = {name = ride.name, text = r} end end
end
local now = {}                                    -- the points of the ride you work on
local waits, E, build                             -- waits: it begins when the menu is closed
local takes = 0
function C.tell(text) C.told = vh.ticks() vh.notify(text) end      -- when it spoke last: no word of it belongs into a take
local function say(text) C.tell("Film: " .. vh.translate(text)) end
local function save() local list = {} for i, r in ipairs(rides) do list[i] = r.text end vh.store.set("cfg.rides", list) end
local cfg = vh.settings{title = "Film: settings",
  {label = "The ride"},
  {id = "soft", label = "Gentle start and end", default = true, help = "The game itself moves the camera, except in slow motion or held by hand. Off with two points it goes in one go: the smoothest ride."},
  {id = "even", label = "One speed all the way", default = false, help = "The times of the points then only say how long the whole ride takes. A circle switches it on."},
  {id = "hand", label = "Held by hand", min = 0, max = 100, step = 5, default = 0, unit = "%", help = "0 is a tripod. The camera sways a little, each take the same way."},
  {id = "bars", label = "Black bars", options = {{1, "Off"}, {2, "1.85 : 1"}, {3, "2.39 : 1"}}, default = 1, help = "Whether your recording program films them is not known yet. Try it first."},
  {label = "The take"},
  {id = "shows", label = "What the film shows", options = {{1, "Nothing but the picture"}, {2, "The displays of the mods"}, {3, "Everything"}}, default = 1,
    help = "Displays: widgets, arrows and bars stay, notes and the game's own display are away. Everything: notes, questions, guides and your phone too. Points, countdown and keys of Film are never in it."},
  {id = "count", label = "Countdown", min = 0, max = 10, step = 1, default = 3, unit = "s"},
  {id = "still", label = "Clock and weather stand still", default = true, help = "Only while a take runs. Afterwards both go on."},
  {id = "signal", label = "Tell a recorder", default = false, help = "Writes take.txt into the folder of this mod: ready, on when the take begins, off when it ends. For a recording program that can wait for a file."},
  {label = "Setting points"},
  {id = "speed", label = "Speed of the camera", min = 1, max = 10, step = 1, default = 4, unit = "m/s", help = "Shift is four times as fast, Alt a quarter."},
  {id = "help", label = "Show the keys", default = true},
}
C.cfg = cfg
function C.keep(points) now = points if build then vh.after(0, build) end end
function C.took() takes = takes + 1 end
local function signal(state, whole)              -- take.txt: what a recorder outside goes by. whole: the take came to its end
  pcall(vh.write_file, "take.txt", string.format("VINCO take 1\nstate %s\nnumber %d\nwhole %d\n", state, takes + (whole and 0 or 1), whole and 1 or 0))
end
function C.signal(state, whole)
  if state == "off" and not C.open or state ~= "off" and not cfg.signal then return end
  C.open = state ~= "off"
  signal(state, whole)
end
E = part("edit")(vh, C)

local function begin(points)                      -- from the page: when the menu is closed. From the key: at once
  waits = nil
  local why = E.begin(points or now)
  if why then say(why) end
end
local menu = false
vh.on("menu_opened", function() menu = true end)
vh.on("menu_closed", function() menu = false if waits then local points = waits.points vh.after(300, function() begin(points) end) waits = nil end end)
vh.on("player_spawned", function() waits = nil E.release() end)
local function ask(points)
  local why = E.whyNot()
  if why then return say(why) end
  waits = {points = points}
  say("close the menu and it begins")
end
local function toggle()
  if E.session() then return E.stop() end
  if not menu then begin() end
end
local function circle(middle, far, high)
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  local turn = vh.native("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  local from = turn and turn.z + math.pi or shots.angle(middle, at)      -- it begins behind the game's own camera
  now = shots.circle(middle, far, high, 12000, from)
  cfg.even = true
  ask(now)
  build()
end
local function roundYou()
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  circle({x = at.x, y = at.y, z = at.z + 0.3}, 4.0, 0.7)
end
local function roundCar()
  for _, car in ipairs(vh.nearby_vehicles(25, 8)) do
    if (vh.native("ENTITY::GET_ENTITY_SPEED", car) or 9) < 0.5 then
      local at = vh.native("ENTITY::GET_ENTITY_COORDS", car, true)
      return circle({x = at.x, y = at.y, z = at.z + 0.2}, 6.5, 1.3)
    end
  end
  say("no standing vehicle within 25 m")
end
local function keep(name)
  name = share.name(name)
  if name == "" then return say("it needs a name") end
  local ride = E.ride(now)
  ride.name = name
  local text = share.write(ride)
  if not share.read(text) then return say("this ride does not work") end
  local at
  for i, r in ipairs(rides) do if r.name == name then at = i end end
  if not at and #rides >= C.LIMIT.rides then return say("30 rides are the most: delete one first") end
  rides[at or #rides + 1] = {name = name, text = text}
  save() build()
  say("kept")
end
local function use(r)
  local ride = share.read(r.text)
  if not ride then return say("this ride does not work") end
  now = ride.points
  cfg.soft, cfg.even, cfg.hand, cfg.bars = ride.soft, ride.even, math.floor(ride.hand * 20 + 0.5) * 5, 1
  for i, wide in pairs(C.BARS) do if math.abs(wide - ride.bars) < 0.01 then cfg.bars = i end end
  ask(now) build()
end
local function export(r)
  local file = share.fileName(r.name)
  if not file then return say("give it a name with letters or numbers") end
  if pcall(vh.write_file, file, r.text) then say(vh.translate("written into the folder of this mod") .. ": " .. file) else say("the file could not be written") end
end
local function import(word)
  local file = share.fileName((tostring(word):lower():gsub("%.txt$", ""):gsub("^ride%-", "")))
  local ride, why = share.read(file and vh.read_file(file) or nil)
  if not ride then return say(why) end
  if #rides >= C.LIMIT.rides then return say("30 rides are the most: delete one first") end
  rides[#rides + 1] = {name = ride.name, text = share.write(ride)}
  save() build()
  say(vh.translate("read") .. ": " .. ride.name)
end

local mine = vh.page("Film: your rides")
function build()
  mine:clear()
  mine:section("This ride")
  mine:status("Points", function() return tostring(#now) end)
  if #now >= 2 then mine:action("Keep it under a name", function() vh.ask_text("Name of the ride", "", keep) end) end
  mine:action("Read a file", function() vh.ask_text("Name of the file", "", import) end)
  mine:help("A file ride-NAME.txt that lies in the folder of this mod: write NAME.")
  for i, r in ipairs(rides) do
    mine:section(r.name)
    mine:action("Use it", function() use(r) end)
    mine:help("You have to be within 150 m of the place where it was made.")
    mine:action("Write a file to pass on", function() export(r) end)
    mine:help("Only numbers and the name: nothing about you, but the place is in it.")
    mine:action("Delete it", function() for k, q in ipairs(rides) do if q == r then table.remove(rides, k) break end end save() build() end)
  end
end
page:section("Status")
page:status("Film", function() return E.session() and "on" or waits and "when the menu is closed" or "off" end)
page:status("Takes", function() return tostring(takes) end)
page:section("A ride")
page:action("Set the points", function() ask() end)
page:help("Fly the camera, press E for each point, P for a preview and R to record. Escape ends it.")
page:action("Begin a new one", function() now = {} build() ask() end)
page:action("Circle round you", roundYou)
page:action("Circle round the nearest vehicle", roundCar)
page:help("A standing one within 25 m.")
page:link("Your rides", mine)
page:section("Keys")
page:key("film", "Film on / off", nil, toggle)
page:info("Your recording program does the recording. Start it before you press R: the black moment is where your clip begins.")
page:info("Never in a mission. Being hurt or wanted ends it, and everything goes back as it was.")
build()
vh.after(0, E.release)
if cfg.signal and tostring(vh.read_file("take.txt") or ""):find("state on", 1, true) then signal("off") end      -- the game ended in the middle of a take
