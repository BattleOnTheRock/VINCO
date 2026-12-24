-- police.lua of Better Life over all names of people the game has (VINCO_ModelNames.tsv): who counts as police and who does not. The file
-- lies in two parts, because a part reads only its own folder: the copies must be the same, be used, and be allowed to be read.
-- Run: lua tests/police_names_test.lua <mods-builtin/scripts/better-life/parts> <VINCO_ModelNames.tsv>
local PARTS = {"hardcore", "traffic-law"}
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
local function read(path)
  local file = assert(io.open(path, "rb"))
  local text = file:read("a")
  file:close()
  return (text:gsub("\r\n", "\n"))
end

local first = read(arg[1] .. "/" .. PARTS[1] .. "/police.lua")
for _, part in ipairs(PARTS) do
  local folder = arg[1] .. "/" .. part .. "/"
  expect(read(folder .. "police.lua") == first, part .. ": its police.lua is the same as in " .. PARTS[1])
  expect(read(folder .. "main.lua"):find('vh.read_file("police.lua")', 1, true) ~= nil, part .. ": uses it")
  expect((read(folder .. "manifest.ini"):match("\npermissions[^\n]*") or ""):find("files", 1, true) ~= nil, part .. ": may read files")
end

-- Every name of a person that holds one of these letters is looked at: it is police, or it stands in the list of those who are not.
-- A new name of a later game version that fits neither fails here, so that somebody decides.
local LETTERS = {"polic", "cop", "swat", "deput", "sheriff", "tactical", "trooper", "marshal"}
local OTHERS = {
  "^s_[fm]_x_%l%l_policedispatch_%d+$",                        -- in the office, at the radio
  "^s_m_x_aa_coastguardtactical%l+_%d+$",                      -- the coast guard is not the police
  "^s_m_x_aa_securityguardgolfmarshal_%d+$", "^cs_fire_marshal$",
  "^ex_discopa_m_%d+$", "^m_air_scope_m_%d+$",                 -- the letters by chance
}
local WANTED = {"policeambient", "policebeach", "policebike", "policeboat", "policeairport", "policehelicopter", "policelighttactical", "policeairporttacticallight",
                "tacticallight", "tacticalheavy", "armoredswat", "lightarmoredswat", "mmcops", "copsc", "deputy", "dirtycop", "dirtycops"}
local isPolice, namedPolice = load(first, "=police")()({model_key = function(p) return p.key end, model_name = function(key) return key ~= 0 and "s_m_x_ca_policeambient_00" or nil end})
local people, police, kinds, open, wrong = 0, 0, {}, {}, {}
for line in read(arg[2]):gmatch("[^\n]+") do
  local name = line:match("^ped\t[^\t]*\t[^\t]*\t([^\t]+)")
  if name then
    people = people + 1
    local other, letters = false, false
    for _, pattern in ipairs(OTHERS) do other = other or name:find(pattern) ~= nil end
    for _, part in ipairs(LETTERS) do letters = letters or name:find(part, 1, true) ~= nil end
    if namedPolice(name) then
      police = police + 1
      for word in name:gmatch("[^_]+") do kinds[word] = true end
      if other or not letters then wrong[#wrong + 1] = name end
    elseif letters and not other then open[#open + 1] = name end
  end
end
expect(people > 2000, people .. " names of people read")
expect(police >= 80 and police <= 120, police .. " of them are police")
expect(#wrong == 0, "nobody else is taken for police: " .. table.concat(wrong, " "))
expect(#open == 0, "nobody is left out without a reason: " .. table.concat(open, " "))
for _, word in ipairs(WANTED) do expect(kinds[word], "the game has them and they count: " .. word) end
expect(isPolice({key = 5}) and isPolice({key = 5}), "a person by the model")
expect(isPolice({}) == false and isPolice({key = 0}) == false, "no model, or one without a name: no")

print(string.format("police_names_test: %s (%d checks, %d failed)", failed == 0 and "PASS" or "FAIL", checks, failed))
os.exit(failed == 0 and 0 or 1)
