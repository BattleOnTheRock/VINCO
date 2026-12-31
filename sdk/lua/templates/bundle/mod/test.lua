T.case("both parts are listed", function()
  T.ok("one row each", T.row("Part one") ~= nil and T.row("Part two") ~= nil, "")
end)
