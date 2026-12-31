-- Runs without the game: modtest <this folder's parent> <empty folder> mod-with-test -v. How to write one: docs/mod-tests.md.
T.case("the money comes", function()
  T.purse(100)                                   -- the money of the test, never the player's
  T.press("Give me something")
  T.ok("$100 more", T.purse() == 200, tostring(T.purse()))
end)

T.case("the player has refused it", function()
  T.purse(100)
  T.fakeVh("allowed", function() return false end)
  T.mark()
  T.press("Give me something")
  T.ok("nothing comes, and it says why", T.purse() == 100 and T.told("not allowed it"), T.notices())
end)
