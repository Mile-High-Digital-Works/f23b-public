-- SPDX-License-Identifier: MIT
local runtime_root = os.getenv("F23B_RUNTIME_ROOT") or "Mods/aircraft"
-- Execute the production door-first Hornet trigger sequencer in a minimal DCS
-- device sandbox. This proves ordering and routing, not DCS runtime pixels.
local adapter_path =
    (runtime_root .. "/F-23B-Player/Cockpit/ExteriorVisuals/ExteriorVisualAdapter.lua")
local bridge_path =
    (runtime_root .. "/F-23B-Player/Cockpit/ExteriorVisuals/BridgeCommands.lua")

local MAIN_BAY = 1009
local GUN_DOOR = 1010
local LEFT_NOZZLE = 1011
local RIGHT_NOZZLE = 1012
local IR_CARRIER = 1013
local GUN_EFFECT = 350
local commands = dofile(bridge_path)

local native_mode = { [47]=0, [48]=0 }
local mode_read_failure = false
local cockpit_device
local hornet_device
local aircraft
local output
local writes
local listened
local forwarded
local logs
local player_messages = {}
print_message_to_user = function(message) player_messages[#player_messages+1] = message end
local hud_text
local activity
local requested_device
local clickable_return_value
local radar_target, radar_side
local radar_cue_requested
local params
local radar_failure
local radar_status, alias_status = 1, 1
local ranking_scope
local original_loadlib = package.loadlib
package.loadlib = function()
    return function() return function(enabled, cue_ir)
        ranking_scope = enabled
        radar_cue_requested = cue_ir
        if radar_failure then error("radar callback failed") end
        local result = {radar_status, radar_target, radar_side, 0, 0.2, -0.1,
            radar_side == 2 and cue_ir and 1 or 0}
        result[10] = alias_status
        return unpack(result, 1, 18)
    end end
end
local mock_loadlib = package.loadlib

local function check(condition, message)
    if not condition then error(message, 2) end
end

local function near(actual, expected, tolerance)
    return math.abs(actual - expected) <= (tolerance or 1e-6)
end

local function value(argument)
    return output[argument] or 0.0
end

local function record(name, item)
    return "-----------------------------------------\n"
        .. name .. "\n" .. tostring(item or "") .. "\n"
end

local function missile_hud(weapon, count)
    return record("AA_Weapon_type", weapon)
        .. record("AA_Weapon_count", count)
end

local function gun_hud(rounds)
    return record("GUN_AA_label", "GUN")
        .. record("GUN_AA_Round_Data", rounds)
end

local function logged(fragment)
    for _, message in ipairs(logs) do
        if string.find(message, fragment, 1, true) then return true end
    end
    return false
end

local function forwarded_count(command, command_value)
    local count = 0
    for _, call in ipairs(forwarded) do
        if call.command == command and call.value == command_value then
            count = count + 1
        end
    end
    return count
end

function GetSelf()
    return cockpit_device
end

function GetDevice(id)
    if id == 0 then return {update_arguments=function() end, get_argument_value=function(_, a)
        if mode_read_failure then error("master mode read failed") end
        return native_mode[a]
    end} end
    requested_device = id
    return hornet_device
end

function get_param_handle(name)
    params[name] = params[name] or {value = 0}
    return {
        get = function() return params[name].value end,
        set = function(_, value) params[name].value = value end,
    }
end

function make_default_activity(seconds)
    activity = seconds
end

-- The real cockpit: display 1 is the HUD. The HARM format with its station text is on a DDI or the AMPCD.
local display_text = {}
local display_reads = 0
function list_indication(id)
    display_reads = display_reads + 1
    if id ~= nil and id ~= 1 then return display_text[id] or "" end
    return hud_text
end

function get_aircraft_draw_argument_value(argument)
    return aircraft[argument] or 0.0
end

function set_aircraft_draw_argument_value(argument, argument_value)
    output[argument] = argument_value
    aircraft[argument] = argument_value
    writes[#writes + 1] = { argument = argument, value = argument_value }
end

log = {
    INFO = 1, ERROR = 2,
    write = function(_, _, message) logs[#logs + 1] = tostring(message) end,
}

LockOn_Options = {
    script_path = (runtime_root .. "/F-23B-Player/Cockpit/ExteriorVisuals/"),
}

local allowed_writes = {
    [MAIN_BAY] = true,
    [GUN_DOOR] = true,
    [LEFT_NOZZLE] = true,
    [RIGHT_NOZZLE] = true,
    [IR_CARRIER] = true,
    [1021] = true,
    [1018] = true, [1019] = true, [1020] = true,
}

local function check_writes(context)
    for _, write in ipairs(writes) do
        check(allowed_writes[write.argument],
            context .. ": non-presentation write " .. tostring(write.argument))
        check(write.value >= 0.0 and write.value <= 1.0,
            context .. ": unclamped presentation write")
    end
end

local function fresh_adapter(initial_hud, action_return_value, initial_carrier)
    native_mode = {[47]=1, [48]=0, [135]=1}
    mode_read_failure = false
    player_messages = {}
    params = {WS_IR_MISSILE_LOCK={value=1}}
    radar_target, radar_side = 754, 2
    radar_failure = false
    aircraft = { [89] = 0.0, [90] = 0.0, [1022] = 1.0, [IR_CARRIER] = initial_carrier or 0.0 }
    output = {}
    writes = {}
    listened = {}
    forwarded = {}
    logs = {}
    hud_text = initial_hud or record("UNRELATED", "")
    display_text = {}
    activity = nil
    requested_device = nil
    clickable_return_value = action_return_value
    if clickable_return_value == nil then clickable_return_value = true end
    cockpit_device = {}
    function cockpit_device:listen_command(command)
        listened[#listened + 1] = command
    end
    hornet_device = {}
    function hornet_device:performClickableAction(command, command_value, animated)
        forwarded[#forwarded + 1] = {
            command = command, value = command_value, animated = animated,
            main_bay = value(MAIN_BAY), gun_door = value(GUN_DOOR),
            ir_carrier = (1.0 - value(IR_CARRIER)),
            harm3 = value(1018), harm2 = value(1019), harm7 = value(1020),
        }
        return clickable_return_value
    end
    SetCommand = nil
    dofile(adapter_path)
    if initial_carrier ~= nil then
        check(near(aircraft[IR_CARRIER], 0.0), "player device load must restore the original IR carrier pose before post_initialize")
    end
    check(near(activity, 0.01), "adapter update rate drifted")
    check(#listened == 6, "adapter must own exactly six bridge commands")
    check(type(SetCommand) == "function", "adapter command handler missing")
    post_initialize()
    check(requested_device == 13, "adapter did not acquire Hornet HOTAS device 13")
    check(near(value(MAIN_BAY), 0.0), "main bay did not initialize closed")
    check(near(value(GUN_DOOR), 0.0), "gun door did not initialize closed")
end

local function advance(count)
    for _ = 1, count do update() end
end

local function reach(argument, target, limit, context)
    for _ = 1, limit do
        update()
        if near(value(argument), target) then return end
    end
    error(context .. ": argument " .. argument .. " did not reach " .. target, 2)
end

-- These regressions exercise the production adapter through its existing device sandbox.
local regression_failures = {}
local function regression(name, body)
    local ok, why = pcall(body)
    print((ok and "PASS: " or "FAIL: ") .. name .. (ok and "" or (": " .. tostring(why))))
    if not ok then regression_failures[#regression_failures+1] = name end
    package.loadlib = mock_loadlib
end
local function forwarding_errors()
    local count = 0
    for _, line in ipairs(logs) do if line:find("forwarding failed", 1, true) then count = count+1 end end
    return count
end
regression("a completed radar shot writes no log line and no popup", function()
    fresh_adapter(missile_hud("120B", 3))
    SetCommand(commands.SELECT_AMRAAM, 1)
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1); SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
    advance(200)
    check(forwarded_count(3002, 1) == 1 and forwarded_count(3002, 0) == 1 and near(value(MAIN_BAY), 0),
        "radar shot did not complete")
    check(#logs == 0 and #player_messages == 0, "normal shot wrote a log line or a popup")
end)
for _, invalid in ipairs({
    {name="read exception", failure=true, mode={[47]=1,[48]=0}},
    {name="missing argument", mode={[47]=1}},
    {name="non-number", mode={[47]="invalid",[48]=0}},
    {name="NaN", mode={[47]=0/0,[48]=0}},
    {name="positive infinity", mode={[47]=math.huge,[48]=0}},
    {name="negative infinity", mode={[47]=1,[48]=-math.huge}},
}) do
    regression("invalid master mode inhibits identified radar missile: " .. invalid.name, function()
        fresh_adapter(missile_hud("120B", 3)); SetCommand(commands.SELECT_AMRAAM, 1)
        native_mode = invalid.mode; mode_read_failure = invalid.failure
        radar_target, radar_side = 754, 2
        SetCommand(commands.TRIGGER_SECOND_DETENT, 1); advance(160)
        check(forwarded_count(3002, 1) == 0 and ranking_scope == false, "invalid mode authorized radar consent/ranking")
        check(#player_messages == 0, "invalid-mode inhibition displayed a custom popup")
    end)
end
regression("invalid mode leaves independent IR and gun behavior intact", function()
    for _, selection in ipairs({commands.SELECT_SIDEWINDER, commands.SELECT_GUN}) do
        fresh_adapter(missile_hud("9X", 2)); SetCommand(selection, 1)
        mode_read_failure = true; radar_target, radar_side = 720, 1
        SetCommand(commands.TRIGGER_SECOND_DETENT, 1); advance(40)
        check(forwarded_count(3002, 1) == 1, "invalid mode blocked IR or gun")
    end
end)
regression("pending trigger-up retries across weapon changes before another down", function()
    fresh_adapter(missile_hud("120B", 3)); SetCommand(commands.SELECT_AMRAAM, 1)
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1); advance(25)
    check(forwarded_count(3002, 1) == 1, "initial consent missing")
    local native_action = hornet_device.performClickableAction
    local refuse_up, up_attempts = true, 0
    hornet_device.performClickableAction = function(self, command, v, animated)
        if command == 3002 and v == 0 then
            up_attempts = up_attempts+1
            if refuse_up then error("injected up failure " .. up_attempts) end
        end
        return native_action(self, command, v, animated)
    end
    SetCommand(commands.SELECT_SIDEWINDER, 1); advance(100)
    check(up_attempts > 1, "held trigger prevented release retry after selection change")
    check(forwarded_count(3002, 1) == 1 and forwarded_count(3002, 0) == 0, "failed release invented a completed edge")
    SetCommand(commands.TRIGGER_SECOND_DETENT, 0); SetCommand(commands.TRIGGER_SECOND_DETENT, 1); advance(30)
    check(forwarded_count(3002, 1) == 1, "new consent preceded pending trigger-up")
    check(forwarding_errors() == 1, "repeated HOTAS release failures flooded the log")
    refuse_up = false; advance(160)
    local edges = {}
    for _, call in ipairs(forwarded) do if call.command == 3002 then edges[#edges+1] = call.value end end
    check(#edges >= 3 and edges[1] == 1 and edges[2] == 0 and edges[3] == 1, "recovered consent edge ordering changed")
    check(#player_messages == 0, "HOTAS failure displayed a custom popup")
end)
regression("radar cancellation release retries after target becomes hostile", function()
    fresh_adapter(missile_hud("120B", 3)); SetCommand(commands.SELECT_AMRAAM, 1)
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1); advance(25)
    local native_action = hornet_device.performClickableAction
    local failures_left = 1
    hornet_device.performClickableAction = function(self, command, v, animated)
        if command == 3002 and v == 0 and failures_left > 0 then failures_left = failures_left-1; error("cancel release failure") end
        return native_action(self, command, v, animated)
    end
    radar_side = 1; update(); radar_side = 2; advance(3)
    check(forwarded_count(3002, 0) == 1 and forwarded_count(3002, 1) == 1,
        "target change erased a pending release or generated another consent")
end)
regression("HOTAS down retries are deduplicated and recover normally", function()
    fresh_adapter(missile_hud("9X", 2)); SetCommand(commands.SELECT_SIDEWINDER, 1)
    local native_action = hornet_device.performClickableAction
    local refuse_down, attempts = true, 0
    hornet_device.performClickableAction = function(self, command, v, animated)
        if command == 3002 and v == 1 then attempts = attempts+1; if refuse_down then error("injected down failure " .. attempts) end end
        return native_action(self, command, v, animated)
    end
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1); advance(70)
    check(attempts > 1 and forwarded_count(3002, 1) == 0, "failed down was not retried correctly")
    check(forwarding_errors() == 1, "repeated HOTAS down failures flooded the log")
    refuse_down = false; advance(90)
    check(forwarded_count(3002, 1) == 1 and forwarded_count(3002, 0) == 1, "HOTAS recovery changed pulse completion")
    check(#player_messages == 0, "HOTAS error displayed a custom popup")
end)
check(#regression_failures == 0, table.concat(regression_failures, "; "))
package.loadlib = mock_loadlib

-- A livery can start both aircraft at the stowed pose. Restore the player
-- initialization pose before post_initialize, while leaving AI livery handling alone.
fresh_adapter(missile_hud("9X", 2), true, 1.0)
check(near(value(IR_CARRIER), 1.0), "player post_initialize did not restore the stowed pose")
print("PASS: player initialization preserves original carrier pose with stowed livery")

-- AMRAAM selection is forwarded immediately. A short trigger tap queues one
-- Hornet trigger pulse, but only after the 0.20-second main-bay travel.
fresh_adapter(missile_hud("9X", 2))
SetCommand(commands.SELECT_AMRAAM, 1.0)
SetCommand(commands.SELECT_AMRAAM, 0.0)
check(forwarded_count(3011, 1.0) == 1
        and forwarded_count(3011, 0.0) == 1,
    "AMRAAM selection was not forwarded unchanged")
SetCommand(commands.TRIGGER_SECOND_DETENT, 1.0)
SetCommand(commands.TRIGGER_SECOND_DETENT, 0.0)
advance(19)
check(forwarded_count(3002, 1.0) == 0,
    "missile trigger escaped before the bay reached open")
update()
check(near(value(MAIN_BAY), 1.0), "main bay did not open in 0.20 seconds")
check(forwarded_count(3002, 1.0) == 1,
    "queued missile trigger was not forwarded at locked-open")
check(near(forwarded[#forwarded].main_bay, 1.0),
    "missile trigger callback did not observe the fully published main bay")
advance(125)
check(forwarded_count(3002, 0.0) == 1,
    "short missile tap did not receive a bounded release edge")
advance(20)
check(near(value(MAIN_BAY), 1.0),
    "main bay did not remain open through the post-trigger hold")
reach(MAIN_BAY, 0.0, 30, "main bay close")
check(near(value(GUN_DOOR), 0.0), "missile route cross-opened gun door")

-- A stale 9X HUD cannot override an authoritative gun-selection command.
-- Immediate gun selection + trigger must also publish its pose at the call.
fresh_adapter(missile_hud("9X", 2))
SetCommand(commands.SELECT_GUN, 1.0)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1.0)
advance(7)
check(forwarded_count(3002, 1.0) == 0, "gun trigger escaped before door travel")
update()
check(near(forwarded[#forwarded].gun_door, 1.0),
    "gun trigger callback did not observe the fully published gun door")
SetCommand(commands.TRIGGER_SECOND_DETENT, 0.0)

-- Gun selection pre-opens the archive-proven panel before the trigger is sent.
fresh_adapter(missile_hud("9X", 2))
SetCommand(commands.SELECT_GUN, 1.0)
SetCommand(commands.SELECT_GUN, 0.0)
advance(7)
check(forwarded_count(3002, 1.0) == 0,
    "selection alone fired the gun")
update()
check(near(value(GUN_DOOR), 1.0), "gun door did not pre-open in 0.08 seconds")
advance(30)
check(near(value(GUN_DOOR), 1.0), "stale missile HUD closed selected gun door")
SetCommand(commands.TRIGGER_SECOND_DETENT, 1.0)
update()
check(forwarded_count(3002, 1.0) == 1,
    "gun trigger was not forwarded behind an open gun door")
SetCommand(commands.TRIGGER_SECOND_DETENT, 0.0)
check(forwarded_count(3002, 0.0) == 1,
    "gun trigger release was not forwarded")
check(near(value(MAIN_BAY), 0.0), "gun route cross-opened main bay")

-- Live DCS executes performClickableAction but returns false. That return is
-- not an acknowledgement. It must produce exactly one down/up pair per press,
-- allow repeated shots without changing weapons, and never strand the gun.
fresh_adapter(missile_hud("AC", 3), false)
SetCommand(commands.SELECT_AMRAAM, 1.0)
SetCommand(commands.SELECT_AMRAAM, 0.0)
for _ = 1, 2 do
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1.0)
    SetCommand(commands.TRIGGER_SECOND_DETENT, 0.0)
    reach(MAIN_BAY, 1.0, 25, "repeat-shot main bay open")
    advance(125)
end
check(forwarded_count(3002, 1.0) == 2
        and forwarded_count(3002, 0.0) == 2,
    "DCS false return prevented repeat missile trigger edges")
check(not logged("HOTAS forwarding failed"),
    "DCS false return was misclassified as a forwarding failure")

-- A follow-up request during closure reverses the same continuous door motion.
-- The next trigger edge remains withheld until the bay is fully open again.
advance(30)
check(value(MAIN_BAY) > 0.0 and value(MAIN_BAY) < 1.0,
    "main bay did not begin prompt post-shot closure")
local completed_missile_presses = forwarded_count(3002, 1.0)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1.0)
SetCommand(commands.TRIGGER_SECOND_DETENT, 0.0)
while value(MAIN_BAY) < 0.999 do
    update()
    if value(MAIN_BAY) < 0.999 then
        check(forwarded_count(3002, 1.0) == completed_missile_presses,
            "follow-up missile fired before the closing bay reopened")
    end
end
check(forwarded_count(3002, 1.0) == completed_missile_presses + 1,
    "closing main bay did not reverse and deliver the follow-up shot")
advance(125)
check(forwarded_count(3002, 0.0) == completed_missile_presses + 1,
    "reopened-bay follow-up shot did not receive its release edge")

fresh_adapter(gun_hud(578), false)
SetCommand(commands.SELECT_GUN, 1.0)
SetCommand(commands.SELECT_GUN, 0.0)
reach(GUN_DOOR, 1.0, 10, "repeat-fire gun door open")
for _ = 1, 2 do
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1.0)
    update()
    SetCommand(commands.TRIGGER_SECOND_DETENT, 0.0)
end
check(forwarded_count(3002, 1.0) == 2
        and forwarded_count(3002, 0.0) == 2,
    "DCS false return stranded the gun trigger or blocked repeat fire")
check(not logged("HOTAS forwarding failed"),
    "DCS false return was misclassified during gun fire")

-- Leaving gun mode closes the gun door in exactly 0.08 seconds. A lingering
-- native gun-effect hold must not keep the wrong door open or route the next
-- missile trigger through it.
aircraft[GUN_EFFECT] = 1.0
update()
aircraft[GUN_EFFECT] = 0.0
SetCommand(commands.SELECT_AMRAAM, 1.0)
SetCommand(commands.SELECT_AMRAAM, 0.0)
advance(7)
check(value(GUN_DOOR) > 0.0,
    "gun door closed faster than the archive-proven 0.08 seconds")
update()
check(near(value(GUN_DOOR), 0.0),
    "gun door did not close in 0.08 seconds after missile selection")
check(near(value(MAIN_BAY), 0.0),
    "missile selection opened the main bay without a trigger request")

-- Native gun effect 350 is authoritative even when the HUD is recognized as
-- a missile. It can never be suppressed by frozen display text again.
fresh_adapter(missile_hud("9X", 2))
advance(5)
local bay_before_gun_effect = value(MAIN_BAY)
aircraft[GUN_EFFECT] = 1.0
update()
check(near(value(GUN_DOOR), 0.125),
    "native gun effect did not start gun-door travel")
check(near(value(MAIN_BAY), 0),
    "native gun effect opened the missile bay")
aircraft[GUN_EFFECT] = 0.0
reach(GUN_DOOR, 1.0, 10, "gun-effect panel open")
advance(55)
check(near(value(GUN_DOOR), 1.0), "gun-effect hold ended too early")
reach(GUN_DOOR, 0.0, 30, "gun-effect panel close")

-- Independent nozzle smoothing suppresses native jitter without stopping short
-- of a latched target or hanging at the peak when the throttle comes back.
fresh_adapter(record("UNRELATED", "value"))
aircraft[90] = 0.8
aircraft[89] = 0.2
update()
check(value(LEFT_NOZZLE) > 0.0 and value(LEFT_NOZZLE) < 0.8,
    "left SERN input did not remain filtered")
check(value(RIGHT_NOZZLE) > 0.0 and value(RIGHT_NOZZLE) < 0.2,
    "right SERN input did not remain filtered")
advance(500)
check(near(value(LEFT_NOZZLE), 0.8, 0.035), "left SERN did not converge")
check(near(value(RIGHT_NOZZLE), 0.2, 0.035), "right SERN did not converge")
for tick = 1, 200 do
    aircraft[90] = 0.8 + (tick % 2 == 0 and 0.015 or -0.015)
    update()
    check(near(value(LEFT_NOZZLE), 0.8, 0.00001),
        "steady nozzle jitter moved the wedge")
end
aircraft[90] = 1.0
for tick = 1, 500 do
    local previous = value(LEFT_NOZZLE)
    update()
    check(value(LEFT_NOZZLE) >= previous and value(LEFT_NOZZLE) <= 1.0,
        "opening wedge reversed or overshot")
    check(value(LEFT_NOZZLE) - previous <= 0.020001,
        "opening wedge exceeded its travel-rate limit")
end
check(near(value(LEFT_NOZZLE), 1.0), "wedge stopped short of full open")
aircraft[90] = 0.0
update()
check(value(LEFT_NOZZLE) < 1.0, "wedge still hangs at its previous peak")
for tick = 1, 500 do
    local previous = value(LEFT_NOZZLE)
    update()
    check(value(LEFT_NOZZLE) <= previous and value(LEFT_NOZZLE) >= 0.0,
        "closing wedge reversed or overshot")
    check(previous - value(LEFT_NOZZLE) <= 0.006001,
        "closing wedge exceeded its travel-rate limit")
end
check(near(value(LEFT_NOZZLE), 0.0), "wedge stopped short of closed")
check(near(value(RIGHT_NOZZLE), 0.2), "left throttle moved the right wedge")

check_writes("door-first Hornet bridge")
-- All missile selections stay concealed. A tap or held press delivers one
-- bounded native pulse, then closes even with the same weapon selected.
for _, selection in ipairs({commands.SELECT_SIDEWINDER, commands.SELECT_AMRAAM,
        commands.SELECT_SPARROW}) do
    for _, held in ipairs({false, true}) do
        fresh_adapter(missile_hud("9X", 2), false)
        SetCommand(selection, 1)
        SetCommand(selection, 0)
        advance(100)
        check(near(value(MAIN_BAY), 0), "missile selection exposed the bay")
        SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
        if not held then SetCommand(commands.TRIGGER_SECOND_DETENT, 0) end
        advance(19)
        check(forwarded_count(3002, 1) == 0, "missile fired through a closed door")
        update()
        check(forwarded_count(3002, 1) == 1, "one press did not deliver launch")
        check(near(forwarded[#forwarded].main_bay, 1), "launch pose not published")
        advance(180)
        check(forwarded_count(3002, 1) == 1 and forwarded_count(3002, 0) == 1,
            "held missile trigger repeated or lacked release")
        check(near(value(MAIN_BAY), 0), "missile bay stayed open after shot")
        check(near(value(IR_CARRIER), 1), "door mounting correction moved")
        SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
        check_writes("single press missile cycle")
    end
end
-- Releasing after the door opens must not cancel Hornet's delayed release.
fresh_adapter(missile_hud("9X", 2))
SetCommand(commands.SELECT_SIDEWINDER, 1)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
advance(25)
SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
check(forwarded_count(3002, 0) == 0, "physical release cancelled delayed shot")
advance(30)
check(forwarded_count(3002, 0) == 1, "delayed shot did not finish its pulse")
reach(MAIN_BAY, 0, 50, "mid-pulse physical release closes bay")
print("PASS: all missile selections stay concealed; tap/hold cycles open, fire once and close")
print("PASS: weapon selection is authoritative over stale Hornet HUD text")
print("PASS: gun and missile trigger edges are forwarded only behind the correct open door")
print("PASS: DCS false returns preserve repeat shots and paired gun releases")
print("PASS: main bay closes promptly and reverses safely for rapid follow-up fire")
print("PASS: main and gun bays close on their bounded post-fire/mode-change schedules")
print("PASS: native gun effect 350 is unconditional and cannot be HUD-suppressed")
fresh_adapter()
native_mode = {[47]=0, [48]=0}
advance(6)
check(value(1021) == 0, "NAV permits native lights")
native_mode[47] = 1
advance(6)
check(value(1021) == 1, "AA suppresses lights")
native_mode = {[47]=0, [48]=1}
advance(6)
check(value(1021) == 1, "AG suppresses lights")
hud_text = ""
advance(6)
check(value(1021) == 1, "HUD off does not release combat blackout")
native_mode = {[47]=0, [48]=0}
advance(6)
check(value(1021) == 0, "NAV restores visibility even with HUD off")
native_mode = {}
advance(6)
check(value(1021) == 1, "unavailable mode remains dark")
check_writes("light blackout never writes native dimmers or landing light")
print("PASS: adapter writes only 1009-1013/1021; doors, nozzles and native mode blackout")

-- Reproduce friendly selection before a queued shot, and during native delay.
fresh_adapter(missile_hud("120B", 3))
SetCommand(commands.SELECT_AMRAAM, 1)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
advance(10)
radar_target, radar_side = 720, 1
advance(15)
check(forwarded_count(3002, 1) == 0, "queued shot reached a friendly target")
check(ranking_scope == true, "A/A radar selection did not enable native exclusion")
check(forwarded_count(3013, 1) == 0, "automatic Undesignate cycling remains active")
radar_target, radar_side = 754, 2
advance(30)
check(forwarded_count(3002, 1) == 0, "cancelled trigger fired at a replacement target")
SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
advance(25)
check(forwarded_count(3002, 1) == 1, "fresh hostile shot was blocked")
radar_target, radar_side = 720, 1
update()
check(forwarded_count(3002, 0) == 1, "friendly selection did not cancel native launch delay")

for _, case in ipairs({{side=0}, {side=-1}, {}}) do
    local side = case.side
    fresh_adapter(missile_hud("120B", 3))
    radar_side = side
    SetCommand(commands.SELECT_AMRAAM, 1)
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
    advance(160)
    check(forwarded_count(3002, 1) == 0, "unverified radar target permitted a shot")
    check(forwarded_count(3013, 1) == 0, "unverified target was falsely classified friendly")
end
-- Without the helper from the start, stock radar missiles follow native Hornet launch rules.
for _, failure in ipairs({"missing", "unsupported build"}) do
    fresh_adapter(missile_hud("120C", 3))
    if failure == "missing" then
        package.loadlib = function() return nil, "missing DLL" end
    else
        radar_status, alias_status = -1, -25
    end
    SetCommand(commands.SELECT_AMRAAM, 1)
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
    advance(160)
    check(forwarded_count(3002, 1) == 1, "missing connection blocked a stock radar shot")
    check(#player_messages == 0, "missing connection displayed a custom popup")
    package.loadlib = mock_loadlib
    radar_status, alias_status = 1, 1
end
-- A helper fault at startup keeps the target check while a project weapon may be linked.
for _, failure in ipairs({"linked", "error"}) do
    fresh_adapter(missile_hud("120C", 3))
    if failure == "linked" then radar_status = -1 else radar_failure = true end
    SetCommand(commands.SELECT_AMRAAM, 1)
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
    advance(160)
    check(forwarded_count(3002, 1) == 0, "startup fault permitted a shot with linked weapons")
    radar_status, radar_failure = 1, nil
end
-- A helper that stops after starting keeps radar shots refused.
fresh_adapter(missile_hud("120C", 3))
radar_target, radar_side = 754, 2
SetCommand(commands.SELECT_AMRAAM, 1)
advance(5)
radar_failure = true
SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
advance(160)
check(forwarded_count(3002, 1) == 0, "lost connection permitted a radar shot")
check(#player_messages == 0, "lost connection displayed a custom popup")
-- The helper is asked again on every update, so a shot works once it answers.
radar_failure = false
SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
advance(5)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1); SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
advance(200)
check(forwarded_count(3002, 1) == 1 and forwarded_count(3002, 0) == 1 and #player_messages == 0,
    "recovered connection did not permit a radar shot")
fresh_adapter(missile_hud("120C", 3))
radar_target, radar_side = nil, nil
SetCommand(commands.SELECT_AMRAAM, 1)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
advance(160)
check(forwarded_count(3002, 1) == 0, "nil target data permitted a radar shot")
check(#player_messages == 0, "target inhibition displayed a popup")
SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
radar_target, radar_side = 720, 1
SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
advance(160)
check(forwarded_count(3002, 1) == 0 and #player_messages == 0,
    "friendly target permitted a radar shot or displayed a popup")
-- A second press during a radar pulse is kept: the first pulse finishes, then a new one follows.
fresh_adapter(missile_hud("120C", 3))
radar_target, radar_side = 754, 2
SetCommand(commands.SELECT_AMRAAM, 1)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1); SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
advance(60)
check(forwarded_count(3002, 1) == 1 and forwarded_count(3002, 0) == 0, "first radar pulse did not start")
SetCommand(commands.TRIGGER_SECOND_DETENT, 1); SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
advance(60)
check(forwarded_count(3002, 1) == 1 and forwarded_count(3002, 0) == 0, "second press cut the first pulse short")
advance(400)
check(forwarded_count(3002, 1) == 2 and forwarded_count(3002, 0) == 2 and near(value(MAIN_BAY), 0),
    "second trigger press during a radar pulse was lost")
check(forwarded[#forwarded].command == 3002 and forwarded[#forwarded].value == 0 and #player_messages == 0,
    "queued radar shot did not end with trigger up")
-- A queued press does not survive a weapon change.
fresh_adapter(missile_hud("120C", 3))
SetCommand(commands.SELECT_AMRAAM, 1)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1); SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
advance(60)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1); SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
SetCommand(commands.SELECT_SIDEWINDER, 1)
advance(400)
check(forwarded_count(3002, 1) == 1, "queued press fired after a weapon change")
-- WVR IR acquisition and guns must not depend on the radar's target.
for _, selection in ipairs({commands.SELECT_SIDEWINDER, commands.SELECT_GUN}) do
    fresh_adapter(missile_hud("9X", 2))
    radar_target, radar_side = 720, 1
    SetCommand(selection, 1)
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
    advance(40)
    check(forwarded_count(3002, 1) == 1, "radar guard blocked independent IR or gun")
    check(forwarded_count(3013, 1) == 0, "radar guard changed WVR designation")
    check(ranking_scope == (selection == commands.SELECT_SIDEWINDER),
        "friendly exclusion did not follow the A/A IR/gun scope")
end
fresh_adapter(missile_hud("9X", 2))
SetCommand(commands.SELECT_SIDEWINDER, 1)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
aircraft[1022] = 0
advance(30)
check(forwarded_count(3002, 1) == 1,
    "Sidewinder request was blocked by an unverified cockpit cue")
aircraft[1022] = 1
SetCommand(commands.TRIGGER_SECOND_DETENT, 0)
SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
advance(25)
check(forwarded_count(3002, 1) == 1, "second IR press was forwarded without a trigger-up")
advance(15)
check(forwarded_count(3002, 1) == 2 and forwarded_count(3002, 0) >= 1, "fresh locked IR shot was blocked")
-- The IR seeker cue moved from the ED-hooked Hornet cockpit script into this adapter.
check(radar_cue_requested == true, "exterior adapter did not request the IR seeker cue")
local scope_failures = {}
local function scope_check(ok, name)
    print((ok and "PASS: " or "FAIL: ") .. name)
    if not ok then scope_failures[#scope_failures+1] = name end
end
for _, mode in ipairs({{[47]=0,[48]=0}, {[47]=0,[48]=1}, {[47]=1,[48]=1}}) do
    fresh_adapter(missile_hud("120B", 3))
    SetCommand(commands.SELECT_AMRAAM, 1)
    native_mode = mode -- Native NAV/A/G/lamp-test; stale wrapped A/A selection.
    radar_target, radar_side = 720, 1
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
    advance(30)
    scope_check(ranking_scope == false and forwarded_count(3013, 1) == 0 and forwarded_count(3002, 1) == 1,
        "radar filter stays out of NAV/A/G/ambiguous master mode " .. mode[47] .. "/" .. mode[48])
end
fresh_adapter(missile_hud("120B", 3))
SetCommand(commands.SELECT_AMRAAM, 1)
aircraft[GUN_EFFECT] = 1
radar_target, radar_side = 720, 1
SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
advance(15)
scope_check(ranking_scope == false and forwarded_count(3002, 1) == 1 and forwarded_count(3013, 1) == 0,
    "native gun fallback overrides stale missile selection for the radar guard")

fresh_adapter(missile_hud("120B", 3))
SetCommand(commands.SELECT_AMRAAM, 1)
radar_target, radar_side = 720, 1
update()
scope_check(ranking_scope == true, "A/A scope enters native exclusion")
radar_target, radar_side = 754, 2
native_mode = {[47]=0,[48]=0}
advance(5)
scope_check(ranking_scope == false, "NAV clears native exclusion")
native_mode = {[47]=1,[48]=0}
update()
scope_check(ranking_scope == true and forwarded_count(3013, 1) == 0,
    "A/A reentry enables exclusion without Undesignate")
check(#scope_failures == 0, table.concat(scope_failures, "; "))
-- The radar helper shares a device with doors, lights and nozzle animation.
-- Its protected failure must not stop those paths or independent IR/gun fire.
for _, selection in ipairs({commands.SELECT_SIDEWINDER, commands.SELECT_GUN}) do
    fresh_adapter(missile_hud("9X", 2))
    radar_failure = true
    aircraft[90], aircraft[89] = 1, 1
    SetCommand(selection, 1)
    SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
    advance(40)
    check(forwarded_count(3002, 1) == 1, "radar Lua failure stopped independent fire")
    check(value(LEFT_NOZZLE) > 0 and value(RIGHT_NOZZLE) > 0,
        "radar Lua failure stopped nozzle animation")
    check(value(1021) == 1, "radar Lua failure stopped mode lighting")
end
print("PASS: radar Lua failure preserves independent IR/gun, door, nozzle and light updates")
package.loadlib = original_loadlib
print("PASS: native exclusion scope; no automatic Undesignate; radar shot guard; independent WVR IR and gun")

-- A/G release must not inherit the A/A radar guard or repeat while held.
for _, held in ipairs({false, true}) do
    fresh_adapter(missile_hud("120B", 3), false)
    SetCommand(commands.SELECT_AMRAAM, 1)
    native_mode = {[47]=0,[48]=1}
    radar_target, radar_side = 720, 1
    SetCommand(commands.WEAPON_RELEASE, 1)
    if not held then SetCommand(commands.WEAPON_RELEASE, 0) end
    advance(19)
    check(forwarded_count(3003, 1) == 0, "A/G release escaped before bay open")
    for tick = 1, 60 do
        if forwarded_count(3003, 1) == 1 then break end
        update()
    end
    check(forwarded_count(3003, 1) == 1 and near(forwarded[#forwarded].main_bay, 1),
        "A/G release did not follow the published open bay")
    advance(120)
    check(forwarded_count(3003, 0) == 0, "A/G tap was shorter than its minimum press")
    advance(500)
    check(forwarded_count(3003, 1) == 1, "A/G held release repeated")
    if held then
        check(forwarded_count(3003, 0) == 0 and near(value(MAIN_BAY), 1) and near(value(1018), 1),
            "A/G hold was cut short, or the bay closed on it")
        SetCommand(commands.WEAPON_RELEASE, 0)
        update()
    end
    check(forwarded_count(3003, 0) == 1, "A/G release lacked its button-up")
    advance(120)
    check(near(value(MAIN_BAY), 0) and value(1018) == 0, "A/G bay did not close after the release")
    check(forwarded_count(3002, 1) == 0 and ranking_scope == false,
        "A/G request used the A/A trigger or radar guard")
end
-- A second press during the first minimum press is a separate native press, with a button-up between.
fresh_adapter()
native_mode = {[47]=0,[48]=1}
SetCommand(commands.WEAPON_RELEASE, 1); SetCommand(commands.WEAPON_RELEASE, 0)
advance(80)
check(forwarded_count(3003, 1) == 1 and forwarded_count(3003, 0) == 0, "first press was not active")
SetCommand(commands.WEAPON_RELEASE, 1)
local release_up_tick, second_down_tick
for tick = 1, 300 do
    update()
    if not release_up_tick and forwarded_count(3003, 0) == 1 then release_up_tick = tick end
    if not second_down_tick and forwarded_count(3003, 1) == 2 then second_down_tick = tick end
    check(near(value(MAIN_BAY), 1), "bay closed between two queued releases")
end
check(release_up_tick and second_down_tick and second_down_tick - release_up_tick >= 9,
    "second press reached the Hornet without a clear button-up")
check(forwarded_count(3003, 0) == 1, "second held press was cut short")
SetCommand(commands.WEAPON_RELEASE, 0); advance(3)
check(forwarded_count(3003, 0) == 2, "second press lacked its button-up")
-- A failed button-up at the end of a hold is retried, once delivered.
fresh_adapter()
native_mode = {[47]=0,[48]=1}
SetCommand(commands.WEAPON_RELEASE, 1); advance(300)
local held_deliver, fail_up = hornet_device.performClickableAction, true
function hornet_device:performClickableAction(command, command_value, animated)
    if command == 3003 and command_value == 0 and fail_up then fail_up = false; error("lost button-up") end
    return held_deliver(self, command, command_value, animated)
end
SetCommand(commands.WEAPON_RELEASE, 0); advance(5)
check(forwarded_count(3003, 1) == 1 and forwarded_count(3003, 0) == 1, "held button-up was not retried once")
hornet_device.performClickableAction = held_deliver
-- The A/G trigger is the gun: the gun door opens, the missile bay stays shut, and a hold keeps firing.
fresh_adapter(missile_hud("120B", 3), false)
SetCommand(commands.SELECT_AMRAAM, 1)
native_mode = {[47]=0,[48]=1}
SetCommand(commands.TRIGGER_SECOND_DETENT, 1)
for tick = 1, 300 do
    update()
    check(value(MAIN_BAY) == 0, "A/G gun trigger opened the missile bay")
end
check(forwarded_count(3002, 1) == 1 and forwarded_count(3002, 0) == 0
    and near(forwarded[#forwarded].gun_door, 1), "A/G gun fired behind its door or was cut short")
SetCommand(commands.TRIGGER_SECOND_DETENT, 0); advance(100)
check(forwarded_count(3002, 0) == 1 and value(GUN_DOOR) == 0, "A/G gun did not stop and close")
fresh_adapter()
native_mode = {[47]=0,[48]=1}
SetCommand(commands.WEAPON_RELEASE, 1)
advance(10)
native_mode = {[47]=0,[48]=0}
advance(100)
check(forwarded_count(3003, 1) == 0, "A/G pending release survived leaving A/G")
fresh_adapter()
native_mode = {[47]=0,[48]=0}
SetCommand(commands.WEAPON_RELEASE, 1)
SetCommand(commands.WEAPON_RELEASE, 0)
check(forwarded_count(3003, 1) == 0, "release outside A/G escaped before the bay opened")
for tick=1,80 do
    if forwarded_count(3003, 1) == 1 then break end
    update()
end
check(forwarded_count(3003, 1) == 1 and near(forwarded[#forwarded].main_bay, 1)
    and near(forwarded[#forwarded].harm2, 1) and near(forwarded[#forwarded].harm3, 1)
    and near(forwarded[#forwarded].harm7, 1),
    "release outside A/G did not follow the open bay and trapezes")
advance(250)
check(forwarded_count(3003, 1) == 1 and forwarded_count(3003, 0) == 1
    and value(1018) == 0 and value(MAIN_BAY) == 0,
    "release outside A/G was not paired, retracted and closed")
print("PASS: A/G tap/hold opens bay, releases once and closes; mode exit cancels; native binding preserved")
-- A pending A/A or NAV press is cancelled on entry into A/G; the next A/G press works.
for _, initial_mode in ipairs({{[47]=1,[48]=0}, {[47]=0,[48]=0}}) do
    for _, switch_ticks in ipairs({0, 2}) do
        fresh_adapter()
        native_mode = initial_mode
        SetCommand(commands.WEAPON_RELEASE, 1)
        advance(10)
        check(forwarded_count(3003, 1) == 0 and value(MAIN_BAY) > 0,
            "A/A or NAV release did not wait for the bay")
        native_mode = {[47]=0,[48]=1}
        advance(switch_ticks)
        SetCommand(commands.WEAPON_RELEASE, 0)
        advance(160)
        check(forwarded_count(3003, 1) == 0 and forwarded_count(3003, 0) == 0
            and value(MAIN_BAY) == 0, "A/A or NAV to A/G kept a pending release")
        SetCommand(commands.WEAPON_RELEASE, 1)
        SetCommand(commands.WEAPON_RELEASE, 0)
        advance(220)
        check(forwarded_count(3003, 1) == 1 and forwarded_count(3003, 0) == 1,
            "cross-mode release prevented the next A/G press")
    end
end
fresh_adapter()
native_mode = {[47]=0,[48]=1}
SetCommand(commands.WEAPON_RELEASE, 1)
advance(70)
native_mode = {[47]=1,[48]=0}
update()
SetCommand(commands.WEAPON_RELEASE, 0)
advance(160)
check(forwarded_count(3003, 1) == 1 and forwarded_count(3003, 0) >= 1,
    "A/G to A/A lost the sequenced release edge")
-- A failed button-up after an A/A or NAV press is retried without repeating its press.
fresh_adapter()
SetCommand(commands.WEAPON_RELEASE, 1)
for tick=1,80 do
    if forwarded_count(3003, 1) == 1 then break end
    update()
end
local deliver_release = hornet_device.performClickableAction
local fail_release = true
function hornet_device:performClickableAction(command, command_value, animated)
    if command == 3003 and command_value == 0 and fail_release then
        fail_release = false
        error("release delivery failed")
    end
    return deliver_release(self, command, command_value, animated)
end
native_mode = {[47]=0,[48]=1}
SetCommand(commands.WEAPON_RELEASE, 0)
advance(3)
check(forwarded_count(3003, 1) == 1 and forwarded_count(3003, 0) == 1 and not fail_release,
    "failed release was not retried exactly once")
print("PASS: weapon releases are sequenced in every master mode and remain paired across mode changes")

-- Project HARM aboard: every sequenced release opens the doors, lowers all three roof trapezes
-- (stations 2, 3, 7), releases once, retracts, then closes. Nothing is read from the cockpit displays.
package.loadlib = mock_loadlib
for _, held in ipairs({false, true}) do
    fresh_adapter(nil, false)
    native_mode = {[47]=0,[48]=1}
    SetCommand(commands.WEAPON_RELEASE, 1)
    if not held then SetCommand(commands.WEAPON_RELEASE, 0) end
    advance(19)
    check(value(1018) == 0 and forwarded_count(3003, 1) == 0, "trapeze moved before doors opened")
    advance(19)
    check(value(1018) > 0 and value(1018) < 1 and forwarded_count(3003, 1) == 0,
        "native release escaped before full trapeze travel")
    for tick=1,40 do
        if forwarded_count(3003, 1) == 1 then break end
        update()
    end
    local call = forwarded[#forwarded]
    check(call.command == 3003 and call.value == 1 and call.main_bay == 1
        and near(call.harm3, 1) and near(call.harm2, 1) and near(call.harm7, 1),
        "native HARM consent did not observe all published carrier endpoints")
    if held then
        advance(400)
        check(forwarded_count(3003, 0) == 0 and value(1018) == 1 and value(MAIN_BAY) == 1,
            "held HARM release (PB loft) was cut short")
        SetCommand(commands.WEAPON_RELEASE, 0)
    end
    local retracting = false
    for tick=1,250 do
        update()
        local carrier = value(1018)
        if carrier > 0 and carrier < 1 then
            retracting = true
            check(value(MAIN_BAY) == 1, "doors closed across a retracting HARM")
        end
    end
    check(retracting and value(1018) == 0 and value(1019) == 0 and value(1020) == 0
        and value(MAIN_BAY) == 0, "HARM did not retract and close")
    check(forwarded_count(3003, 1) == 1 and forwarded_count(3003, 0) == 1,
        "trapeze route repeated a held release")
end
-- Display text never decides the route: no text, stale text naming an empty station, and
-- HUD-only text all give the same trapeze sequence (the October 13 exterior-view failures).
for _, text in ipairs({{}, {[2] = record("HARM_Station", "STA 2")}, {[1] = record("HARM_Station", "STA 7")}}) do
    fresh_adapter()
    for id, value_text in pairs(text) do
        if id == 1 then hud_text = value_text else display_text[id] = value_text end
    end
    native_mode = {[47]=0,[48]=1}
    SetCommand(commands.WEAPON_RELEASE, 1); SetCommand(commands.WEAPON_RELEASE, 0); advance(45)
    check(value(1018) > 0 and value(1019) > 0 and value(1020) > 0,
        "display text changed the project HARM trapeze route")
    advance(250)
    check(forwarded_count(3003, 1) == 1 and value(1020) == 0 and value(MAIN_BAY) == 0,
        "trapeze route did not release once, retract and close")
end
-- Stock bombs, or a helper that is off: A/G still lowers the trapezes.
fresh_adapter()
native_mode = {[47]=0,[48]=1}
SetCommand(commands.WEAPON_RELEASE, 1); SetCommand(commands.WEAPON_RELEASE, 0)
for tick=1,80 do
    if forwarded_count(3003, 1) == 1 then break end
    update()
end
check(forwarded_count(3003, 1) == 1 and near(forwarded[#forwarded].harm2, 1)
    and near(forwarded[#forwarded].harm3, 1) and near(forwarded[#forwarded].harm7, 1),
    "a stock A/G release did not wait for the lowered trapezes")
advance(250)
check(value(1018) == 0 and value(MAIN_BAY) == 0, "a stock A/G release did not retract and close")
-- HARM Pullback in A/A mode: the release button is sequenced there too.
fresh_adapter()
native_mode = {[47]=1,[48]=0}
update()
SetCommand(commands.WEAPON_RELEASE, 1); SetCommand(commands.WEAPON_RELEASE, 0)
check(forwarded_count(3003, 1) == 0, "A/A HARM release escaped before the bay opened")
for tick=1,80 do
    if forwarded_count(3003, 1) == 1 then break end
    update()
end
check(forwarded_count(3003, 1) == 1 and near(forwarded[#forwarded].main_bay, 1)
    and near(forwarded[#forwarded].harm2, 1), "A/A HARM release did not follow the open bay and trapezes")
advance(250)
check(value(1019) == 0 and value(MAIN_BAY) == 0, "A/A HARM sequence did not retract and close")
-- Leaving the master mode cancels a pending HARM release and retracts the trapezes.
fresh_adapter()
native_mode = {[47]=0,[48]=1}
SetCommand(commands.WEAPON_RELEASE, 1); advance(28)
native_mode = {[47]=0,[48]=0}; advance(100)
check(forwarded_count(3003, 1) == 0 and value(1018) == 0 and value(MAIN_BAY) == 0,
    "mode exit left a pending HARM or an extended trapeze")
print("PASS: project HARM: doors, all trapezes, one release, retract, close; any view; Pullback; no-HARM route")
-- A fresh aircraft may need its display. Once a selection arrives the HUD
-- cannot change the selection and must no longer be queried.
fresh_adapter(missile_hud("120B", 3))
local initial_reads = display_reads
for i = 1, 10 do update() end
check(display_reads > initial_reads, "initial HUD was never sampled")
SetCommand(commands.SELECT_AMRAAM, 1)
local completed_reads = display_reads
for i = 1, 100 do update() end
check(display_reads == completed_reads, "HUD still polled after selection")
package.loadlib = original_loadlib
