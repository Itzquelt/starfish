--!strict
-- Starfish — Standalone F12 Save-Safe Side-Card UI (v1.0.0)
-- SPDX-License-Identifier: MIT

local UI = require("ui_kit")
local Draw = UI.draw
local SilkFont = require("starfish_silkscreen_font")

local TOGGLE_KEY = "F12"

-- Binary-verified natives
local NATIVE_PLAYER_PED_ID        = "0x6471F11FF69D8A77" -- (-> h)
local NATIVE_GET_ENTITY_COORDS    = "0x6C660BB25792A0F9" -- (h -> v3)
local NATIVE_DOES_ENTITY_EXIST    = "ENTITY::DOES_ENTITY_EXIST" -- (h -> b)
local NATIVE_GET_PLAYER_CHAR_HASH = "PLAYER::_GET_PLAYER_CHARACTER_HASH" -- (i32 -> u32)

-- Character hashes
local PERSCHAR_A = 0x072B3FF4
local PERSCHAR_B = 0xD058819F

-- Verified garment state hashes
local DEFAULT_STATE_HASH  = 0x44E21C90 -- "base"
local FOOTWEAR_STATE_HASH = 0x1E2F0834 -- footwear state (renders real footpaws on 0x37D14207)

-- Per-item state overrides when a garment requires a specific state hash.
-- 0x37D14207 uses 0x1E2F0834 (renders real footpaws); 0xA839D1AC only accepts 0x44E21C90.
local ITEM_STATE_OVERRIDES: { [number]: number } = {
    [0x37D14207] = FOOTWEAR_STATE_HASH,
    [0xA839D1AC] = DEFAULT_STATE_HASH,
}

local DEFAULT_CAM_HASH = vise.joaat("DEFAULT_SCRIPTED_CAMERA")
local ROT_ORDER_ZYX    = 2

-- Palette: monochrome black & white
local COLOR_BG       = { 12, 12, 14, 0.90 }
local COLOR_ROW_SEL  = { 255, 255, 255, 0.13 }
local COLOR_ACCENT   = { 255, 255, 255, 0.95 }
local COLOR_DIVIDER  = { 255, 255, 255, 0.12 }
local COLOR_TEXT     = { 245, 245, 247, 1.0 }
local COLOR_MUTED    = { 165, 165, 172, 1.0 }
local COLOR_DIM      = { 115, 115, 122, 1.0 }
local COLOR_KEY_BG   = { 255, 255, 255, 0.14 }
local COLOR_KEY_TEXT = { 240, 240, 245, 1.0 }

-- Layout (1920x1080 UI units)
local CARD_X = 40
local CARD_Y = 40
local CARD_W = 530
local PAD_X  = 22
local ROW_H  = 40

local PART_ORDER = { "head", "torso", "hands", "feet", "tail" }

local PART_LABELS: { [string]: string } = {
    head  = "Head",
    torso = "Body",
    hands = "Paws",
    feet  = "Feet",
    tail  = "Tail",
}

local PRESET_ORDER = { "full_suit", "partial", "mini_partial" }
local PRESET_LABELS: { [string]: string } = {
    full_suit    = "Full Suit",
    partial      = "Partial",
    mini_partial = "Mini Partial",
    custom       = "Custom",
}

-- yawOff = 180 places the camera directly IN FRONT of the character; 0 = behind.
-- sideShift shifts camera + focus target left so the body sits cleanly right of the F12 card.
local PREVIEW_OFFSETS: { [string]: { dist: number, height: number, lookZ: number, yawOff: number, pitch: number, fov: number, sideShift: number } } = {
    overview = { dist = 2.65, height = 0.10,  lookZ = 0.05,  yawOff = 180.0, pitch = 0.0, fov = 45.0, sideShift = 0.32 },
    head     = { dist = 1.40, height = 0.68,  lookZ = 0.68,  yawOff = 180.0, pitch = 0.0, fov = 40.0, sideShift = 0.16 },
    torso    = { dist = 2.65, height = 0.10,  lookZ = 0.05,  yawOff = 180.0, pitch = 0.0, fov = 45.0, sideShift = 0.32 },
    hands    = { dist = 1.65, height = 0.05,  lookZ = 0.05,  yawOff = 148.0, pitch = 0.0, fov = 40.0, sideShift = 0.20 },
    feet     = { dist = 1.55, height = -0.65, lookZ = -0.82, yawOff = 158.0, pitch = 0.0, fov = 38.0, sideShift = 0.18 },
    tail     = { dist = 1.95, height = -0.05, lookZ = -0.10, yawOff = 165.0, pitch = 0.0, fov = 44.0, sideShift = 0.24 },
}

-- Verified complete suits.
local SUITS = {
    {
        id = "fox_orange",
        displayName = "Fox (Orange)",
        presets = {
            full_suit = { "head", "torso", "hands", "feet", "tail" },
            partial   = { "head", "hands", "feet", "tail" },
            mini_partial = { "head" },
        },
        parts = {
            head  = { hash = 0xC69879C5 },
            torso = { hash = 0x6DF7E091 },
            hands = { hash = 0xECD49679 },
            feet  = { hash = 0x37D14207 },
            tail  = { hash = 0x918A3C27 },
        },
    },
    {
        id = "fox_black",
        displayName = "Fox (Black)",
        presets = {
            full_suit = { "head", "torso", "hands", "feet", "tail" },
            partial   = { "head", "hands", "feet", "tail" },
            mini_partial = { "head" },
        },
        parts = {
            head  = { hash = 0xB6F2DA7A },
            torso = { hash = 0x6DF7E091 },
            hands = { hash = 0xECD49679 },
            feet  = { hash = 0x37D14207 },
            tail  = { hash = 0x918A3C27 },
        },
    },
    {
        id = "lion",
        displayName = "Lion",
        presets = {
            full_suit = { "head", "torso", "hands", "feet", "tail" },
            partial   = { "head", "hands", "tail" },
            mini_partial = { "head" },
        },
        parts = {
            head  = { hash = 0xF253EF95 },
            torso = { hash = 0x6DF7E091 },
            hands = { hash = 0xECD49679 },
            feet  = { hash = 0x37D14207 },
            tail  = { hash = 0x918A3C27 },
        },
    },
}

-- Verified live COutfitItem tint/mask profiles pushed to starfish_tint.asi via
-- vise.storage.set("tint_state", ...) -> scripts/.data/starfish.json.
-- Keeps Fox (Orange), Fox (Black), and Lion independent on free-roam-safe
-- catalog-0 item hashes (0x6DF7E091, 0xECD49679, 0x37D14207, 0x918A3C27).
local SUIT_TINT_PROFILES: { [string]: { any } } = {
    fox_orange = {
        { hash = "0x6DF7E091", tint = "0x1A5E6FBF", c = { 57, 6, 0 }, mask = "0x3FC56B4FA767CE5D" },
        { hash = "0xECD49679", tint = "0x1A5E6FBF", c = { 0, 0, 6 },  mask = "0x8D81FE2172E7F58F" },
        { hash = "0x37D14207", tint = "0x1A5E6FBF", c = { 0, 0, 0 },  mask = "0x0" },
        { hash = "0x918A3C27", tint = "0x1A5E6FBF", c = { 57, 6, 0 }, mask = "0x0" },
    },
    fox_black = {
        { hash = "0x6DF7E091", tint = "0x1A5E6FBF", c = { 0, 0, 0 }, mask = "0x0" },
        { hash = "0xECD49679", tint = "0xA7C8D8E0", c = { 0, 0, 0 }, mask = "0x0" },
        { hash = "0x37D14207", tint = "0x1A5E6FBF", c = { 0, 0, 0 }, mask = "0x0" },
        { hash = "0x918A3C27", tint = "0x1A5E6FBF", c = { 0, 0, 0 }, mask = "0x0" },
    },
    lion = {
        { hash = "0x6DF7E091", tint = "0x1A5E6FBF", c = { 233, 232, 232 }, mask = "0xCEE782E8C7E76249" },
        { hash = "0xECD49679", tint = "0x1A5E6FBF", c = { 233, 0, 0 },     mask = "0x89E32AED7F044C11" },
        { hash = "0x37D14207", tint = "0x1A5E6FBF", c = { 233, 0, 0 },     mask = "0x82A1545E8EA811FE" },
        { hash = "0x918A3C27", tint = "0x385E3F0D", c = { 233, 0, 0 },     mask = "0x1F403ED8E96891B0" },
    },
}

local CUSTOM_HEADS: { { name: string, hash: number } } = {
    { name = "Black Fox",       hash = 0xB6F2DA7A },
    { name = "Orange Fox",      hash = 0xC69879C5 },
    { name = "Blk/Brn Fox",     hash = 0x73A62CB1 },
    { name = "Lion",            hash = 0xF253EF95 },
    { name = "Rabbit",          hash = 0x04912531 },
}

local CUSTOM_PATTERNS: { [string]: { { name: string, mask: string, tint: string } } } = {
    torso = {
        { name = "Plain", mask = "0x0",                tint = "0x1A5E6FBF" },
        { name = "Stars", mask = "0x3FC56B4FA767CE5D", tint = "0x1A5E6FBF" },
        { name = "Lion",  mask = "0xCEE782E8C7E76249", tint = "0x1A5E6FBF" },
    },
    hands = {
        { name = "Plain",  mask = "0x0",                tint = "0x1A5E6FBF" },
        { name = "Tipped", mask = "0x8D81FE2172E7F58F", tint = "0x1A5E6FBF" },
        { name = "Lion",   mask = "0x89E32AED7F044C11", tint = "0x1A5E6FBF" },
    },
    feet = {
        { name = "Plain", mask = "0x0",                tint = "0x1A5E6FBF" },
        { name = "Lion",  mask = "0x82A1545E8EA811FE", tint = "0x1A5E6FBF" },
    },
    tail = {
        { name = "Plain", mask = "0x0",                tint = "0x1A5E6FBF" },
        { name = "Lion",  mask = "0x1F403ED8E96891B0", tint = "0x1A5E6FBF" },
    },
}

local CUSTOM_ZONE_LABELS: { [string]: { string } } = {
    torso = { "Primary", "Chest / Stars", "Sleeves / Shins" },
    hands = { "Wrist / Fur", "Claws / Pads", "Fingers" },
    feet  = { "Ankle / Fur", "Claws / Pads" },
    tail  = { "Main Tail", "Tip / Accent" },
}

