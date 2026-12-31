-- Test of the example "bundle". Runs without the game: docs/mod-tests.md.
T.case("both are off in a test, whatever they are at first", function()      -- so that each part is tested alone
  local bundle = T.need("bundle")
  T.ok("neither runs", not bundle.running("clock") and not bundle.running("dice"), "")
end)

T.case("a switch starts and stops a part", function()
  T.toggle("Dice", true)
  T.ok("on", T.need("bundle").running("dice") == true, "")
  T.toggle("Dice", false)
  T.ok("off", not T.need("bundle").running("dice"), "")
  T.ok("a part nobody has is not there", T.need("bundle").switch("cards", true) == false, "")
end)
