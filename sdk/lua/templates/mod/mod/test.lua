-- Runs without the game: docs/mod-tests.md.
T.case("it says hello", function()
  T.mark()
  T.press("Say hello")
  T.ok("said", T.told("Hello"), T.notices())
end)
