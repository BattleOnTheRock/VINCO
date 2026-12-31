-- The card beside the phone. The game's own banking app has no place for a mod (docs: RECHERCHE-BANKING-APP), so it is drawn.
-- A file of its own since 0.8.0: main.lua has room for 200 locals and no more. It gives back what draws it, once a frame.
return function(vh, E)
local phone, nextPhone, phoneBad = false, 0, false
local function phoneOut(now, ped)                -- -1: put away (seen in the game)
  if phoneBad or now < nextPhone then return phone end
  nextPhone = now + 300
  local ok, state = pcall(vh.native, "_UNNAMED::_0xA0567FFC02A30D36", ped)
  phoneBad = not ok
  phone = ok and math.type(state) == "integer" and state >= 0
  return phone
end
return function(now)
  local my = E.my()
  if not (my and E.wanted() and vh.has("draw_text") and vh.has("draw_rect")) then return end
  local ped = E.me()
  if not ped or not phoneOut(now, ped) then return end
  local function sum(v) return v and "$" .. string.format("%d", v):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^(%-?),", "%1") or "-" end
  local theirs, at = false, nil                   -- the menu's Money widget has wallet and bank: it comes up now, and only the bills stand here, beside it
  if vh.has("shown") then theirs, at = vh.shown("money", true) end
  local rows = {{"Open bills", E.owe() == 0 and "none" or sum(E.owe())}, {"Next accounting", (1440 - E.minutes()) // 60 .. " h"}}
  if not theirs then table.insert(rows, 1, {"Wallet", sum(vh.cash())}) table.insert(rows, 2, {"Bank", vh.has("bank") and sum(vh.bank()) or "-"}) end
  if my.loan then rows[#rows + 1] = {"Loan", sum(my.loan.left)} end
  if my.frozen > 0 then rows[#rows + 1] = {"Account", "frozen, " .. my.frozen .. " d"} end
  local x, y, w, line = 0.015, 0.36, 0.150, 0.026
  if theirs and at then x, y = at.x > 0.5 and at.x - w - 0.006 or at.x + at.w + 0.006, math.min(at.y, 0.95 - #rows * line) end
  vh.draw_rect(x, y, w, 0.040 + #rows * line, 0x14161CD8)
  vh.draw_rect(x, y, 0.002, 0.040 + #rows * line, 0xFF5FA2FF)
  vh.draw_text(theirs and "Bills" or "Your money", x + 0.010, y + 0.009, 0.019, 0xFFFFFFFF, 0)
  for i, r in ipairs(rows) do
    vh.draw_text(r[1], x + 0.010, y + 0.012 + i * line, 0.016, 0xB9BEC9FF, 0)
    vh.draw_text(r[2], x + w - 0.008, y + 0.012 + i * line, 0.016, 0xF2F2F7FF, 2)
  end
end
end
