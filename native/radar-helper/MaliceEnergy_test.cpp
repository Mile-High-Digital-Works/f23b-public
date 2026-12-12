// SPDX-License-Identifier: MIT
#include <windows.h>
#include <array>
#include <vector>
#include <cstdio>
#include <limits>
#include "MaliceEnergy.h"
#include "SupportHook.h"
#include "MaliceLoftHook.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %d: %s\n", __LINE__, #x); ++failures; } } while (0)
template<class T> void put(void* p, size_t n, T value) { std::memcpy(static_cast<char*>(p)+n, &value, sizeof(value)); }
static bool access(const void* p, size_t n, bool) {
    auto a = reinterpret_cast<uintptr_t>(p), end = a+n;
    if (!a || end<a) return false;
    while (a<end) {
        MEMORY_BASIC_INFORMATION info{};
        if (!VirtualQuery(reinterpret_cast<void*>(a), &info, sizeof(info)) || info.State != MEM_COMMIT
            || (info.Protect&(PAGE_NOACCESS|PAGE_GUARD))) return false;
        a = reinterpret_cast<uintptr_t>(info.BaseAddress)+info.RegionSize;
    }
    return true;
}
static std::vector<char> descriptor(const char* name, uintptr_t vt = 0) {
    std::vector<char> d(0xb00); put(d.data(), 0, vt);
    std::memcpy(d.data()+8, name, std::strlen(name));
    put<size_t>(d.data()+8, 16, std::strlen(name)); put<size_t>(d.data()+8, 24, 15);
    return d;
}
static int nativeCalls = 0;
static double native(void*, double) { ++nativeCalls; return 2; }
static double replacement(void*, double) { return 3; }

