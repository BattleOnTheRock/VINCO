-- City traffic, the days after: somebody you hit is not gone when the ambulance drives off. main.lua loads it.
--   you stayed     a day later they write from the hospital. In the phone's Contacts you can send flowers, pay something for the pain, or
--                  say sorry; whoever is treated well becomes somebody you know
--   you drove off  and your plate was noted: their lawyer writes and wants money. Pay, or it becomes a bill with a bit more on it
--   a parked car   you drove on, and somebody saw it: a day later the owner writes, and the police have it in writing as well
-- One letter at a time, four days, then it is closed. Without the part Phone the letter is a note on the screen.
return function(vh, H)
  local S = H.S
  local A = {}
  local list = {}                                -- {id, name, model, day, way = "helped"/"claim", sum, told, did = {}, car = area of a parked one}; for who is played
  local HER, HIS = {"Amber", "Carla", "Dee", "Faye", "Hazel", "Lena", "Nina", "Paula", "Ruby", "Tess"}, {"Alex", "Chris", "Danny", "Frank", "Gus", "Ivan", "Leon", "Nate", "Pete", "Walt"}
  local function save() H.put("after", list) end
  function A.turn(v)                             -- somebody else is played now: whom they hit
    list = {}
    for _, e in ipairs(v) do if type(e) == "table" and e.id and type(e.name) == "string" and tonumber(e.day) and tonumber(e.sum) then e.did = type(e.did) == "table" and e.did or {}; list[#list + 1] = e end end
  end
  local function find(id) for i, e in ipairs(list) do if e.id == id then return e, i end end end
  local function close(e, why) local _, i = find(e.id) if i then table.remove(list, i) end save() vh.log("city-traffic: the one you hit, " .. e.name .. ": " .. why) end
  local function letter(e, subject, text)
    if H.runs("phone") then vh.emit("mail", {from = H.ID, sender = e.name, subject = subject, text = text})
    else vh.note{title = e.name, text = text} end
  end
  -- PED: the person; WAY: "helped" when you stayed, "claim" when somebody noted your plate; COST: what the treatment was.
  function A.keep(ped, way, cost)
    if H.cfg.days == false or not S.there(ped) then return end
    local key = S.keep(ped)
    if key == "0x0" then return end
    local number = math.tointeger(tonumber(key)) or 0
    local names = tostring(vh.model_name(number) or ""):lower():match("^%a+_f_") and HER or HIS
    local e = {id = "hit" .. S.minute() .. "-" .. #list, name = names[number % #names + 1], model = key, day = S.day() + 1, way = way, sum = math.max(100, math.min(2000, (cost or 200) // 20 * 10)), did = {}}
    list[#list + 1] = e
    while #list > 4 do table.remove(list, 1) end
    save()
  end
  function A.parked(sum, area)                    -- a parked car, and somebody noted your plate
    if H.cfg.days == false then return end
    local names = H.random(2) == 1 and HER or HIS
    list[#list + 1] = {id = "car" .. S.minute() .. "-" .. #list, name = names[H.random(#names)], day = S.day() + 1, way = "claim", sum = sum, car = area, did = {}}
    while #list > 4 do table.remove(list, 1) end
    save()
  end
  function A.look()                              -- every half minute: is a letter due, is one overdue?
    if #list == 0 or not S.free() then return end
    local today = S.day()
    for _, e in ipairs({table.unpack(list)}) do
      if not e.told and today >= e.day then
        e.told = today
        save()
        if e.car then
          H.charge("hitting a parked car and driving on", 1, S.cost(150), {area = e.car, seen = "witness", evidence = 55, key = "parkedcar"})
          return letter(e, "My parked car", "You drove into my car in " .. e.car .. " and left. Somebody wrote down your plate, and I told the police. The garage wants $" .. S.cost(e.sum) .. ". Four days, then it goes to my lawyer. You find me in Contacts.")
        end
        if e.way == "claim" then
          return letter(e, "You drove off", "You hit me and drove off. Somebody noted your plate. My lawyer says $" .. S.cost(e.sum) .. ", and four days to pay. You find me in Contacts.")
        end
        return letter(e, "From my hospital bed", "They say I will walk again soon. You stayed with me, not everybody would have. I just wanted to say that.")
      end
      if e.told and today - e.told >= 4 then
        if e.way == "claim" then
          local sum = S.cost(e.sum + e.sum // 4)
          if H.hasEconomy() then vh.emit("bill", {from = e.name .. "'s lawyer", what = "damages after an accident", amount = sum, kind = "damage", t = S.minute()})
          else H.take(sum, "damages after an accident") end
          vh.notify(e.name .. "'s lawyer did not wait any longer: $" .. sum)
        end
        close(e, "closed after four days")
        return
      end
    end
  end
  local function pay(e, sum, what)
    local ok, why = vh.cash_take(sum)
    if not ok then vh.notify("Not paid: " .. tostring(why)) return false end
    vh.emit("expense", {from = H.ID, what = what, sum = sum, t = S.minute()})
    return true
  end
  local function friendly(e, points)             -- you made it good
    S.deed("made good", {points = points, seen = "witness"})
    vh.emit("known_add", {from = H.ID, name = e.name, model = e.model, note = "You hit them with your car, and made it good"})
  end
  vh.on("contacts_ask", function()
    local out = {}
    for _, e in ipairs(list) do
      if e.told then
        local acts = {}
        if e.way == "claim" then acts[1] = {act = "claim", text = "Pay what they want", right = "$" .. S.cost(e.sum), confirm = "Then it is settled."}
        else
          acts[1] = {act = "flowers", text = "Send flowers", right = "$" .. S.cost(30), why = e.did.flowers and "They have them already" or nil}
          acts[2] = {act = "pain", text = "Pay something for the pain", right = "$" .. S.cost(e.sum), confirm = "Nobody asks you to."}
        end
        acts[#acts + 1] = {act = "sorry", text = "Say sorry", why = e.did.sorry and "You said it already" or nil}
        out[#out + 1] = {id = e.id, name = e.name, sub = e.car and "You hit their parked car" or e.way == "claim" and "You hit them and drove off" or "You hit them, and stayed", acts = acts}
      end
    end
    if #out > 0 then vh.emit("contacts", {from = H.ID, list = out}) end
  end)
  vh.on("contact_call", function(_, v)
    if type(v) ~= "table" or v.from ~= H.ID then return end
    local e = find(v.id)
    if not e then return end
    if v.act == "claim" then
      if pay(e, S.cost(e.sum), "damages") then vh.notify(e.name .. ": \"Then we are done. Look at the road next time\""); vh.emit("made_good", {}); S.deed("paid for it", {points = 2, seen = "witness"}); close(e, "paid") end
    elseif v.act == "flowers" and not e.did.flowers then
      if pay(e, S.cost(30), "flowers") then e.did.flowers = true; vh.notify(e.name .. ": \"Sunflowers! The nurse is jealous\""); friendly(e, 2); save() end
    elseif v.act == "pain" then
      if pay(e, S.cost(e.sum), "damages") then vh.notify(e.name .. ": \"You did not have to do that. Thank you\""); friendly(e, 4); close(e, "paid without being asked") end
    elseif v.act == "sorry" and not e.did.sorry then
      e.did.sorry = true
      save()
      if e.way == "claim" and e.sum > 100 then e.sum = e.sum * 3 // 4; save(); vh.notify(e.name .. ": \"At least you call. Three quarters, and it is forgotten\"")
      else vh.notify(e.name .. ": \"I know. It is all right\""); vh.emit("calm", {by = 0.05}) end
    end
  end)
  function A.text()
    if #list == 0 then return "nobody" end
    local e = list[#list]
    return e.name .. (not e.told and ", in hospital" or e.way == "claim" and ", wants money" or ", wrote to you")
  end
  function A.clear() list = {}; save() end
  function A.get() return list end
  return A
end
