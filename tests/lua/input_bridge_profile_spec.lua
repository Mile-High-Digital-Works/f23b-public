-- SPDX-License-Identifier: MIT
local runtime_root = os.getenv("F23B_RUNTIME_ROOT") or "Mods/aircraft"
_ = function(value) return value end
-- Prove the profile shim changes only the six inputs that need door-first
-- sequencing while preserving the complete installed Hornet profile surface.
local commands = dofile(
    (runtime_root .. "/F-23B-Player/Cockpit/ExteriorVisuals/BridgeCommands.lua"))
local bridge = dofile(
    (runtime_root .. "/F-23B-Player/Input/F-23B/bridge_profile.lua"))

local native = {
    STICK_TRIGGER_2ND_DETENT = 3002,
    STICK_WEAPON_RELEASE = 3003,
    STICK_WEAPON_SELECT_FWD = 3009,
    STICK_WEAPON_SELECT_AFT = 3010,
    STICK_WEAPON_SELECT_IN = 3011,
    STICK_WEAPON_SELECT_DOWN = 3012,
}
local expected = {
    [3002] = commands.TRIGGER_SECOND_DETENT,
    [3003] = commands.WEAPON_RELEASE,
    [3009] = commands.SELECT_SPARROW,
    [3010] = commands.SELECT_GUN,
    [3011] = commands.SELECT_AMRAAM,
    [3012] = commands.SELECT_SIDEWINDER,
}
local native_order = { 3002, 3009, 3010, 3011, 3012, 3003 }
local profile = { keyCommands = {
    { down = 3002, up = 3002, cockpit_device_id = 13, name = "trigger" },
    { down = 3009, up = 3009, cockpit_device_id = 13, name = "sparrow" },
    { down = 3010, up = 3010, cockpit_device_id = 13, name = "gun" },
    { down = 3011, up = 3011, cockpit_device_id = 13, name = "amraam" },
    { down = 3012, up = 3012, cockpit_device_id = 13, name = "sidewinder" },
    { down = 3003, up = 3003, cockpit_device_id = 13, value_down = 1, value_up = 0, combos = {{key="SPACE"}} },
    { down = 7777, up = 7778, cockpit_device_id = 99, name = "unrelated" },
} }

local result = bridge(profile, { HOTAS = 13 }, native, commands)
assert(#profile.keyCommands[6].combos == 1 and profile.keyCommands[6].combos[1].key == "SPACE",
    "bridge changed a default control assignment")
assert(result == profile, "bridge replaced the installed profile table")
for index = 1, 6 do
    local row = profile.keyCommands[index]
    assert(row.down == expected[native_order[index]],
        "required Hornet HOTAS row was not rewritten")
    assert(row.up == row.down, "rewritten release edge does not match press edge")
    assert(row.cockpit_device_id == nil,
        "rewritten row still bypasses the exterior sequencer")
end
local unrelated = profile.keyCommands[7]
assert(unrelated.down == 7777 and unrelated.up == 7778 and
        unrelated.cockpit_device_id == 99,
    "bridge modified an unrelated installed Hornet input row")

-- A renamed Hornet command or a missing row costs that one control, never the whole list.
local function hornet_rows()
    return { keyCommands = {
        { down = 3002, up = 3002, cockpit_device_id = 13 },
        { down = 3009, up = 3009, cockpit_device_id = 13 },
        { down = 3010, up = 3010, cockpit_device_id = 13 },
        { down = 3011, up = 3011, cockpit_device_id = 13 },
        { down = 3012, up = 3012, cockpit_device_id = 13 },
        { down = 3003, up = 3003, cockpit_device_id = 13 },
        { down = 7777, up = 7778, cockpit_device_id = 99 },
    } }
