// ======================================================================================
// Mod Name: Radioport Dropout Fix
// Author: Spuddeh
// Description: Stops the Radioport going silent while a passing car is tuned to the same station.
// File Version: 1.4.0
// Credits: RED4ext by WopsS.
// ======================================================================================
//
// **The game plays at most four radio stations at once: the four whose nearest receiver is closest
// to the listener.** The radio manager rebuilds that list from every station's receivers, picking
// one receiver per station to measure the station's distance by. The pick is the fault: a receiver
// tagged `pocket_radio_emitter` is used only when NO other receiver in the world is tuned to the
// station, and any other receiver replaces it with no distance test and no check that its radio is
// on. So a traffic car tuned to the player's station, radio off, a hundred metres away, becomes
// that station's measuring point, and wherever four other stations have a receiver closer than the
// car the player's station falls out of the four and every receiver playing it is switched off
// until the car leaves.
//
// The fix is one instruction in the rebuild loop. `mov r15b, al` carries the tag test's answer into
// the choice; `xor r15b, r15b` makes every receiver untagged, so the nearest one represents its
// station and the Radioport, on the player, always wins for the station it is on. Game 2.51 compares the
// receiver's tag four times instead of storing one answer, so there the tag itself is cleared as it is loaded:
// `mov r15, [rcx+0xe0]` becomes `xor r15d, r15d`.
//
// **The function is resolved by RED4ext hash and every byte is verified before any is written.**
// A different game build fails the check and nothing is patched, with a log line saying so.
//
// **A second patch keeps a radio audible at low master volume.** Every player radio sound (the
// Radioport and the car radio) is heard only through a user-defined aux send. The game hands Wwise
// connection thresholds of {-70, -40, -40, -40} dB (direct, game-defined send, user-defined send,
// reflections), and Wwise drops any send below its threshold. At low master volume a radio's send sits
// near -40 dB, so a small cut (its own slider, the scanner, gunfire) silences it completely. The
// user-defined send threshold becomes -96 dB, the voice threshold, before the sound engine starts. The
// array is patched only where exactly one copy of it exists in the exe's read-only data; game 2.31
// sets no connection thresholds and has no copy.

//
// **A third change lifts the four-station limit.** A station plays only when its update finds it in the list of
// the nearest four; the answer becomes yes for every station, so any station with a radio on plays. The list
// itself is untouched, because the game also reads it for the nearest station. A traffic car picking a station
// has a limit of its own: with four playing it picks only from those. That four becomes 100. The two go
// together, as either alone leaves traffic on the same few stations: both sites match or neither is written.

#include <Windows.h>
#include <RED4ext/RED4ext.hpp>

#include <cstdint>
#include <cstring>
#include <string>

