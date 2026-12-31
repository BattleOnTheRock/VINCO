-- What of your open fines the bank knows. With Economy a fine is a bill there, without it you owe it to the police. Whoever switched Economy on or
-- off in between got a fine for nothing, or paid it twice (2026-12-31).
--   F.owes(id)       this one was asked for without Economy: "all bills are paid" says nothing about it
--   F.heard(eco)     the event "economy": true when all of ours are paid, so that a warrant can go
--   F.paid(list)     paid to the police (the answer of book.paid): the bill at the bank falls away as soon as Economy is heard again
--   F.cash()         how much of what you owe goes to the police and not to the bank
--   F.pay(sum)       pays that much of it, the oldest first
return function(vh, H)
  local book, F = H.book, {}
  local cash, drops = vh.store.get("fines_cash", nil), vh.store.get("fines_drop", nil)
  if type(cash) ~= "table" then cash = {} end
  if type(drops) ~= "table" then drops = {} end
  local function save()
    for id in pairs(cash) do local e = book.find(id) if not e or e.state ~= "open" or e.due < 1 then cash[id] = nil end end
    vh.store.set("fines_cash", cash) vh.store.set("fines_drop", drops)
  end
  function F.owes(id) if id ~= nil then cash[tostring(id)] = true save() end end
  function F.cash()
    local sum = 0
    for _, e in ipairs(book.list) do if e.state == "open" and cash[e.id] then sum = sum + e.due end end
    return sum
  end
  local function set(e, due)
    book.set{id = e.id, state = due > 0 and "open" or "paid", due = due}
    vh.emit("record_set", {id = e.id, state = e.state, due = due, paid = math.max(0, e.fine - due)})
  end
  function F.heard(eco)
    if eco.papers ~= nil and #drops > 0 then      -- they know who is played: now the bill can be found
      for i = #drops, 1, -1 do
        local d = drops[i]
        if d.who == nil or d.who == book.who() then table.remove(drops, i) vh.emit("bill_drop", {from = H.id, offence = d.id, amount = d.sum, why = "paid to the police"}) end
      end
      save()
      return false                                 -- what they owe is another sum from now on
    end
    if eco.owe ~= 0 or (tonumber(eco.parts) or 0) > 0 or book.due() < 1 then return false end      -- instalments: agreed is not paid
    if F.cash() < 1 then
      for _, x in ipairs(book.paid()) do vh.emit("record_set", x) end
      return true
    end
    for i = #book.list, 1, -1 do local e = book.list[i] if e.state == "open" and e.due > 0 and not cash[e.id] then set(e, 0) end end
    return false
  end
  function F.paid(list)
    for _, x in ipairs(list) do
      if not cash[x.id] then
        local e = book.find(x.id)
        drops[#drops + 1] = {id = x.id, sum = e and e.fine or x.paid, who = book.who()}
        if #drops > 40 then table.remove(drops, 1) end
        if x.state == "open" then cash[x.id] = true end      -- the rest is for the police as well
      end
    end
    save()
    return list
  end
  function F.pay(sum)
    for i = #book.list, 1, -1 do
      local e = book.list[i]
      if sum > 0 and e.state == "open" and e.due > 0 and cash[e.id] then
        local part = math.min(sum, e.due)
        sum = sum - part
        set(e, e.due - part)
      end
    end
    save()
  end
  return F
end