-- Exact 256-color ped_tint_garment_vibrant palette (row 12 of settings manifest).
-- Lua index (1..256) maps to game palette index (0..255).
local PALETTE_RGB: { { number } } = {
    {31,31,31}, {72,72,72}, {113,113,113}, {134,134,134}, {154,154,154}, {196,196,196}, {236,236,236}, {237,230,178},
    {237,214,178}, {236,203,177}, {236,177,177}, {236,177,208}, {202,176,235}, {171,171,238}, {173,208,236}, {174,234,237},
    {175,236,175}, {209,237,178}, {220,237,178}, {235,238,178}, {77,69,44}, {108,100,63}, {139,127,78}, {171,156,95},
    {187,175,126}, {204,196,158}, {244,231,168}, {241,221,122}, {239,208,76}, {237,198,35}, {193,161,29}, {148,125,26},
    {102,85,21}, {58,50,17}, {75,60,44}, {107,87,62}, {139,114,78}, {171,140,95}, {187,162,126}, {205,184,159},
    {242,215,171}, {238,194,125}, {235,172,81}, {229,153,39}, {187,122,33}, {143,96,27}, {98,67,22}, {54,38,18},
    {75,55,44}, {107,79,62}, {139,101,76}, {171,126,93}, {187,149,126}, {205,175,159}, {242,202,171}, {237,170,126},
    {234,141,80}, {227,113,37}, {186,92,31}, {141,72,27}, {98,50,20}, {74,43,45}, {54,31,18}, {75,51,44},
    {107,72,62}, {139,91,76}, {171,111,93}, {187,141,126}, {205,167,159}, {242,191,171}, {237,152,126}, {234,118,80},
    {227,82,37}, {186,66,31}, {141,51,27}, {98,38,20}, {74,43,50}, {77,33,31}, {99,56,53}, {128,62,59},
    {161,75,67}, {199,86,78}, {206,120,112}, {213,147,144}, {222,100,100}, {218,58,58}, {221,13,13}, {178,14,14},
    {137,16,16}, {94,15,15}, {65,7,7}, {76,46,63}, {100,70,87}, {129,83,108}, {160,99,130}, {194,118,157},
    {211,150,181}, {225,180,203}, {215,136,175}, {202,98,152}, {192,60,128}, {155,51,105}, {121,43,84}, {84,33,59},
    {56,20,38}, {62,43,74}, {90,63,108}, {113,77,138}, {139,91,170}, {161,125,186}, {186,158,204}, {211,179,229},
    {184,136,214}, {160,96,203}, {139,57,189}, {111,47,154}, {87,39,120}, {60,28,83}, {32,17,53}, {50,43,74},
    {71,63,108}, {85,75,138}, {107,92,168}, {136,124,183}, {164,156,202}, {186,176,226}, {148,133,212}, {112,94,198},
    {77,54,186}, {63,47,151}, {52,39,118}, {37,29,84}, {24,21,51}, {39,51,79}, {58,73,114}, {70,88,143},
    {84,107,177}, {117,135,190}, {151,166,207}, {167,187,241}, {123,154,241}, {81,126,239}, {38,91,239}, {34,82,193},
    {29,62,148}, {23,45,104}, {11,26,67}, {39,64,79}, {58,91,114}, {70,113,143}, {84,138,177}, {117,160,190},
    {151,184,207}, {167,212,241}, {123,194,241}, {81,179,239}, {38,159,239}, {34,135,193}, {29,102,148}, {23,71,104},
    {11,44,67}, {46,70,72}, {68,101,104}, {83,127,131}, {101,157,162}, {130,174,178}, {161,194,197}, {180,226,230},
    {144,217,222}, {109,208,213}, {73,196,205}, {62,162,166}, {50,124,128}, {37,86,90}, {49,74,49}, {66,104,66},
    {83,131,83}, {100,161,100}, {130,178,130}, {161,197,161}, {178,229,178}, {141,220,141}, {105,211,105}, {69,200,69},
    {59,165,59}, {47,126,47}, {36,89,36}, {19,57,19}, {64,74,49}, {86,104,68}, {109,131,83}, {132,162,101},
    {156,178,130}, {181,197,161}, {207,239,169}, {189,220,151}, {168,213,116}, {146,204,82}, {119,172,60}, {95,133,47},
    {65,95,34}, {40,55,24}, {65,72,47}, {93,103,67}, {120,133,83}, {146,164,101}, {167,182,132}, {189,201,163},
    {224,238,186}, {207,229,150}, {195,222,116}, {176,213,79}, {146,174,67}, {111,133,52}, {78,93,38}, {43,55,17},
    {71,73,47}, {101,103,67}, {129,133,83}, {159,164,103}, {178,182,132}, {198,201,163}, {236,239,187}, {229,232,151},
    {218,225,118}, {209,216,82}, {171,176,69}, {130,135,54}, {91,94,39}, {52,55,17}, {204,184,158}, {199,177,151},
    {224,181,140}, {203,174,120}, {186,155,125}, {207,154,108}, {181,140,97}, {172,125,66}, {140,98,52}, {167,116,70},
    {189,100,45}, {152,69,46}, {120,61,46}, {121,72,52}, {120,62,36}, {55,45,40}, {69,57,49}, {83,45,15},
    {101,56,20}, {131,84,30}, {137,87,31}, {182,126,43}, {175,117,43}, {61,17,5}, {56,17,5}, {57,18,5},
}

local PALETTE_GRID_ORDER: { number } = {
    0,1,2,3,4,124,110,68,231,179,53,166,125,230,39,193,
    207,25,111,221,5,97,180,9,167,8,17,18,7,208,222,6,
    10,84,86,85,87,88,89,90,83,77,79,78,81,82,80,242,
    74,253,241,64,73,63,75,66,70,254,72,65,67,71,255,69,
    243,244,245,48,62,52,49,240,60,58,59,56,55,50,57,246,
    51,54,247,248,235,239,232,234,236,34,238,250,249,35,47,237,
    252,44,38,36,42,46,37,45,251,43,41,40,233,20,32,23,
    24,22,30,33,29,28,31,21,26,27,223,226,19,225,228,217,
    227,224,216,229,220,218,219,210,204,212,213,214,211,203,209,202,
    205,206,215,188,199,195,194,192,190,196,198,197,201,191,200,189,
    16,181,182,183,178,184,177,176,185,175,186,174,187,171,15,169,
    172,168,170,173,161,164,165,163,162,157,147,155,158,153,156,154,
    159,152,148,160,151,149,150,14,143,133,141,144,145,139,138,134,
    146,142,140,136,137,135,13,132,131,129,121,130,127,128,120,126,
    122,123,119,118,12,117,109,107,116,113,115,106,108,105,112,114,
    92,91,93,102,11,99,101,100,95,103,96,94,104,98,76,61,
}

local function paletteColorRgba(gameIdx: number, alpha: number?): { number }
    local rgb = PALETTE_RGB[(gameIdx % 256) + 1] or { 31, 31, 31 }
    return { rgb[1], rgb[2], rgb[3], alpha or 1.0 }
end

local function paletteHex(gameIdx: number): string
    local rgb = PALETTE_RGB[(gameIdx % 256) + 1] or { 31, 31, 31 }
    return string.format("#%02X%02X%02X", rgb[1], rgb[2], rgb[3])
end

local function gridPosForPaletteIndex(gameIdx: number): number
    for pos, idx in ipairs(PALETTE_GRID_ORDER) do
        if idx == gameIdx then
            return pos
        end
    end
    return 1
end

local customState = {
    headIdx = 1, -- 0xB6F2DA7A (Black Fox base)
    patterns = {
        torso = 1, -- Plain (stock black base)
        hands = 1, -- Plain (stock black base)
        feet  = 1, -- Plain (stock black base)
        tail  = 1, -- Plain (stock black base)
    },
    colors = {
        torso = { 0, 0, 0 },
        hands = { 0, 0, 0 },
        feet  = { 0, 0, 0 },
        tail  = { 0, 0, 0 },
    },
}

local activeModeByChar: { [number]: string } = {} -- "default" | "custom"
local colorGridCursor = 1 -- 1..256 grid swatch, 257 = Apply button, 258 = Back button
local activeColorPart = "torso"
local activeColorZone = 1 -- 1..3

local function buildCustomTintItems(): { any }
    local out = {}
    local parts = {
        { key = "torso", hash = "0x6DF7E091" },
        { key = "hands", hash = "0xECD49679" },
        { key = "feet",  hash = "0x37D14207" },
        { key = "tail",  hash = "0x918A3C27" },
    }
    for _, info in ipairs(parts) do
        local pats = CUSTOM_PATTERNS[info.key]
        local pat = pats[customState.patterns[info.key] or 1] or pats[1]
        local cols = customState.colors[info.key]
        table.insert(out, {
            hash = info.hash,
            tint = pat.tint,
            c = { cols[1], cols[2], cols[3] },
            mask = pat.mask,
        })
    end
    return out
end

local function log(msg: string)
    if vise and type(vise.log) == "function" then
        vise.log("[Starfish] " .. msg)
    end
end

local function syncCustomTintState()
    if not vise or not vise.storage or type(vise.storage.set) ~= "function" then
        return
    end
    local items = buildCustomTintItems()
    local ok, err = pcall(vise.storage.set, "tint_state", {
        profile = "custom",
        items = items,
    })
    if ok then
        log("tint sync -> custom")
    else
        log("tint sync FAILED (custom): " .. tostring(err))
    end
end

local function syncTintState(suitId: string)
    if not vise or not vise.storage or type(vise.storage.set) ~= "function" then
        return
    end
    local items = SUIT_TINT_PROFILES[suitId]
    if items == nil then
        return
    end
    local ok, err = pcall(vise.storage.set, "tint_state", {
        profile = suitId,
        items = items,
    })
    if ok then
        log("tint sync -> " .. suitId)
    else
        log("tint sync FAILED (" .. suitId .. "): " .. tostring(err))
    end
end

-- All known overlay hashes to strip before inserting a new suit (prevents duplicate-item rejections).
local ALL_OVERLAY_HASHES: { number } = {
    0xC69879C5, 0xB6F2DA7A, 0x73A62CB1, 0xF253EF95, 0x04912531, -- heads
    0x6DF7E091, 0xF8D36144, 0x408405AA, 0x1A63CD8E, 0x696F8CD4, 0xAD37E894, -- bodies
    0xECD49679, 0x31E1A092, 0xD33C31B3, 0xBC12DBD9,             -- hands
    0x37D14207, 0x07E75FF4, 0xA839D1AC,                         -- feet
    0x918A3C27, 0x7FE398DA, 0x5424B945,                         -- tail
}