namespace
{
// The radio manager's list-rebuild function, 0x9da83c on 2.31.
constexpr uint32_t kHashListRebuild = 905582677;

// Its first bytes, so a resolved address that is not this function is refused.
constexpr uint8_t kPrologue[] = {0x48, 0x8B, 0xC4, 0x55, 0x53, 0x56, 0x57, 0x41};

// The patch site and the instructions around it:
//   +0x147  49 8B 10     mov rdx, [r8]          the receiver's vtable
//   +0x14a  49 8B C8     mov rcx, r8
//   +0x14d  44 8A F8     mov r15b, al           al = "is this receiver the pocket radio"
//   +0x150  FF 52 50     call [rdx+0x50]        the receiver's position
constexpr size_t kSite = 0x147;
constexpr uint8_t kExpected[] = {0x49, 0x8B, 0x10, 0x49, 0x8B, 0xC8, 0x44, 0x8A, 0xF8, 0xFF, 0x52, 0x50};
constexpr size_t kPatchAt = 0x14d;
constexpr uint8_t kPatched[] = {0x45, 0x30, 0xFF};  // xor r15b, r15b

// Game 2.51's copy of the function. r15 holds the receiver's tag for this loop's compares and nothing else.
//   +0x26c  4C 8B B9 E0 00 00 00  mov r15, [rcx+0xe0]   the receiver's tag
//   +0x273  48 8B 01              mov rax, [rcx]
//   +0x276  4D 3B FE              cmp r15, r14          r14 = pocket_radio_emitter
constexpr uint8_t kPrologue251[] = {0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x53, 0x56};
constexpr size_t kSite251 = 0x26c;
constexpr uint8_t kExpected251[] = {0x4C, 0x8B, 0xB9, 0xE0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x01, 0x4D, 0x3B, 0xFE};
constexpr uint8_t kPatched251[] = {0x45, 0x31, 0xFF, 0x0F, 0x1F, 0x40, 0x00};  // xor r15d, r15d; nop

struct Site
{
    const uint8_t* prologue;
    size_t prologueLen;
    size_t at;
    const uint8_t* expected;
    size_t expectedLen;
    size_t patchAt;
    const uint8_t* patch;
    size_t patchLen;
};
constexpr Site kSites[] = {
    {kPrologue, sizeof(kPrologue), kSite, kExpected, sizeof(kExpected), kPatchAt, kPatched, sizeof(kPatched)},
    {kPrologue251, sizeof(kPrologue251), kSite251, kExpected251, sizeof(kExpected251), kSite251, kPatched251,
     sizeof(kPatched251)},
};

// The connection thresholds the game passes to AK::SoundEngine::SetConnectionVolumeThresholds.
constexpr float kSendThresholds[] = {-70.0f, -40.0f, -40.0f, -40.0f};
constexpr size_t kUserSendIndex = 2;
constexpr float kUserSendThreshold = -96.0f;

// The station's silent predicate, the list check's only caller, and the traffic car's station picker.
constexpr uint32_t kHashSilentPredicate = 2590772874;
constexpr uint32_t kHashRandomStation = 68099298;
constexpr uint8_t kPickLimit = 100;

// The list check on 2.5 is a function of its own, called at +0x8a of the predicate. It is followed from there:
// 2.51 has no such function, and resolving a hash a game build lacks can end the game.
constexpr uint8_t kPredicatePrologue[] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C};
constexpr size_t kListCheckCall = 0x8a;
//   +0x4f  41 B0 01  mov r8b, 1    found
//   +0x52  41 8A C0  mov al, r8b   the answer; becomes mov al, 1
constexpr size_t kListCheckAt = 0x4f;
constexpr uint8_t kListCheck[] = {0x41, 0xB0, 0x01, 0x41, 0x8A, 0xC0};
constexpr size_t kListCheckPatchAt = 3;
constexpr uint8_t kListCheckPatched[] = {0xB0, 0x01, 0x90};  // mov al, 1; nop
//   +0xea  1B DB     sbb ebx, ebx
//   +0xec  83 C3 04  add ebx, 4    the limit
constexpr size_t kPickAt = 0xea;
constexpr uint8_t kPick[] = {0x1B, 0xDB, 0x83, 0xC3, 0x04};

// 2.51 has the list check inside the predicate.
//   +0x101  75 F2     jne           the list walk's loop
//   +0x103  32 C0     xor al, al    not found; becomes mov al, 1
//   +0x105  84 C0     test al, al
constexpr uint8_t kPredicatePrologue251[] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74};
constexpr size_t kListCheckAt251 = 0x101;
constexpr uint8_t kListCheck251[] = {0x75, 0xF2, 0x32, 0xC0, 0x84, 0xC0};
constexpr size_t kListCheckPatchAt251 = 2;
constexpr uint8_t kListCheckPatched251[] = {0xB0, 0x01};  // mov al, 1
constexpr size_t kPickAt251 = 0x1b4;
constexpr uint8_t kPick251[] = {0x1B, 0xC0, 0x83, 0xC0, 0x04};  // sbb eax, eax; add eax, 4
constexpr size_t kPickPatchAt = 4;

