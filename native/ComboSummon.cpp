#include <windows.h>
#include <MinHook.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <cstdio>

namespace {
struct Variant {
    std::array<int32_t, 3> npc;
    int32_t ai;
};

#include "ComboVariants.inc"

constexpr uintptr_t callRva = 0x386328;
constexpr uintptr_t createRva = 0x389000;
#ifdef REVENANT_VANILLA_SYNC
constexpr int32_t flagStart = 11007950;
constexpr wchar_t logName[] = L"RevenantFamilyVanillaSync.log";
#else
constexpr int32_t flagStart = 10007950;
constexpr wchar_t logName[] = L"RevenantFamilyCombo.log";
#endif
constexpr std::array<int32_t, 3> familyNpc{137030000, 143400000, 149610000};
using CreateBuddy = uint32_t* (*)(void*, uint32_t*, uint32_t, int, const void*, char);
using LookupEntity = void* (*)(void*, const uint64_t*);
using IsLocalOwner = uint8_t (*)(void*);
using ReadFlag = bool (*)(void*, int32_t*);
using ScheduleCleanup = bool (*)(void*, int, const char*);
using GetBuddyContext = uint8_t* (*)();
uintptr_t game{};
uintptr_t originalFix{};
ScheduleCleanup scheduleOriginal{};
uintptr_t reunionContextGetter{};
uintptr_t reunionUpdateTick{};

using Choices = std::array<uint8_t, 3>;
constexpr int familyChannel = 173;
constexpr uint64_t peerLifetime = 4000;
constexpr uint32_t rosterHash = [] {
    uint32_t hash = 2166136261u;
    for (const auto& variant : variants) {
        for (const auto npc : variant.npc) hash = (hash ^ static_cast<uint32_t>(npc)) * 16777619u;
        hash = (hash ^ static_cast<uint32_t>(variant.ai)) * 16777619u;
    }
    return hash;
}();

struct FamilyPacket {
    uint32_t magic;
    uint32_t roster;
    Choices choices;
    uint8_t version;
};
constexpr uint32_t familyMagic = 0x31534352; // RCS1
static_assert(sizeof(FamilyPacket) == 12);

struct SteamIdentity {
    int type;
    int size;
    uint8_t data[128];
};

struct SteamMessage {
    void* data;
    int size;
    uint32_t connection;
    SteamIdentity peer;
    int64_t connectionUserData;
    int64_t timeReceived;
    int64_t messageNumber;
    void (*freeData)(SteamMessage*);
    void (*release)(SteamMessage*);
};
static_assert(offsetof(SteamMessage, release) == 184);

struct PeerSelection {
    uint64_t steamId{};
    uint64_t received{};
    Choices choices{};
};
using SteamSend = int (*)(void*, const SteamIdentity*, const void*, uint32_t, int, int);
using SteamReceive = int (*)(void*, int, SteamMessage**, int);
SRWLOCK peerLock = SRWLOCK_INIT;
std::array<PeerSelection, 64> peerSelections{};
void* cacheSession{};

void Log(const char* message) {
    OutputDebugStringA(message);
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetTempPathW(MAX_PATH, path);
    if (!length || length >= MAX_PATH || wcscat_s(path, logName)) return;
    const HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                    nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, message, static_cast<DWORD>(std::strlen(message)), &written, nullptr);
    CloseHandle(file);
}

