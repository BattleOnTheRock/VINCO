-- The game's goods and the names of its weather (vh.goods, vh.weather_name): only reading, so without any permission.
local heard = 0
vh.on("goods_changed", function() heard = heard + 1 end)
vh.on_frame(function() return heard end)
