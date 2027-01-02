-- SPDX-License-Identifier: MIT
local runtime_root = os.getenv("F23B_RUNTIME_ROOT") or "Mods/aircraft"
-- Execute the F-23B aircraft-database registration the way entry.lua does.
--
-- A wrapper module used to load this file, which put it in a sandbox with
-- neither pcall nor rawget; registration threw, add_aircraft was never called,
-- and DCS reported "unit F-23B not found" with no usable slot. entry.lua now
-- loads the aircraft file directly, so this runs the same direct dofile and
-- asserts the record DCS actually receives.
local module_path = (runtime_root .. "/F-23B")

local function check(condition, message)
    if not condition then error(message, 2) end
end

local function near(a, b)
    return math.abs(a - b) < 1e-9
end

current_mod_path = module_path
_ = function(text) return text end
MODULATION_AM = 0
WSTYPE_PLACEHOLDER = {}
WOLALIGHT_STROBES = 1
WOLALIGHT_LANDING_LIGHTS = 2
WOLALIGHT_TAXI_LIGHTS = 3
WOLALIGHT_NAVLIGHTS = 4
WOLALIGHT_FORMATION_LIGHTS = 5
gun_mount = function(name, ammunition, opts)
    return { name = name, ammunition = ammunition, opts = opts }
end
pylon = function(...) return { ... } end
aircraft_task = function(task) return task end
verbose_to_dmg_properties = function() return {} end