bool IsLocalBuddy(void* state) {
    if (!state) return false;
    __try {
        auto* world = *reinterpret_cast<void**>(game + 0x3c0f0a8);
        if (!world) return false;
        auto* owner = reinterpret_cast<LookupEntity>(game + 0x519140)(
            world, static_cast<const uint64_t*>(state));
        return owner && reinterpret_cast<IsLocalOwner>(game + 0x3d4180)(owner);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadChoices(Choices& choices) {
    __try {
        auto* flags = *reinterpret_cast<void**>(game + 0x3c115a8);
        if (!flags) return false;
        const auto read = reinterpret_cast<ReadFlag>(game + 0x5e7260);
        for (int slot = 0; slot < static_cast<int>(choices.size()); ++slot) {
            unsigned choice = 0;
            for (int bit = 0; bit < 8; ++bit) {
                int32_t flag = flagStart + slot * 8 + bit;
                if (read(flags, &flag)) choice |= 1u << bit;
            }
            choices[slot] = static_cast<uint8_t>(choice <= variants.size() ? choice : 0);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool IsIndividualSteamId(uint64_t id) {
    return (id >> 56) == 1 && ((id >> 52) & 0xf) == 1 && static_cast<uint32_t>(id) != 0;
}

struct SessionRecords {
    void* session{};
    uintptr_t begin{};
    size_t count{};
};

SessionRecords ReadSessionRecords() {
    __try {
        auto* session = *reinterpret_cast<uint8_t**>(game + 0x3c21ec8);
        if (!session) return {};
        const auto begin = *reinterpret_cast<uintptr_t*>(session + 0x78);
        const auto end = *reinterpret_cast<uintptr_t*>(session + 0x80);
        if (!begin || end < begin || (end - begin) % 0xf0 || (end - begin) / 0xf0 > 64) return {};
        return {session, begin, (end - begin) / 0xf0};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}

uint64_t ReadRecordKey(const SessionRecords& records, size_t index) {
    uint64_t value{};
    SIZE_T bytes{};
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(records.begin + 0xf0 * index + 0x10),
                           &value, sizeof value, &bytes) || bytes != sizeof value) return 0;
    return IsIndividualSteamId(value) ? value : 0;
}

uint64_t FindOwnerSteamId(void* state, const SessionRecords& records) {
    if (!state || !records.session) return 0;
    using KeyToIndex = int (*)(void*, const uint64_t*);
    using PlayerData = const uint8_t* (*)(int);
    using ByGameData = void* (*)(void*, uint32_t);
    __try {
        auto* world = *reinterpret_cast<void**>(game + 0x3c0f0a8);
        if (!world) return 0;
        auto* owner = reinterpret_cast<LookupEntity>(game + 0x519140)(
            world, static_cast<const uint64_t*>(state));
        if (!owner) return 0;
        uint64_t match = 0;
        for (size_t index = 0; index < records.count; ++index) {
            const auto steamId = ReadRecordKey(records, index);
            if (!steamId) continue;
            const auto player = reinterpret_cast<KeyToIndex>(game + 0xdf0470)(records.session, &steamId);
            if (player < 0 || player >= 24) continue;
            const auto* pgd = reinterpret_cast<PlayerData>(game + 0x1fe530)(player);
            if (!pgd) continue;
            const auto id = *reinterpret_cast<const uint32_t*>(pgd + 8);
            if (id == UINT32_MAX || reinterpret_cast<ByGameData>(game + 0x5197e0)(world, id) != owner) continue;
            if (match && match != steamId) return 0;
            match = steamId;
        }
        return match;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

unsigned ReadRemoteChoice(void* state, int slot) {
    const auto records = ReadSessionRecords();
    const uint64_t owner = FindOwnerSteamId(state, records);
    if (!owner) return 0;
    unsigned choice = 0;
    const auto now = GetTickCount64();
    AcquireSRWLockShared(&peerLock);
    if (cacheSession == records.session) {
        for (const auto& peer : peerSelections) {
            if (peer.steamId == owner && now - peer.received <= peerLifetime) {
                choice = peer.choices[slot];
                break;
            }
        }
    }
    ReleaseSRWLockShared(&peerLock);
    return choice;
}

bool IsCurrentPeer(const SessionRecords& records, uint64_t id) {
    if (!id) return false;
    for (size_t index = 0; index < records.count; ++index) {
        if (ReadRecordKey(records, index) == id) return true;
    }
    return false;
}

bool ValidPacket(const FamilyPacket& packet) {
    if (packet.magic != familyMagic || packet.roster != rosterHash || packet.version != 1) return false;
    for (const auto choice : packet.choices) {
        if (choice > variants.size()) return false;
    }
    return true;
}

void StorePeer(const SessionRecords& records, uint64_t id, const Choices& choices) {
    const auto now = GetTickCount64();
    bool changed = false;
    AcquireSRWLockExclusive(&peerLock);
    if (cacheSession == records.session) {
        PeerSelection* target = nullptr;
        for (auto& peer : peerSelections) {
            if (peer.steamId == id) {
                target = &peer;
                break;
            }
            if (!target && (!peer.steamId || now - peer.received > peerLifetime)) target = &peer;
        }
        if (target) {
            changed = target->steamId != id || target->choices != choices;
            *target = {id, now, choices};
        }
    }
    ReleaseSRWLockExclusive(&peerLock);
    if (changed) Log("RevenantFamilyCombo: accepted teammate family choices\r\n");
}

DWORD WINAPI SyncPeers(void*) {
    using Interface = void* (*)();
    using LocalSteamId = uint64_t (*)(void*);
    uint64_t nextSend = 0;
    void* lastSession = nullptr;
    for (;;) {
        Sleep(100);
        const auto records = ReadSessionRecords();
        if (records.session != lastSession || !records.count) {
            AcquireSRWLockExclusive(&peerLock);
            peerSelections = {};
            cacheSession = records.count ? records.session : nullptr;
            ReleaseSRWLockExclusive(&peerLock);
            lastSession = records.count ? records.session : nullptr;
            nextSend = 0;
        }
        if (!records.count) continue;
        const auto steam = GetModuleHandleW(L"steam_api64.dll");
        if (!steam) continue;
        const auto networkingInterface = reinterpret_cast<Interface>(
            GetProcAddress(steam, "SteamAPI_SteamNetworkingMessages_SteamAPI_v002"));
        const auto userInterface = reinterpret_cast<Interface>(GetProcAddress(steam, "SteamAPI_SteamUser_v021"));
        const auto userId = reinterpret_cast<LocalSteamId>(GetProcAddress(steam, "SteamAPI_ISteamUser_GetSteamID"));
        const auto send = reinterpret_cast<SteamSend>(
            GetProcAddress(steam, "SteamAPI_ISteamNetworkingMessages_SendMessageToUser"));
        const auto receive = reinterpret_cast<SteamReceive>(
            GetProcAddress(steam, "SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel"));
        if (!networkingInterface || !userInterface || !userId || !send || !receive) continue;
        auto* messages = networkingInterface();
        auto* user = userInterface();
        if (!messages || !user) continue;
        const auto local = userId(user);
        if (!IsIndividualSteamId(local)) continue;
        std::array<SteamMessage*, 16> incoming{};
        const auto count = receive(messages, familyChannel, incoming.data(), static_cast<int>(incoming.size()));
        for (int index = 0; index < count && index < static_cast<int>(incoming.size()); ++index) {
            auto* message = incoming[index];
            if (!message) continue;
            uint64_t sender{};
            if (message->peer.type == 16 && message->peer.size == sizeof sender) {
                std::memcpy(&sender, message->peer.data, sizeof sender);
            }
            if (sender != local && IsCurrentPeer(records, sender) && message->data &&
                message->size == sizeof(FamilyPacket)) {
                FamilyPacket packet{};
                std::memcpy(&packet, message->data, sizeof packet);
                if (ValidPacket(packet)) StorePeer(records, sender, packet.choices);
            }
            if (message->release) message->release(message);
        }
        const auto now = GetTickCount64();
        if (now < nextSend) continue;
        nextSend = now + 500;
        FamilyPacket packet{familyMagic, rosterHash, {}, 1};
        if (!ReadChoices(packet.choices)) continue;
        for (size_t index = 0; index < records.count; ++index) {
            const auto id = ReadRecordKey(records, index);
            if (!id || id == local) continue;
            SteamIdentity peer{16, sizeof id, {}};
            std::memcpy(peer.data, &id, sizeof id);
            // Reliable + NoNagle; use the active peer session, without changing its callbacks.
            send(messages, &peer, &packet, sizeof packet, 9, familyChannel);
        }
    }
}

bool ScheduleFamilyCleanup(void* state, int slot, const char* reason) {


    struct Batch {
        uint8_t* context;
        void* state;
        uint32_t tick;
        unsigned successfulSlots;
    };
    thread_local Batch batch{};
    const bool scheduled = scheduleOriginal(state, slot, reason);
    if (!scheduled || slot < 0 || slot > 2 || !reason || !IsLocalBuddy(state)) return scheduled;
    auto* context = reinterpret_cast<GetBuddyContext>(originalFix + reunionContextGetter)();
    if (!context) return scheduled;
    const auto tick = *reinterpret_cast<const volatile uint32_t*>(originalFix + reunionUpdateTick);
    if (batch.context != context || batch.state != state || batch.tick != tick) {
        batch = {context, state, tick, 0};
    }
    if (std::strcmp(reason, "try_use_post") == 0) batch.successfulSlots |= 1u << slot;
    if ((batch.successfulSlots & (batch.successfulSlots - 1)) != 0) {
        // Only the pending single-slot cleanup job is canceled. The original call has
        // already reported success to preserve its ordinary summon/recall control flow.
        void* queuedState{};
        std::memcpy(&queuedState, context + 0x248, sizeof queuedState);
        uint32_t dueTick{};
        std::memcpy(&dueTick, context + 0x25c, sizeof dueTick);
        if (context[0x240] && queuedState == state && dueTick == tick + 30) {
            context[0x240] = 0;
            Log("RevenantFamilyCombo: canceled single-slot cleanup for same-tick summons\r\n");
        }
    }
    return scheduled;
}

void InstallReunionFix() {
    HMODULE module{};
    for (unsigned attempt = 0; attempt < 150 && !module; ++attempt) {
        module = GetModuleHandleW(L"RevenantFix.dll");
        if (!module) Sleep(100);
    }
    if (!module) {
        Log("RevenantFamilyCombo: original RevenantFix missing; reunion fix inactive\r\n");
        return;
    }
    originalFix = reinterpret_cast<uintptr_t>(module);

    constexpr uint8_t prologue[]{0x48, 0x8b, 0xc4, 0x57, 0x41, 0x56, 0x41, 0x57,
                                0x48, 0x83, 0xec, 0x50, 0x4d, 0x8b, 0xf8, 0x44};
    constexpr uint8_t tickRead[]{0x8b, 0x1d, 0x91, 0xaa, 0xe9, 0x00, 0x83, 0xc3, 0x1e};
    constexpr uint8_t contextRead[]{0x48, 0x83, 0xec, 0x38, 0x8b, 0x0d, 0x26, 0x0d, 0xf0, 0x00};
    const auto matches = [](const void* address, const auto& expected) {
        uint8_t actual[sizeof expected]{};
        SIZE_T bytes{};
        return ReadProcessMemory(GetCurrentProcess(), address, actual, sizeof actual, &bytes) &&
               bytes == sizeof actual && !std::memcmp(actual, expected, sizeof actual);
    };
    constexpr uint8_t updatedTickRead[]{0x8b, 0x1d, 0x41, 0xb4, 0xe9, 0x00, 0x83, 0xc3, 0x1e};
    constexpr uint8_t updatedContextRead[]{0x48, 0x83, 0xec, 0x38, 0x8b, 0x0d, 0x76, 0x1d, 0xf0, 0x00};
    uint8_t* scheduler = nullptr;
    constexpr uint8_t preview6TickRead[]{0x8b, 0x1d, 0x31, 0x41, 0xf0, 0x00, 0x83, 0xc3, 0x1e};
    constexpr uint8_t preview6ContextRead[]{0x48, 0x83, 0xec, 0x38, 0x8b, 0x0d, 0x66, 0x2a, 0xf7, 0x00};
    constexpr uint8_t preview8TickRead[]{0x8b, 0x1d, 0xd1, 0x53, 0xf0, 0x00, 0x83, 0xc3, 0x1e};
    constexpr uint8_t preview8ContextRead[]{0x48, 0x83, 0xec, 0x38, 0x8b, 0x0d, 0xc6, 0x41, 0xf7, 0x00};
    if (matches(reinterpret_cast<void*>(originalFix + 0x7ba80), prologue) &&
        matches(reinterpret_cast<void*>(originalFix + 0x7bb3d), preview8TickRead) &&
        matches(reinterpret_cast<void*>(originalFix + 0x27c90), preview8ContextRead)) {
        scheduler = reinterpret_cast<uint8_t*>(originalFix + 0x7ba80);
        reunionContextGetter = 0x27c90;
        reunionUpdateTick = 0xf80f14;
    } else if (matches(reinterpret_cast<void*>(originalFix + 0x79d30), prologue) &&
        matches(reinterpret_cast<void*>(originalFix + 0x79ded), preview6TickRead) &&
        matches(reinterpret_cast<void*>(originalFix + 0x263e0), preview6ContextRead)) {
        scheduler = reinterpret_cast<uint8_t*>(originalFix + 0x79d30);
        reunionContextGetter = 0x263e0;
        reunionUpdateTick = 0xf7df24;
    } else if (matches(reinterpret_cast<void*>(originalFix + 0x6ebe0), prologue) &&
        matches(reinterpret_cast<void*>(originalFix + 0x6ec9d), updatedTickRead) &&
        matches(reinterpret_cast<void*>(originalFix + 0x21ff0), updatedContextRead)) {
        scheduler = reinterpret_cast<uint8_t*>(originalFix + 0x6ebe0);
        reunionContextGetter = 0x21ff0;
        reunionUpdateTick = 0xf0a0e4;
    } else if (matches(reinterpret_cast<void*>(originalFix + 0x6e590), prologue) &&
               matches(reinterpret_cast<void*>(originalFix + 0x6e64d), tickRead) &&
               matches(reinterpret_cast<void*>(originalFix + 0x22040), contextRead)) {
        scheduler = reinterpret_cast<uint8_t*>(originalFix + 0x6e590);
        reunionContextGetter = 0x22040;
        reunionUpdateTick = 0xf090e4;
    } else {
        Log("RevenantFamilyCombo: unsupported existing RevenantFix; reunion fix inactive\r\n");
        return;
    }
    void* previous{};
    if (MH_Initialize() != MH_OK ||
        MH_CreateHook(scheduler, reinterpret_cast<void*>(&ScheduleFamilyCleanup), &previous) != MH_OK) {
        Log("RevenantFamilyCombo: reunion hook creation failed\r\n");
        return;
    }
    scheduleOriginal = reinterpret_cast<ScheduleCleanup>(previous);
    if (MH_EnableHook(scheduler) != MH_OK) {
        MH_RemoveHook(scheduler);
        Log("RevenantFamilyCombo: reunion hook activation failed\r\n");
        return;
    }
    Log("RevenantFamilyCombo: same-tick reunion cleanup fix installed\r\n");
}

uint32_t* CreateSelectedBuddy(void* state, uint32_t* output, uint32_t owner, int slot,
                               const void* data, char flags) {
    std::array<int32_t, 3> replacement{};
    if (data && slot >= 0 && slot < static_cast<int>(familyNpc.size())) {
        std::memcpy(replacement.data(), data, sizeof replacement);
        if (replacement[0] == familyNpc[slot] && replacement[2] < 0) {
            const bool local = IsLocalBuddy(state);
            Choices choices{};
            const auto selection = local ? (ReadChoices(choices) ? choices[slot] : 0u) : ReadRemoteChoice(state, slot);
            if (selection > 0 && selection <= variants.size() && variants[selection - 1].npc[slot] != 0) {
                const auto& variant = variants[selection - 1];
                replacement[0] = variant.npc[slot];
                replacement[1] = variant.ai;
                data = replacement.data();
                Log(local ? "RevenantFamilyCombo: local selection applied\r\n"
                          : "RevenantFamilyCombo: remote owner's selection applied\r\n");
            } else if (!local) {
                Log("RevenantFamilyCombo: remote slot used native family (default or selection unavailable)\r\n");
            }
        }
    }
    return reinterpret_cast<CreateBuddy>(game + createRva)(state, output, owner, slot, data, flags);
}

void* AllocateRelay(uintptr_t call) {
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    const uintptr_t grain = info.dwAllocationGranularity;
    const uintptr_t aligned = call - call % grain;
    constexpr uintptr_t reach = 0x70000000;
    for (uintptr_t distance = grain; distance < reach; distance += grain) {
        for (const uintptr_t candidate : {aligned + distance, aligned > distance ? aligned - distance : 0}) {
            if (!candidate) continue;
            MEMORY_BASIC_INFORMATION memory{};
            if (!VirtualQuery(reinterpret_cast<void*>(candidate), &memory, sizeof memory) ||
                memory.State != MEM_FREE) continue;
            if (auto* relay = VirtualAlloc(reinterpret_cast<void*>(candidate), 4096,
                                           MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) return relay;
        }
    }
    return nullptr;
}

DWORD WINAPI Install(void*) {
    game = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    auto* call = reinterpret_cast<uint8_t*>(game + callRva);
    constexpr std::array<uint8_t, 5> expected{0xe8, 0xd3, 0x2c, 0x00, 0x00};
    if (std::memcmp(call, expected.data(), expected.size()) != 0) {
        Log("RevenantFamilyCombo: original caller signature mismatch; no changes applied\r\n");
        return 1;
    }
    auto* relay = static_cast<uint8_t*>(AllocateRelay(reinterpret_cast<uintptr_t>(call)));
    if (!relay) return 2;
    constexpr std::array<uint8_t, 6> jump{0xff, 0x25, 0, 0, 0, 0};
    const auto target = reinterpret_cast<uintptr_t>(&CreateSelectedBuddy);
    std::memcpy(relay, jump.data(), jump.size());
    std::memcpy(relay + jump.size(), &target, sizeof target);
    const auto delta = reinterpret_cast<intptr_t>(relay) - reinterpret_cast<intptr_t>(call + 5);
    DWORD protection{};
    if (delta < std::numeric_limits<int32_t>::min() || delta > std::numeric_limits<int32_t>::max() ||
        !VirtualProtect(relay, 4096, PAGE_EXECUTE_READ, &protection) ||
        !VirtualProtect(call, expected.size(), PAGE_EXECUTE_READWRITE, &protection)) {
        VirtualFree(relay, 0, MEM_RELEASE);
        return 3;
    }
    FlushInstructionCache(GetCurrentProcess(), relay, 14);
    const auto displacement = static_cast<int32_t>(delta);
    std::memcpy(call + 1, &displacement, sizeof displacement);
    FlushInstructionCache(GetCurrentProcess(), call, expected.size());
    DWORD ignored{};
    VirtualProtect(call, expected.size(), protection, &ignored);
    Log("RevenantFamilyCombo: caller installed; original CreateBuddy preserved\r\n");
#ifndef REVENANT_VANILLA_SYNC
    InstallReunionFix();
#endif
    if (const HANDLE worker = CreateThread(nullptr, 0, SyncPeers, nullptr, 0, nullptr)) CloseHandle(worker);
    return 0;
}
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        const HANDLE worker = CreateThread(nullptr, 0, Install, nullptr, 0, nullptr);
        if (!worker) return FALSE;
        CloseHandle(worker);
    }
    return TRUE;
}
