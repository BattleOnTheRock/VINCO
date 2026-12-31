-- A prompt in the world: one key beside a person, only while you stand near them. No page has to be open for it.
-- Example of VINCO (PolyForm Noncommercial 1.0.0).
local cfg = vh.settings{title = "Give something",
  {id = "on", label = "Offer it near people", default = true},
  {id = "amount", label = "How much", min = 5, max = 50, step = 5, default = 10, unit = "$", when = "on"},
}
local near                                                     -- {ped, key, id}: the person the prompt stands at
local given = {}                                               -- tostring(ped) -> true: once each

local function away()
  if near then vh.note_close(near.id) end
  near = nil
end
local function give()
  local ped, key = near.ped, near.key
  away()
  if not vh.allowed("cash") then return vh.notify("The mod may not touch your money") end
  local ok, why = vh.cash_take(cfg.amount)
  if not ok then return vh.notify("Nothing given: " .. why) end
  given[key] = true
  vh.note{kind = "receipt", title = "On the street", text = "You gave something away", amount = "$" .. cfg.amount}
  if vh.allowed("natives") then vh.say(ped, "thanks") end      -- a voice without this line stays silent
  vh.emit("deed", {what = "gave money away", points = 1, seen = "witness", who = key, from = "street-prompt"})
end

-- Twice a second: is the person still the right one, or is there another? What costs time stands here, not in vh.on_frame.
vh.every(500, function()
  if not cfg.on or vh.mission() ~= false then return away() end
  local best
  for _, ped in ipairs(vh.nearby_people(3, 6)) do
    if not best and not given[tostring(ped)] and not vh.story_person(ped) and vh.weapon(ped) == vh.joaat("weapon_unarmed") then best = ped end
  end
  if near and best and tostring(best) == near.key then return end          -- it stands there already
  away()
  if not best then return end
  local id = vh.prompt{text = "Give something", price = "$" .. cfg.amount, entity = best, radius = 2.5, on_use = give}
  if id then near = {ped = best, key = tostring(best), id = id} end
end)
