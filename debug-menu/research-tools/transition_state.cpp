#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cstdio>
#include <cwchar>

static bool Read(HANDLE process, uintptr_t address, void* output, size_t size) {
    SIZE_T read = 0;
    return ReadProcessMemory(process, reinterpret_cast<const void*>(address), output, size, &read) && read == size;
}

static uint32_t U32(HANDLE process, uintptr_t address) {
    uint32_t value = 0;
    Read(process, address, &value, sizeof(value));
    return value;
}

static DWORD FindGame() {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    DWORD pid = 0;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, L"Game.FoFDev.SkipStartup.v10.exe") == 0) {
                pid = entry.th32ProcessID;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return pid;
}

int main() {
    const DWORD pid = FindGame();
    if (!pid) {
        std::puts("game_not_running");
        return 2;
    }
    HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!process) {
        std::printf("open_failed=%lu\n", GetLastError());
        return 3;
    }

    const uint32_t manager = U32(process, 0x006A9900);
    const uint32_t worldState = U32(process, 0x006A9974);
    const uint32_t gameplayState = U32(process, 0x006A9988);
    std::printf("pid=%lu manager=%08X world_state=%08X gameplay_state=%08X\n", pid, manager, worldState, gameplayState);
    std::printf("transition_override_69EDA4=%08X\n", U32(process, 0x0069EDA4));
    if (gameplayState)
        std::printf("gameplay_mode=%u transition_kind=%u\n", U32(process, gameplayState + 0x2C), U32(process, gameplayState + 0x34));
    if (worldState) {
        const uint32_t slot4 = U32(process, worldState + 0x04);
        const uint32_t slot8 = U32(process, worldState + 0x08);
        const uint32_t index14 = U32(process, worldState + 0x14);
        const uint32_t world = U32(process, worldState + 0x18);
        const uint32_t location = U32(process, worldState + 0x1C);
        std::printf("world_state_fields +04=%08X +08=%08X +14=%u +18=%08X +1C=%08X\n", slot4, slot8, index14, world, location);
        if (world) {
            std::printf("world_targets boss(+10)=%08X next(+14)=%08X sidekick(+18)=%08X type(+1C)=%u\n",
                        U32(process, world + 0x10), U32(process, world + 0x14),
                        U32(process, world + 0x18), U32(process, world + 0x1C));
        }
    }
    CloseHandle(process);
    return 0;
}