const RED4ext::v1::Sdk* g_sdk = nullptr;
RED4ext::v1::PluginHandle g_handle = nullptr;

void Log(const std::string& aText)
{
    if (g_sdk && g_sdk->logger)
    {
        g_sdk->logger->Info(g_handle, aText.c_str());
    }
}

uintptr_t ResolveByHash(uint32_t aHash)
{
    using ResolveFn = uintptr_t (*)(uint32_t);
    const HMODULE red4ext = GetModuleHandleW(L"RED4ext.dll");
    const auto resolve = red4ext ? reinterpret_cast<ResolveFn>(GetProcAddress(red4ext, "RED4ext_ResolveAddress"))
                                 : nullptr;
    return resolve ? resolve(aHash) : 0;
}

bool WriteBytes(void* aAt, const void* aData, size_t aLen)
{
    DWORD old = 0;
    if (!VirtualProtect(aAt, aLen, PAGE_EXECUTE_READWRITE, &old))
    {
        return false;
    }
    std::memcpy(aAt, aData, aLen);
    VirtualProtect(aAt, aLen, old, &old);
    FlushInstructionCache(GetCurrentProcess(), aAt, aLen);
    return true;
}

void Patch()
{
    const auto fn = reinterpret_cast<uint8_t*>(ResolveByHash(kHashListRebuild));
    if (!fn)
    {
        Log("the radio manager's list-rebuild function did not resolve - nothing patched");
        return;
    }
    const Site* site = nullptr;
    for (const auto& s : kSites)
    {
        if (std::memcmp(fn, s.prologue, s.prologueLen) == 0)
        {
            site = &s;
            break;
        }
    }
    if (!site)
    {
        Log("the resolved function does not start as expected - not this game build, nothing patched");
        return;
    }
    if (std::memcmp(fn + site->at, site->expected, site->expectedLen) == 0)
    {
        if (!WriteBytes(fn + site->patchAt, site->patch, site->patchLen))
        {
            Log("the patch site could not be made writable - nothing patched");
            return;
        }
        Log("patched: the Radioport now counts like any other receiver when a station is measured");
        return;
    }
    uint8_t already[32];
    std::memcpy(already, site->expected, site->expectedLen);
    std::memcpy(already + (site->patchAt - site->at), site->patch, site->patchLen);
    if (std::memcmp(fn + site->at, already, site->expectedLen) == 0)
    {
        Log("the patch is already in place - another copy of this plugin, or a mod carrying the same fix");
        return;
    }
    Log("the patch site does not hold the expected bytes - not this game build, nothing patched");
}
// Every copy of aPattern in the exe's read-only data.
size_t FindInRdata(const void* aPattern, size_t aLen, uint8_t** aFirst)
{
    const auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    const auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    const auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    auto section = IMAGE_FIRST_SECTION(nt);
    size_t count = 0;
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section)
    {
        if (std::memcmp(section->Name, ".rdata", 6) != 0)
        {
            continue;
        }
        uint8_t* start = base + section->VirtualAddress;
        const size_t size = section->Misc.VirtualSize;
        for (size_t at = 0; at + aLen <= size; at += 4)
        {
            if (std::memcmp(start + at, aPattern, aLen) == 0)
            {
                if (count++ == 0)
                {
                    *aFirst = start + at;
                }
            }
        }
    }
    return count;
}

void PatchSendThreshold()
{
    uint8_t* at = nullptr;
    const size_t copies = FindInRdata(kSendThresholds, sizeof(kSendThresholds), &at);
    if (copies != 1)
    {
        float patched[4];
        std::memcpy(patched, kSendThresholds, sizeof(patched));
        patched[kUserSendIndex] = kUserSendThreshold;
        uint8_t* already = nullptr;
        if (copies == 0 && FindInRdata(patched, sizeof(patched), &already) == 1)
        {
            Log("the send threshold is already -96 dB - another copy of this plugin, or a mod carrying the same fix");
            return;
        }
        Log(copies == 0 ? "no connection thresholds in this game build - send threshold left alone"
                        : "the connection thresholds appear more than once - send threshold left alone");
        return;
    }
    if (!WriteBytes(at + kUserSendIndex * sizeof(float), &kUserSendThreshold, sizeof(kUserSendThreshold)))
    {
        Log("the connection thresholds could not be made writable - send threshold left alone");
        return;
    }
    Log("patched: a radio's send is kept down to -96 dB, so it stays audible at low master volume");
}