end
local lines = {}
log = { ERROR = 2, write = function(_, _, message) lines[#lines + 1] = message end }
local renamed = {}
for name, value in pairs(native) do renamed[name] = value end
renamed.STICK_WEAPON_SELECT_FWD = nil
local partial = bridge(hornet_rows(), { HOTAS = 13 }, renamed, commands)
assert(#partial.keyCommands == 7, "a renamed Hornet command dropped controls")
assert(partial.keyCommands[2].down == 3009 and partial.keyCommands[2].cockpit_device_id == 13,
    "the row of a renamed Hornet command was changed")
for _, index in ipairs({1, 3, 4, 5, 6}) do
    assert(partial.keyCommands[index].down == expected[native_order[index]],
        "a renamed Hornet command stopped the other rows")
end
assert(#lines == 1 and lines[1]:find("STICK_WEAPON_SELECT_FWD", 1, true), "renamed command not logged once")
lines = {}
local short = hornet_rows()
table.remove(short.keyCommands, 1)
short = bridge(short, { HOTAS = 13 }, native, commands)
assert(#short.keyCommands == 6 and short.keyCommands[5].down == commands.WEAPON_RELEASE,
    "a missing Hornet row stopped the other rows")
assert(#lines == 1 and lines[1]:find("STICK_TRIGGER_2ND_DETENT", 1, true), "missing row not logged once")
lines = {}
local untouched = hornet_rows()
assert(bridge(untouched, { HOTAS = 13 }, nil, commands) == untouched and untouched.keyCommands[1].down == 3002
    and #lines == 1, "missing Hornet command tables must leave the Hornet controls as they are")
log = nil
assert(#bridge(hornet_rows(), { HOTAS = 13 }, renamed, commands).keyCommands == 7,
    "the profile must load where no log is available")
assert(not pcall(bridge, nil, { HOTAS = 13 }, native, commands), "a missing profile cannot be returned")

-- Reproduce the DCS Input/Data.lua sandbox contract. external_profile's
-- second argument is what gives the installed profile its own valid `folder`;
-- a nested dofile cannot inherit an assignment from the caller's sandbox.
local real_dofile = dofile
local function exercise_wrapper(device_kind)
    local requested_path = nil
    local requested_folder = nil
    local hornet_folder = "./Mods/aircraft/FA-18C/Input/FA-18C/"
        .. device_kind .. "/"
    folder = (runtime_root .. "/F-23B-Player/Input/F-23B/")
        .. device_kind .. "/"
    external_profile = function(path, folder_new)
        requested_path = path
        requested_folder = folder_new
        return { keyCommands = {
            { down = 3002, up = 3002, cockpit_device_id = 13 },
            { down = 3009, up = 3009, cockpit_device_id = 13 },
            { down = 3010, up = 3010, cockpit_device_id = 13 },
            { down = 3011, up = 3011, cockpit_device_id = 13 },
            { down = 3012, up = 3012, cockpit_device_id = 13 },
            { down = 3003, up = 3003, cockpit_device_id = 13, value_down = 1, value_up = 0, combos = {{key="SPACE"}} },
    { down = 7777, up = 7778, cockpit_device_id = 99 },
        } }
    end
    dofile = function(path)
        if path == "./Mods/aircraft/FA-18C/Cockpit/Scripts/devices.lua" then
            devices = { HOTAS = 13 }
            return
        end
        if path == "./Mods/aircraft/FA-18C/Cockpit/Scripts/command_defs.lua" then
            hotas_commands = native
            return
        end
        return real_dofile(path)
    end
    -- Player control files belong to DCS. The profile must load without file access.
    local old_require, old_device, old_io, old_os = require, deviceName, io, os
    deviceName = "Fixture"
    require, io, os = nil, nil, nil
    local ok, wrapped = pcall(real_dofile, runtime_root .. "/F-23B-Player/Input/F-23B/"
        .. device_kind .. "/default.lua")
    require, deviceName, io, os = old_require, old_device, old_io, old_os
    dofile = real_dofile
    assert(ok, wrapped)
    assert(requested_path == hornet_folder .. "default.lua",
        device_kind .. " wrapper requested the wrong installed profile")
    assert(requested_folder == hornet_folder,
        device_kind .. " wrapper did not supply the installed profile folder")
    if device_kind == "keyboard" then
        local center = wrapped.keyCommands[8]
        assert(#wrapped.keyCommands == 8 and center.down == 9091 and center.value_down == 1
            and not center.combos and not center.up and not center.pressed
            and not center.cockpit_device_id, "expected one unbound flight recovery command")
    else
        assert(#wrapped.keyCommands == 7, "unexpected joystick command")
    end
    assert(wrapped.keyCommands[7].down == 7777,
        device_kind .. " wrapper dropped an unrelated Hornet control")
    for index = 1, 6 do
        assert(wrapped.keyCommands[index].down == expected[native_order[index]],
            device_kind .. " wrapper did not sequence a required weapon row")
    end
    local combos = wrapped.keyCommands[6].combos
    assert(#combos == 1 and combos[1].key == "SPACE", "wrapper changed default controls")
end

for _, kind in ipairs({"keyboard", "joystick"}) do
    exercise_wrapper(kind)
end
print("PASS: input overlay rewrites only trigger, weapon-release and A/A weapon-select rows")
print("PASS: a renamed or missing Hornet control leaves every other control in place")
print("PASS: keyboard and joystick wrappers preserve external Hornet profiles without file access")
