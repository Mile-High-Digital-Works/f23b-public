// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>

// Everything in the helper that belongs to one DCS build: the SHA-256 of the eight DCS files
// it supports, and every address inside those files. A DCS update is refreshed here.
// config/releases/dcs-requirements.json lists the same hashes for Setup.
// The entry-byte checks and the field offsets inside DCS objects stay beside the code that
// uses them. Recheck them when an address below moves.
namespace f23radar::build {
inline constexpr char FA18C[] =
    "e8e808113949b76a6798116d5c47a5461ea16645049ad009ecc94a7fbb3d52f3";
inline constexpr char CockpitBase[] =
    "329f37dc421720e8b6b23b5ec69a8e2761ea32bd2ae1370b7885b8fdc328d037";
inline constexpr char edObjects[] =
    "bfc24f6e0418629cc5b31150036070d5bec27a34e6acc2860ef64a1dda2042d1";
inline constexpr char WorldGeneral[] =
    "e942d10f310eb62be40ea78c331b37394d47cfc3146039f954c5f5d7afd7dabb";
inline constexpr char WeaponsBase[] =
    "7c17436476d02374f5e4b284a50af3e3860145b36be431f0517b5c71827f85cd";
inline constexpr char WeaponBlocks[] =
    "242fc3a972bea453aa3af7f99985c02784ba325586d93de0dcaf0e2542a8edd8";
inline constexpr char Weapons[] =
    "f10c5628b5c461e4509714d951271a62f340c30dad2466075c367d581ea05456";
inline constexpr char blocksim[] =
    "7ae9ebba1f577cf9e7d534790a7eaaf569e7a24418c2867415c86b1eecbaae9e";
}

// Addresses are offsets from the start of the loaded file (DCS 2.9.34.31370).
namespace f23radar {
// FA18C.dll: radar and its two search modes (Radar.cpp)
constexpr uintptr_t radarVtable = 0x783668;
constexpr uintptr_t searchModeVtableA = 0x7841f8, searchModeVtableB = 0x7844c8;
// FA18C.dll: track ranking entry (RankingHook.h)
constexpr uintptr_t rankingEntry = 0x4ed300;
// FA18C.dll: avLinkToTargetResponder::is_tracking and its vtable slot (SupportHook.h)
constexpr uintptr_t trackingSlot = 0x783748;  // responder vtable slot 1 (is_tracking)
constexpr uintptr_t nativeTracking = 0x5e8750;
// FA18C.dll: import-table slots that consume a wsType (PayloadAlias.h)
constexpr uintptr_t importSetMissileData = 0x75af28;      // cockpit::MissileSight::setMissileData
constexpr uintptr_t importDescriptorByType = 0x75c5a0;    // wGetAmmunitionDescriptorByType
constexpr uintptr_t importSidewinderNew = 0x75b388;       // cockpit::eqSidewinderNew::eqSidewinderNew
constexpr uintptr_t importCurrentPayload = 0x75ae68;      // cockpit::c_payload, verified against live export
constexpr uintptr_t importLaunchZone = 0x75c3e8;          // Weapons.dll DLZ
// FA18C.dll: stores management and its AMRAAM selector (PayloadAlias.h)
constexpr uintptr_t armamentVtable = 0x76c848, amraamSelectorVtable = 0x76c458;
// FA18C.dll: SA scale wrap, three instructions and the two constants they load (SaRangeHook.h)
constexpr uintptr_t saRangeIntegerWrap = 0x545ffc;        // mov eax, 0x140
constexpr uintptr_t saRangeDoubleLoad = 0x4d49e0;         // movsd xmm3, [rip + disp]
constexpr uintptr_t saRangeDoubleStore = 0x4d49e8;        // movabs rax, 320.0
inline constexpr uintptr_t saRangeStockConstant = 0x76d2f8, saRangeExtendedConstant = 0x771330;

// WeaponBlocks.dll: AMRAAM guidance, motor and datalink blocks (MaliceEnergy.h, MaliceLoftHook.h)
constexpr uintptr_t guidanceVtable = 0x3ecaa8, engineVtable = 0x3def40;
constexpr uintptr_t guidanceSimulate = 0x2f96b0, engineSimulate = 0x1b5d60;
constexpr uintptr_t engineSwitch = 0x1b5e10, loftEntry = 0x2f34d0;
// wWCSE_AMRAAM vtable (export ??_7wWCSE_AMRAAM@@6B@) and simulate (export ?simulate@wWCSE_AMRAAM@@UEAANN@Z).
constexpr uintptr_t wcseVtable = 0x3ef2a8, wcseSimulate = 0x333ea0;
// WeaponBlocks.dll: block descriptors (MissileProfile.h)
constexpr uintptr_t guidanceDescriptorVtable = 0x3ecaf8;   // wGP_AMRAAM_Descriptor
constexpr uintptr_t wcseDescriptorVtable = 0x3ef2f8;       // wWCSE_AMRAAM_Descriptor (RTTI)
// WeaponBlocks.dll: chaff candidate callback and terminal guidance (MaliceRecovery.h, MaliceRuntime.h)
constexpr uintptr_t chaffCallbackSlot = 0x3ee568, chaffCallbackThunk = 0x31a920;
constexpr uintptr_t chaffCallback = 0x31a240;              // the function behind the thunk
constexpr uintptr_t importMovingObjectType = 0x3c55e8;     // import slot of MovingObject::Type
constexpr uintptr_t terminalGuidance = 0x2f3640, inertialGuidance = 0x2f32d0, seekerControl = 0x2f5250;
constexpr uintptr_t radarSensorVtable = 0x3ee3b0, strapdownVtable = 0x3eb838;

// blocksim.dll: controller descriptor vtable (MaliceEnergy.h)
constexpr uintptr_t controllerDescriptorVtable = 0x97968;

// Weapons.dll: import slot of getIRTargetRelockProbability (SeekerDecoyHook.h)
constexpr uintptr_t weaponsRelockImport = 0x1ed498;
}
