T.noSweep = true
T.case("five natives about an entity take an entity", function()
  local me = vh.native("PLAYER::PLAYER_PED_ID")
  local more = {["ENTITY::GET_ENTITY_SPEED_VECTOR"] = {true}, ["ENTITY::GET_ENTITY_ROTATION_VELOCITY"] = {}, ["ENTITY::GET_ENTITY_QUATERNION"] = {0, 0, 0, 0},
                ["ENTITY::_GET_ENTITY_FORWARD_VECTOR_YX"] = {}, ["ENTITY::_GET_ENTITY_WORLD_POSITION_OF_DIMENSIONS"] = {0, 0}}
  for name, rest in pairs(more) do
    T.fake(name, name:find("QUATERNION", 1, true) and nil or {x = 1, y = 2, z = 3})  -- the test answers, so an address of 0 reaches no game
    local ok, e = pcall(vh.native, name, me, table.unpack(rest))
    T.ok(name, ok, e)
  end
end)
T.case("the natives that end the game are not in the list", function()
  for _, name in ipairs({"DEBUG::VI_CRASH_NOW_INT", "DEBUG::VI_CRASH_NOW_STRING"}) do
    T.ok(name, not pcall(T.fake, name, 0), "it is there")  -- T.fake refuses a name that is not in the list; nothing is called
  end
end)
