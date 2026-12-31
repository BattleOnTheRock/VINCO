-- An app on the player's phone: two pages, a button with a question, a number on the tile. What is on the list is kept in the store.
-- Example of VINCO (PolyForm Noncommercial 1.0.0).
local ID <const> = "shopping-list"
local GOODS <const> = {"Bread", "Coffee", "Oranges", "Batteries", "Plasters"}
local page = vh.page("Shopping list")
local list = vh.store.get("list", {})                          -- names in the order they were put on it

local function save()
  vh.store.set("list", list)                                   -- a table is kept only when it is set again
  vh.phone_badge(ID, #list)
end
local function has(name) for i, one in ipairs(list) do if one == name then return i end end end
local function flip(name)
  local at = has(name)
  if at then table.remove(list, at) else list[#list + 1] = name end
  save()
end

local PAGES = {}
PAGES[""] = function()                                         -- "" is the first page
  local items = {title = "Shopping list"}
  for _, name in ipairs(list) do items[#items + 1] = {text = name, right = "got it", on = function() flip(name) end} end
  if #list == 0 then items[1] = {kind = "text", text = "Nothing to buy."} end
  items[#items + 1] = {kind = "button", text = "Add something", open = "add"}          -- goes to the page "add"
  if #list > 0 then items[#items + 1] = {kind = "button", text = "Empty the list", confirm = "Take everything off?", danger = true, on = function() list = {} save() end} end
  return items
end
PAGES.add = function()
  local items = {title = "Add something"}
  for _, name in ipairs(GOODS) do items[#items + 1] = {text = name, right = has(name) and "on the list" or "", tone = has(name) and "good" or nil, on = function() flip(name) end} end
  return items
end

local there = vh.phone_app{id = ID, name = "Shopping", icon = "bag", colour = 0x5BC46B, view = function(path) return (PAGES[path] or PAGES[""])() end}
if there then vh.phone_badge(ID, #list) else vh.log("no room on the phone: the list is only in the menu") end

page:status("To buy", function() return #list end)
page:action("Open it on the phone", function() if not vh.phone_open(ID) then vh.notify("Take out your phone and open the apps first") end end)
page:info("The app Shopping lies beside the others on your phone.")