type RowItem = {
    label: string,
    value: string?,
    kind: string, -- "action" | "toggle" | "choice" | "submenu"
    focusKey: string?,
    swatch: { number }?,
    onEnter: (() -> ())?,
    onLeft: (() -> ())?,
    onRight: (() -> ())?,
}

-- Module-local state (_G is read-only in VISE Luau).
-- Per-character save-safe state tables (keyed by PLAYER::_GET_PLAYER_CHARACTER_HASH)
local savedOriginalByChar: { [number]: number } = {}
local activeAppliedColByChar: { [number]: number } = {}
local suitAppliedByChar: { [number]: boolean } = {}
local resnapshotDelayByChar: { [number]: number } = {}
local suitIndexByChar: { [number]: number } = {
    [PERSCHAR_A] = 1, -- Fox (Orange)
    [PERSCHAR_B] = 2, -- Fox (Black) — distinct default avoids shared-head streaming drop
}
local presetByChar: { [number]: string } = {}
local partEnabledByChar: { [number]: { [string]: boolean } } = {}
local lastHeadHashByChar: { [number]: number } = {}

local delayedRelease: { { col: number, remaining: number } } = {}

local pendingApply: {
    collection: number,
    ped: string,
    charHash: number,
    label: string,
    keepCollection: boolean,
    isRestore: boolean?,
    isTailStrip: boolean?,
    elapsed: number,
}? = nil

-- Short debounce after cycleSuit() so starfish_tint.asi picks up starfish.json
-- before the game reads COutfitItem records to build the appearance request.
local pendingSuitSwapTimer: number? = nil
local pendingSuitSwapStage: string? = nil -- "wait" | "settle" | "settle_equip" | "reapply_tail"
local pendingSuitSwapLabel: string? = nil
local SUIT_SWAP_COOLDOWN_SEC = 1.0

local previewCam: number? = nil
local previewCamActive = false
local previewCamPos = { x = 0.0, y = 0.0, z = 0.0 }
local previewCamRot = { pitch = 0.0, roll = 0.0, yaw = 0.0 }
local previewCamFov = 45.0
local previewOrbitYaw = 0.0
local previewOrbitHeight = 0.0
local hoveredFocusKey = "overview"

local state = {
    open = false,
    page = "main", -- "main" | "custom" | "custom_part" | "color"
    activePartKey = "feet",
    selected = 1,
    status = "Ready (" .. TOGGLE_KEY .. ")",
}

-- ---------------------------------------------------------------------------
-- Delayed collection release queue (prevents streaming/eviction flicker)
-- ---------------------------------------------------------------------------

local function scheduleRelease(col: number, delaySec: number?)
    table.insert(delayedRelease, { col = col, remaining = delaySec or 2.5 })
end

local function tickDelayedRelease(dt: number)
    local i = #delayedRelease
    while i >= 1 do
        local entry = delayedRelease[i]
        entry.remaining -= dt
        if entry.remaining <= 0 then
            pcall(vise.native.call, "MISC::_RELEASE_OUTFIT_COLLECTION", "u32->", entry.col)
            table.remove(delayedRelease, i)
        end
        i -= 1
    end
end

local function flushDelayedRelease()
    for _, entry in ipairs(delayedRelease) do
        pcall(vise.native.call, "MISC::_RELEASE_OUTFIT_COLLECTION", "u32->", entry.col)
    end
    delayedRelease = {}
end

-- ---------------------------------------------------------------------------
-- Silkscreen font renderer
-- ---------------------------------------------------------------------------

local silkPic: any = nil
local silkTriedLoad = false

local function getSilkPic()
    if not silkTriedLoad then
        silkTriedLoad = true
        local ok, pic = pcall(Draw.picture, SilkFont.file, SilkFont.name)
        if ok and pic ~= nil then
            silkPic = pic
        end
    end
    return silkPic
end

local function decodeUtf8(text: string): { number }
    local out: { number } = {}
    local i, n = 1, #text
    while i <= n do
        local b = string.byte(text, i)
        if b < 0x80 then
            table.insert(out, b)
            i += 1
        elseif b < 0xE0 and i + 1 <= n then
            local b2 = string.byte(text, i + 1)
            table.insert(out, (b - 0xC0) * 64 + (b2 - 0x80))
            i += 2
        elseif b < 0xF0 and i + 2 <= n then
            local b2 = string.byte(text, i + 1)
            local b3 = string.byte(text, i + 2)
            table.insert(out, (b - 0xE0) * 4096 + (b2 - 0x80) * 64 + (b3 - 0x80))
            i += 3
        else
            table.insert(out, b)
            i += 1
        end
    end
    return out
end

local function measureText(text: string, size: number): number
    local pic = getSilkPic()
    if pic == nil then
        return Draw.measure(text, size)
    end
    local scale = size / SilkFont.size
    local w = 0
    for _, code in ipairs(decodeUtf8(text)) do
        local g = SilkFont.glyphs[code] or SilkFont.glyphs[63]
        if g ~= nil then
            w += g[7] * scale
        end
    end
    return w
end

local function drawText(text: string, x: number, y: number, opts: { size: number?, color: { number }?, align: string?, max_width: number? }?)
    local o = opts or {}
    local size = o.size or 16
    local pic = getSilkPic()
    if pic == nil then
        Draw.text(text, x, y, o)
        return
    end
    local scale = size / SilkFont.size
    local codes = decodeUtf8(text)
    if o.max_width ~= nil then
        local total = 0
        local cut: { number } = {}
        for _, code in ipairs(codes) do
            local g = SilkFont.glyphs[code] or SilkFont.glyphs[63]
            local adv = if g ~= nil then g[7] * scale else 0
            if total + adv > o.max_width then
                break
            end
            table.insert(cut, code)
            total += adv
        end
        codes = cut
    end

    local totalW = 0
    for _, code in ipairs(codes) do
        local g = SilkFont.glyphs[code] or SilkFont.glyphs[63]
        if g ~= nil then
            totalW += g[7] * scale
        end
    end

    local penX = x
    if o.align == "center" then
        penX = x - totalW / 2
    elseif o.align == "right" then
        penX = x - totalW
    end

    local aw, ah = SilkFont.width, SilkFont.height
    for _, code in ipairs(codes) do
        local g = SilkFont.glyphs[code] or SilkFont.glyphs[63]
        if g ~= nil then
            local gx, gy, gw, gh, xoff, yoff, adv = g[1], g[2], g[3], g[4], g[5], g[6], g[7]
            if gw > 0 and gh > 0 then
                Draw.image(
                    pic,
                    penX + xoff * scale,
                    y + yoff * scale,
                    gw * scale,
                    gh * scale,
                    o.color,
                    { gx / aw, gy / ah, (gx + gw) / aw, (gy + gh) / ah }
                )
            end
            penX += adv * scale
        end
    end
end

-- ---------------------------------------------------------------------------
-- Entity, character & per-character state helpers
-- ---------------------------------------------------------------------------

local function hasNative(name: string): boolean
    if not vise.native or type(vise.native.resolve) ~= "function" then
        return false
    end
    local ok, res = pcall(vise.native.resolve, name)
    return ok and type(res) == "string" and res ~= ""
end

local function pedExists(handle: string?): boolean
    if handle == nil or not vise.native or not vise.native.handle_valid then
        return false
    end
    if not vise.native.handle_valid(handle) then
        return false
    end
    local ok, exists = pcall(vise.native.call, NATIVE_DOES_ENTITY_EXIST, "h->b", handle)
    return ok and exists == true
end

local function getCurrentPlayerPed(): string?
    if not vise.native or not vise.native.available or not vise.native.available() then
        return nil
    end
    local ok, ped = pcall(vise.native.call, NATIVE_PLAYER_PED_ID, "->h")
    if ok and pedExists(ped) then
        return ped
    end
    return nil
end

local function getCurrentCharHash(): number
    local ok, ch = pcall(vise.native.call, NATIVE_GET_PLAYER_CHAR_HASH, "i32->u32", 0)
    if ok and type(ch) == "number" then
        return ch
    end
    return 0
end

local function charNameFromHash(h: number): string
    if h == PERSCHAR_A then
        return "Char A"
    elseif h == PERSCHAR_B then
        return "Char B"
    end
    return "Character"
end

local function getCharSuitIndex(ch: number): number
    local idx = suitIndexByChar[ch]
    if idx == nil or idx < 1 or idx > #SUITS then
        idx = if ch == PERSCHAR_B then 2 else 1
        suitIndexByChar[ch] = idx
    end
    return idx
end

local function getActiveSuit(ch: number?)
    local key = if ch ~= nil then ch else getCurrentCharHash()
    return SUITS[getCharSuitIndex(key)]
end

local function getCharPreset(ch: number): string
    local p = presetByChar[ch]
    if p == nil then
        p = "full_suit"
        presetByChar[ch] = p
    end
    return p
end

local function getCharPartEnabledMap(ch: number): { [string]: boolean }
    local map = partEnabledByChar[ch]
    if map == nil then
        map = {
            head = true,
            torso = true,
            hands = true,
            feet = true,
            tail = true,
        }
        partEnabledByChar[ch] = map
    end
    return map
end

local function getPartHash(ch: number, partKey: string): number?
    if activeModeByChar[ch] == "custom" and partKey == "head" then
        local entry = CUSTOM_HEADS[customState.headIdx] or CUSTOM_HEADS[1]
        return entry.hash
    end
    local suit = getActiveSuit(ch)
    local mapping = suit.parts[partKey]
    if mapping == nil then
        return nil
    end
    return mapping.hash
end

local function otherCharWearingHead(curChar: number, headHash: number?): string?
    if headHash == nil then
        return nil
    end
    for ch, h in pairs(lastHeadHashByChar) do
        if ch ~= curChar and suitAppliedByChar[ch] == true and h == headHash then
            return charNameFromHash(ch)
        end
    end
    return nil
end

-- ---------------------------------------------------------------------------
-- Preview camera (DEFAULT_SCRIPTED_CAMERA)
-- ---------------------------------------------------------------------------

local function clamp(v: number, lo: number, hi: number): number
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end

local function lerp(a: number, b: number, t: number): number
    return a + (b - a) * t
end

