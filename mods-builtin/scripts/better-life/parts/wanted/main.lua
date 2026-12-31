-- Wanted display. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0); it also runs as a mod of its own.
-- With VINCO's menu it shows the menu's Wanted widget (stars, the way to the next star, whether the police are after
-- you) and puts that choice back as it was when it goes off. Without the menu it writes the stars as plain text.
-- On its page also what is on file about you: an arrest warrant and probation ("record", from Police Supremacy or Court), and whether the
-- description still fits: what you wore and drove when the last star came, or what stands on the poster of the mod Bounty ("description").

local page = vh.page("Wanted display")
local function n(name, ...) return vh.native(name, ...) end
local hosted = vh.has("row") and vh.has("row_state")
local canDraw = vh.has("draw_text")
local function write(text, x, y, size, colour, align)      -- with a dark edge: over bright things the bare letters were hard to read (2026-12-27)
  for _, d in ipairs({-1, 1}) do vh.draw_text(text, x + d * 0.0005, y + 0.0008, size, 0x000000D0, align) end
  vh.draw_text(text, x, y, size, colour, align)
end
local SHOW = {"While wanted", "Always"}
-- What you chose and how the menu's row stood are settings: kept as "cfg.show", "cfg.file" and "cfg.before", which a loaded save leaves
-- alone ("show", "file" and "before" until 2026-12-26, which went back to what they were in that save).
local show = vh.store.get("cfg.show", nil) or vh.store.get("show", 1)

local before, widget = vh.store.get("cfg.before", nil), false  -- how the row stood; kept, for when the game ends without a goodbye
if vh.store.get("before", nil) ~= nil then
  if before == nil then before = vh.store.get("before", nil); vh.store.set("cfg.before", before) end
  vh.store.delete("before")
end
local function apply()
  if not hosted then return end
  local ok, was = vh.row_state("View", "Wanted widget")
  if not ok then vh.log("wanted: " .. tostring(was)); widget = false; return end
  if before == nil then before = was; vh.store.set("cfg.before", was) end
  if was ~= show + 1 then vh.row("View", "Wanted widget", show + 1) end
  widget = true
end

local stars = 0
vh.every(500, function()
  if widget then return end
  local me = n("PLAYER::PLAYER_PED_ID")
  local s = me and me ~= 0 and n("PLAYER::GET_PLAYER_WANTED_LEVEL", me)
  stars = type(s) == "number" and s or 0
end)
if canDraw then
  vh.on_frame(function()
    if widget or (stars == 0 and show == 1) or vh.has("shown") and vh.shown("stars") then return end
    write(stars > 0 and ("Wanted  " .. stars) or "Not wanted", 0.985, 0.16, 0.018, stars > 0 and 0xFF6B6BFF or 0xB8BEC9FF, 2)
  end)
end

-- ---------------------------------------------------------------- what is on file, and the description
local files, poster, seen = {}, nil, nil           -- from -> {warrant, probation, at}; the poster of Bounty; what was seen: {items = {}, car = name}
local FRESH = 20000                                -- both are told every five seconds
vh.on("record", function(_, v)
  if type(v) == "table" then files[tostring(v.from)] = {warrant = v.warrant == true, probation = tonumber(v.probation) or 0, at = vh.ticks()} end
end)
vh.on("description", function(_, v) if type(v) == "table" then poster = {clothes = v.clothes == true, car = v.car == true, at = vh.ticks()} end end)
local knows                                        -- what Police Supremacy says they know, also without a star; it is better than what is reckoned here
vh.on("police_knows", function(_, v) if type(v) == "table" and type(v.fits) == "table" then knows = v; knows.at = vh.ticks() end end)
local function paper()                             -- warrant, days of probation
  local warrant, days = false, 0
  for _, f in pairs(files) do if vh.ticks() - f.at < FRESH then warrant, days = warrant or f.warrant, math.max(days, f.probation) end end
  return warrant, days
end
local function me() local p = n("PLAYER::PLAYER_PED_ID") return p and p ~= 0 and p or nil end
local function carName()
  local p = me()
  local car = p and n("PED::GET_VEHICLE_PED_IS_USING", p, false)
  return car and car ~= 0 and vh.model_name(vh.model_key(car) or 0) or nil
