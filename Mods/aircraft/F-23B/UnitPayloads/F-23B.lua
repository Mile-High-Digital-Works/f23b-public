-- SPDX-License-Identifier: MIT
-- Hornet-recognized logical stations: door rails 1/9, door mounts 4/6, roof trapezes 2/3/7.
local AIM9X = "{F23B-AIM9X-BLOCKII}"
local AIM120C = "{40EF17B7-F508-45de-8566-6FFECC0C1AB8}"
local MALICE = "{F23B-AIM424-MALICE}"
local HARM = "{F23B-AGM88G}"
-- Stock weapons need no helper, so these presets work on every DCS build.
local STOCK_AIM9X = "{5CE2FF2A-645A-4197-B48D-8720AC69394F}"
local GBU38 = "{GBU-38}"
local GBU32 = "{GBU_32_V_2B}"
local tasks = { [1] = 11, [2] = 10, [3] = 18, [4] = 19 }
-- CAS 31, ground attack 32, pinpoint strike 33, runway attack 34.
local strike_tasks = { [1] = 32, [2] = 33, [3] = 31, [4] = 34 }
-- The SEAD preset also lists task 29 (SEAD), so the mission editor offers it for SEAD groups.
local sead_tasks = { [1] = 29, [2] = 11, [3] = 10, [4] = 18, [5] = 19 }
-- Campaign generators look up CAP, SEAD and DEAD by name. DCS shows displayName.

local unitPayloads = {
    ["name"] = "F-23B",
    ["payloads"] = {
        [1] = {
            ["name"] = "CAP",
            ["displayName"] = "Air Superiority (2x AIM-9X Block II + 3x AIM-424 MALICE)",
            ["pylons"] = {
                [1] = { ["CLSID"] = AIM9X, ["num"] = 1 },
                [2] = { ["CLSID"] = MALICE, ["num"] = 2 },
                [3] = { ["CLSID"] = MALICE, ["num"] = 4 },
                [4] = { ["CLSID"] = MALICE, ["num"] = 6 },
                [5] = { ["CLSID"] = AIM9X, ["num"] = 9 }
            },
            ["tasks"] = tasks
        },
        [2] = {
            ["name"] = "Air Superiority (2x AIM-9X Block II + 3x AIM-120C)",
            ["pylons"] = {
                [1] = { ["CLSID"] = AIM9X, ["num"] = 1 },
                [2] = { ["CLSID"] = AIM120C, ["num"] = 2 },
                [3] = { ["CLSID"] = AIM120C, ["num"] = 4 },
                [4] = { ["CLSID"] = AIM120C, ["num"] = 6 },
                [5] = { ["CLSID"] = AIM9X, ["num"] = 9 }
            },
            ["tasks"] = tasks
        },
        [3] = {
            ["name"] = "Within Visual Range (2x AIM-9X Block II)",
            ["pylons"] = {
                [1] = { ["CLSID"] = AIM9X, ["num"] = 1 },
                [2] = { ["CLSID"] = AIM9X, ["num"] = 9 }
            },
            ["tasks"] = tasks
        },
        [4] = {
            ["name"] = "SEAD",
            ["displayName"] = "SEAD (2x AIM-9X Block II + 2x AIM-424 MALICE + 3x AGM-88G)",
            ["pylons"] = {
                [1] = { ["CLSID"] = AIM9X, ["num"] = 1 },
                [2] = { ["CLSID"] = HARM, ["num"] = 2 },
                [3] = { ["CLSID"] = HARM, ["num"] = 3 },
                [4] = { ["CLSID"] = MALICE, ["num"] = 4 },
                [5] = { ["CLSID"] = MALICE, ["num"] = 6 },
                [6] = { ["CLSID"] = HARM, ["num"] = 7 },
                [7] = { ["CLSID"] = AIM9X, ["num"] = 9 }
            },
            ["tasks"] = sead_tasks
        },
        [5] = {
            ["name"] = "DEAD",
            ["displayName"] = "DEAD (2x AIM-9X Block II + 2x AIM-424 MALICE + 3x AGM-88G)",
            ["pylons"] = {
                [1] = { ["CLSID"] = AIM9X, ["num"] = 1 },
                [2] = { ["CLSID"] = HARM, ["num"] = 2 },
                [3] = { ["CLSID"] = HARM, ["num"] = 3 },
                [4] = { ["CLSID"] = MALICE, ["num"] = 4 },
                [5] = { ["CLSID"] = MALICE, ["num"] = 6 },
                [6] = { ["CLSID"] = HARM, ["num"] = 7 },
                [7] = { ["CLSID"] = AIM9X, ["num"] = 9 }
            },
            ["tasks"] = { 29 }
        },
        [6] = {
            ["name"] = "Stock Air Superiority (2x AIM-9X + 3x AIM-120C)",
            ["pylons"] = {
                [1] = { ["CLSID"] = STOCK_AIM9X, ["num"] = 1 },
                [2] = { ["CLSID"] = AIM120C, ["num"] = 2 },
                [3] = { ["CLSID"] = AIM120C, ["num"] = 4 },
                [4] = { ["CLSID"] = AIM120C, ["num"] = 6 },
                [5] = { ["CLSID"] = STOCK_AIM9X, ["num"] = 9 }
            },
            ["tasks"] = tasks
        },
        [7] = {
            ["name"] = "Strike",
            ["displayName"] = "Strike (2x AIM-9X Block II + 2x AIM-424 MALICE + 3x GBU-38 JDAM)",
            ["pylons"] = {
                [1] = { ["CLSID"] = AIM9X, ["num"] = 1 },
                [2] = { ["CLSID"] = GBU38, ["num"] = 2 },
                [3] = { ["CLSID"] = GBU38, ["num"] = 3 },
                [4] = { ["CLSID"] = MALICE, ["num"] = 4 },
                [5] = { ["CLSID"] = MALICE, ["num"] = 6 },
                [6] = { ["CLSID"] = GBU38, ["num"] = 7 },
                [7] = { ["CLSID"] = AIM9X, ["num"] = 9 }
            },
            ["tasks"] = strike_tasks
        },
        [8] = {
            ["name"] = "Stock Strike (2x AIM-9X + 2x AIM-120C + 3x GBU-38 JDAM)",
            ["pylons"] = {
                [1] = { ["CLSID"] = STOCK_AIM9X, ["num"] = 1 },
                [2] = { ["CLSID"] = GBU38, ["num"] = 2 },
                [3] = { ["CLSID"] = GBU38, ["num"] = 3 },
                [4] = { ["CLSID"] = AIM120C, ["num"] = 4 },
                [5] = { ["CLSID"] = AIM120C, ["num"] = 6 },
                [6] = { ["CLSID"] = GBU38, ["num"] = 7 },
                [7] = { ["CLSID"] = STOCK_AIM9X, ["num"] = 9 }
            },
            ["tasks"] = strike_tasks
        },
        [9] = {
            ["name"] = "Stock Heavy Strike (2x AIM-9X + 2x GBU-32 JDAM)",
            ["pylons"] = {
                [1] = { ["CLSID"] = STOCK_AIM9X, ["num"] = 1 },
                [2] = { ["CLSID"] = GBU32, ["num"] = 3 },
                [3] = { ["CLSID"] = GBU32, ["num"] = 7 },
                [4] = { ["CLSID"] = STOCK_AIM9X, ["num"] = 9 }
            },
            ["tasks"] = strike_tasks
        }
    },
    ["unitType"] = "F-23B"
}
return unitPayloads
