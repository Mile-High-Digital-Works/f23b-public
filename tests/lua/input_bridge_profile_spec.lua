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

local release_diff = { ["d3003pnilu3003cd13vd1vpnilvu0"] = {
    removed = {{key="SPACE"}}, added = {{key="JOY_BTN2"}}
} }
local result = bridge(profile, { HOTAS = 13 }, native, commands, release_diff)
assert(#profile.keyCommands[6].combos == 1 and profile.keyCommands[6].combos[1].key == "JOY_BTN2",
    "existing native release assignment was lost or a new binding was added")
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

-- A release binding saved under the native Hornet hash must survive a DCS save of the
-- controls. DCS saves only differences from this profile, keyed by the rewritten hash
-- (Scripts/Input/Data.lua saveDeviceProfile), so the binding is moved once into the
-- saved input file. The profile itself must not carry it, or DCS saves nothing for it.
local OLD, NEW = "d3003pnilu3003cd13vd1vpnilvu0", "d13006pnilu13006cdnilvd1vpnilvu0"
local function fresh_profile()
    return { keyCommands = {
        { down = 3002, up = 3002, cockpit_device_id = 13 },
        { down = 3009, up = 3009, cockpit_device_id = 13 },
        { down = 3010, up = 3010, cockpit_device_id = 13 },
        { down = 3011, up = 3011, cockpit_device_id = 13 },
        { down = 3012, up = 3012, cockpit_device_id = 13 },
        { down = 3003, up = 3003, cockpit_device_id = 13, value_down = 1, value_up = 0,
          name = "Weapon Release Button", combos = {{key="SPACE"}} },
    } }
end
local function load_diff(path)
    local f = assert(loadfile(path)); setfenv(f, {}); return f()
end
local function read_bytes(path)
    local f = io.open(path, "rb"); if not f then return nil end
    local s = f:read("*a"); f:close(); return s
end
local tmp = (os.getenv("TEMP") or os.getenv("TMPDIR") or "/tmp") .. "/f23b-input-spec-"
    .. tostring(os.time()) .. "-" .. tostring(math.random(1, 1e6))
local diff_path = tmp .. ".diff.lua"
local original_text = [[
local diff = {
	["axisDiffs"] = {
		["a2003cdnil"] = {
			["added"] = { [1] = { ["key"] = "JOY_SLIDER1", ["filter"] = { ["curvature"] = { [1] = 0.123456789012345 }, ["deadzone"] = 0.05 } } },
			["name"] = "Rudder",
		},
	},
	["keyDiffs"] = {
		["]] .. OLD .. [["] = {
			["added"] = { [1] = { ["key"] = "JOY_BTN2" } },
			["removed"] = { [1] = { ["key"] = "SPACE" } },
			["name"] = "Weapon Release Button",
		},
		["d74pnilu75cdnilvdnilvpnilvunil"] = {
			["added"] = { [1] = { ["key"] = "JOY_BTN2" } },
			["name"] = "Wheel Brake - ON/OFF",
		},
		["d13002pnilu13002cdnilvd1vpnilvu0"] = {
			["added"] = { [1] = { ["key"] = "JOY_BTN_POV1_U", ["reformers"] = { [1] = "JOY_BTN10" } } },
			["name"] = "Select Sidewinder",
		},
	},
}
return diff
]]
local f = assert(io.open(diff_path, "wb")); f:write(original_text); f:close()
local saved = load_diff(diff_path)
local migrated = bridge(fresh_profile(), { HOTAS = 13 }, native, commands, saved.keyDiffs,
    { path = diff_path, diff = saved })
local release = migrated.keyCommands[6]
assert(#release.combos == 1 and release.combos[1].key == "SPACE",
    "the saved release binding was placed in the profile; a DCS save of the controls would drop it")
local after = load_diff(diff_path)
local moved = after.keyDiffs[NEW]
assert(moved and moved.added[1].key == "JOY_BTN2" and moved.removed[1].key == "SPACE",
    "the saved release binding was not moved to the F-23B command")
assert(after.keyDiffs[OLD] and after.keyDiffs["d74pnilu75cdnilvdnilvpnilvunil"].added[1].key == "JOY_BTN2",
    "the migration removed an existing saved binding")
assert(after.keyDiffs["d13002pnilu13002cdnilvd1vpnilvu0"].added[1].reformers[1] == "JOY_BTN10",
    "the migration changed a saved modifier")
assert(after.axisDiffs["a2003cdnil"].added[1].filter.curvature[1] == 0.123456789012345
    and after.axisDiffs["a2003cdnil"].added[1].filter.deadzone == 0.05,
    "the migration changed a saved axis setting")