void PatchStationLimit()
{
    const auto predicate = reinterpret_cast<uint8_t*>(ResolveByHash(kHashSilentPredicate));
    const auto picker = reinterpret_cast<uint8_t*>(ResolveByHash(kHashRandomStation));
    uint8_t* check = nullptr;
    uint8_t* pick = nullptr;
    size_t checkPatchAt = 0;
    const uint8_t* checkPatch = nullptr;
    size_t checkPatchLen = 0;
    if (predicate && picker && std::memcmp(predicate, kPredicatePrologue251, sizeof(kPredicatePrologue251)) == 0)
    {
        check = predicate + kListCheckAt251;
        pick = picker + kPickAt251;
        checkPatchAt = kListCheckPatchAt251;
        checkPatch = kListCheckPatched251;
        checkPatchLen = sizeof(kListCheckPatched251);
        if (std::memcmp(check, kListCheck251, sizeof(kListCheck251)) != 0 ||
            std::memcmp(pick, kPick251, sizeof(kPick251)) != 0)
        {
            check = nullptr;
        }
    }
    else if (predicate && picker && std::memcmp(predicate, kPredicatePrologue, sizeof(kPredicatePrologue)) == 0 &&
             predicate[kListCheckCall] == 0xE8)
    {
        int32_t rel = 0;
        std::memcpy(&rel, predicate + kListCheckCall + 1, sizeof(rel));
        check = predicate + kListCheckCall + 5 + rel + kListCheckAt;
        pick = picker + kPickAt;
        checkPatchAt = kListCheckPatchAt;
        checkPatch = kListCheckPatched;
        checkPatchLen = sizeof(kListCheckPatched);
        if (std::memcmp(check, kListCheck, sizeof(kListCheck)) != 0 || std::memcmp(pick, kPick, sizeof(kPick)) != 0)
        {
            check = nullptr;
        }
    }
    if (!check)
    {
        Log("the station limit does not hold the expected bytes - four stations at once, as the game has it");
        return;
    }
    if (!WriteBytes(check + checkPatchAt, checkPatch, checkPatchLen) ||
        !WriteBytes(pick + kPickPatchAt, &kPickLimit, sizeof(kPickLimit)))
    {
        Log("the station limit could not be made writable - not every part of it is lifted");
        return;
    }
    Log("patched: every station with a radio on plays, not only the nearest four");
}
} // namespace

RED4EXT_C_EXPORT void RED4EXT_CALL Query(RED4ext::v1::PluginInfo* aInfo)
{
    aInfo->name = L"RadioportDropoutFix";
    aInfo->author = L"Spuddeh";
    aInfo->version = RED4EXT_V1_SEMVER(1, 4, 0);
    aInfo->runtime = RED4EXT_V1_RUNTIME_VERSION_INDEPENDENT;
    aInfo->sdk = RED4EXT_V1_SDK_VERSION_CURRENT;
}

RED4EXT_C_EXPORT uint32_t RED4EXT_CALL Supports()
{
    return RED4EXT_API_VERSION_1;
}

RED4EXT_C_EXPORT bool RED4EXT_CALL Main(RED4ext::v1::PluginHandle aHandle,
                                        RED4ext::v1::EMainReason aReason, const RED4ext::v1::Sdk* aSdk)
{
    if (aReason == RED4ext::v1::EMainReason::Load)
    {
        g_sdk = aSdk;
        g_handle = aHandle;
        Patch();
        PatchSendThreshold();
        PatchStationLimit();
    }
    return true;
}
