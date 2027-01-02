-- SPDX-License-Identifier: MIT
-- Read the initial display only until an explicit selection arrives.
local function trim(value)
    if type(value) ~= "string" then return nil end
    local result = string.gsub(value, "^%s+", "")
    result = string.gsub(result, "%s+$", "")
    if result == "" then return nil end
    return result
end

local function indication_value(indication, element_name)
    if type(indication) ~= "string" or indication == "" then return nil end
    for key, value in string.gmatch(
            indication, "-----------------------------------------\n([^\n]+)\n([^\n]*)\n") do
        if key == element_name then return value end
    end
    return nil
end

return function(display)
    if type(list_indication) ~= "function" then return end
    local ok, indication = pcall(list_indication, display)
    if not ok or type(indication) ~= "string" or indication == "" then return end
    indication = string.gsub(indication, "\r", "")
    local gun_label = trim(indication_value(indication, "GUN_AA_label"))
    local weapon_type = trim(indication_value(indication, "AA_Weapon_type"))
    local weapon_count = trim(indication_value(indication, "AA_Weapon_count"))
    return gun_label, weapon_type, weapon_count
end
