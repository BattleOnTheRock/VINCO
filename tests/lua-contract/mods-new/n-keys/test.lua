T.noSweep = true
T.case("a key row, vh.hotkey on its key, then the page is cleared", function()
  local page = vh.page("Keys")
  page:key("n_a", "A", "F7", function() end)
  vh.hotkey("F7", nil)
  page:clear()
  local got = {0, 0, 0}
  local ids = {}
  for i = 1, 3 do ids[i] = vh.on("n_key" .. i, function() got[i] = got[i] + 1 end) end
  for i = 1, 3 do vh.emit("n_key" .. i) end
  vh.wait(100)
  T.ok("each listener is still its own", got[1] == 1 and got[2] == 1 and got[3] == 1, table.concat(got, " "))
  for i = 1, 3 do vh.off(ids[i]) end
end)