end
vh.on("wanted_changed", function(_, v)
  if type(v) ~= "table" then return end
  local level, was = tonumber(v.level) or 0, tonumber(v.was) or 0
  if level == 0 then seen = nil
  elseif level > was and me() then                 -- another star: they have just seen you
    seen = {items = {}, car = carName() or seen and seen.car}
    for _, id in ipairs(vh.wears(me()) or {}) do seen.items[tostring(id)] = true end
  end
end)
local fits, nextFit = nil, 0                       -- {clothes, car}: what still fits; nil: nobody has a description
local function describe()
  local clothes, car, known = false, false, false
  if knows and vh.ticks() - knows.at < FRESH then
    if knows.shown == false then fits = nil return end      -- hidden on its page, for more realism
    if knows.clothes or knows.car then fits = {clothes = knows.fits.clothes == true, car = knows.fits.car == true} return end
  end
  if poster and vh.ticks() - poster.at < FRESH then clothes, car, known = poster.clothes, poster.car, true end
  if seen and me() then
    known = true
    local other, all = 0, 0
    for _, id in ipairs(vh.wears(me()) or {}) do all = all + 1 if not seen.items[tostring(id)] then other = other + 1 end end
    if all > 0 and other < 2 then clothes = true end      -- two other pieces and it no longer fits: the measure of Police Supremacy
    if seen.car and carName() == seen.car then car = true end
  end
  fits = known and {clothes = clothes, car = car} or nil
end
local function description()
  if not fits then return nil end
  return fits.clothes and fits.car and "your clothes and your car" or fits.clothes and "your clothes" or fits.car and "your car" or "it no longer fits"
end
vh.every(2000, function() describe() end)
local onScreen = vh.store.get("cfg.file", nil)
if onScreen == nil then onScreen = vh.store.get("file", false) end
onScreen = onScreen == true
if canDraw then
  vh.on_frame(function()
    if not onScreen then return end
    local x, y, align = 0.985, 0.19, 2
    if vh.has("shown") then                        -- beside the menu's stars, wherever they stand
      local on, at = vh.shown("stars")
      if on and at then x, y, align = at.x > 0.5 and at.x - 0.008 or at.x + at.w + 0.008, math.min(at.y, 0.90), at.x > 0.5 and 2 or 0 end
    end
    local function row(text, colour) write(text, x, y, 0.016, colour, align) y = y + 0.022 end
    local warrant, days = paper()
    if warrant then row(vh.translate("Arrest warrant") or "Arrest warrant", 0xFF6B6BFF) end
    if days > 0 then row(string.format(vh.translate("Probation: %d days") or "Probation: %d days", days), 0xFFC26BFF) end
    local d = description()
    if d and (fits.clothes or fits.car) then row((vh.translate("They look for") or "They look for") .. ": " .. (vh.translate(d) or d), 0xFFC26BFF)
    elseif d then row(vh.translate("The description no longer fits") or "The description no longer fits", 0x7CF0B4FF) end
  end)
end

page:choice("Show", SHOW, show, function(i) show = i; vh.store.set("cfg.show", i); apply() end)
if page.help then page:help("The stars, a bar that fills on the way to the next star, and whether the police are after you or only looking. Move it with Move widgets with the mouse.") end
if page.status then
  if page.section then page:section("On file") end
  page:status("Arrest warrant", function() return (paper()) and "yes: any officer may take you along" or "no" end)
  page:status("Probation", function() local _, days = paper() return days > 0 and string.format("%d days", days) or "no" end)
  page:status("Description known", function() return description() or "-" end)
  page:toggle("On file: also on the screen", onScreen, function(on) onScreen = on; vh.store.set("cfg.file", on) end)
  if page.help then page:help("Warrant and probation come from Police Supremacy or Court. The description is what you wore and drove when the last star came, and what stands on the poster of Bounty.") end
end

apply()
vh.after(2000, function() vh.emit("record_ask", {from = "wanted"}) end)
if vh.has("on_stop") then vh.on_stop(function() if hosted and before ~= nil then vh.row("View", "Wanted widget", before); before = nil; vh.store.delete("cfg.before") end end) end
