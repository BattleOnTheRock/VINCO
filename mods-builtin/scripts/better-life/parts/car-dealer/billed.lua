-- A bill that goes to the part Economy (event "bill"). Without Economy nobody would ever charge it: until 2026-12-31 such a bill was announced and
-- forgotten. Then the wallet pays what it holds, at once, and the rest is written off, as a fine without Economy always was.
-- The same file lies in Small businesses, Car dealers, Work, City traffic and Prison.
--   local bill = load(vh.read_file("billed.lua"), "=billed")()(vh)
--   bill{from = "Trade office", what = "not registered", amount = 100, kind = "fine", t = the minute}
return function(vh)
  local WALLET = 20000                            -- what vh.cash_take moves at a time
  return function(v)
    if vh.better == nil or vh.better.running == nil or vh.better.running("economy") then return vh.emit("bill", v) end
    local sum = math.floor(tonumber(v.amount) or 0)
    if sum < 1 then return end
    local part = math.min(sum, math.floor(vh.cash() or 0), WALLET)
    if part < 1 or not vh.cash_take(part) then part = 0 end
    vh.log("bill without Economy: " .. tostring(v.what) .. ", $" .. part .. " of $" .. sum .. " paid")
    if part > 0 then vh.emit("expense", {from = v.from, what = v.what, sum = part, kind = v.kind, t = v.t}) end
    vh.notify(tostring(v.from) .. ": $" .. part .. " paid" .. (part < sum and ", the rest is written off" or ""))
  end
end
