T.noSweep = true
T.case("vinco and vh are one table", function()
  T.ok("the same table", rawequal(vinco, vh), tostring(vinco))
  T.ok("a function is found under both", vinco.has("store.keys") and vh.has("store.keys"))
  vh.n_names_extra = function() return 7 end
  T.ok("what a mod adds to one is in the other", vinco.n_names_extra and vinco.n_names_extra() == 7)
  vh.n_names_extra = nil
  T.ok("the level of the functions is still told", vinco.version():match("^%d+%.%d+%.%d+$") ~= nil, vinco.version())
  local ok, e = pcall(vinco.cash_add, 1)
  T.ok("an error uses the name everybody knows", not ok and e:find("vh.cash_add", 1, true) ~= nil, tostring(e))
end)
