-- Test of the example "phone-app". Runs without the game: docs/mod-tests.md.
local function find(items, text) for _, one in ipairs(items) do if one.text == text then return one end end end

T.case("the first page", function()
  local items, words = T.phone("shopping-list", "")
  T.ok("it is empty and says so", words:find("Nothing to buy", 1, true) ~= nil, words)
  T.ok("there is nothing to empty", find(items, "Empty the list") == nil, words)
end)

T.case("put on it, bought, taken off", function()
  local items = T.phone("shopping-list", "add")
  find(items, "Coffee").on()
  find(items, "Bread").on()
  local _, words = T.phone("shopping-list", "")
  T.ok("both are on it, in this order", vh.json.encode(vh.store.get("list")) == '["Coffee","Bread"]' and words:find("Coffee", 1, true) ~= nil, words)
  find(T.phone("shopping-list", ""), "Coffee").on()
  T.ok("one is left", T.says("To buy") == "1", T.says("To buy"))
  local all = find(T.phone("shopping-list", ""), "Empty the list")
  T.ok("emptying asks first", all.confirm ~= nil and all.danger == true, tostring(all.confirm))
  all.on()
  T.ok("nothing left", T.says("To buy") == "0" and #vh.store.get("list") == 0, T.says("To buy"))
end)

T.case("a page nobody knows is the first one", function()
  local _, words = T.phone("shopping-list", "nowhere")
  T.ok("the first page", words:find("Nothing to buy", 1, true) ~= nil, words)
end)
