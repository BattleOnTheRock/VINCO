-- Every app on the phone at once, for the pictures of the phone (tools/phone_preview.cpp): the bundle of phone_test.lua with more parts on, some
-- events that fill the pages, and a walk over what can be reached. Not a test.
-- Run: phonepagestest <source folder> -pages <out folder> tests/phone_all.lua
local here = arg[0]:match("^(.*[/\\])") or ""
local f = assert(io.open(here .. "phone_test.lua", "rb")); local text = f:read("a"); f:close()
local head = text:sub(1, assert(text:find("\nlocal saved = ", 1, true)))
local more = '"licence", "market", "car-dealer", "outdoors", "planner", "work", "news", "channel", "gun-law", "car-trade", "hospital", "neighbours", "passport", "court", "traffic-law", '
head = head:gsub('local ON = {', function() return "local ON = {" .. more end, 1)
local host = assert(load(head .. "\nreturn host", "=phone_test.lua"))()
local saved = {["economy.who_AB"] = {signed = {lease = 0}}, ["friends.friends"] = {{name = "Kim", model = 1, v = 70, day = 1, times = 2}}, ["home.owned"] = {sundown = true, padcrystal = true}}
local h = host(saved)
if h.bad() then print("not all start: " .. h.bad()) end
h.vh.emit("bill", {from = "Leonida Power", what = "electricity, one week", amount = 64})
h.vh.emit("bill", {from = "Police", what = "speeding", amount = 150})
h.vh.emit("mail", {sender = "Vice City Hospital", subject = "Your appointment on Thursday", text = "Please tell us whether you can come. Bring your health card and the letter of your doctor.", from = "hospital", id = "date",
  replies = {{id = "yes", text = "I will be there"}, {id = "no", text = "I cannot come"}}})
h.vh.emit("mail", {sender = "Tax office", subject = "Your return for the month", text = "Thank you. We have your return and look at it in the next days.", app = "economy.taxes"})
h.tick(30)
local ids = {}
for id in pairs(h.apps) do ids[#ids + 1] = id end
table.sort(ids)
print("apps: " .. table.concat(ids, " "))
for _, id in ipairs(ids) do
  local seen, list, count = {[""] = true}, {""}, 0
  while #list > 0 and count < 60 do
    local path = table.remove(list, 1)
    count = count + 1
    local ok, p = pcall(h.view, id, path)
    if not ok then print("FAIL " .. id .. " " .. path .. ": " .. tostring(p)) end
    for _, it in ipairs(ok and p or {}) do if type(it) == "table" and it.open and not seen[it.open] then seen[it.open] = true; list[#list + 1] = it.open end end
  end
end
-- the first pages of tabs that no row leads to any more
for id, pages in pairs({["phone.mail"] = {"answer"}, ["phone.contacts"] = {"missed:", "box:"}, ["home.estate"] = {"mine"}, ["market.forecourt"] = {"mine"}, ["market.gavel"] = {"sell"},
  ["backroom.market"] = {"people", "messages"}, ["economy.papers"] = {"cars"}, ["licence.wallet"] = {"school"}, ["city-services.city"] = {"report"}, ["outdoors.trails"] = {"h", "f", "p"}}) do
  for _, page in ipairs(pages) do if h.apps[id] then h.view(id, page) end end
end
print(h.bad() or "nothing broke")
