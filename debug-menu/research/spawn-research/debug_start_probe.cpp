#include <windows.h>
#include <cstdint>
#include <cstdio>

template <typename T>
bool Read(HANDLE process, uintptr_t address, T& value) {
    SIZE_T got = 0;
    return ReadProcessMemory(process, reinterpret_cast<const void*>(address), &value, sizeof(value), &got) && got == sizeof(value);
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const DWORD pid = static_cast<DWORD>(std::strtoul(argv[1], nullptr, 10));
    HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!process) return 3;

    uint32_t manager = 0, worldState = 0, destination = 0;
    uint32_t frontendState = 0, frontendController = 0, frontendTrackA = 0, frontendTrackB = 0, gameManager = 0, gameplayState = 0;
    uint32_t startMode = 0, frontendMode = 0, frontendNext = 0, gameplayMode = 0;
    uint32_t worldIndex = 0, worldCurrent = 0, worldDestination = 0;
    uint32_t worldRoute = 0, worldBoss = 0, worldNext = 0, worldBranch = 0;
    int count = -1;
    Read(process, 0x006A9940, manager);
    Read(process, 0x006A9974, worldState);
    Read(process, 0x0069E72C, frontendState);
    Read(process, 0x0069E6E8, frontendController);
    if (frontendController) {
        Read(process, frontendController + 0x790, frontendTrackA);
        Read(process, frontendController + 0x794, frontendTrackB);
    }
    Read(process, 0x006A9900, gameManager);
    Read(process, 0x006A9988, gameplayState);
    Read(process, 0x0069ECEC, startMode);
    Read(process, 0x00584928 + 98 * 4, destination);
    if (worldState) {
        Read(process, worldState + 0x14, worldIndex);
        Read(process, worldState + 4 + worldIndex * 4, worldCurrent);
        Read(process, worldState + 0x1C, worldDestination);
        Read(process, worldState + 0x18, worldRoute);
        if (worldRoute) {
            Read(process, worldRoute + 0x10, worldBoss);
            Read(process, worldRoute + 0x14, worldNext);
            Read(process, worldRoute + 0x18, worldBranch);
        }
    }
    if (manager) Read(process, manager + 0x404, count);
    if (frontendState) {
        Read(process, frontendState + 8, frontendMode);
        Read(process, frontendState + 0xC, frontendNext);
    }
    if (gameplayState) Read(process, gameplayState + 0x2C, gameplayMode);
    std::printf("manager=%08X worldState=%08X destination98=%08X count=%d\n", manager, worldState, destination, count);
    if (manager) {
        int stackDepth = -1, currentScreen = -1;
        Read(process, manager + 0x4E0, stackDepth);
        Read(process, manager + 0x4E4, currentScreen);
        std::printf("screenStackDepth=%d currentScreen=%d history=", stackDepth, currentScreen);
        for (int i = 0; i < 8; ++i) {
            int screen = -1;
            Read(process, manager + 0x4C0 + i * 4, screen);
            std::printf("%s%d", i ? "," : "", screen);
        }
        std::printf("\n");
    }
    std::printf("frontendState=%08X controller=%08X tracks=%08X/%08X current=%08X next=%08X startMode=%u gameManager=%08X gameplayState=%08X gameplayMode=%u\n",
                frontendState, frontendController, frontendTrackA, frontendTrackB, frontendMode, frontendNext, startMode, gameManager, gameplayState, gameplayMode);
    std::printf("world index=%u current=%08X destination=%08X\n", worldIndex, worldCurrent, worldDestination);
    std::printf("world route=%08X boss=%08X next=%08X branch=%08X\n", worldRoute, worldBoss, worldNext, worldBranch);

    bool found = false;
    for (int i = 0; manager && i >= 0 && i < count && i < 128; ++i) {
        uint32_t object = 0;
        int id = -1;
        Read(process, manager + 4 + i * 8, object);
        Read(process, manager + 8 + i * 8, id);
        uint8_t enabled = 0, focused = 0;
        uint32_t mode = 0, vtable = 0, returnScreen = 0;
        if (object) {
            Read(process, object, vtable);
            Read(process, object + 8, enabled);
            Read(process, object + 0x64, mode);
            Read(process, object + 0x68, returnScreen);
            Read(process, object + 0x7A, focused);
        }
        std::printf("screen index=%d id=%d object=%08X enabled=%u focused=%u mode=%u return=%08X vtable=%08X\n",
                    i, id, object, enabled, focused, mode, returnScreen, vtable);
        if (id == 63) {
            std::printf("screen63 index=%d object=%08X\n", i, object);
            found = object != 0;
        }
    }
    uint32_t selected = 0;
    if (worldState) Read(process, worldState + 0x1C, selected);
    std::printf("screen63_found=%d selected=%08X\n", found ? 1 : 0, selected);
    CloseHandle(process);
    return 0;
}
