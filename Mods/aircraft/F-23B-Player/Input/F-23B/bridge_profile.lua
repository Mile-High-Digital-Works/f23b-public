-- SPDX-License-Identifier: MIT
-- Rewrite only the Hornet A/A select, trigger and weapon release rows. The caller externally
-- composes the installed Hornet profile first, so every unrelated Hornet
-- binding and axis remains represented by the installed module. The caller
-- also resolves BridgeCommands from its DCS-provided Saved Games folder.

return function(profile, devices, hotas_commands, commands)
    local function report(message)
        if type(log) == "table" and type(log.write) == "function" then
            log.write("F23B_INPUT", log.ERROR, message)
        end
    end
    if type(profile) ~= "table" then
        error("F-23B input bridge received no Hornet input profile")
    end
    if type(devices) ~= "table" or type(hotas_commands) ~= "table" or type(commands) ~= "table" then
        report("Hornet command tables were not found; the Hornet controls load unchanged")
        return profile
    end
    -- A command that the installed Hornet no longer defines, or a row that its profile no
    -- longer lists, is left out. Every other control still loads.
    local names = {
        { "STICK_TRIGGER_2ND_DETENT", commands.TRIGGER_SECOND_DETENT },
        { "STICK_WEAPON_RELEASE", commands.WEAPON_RELEASE },
        { "STICK_WEAPON_SELECT_DOWN", commands.SELECT_SIDEWINDER },
        { "STICK_WEAPON_SELECT_IN", commands.SELECT_AMRAAM },
        { "STICK_WEAPON_SELECT_AFT", commands.SELECT_GUN },
        { "STICK_WEAPON_SELECT_FWD", commands.SELECT_SPARROW },
    }
    local replacements, missing = {}, {}
    for _, pair in ipairs(names) do
        local native = hotas_commands[pair[1]]
        if native ~= nil and pair[2] ~= nil then
            replacements[native] = pair[2]
        else
            missing[pair[1]] = true
        end
    end
    local replaced = {}
    for _, row in ipairs(profile.keyCommands or {}) do
        local native = row.down
        local replacement = replacements[native]
        if replacement ~= nil and row.cockpit_device_id == devices.HOTAS then
            row.down = replacement
            if row.up == native then row.up = replacement end
            row.cockpit_device_id = nil
            replaced[native] = true
        end
    end
    for _, pair in ipairs(names) do
        local native = hotas_commands[pair[1]]
        if missing[pair[1]] or not replaced[native] then
            report("Hornet control " .. pair[1] .. " was not found; it loads as the Hornet defines it")
        end
    end
    return profile
end
