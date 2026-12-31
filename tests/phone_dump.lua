-- Writes real pages of the apps on the phone to files for tools/phone_preview.cpp (scene file:<page>). Not a test.
-- Run: runner.exe tests/phone_dump.lua <the better-life folder> <out folder> <script that gets host() and dump(app, path, file)>
local f = assert(io.open((arg[0]:match("^(.*[/\\])") or "") .. "phone_test.lua", "rb")); local text = f:read("a"); f:close()
local head = text:sub(1, assert(text:find("\nlocal saved = ", 1, true)))
local host = assert(load(head .. "\nreturn host", "=phone_test.lua"))()
local out = arg[2]
local function clean(v) return (tostring(v or ""):gsub("[\t\r\n]", " ")) end
local function dump(h, app, path, name)
  local p = h.view(app, path)
  local o = assert(io.open(out .. "/" .. name .. ".txt", "wb"))
  o:write(clean(p.title), "\n")
  for _, it in ipairs(p) do
    if type(it) == "string" then it = {kind = "text", text = it} end
    local points, fields = {}, {}
    for i, v in ipairs(it.points or {}) do points[i] = string.format("%.4f", v) end
    for i, v in ipairs(it.fields or {}) do fields[i] = clean(v[1]) .. "=" .. clean(v[2]) end
    o:write(table.concat({it.kind or "row", it.tone or "plain", clean(it.text), clean(it.sub), clean(it.right), it.on and "1" or "0", it.danger and "1" or "0", it.kind == "input" and "0" or tostring(it.value or 0),
                          table.concat(points, ","), table.concat(fields, "|"), clean(it.open),
                          type(it.picture) == "number" and string.format("0x%016X", it.picture) or clean(it.picture), it.face and "1" or "0", it.kind == "input" and clean(it.value) or ""}, "\t"), "\n")
  end
  o:close()
end
assert(loadfile(arg[3]))(host, dump)
