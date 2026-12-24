T.noSweep = true
local enc, dec = vh.json.encode, vh.json.decode
local function fails(what, f, ...) local ok, e = pcall(f, ...) T.ok(what, not ok and type(e) == "string", ok and "no error" or e) end
local function out(v, want) local t = enc(v) T.ok("out: " .. want, t == want, t) end
local function into(text, check) local v, why = dec(text) T.ok("in: " .. text:sub(1, 40), check(v), tostring(why)) end
local function broken(text) local v, why = dec(text) T.ok("refused: " .. text:sub(1, 40), v == nil and type(why) == "string" and why:find("%d") ~= nil, tostring(why)) end
T.case("values to text", function()
  out(nil, "null") out(true, "true") out(false, "false") out(0, "0") out(-7, "-7") out(math.maxinteger, "9223372036854775807")
  out(1.0, "1.0") out(0.5, "0.5") out(-2.25, "-2.25") out(1e100, "1e+100")
  out("", '""') out('a"b\\c/d', '"a\\"b\\\\c/d"') out("\n\r\t\1", '"\\n\\r\\t\\u0001"') out("Grüße 🙂", '"Grüße 🙂"')
  out({}, "[]") out({1, 2, 3}, "[1,2,3]") out({{}, {1}}, "[[],[1]]") out({a = 1}, '{"a":1}') out({a = {b = {true}}}, '{"a":{"b":[true]}}')
end)
T.case("what is no JSON", function()
  fails("a function", enc, print) fails("not a number", enc, 0 / 0) fails("infinity", enc, 1 / 0) fails("mixed keys", enc, {1, a = 1})
  fails("a list with a hole", enc, {[1] = 1, [3] = 3}) fails("a truth value as a key", enc, {[true] = 1}) fails("nothing at all", enc)
  local deep = {} local t = deep for _ = 1, 70 do t.x = {} t = t.x end
  fails("tables 70 deep", enc, deep)
  local round = {} round.me = round
  fails("a table in itself", enc, round)
end)
T.case("text to values", function()
  into("null", function(v) return v == nil end) into("true", function(v) return v == true end) into(" false ", function(v) return v == false end)
  into("12", function(v) return v == 12 and math.type(v) == "integer" end) into("-0.5", function(v) return v == -0.5 end)
  into("1.0", function(v) return math.type(v) == "float" end) into("1e3", function(v) return v == 1000 end)
  into("9223372036854775808", function(v) return math.type(v) == "float" end)
  into('"a\\u0041\\n\\/"', function(v) return v == "aA\n/" end) into('"\\ud83d\\ude42"', function(v) return v == "🙂" end) into('"\\u00e4\\u20ac"', function(v) return v == "ä€" end)
  into("[]", function(v) return type(v) == "table" and next(v) == nil end) into("{}", function(v) return type(v) == "table" and next(v) == nil end)
  into("[1, null, 3]", function(v) return v[1] == 1 and v[2] == nil and v[3] == 3 end)
  into('{"a": {"b": [1, {"c": "d"}]}, "a2": 1}', function(v) return v.a.b[2].c == "d" and v.a2 == 1 end)
  into('{"x": 1, "x": 2}', function(v) return v.x == 2 end)
  into("[" .. ("["):rep(60) .. ("]"):rep(60) .. "]", function(v) return type(v) == "table" end)
end)
T.case("broken text: nil and a reason with the place", function()
  broken("") broken("tru") broken("[1") broken("[1,]") broken("[1 2]") broken('{"a" 1}') broken("{a: 1}") broken('{"a": 1,}') broken('"open') broken('"a\nb"')
  broken('"\\x"') broken('"\\u12"') broken('"\\ud83d"') broken("1 2") broken("-") broken("nan") broken("'a'") broken(("["):rep(80) .. ("]"):rep(80))
  fails("no text", dec) fails("a table", dec, {})
end)
T.case("there and back", function()
  local v = {name = "x", list = {1, 2.5, "3", false}, deep = {deeper = {{k = "v"}}}, big = 2 ^ 53, neg = -1, s = ("ä"):rep(100)}
  local w = dec(enc(v))
  T.ok("the same", w.name == "x" and w.list[2] == 2.5 and w.list[4] == false and w.deep.deeper[1].k == "v" and w.big == 2 ^ 53 and math.type(w.big) == "float" and w.s == v.s)
end)
