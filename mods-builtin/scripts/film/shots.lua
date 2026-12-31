-- Film: ready shots. Pure arithmetic: a place in, points out. Angles in radians, 0 is north and left is more.
return function()
  local M = {}
  local sin, cos, pi = math.sin, math.cos, math.pi
  -- Which way to look from a to b -> pitch, yaw
  function M.look(a, b)
    local dx, dy, dz = b.x - a.x, b.y - a.y, b.z - a.z
    return math.max(-1.55, math.min(1.55, math.atan(dz, math.max(0.01, math.sqrt(dx * dx + dy * dy))))), math.atan(-dx, dy)
  end
  -- Once round `middle`, beginning where the camera stands (`from`, an angle), `far` metres away and `high` metres above it.
  function M.circle(middle, far, high, ms, from, left)
    local points, legs = {}, 12
    for i = 0, legs do
      local a = from + (left and -1 or 1) * i / legs * 2 * pi
      local p = {x = middle.x - sin(a) * far, y = middle.y + cos(a) * far, z = middle.z + high, lens = 50.0, world = 1.0, ms = math.floor(ms / legs + 0.5)}
      p.pitch, p.yaw = M.look(p, middle)
      points[#points + 1] = p
    end
    return points
  end
  function M.angle(middle, at) return math.atan(-(at.x - middle.x), at.y - middle.y) end      -- where `at` stands as seen from the middle
  return M
end
