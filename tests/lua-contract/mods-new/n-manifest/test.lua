T.noSweep = true
T.case("notes behind the values", function()
  T.ok("name", vh.mod.name == "Manifest with notes", vh.mod.name)
  T.ok("version", vh.mod.version == "2.0.0", vh.mod.version)
  T.ok("both permissions", (pcall(vh.read_file, "main.lua")) and select(2, pcall(vh.delete, nil)) == false)
  T.ok("and no other", not pcall(vh.cash_add, 1))
end)
