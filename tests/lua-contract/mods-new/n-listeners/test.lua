T.noSweep = true
T.case("taken away while the event is told", function()
  local n, b = 0
  local a = vh.on("n_ev", function() vh.off(b) end)
  b = vh.on("n_ev", function() n = n + 1 end)
  local c = vh.on("n_ev", function() n = n + 10 end)
  vh.emit("n_ev") vh.wait(100)
  T.ok("the one taken away is not called, the next one is", n == 10, n)
  vh.off(a) vh.off(c)
end)
