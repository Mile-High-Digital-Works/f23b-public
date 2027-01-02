-- SPDX-License-Identifier: MIT
local root = os.getenv("F23B_RUNTIME_ROOT") or "Mods/aircraft"
LockOn_Options = {script_path = root .. "/F-23B-Player/Cockpit/ExteriorVisuals/"}
local path = LockOn_Options.script_path .. "RadarUpgrade.lua"
-- Shipped cockpit scripts carry no trace switch or environment lookup.
for _, name in ipairs({"RadarUpgrade.lua", "ExteriorVisualAdapter.lua"}) do
    local file = assert(io.open(LockOn_Options.script_path .. name, "rb"))
    local body = file:read("*a"):lower(); file:close()
    for _, word in ipairs({"trace", "diag", "getenv", "io.open", "print_message_to_user"}) do
        assert(not body:find(word, 1, true), name .. " contains " .. word)
    end
end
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
end
local function native_result(fields)
    package.loadlib = function() return function() return function() return unpack(fields, 1, 18) end end end
end
local function healthy_result()
    local fields = {1,754,2,1,0.2,-0.1,1,1}
    fields[9], fields[10], fields[13], fields[15], fields[16], fields[17], fields[18] = 1, 1, 1, 1, 1, 1, 1
    return fields
end
regression("working helper: outputs pass through without a log line", function()
    logs = {}; local prior = notices
    native_result(healthy_result())
    local quiet_tick = dofile(path)
    local target, side, az, el, cue_valid, ready = quiet_tick(true, true)
    quiet_tick(true, true)
    assert(target == 754 and side == 2 and az == 0.2 and el == -0.1 and cue_valid and ready,
        "native target, cue or readiness outputs changed")
    assert(notices == prior and #logs == 0, "a working helper wrote a log line or a popup")
end)
regression("pending MALICE profile remains quiet", function()
    logs = {}; local prior = notices
    local fields = healthy_result(); fields[9] = -1; native_result(fields)
    local pending_tick = dofile(path); assert(select(6, pending_tick()) == true); pending_tick()
    assert(#logs == 0 and notices == prior, "pending profile was reported as a public failure")
end)
regression("public main failures retain one concise log", function()
    for _, mode in ipairs({"missing", "update", "status"}) do
        logs = {}; local prior = notices
        if mode == "missing" then package.loadlib = function() return nil, "missing DLL" end
        elseif mode == "update" then package.loadlib = function() return function() return function() error("update failed") end end end
        else native_result({-1}) end
        local failure_tick = dofile(path)
        for _ = 1, 2 do
            local target, side, _, _, cue_valid, ready = failure_tick()
            assert(target == nil and side == -1 and not cue_valid and not ready,
                "failed main connection changed the unavailable contract")
        end
        assert(#logs == 1 and logs[1]:find("connection OFF", 1, true) and notices == prior,
            "public main failure was hidden, repeated or displayed as a popup")
    end
end)
regression("public feature failures log once without popup", function()
    logs = {}; local prior = notices
    local fields = {1,754,2,-1,0,0,0,0,-4,-25,474,475,-45,nil,-50,-42,-46,-40}
    native_result(fields); local failure_tick = dofile(path)
    assert(select(6, failure_tick()) == true, "feature fault disconnected the main helper")
    local first_count = #logs; failure_tick()
    local text = table.concat(logs, "\n")
    for _, fragment in ipairs({"support extension unavailable", "code -4", "code -25", "code -45", "code -50", "code -42", "code -46", "code -40", "ranking exclusion failed"}) do
        assert(text:find(fragment, 1, true), "public failure missing: " .. fragment)
    end
    assert(first_count == #logs and notices == prior, "feature failure repeated or displayed a popup")
end)
regression("public native error messages survive quiet mode", function()
    logs = {}; local prior = notices
    local fields = healthy_result(); fields[14] = "ERROR MALICE recovery: missile_id=123 check=INS; native guidance retained"
    native_result(fields); local error_tick = dofile(path); error_tick()
    assert(#logs == 1 and logs[1] == fields[14] and notices == prior, "native failure was hidden or displayed as a popup")
    fields[14] = nil; error_tick(); assert(#logs == 1, "native failure was duplicated")
end)
assert(#regression_failures == 0, table.concat(regression_failures, "; "))
logs = {}; notices = 0; messages = {}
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
assert(calls==4 and #logs==0 and notices==0)
result=0; tick(true); assert(#logs==0 and scope == true)
-- A fault after a working update is retried on every update, logged once, and recovers.
result=-1
local lost_target, lost_side, _, _, _, lost_ready = tick(); tick()
assert(lost_target == nil and lost_side == -1 and lost_ready == false, "interrupted connection reported a target")
assert(calls==7 and notices==0 and #logs==1, "connection loss must retry and only log once")
assert(logs[1]:find("interrupted; retrying", 1, true), "interruption was reported as a permanent loss")
result=1; local back_target, back_side, _, _, _, back_ready = tick()
assert(back_target == 720 and back_side == 1 and back_ready == true, "connection did not recover after a fault")
assert(calls==8 and notices==0 and logs[2]:find("connection restored", 1, true), "recovery was not logged")
result=-1; tick(); tick(); assert(logs[#logs]:find("interrupted; retrying", 1, true), "second interruption was hidden")
logs = {}
package.loadlib = function() return nil, "missing DLL" end
tick=dofile(path); tick(); tick(); assert(notices==0 and #logs==1 and logs[1]:find("missing DLL", 1, true))
package.loadlib = function() error("load failure") end
tick=dofile(path); tick(); tick(); assert(notices==0 and #logs==2 and logs[2]:find("load failure", 1, true))
package.loadlib = original
-- Each feature logs one error when its code turns into a failure, and nothing when it works.
local levels = {}
log.write = function(_, level, message) logs[#logs+1]=message; levels[#levels+1]=level end
local fields
package.loadlib = function()
    return function() return function() return unpack(fields, 1, 18) end end
end
for _, case in ipairs({
    {slot=8, active=1, fault=0, text="support extension unavailable"},
    {slot=9, active=1, fault=-4, text="MALICE profile unavailable"},
    {slot=10, active=1, fault=-25, text="Independent weapons unavailable"},
    {slot=13, active=1, fault=-45, text="MALICE energy profile error"},
    {slot=15, active=1, fault=-50, text="SA scale extension unavailable"},
    {slot=16, active=1, fault=-42, text="Block II flare rejection unavailable"},
    {slot=17, active=1, fault=-46, text="Block II in-flight flare rejection unavailable"},
    {slot=18, active=1, fault=-41, text="MALICE launch zone unavailable"},
}) do
    fields = {0, 0, 0, 0, 0, 0, 0}; fields[case.slot] = case.active
    logs = {}; levels = {}; tick = dofile(path); tick(); tick()
    assert(#logs == 0, case.text .. ": a working feature was logged")
    fields[case.slot] = case.fault
    assert(select(6, tick()) == true, case.text .. ": feature fault disconnected the helper")
    tick()
    assert(#logs == 1 and levels[1] == log.ERROR and logs[1]:find(case.text, 1, true), case.text .. ": not logged once")
    if case.fault ~= 0 then assert(logs[1]:find("code " .. case.fault, 1, true), case.text .. ": code missing") end
end
-- Transient connection codes stay quiet.
for _, code in ipairs({2, 3, -21, 0}) do
    fields = {0, 0, 0, 0, 0, 0, 0}; fields[10] = code
    logs = {}; tick = dofile(path); tick(); assert(#logs == 0, "transient connection code was logged")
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
    local _, _, _, _, _, connected = tick()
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
        local target, side, _, _, cue_valid, connected = tick()
        assert(target == nil and side == -1 and cue_valid == false and connected == false,
            "failed helper did not return a stable unavailable state")
    end
    assert(notices == old_notices and #logs == old_logs + 1, "expected one log entry and no popup")
end
package.loadlib = function() return nil, "missing DLL" end
tick = dofile(path)
local _, _, _, _, _, connected = tick()
assert(connected == false, "missing helper was not reported unavailable")
package.loadlib = original
assert(notices == 0, "radar diagnostics displayed a custom popup")
print("PASS: radar loader, bounded failures, feature faults, quiet normal operation")
