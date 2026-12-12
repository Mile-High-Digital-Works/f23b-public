-- SPDX-License-Identifier: MIT
local root = os.getenv("F23B_RUNTIME_ROOT") or "Mods/aircraft"
LockOn_Options = {script_path = root .. "/F-23B-Player/Cockpit/ExteriorVisuals/"}
local path = LockOn_Options.script_path .. "RadarUpgrade.lua"
local original_os = os
local trace_value = "1" -- Existing diagnostic assertions exercise the explicit private mode.
local trace_os = setmetatable({getenv=function(name)
    if name == "F23B_PRIVATE_TRACE" then return trace_value end
    return original_os.getenv(name)
end}, {__index=original_os})
os = trace_os
local calls, notices, logs = 0, 0, {}
local messages = {}
log = {INFO=1, ERROR=2, write=function(_, _, message) logs[#logs+1]=message end}
print_message_to_user = function(message) notices=notices+1; messages[#messages+1]=message end
local original = package.loadlib
-- Public logging is quiet by default, including unavailable or failing environment access.
local regression_failures = {}
local function regression(name, body)
    local ok, why = pcall(body)
    print((ok and "PASS: " or "FAIL: ") .. name .. (ok and "" or (": " .. tostring(why))))
    if not ok then regression_failures[#regression_failures+1] = name end
    os = trace_os
end
local function native_result(fields)
    package.loadlib = function() return function() return function() return unpack(fields, 1, 28) end end end
end
local function healthy_result()
    return {1,754,2,1,0.2,-0.1,1,1,12,754,1,"target=754 decision=native",
        1,474,475,"alias counters","launch zone counters",1,"MALICE pulse: missile_id=123",
        "energy counters",1,1,10,1,11,12,13,4}
end
local quiet_readers = {
    {name="unset trace"}, {name="zero trace", value="0"},
    {name="non-opt-in text", value="true"}, {name="non-string trace", value=1},
    {name="missing os", mode="missing-os"}, {name="missing getenv", mode="missing-getenv"},
    {name="failing getenv", mode="error"},
}
for _, config in ipairs(quiet_readers) do
    regression("radar quiet mode: " .. config.name, function()
        trace_value = config.value
        if config.mode == "missing-os" then os = nil
        elseif config.mode == "missing-getenv" then os = {}
        elseif config.mode == "error" then os = {getenv=function() error("environment unavailable") end} end
        logs = {}; local prior = notices
        native_result(healthy_result())
        local quiet_tick = dofile(path)
        local target, side, az, el, cue_valid, mask, ready = quiet_tick(true, true)
        quiet_tick(true, true)
        assert(target == 754 and side == 2 and az == 0.2 and el == -0.1 and cue_valid and mask == 4 and ready,
            "quiet mode changed native target, cue, payload or readiness outputs")
        assert(notices == prior, "quiet mode displayed a custom popup")
        assert(#logs == 0, "quiet mode emitted routine developer diagnostics")
    end)
end
regression("radar private trace requires exact opt-in", function()
    trace_value = "1"; logs = {}; local prior = notices
    native_result(healthy_result()); local private_tick = dofile(path)
    local target, side, az, el, cue_valid, mask, ready = private_tick(true, true)
    assert(target == 754 and side == 2 and az == 0.2 and el == -0.1 and cue_valid and mask == 4 and ready)
    assert(#logs > 0 and notices == prior, "private trace was lost or displayed a popup")
end)
regression("pending MALICE profile remains quiet", function()
    trace_value = nil; logs = {}; local prior = notices
    local fields = healthy_result(); fields[11] = -1; native_result(fields)
    local pending_tick = dofile(path); assert(select(7, pending_tick()) == true); pending_tick()
    assert(#logs == 0 and notices == prior, "pending profile was reported as a public failure")
end)
regression("public main failures retain one concise log", function()
    trace_value = nil
    for _, mode in ipairs({"missing", "update", "status"}) do
        logs = {}; local prior = notices
        if mode == "missing" then package.loadlib = function() return nil, "missing DLL" end
        elseif mode == "update" then package.loadlib = function() return function() return function() error("update failed") end end end
        else native_result({-1}) end
        local failure_tick = dofile(path)
        for _ = 1, 2 do
            local target, side, _, _, cue_valid, mask, ready = failure_tick()
            assert(target == nil and side == -1 and not cue_valid and mask == 0 and not ready,
                "failed main connection changed the unavailable contract")
        end
        assert(#logs == 1 and logs[1]:find("connection OFF", 1, true) and notices == prior,
            "public main failure was hidden, repeated or displayed as a popup")
    end
end)
regression("public feature failures log once without popup", function()
    trace_value = nil; logs = {}; local prior = notices
    local fields = {1,754,2,-1,0,0,0,0,0,0,-4,nil,-25,474,475,nil,nil,-45,nil,nil,-50,-42,0,-46,0,0,0,0}
    native_result(fields); local failure_tick = dofile(path)
    assert(select(7, failure_tick()) == true, "feature fault disconnected the main helper")
    local first_count = #logs; failure_tick()
    local text = table.concat(logs, "\n")
    for _, fragment in ipairs({"support extension unavailable", "code -4", "code -25", "code -45", "code -50", "code -42", "code -46", "ranking exclusion failed"}) do
        assert(text:find(fragment, 1, true), "public failure missing: " .. fragment)
    end
    assert(first_count == #logs and notices == prior, "feature failure repeated or displayed a popup")
end)
regression("public native error messages survive quiet mode", function()
    trace_value = nil; logs = {}; local prior = notices
    local fields = healthy_result(); fields[19] = "ERROR MALICE recovery: missile_id=123 check=INS; native guidance retained"
    native_result(fields); local error_tick = dofile(path); error_tick()
    assert(#logs == 1 and logs[1] == fields[19] and notices == prior, "native failure was hidden or displayed as a popup")
    fields[19] = nil; error_tick(); assert(#logs == 1, "native failure was duplicated")
end)
assert(#regression_failures == 0, table.concat(regression_failures, "; "))
trace_value = "1"; os = trace_os; logs = {}; notices = 0; messages = {}
log.write = function(_, _, message) logs[#logs+1] = message end
local result = 0
local scope
local cue
package.loadlib = function(dll, symbol)
    assert(dll == LockOn_Options.script_path .. "../../bin/F23B_Radar.dll")
    assert(symbol == "luaopen_f23b_radar")
    return function() return function(enabled, cue_ir)
        scope=enabled; cue=cue_ir; calls=calls+1
        return result, 720, 1, 0, 0.2, -0.1, 1
    end end
end
local tick = dofile(path)
tick(); result=1; tick(); local target, side = tick()
assert(scope == false, "missing mode enabled native ranking exclusion")
assert(target == 720 and side == 1, "native target classification was discarded")
local _, _, az, el, valid = tick(false, true)
assert(cue == true and az == 0.2 and el == -0.1 and valid,
    "native Sidewinder target cue was discarded")
assert(calls==4 and #logs==2 and notices==0)
result=0; tick(true); assert(#logs==3 and scope == true)
result=-1; tick(); tick(); assert(calls==6 and notices==0 and #logs==4, "connection loss must only log once")
package.loadlib = function() return nil, "missing DLL" end
tick=dofile(path); tick(); tick(); assert(notices==0 and #logs==5 and logs[5]:find("missing DLL", 1, true))
package.loadlib = function() error("load failure") end
tick=dofile(path); tick(); tick(); assert(notices==0 and #logs==6 and logs[6]:find("load failure", 1, true))
package.loadlib = original
-- Support extension values: install state once, then change-only target reports.
local support = {1, 0, 0}
package.loadlib = function()
    return function() return function()
        return 0, 0, 0, 0, 0, 0, 0, support[1], support[2], support[3]
    end end
end
logs = {}
local function support_logs()
    local found = {}
    for _, line in ipairs(logs) do if line:find("Missile support", 1, true) then found[#found+1] = line end end
    return found
end
tick = dofile(path)
tick(); local s = support_logs()
assert(#s == 1 and s[1]:find("extension active", 1, true), "support install not reported")
support = {1, 40, 16777728}; tick(); tick(); s = support_logs()
assert(#s == 2 and s[2]:find("target=16777728", 1, true), "support grant not reported once")
support = {1, 90, 16777472}; tick(); s = support_logs()
assert(#s == 3 and s[3]:find("target=16777472", 1, true), "second target not reported")
support = {0, 90, 16777472}; tick(); s = support_logs()
assert(#s == 4 and s[4]:find("unavailable", 1, true), "support loss not reported")
-- MALICE profile values: reported once when active, and once when refused.
local profile = 0
package.loadlib = function()
    return function() return function() return 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, profile end end
end
logs = {}
tick = dofile(path)
local function profile_logs()
    local found = {}
    for _, line in ipairs(logs) do if line:find("MALICE profile", 1, true) then found[#found+1] = line end end
    return found
end
tick(); assert(#profile_logs() == 0, "pending profile reported early")
profile = 1; tick(); tick()
assert(#profile_logs() == 1 and profile_logs()[1]:find("seeker FOV 15 deg", 1, true), "active profile not reported once")
profile = -4; tick()
assert(#profile_logs() == 2 and profile_logs()[2]:find("code -4", 1, true), "refused profile not reported")
-- Support diagnostics: each native line is logged once, unchanged, and nil logs nothing.
local diag
package.loadlib = function()
    return function() return function() return 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, diag end end
end
logs = {}
tick = dofile(path)
local function diag_logs()
    local found = {}
    for _, line in ipairs(logs) do if line:find("Missile support diag", 1, true) then found[#found+1] = line end end
    return found
end
tick(); assert(#diag_logs() == 0, "diagnostic logged without a line")
diag = "target=16798720 decision=extension trackfile=1 fresh=0 memory=1 mask=0x10 age_e8=-1.0 age_f0=10.0 age_f8=-1.0"
tick(); assert(#diag_logs() == 1 and diag_logs()[1]:find(diag, 1, true), "diagnostic line not logged verbatim")
diag = nil; tick(); assert(#diag_logs() == 1, "nil diagnostic logged")
-- Native energy refusal must be an error. One queued ignition produces one log line.
local energy_status, energy_message = 1, nil
local levels = {}
log.write = function(_, level, message) logs[#logs+1]=message; levels[#levels+1]=level end
package.loadlib = function()
    return function() return function()
        return 0,0,0,0,0,0,0,nil,nil,nil,nil,nil,nil,nil,nil,nil,nil,energy_status,energy_message,nil
    end end
end
logs = {}; tick = dofile(path); tick()
assert(logs[#logs]:find("energy profile active", 1, true))
energy_message = "MALICE pulse: missile_id=123 time=48.5 seeker_time=48.495 range=29500"
tick(); assert(logs[#logs] == energy_message and levels[#levels] == log.INFO)
energy_message = nil; local count = #logs; tick(); assert(#logs == count)
energy_status = -36; tick()
assert(logs[#logs]:find("code -36", 1, true) and levels[#levels] == log.ERROR)
-- A live sibling failure does not undo earlier changes or disconnect other missiles.
energy_status = -45
assert(select(7, tick()) == true, "energy fault incorrectly disconnected the helper")
assert(logs[#logs]:find("code -45", 1, true) and levels[#levels] == log.ERROR)
assert(not logs[#logs]:find("no native energy change", 1, true), "runtime fault falsely claimed all energy changes were absent")
count = #logs; tick(); assert(#logs == count, "energy fault repeated")
-- The SA scale extension is reported once as INFO, and a refusal once as an error.
local sa_status = 1
package.loadlib = function()
    return function() return function()
        return 0,0,0,0,0,0,0,nil,nil,nil,nil,nil,nil,nil,nil,nil,nil,0,nil,nil,sa_status
    end end
end
logs = {}; levels = {}; tick = dofile(path); tick()
assert(logs[#logs]:find("SA scale extended to 640 NM", 1, true) and levels[#levels] == log.INFO)
count = #logs; tick(); assert(#logs == count, "SA status repeated")
sa_status = -50; tick()
assert(logs[#logs]:find("code -50", 1, true) and levels[#levels] == log.ERROR)
sa_status = 0; count = #logs; tick(); assert(#logs == count, "inactive SA status logged")
-- Block II flare rejection is reported once as INFO, a refusal once as an error, and the count rarely.
local decoy_status, decoy_rejects, flight_status, flight_rejects = 1, 0, 0, 0
package.loadlib = function()
    return function() return function()
        return 0,0,0,0,0,0,0,nil,nil,nil,nil,nil,nil,nil,nil,nil,nil,0,nil,nil,0,decoy_status,decoy_rejects,flight_status,flight_rejects
    end end
end
local function decoy_logs()
    local found = {}
    for _, line in ipairs(logs) do if line:find("Block II flare rejection", 1, true) then found[#found+1] = line end end
    return found
end
logs = {}; levels = {}; tick = dofile(path); tick()
assert(#decoy_logs() == 1 and logs[#logs]:find("flare rejection active", 1, true) and levels[#levels] == log.INFO)
tick(); assert(#decoy_logs() == 1, "flare rejection status repeated")
decoy_rejects = 37; tick(); assert(#decoy_logs() == 1, "flare rejection count logged every tick")
for _ = 1, 1000 do tick() end
assert(#decoy_logs() == 2 and decoy_logs()[2]:find("seeker=37 flight=0", 1, true), "flare rejection count not reported")
decoy_status = -42; tick()
assert(logs[#logs]:find("code -42", 1, true) and levels[#levels] == log.ERROR)
flight_status = 1; tick()
assert(logs[#logs]:find("active in flight", 1, true) and levels[#levels] == log.INFO)
local flight_count = #logs; tick(); assert(#logs == flight_count, "in-flight status repeated")
flight_status = -45; tick()
assert(logs[#logs]:find("code -45", 1, true) and levels[#levels] == log.ERROR)
flight_status = 0; flight_rejects = 0
decoy_status = 0; decoy_rejects = 0; logs = {}; tick = dofile(path); tick()
assert(#decoy_logs() == 0, "inactive flare rejection logged")
-- Block II seeker: refused missiles and undesignated aircraft are counted and reported rarely, never as an error.
local missile_rejects, designation_rejects = 0, 0
package.loadlib = function()
    return function() return function()
        return 0,0,0,0,0,0,0,nil,nil,nil,nil,nil,nil,nil,nil,nil,nil,0,nil,nil,0,1,0,0,0,missile_rejects,designation_rejects
    end end
end
local function seeker_logs()
    local found = {}
    for _, line in ipairs(logs) do if line:find("Block II seeker diag", 1, true) then found[#found+1] = line end end
    return found
end
logs = {}; levels = {}; tick = dofile(path); tick()
tick(); assert(#seeker_logs() == 0, "seeker diagnostics logged with no refusal")
missile_rejects = 12; designation_rejects = 5; tick(); assert(#seeker_logs() == 0, "seeker count logged every tick")
for _ = 1, 1000 do tick() end
assert(#seeker_logs() == 1 and seeker_logs()[1]:find("missiles=12 undesignated=5", 1, true), "seeker count not reported")
for i, line in ipairs(logs) do
    if line:find("Block II seeker diag", 1, true) then assert(levels[i] == log.INFO, "seeker count reported as an error") end
end
-- Loading a mission on a different DCS version must leave the briefing clear.
package.loadlib = function() return function() return function() return -1 end end end
local prior_messages, prior_logs = #messages, #logs
tick = dofile(path); tick(); tick()
assert(#messages == prior_messages, "compatibility popup obscured the briefing")
assert(#logs == prior_logs + 1 and levels[#levels] == log.ERROR)
assert(logs[#logs]:find("connection OFF", 1, true))
assert(logs[#logs]:find("Compatibility or native-state check failed: -1", 1, true))
-- Connection availability is separate from an absent target, including nil/error updates.
for _, callback in ipairs({
    function() return 0 end,
    function() return 1, 720, 2 end,
}) do
    package.loadlib = function() return function() return callback end end
    tick = dofile(path)
    local _, _, _, _, _, _, connected = tick()
    assert(connected == true, "working helper was reported unavailable")
end
for _, callback in ipairs({
    function() return -1 end,
    function() return nil end,
    function() error("update failure") end,
}) do
    package.loadlib = function() return function() return callback end end
    tick = dofile(path)
    local old_notices, old_logs = notices, #logs
    for _ = 1, 2 do
        local target, side, _, _, cue_valid, harm_mask, connected = tick()
        assert(target == nil and side == -1 and cue_valid == false and harm_mask == 0 and connected == false,
            "failed helper did not return a stable unavailable state")
    end
    assert(notices == old_notices and #logs == old_logs + 1, "expected one log entry and no popup")
end
package.loadlib = function() return nil, "missing DLL" end
tick = dofile(path)
local _, _, _, _, _, _, connected = tick()
assert(connected == false, "missing helper was not reported unavailable")
-- Detect the old cockpit edit once, without writing to the DCS installation.
local original_io = io
local closed = false
io = {open=function(name, mode)
    assert(name == "Mods/aircraft/FA-18C/Cockpit/Scripts/device_init.lua" and mode == "r")
    return {read=function() return "-- BEGIN F23B INDEPENDENT WEAPONS" end,
            close=function() closed=true end}
end}
package.loadlib = function() return function() return function() return 0 end end end
local before = #messages
tick = dofile(path); tick(); tick()
assert(closed and #messages == before, "legacy connection displayed a custom popup")
assert(logs[#logs]:find("cockpit connection", 1, true), "legacy connection was not logged")
io = original_io
package.loadlib = original
os = original_os
assert(notices == 0, "radar diagnostics displayed a custom popup")
print("PASS: radar loader, bounded failures, native reports, flare rejection, quiet startup diagnostics and read-only legacy detection")
