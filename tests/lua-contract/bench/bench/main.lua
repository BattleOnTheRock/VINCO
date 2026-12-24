-- What one call into the host costs, in nanoseconds. Run with modtest and its stand-in game, so the game itself is not in the numbers:
--   modtest <contract>/bench <new empty folder> bench -v        old and new host on the same quiet computer, a few times each
Marks = {}
vh.on_frame(function() end)
Page = vh.page("Bench")
