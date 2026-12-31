-- Which gun belongs to which class: guns.txt, read into G.list = {{key, name, class}, ...} and G.of(key) -> {key, name, class} or nil (free).

return function(text)
  local G = {list = {}, by = {}}
  for key, class, name in ("\n" .. (text or "")):gmatch("\n(0x%x+)|(%l+)|([^\r\n]+)") do
    local g = {math.tointeger(tonumber(key)), name, class}
    g.key, g.name, g.class = g[1], g[2], g[3]
    G.list[#G.list + 1], G.by[g.key] = g, g
  end
  function G.of(key) return key and G.by[key & 0xFFFFFFFF] or nil end
  return G
end
