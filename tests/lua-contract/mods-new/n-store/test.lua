T.noSweep = true
T.case("a zero byte is part of a key", function()
  local S = vh.store
  S.set("a", 3) S.set("a\0b", 1) S.set("a\0c", 2)
  T.ok("three keys, three values", S.get("a") == 3 and S.get("a\0b") == 1 and S.get("a\0c") == 2, string.format("%s %s %s", S.get("a"), S.get("a\0b"), S.get("a\0c")))
  T.ok("three in the list", #S.keys() == 3, #S.keys())
  S.delete("a\0b") T.ok("only the one that was named goes", S.get("a") == 3 and S.get("a\0b") == nil)
  S.clear()
end)
