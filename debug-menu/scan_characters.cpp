#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

static bool Read(HANDLE process, uintptr_t address, void* output, size_t size) {
    SIZE_T got = 0;
    return ReadProcessMemory(process, reinterpret_cast<const void*>(address), output, size, &got) && got == size;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: scan_characters.exe PID\n");
        return 2;
    }
    const DWORD pid = std::strtoul(argv[1], nullptr, 10);
    HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!process) return 3;

    constexpr uintptr_t damageFunction = 0x0045875f;
    MEMORY_BASIC_INFORMATION info{};
    uintptr_t cursor = 0;
    unsigned matches = 0;
    while (VirtualQueryEx(process, reinterpret_cast<void*>(cursor), &info, sizeof(info)) == sizeof(info)) {
        const DWORD protection = info.Protect & 0xff;
        const bool writable = protection == PAGE_READWRITE || protection == PAGE_WRITECOPY ||
                              protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY;
        if (info.State == MEM_COMMIT && writable && !(info.Protect & PAGE_GUARD)) {
            constexpr SIZE_T chunkSize = 16u * 1024u * 1024u;
            for (SIZE_T chunkOffset = 0; chunkOffset < info.RegionSize; chunkOffset += chunkSize) {
                const SIZE_T requested = (info.RegionSize - chunkOffset < chunkSize) ?
                    info.RegionSize - chunkOffset : chunkSize;
                std::vector<unsigned char> bytes(requested);
                SIZE_T got = 0;
                auto chunkBase = reinterpret_cast<unsigned char*>(info.BaseAddress) + chunkOffset;
                if (!ReadProcessMemory(process, chunkBase, bytes.data(), bytes.size(), &got)) continue;
                for (SIZE_T offset = 0; offset + 4 <= got; offset += 4) {
                    uint32_t vtable = 0;
                    std::memcpy(&vtable, bytes.data() + offset, sizeof(vtable));
                    if (vtable < 0x00500000 || vtable > 0x00600000 || (vtable & 3)) continue;
                    const uintptr_t object = reinterpret_cast<uintptr_t>(chunkBase) + offset;
                    unsigned char faction = 0;
                    float health = 0.0f, maximum = 0.0f;
                    if (!Read(process, object + 0x304, &faction, sizeof(faction)) ||
                        !Read(process, object + 0x398, &health, sizeof(health)) ||
                        !Read(process, object + 0x39c, &maximum, sizeof(maximum))) continue;
                    if (!(faction <= 1 && health > -1000.0f && health <= maximum * 2.0f &&
                          maximum >= 1.0f && maximum <= 10000.0f)) continue;
                    uint32_t firstVirtual = 0, damage = 0;
                    if (!Read(process, static_cast<uintptr_t>(vtable), &firstVirtual, sizeof(firstVirtual)) ||
                        !Read(process, static_cast<uintptr_t>(vtable) + 0x28, &damage, sizeof(damage)) ||
                        firstVirtual < 0x00401000 || firstVirtual > 0x00550000 ||
                        damage < 0x00401000 || damage > 0x00550000) continue;
                    std::printf("object=0x%08zx vtable=0x%08x damage=0x%08x faction=%u health=%g max=%g%s\n",
                                static_cast<size_t>(object), vtable, damage, faction, health, maximum,
                                damage == damageFunction ? " shared-damage" : "");
                    ++matches;
                }
            }
        }
        const uintptr_t next = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (next <= cursor) break;
        cursor = next;
    }
    std::fprintf(stderr, "matches=%u\n", matches);
    CloseHandle(process);
    return 0;
}