local function destroyPreviewCamera(reason: string?)
    if previewCam ~= nil then
        local cam = previewCam
        pcall(vise.native.call, "CAMERA::RENDER_SCRIPT_CAMS", "b,b,i32,b,b,i32->", false, true, 250, true, false, 0)
        local okEx, exists = pcall(vise.native.call, "CAMERA::DOES_CAM_EXIST", "i32->b", cam)
        if okEx and exists == true then
            pcall(vise.native.call, "CAMERA::SET_CAM_ACTIVE", "i32,b->", cam, false)
            pcall(vise.native.call, "CAMERA::DESTROY_CAM", "i32,b->", cam, false)
        end
        previewCam = nil
    end
    if previewCamActive then
        previewCamActive = false
        log("preview camera off" .. (reason and (" (" .. reason .. ")") or ""))
    end
    previewOrbitYaw = 0.0
    previewOrbitHeight = 0.0
end

local function readPadAxis(name: string): number
    if not vise or not vise.input or type(vise.input.pad_axis) ~= "function" then
        return 0.0
    end
    local ok, v = pcall(vise.input.pad_axis, name)
    if ok and type(v) == "number" then
        return v
    end
    return 0.0
end

local camCollisionEnabled = true
local camCollisionLoggedError = false
local camHitBuf  = buffer.create(16)
local camEndBuf  = buffer.create(32)
local camNormBuf = buffer.create(32)
local camEntBuf  = buffer.create(32)

-- Binary-verified 1.0.2.1 LOS probe (flags=17: static map + objects/props; ignores peds/vehicles).
local function resolveCameraCollision(
    ped: string,
    fx: number, fy: number, fz: number,
    tx: number, ty: number, tz: number
): (number, number, number)
    if not camCollisionEnabled then
        return tx, ty, tz
    end
    local rdx, rdy, rdz = tx - fx, ty - fy, tz - fz
    local rayLen = math.sqrt(rdx * rdx + rdy * rdy + rdz * rdz)
    if rayLen < 0.35 then
        return tx, ty, tz
    end
    local okStart, handle = pcall(
        vise.native.call,
        "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE",
        "v3,v3,i32,h,i32->i32",
        fx, fy, fz,
        tx, ty, tz,
        17,
        ped,
        4
    )
    if not okStart or type(handle) ~= "number" or handle == 0 then
        if not okStart and not camCollisionLoggedError then
            camCollisionLoggedError = true
            camCollisionEnabled = false
            log("camera collision probe disabled (start err): " .. tostring(handle))
        end
        return tx, ty, tz
    end
    buffer.fill(camHitBuf, 0, 0)
    buffer.fill(camEndBuf, 0, 0)
    local okRes, status = pcall(
        vise.native.call,
        "SHAPETEST::GET_SHAPE_TEST_RESULT",
        "i32,buf,buf,buf,buf,b->i32",
        handle,
        camHitBuf,
        camEndBuf,
        camNormBuf,
        camEntBuf,
        false
    )
    if not okRes then
        if not camCollisionLoggedError then
            camCollisionLoggedError = true
            camCollisionEnabled = false
            log("camera collision probe disabled (result err): " .. tostring(status))
        end
        return tx, ty, tz
    end
    if status == 2 and buffer.readi32(camHitBuf, 0) ~= 0 then
        local hx = buffer.readf32(camEndBuf, 0)
        local hy = buffer.readf32(camEndBuf, 4)
        local hz = buffer.readf32(camEndBuf, 8)
        local hdx, hdy, hdz = hx - fx, hy - fy, hz - fz
        local hitDist = math.sqrt(hdx * hdx + hdy * hdy + hdz * hdz)
        if hitDist > 0.05 and hitDist < rayLen then
            local safeDist = math.max(0.45, hitDist - 0.28)
            local t = safeDist / rayLen
            return fx + rdx * t, fy + rdy * t, fz + rdz * t
        end
    end
    return tx, ty, tz
end

local function computePreviewTarget(partKey: string): (boolean, number, number, number, number, number, number, number)
    local ped = getCurrentPlayerPed()
    if ped == nil then
        return false, 0, 0, 0, 0, 0, 0, 45
    end
    local okC, px, py, pz = pcall(vise.native.call, NATIVE_GET_ENTITY_COORDS, "h->v3", ped)
    if not okC or type(px) ~= "number" then
        return false, 0, 0, 0, 0, 0, 0, 45
    end
    local okH, heading = pcall(vise.native.call, "ENTITY::GET_ENTITY_HEADING", "h->f32", ped)
    local yawBase = if okH and type(heading) == "number" then heading else 0.0
    local off = PREVIEW_OFFSETS[partKey] or PREVIEW_OFFSETS["torso"]
    local ang = math.rad(yawBase + off.yawOff + previewOrbitYaw)
    local cx = px + math.sin(ang) * off.dist
    local cy = py - math.cos(ang) * off.dist
    local cz = pz + off.height + previewOrbitHeight
    local focusZ = pz + (off.lookZ or off.height * 0.35)
    local dx = px - cx
    local dy = py - cy
    local dz = focusZ - cz
    local distXY = math.sqrt(dx * dx + dy * dy)
    -- Shift both camera and look target to the camera's left so the character
    -- sits cleanly to the right of the left-side F12 menu card.
    local shift = off.sideShift or 0.0
    if shift ~= 0.0 and distXY > 0.001 then
        local rightX = dy / distXY
        local rightY = -dx / distXY
        cx -= rightX * shift
        cy -= rightY * shift
    end
    -- Pull camera in smoothly before walls/objects so it never clips geometry.
    cx, cy, cz = resolveCameraCollision(ped, px, py, focusZ, cx, cy, cz)
    local yaw = math.deg(math.atan2(-dx, dy))
    local pitch = clamp(math.deg(math.atan2(dz, math.max(distXY, 0.001))) + off.pitch, -89.0, 89.0)
    return true, cx, cy, cz, pitch, 0.0, yaw, off.fov
end

local function ensurePreviewCamera(): boolean
    if previewCam ~= nil then
        local okEx, exists = pcall(vise.native.call, "CAMERA::DOES_CAM_EXIST", "i32->b", previewCam)
        if okEx and exists == true then
            return true
        end
        previewCam = nil
        previewCamActive = false
    end
    local okPos, gx, gy, gz = pcall(vise.native.call, "CAMERA::GET_GAMEPLAY_CAM_COORD", "->v3")
    local ox, oy, oz = 0.0, 0.0, 0.0
    if okPos and type(gx) == "number" then
        ox, oy, oz = gx, gy, gz
    end
    local okR, rx, ry, rz = pcall(vise.native.call, "CAMERA::GET_GAMEPLAY_CAM_ROT", "i32->v3", ROT_ORDER_ZYX)
    local pitch, roll, yaw = 0.0, 0.0, 0.0
    if okR and type(rx) == "number" then
        pitch, roll, yaw = math.deg(rx), math.deg(ry), math.deg(rz)
    end
    local okF, gfov = pcall(vise.native.call, "CAMERA::GET_GAMEPLAY_CAM_FOV", "->f32")
    local fov = if okF and type(gfov) == "number" then gfov else 50.0
    local okCam, cam = pcall(
        vise.native.call,
        "CAMERA::CREATE_CAMERA_WITH_PARAMS",
        "u32,v3,v3,f32,b,i32->i32",
        DEFAULT_CAM_HASH,
        ox, oy, oz,
        math.rad(pitch), math.rad(roll), math.rad(yaw),
        fov,
        true,
        ROT_ORDER_ZYX
    )
    if not okCam or type(cam) ~= "number" or cam == 0 then
        log("preview camera create failed: " .. tostring(cam))
        return false
    end
    previewCam = cam
    previewCamPos = { x = ox, y = oy, z = oz }
    previewCamRot = { pitch = pitch, roll = roll, yaw = yaw }
    previewCamFov = fov
    pcall(vise.native.call, "CAMERA::SET_CAM_ACTIVE", "i32,b->", cam, true)
    pcall(vise.native.call, "CAMERA::RENDER_SCRIPT_CAMS", "b,b,i32,b,b,i32->", true, true, 350, true, false, 0)
    previewCamActive = true
    log("preview camera on")
    return true
end

local function tickPreviewCamera(dt: number)
    local want = state.open
    if not want then
        if previewCamActive or previewCam ~= nil then
            destroyPreviewCamera("inactive")
        end
        return
    end
    if not ensurePreviewCamera() then
        return
    end
    -- Right-stick orbit (plus Q/E keyboard orbit) around the character
    local safeDt = math.max(dt, 0.001)
    local rx = readPadAxis("RX")
    local ry = readPadAxis("RY")
    if math.abs(rx) > 0.15 then
        previewOrbitYaw -= rx * 140.0 * safeDt
    end
    if math.abs(ry) > 0.15 then
        previewOrbitHeight = clamp(previewOrbitHeight - ry * 2.2 * safeDt, -0.95, 0.95)
    end
    if vise and vise.input and type(vise.input.is_down) == "function" then
        local okQ, qDown = pcall(vise.input.is_down, "Q")
        local okE, eDown = pcall(vise.input.is_down, "E")
        if okQ and qDown == true then
            previewOrbitYaw += 110.0 * safeDt
        end
        if okE and eDown == true then
            previewOrbitYaw -= 110.0 * safeDt
        end
    end

    local okT, cx, cy, cz, pitch, roll, yaw, fov = computePreviewTarget(hoveredFocusKey)
    if not okT then
        return
    end
    local alpha = clamp(1.0 - math.exp(-6.0 * math.max(dt, 0.001)), 0.0, 1.0)
    previewCamPos.x = lerp(previewCamPos.x, cx, alpha)
    previewCamPos.y = lerp(previewCamPos.y, cy, alpha)
    previewCamPos.z = lerp(previewCamPos.z, cz, alpha)
    local dyaw = ((yaw - previewCamRot.yaw + 540.0) % 360.0) - 180.0
    previewCamRot.yaw = previewCamRot.yaw + dyaw * alpha
    previewCamRot.pitch = lerp(previewCamRot.pitch, pitch, alpha)
    previewCamRot.roll = lerp(previewCamRot.roll, roll, alpha)
    previewCamFov = lerp(previewCamFov, fov, alpha)

    local cam = previewCam :: number
    pcall(vise.native.call, "CAMERA::SET_CAM_COORD", "i32,v3,b->", cam, previewCamPos.x, previewCamPos.y, previewCamPos.z, false)
    pcall(vise.native.call, "CAMERA::SET_CAM_ROT", "i32,v3,i32,b->", cam, math.rad(previewCamRot.pitch), math.rad(previewCamRot.roll), math.rad(previewCamRot.yaw), ROT_ORDER_ZYX, false)
    pcall(vise.native.call, "CAMERA::SET_CAM_FOV", "i32,f32->", cam, previewCamFov)
end

