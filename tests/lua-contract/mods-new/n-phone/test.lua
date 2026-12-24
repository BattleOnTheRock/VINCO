T.noSweep = true
T.case("an app says whether it is there", function()
  local good, why = 0, nil
  for i = 1, 24 do
    local ok, v = pcall(vh.phone_app, {id = "a" .. i, name = "App " .. i, view = function() return {title = "x"} end})
    if ok and v == true then good = good + 1 else why = why or tostring(v) end
  end
  T.ok("24 apps, each answers true", good == 24, good .. " did, the first other answer: " .. tostring(why))
  T.ok("the 25th is an error", not pcall(vh.phone_app, {id = "a25", view = function() end}))
  T.ok("one of them again takes the old one's place", (pcall(vh.phone_app, {id = "a1", view = function() end})))
  for i = 1, 25 do vh.phone_remove("a" .. i) end
end)