local registered = {}
add_aircraft = function(aircraft)
    registered[#registered + 1] = aircraft
    return aircraft
end

-- Match the real sandbox. dcs.log proved BOTH of these are absent when DCS
-- loads the aircraft database: pcall killed the wrapper adapter, and rawget in
-- the world-light table killed F-23B.lua itself, each producing
-- "unit F-23B not found" and no slot. A spec that leaves them defined passes on
-- a tree DCS cannot load, which is exactly how both defects shipped.
pcall = nil
xpcall = nil
rawget = nil

local visual_config = dofile(module_path .. "/Entry/VisualConfig.lua")

-- Exactly what entry.lua does.
dofile(module_path .. "/F-23B.lua")

check(#registered == 1, "expected exactly one registered aircraft, got " .. #registered)
local aircraft = registered[1]
check(aircraft.Name == "F-23B", "wrong aircraft registered: " .. tostring(aircraft.Name))

check(aircraft.RCS == 0.00001, "registered RCS differs from the project-defined value")
local light_contract = {
    [WOLALIGHT_STROBES] = {193}, [WOLALIGHT_LANDING_LIGHTS] = {210},
    [WOLALIGHT_TAXI_LIGHTS] = {210}, [WOLALIGHT_NAVLIGHTS] = {190, 191, 192},
    [WOLALIGHT_FORMATION_LIGHTS] = {88},
}
check(aircraft.lights_data.typename == "collection", "missing native light collection")
for group, arguments in pairs(light_contract) do
    local collection = aircraft.lights_data.lights[group]
    check(collection and collection.typename == "collection", "missing light group")
    check(#collection.lights == #arguments, "duplicate or missing light controller")
    for i, argument in ipairs(arguments) do
        local light = collection.lights[i]
        check(light.argument == argument, "incorrect native light channel")
        check(light.typename == (group == WOLALIGHT_STROBES and "argnatostrobelight" or "argumentlight"),
            "exterior light must control exported model lights")
        check(light.position == nil and light.controller == nil, "obsolete fixed light remains")
        if group == WOLALIGHT_STROBES then check(light.period == 1.2, "incorrect native strobe period") end
    end
end

local canopy = aircraft.mechanimations.Door0
check(canopy[1].Sequence[1].C[1][2] == 38 and near(canopy[1].Sequence[1].C[1][4], 0.9), "canopy does not open")
check(canopy[2].Sequence[1].C[1][2] == 38 and near(canopy[2].Sequence[1].C[1][4], 0), "canopy does not close")
check(canopy[3].Transition[2] == "Bailout", "canopy has no ejection step")
check(aircraft.mechanimations.BombBay, "bay sequence missing")

local cold = aircraft.ColdStartDefaultControls
for _, argument in ipairs({15, 16, 17, 18}) do check(cold[argument] == 0, "parked V-tail is not centered") end
check(cold[11] == cold[12] and cold[11] == -0.5 * cold[9], "parked flaperons do not match full flap")
print("OFFLINE PASS: registered project RCS and complete Hornet model-light contract")

check(#aircraft.panelRadio == 2, "both cockpit radios need Mission Editor presets")
for index, radio in ipairs(aircraft.panelRadio) do
    check(#radio.channels == 20, "each radio needs 20 presets")
    check(radio.channels[1].default == aircraft.HumanRadio.frequency,
        "channel 1 must match the default group frequency")
    check((radio.channels[1].connect == true) == (index == 1),
        "only COMM 1 channel 1 follows the group frequency")
    for number, channel in ipairs(radio.channels) do
        local in_range = false
        for _, band in ipairs(radio.range) do
            in_range = in_range or (channel.default >= band.min and channel.default <= band.max)
        end
        check(in_range, "preset outside the radio range: " .. number)
        check(channel.name == "Channel " .. number, "wrong preset name")
    end
end
local properties = {}
for _, property in ipairs(aircraft.AddPropAircraft) do properties[property.id] = property end
local function datalink_callsign(callsign)
    local unit = { callsign = callsign, unitId = 1 }
    return properties.VoiceCallsignLabel.getDefault(unit) .. " "
        .. properties.VoiceCallsignNumber.getDefault(unit)
end
check(datalink_callsign({ 1, 1, 1, name = "Enfield11" }) == "ED 11", "wrong callsign for Enfield 1-1")
check(datalink_callsign({ 1, 2, 3, name = "Springfield23" }) == "SD 23", "wrong callsign for Springfield 2-3")
check(datalink_callsign(104) == "FT 14", "wrong numeric callsign")
check(datalink_callsign({ name = "Enfield" }) == "ED 11", "callsign without a number needs a default")
check(datalink_callsign(nil) == "FT 11", "missing callsign needs a default")
print("OFFLINE PASS: radio presets and datalink callsigns")

local nozzles = aircraft.engines_nozzles
check(type(nozzles) == "table", "engines_nozzles missing from the registered record")
check(type(nozzles[1]) == "table" and type(nozzles[2]) == "table", "F-23B must register two nozzles")

local effects = visual_config.engine_effects
check(effects.profile == "F23B_LICENSED_ENGINE_NATIVE_EFFECTS",
    "runtime did not select the purchased-engine native effects profile")
for index = 1, 2 do
    local nozzle = nozzles[index]
    local label = "nozzle " .. index .. ": "
    check(nozzle.afterburner_effect_texture == "afterburner_f-18c", label .. "does not use the installed Hornet volume texture")
    check(near(nozzle.diameter, 0.5106), label .. "does not use the September 4 plume diameter")
    check(near(nozzle.elevation, -1.5), label .. "does not use the Hornet elevation")
    check(near(nozzle.exhaust_length_ab, 2.67), label .. "must retain the September 4 plume length")
    check(near(nozzle.pos[1], -6.90), label .. "plume must start at the new nozzle exit")
    check(near(nozzle.exhaust_length_ab_K, 0.707), label .. "does not use the September 4 AB gain")
    check(near(nozzle.smokiness_level, 0.05), label .. "does not use the Hornet smoke level")
    check(nozzle.afterburner_circles_count == nil,
        label .. "must use the default native shock rings")
    check(type(nozzle.afterburner_light_color) == "table"
        and near(nozzle.afterburner_light_color[1], 0.18)
        and near(nozzle.afterburner_light_color[2], 0.07)
        and near(nozzle.afterburner_light_color[3], 0.02),
        label .. "must use the accepted dim orange light that does not flood the airframe")
    check(near(nozzle.pos[1], effects.origins[index][1]), label .. "origin x not applied")
    check(near(nozzle.pos[2], effects.origins[index][2]), label .. "origin y not applied")
    check(near(nozzle.pos[3], effects.origins[index][3]), label .. "origin z not applied")
end
check(aircraft.SFM_Data.engine.type == "TurboFan",
    "SFM engine type must be TurboFan so DCS treats the stack as a turbofan")

-- Check registration structure on every machine. Compare numerical values
-- with the installed reference when it is available.
local engine_table = aircraft.SFM_Data.engine.table_data
check(type(engine_table) == "table" and #engine_table == 17,
    "AI engine table must contain 17 rows")
local previous_mach = -1
for i, row in ipairs(engine_table) do
    check(type(row) == "table" and #row == 3, "invalid AI engine row " .. i)
    for column = 1, 3 do
        local value = row[column]
        check(type(value) == "number" and value == value
            and value > -math.huge and value < math.huge,
            "non-finite AI engine value at row " .. i)
    end
    check(row[1] >= 0 and row[1] > previous_mach,
        "AI Mach nodes must be nonnegative and strictly increasing")
    check(row[2] >= 0 and row[3] > row[2],
        "AI thrust must be nonnegative with greater afterburner thrust at row " .. i)
    previous_mach = row[1]
end
print("[PASS] AI: engine table structure and thrust bounds")

local reference_path = (os.getenv("DCS_ROOT") or "D:/Eagle Dynamics/DCS World")
    .. "/CoreMods/aircraft/FA-18C/FA-18C_hornet.lua"
local reference_file = io.open(reference_path, "rb")
if reference_file then
    local source = reference_file:read("*a"); reference_file:close()
    local block = assert(source:match("SFM_Data%s*=%s*{.-engine%s*=%s*{.-table_data%s*=%s*(%b{})"),
        "installed reference engine table not found")
    local reference_engine = assert((loadstring or load)("return " .. block))()
    check(#engine_table == #reference_engine, "AI engine table row count changed")
    for i, reference in ipairs(reference_engine) do
        local row = engine_table[i]
        local b = math.max(0, math.min(1, (reference[1] - 1.3) / 0.7))
        local s = b*b*(3 - 2*b)
        local dry_gain = 2 + (1.5506798378948843 - 2) * s^3
        check(row[1] == reference[1], "AI Mach node differs from reference row " .. i)
        check(near(row[2], reference[2] * dry_gain), "AI dry multiplier differs at row " .. i)
        check(row[3] == reference[3] * 2, "AI afterburner multiplier differs at row " .. i)
    end
    print("[PASS] AI: numerical comparison with installed reference")
else
    print("[SKIP] AI: numerical comparison requires an installed reference")
end
check(aircraft.thrust_sum_max == 24000 and aircraft.thrust_sum_ab == 39160,
    "AI static thrust totals differ from the selected multipliers")
check(aircraft.Mach_max == 2.47 and aircraft.V_max_h == 732,
    "AI declared high-altitude speed differs from the project target")
print("[PASS] AI: static thrust and high-altitude speed declarations")

local left = nozzles[1]
local right = nozzles[2]
check(near(left.pos[1], right.pos[1])
    and math.abs(left.pos[2] - right.pos[2]) < 0.000001,
    "left and right nozzle X/Y must remain symmetric within measured tolerance")
check(left.pos[3] < 0 and right.pos[3] > 0
    and math.abs(math.abs(left.pos[3]) - math.abs(right.pos[3])) < 0.01,
    "left and right nozzle Z must follow their measured aperture centres")

local expected_launch_methods = { [1] = 0, [2] = 1, [3] = 1, [4] = 1, [6] = 1, [7] = 1, [9] = 0 }
for _, station in ipairs({ 1, 2, 3, 4, 6, 7, 9 }) do
    local pylon_record = aircraft.Pylons[station]
    check(type(pylon_record) == "table" and pylon_record[1] == station,
        "live bay station " .. station .. " is missing")
    check(pylon_record[2] == expected_launch_methods[station],
        "live bay station " .. station .. " lost its accepted rail/ejector method")
end
local gun_effect = aircraft.Guns[1].opts.effects[1]
check(gun_effect.name == "FireEffect" and gun_effect.arg == 350,
    "the native Hornet muzzle effect must remain on argument 350")
check(near(gun_effect.duration, 0.02),
    "the native Hornet muzzle effect must remain a brief 0.02-second pulse")

print("[PASS] plume: native axial/circle/light effects registered on both outlets")
print("[PASS] bay: Sidewinders use rails and AMRAAMs use ejectors; arg 350 remains a brief muzzle effect")
print("[PASS] F-23B registers through the direct entry.lua load path")