-- ---------------------------------------------------------------------------
-- Save-safe outfit collection pipeline (zero persistent wardrobe writes)
-- ---------------------------------------------------------------------------

local function formatPair(stateHash: number, itemHash: number): string
    return string.format("0x%08X%08X", stateHash, itemHash)
end

local function stateHashForPart(partKey: string, itemHash: number?): number
    if itemHash ~= nil and ITEM_STATE_OVERRIDES[itemHash] ~= nil then
        return ITEM_STATE_OVERRIDES[itemHash]
    end
    if partKey == "feet" then
        return FOOTWEAR_STATE_HASH
    end
    return DEFAULT_STATE_HASH
end

local function cancelPendingApply()
    local job = pendingApply
    pendingApply = nil
    if job ~= nil and not job.keepCollection then
        scheduleRelease(job.collection, 2.5)
    end
end

local function ensureOriginalOutfitSaved(ped: string, curChar: number): boolean
    if curChar == 0 then
        log("skip snapshot: current character hash is 0")
        return false
    end
    if savedOriginalByChar[curChar] ~= nil then
        return true
    end
    if suitAppliedByChar[curChar] == true then
        return false
    end
    local okReq, c = pcall(vise.native.call, "MISC::_REQUEST_OUTFIT_COLLECTION", "->u32")
    if not okReq or type(c) ~= "number" or (c % 65536) == 65535 then
        log("failed to request outfit collection for snapshot: " .. tostring(c))
        return false
    end
    local okCp, copied = pcall(vise.native.call, "MISC::_COPY_PED_OUTFIT_TO_COLLECTION", "h,u32->b", ped, c)
    if okCp and copied == true then
        savedOriginalByChar[curChar] = c
        log(string.format("saved untouched %s outfit collection %d (char=0x%08X)", charNameFromHash(curChar), c, curChar))
        return true
    end
    pcall(vise.native.call, "MISC::_RELEASE_OUTFIT_COLLECTION", "u32->", c)
    log("failed to copy original outfit collection: " .. tostring(copied))
    return false
end

local function applyCollectionToPed(
    collection: number,
    ped: string,
    charHash: number,
    label: string,
    keepCollection: boolean,
    isRestore: boolean?,
    isTailStrip: boolean?
): (boolean, string?)
    local okLd, loaded = pcall(vise.native.call, "VISE::_LOAD_OUTFIT_COLLECTION", "u32->b", collection)
    if not okLd or loaded ~= true then
        if not keepCollection then
            scheduleRelease(collection, 2.5)
        end
        return false, tostring(loaded)
    end
    cancelPendingApply()
    pendingApply = {
        collection = collection,
        ped = ped,
        charHash = charHash,
        label = label,
        keepCollection = keepCollection,
        isRestore = isRestore == true,
        isTailStrip = isTailStrip == true,
        elapsed = 0.0,
    }
    state.status = "Streaming " .. label .. "..."
    return true, nil
end

local function tickPendingApply(dt: number)
    local job = pendingApply
    if job == nil then
        return
    end
    job.elapsed += dt
    local okApp, req = pcall(vise.native.call, "MISC::_GET_APPEARANCE_OF_OUTFIT_COLLECTION", "u32->h", job.collection)
    if okApp and req ~= nil and req ~= 0 then
        local okHas, loaded = pcall(vise.native.call, "MISC::_HAS_OUTFIT_REQUEST_LOADED", "h->b", req)
        if okHas and loaded == true then
            -- Never call PERSCHAR::_SET_PERSCHAR_OUTFIT or PED::_SET_PRESET_OUTFIT_FOR_PED (save-safety).
            local okApply = pcall(vise.native.call, "INVENTORY::_APPLY_INVENTORY_ITEM_TO_PED", "h,h,b->b", job.ped, req, false)
            pendingApply = nil
            if okApply and job.isRestore == true then
                local saved = savedOriginalByChar[job.charHash]
                if saved ~= nil then
                    scheduleRelease(saved, 2.5)
                    savedOriginalByChar[job.charHash] = nil
                end
                local activeCol = activeAppliedColByChar[job.charHash]
                if activeCol ~= nil then
                    scheduleRelease(activeCol, 2.5)
                    activeAppliedColByChar[job.charHash] = nil
                end
                suitAppliedByChar[job.charHash] = false
                lastHeadHashByChar[job.charHash] = nil
                resnapshotDelayByChar[job.charHash] = 1.0 -- settle window before re-snapshot
            elseif okApply then
                -- Keep active collection pinned while worn so meshes do not evict.
                local prevActive = activeAppliedColByChar[job.charHash]
                if prevActive ~= nil and prevActive ~= job.collection then
                    scheduleRelease(prevActive, 2.5)
                end
                activeAppliedColByChar[job.charHash] = job.collection
                suitAppliedByChar[job.charHash] = true
            end
            if not job.keepCollection and not (okApply and job.isRestore ~= true) then
                scheduleRelease(job.collection, 2.5)
            end
            local doneMsg = okApply and ("Equipped " .. job.label) or ("Equip failed: " .. job.label)
            if okApply and job.isTailStrip == true then
                pendingSuitSwapStage = "reapply_tail"
                pendingSuitSwapTimer = 0.08
                state.status = "Updating tail..."
                return
            end
            state.status = doneMsg
            log(doneMsg)
            return
        end
    end
    if job.elapsed >= 5.0 then
        cancelPendingApply()
        state.status = "Stream timed out (" .. job.label .. ")"
        log(state.status)
    end
end

local function prepareForSuitApply(): (string?, number)
    local curChar = getCurrentCharHash()
    if curChar == 0 then
        state.status = "Character hash unavailable"
        log("blocked: cannot apply without a valid character hash")
        return nil, 0
    end
    local ped = getCurrentPlayerPed()
    if ped == nil then
        state.status = "Player ped unavailable"
        return nil, 0
    end
    if not suitAppliedByChar[curChar] then
        if (resnapshotDelayByChar[curChar] or 0) > 0 then
            state.status = "Settling " .. charNameFromHash(curChar) .. " outfit (wait 1s)..."
            return nil, 0
        end
        if not ensureOriginalOutfitSaved(ped, curChar) then
            state.status = "Snapshot failed for " .. charNameFromHash(curChar)
            return nil, 0
        end
    end
    if savedOriginalByChar[curChar] == nil then
        state.status = "Snapshot missing for " .. charNameFromHash(curChar)
        log("blocked: refused to apply without untouched snapshot for " .. charNameFromHash(curChar))
        return nil, 0
    end
    return ped, curChar
end

local function copyCollectionItems(srcCol: number, dstCol: number): number
    if not hasNative("VISE::_GET_OUTFIT_COLLECTION_ITEM") then
        return 0
    end
    local copied = 0
    for idx = 0, 63 do
        local ok, val = pcall(vise.native.call, "VISE::_GET_OUTFIT_COLLECTION_ITEM", "i32,i32->u64", srcCol, idx)
        if not ok then
            break
        end
        local s = ""
        if type(val) == "string" then
            s = val
        elseif type(val) == "number" then
            s = string.format("0x%016X", val)
        end
        if s ~= "" and s ~= "0x0" and s ~= "0x0000000000000000" and s ~= "0" then
            local okIns, ins = pcall(vise.native.call, "MISC::_INSERT_OUTFIT_COLLECTION_ITEM", "u32,u64->b", dstCol, s)
            if okIns and ins == true then
                copied += 1
            end
        end
    end
    return copied
end

local function applyActiveSuit(skipTail: boolean?, alreadySynced: boolean?)
    pendingSuitSwapTimer = nil
    pendingSuitSwapStage = nil
    pendingSuitSwapLabel = nil
    if not hasNative("MISC::_REQUEST_OUTFIT_COLLECTION") or not hasNative("VISE::_LOAD_OUTFIT_COLLECTION") then
        state.status = "Outfit natives unavailable"
        return
    end
    local ped, curChar = prepareForSuitApply()
    if ped == nil then
        return
    end
    local suit = getActiveSuit(curChar)
    if alreadySynced ~= true then
        if activeModeByChar[curChar] == "custom" then
            syncCustomTintState()
        else
            syncTintState(suit.id)
        end
    end
    local enabledMap = getCharPartEnabledMap(curChar)

    local okReq, c = pcall(vise.native.call, "MISC::_REQUEST_OUTFIT_COLLECTION", "->u32")
    if not okReq or type(c) ~= "number" or (c % 65536) == 65535 then
        state.status = suit.displayName .. ": collection request failed"
        return
    end

    -- Seed from the untouched civilian snapshot when available so switching
    -- Full Suit -> Partial / Mini Partial (or toggling Body off) restores the
    -- original outfit underneath instead of leaving the character naked.
    local seeded = 0
    local savedCol = savedOriginalByChar[curChar]
    if savedCol ~= nil then
        seeded = copyCollectionItems(savedCol, c)
    end
    if seeded == 0 then
        local okCp, copied = pcall(vise.native.call, "MISC::_COPY_PED_OUTFIT_TO_COLLECTION", "h,u32->b", ped, c)
        if not okCp or copied ~= true then
            pcall(vise.native.call, "MISC::_RELEASE_OUTFIT_COLLECTION", "u32->", c)
            state.status = suit.displayName .. ": copy outfit failed"
            return
        end
    end

    -- Strip all known overlay hashes first to avoid duplicate-item rejections when switching suits.
    for _, h in ipairs(ALL_OVERLAY_HASHES) do
        pcall(vise.native.call, "MISC::_REMOVE_OUTFIT_COLLECTION_ITEM", "u32,u32->b", c, h)
    end

    local insertedCount = 0
    local activeHeadHash: number? = nil
    for _, partKey in ipairs(PART_ORDER) do
        if enabledMap[partKey] == true and not (skipTail == true and partKey == "tail") then
            local hash = getPartHash(curChar, partKey)
            if hash ~= nil then
                local stHash = stateHashForPart(partKey, hash)
                local pair = formatPair(stHash, hash)
                local okIns, ins = pcall(vise.native.call, "MISC::_INSERT_OUTFIT_COLLECTION_ITEM", "u32,u64->b", c, pair)
                if okIns and ins == true then
                    insertedCount += 1
                    if partKey == "head" then
                        activeHeadHash = hash
                    end
                    log(string.format("%s (%s) %s -> 0x%08X (state=0x%08X)", charNameFromHash(curChar), if activeModeByChar[curChar] == "custom" then "Custom" else suit.displayName, partKey, hash, stHash))
                else
                    log(string.format("%s (%s) %s insert failed: %s", charNameFromHash(curChar), suit.displayName, partKey, pair))
                end
            end
        end
    end

    if insertedCount == 0 then
        pcall(vise.native.call, "MISC::_RELEASE_OUTFIT_COLLECTION", "u32->", c)
        state.status = suit.displayName .. ": no parts inserted"
        return
    end

    lastHeadHashByChar[curChar] = activeHeadHash
    local labelName = if activeModeByChar[curChar] == "custom" then "Custom" else suit.displayName
    local label = string.format("%s (%d pcs)", labelName, insertedCount)
    local dupe = otherCharWearingHead(curChar, activeHeadHash)
    local okApp, why = applyCollectionToPed(c, ped, curChar, label, false, false, skipTail == true)
    if not okApp then
        state.status = "Load failed: " .. tostring(why)
    elseif dupe ~= nil then
        state.status = "Streaming " .. label .. " (" .. dupe .. " wears head)"
    end
