-- Bounty: lose the police and get paid, $250 for each star of the chase (its highest level). Nothing when you die or
-- get arrested, and a chase has to last 20 seconds. Built-in mod of VINCO (MIT), off until you switch it on in
-- MODS > Built-in. Rules from Kerosene's "Bounties" example (github.com/ACDevkit/Kerosene, MIT).
-- The money goes into your wallet through the game's own pay-in (the save keeps it; the wallet holds up to $20,000).

local PER_STAR = 250
local peak, since, lost = 0, 0, false
local total = vh.store.get("total", 0)

local function n(name, ...) return vh.native(name, ...) end

local function pay(stars)
  local amount = PER_STAR * stars
  local ok, why = vh.cash_add(amount)
  if ok then
    total = total + amount
    vh.store.set("total", total)
    vh.notify("Bounty: $" .. amount .. " for losing the police (" .. stars .. " star" .. (stars > 1 and "s" or "") .. ")")
  else
    vh.notify("Bounty: not paid - " .. why)
  end
end

vh.on("wanted_changed", function(_, v)
  if v.level > 0 then
    if peak == 0 then since, lost = vh.ticks(), false end
    peak = math.max(peak, v.level)
    local me = n("PLAYER::PLAYER_PED_ID")
    if me and n("PLAYER::IS_PLAYER_BEING_ARRESTED", me, true) then lost = true end
    return
  end
  local stars = peak
  peak = 0
  if stars == 0 or lost or vh.ticks() - since < 20000 then return end
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me or n("ENTITY::IS_ENTITY_DEAD", me) or n("PLAYER::IS_PLAYER_BEING_ARRESTED", me, true) then return end
  pay(stars)
end)
vh.on("player_died", function() lost = true end)

local page = vh.page("Bounty")
page:info("Lose the police: $" .. PER_STAR .. " for each star of the chase. Nothing after dying or an arrest.")
page:action("Show what I have earned", function() vh.notify("Bounty: $" .. total .. " earned so far") end)
page:info("Untested in game: tell us what works.")
