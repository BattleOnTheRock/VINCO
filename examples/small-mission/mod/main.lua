-- A small job as an example for missions of your own: somebody asks you for an errand, you go to a place in time, and it pays.
-- The talking is done by the part "Conversations" of Better Life, which has to be on; this mod only sends events.
-- Example of VINCO (PolyForm Noncommercial 1.0.0).
-- Copy the folder "mod" to mods\scripts\small-mission. Untested in the game.
local ID = "small-mission"
local job                                          -- {goal, mark, till} while you are on the way
local page = vh.page("Small mission")
local function n(name, ...) return vh.native(name, ...) end
local function here() return n("ENTITY::GET_ENTITY_COORDS", n("PLAYER::PLAYER_PED_ID"), true) end

local OFFER = {
  {say = "greet", text = "You! You have a car and nothing to do, am I right?"},
  {text = "Somebody waits for a word from me, a few streets away. Two minutes, no longer", choices = {
    {id = "yes", text = "I'll go", right = "$150", say = "agree", go = "yes"},
    {id = "no", text = "Find somebody else", go = "no"}}},
  {label = "yes", say = "thanks", text = "Good. Tell them: the boat leaves tonight", gesture = "leave", go = "end"},
  {label = "no", say = "bye", text = "Then forget you saw me", gesture = "leave", go = "end"},
}

local function stop(text)
  if not job then return end
  vh.marker_remove(job.mark)
  vh.task_line("job")
  job = nil
  if text then vh.notify(text) end
end
vh.on("dialogue_over", function(_, v)
  if type(v) ~= "table" or v.id ~= ID or v.how ~= "done" or v.choice ~= "yes" then return end     -- walking away is no yes
  local at, angle = here(), math.random() * 2 * math.pi
  local goal = vh.road_near({x = at.x + math.cos(angle) * 400, y = at.y + math.sin(angle) * 400, z = at.z})
  if not goal then return vh.notify("Nobody waits anywhere near") end
  stop()
  job = {goal = goal, mark = vh.marker_add(goal, "objective"), till = vh.ticks() + 120000}
end)
vh.on("dialogue_refused", function(_, v)
  if type(v) == "table" and v.id == ID then vh.notify("Small mission: " .. tostring(v.why)) end
end)
vh.every(250, function()
  if not job then return end
  local left, at = job.till - vh.ticks(), here()
  if left <= 0 then return stop("Too late. The boat is gone") end
  vh.task_line("job", {left = "Pass on the word", mid = string.format("%d s", left // 1000), right = "$150", warn = left < 20000})
  if math.sqrt((at.x - job.goal.x) ^ 2 + (at.y - job.goal.y) ^ 2) < 12 then
    stop()
    local ok, why = vh.cash_add(150)
    vh.notify(ok and "Word passed on: $150" or "Not paid: " .. tostring(why))
  end
end)
vh.on_stop(function() stop() end)

page:info("Needs Better Life with its part Conversations on.")
page:action("Ask the nearest person for work", function() if not job then vh.emit("dialogue", {id = ID, name = "Somebody in a hurry", steps = OFFER}) end end)
page:action("Give the job up", function() stop("You let it be") end)
page:status("Now", function() return job and "on the way" or "no job" end)
