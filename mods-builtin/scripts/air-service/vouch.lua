-- A booking of the account that is never lost. The account books a moment later, and the game saves by itself 0.1 s after it was asked: that
-- save may hold what you paid for and still the old balance. So the booking is written down in the same moment as the thing. When a loaded
-- save turns out to have the one without the other, the booking is asked for once more. The same file lies in every mod that uses it.
--   local V = load(vh.read_file("vouch.lua"), "=vouch")()(vh, "courier")
--   V.take(sum, why), V.add(sum, why)      as vh.bank_take and vh.bank_add: ok, why not
return function(vh, ID)
  local V = {}
  local list = vh.store.get("vouch", {})          -- {sum = with its sign, from = the balance before, why, who, tries}, the oldest first
  if type(list) ~= "table" then list = {} end
  for i = #list, 1, -1 do local e = list[i] if type(e) ~= "table" or not tonumber(e.sum) or not tonumber(e.from) then table.remove(list, i) end end
  local still, till                               -- since when nothing moves; when the oldest one is given up
  local function save() vh.store.set("vouch", list) end
  local function who()                            -- each of the two has an account
    local ped = vh.native("PLAYER::PLAYER_PED_ID")
    local name = tostring(ped and vh.model_name(vh.model_key(ped) or 0) or ""):lower()
    return name:find("jason", 1, true) and "jason" or name:find("lucia", 1, true) and "lucia" or nil
  end
  local function ask(sum, why) if sum < 0 then return vh.bank_take(-sum, why) end return vh.bank_add(sum, why) end
  local function book(sum, why)
    local from = vh.bank()
    local ok, no = ask(sum, why)
    if ok and from and vh.bank() == from then list[#list + 1] = {sum = sum, from = from, why = why, who = who(), tries = 0} save() end
    return ok, no
  end
  function V.take(sum, why) return book(-math.floor(sum), why) end
  function V.add(sum, why) return book(math.floor(sum), why) end
  local function over(e, moved)
    table.remove(list, 1)
    if moved then for _, o in ipairs(list) do o.from = o.from + e.sum end end
    still, till = nil, nil
    save()
  end
  vh.every(1000, function()
    local e, now = list[1], vh.ticks()
    local b = e and vh.bank()
    if not b then return end
    if e.who and (who() or e.who) ~= e.who then still, till = nil, nil return end      -- the other one is played: later
    till = till or now + 60000
    local moved = b - e.from
    if moved == e.sum then return over(e, true) end
    local _, sums = vh.ledger{pot = "bank", max = 0}
    if moved ~= 0 or type(sums) ~= "table" or sums.waits ~= 0 then      -- on its way, or something else was booked
      still = nil
      if now > till then over(e, moved * e.sum > 0) end
      return
    end
    still = still or now
    if now - still < 3000 then return end
    still, e.tries = nil, (tonumber(e.tries) or 0) + 1
    local ok, no = ask(e.sum, e.why)
    vh.log(string.format("%s: %d dollars were not booked in this save, asked for again: %s", ID, e.sum, tostring(ok or no)))
    if not ok and e.tries >= 10 then return over(e) end
    till = now + 60000
    save()
  end)
  vh.on("player_spawned", function() still, till = nil, nil end)
  return V
end
