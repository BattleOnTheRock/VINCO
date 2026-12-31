-- A conversation in panels: a question, an answer, another question. The steps are a table, so that a new one is a new line.
-- Example of VINCO (PolyForm Noncommercial 1.0.0).
local PRICE <const> = 20
local page = vh.page("A conversation")
local talking = false

local STEPS = {
  start = {text = "You look like somebody who is looking for something.", options = {
    {id = "what", text = "What do you know?", to = "offer"},
    {id = "no", text = "Leave me alone", to = "bye"}}},
  offer = {text = "The best view of the city. For a small fee I tell you where.", options = {
    {id = "pay", text = "Tell me", right = "$" .. PRICE, to = "tip", pay = PRICE},
    {id = "no", text = "I know it already", to = "bye"}}},
  tip = {text = "Any roof with a sign on it, half an hour before the sun goes down. You will see.", options = {{id = "thanks", text = "Thanks"}}},
  poor = {text = "Come back when you have the money.", options = {{id = "ok", text = "All right"}}},
  bye = {text = "Your loss."},                                 -- without options: read, and it is over
}

local step
local function choose(ped, option)
  local to = option.to
  if option.pay and not (vh.allowed("cash") and vh.cash_take(option.pay)) then to = "poor" end   -- refused, or no money: the story goes on
  if to then step(ped, to) else talking = false end
end
function step(ped, name)
  local s, options = STEPS[name], nil
  if s.options then
    options = {}
    for i, o in ipairs(s.options) do options[i] = {id = o.id, text = o.text, right = o.right} end
  end
  local id = vh.talk{ped = ped, name = "Somebody", text = s.text, options = options, seconds = 60,
    on_answer = function(answer)                               -- nil: walked away, too late, a scene began. Never a yes
      for _, o in ipairs(s.options or {}) do if o.id == answer then return choose(ped, o) end end
      talking = false
    end}
  if not id then talking = false end                           -- no panel can come now, and on_answer is never called
end

page:action("Talk to somebody near you", function()
  if talking then return vh.notify("One conversation at a time") end
  if vh.mission() then return vh.notify("Not during a mission") end
  for _, ped in ipairs(vh.nearby_people(8, 5)) do
    if not vh.story_person(ped) then                           -- people of the story are left alone
      if vh.allowed("natives") then vh.native("TASK::TASK_TURN_PED_TO_FACE_ENTITY", ped, vh.native("PLAYER::PLAYER_PED_ID"), 2000, 0.0, 0.0, 0.0) end
      talking = true
      return step(ped, "start")
    end
  end
  vh.notify("Nobody stands near you")
end)
page:status("Now", function() return talking and "somebody talks to you" or "nobody" end)
