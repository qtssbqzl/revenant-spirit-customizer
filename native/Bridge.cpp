#include <windows.h>
#include <MinHook.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {
constexpr int readBase = 11007950;
constexpr int selectBase = 11008000;
constexpr unsigned slotCount = 3;
constexpr unsigned testedChoices = 133;

using ReadFlag = int (*)(void*, int);
using WriteFlag = void (*)(void*, int, int);
using FindText = const wchar_t* (*)(const uint8_t*, uint32_t);
ReadFlag readOriginal{};
WriteFlag writeOriginal{};
FindText findTextOriginal{};
HMODULE module{};
std::wstring settings;
std::wstring trace;
std::array<std::atomic<unsigned>, slotCount> selections{};
constexpr std::array<const wchar_t*, slotCount> names{L"Helen", L"Frederick", L"Sebastian"};

void Log(const char* text) {
    HANDLE file = CreateFileW(trace.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
    CloseHandle(file);
}

LONG CALLBACK TraceGameTextFault(EXCEPTION_POINTERS* exception) {
    if (exception->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto ip = exception->ContextRecord->Rip;
    if (ip != base + 0x27f572c) return EXCEPTION_CONTINUE_SEARCH;
    const auto* textTable = reinterpret_cast<const uint8_t*>(exception->ContextRecord->Rcx);
    std::array<uint8_t, 0x30> header{};
    SIZE_T bytesRead = 0;
    const bool readable = ReadProcessMemory(GetCurrentProcess(), textTable, header.data(),
                                            header.size(), &bytesRead) != FALSE;
    uint32_t rangeCount = 0;
    if (readable && bytesRead == header.size()) std::memcpy(&rangeCount, header.data() + 12, 4);
    uintptr_t returnAddress = 0;
    ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(exception->ContextRecord->Rsp),
                      &returnAddress, sizeof returnAddress, nullptr);
    char message[240]{};
    sprintf_s(message, "FamilyTextCrash rva=27f572c message=%u readable=%d rangeCount=%u caller_rva=%llx\r\n",
              static_cast<unsigned>(exception->ContextRecord->Rdx), readable ? 1 : 0,
              rangeCount, static_cast<unsigned long long>(returnAddress - base));
    Log(message);
    return EXCEPTION_CONTINUE_SEARCH;
}

const wchar_t* FindTextWithEmptyTableGuard(const uint8_t* table, uint32_t id) {
    if (table == nullptr) return nullptr;
    uint32_t rangeCount = 0;
    std::memcpy(&rangeCount, table + 0x0c, sizeof rangeCount);
    if (rangeCount != 0) return findTextOriginal(table, id);

    static std::atomic<unsigned> logged{};
    if (logged.fetch_add(1, std::memory_order_relaxed) < 12) {
        char message[112]{};
        sprintf_s(message, "FamilyTextEmptyTableSkipped message=%u\r\n", id);
        Log(message);
    }
    return nullptr;
}

int ReadFamilyFlag(void* manager, int id) {
    if (id < readBase || id >= readBase + 24) return readOriginal(manager, id);
    const unsigned offset = static_cast<unsigned>(id - readBase);
    const unsigned selected = selections[offset / 8].load();
    return static_cast<int>((selected >> (offset % 8)) & 1u);
}

void WriteFamilySelection(void* manager, int id, int value) {
    if (id < selectBase || id >= selectBase + 3 * 256) {
        writeOriginal(manager, id, value);
        return;
    }
    const unsigned offset = static_cast<unsigned>(id - selectBase);
    const unsigned slot = offset / 256;
    const unsigned choice = offset % 256;
    if (!value || choice > testedChoices) return;

    const auto digits = std::to_wstring(choice);
    const bool saved = WritePrivateProfileStringW(L"Family", names[slot], digits.c_str(), settings.c_str()) != 0;
    if (saved) selections[slot].store(choice);
    char message[128]{};
    sprintf_s(message, "FamilySelectionWrite slot=%u choice=%u saved=%d\r\n", slot, choice, saved ? 1 : 0);
    Log(message);
}

DWORD WINAPI Install(void*) {
    wchar_t path[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(module, path, MAX_PATH);
    if (!len || len == MAX_PATH) return 1;
    std::wstring directory(path, len);
    directory.resize(directory.find_last_of(L'\\') + 1);
    settings = directory + L"FamilySelection-Offline.ini";
    trace = directory + L"FamilySelection-Offline.log";
    for (unsigned slot = 0; slot < slotCount; ++slot) {
        const auto value = GetPrivateProfileIntW(L"Family", names[slot], 0, settings.c_str());
        selections[slot].store(value <= testedChoices ? value : 0);
    }

    const auto game = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    auto* read = reinterpret_cast<void*>(game + 0x60ce40);
    auto* write = reinterpret_cast<void*>(game + 0x60d330);
    auto* findText = reinterpret_cast<void*>(game + 0x27f5710);
    constexpr uint8_t readBytes[] = {0x44, 0x8b, 0x41, 0x1c, 0x44, 0x8b, 0xda, 0x33, 0xd2};
    constexpr uint8_t writeBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x44, 0x8b, 0x49, 0x1c};
    constexpr uint8_t textBytes[] = {0x45, 0x33, 0xc9, 0x4c, 0x8b, 0xd9, 0x3b, 0x51, 0x2c};
    if (std::memcmp(read, readBytes, sizeof readBytes) ||
        std::memcmp(write, writeBytes, sizeof writeBytes) ||
        std::memcmp(findText, textBytes, sizeof textBytes)) {
        Log("FamilySelectionBridge incompatible game executable\r\n");
        return 2;
    }
    if (MH_Initialize() != MH_OK) return 3;
    void* originalRead = nullptr;
    void* originalWrite = nullptr;
    void* originalFindText = nullptr;
    if (MH_CreateHook(read, reinterpret_cast<void*>(&ReadFamilyFlag), &originalRead) != MH_OK ||
        MH_CreateHook(write, reinterpret_cast<void*>(&WriteFamilySelection), &originalWrite) != MH_OK ||
        MH_CreateHook(findText, reinterpret_cast<void*>(&FindTextWithEmptyTableGuard), &originalFindText) != MH_OK) {
        MH_Uninitialize();
        Log("FamilySelectionBridge could not create hooks\r\n");
        return 4;
    }
    readOriginal = reinterpret_cast<ReadFlag>(originalRead);
    writeOriginal = reinterpret_cast<WriteFlag>(originalWrite);
    findTextOriginal = reinterpret_cast<FindText>(originalFindText);
    if (MH_QueueEnableHook(read) != MH_OK || MH_QueueEnableHook(write) != MH_OK ||
        MH_QueueEnableHook(findText) != MH_OK || MH_ApplyQueued() != MH_OK) {
        MH_Uninitialize();
        Log("FamilySelectionBridge could not activate hooks\r\n");
        return 5;
    }
    AddVectoredExceptionHandler(0, TraceGameTextFault);
    Log("FamilySelectionBridge ready, empty-text guard enabled\r\n");
    return 0;
}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        module = instance;
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, Install, nullptr, 0, nullptr);
        if (!thread) return FALSE;
        CloseHandle(thread);
    }
    return TRUE;
}