end

local function resetOutfit()
    pendingSuitSwapTimer = nil
    pendingSuitSwapStage = nil
    pendingSuitSwapLabel = nil
    local ped = getCurrentPlayerPed()
    local curChar = getCurrentCharHash()
    activeModeByChar[curChar] = "default"
    if ped == nil then
        state.status = "Player ped unavailable"
        return
    end
    local savedCol = savedOriginalByChar[curChar]
    if savedCol == nil then
        state.status = "No snapshot for " .. charNameFromHash(curChar)
        log("resetOutfit: no untouched snapshot for " .. charNameFromHash(curChar))
        return
    end
    local ok, why = applyCollectionToPed(savedCol, ped, curChar, charNameFromHash(curChar) .. " original", true, true)
    if ok then
        log(string.format("restoring untouched %s outfit collection %d (char=0x%08X)", charNameFromHash(curChar), savedCol, curChar))
    else
        log("saved original outfit failed to load: " .. tostring(why))
        scheduleRelease(savedCol, 2.5)
        savedOriginalByChar[curChar] = nil
        state.status = "Reset failed (snapshot stale)"
    end
end

-- ---------------------------------------------------------------------------
-- Selection & UI state helpers
-- ---------------------------------------------------------------------------

local function applyPresetSelection(ch: number, presetName: string)
    local suit = getActiveSuit(ch)
    local list = suit.presets[presetName] or suit.presets.full_suit or {}
    local onSet: { [string]: boolean } = {}
    for _, k in ipairs(list) do
        onSet[k] = true
    end
    local emap = getCharPartEnabledMap(ch)
    for _, partKey in ipairs(PART_ORDER) do
        emap[partKey] = onSet[partKey] == true
    end
    presetByChar[ch] = presetName
end

