-- Whose life is it: Jason's or Lucia's. The same file lies in every part that keeps something for each of the two (tests/stage_copies_test.py).
--   local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
--   whose.now()            "jason", "lucia" or "you" (somebody else); nil while nobody is there. A costume or an animal is no new person
--   whose.get(key, first)  what the store keeps of KEY for the one who is played; first() makes it when there is nothing yet
--   whose.set(key, value)
--   whose.turn(fn)         fn(who, was) after another one is played, looked at once a second
-- "you" and everything from before 1.0.1 lies under the plain key. The one of the two who is played first takes that over, once.
return function(vh)
  local W, who, listeners = {}, nil, {}
  local function copy(t)
    if type(t) ~= "table" then return t end
    local o = {}
    for k, v in pairs(t) do o[k] = copy(v) end
    return o
  end
  function W.look()                               -- who it is right now, without telling anybody
    local ped = vh.native("PLAYER::PLAYER_PED_ID")
    if not ped or ped == 0 then return who end
    local name = tostring(vh.model_name and vh.model_name(vh.model_key(ped) or 0) or ""):lower()
    return name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason" or who or "you"
  end
  function W.now() if not who then who = W.look() end return who end
  local function place(key, w) return (w or "you") == "you" and key or key .. "_" .. w end
  function W.get(key, first, w)
    w = w or W.now()
    local v = vh.store.get(place(key, w))
    if v == nil and (w == "jason" or w == "lucia") then
      local old, taken = vh.store.get(key), vh.store.get(key .. "_taken")
      if type(old) == "table" and not taken then
        v = copy(old)                              -- the old one stays for whoever goes back to an older version
        vh.store.set(key .. "_taken", w)
        vh.store.set(place(key, w), v)
      end
    end
    if v == nil and first then v = first() end
    return v
  end
  function W.set(key, value, w) vh.store.set(place(key, w or W.now()), value) end
  function W.turn(fn) listeners[#listeners + 1] = fn end
  function W.check()
    local now = W.look()
    if not now or now == who then return false end
    local was = who
    who = now
    for _, fn in ipairs(listeners) do fn(now, was) end
    return true
  end
  vh.every(1000, W.check)
  return W
end
