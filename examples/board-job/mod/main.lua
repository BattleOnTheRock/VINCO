-- A job that other mods can offer: it stands on the job board of Better Life, in the planner and in the news, and works without them.
-- Example of VINCO (PolyForm Noncommercial 1.0.0).
local ID <const>, JOB <const>, PAY <const>, MINUTES <const> = "board-job", "parcel", 180, 5
local page = vh.page("Parcel errand")
local run                                                      -- {goal, mark, from} while you are on the way

local function here() return vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true) end
local function why()                                           -- why it cannot be taken now, or nil
  if run then return "You are on it already" end
  if vh.mission() then return "Not during a mission" end
  if not vh.allowed("look") then return "The mod may not see where you are" end
end

local function over(good, stars)
  local minutes = (vh.ticks() - run.from) / 60000
  vh.marker_remove(run.mark)
  vh.task_line(JOB)
  run = nil
  local paid = good and vh.allowed("cash") and vh.cash_add(PAY)
  vh.note{kind = good and "receipt" or "info", title = "Parcel errand", text = good and (paid and "Delivered" or "Delivered, without pay") or "Not delivered", amount = paid and "$" .. PAY or nil}
  vh.emit("job_over", {from = ID, id = JOB, title = "Parcel errand", pay = paid and PAY or 0, good = good, stars = stars, minutes = minutes})
end

local function take()
  local no = why()
  if no then return vh.notify(no) end
  local at, angle = here(), math.random() * 2 * math.pi
  local goal = vh.road_near({x = at.x + math.cos(angle) * 700, y = at.y + math.sin(angle) * 700, z = at.z})
  if not goal then return vh.notify("There is no road to deliver to near here") end
  run = {goal = goal, mark = vh.marker_add(goal, "objective"), from = vh.ticks()}
end

vh.every(500, function()                                       -- twice a second is enough, and keeps the line at the top alive
  if not run then return end
  local at, left = here(), MINUTES * 60 - (vh.ticks() - run.from) // 1000
  local far = math.sqrt((at.x - run.goal.x) ^ 2 + (at.y - run.goal.y) ^ 2)
  if far < 15 then return over(true, left > 120 and 5 or left > 30 and 4 or 3) end
  if left <= 0 then return over(false, 0) end
  local away = vh.units() == "metric" and string.format("%.1f km", far / 1000) or string.format("%.1f mi", far / 1609.34)
  vh.task_line(JOB, {left = "Deliver the parcel", mid = string.format("%d:%02d", left // 60, left % 60), right = away, warn = left < 30})
end)

-- The board asks what there is, everybody answers. And it tells everybody what the player took, so look whether it is yours.
vh.on("job_ask", function()
  local no = why()
  vh.emit("job_offer", {from = ID, id = JOB, title = "Parcel errand", pay = PAY, minutes = MINUTES, ok = no == nil, why = no})
end)
vh.on("job_take", function(_, v)
  if type(v) == "table" and v.from == ID and v.id == JOB then take() end
end)
vh.on("player_died", function() if run then over(false, 0) end end)
vh.on_stop(function() if run then vh.marker_remove(run.mark) end end)

page:action("Take the errand", take)
page:help("It also stands on the job board of Better Life, when its part Work is on.")
page:action("Give it up", function() if run then over(false, 0) end end)
page:status("Now", function() return run and "on the way" or "free" end)
