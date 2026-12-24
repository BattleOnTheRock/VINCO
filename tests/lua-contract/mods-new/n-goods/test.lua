T.noSweep = true
local GROUPS = {"food", "health", "tools", "cards", "finds", "passes", "reading", "films", "valuables", "story", "carry", "hunting", "loot", "vouchers", "other"}
T.case("the goods of a group", function()
  T.ok("the menu offers both", vh.has("goods") and vh.has("weather_name"))
  local seen, wrong, all = {}, {}, 0
  for _, group in ipairs(GROUPS) do
    local list, why = vh.goods(group)
    if not list then return T.game("the list is there", false, tostring(why)) end
    for k, g in ipairs(list) do
      all = all + 1
      local good = math.type(g.hash) == "integer" and g.hash > 0 and g.hash <= 0xFFFFFFFF and type(g.name) == "string" and g.name ~= "" and type(g.kind) == "string"
      if not good or seen[g.hash] or list[k + 1] == nil and k ~= #list then wrong[#wrong + 1] = group .. " " .. k end
      seen[g.hash] = true
    end
  end
  T.ok("each once, with number, name and kind", all > 0 and #wrong == 0, all .. " goods; " .. table.concat(wrong, ", "))
  local first, again = vh.goods("cards"), vh.goods("cards")
  T.ok("a card has a subject", #first > 0 and first[1].kind ~= "", first[1] and first[1].name)
  first[1].name, first[2] = "mine", nil
  T.ok("each answer is a copy", again[1].name ~= "mine" and #vh.goods("cards") == #again)
end)
T.case("a group nobody has", function()
  for _, what in ipairs({"Cards", "", "weapons", 5, false}) do
    local ok, e = pcall(vh.goods, what)
    T.ok("refused: " .. tostring(what), not ok and tostring(e):find("vh.goods, argument 1: food, health,", 1, true) and tostring(e):find(" or other", 1, true) ~= nil, tostring(e))
  end
  T.ok("nothing at all", not pcall(vh.goods))
end)
T.case("the name of a weather", function()
  local fog = vh.joaat("am_scattered_clouds_su")
  T.ok("in our words", vh.weather_name(fog) == "Scattered clouds", tostring(vh.weather_name(fog)))
  T.ok("a number below 0 is the same one", vh.weather_name(fog >= 0x80000000 and fog - 0x100000000 or fog) == "Scattered clouds")
  T.ok("one nobody knows", vh.weather_name(1) == nil and vh.weather_name(0) == nil)
  T.ok("no number", not pcall(vh.weather_name, "fog") and not pcall(vh.weather_name, 1 << 40))
end)
T.case("told when the list is another one", function()
  local before = T.need("heard")
  T.emit("goods_changed", {}) T.wait(100)
  T.ok("the mod hears it", T.need("heard") == before + 1, tostring(T.need("heard")))
end)