local function cycleSuit(dir: number)
    local ch = getCurrentCharHash()
    activeModeByChar[ch] = "default"
    local cur = getCharSuitIndex(ch)
    local nextIdx = ((cur - 1 + dir) % #SUITS) + 1
    suitIndexByChar[ch] = nextIdx
    applyPresetSelection(ch, getCharPreset(ch))
    local suit = getActiveSuit(ch)
    if suitAppliedByChar[ch] then
        pendingSuitSwapStage = "wait"
        pendingSuitSwapLabel = suit.displayName
        pendingSuitSwapTimer = SUIT_SWAP_COOLDOWN_SEC
        state.status = string.format("Switching to %s (%.1fs)", suit.displayName, SUIT_SWAP_COOLDOWN_SEC)
    else
        pendingSuitSwapTimer = nil
        pendingSuitSwapStage = nil
        pendingSuitSwapLabel = nil
        syncTintState(suit.id)
        state.status = "Selected " .. suit.displayName .. " (Equip to apply)"
    end
    log(state.status)
end

local function cyclePreset(dir: number)
    local ch = getCurrentCharHash()
    local curPreset = getCharPreset(ch)
    local cur = 1
    for i, p in ipairs(PRESET_ORDER) do
        if p == curPreset then
            cur = i
            break
        end
    end
    local nextIdx = ((cur - 1 + dir) % #PRESET_ORDER) + 1
    local nextPreset = PRESET_ORDER[nextIdx]
    applyPresetSelection(ch, nextPreset)
    state.status = "Preset: " .. (PRESET_LABELS[nextPreset] or nextPreset)
    if suitAppliedByChar[ch] then
        applyActiveSuit()
    end
end

local function togglePart(partKey: string)
    local ch = getCurrentCharHash()
    local emap = getCharPartEnabledMap(ch)
    local nextOn = not (emap[partKey] == true)
    emap[partKey] = nextOn
    presetByChar[ch] = "custom"
    state.status = (PART_LABELS[partKey] or partKey) .. (nextOn and " ON" or " OFF")
    if suitAppliedByChar[ch] then
        applyActiveSuit()
    end
end

local function equipActiveSuitSynced()
    local curChar = getCurrentCharHash()
    local suit = getActiveSuit(curChar)
    if activeModeByChar[curChar] == "custom" then
        syncCustomTintState()
        pendingSuitSwapLabel = "Custom"
    else
        syncTintState(suit.id)
        pendingSuitSwapLabel = suit.displayName
    end
    -- Give starfish_tint.asi >3x its 50ms poll interval to update COutfitItem
    -- records BEFORE _REQUEST_OUTFIT_COLLECTION reads them.
    pendingSuitSwapStage = "settle_equip"
    pendingSuitSwapTimer = 0.15
    state.status = "Equipping " .. (pendingSuitSwapLabel or "suit") .. "..."
end

local function applyCustomFursona()
    local ch = getCurrentCharHash()
    activeModeByChar[ch] = "custom"
    syncCustomTintState()
    pendingSuitSwapStage = if suitAppliedByChar[ch] then "settle" else "settle_equip"
    pendingSuitSwapLabel = "Custom"
    pendingSuitSwapTimer = 0.15
    state.status = "Applying Custom..."
    log("applying custom fursona")
end

local function resetCustomToBlack()
    customState.headIdx = 1
    customState.patterns = { torso = 1, hands = 1, feet = 1, tail = 1 }
    customState.colors = {
        torso = { 0, 0, 0 },
        hands = { 0, 0, 0 },
        feet  = { 0, 0, 0 },
        tail  = { 0, 0, 0 },
    }
    state.status = "Reset custom to black base"
end

local function openColorPicker(partKey: string, zoneIdx: number)
    activeColorPart = partKey
    activeColorZone = zoneIdx
    local curIdx = customState.colors[partKey][zoneIdx] or 0
    colorGridCursor = gridPosForPaletteIndex(curIdx)
    state.page = "color"
    state.selected = 1
end

local function commitColorSelection(gameIdx: number)
    local cols = customState.colors[activeColorPart]
    if cols == nil then
        return
    end
    cols[activeColorZone] = gameIdx
    -- Stock Paws (0xECD49679) has vp=0; auto-upgrade to Tipped mask when tinting
    -- so all 3 paw zones show up immediately while still starting from black base.
    if activeColorPart == "hands" and customState.patterns.hands == 1 and gameIdx ~= 0 then
        customState.patterns.hands = 2
    end
    local zoneName = CUSTOM_ZONE_LABELS[activeColorPart][activeColorZone] or "Zone"
    state.status = string.format("Applied %s -> %03d %s", zoneName, gameIdx, paletteHex(gameIdx))
end

local function buildRows(): (string, string, { RowItem })
    local curChar = getCurrentCharHash()
    local curName = charNameFromHash(curChar)
    local suit = getActiveSuit(curChar)
    local enabledMap = getCharPartEnabledMap(curChar)

    if state.page == "color" then
        local zLabels = CUSTOM_ZONE_LABELS[activeColorPart] or { "Zone 1", "Zone 2", "Zone 3" }
        local title = (PART_LABELS[activeColorPart] or activeColorPart) .. " / " .. (zLabels[activeColorZone] or "Color")
        local sub = "256-Color Palette  /  Black Base"
        return title, sub, {}
    end

    if state.page == "custom_part" then
        local k = state.activePartKey
        local pats = CUSTOM_PATTERNS[k]
        local zLabels = CUSTOM_ZONE_LABELS[k]
        local cols = customState.colors[k]
        local rows: { RowItem } = {}
        if pats ~= nil and #pats > 1 then
            local pIdx = customState.patterns[k] or 1
            local pat = pats[pIdx] or pats[1]
            table.insert(rows, {
                label = "Pattern",
                value = "< " .. pat.name .. " >",
                kind = "choice",
                onLeft = function()
                    customState.patterns[k] = ((pIdx - 2) % #pats) + 1
                end,
                onRight = function()
                    customState.patterns[k] = (pIdx % #pats) + 1
                end,
                onEnter = function()
                    customState.patterns[k] = (pIdx % #pats) + 1
                end,
            })
        end
        for z = 1, #zLabels do
            local idx = cols[z] or 0
            table.insert(rows, {
                label = zLabels[z] or ("Zone " .. tostring(z)),
                value = string.format("%03d  >", idx),
                kind = "submenu",
                swatch = paletteColorRgba(idx, 1.0),
                onEnter = function() openColorPicker(k, z) end,
            })
        end
        table.insert(rows, {
            label = "Apply Custom",
            value = "Enter",
            kind = "action",
            onEnter = applyCustomFursona,
        })
        table.insert(rows, {
            label = "Back",
            value = "<",
            kind = "action",
            onEnter = function()
                state.page = "custom"
                state.selected = 1
            end,
        })
        return PART_LABELS[k] or k, "Custom Fursona  /  Zones", rows
    end

    if state.page == "custom" then
        local headEntry = CUSTOM_HEADS[customState.headIdx] or CUSTOM_HEADS[1]
        local rows: { RowItem } = {
            {
                label = "Head",
                value = "< " .. headEntry.name .. " >",
                kind = "choice",
                focusKey = "head",
                onLeft = function()
                    customState.headIdx = ((customState.headIdx - 2) % #CUSTOM_HEADS) + 1
                end,
                onRight = function()
                    customState.headIdx = (customState.headIdx % #CUSTOM_HEADS) + 1
                end,
                onEnter = function()
                    customState.headIdx = (customState.headIdx % #CUSTOM_HEADS) + 1
                end,
            },
            {
                label = "Body",
                value = "Zones  >",
                kind = "submenu",
                focusKey = "torso",
                onEnter = function()
                    state.activePartKey = "torso"
                    state.page = "custom_part"
                    state.selected = 1
                end,
            },
            {
                label = "Paws",
                value = "Zones  >",
                kind = "submenu",
                focusKey = "hands",
                onEnter = function()
                    state.activePartKey = "hands"
                    state.page = "custom_part"
                    state.selected = 1
                end,
            },
            {
                label = "Feet",
                value = "Zones  >",
                kind = "submenu",
                focusKey = "feet",
                onEnter = function()
                    state.activePartKey = "feet"
                    state.page = "custom_part"
                    state.selected = 1
                end,
            },
            {
                label = "Tail",
                value = "Zones  >",
                kind = "submenu",
                focusKey = "tail",
                onEnter = function()
                    state.activePartKey = "tail"
                    state.page = "custom_part"
                    state.selected = 1
                end,
            },
            {
                label = "Reset to Black",
                value = "Enter",
                kind = "action",
                onEnter = resetCustomToBlack,
            },
            {
                label = "Apply Custom",
                value = "Enter",
                kind = "action",
                onEnter = applyCustomFursona,
            },
            {
                label = "Back",
                value = "<",
                kind = "action",
                onEnter = function()
                    state.page = "main"
                    state.selected = 3
                end,
            },
        }
        return "Custom Fursonas", curName .. "  /  Black Base", rows
    end

    local curPreset = getCharPreset(curChar)
    local isWorn = suitAppliedByChar[curChar] == true
    local rows: { RowItem } = {
        {
            label = if isWorn then "Take off the Suit" else "Equip the Suit",
            value = if pendingApply ~= nil then "..."
                elseif isWorn and savedOriginalByChar[curChar] == nil then "—"
                else "Enter",
            kind = "action",
            onEnter = if isWorn then resetOutfit else equipActiveSuitSynced,
        },
        {
            label = "Default Fursonas",
            value = "< " .. suit.displayName .. " >",
            kind = "choice",
            onLeft = function() cycleSuit(-1) end,
            onRight = function() cycleSuit(1) end,
            onEnter = function() cycleSuit(1) end,
        },
        {
            label = "Custom Fursonas",
            value = if activeModeByChar[curChar] == "custom" then "Active  >" else "Open  >",
            kind = "submenu",
            onEnter = function()
                state.page = "custom"
                state.selected = 1
            end,
        },
        {
            label = "Preset",
            value = "< " .. (PRESET_LABELS[curPreset] or curPreset) .. " >",
            kind = "choice",
            onLeft = function() cyclePreset(-1) end,
            onRight = function() cyclePreset(1) end,
            onEnter = function() cyclePreset(1) end,
        },
    }

    for _, partKey in ipairs(PART_ORDER) do
        local isOn = enabledMap[partKey] == true
        table.insert(rows, {
            label = PART_LABELS[partKey] or partKey,
            value = if isOn then "[x]" else "[ ]",
            kind = "toggle",
            focusKey = partKey,
            onEnter = function() togglePart(partKey) end,
            onLeft = function() togglePart(partKey) end,
            onRight = function() togglePart(partKey) end,
        })
    end

    return "Starfish", curName .. "  /  " .. TOGGLE_KEY, rows
end

local function handleInput(rows: { RowItem })
    if vise.input.just_pressed(TOGGLE_KEY) then
        state.open = not state.open
        log(state.open and ("overlay opened (" .. TOGGLE_KEY .. ")") or ("overlay closed (" .. TOGGLE_KEY .. ")"))
        return
    end
    if not state.open then
        return
    end

    if state.page == "color" then
        if vise.input.just_pressed("LEFT") or vise.input.just_pressed("A") then
            if colorGridCursor <= 256 then
                local row = math.floor((colorGridCursor - 1) / 16)
                local col = (colorGridCursor - 1) % 16
                colorGridCursor = row * 16 + ((col - 1) % 16) + 1
            end
        elseif vise.input.just_pressed("RIGHT") or vise.input.just_pressed("D") then
            if colorGridCursor <= 256 then
                local row = math.floor((colorGridCursor - 1) / 16)
                local col = (colorGridCursor - 1) % 16
                colorGridCursor = row * 16 + ((col + 1) % 16) + 1
            end
        elseif vise.input.just_pressed("UP") or vise.input.just_pressed("W") then
            if colorGridCursor == 257 then
                colorGridCursor = 249 -- bottom row center
            elseif colorGridCursor <= 16 then
                colorGridCursor = 257
            else
                colorGridCursor -= 16
            end
        elseif vise.input.just_pressed("DOWN") or vise.input.just_pressed("S") then
            if colorGridCursor == 257 then
                colorGridCursor = 1
            elseif colorGridCursor >= 241 then
                colorGridCursor = 257
            else
                colorGridCursor += 16
            end
        elseif vise.input.just_pressed("RETURN") or vise.input.just_pressed("ENTER") then
            if colorGridCursor <= 256 then
                local idx = PALETTE_GRID_ORDER[colorGridCursor] or 0
                commitColorSelection(idx)
                applyCustomFursona()
            else
                state.page = "custom_part"
                state.selected = 1
            end
        end
        return
    end

    if state.selected < 1 then
        state.selected = 1
    elseif state.selected > #rows then
        state.selected = #rows
    end

    if vise.input.just_pressed("UP") or vise.input.just_pressed("W") then
        state.selected = ((state.selected - 2) % #rows) + 1
    elseif vise.input.just_pressed("DOWN") or vise.input.just_pressed("S") then
        state.selected = (state.selected % #rows) + 1
    elseif vise.input.just_pressed("LEFT") or vise.input.just_pressed("A") then
        local r = rows[state.selected]
        if r and r.onLeft then
            r.onLeft()
        end
    elseif vise.input.just_pressed("RIGHT") or vise.input.just_pressed("D") then
        local r = rows[state.selected]
        if r and r.onRight then
            r.onRight()
        end
    elseif vise.input.just_pressed("RETURN") or vise.input.just_pressed("ENTER") then
        local r = rows[state.selected]
        if r and r.onEnter then
            r.onEnter()
        end
    end
end

-- Crisp monochrome pixel arrows drawn directly with rects (never missing glyphs).
local function drawPixelArrow(cx: number, cy: number, dir: string, color: { number })
    if dir == "up" then
        Draw.rect(cx - 1, cy - 4, 2, 2, color)
        Draw.rect(cx - 3, cy - 2, 6, 2, color)
        Draw.rect(cx - 5, cy,     10, 2, color)
        Draw.rect(cx - 1, cy + 2, 2, 3, color)
    elseif dir == "down" then
        Draw.rect(cx - 1, cy - 4, 2, 3, color)
        Draw.rect(cx - 5, cy - 1, 10, 2, color)
        Draw.rect(cx - 3, cy + 1, 6, 2, color)
        Draw.rect(cx - 1, cy + 3, 2, 2, color)
    elseif dir == "left" then
        Draw.rect(cx - 4, cy - 1, 2, 2, color)
        Draw.rect(cx - 2, cy - 3, 2, 6, color)
        Draw.rect(cx,     cy - 5, 2, 10, color)
        Draw.rect(cx + 2, cy - 1, 3, 2, color)
    elseif dir == "right" then
        Draw.rect(cx - 4, cy - 1, 3, 2, color)
        Draw.rect(cx - 1, cy - 5, 2, 10, color)
        Draw.rect(cx + 1, cy - 3, 2, 6, color)
        Draw.rect(cx + 3, cy - 1, 2, 2, color)
    end
end

local function drawArrowKeyChip(mode: string, label: string, x: number, y: number): number
    local keyW = 36
    Draw.round_rect(x, y, keyW, 24, 4, COLOR_KEY_BG)
    if mode == "ud" then
        drawPixelArrow(x + 11, y + 12, "up", COLOR_KEY_TEXT)
        drawPixelArrow(x + 25, y + 12, "down", COLOR_KEY_TEXT)
    else
        drawPixelArrow(x + 11, y + 12, "left", COLOR_KEY_TEXT)
        drawPixelArrow(x + 25, y + 12, "right", COLOR_KEY_TEXT)
    end
    local labelX = x + keyW + 7
    drawText(label, labelX, y + 4, {
        size = 14,
        color = COLOR_DIM,
    })
    return labelX + measureText(label, 14) + 18
end

local function drawKeyChip(key: string, label: string, x: number, y: number): number
    local keyW = math.max(28, measureText(key, 14) + 14)
    Draw.round_rect(x, y, keyW, 24, 4, COLOR_KEY_BG)
    drawText(key, x + keyW / 2, y + 4, {
        size = 14,
        color = COLOR_KEY_TEXT,
        align = "center",
    })
    local labelX = x + keyW + 7
    drawText(label, labelX, y + 4, {
        size = 14,
        color = COLOR_DIM,
    })
    return labelX + measureText(label, 14) + 16
end

local function drawColorPickerCard(title: string, subtitle: string)
    local headerH = 82
    local cell = 28
    local gap = 2
    local gridW = 16 * cell + 15 * gap
    local gridH = 16 * cell + 15 * gap
    local gridX = CARD_X + math.floor((CARD_W - gridW) / 2)
    local gridY = CARD_Y + headerH + 12

    local previewH = 54
    local btnH = ROW_H
    local footerH = 74
    local cardH = headerH + 12 + gridH + 14 + previewH + 10 + btnH + footerH

    Draw.round_rect(CARD_X, CARD_Y, CARD_W, cardH, 10, COLOR_BG)
    Draw.rect(CARD_X + 12, CARD_Y, 52, 3, COLOR_ACCENT)
    drawText(title, CARD_X + PAD_X, CARD_Y + 14, { size = 26, color = COLOR_TEXT })
    drawText(subtitle, CARD_X + PAD_X, CARD_Y + 50, { size = 15, color = COLOR_MUTED })
    Draw.rect(CARD_X + PAD_X, CARD_Y + headerH - 1, CARD_W - PAD_X * 2, 1, COLOR_DIVIDER)

    -- 16x16 palette swatch grid
    for i = 1, 256 do
        local row = math.floor((i - 1) / 16)
        local col = (i - 1) % 16
        local sx = gridX + col * (cell + gap)
        local sy = gridY + row * (cell + gap)
        local gIdx = PALETTE_GRID_ORDER[i] or 0
        Draw.rect(sx, sy, cell, cell, paletteColorRgba(gIdx, 1.0))
        if i == colorGridCursor then
            Draw.rect(sx - 2, sy - 2, cell + 4, 2, COLOR_ACCENT)
            Draw.rect(sx - 2, sy + cell, cell + 4, 2, COLOR_ACCENT)
            Draw.rect(sx - 2, sy, 2, cell, COLOR_ACCENT)
            Draw.rect(sx + cell, sy, 2, cell, COLOR_ACCENT)
        end
    end

    -- Two side-by-side preview boxes: CURRENT (saved) and UNSAVED (hovered)
    local pvY = gridY + gridH + 14
    local hoverIdx = if colorGridCursor <= 256
        then (PALETTE_GRID_ORDER[colorGridCursor] or 0)
        else (customState.colors[activeColorPart][activeColorZone] or 0)
    local savedIdx = customState.colors[activeColorPart][activeColorZone] or 0

    local innerW = CARD_W - PAD_X * 2
    local halfW = math.floor((innerW - 16) / 2)
    local leftX = CARD_X + PAD_X
    local rightX = leftX + halfW + 16

    -- Left: CURRENT
    Draw.rect(leftX, pvY, 48, 48, { 255, 255, 255, 0.35 })
    Draw.rect(leftX + 2, pvY + 2, 44, 44, paletteColorRgba(savedIdx, 1.0))
    drawText("CURRENT", leftX + 58, pvY + 4, { size = 14, color = COLOR_MUTED })
    drawText(string.format("%03d %s", savedIdx, paletteHex(savedIdx)), leftX + 58, pvY + 24, {
        size = 15,
        color = COLOR_TEXT,
    })

    -- Right: UNSAVED
    Draw.rect(rightX, pvY, 48, 48, { 255, 255, 255, 0.35 })
    Draw.rect(rightX + 2, pvY + 2, 44, 44, paletteColorRgba(hoverIdx, 1.0))
    drawText("UNSAVED", rightX + 58, pvY + 4, { size = 14, color = COLOR_MUTED })
    drawText(string.format("%03d %s", hoverIdx, paletteHex(hoverIdx)), rightX + 58, pvY + 24, {
        size = 15,
        color = COLOR_TEXT,
    })

    -- Back action row (Enter on any swatch applies directly)
    local rowY = pvY + previewH + 10
    local selected = (colorGridCursor == 257)
    if selected then
        Draw.rect(CARD_X + 6, rowY + 2, CARD_W - 12, ROW_H - 4, COLOR_ROW_SEL)
        Draw.rect(CARD_X + 6, rowY + 6, 3, ROW_H - 12, COLOR_ACCENT)
    end
    drawText("Back", CARD_X + PAD_X, rowY + 10, {
        size = 18,
        color = if selected then COLOR_TEXT else COLOR_MUTED,
    })
    drawText("<", CARD_X + CARD_W - PAD_X, rowY + 10, {
        size = 17,
        color = if selected then COLOR_TEXT else COLOR_DIM,
        align = "right",
    })
    rowY += ROW_H

    local footY = rowY
    Draw.rect(CARD_X + PAD_X, footY + 4, CARD_W - PAD_X * 2, 1, COLOR_DIVIDER)
    drawText(state.status, CARD_X + PAD_X, footY + 12, {
        size = 14,
        color = COLOR_DIM,
        max_width = CARD_W - PAD_X * 2,
    })
    local hx = CARD_X + PAD_X
    local hy = footY + 38
    hx = drawArrowKeyChip("ud", "Row", hx, hy)
    hx = drawArrowKeyChip("lr", "Col", hx, hy)
    drawKeyChip("Enter", "Apply", hx, hy)
end

local function drawCard(title: string, subtitle: string, rows: { RowItem })
    local headerH = 82
    local footerH = 74
    local listH = #rows * ROW_H
    local cardH = headerH + listH + footerH

    Draw.round_rect(CARD_X, CARD_Y, CARD_W, cardH, 10, COLOR_BG)
    Draw.rect(CARD_X + 12, CARD_Y, 52, 3, COLOR_ACCENT)

    drawText(title, CARD_X + PAD_X, CARD_Y + 14, {
        size = 30,
        color = COLOR_TEXT,
    })
    drawText(subtitle, CARD_X + PAD_X, CARD_Y + 50, {
        size = 16,
        color = COLOR_MUTED,
    })
    Draw.rect(CARD_X + PAD_X, CARD_Y + headerH - 1, CARD_W - PAD_X * 2, 1, COLOR_DIVIDER)

    local rowY = CARD_Y + headerH
    for i, row in ipairs(rows) do
        local selected = (i == state.selected)
        if selected then
            Draw.rect(CARD_X + 6, rowY + 2, CARD_W - 12, ROW_H - 4, COLOR_ROW_SEL)
            Draw.rect(CARD_X + 6, rowY + 6, 3, ROW_H - 12, COLOR_ACCENT)
        end

        drawText(row.label, CARD_X + PAD_X, rowY + 10, {
            size = 18,
            color = if selected then COLOR_TEXT else COLOR_MUTED,
        })

        if row.swatch ~= nil then
            local valW = if row.value ~= nil then measureText(row.value, 17) else 0
            local sx = CARD_X + CARD_W - PAD_X - valW - 30
            local sy = rowY + 10
            Draw.rect(sx - 1, sy - 1, 22, 22, { 255, 255, 255, 0.35 })
            Draw.rect(sx, sy, 20, 20, row.swatch)
        end

        if row.value ~= nil then
            drawText(row.value, CARD_X + CARD_W - PAD_X, rowY + 10, {
                size = 17,
                color = if selected then COLOR_TEXT else COLOR_DIM,
                align = "right",
            })
        end

        rowY += ROW_H
    end

    local footY = CARD_Y + headerH + listH
    Draw.rect(CARD_X + PAD_X, footY + 4, CARD_W - PAD_X * 2, 1, COLOR_DIVIDER)
    drawText(state.status, CARD_X + PAD_X, footY + 12, {
        size = 14,
        color = COLOR_DIM,
        max_width = CARD_W - PAD_X * 2,
    })

    local hx = CARD_X + PAD_X
    local hy = footY + 38
    hx = drawArrowKeyChip("ud", "Select", hx, hy)
    hx = drawArrowKeyChip("lr", "Adjust", hx, hy)
    drawKeyChip("Enter", "Open", hx, hy)
end

local function onTick(dt: number)
    tickPendingApply(dt)
    tickDelayedRelease(dt)

    if pendingSuitSwapTimer ~= nil then
        pendingSuitSwapTimer = math.max(0.0, pendingSuitSwapTimer - dt)
        local curCh = getCurrentCharHash()
        if pendingSuitSwapStage == "wait" then
            if pendingSuitSwapTimer > 0 then
                state.status = string.format("Switching to %s (%.1fs)", pendingSuitSwapLabel or "suit", pendingSuitSwapTimer)
            else
                if activeModeByChar[curCh] == "custom" then
                    syncCustomTintState()
                else
                    local suit = getActiveSuit(curCh)
                    syncTintState(suit.id)
                end
                pendingSuitSwapStage = "settle"
                pendingSuitSwapTimer = 0.15
                state.status = if activeModeByChar[curCh] == "custom" then "Applying Custom..." else ("Switching to " .. getActiveSuit(curCh).displayName .. "...")
            end
        elseif pendingSuitSwapStage == "settle_equip" then
            if pendingSuitSwapTimer <= 0 then
                pendingSuitSwapTimer = nil
                pendingSuitSwapStage = nil
                pendingSuitSwapLabel = nil
                applyActiveSuit(false, true)
            end
        elseif pendingSuitSwapStage == "settle" then
            if pendingSuitSwapTimer <= 0 then
                pendingSuitSwapTimer = nil
                pendingSuitSwapStage = nil
                pendingSuitSwapLabel = nil
                if suitAppliedByChar[curCh] or activeModeByChar[curCh] == "custom" then
                    local emap = getCharPartEnabledMap(curCh)
                    -- Briefly strip the shared tail item (0x918A3C27) so the engine drops its
                    -- cached tint and rebuilds the tail fresh for the new suit.
                    applyActiveSuit(emap["tail"] == true, true)
                end
            end
        else
            if pendingSuitSwapTimer <= 0 then
                pendingSuitSwapTimer = nil
                pendingSuitSwapStage = nil
                pendingSuitSwapLabel = nil
                if suitAppliedByChar[curCh] or activeModeByChar[curCh] == "custom" then
                    applyActiveSuit(false, true)
                end
            end
        end
    end

    local curChar = getCurrentCharHash()
    for ch, delay in pairs(resnapshotDelayByChar) do
        if delay > 0 then
            local nextDelay = delay - dt
            if nextDelay <= 0 then
                resnapshotDelayByChar[ch] = nil
                if ch == curChar and not suitAppliedByChar[ch] then
                    local ped = getCurrentPlayerPed()
                    if ped ~= nil then
                        ensureOriginalOutfitSaved(ped, ch)
                    end
                end
            else
                resnapshotDelayByChar[ch] = nextDelay
            end
        end
    end

    local title, subtitle, rows = buildRows()
    handleInput(rows)
    -- Track hovered row so preview camera follows selection immediately.
    local nextFocus = if state.page == "color"
        then activeColorPart
        elseif state.page == "custom_part"
        then state.activePartKey
        elseif rows[state.selected] and rows[state.selected].focusKey ~= nil
        then rows[state.selected].focusKey :: string
        else "overview"
    if nextFocus ~= hoveredFocusKey then
        hoveredFocusKey = nextFocus
        previewOrbitYaw = 0.0
        previewOrbitHeight = 0.0
    end
    tickPreviewCamera(dt)
    if not state.open then
        return
    end
    Draw.begin_frame(dt)
    if state.page == "color" then
        drawColorPickerCard(title, subtitle)
    else
        drawCard(title, subtitle, rows)
    end
end

if type(vise.on_unload) == "function" then
    pcall(vise.on_unload, function(reason: string?)
        state.open = false
        destroyPreviewCamera("unload")
        cancelPendingApply()
        flushDelayedRelease()
        for ch, col in pairs(savedOriginalByChar) do
            pcall(vise.native.call, "MISC::_RELEASE_OUTFIT_COLLECTION", "u32->", col)
            savedOriginalByChar[ch] = nil
        end
        for ch, col in pairs(activeAppliedColByChar) do
            pcall(vise.native.call, "MISC::_RELEASE_OUTFIT_COLLECTION", "u32->", col)
            activeAppliedColByChar[ch] = nil
        end
        pendingSuitSwapTimer = nil
        pendingSuitSwapStage = nil
        pendingSuitSwapLabel = nil
        suitAppliedByChar = {}
        resnapshotDelayByChar = {}
        lastHeadHashByChar = {}
        log("unloaded (" .. tostring(reason or "unload") .. ")")
    end)
end

vise.on_tick(onTick)
log("loaded — Starfish v1.0.0, press " .. TOGGLE_KEY)