assert(read_bytes(diff_path .. ".f23b-before-input-migration") == original_text,
    "the original control file was not backed up")
-- The next load finds the moved entry: nothing is written and the profile stays clean.
local migrated_text = read_bytes(diff_path)
local again = load_diff(diff_path)
local second = bridge(fresh_profile(), { HOTAS = 13 }, native, commands, again.keyDiffs,
    { path = diff_path, diff = again })
assert(read_bytes(diff_path) == migrated_text, "a second load rewrote the control file")
assert(#second.keyCommands[6].combos == 1 and second.keyCommands[6].combos[1].key == "SPACE",
    "a second load placed the saved binding in the profile")
local first = diff_path .. ".f23b-before-input-migration"
local current = diff_path .. ".f23b-current-input-migration"
local stage = diff_path .. ".f23b-input.tmp"
local revision = original_text:gsub("JOY_BTN2", "JOY_BTN4")
local function reset()
    local file = assert(io.open(diff_path, "wb"))
    assert(file:write(revision))
    assert(file:close())
    return load_diff(diff_path)
end

-- Simulate failures only for the temporary control file.
for _, fault in ipairs({"serialize", "write", "close", "short", "rename", "rollback", "unavailable", "stale"}) do
    local data = reset()
    local open, rename, format = io.open, os.rename, string.format
    if fault == "serialize" then
        string.format = function() error("serialization failed") end
    elseif fault == "rename" or fault == "rollback" then
        os.rename = function(from, to)
            if (from == stage or fault == "rollback") and to == diff_path then return nil, "locked" end
            return rename(from, to)
        end
    elseif fault == "unavailable" then
        os.rename = nil
    elseif fault == "stale" then
        data.axisDiffs = {}
    else
        io.open = function(path, mode)
            local file = open(path, mode)
            if path ~= stage or mode ~= "wb" then return file end
            return {
                write = function(_, bytes)
                    if fault == "write" then return nil, "disk full" end
                    return file:write(fault == "short" and bytes:sub(1, 8) or bytes)
                end,
                close = function()
                    local closed = file:close()
                    if fault == "close" then return nil, "flush failed" end
                    return closed
                end,
            }
        end
    end
    local session = bridge(fresh_profile(), { HOTAS = 13 }, native, commands, data.keyDiffs,
        { path = diff_path, diff = data })
    io.open, os.rename, string.format = open, rename, format
    local combos = session.keyCommands[6].combos
    assert(read_bytes(diff_path) == revision, fault .. " damaged the live file")
    assert(read_bytes(first) == original_text, fault .. " changed the first backup")
    assert(not read_bytes(stage), fault .. " left the staged file")
    assert(#combos == 1 and combos[1].key == "JOY_BTN4", fault .. " lost the session binding")
end
local updated = reset()
bridge(fresh_profile(), { HOTAS = 13 }, native, commands, updated.keyDiffs,
    { path = diff_path, diff = updated })
assert(load_diff(diff_path).keyDiffs[NEW].added[1].key == "JOY_BTN4")
assert(read_bytes(first) == original_text and read_bytes(current) == revision)
os.remove(diff_path); os.remove(first); os.remove(current)
-- A file that cannot be written keeps the binding for this session, without an error.
local blocked = bridge(fresh_profile(), { HOTAS = 13 }, native, commands, release_diff,
    { path = tmp .. "-missing-folder/none.diff.lua", diff = { keyDiffs = release_diff } })
assert(#blocked.keyCommands[6].combos == 1 and blocked.keyCommands[6].combos[1].key == "JOY_BTN2",
    "an unwritable control file lost the saved release binding for this session")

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
    local ok, wrapped = pcall(real_dofile,
        (runtime_root .. "/F-23B-Player/Input/F-23B/") .. device_kind
            .. "/default.lua")
    dofile = real_dofile
    assert(ok, wrapped)
    assert(requested_path == hornet_folder .. "default.lua",
        device_kind .. " wrapper requested the wrong installed profile")
    assert(requested_folder == hornet_folder,
        device_kind .. " wrapper did not supply the installed profile folder")
    assert(#wrapped.keyCommands == 7 and wrapped.keyCommands[7].down == 7777,
        device_kind .. " wrapper dropped an unrelated Hornet control")
    for index = 1, 6 do
        assert(wrapped.keyCommands[index].down == expected[native_order[index]],
            device_kind .. " wrapper did not sequence a required weapon row")
    end
end

exercise_wrapper("keyboard")
exercise_wrapper("joystick")
print("PASS: input overlay rewrites only trigger, weapon-release and A/A weapon-select rows")
print("PASS: a release binding saved under the Hornet command moves once to the F-23B command, with a backup")
print("PASS: keyboard and joystick wrappers preserve external Hornet profiles")