int main() {
    using namespace f23radar;
    EnergyActions actions;
    actions.record(true); actions.record(false); actions.record(true);
    CHECK(actions.malice == 2 && actions.stock == 1);
    EnergyState pulse;
    pulse.observe(0, 2, 2); CHECK(pulse.seekerAge == -1);
    pulse.observe(0, 1, 8); CHECK(pulse.seekerAge == 8);
    CHECK(!pulse.ignite(0, 0, -1, 77.39472752));
    CHECK(!pulse.ignite(2, 0, -1, 77.39472752));
    CHECK(!pulse.ignite(3, 1, -1, 77.39472752));
    CHECK(!pulse.ignite(3, 0, 39.1, 77.39472752));
    CHECK(!pulse.ignite(3, 0, -1, 75));
    CHECK(pulse.ignite(3, 0, -1, 77.39472752));
    pulse.observe(0, 1, 40); CHECK(pulse.seekerAge == 8);
    CHECK(!pulse.ignite(3, 0, -1, 77.39472752));
    CHECK(!pulse.ignite(3, 2, 15.5, 20));
    CHECK(!pulse.ignite(3, 3, 15.5, 0));
    EnergyState untriggered; CHECK(!untriggered.ignite(3, 0, -1, 77.39472752));

    // Arrival limit: the pulse holds inside 10 s of flight and fires outside it. It is not latched.
    // Recorded shot of October 2: boost burnout at 9.1 km to go, about 2,130 m/s. 4.3 s to go: held.
    EnergyState shortRange; shortRange.observe(0, 1, 1.5);
    CHECK(shortRange.timeToGo(9100, 2130) < 5 && shortRange.closing == 0);
    CHECK(!shortRange.ignite(3, 0, -1, 77.39472752, 9100, 2130) && shortRange.withheld && !shortRange.fired);
    CHECK(!shortRange.ignite(3, 0, -1, 77.39472752, 6000, 2130));
    // The target opens the range: closing speed falls to 300 m/s, 20 s to go. The pulse can fire.
    shortRange.track(20.0, 6000); shortRange.track(20.1, 5985);              // Under 0.25 s: no new rate.
    CHECK(shortRange.closing == 0);
    shortRange.track(21.0, 5700); CHECK(std::fabs(shortRange.closing-300) < 1e-9);
    CHECK(shortRange.timeToGo(6000, 2130) == 20);
    CHECK(shortRange.ignite(3, 0, -1, 77.39472752, 6000, 2130) && shortRange.fired);
    // Recorded 94 km shot: seeker handoff at 29.6 km, closing about 2,050 m/s. 14.4 s: the pulse fires.
    EnergyState accepted; accepted.observe(0, 1, 36.56);
    accepted.track(36.0, 30780); accepted.track(36.5, 29755);
    CHECK(std::fabs(accepted.closing-2050) < 1e-6 && accepted.timeToGo(29632, 1800) > 14);
    CHECK(accepted.ignite(3, 0, -1, 77.39472752, 29632, 1800) && !accepted.withheld);
    // One mile apart, missile at 600 knots, range opening at 100 knots: no imminent arrival.
    constexpr double knot = 1852.0 / 3600.0, mile = 1609.344;
    EnergyState receding; receding.observe(0, 1, 5);
    receding.track(20, mile - 100*knot); receding.track(21, mile);
    CHECK(receding.closing < 0 && receding.timeToGo(mile, 600*knot) == 1e9);
    CHECK(receding.ignite(3, 0, -1, 77.39472752, mile, 600*knot));
    CHECK(!receding.ignite(3, 0, -1, 77.39472752, mile, 600*knot));
    EnergyState constantRange; constantRange.observe(0, 1, 5);
    constantRange.track(20, 2500); constantRange.track(21, 2500);
    CHECK(constantRange.timeToGo(2500, 1000) == 1e9);
    CHECK(constantRange.ignite(3, 0, -1, 77.39472752, 2500, 1000));
    EnergyState slowClosure; slowClosure.observe(0, 1, 5);
    slowClosure.track(20, 50.5); slowClosure.track(21, 50);
    CHECK(slowClosure.timeToGo(50, 1000) == 100);
    CHECK(slowClosure.ignite(3, 0, -1, 77.39472752, 50, 1000));
    // Positive closure still holds below ten seconds, including after an opening interval.
    EnergyState crossing; crossing.observe(0, 1, 5);
    crossing.track(20, 1100); crossing.track(21, 1200); crossing.track(22, 1000);
    CHECK(crossing.timeToGo(1000, 1000) == 5);
    CHECK(!crossing.ignite(3, 0, -1, 77.39472752, 1000, 1000));
    CHECK(crossing.timeToGo(2000, 1000) == 10);
    CHECK(crossing.ignite(3, 0, -1, 77.39472752, 2000, 1000));
    // Before a complete measurement, and after an age reset, keep the speed estimate.
    EnergyState sampled;
    sampled.track(20, 5000); sampled.track(20.1, 4990);
    CHECK(sampled.timeToGo(5000, 1000) == 5);
    sampled.track(20.5, 4950); CHECK(sampled.timeToGo(4950, 1000) == 49.5);
    sampled.track(0, 6000); CHECK(sampled.timeToGo(6000, 1000) == 6);
    sampled = {}; CHECK(sampled.timeToGo(6000, 1000) == 6);
    const double invalid = std::numeric_limits<double>::quiet_NaN();
    // Invalid live fuel cannot authorize a pulse or consume the one-shot eligibility.
    const double infinite = std::numeric_limits<double>::infinity();
    for (double fuel : {invalid, infinite, -infinite}) {
        EnergyState badFuel; badFuel.observe(0, 1, 5);
        CHECK(!badFuel.ignite(3, 0, -1, fuel));
        CHECK(!badFuel.fired);
        CHECK(badFuel.ignite(3, 0, -1, 77.39472752));
    }
    sampled.track(invalid, 5000); sampled.track(1, invalid);
    CHECK(sampled.closingAge < 0 && sampled.timeToGo(invalid, 1000) == 1e9);
    CHECK(sampled.timeToGo(5000, invalid) == 1e9);
    EnergyState unknownRate; unknownRate.observe(0, 1, 5);
    CHECK(unknownRate.timeToGo(5000, 0) == 1e9 && unknownRate.ignite(3, 0, -1, 77.39472752, 5000, 0));
    EnergyState noRange; noRange.observe(0, 1, 5); CHECK(noRange.ignite(3, 0, -1, 77.39472752));
    EnergyState badTrack; badTrack.track(1, -5); badTrack.track(2, 0); CHECK(badTrack.closingAge < 0);

    // Recorded native order: simulate(0) has no launch range; the first loft call has it.
    EnergyState deferred;
    CHECK(!deferred.initialize(0, 0, 0));
    CHECK(deferred.loft(.02, 0) == .02 && !deferred.loftStopped && !deferred.loftPlanned);
    CHECK(deferred.initialize(.1, 129406.30856593043, 8000));
    CHECK(deferred.loftPlanned && deferred.loftGain == 1.25 && deferred.loftEnd == 40000);
    CHECK(deferred.loft(.02, 129356.153) == .025 && !deferred.loftStopped);

    EnergyState shortShot; shortShot.initialize(0, 60000, 8000);
    CHECK(shortShot.loft(.02, 60000) == 0 && shortShot.loftStopped);
    EnergyState longShot; longShot.initialize(0, 129000, 8000);
    CHECK(longShot.loftEnd == 40000 && longShot.loftGain == 1.25);
    CHECK(longShot.loft(.02, 90000) == .025);
    CHECK(std::fabs(longShot.loft(.02, 47500)-.0125) < 1e-12);
    CHECK(longShot.loft(.02, 40000) == 0);
    CHECK(longShot.loft(.02, 50000) == 0); // Cutoff cannot restart when the target recedes.
    EnergyState low; low.initialize(0, 144000, 600);
    CHECK(low.loftEnd == 55000 && low.loftGain == 1.25);
    CHECK(low.loft(.02, 55000) == 0 && low.loftStopped);
    EnergyState ramp; ramp.initialize(0, 70000, 4500);
    CHECK(ramp.loftGain == .5 && ramp.loftEnd == 47500);

    // The ceiling suspends the loft while the coasting apex would pass 30 km. It does not latch.
    EnergyState owner; owner.initialize(0, 563000, 10000);
    CHECK(owner.loft(.02, 560000, 20000, 12.0, 2110) == .025);               // First sample sets the reference.
    // Recorded shot 1 at 12 s: 22 deg climb at 2,110 m/s from 20 km. Coasting apex is about 49 km.
    CHECK(owner.loft(.02, 559000, 20039.5, 12.05, 2110) == 0 && owner.coastApex(20039.5, 2110) > 45000);
    CHECK(owner.loft(.02, 558000, 20039.5, 12.06, 2110) == 0);              // Under 0.05 s keeps the last climb.
    owner.loft(.02, 557500, 29990, 59.9, 2500);                               // Level sample after the climb.
    CHECK(owner.loft(.02, 557000, 29990, 60, 2500) == .025 && !owner.loftStopped);  // Level below the ceiling.
    CHECK(owner.loft(.02, 556000, 30000, 60.5, 2500) == 0 && !owner.loftStopped);   // At the ceiling.
    CHECK(owner.loft(.02, 555000, 29990, 61, 2500) == .025);                 // Descending below it: resumes.
    CHECK(owner.loft(.02, 40000, 29000, 200, 2000) == 0 && owner.loftStopped);
    CHECK(owner.loft(.02, 60000, 20000, 201, 2000) == 0);                    // The range cutoff still latches.
    // Recorded 129 km test at 10 s: 15 deg at 1,473 m/s from 9.2 km. Coasting apex about 16.6 km: loft continues.
    EnergyState mid; mid.initialize(0, 129000, 8000);
    mid.loft(.02, 128000, 9200, 10.0, 1473);
    CHECK(mid.loft(.02, 127000, 9219.06, 10.05, 1473) == .025 && mid.coastApex(9219.06, 1473) < 18000);
    EnergyState unknown; unknown.initialize(0, 563000, 10000);
    CHECK(unknown.loft(.02, 560000, -1, 1, 1000) == .025 && unknown.climbAge < 0);

    const uintptr_t wb = 0x10000000, bs = 0x20000000;
    auto gp = descriptor("", wb+guidanceDescriptorVtable), boost = descriptor("boost"), march = descriptor("march");
    auto controller = descriptor("controller", bs+0x97968);
    put(boost.data(), 0x60, 386.97363760); put(boost.data(), 0x80, 15.6);
    put(march.data(), 0x60, 77.39472752); put(march.data(), 0x80, 17.55);
    std::array<char, 0xd00> ammo{}, stock{};
    void* descriptors[] = {gp.data(), boost.data(), march.data(), controller.data()};
    put(ammo.data(), 0xd8, descriptors); put(ammo.data(), 0xe0, descriptors+4);
    EnergyIdentity ids[2]; int count = 0;
    CHECK(planEnergy(ammo.data(), stock.data(), wb, bs, ids, count, access) == 1 && count == 1);
    CHECK(planEnergy(ammo.data(), nullptr, wb, bs, ids, count, access) == -30);
    put(stock.data(), 0xd8, descriptors); put(stock.data(), 0xe0, descriptors+4);
    CHECK(planEnergy(ammo.data(), stock.data(), wb, bs, ids, count, access) == -33);
    stock.fill(0);
    put(march.data(), 0x80, 10.0);
    CHECK(planEnergy(ammo.data(), stock.data(), wb, bs, ids, count, access) == -32);
    put(march.data(), 0x80, 17.55);
    CHECK(planEnergy(ammo.data(), stock.data(), wb, bs, ids, count, access) == 1);
    CHECK(ids[0].wcse == nullptr);                       // No datalink descriptor: hold off, energy unchanged.

    // Support hold identity: the MALICE datalink descriptor, never one shared with the stock AIM-120C.
    auto wcseDesc = descriptor("", wb+wcseDescriptorVtable), stockWcse = descriptor("", wb+wcseDescriptorVtable);
    void* withWcse[] = {gp.data(), boost.data(), march.data(), controller.data(), wcseDesc.data()};
    std::array<char, 0xd00> ammo2{}, stock2{};
    put(ammo2.data(), 0xd8, withWcse); put(ammo2.data(), 0xe0, withWcse+5);
    CHECK(planEnergy(ammo2.data(), stock2.data(), wb, bs, ids, count, access) == 1 && ids[0].wcse == wcseDesc.data());
    void* stockShared[] = {wcseDesc.data()};
    put(stock2.data(), 0xcc8, stockShared); put(stock2.data(), 0xcd0, stockShared+1);
    CHECK(planEnergy(ammo2.data(), stock2.data(), wb, bs, ids, count, access) == 1 && ids[0].wcse == nullptr);
    void* stockOwn[] = {stockWcse.data()};
    put(stock2.data(), 0xcc8, stockOwn); put(stock2.data(), 0xcd0, stockOwn+1);
    CHECK(planEnergy(ammo2.data(), stock2.data(), wb, bs, ids, count, access) == 1 && ids[0].wcse == wcseDesc.data());
    CHECK(planEnergy(ammo.data(), stock.data(), wb, bs, ids, count, access) == 1);

    std::array<char, 0x98> system{};
    std::array<char, 0x400> gpLive{}, boostLive{}, marchLive{}, stockLive{};
    void* blocks[] = {gpLive.data(), boostLive.data(), marchLive.data(), nullptr};
    put(system.data(), 0x90, ammo.data()+0xd8); put(system.data(), 0x10, blocks);
    for (int i=0; i<3; ++i) {
        put(blocks[i], 0, wb+(i ? engineVtable : guidanceVtable));
        put(blocks[i], 8, descriptors[i]); put(blocks[i], 0x10, system.data());
    }
    CHECK(sibling(gpLive.data(), ids[0], march.data(), wb+engineVtable, access) == marchLive.data());
    put(marchLive.data(), 8, boost.data());
    CHECK(!sibling(gpLive.data(), ids[0], march.data(), wb+engineVtable, access));
    put(marchLive.data(), 8, march.data()); put(marchLive.data(), 0x10, stock.data());
    CHECK(!sibling(gpLive.data(), ids[0], march.data(), wb+engineVtable, access));
    put(marchLive.data(), 0x10, system.data());
    put(stockLive.data(), 8, stock.data()); put(stockLive.data(), 0x10, stock.data());
    const auto before = stockLive;
    // Same dispatch contract as the native callback: an unmatched descriptor only calls native.
    if (profileField<void*>(stockLive.data(), 8) != ids[0].march) native(stockLive.data(), 39.1);
    CHECK(nativeCalls == 1 && stockLive == before);
    CHECK(!sibling(stockLive.data(), ids[0], march.data(), wb+engineVtable, access));

    // Both accepted MALICE schemes may share descriptors; dispatch must use the live system too.
    std::array<char, 0xd00> sharedAmmo{}, isolatedStock{};
    for (size_t offset : {size_t(0xd8), size_t(0xcc8)}) {
        put(sharedAmmo.data(), offset, withWcse);
        put(sharedAmmo.data(), offset+8, withWcse+5);
    }
    EnergyIdentity sharedIds[2]; int sharedCount = 0;
    CHECK(planEnergy(sharedAmmo.data(), isolatedStock.data(), wb, bs, sharedIds, sharedCount, access) == 1
          && sharedCount == 2 && sharedIds[0].guidance == sharedIds[1].guidance);
    std::array<char, 0x98> sharedSystems[2]{};
    std::array<char, 0x400> sharedGuidance[2]{}, sharedBoost[2]{}, sharedMarch[2]{}, sharedWcse[2]{};
    void* sharedBlocks[2][5]{};
    for (int i = 0; i < 2; ++i) {
        sharedBlocks[i][0] = sharedGuidance[i].data(); sharedBlocks[i][1] = sharedBoost[i].data();
        sharedBlocks[i][2] = sharedMarch[i].data(); sharedBlocks[i][4] = sharedWcse[i].data();
        put(sharedSystems[i].data(), 0x90, sharedIds[i].scheme);
        put(sharedSystems[i].data(), 0x10, sharedBlocks[i]+0);
        for (int j : {0, 1, 2, 4}) {
            put(sharedBlocks[i][j], 0, wb+(j == 0 ? guidanceVtable : j == 4 ? wcseVtable : engineVtable));
            put(sharedBlocks[i][j], 8, withWcse[j]);
            put(sharedBlocks[i][j], 0x10, sharedSystems[i].data());
        }
        const auto routed = identifyEnergyBlock(sharedGuidance[i].data(), sharedIds, sharedCount, false, access);
        CHECK(routed == &sharedIds[i]);
        CHECK(routed && sibling(sharedGuidance[i].data(), *routed, routed->march, wb+engineVtable, access)
                        == sharedMarch[i].data());
        CHECK(identifyEnergyBlock(sharedMarch[i].data(), sharedIds, sharedCount, true, access) == &sharedIds[i]);
        CHECK(maliceBlockMatches(sharedWcse[i].data(), sharedIds[i].wcse, sharedIds[i].scheme, access));
        CHECK(!maliceBlockMatches(sharedWcse[i].data(), sharedIds[1-i].wcse, sharedIds[1-i].scheme, access));
    }
    // Identical component descriptors in another scheme must retain native behavior and state.
    put(sharedSystems[1].data(), 0x90, isolatedStock.data()+0xd8);
    const auto foreignBefore = sharedGuidance[1];
    const auto callsBefore = nativeCalls;
    if (!identifyEnergyBlock(sharedGuidance[1].data(), sharedIds, sharedCount, false, access))
        native(sharedGuidance[1].data(), 39.1);
    CHECK(nativeCalls == callsBefore+1 && sharedGuidance[1] == foreignBefore);
    CHECK(!identifyEnergyBlock(sharedMarch[1].data(), sharedIds, sharedCount, true, access));
    CHECK(!maliceBlockMatches(sharedWcse[1].data(), sharedIds[1].wcse, sharedIds[1].scheme, access));
    put(sharedSystems[1].data(), 0x90, sharedIds[1].scheme);
    CHECK(!maliceBlockMatches(nullptr, sharedIds[1].guidance, sharedIds[1].scheme, access));
    CHECK(!maliceBlockMatches(sharedGuidance[1].data(), nullptr, sharedIds[1].scheme, access));
    CHECK(!maliceBlockMatches(sharedGuidance[1].data(), sharedIds[1].guidance, nullptr, access));
    auto unreadableSystem = [&](const void* p, size_t n, bool write) {
        return p != sharedSystems[1].data() && access(p, n, write);
    };
    CHECK(!identifyEnergyBlock(sharedGuidance[1].data(), sharedIds, sharedCount, false, unreadableSystem));
    put(sharedGuidance[1].data(), 0x10, static_cast<void*>(nullptr));
    CHECK(!identifyEnergyBlock(sharedGuidance[1].data(), sharedIds, sharedCount, false, access));

    std::string bytes(549, '\0'); put(bytes.data(), 314, 39.1);
    const auto original = bytes;
    CHECK(!delayController(bytes, [](const void*, size_t, const char*) { return false; }) && bytes == original);
    CHECK(delayController(bytes, [](const void*, size_t n, const char* hash) {
        return n == 549 && std::strcmp(hash, controllerRunHash) == 0;
    }));
    CHECK(profileField<double>(bytes.data(), 314) == delayedMarch);
    put(bytes.data(), 314, 39.1); CHECK(bytes == original);

    // Actual pointer exchange and actual instruction interception, with executable native fixtures.
    alignas(8) uintptr_t slot = reinterpret_cast<uintptr_t>(&native);
    SlotHook hook;
    CHECK(!hook.prepare(&slot, 1, reinterpret_cast<void*>(&replacement)));
    CHECK(hook.prepare(&slot, reinterpret_cast<uintptr_t>(&native), reinterpret_cast<void*>(&replacement)));
    CHECK(hook.install()); CHECK(reinterpret_cast<double(*)(void*,double)>(slot)(nullptr, 0) == 3);
    CHECK(hook.restore()); CHECK(reinterpret_cast<double(*)(void*,double)>(slot)(nullptr, 0) == 2);

    auto code = static_cast<unsigned char*>(VirtualAlloc(nullptr, 4096, MEM_RESERVE|MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    CHECK(code);
    if (code) {
        const unsigned char prologue[] = {0x40,0x53,0x48,0x83,0xec,0x60,0x80,0xb9,0x61,0x01,0x00,0x00,0x00};
        // mov rax, double(2); movq xmm0,rax; add rsp,60h; pop rbx; ret.
        const unsigned char tail[] = {0x48,0xb8,0,0,0,0,0,0,0,0x40,0x66,0x48,0x0f,0x6e,0xc0,0x48,0x83,0xc4,0x60,0x5b,0xc3};
        std::memcpy(code, prologue, sizeof(prologue)); std::memcpy(code+13, tail, sizeof(tail));
        FlushInstructionCache(GetCurrentProcess(), code, 64);
        MaliceLoftHook bad;
        code[12] = 1; CHECK(!bad.prepare(reinterpret_cast<uintptr_t>(code)-loftEntry, reinterpret_cast<void*>(&replacement)));
        code[12] = 0;
        MaliceLoftHook loftHook;
        CHECK(loftHook.prepare(reinterpret_cast<uintptr_t>(code)-loftEntry, reinterpret_cast<void*>(&replacement)));
        auto trampoline = reinterpret_cast<double(*)(void*,double)>(loftHook.trampoline());
        auto entry = reinterpret_cast<double(*)(void*,double)>(code);
        CHECK(trampoline(gpLive.data(), 0) == 2);
        CHECK(loftHook.install()); CHECK(entry(gpLive.data(), 0) == 3);
        CHECK(trampoline(gpLive.data(), 0) == 2);
        CHECK(loftHook.restore()); CHECK(!std::memcmp(code, prologue, sizeof(prologue)));
        CHECK(entry(gpLive.data(), 0) == 2);
        CHECK(loftHook.install() && loftHook.restore());
        VirtualFree(code, 0, MEM_RELEASE);
    }
    std::printf("MALICE energy tests: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}
