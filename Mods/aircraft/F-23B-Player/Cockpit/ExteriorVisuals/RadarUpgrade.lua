-- SPDX-License-Identifier: MIT
-- Loaded only by the F-23B-specific plugin system. No cockpit command is required.
local native_update
local attempted = false
local ranking_failed = false
local reported = {}
local function write_log(message, failed)
    if type(log) == "table" and type(log.write) == "function" then
        log.write("F23B_RADAR", failed and log.ERROR or log.INFO, message)
    end
end
-- One log line when a feature reports a new failure code. Zero means not started yet.
local function log_fault(feature, code, message)
    if code == nil or code == 0 or code == reported[feature] then return end
    reported[feature] = code
    if message then write_log(message .. " (code " .. tostring(code) .. ")", true) end
end
-- weapons_linked: MALICE or Block II may still answer as Hornet stores, so the caller keeps its target check.
local function connection_failed(message, weapons_linked)
    native_update = nil
    -- Startup can run behind the briefing. Leave compatibility details in dcs.log.
    write_log("F-23B weapon and radar connection OFF. " .. message, true)
    return nil, -1, nil, nil, false, false, weapons_linked == true
end
-- A fault after a working update is retried on every update instead of ending the connection
-- for the flight. Radar shots stay refused meanwhile. One log line marks the interruption.
local was_ready, interrupted = false, false
local function connection_interrupted(message, weapons_linked)
    if not was_ready then return connection_failed(message, weapons_linked) end
    if not interrupted then
        interrupted = true
        write_log("F-23B weapon and radar connection interrupted; retrying. " .. message, true)
    end
    return nil, -1, nil, nil, false, false, weapons_linked == true
end
return function(ranking_scope, cue_ir)
    if not attempted then
        attempted = true
        local path = LockOn_Options.script_path .. "../../bin/F23B_Radar.dll"
        if type(package) ~= "table" or type(package.loadlib) ~= "function" then
            return connection_failed("Native library loading is unavailable")
        end
        local loaded, loader, reason = pcall(package.loadlib, path, "luaopen_f23b_radar")
        if not loaded or not loader then
            return connection_failed("Load failed: " .. tostring(reason or loader))
        end
        local ok, result = pcall(loader)
        if not ok or type(result) ~= "function" then
            return connection_failed("Initialization failed: " .. tostring(result), true)
        end
        native_update = result
    end
    if not native_update then return nil, -1, nil, nil, false, false end
    -- The helper returns these by position (Radar.cpp update); change both together.
    local ok, status, target, side, ranking, az, el, cue_valid, support, profile,
        alias, _, _, energy_status, energy_message,
        sa_range_status, decoy_status, flight_decoy_status, launch_zone_status = pcall(
        native_update, ranking_scope == true, cue_ir == true)
    if not ok then
        return connection_interrupted("Update failed: " .. tostring(status), true)
    end
    if type(status) ~= "number" then
        return connection_interrupted("Update returned an invalid status: " .. tostring(status), true)
    end
    if status < 0 then
        -- An alias code of zero or less means that no project weapon is linked, as on an unsupported DCS build.
        return connection_interrupted("Compatibility or native-state check failed: " .. tostring(status),
            type(alias) ~= "number" or alias > 0)
    end
    was_ready = true
    if interrupted then
        interrupted = false
        write_log("F-23B weapon and radar connection restored", false)
    end
    -- Each feature falls back to native Hornet behaviour on its own.
    if support ~= nil and support ~= reported.support then
        reported.support = support
        if support ~= 1 then write_log("Missile support extension unavailable; native Hornet support only", true) end
    end
    -- Profile code -1 means that the missile data is not loaded yet.
    log_fault("profile", profile, profile and profile < -1
        and "MALICE profile unavailable; native INS and seeker values apply")
    log_fault("energy", energy_status, energy_status and energy_status < 0 and "MALICE energy profile error")
    log_fault("sa_range", sa_range_status, sa_range_status and sa_range_status < 0
        and "SA scale extension unavailable; stock 320 NM limit")
    log_fault("decoy", decoy_status, decoy_status and decoy_status < 0
        and "Block II flare rejection unavailable; native seeker behaviour")
    log_fault("flight_decoy", flight_decoy_status, flight_decoy_status and flight_decoy_status < 0
        and "Block II in-flight flare rejection unavailable; native missile behaviour")
    log_fault("launch_zone", launch_zone_status, launch_zone_status and launch_zone_status < 0
        and "MALICE launch zone unavailable; the cockpit range cue is the AMRAAM's")
    if type(energy_message) == "string" then write_log(energy_message, true) end
    -- Independent weapons: the Hornet sees MALICE as its AMRAAM and Block II as its AIM-9X store.
    -- ForceBridge requests the early connection before forwarding native callbacks. Code 1 is connected.
    -- Codes 2, 3 and -21 are transient: waiting for FA18C.dll, then for the first payload request.
    if alias ~= -21 then
        log_fault("alias", alias, alias ~= 1 and alias ~= 2 and alias ~= 3 and "Independent weapons unavailable")
    end
    if ranking and ranking < 0 and not ranking_failed then
        write_log("Native ranking exclusion failed its memory checks; launch guard remains active", true)
        ranking_failed = true
    end
    return target, side, az, el, cue_valid == 1, true
end
