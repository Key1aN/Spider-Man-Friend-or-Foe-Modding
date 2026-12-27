#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

struct Candidate {
    uintptr_t address;
    uint32_t bits;
};

static bool Plausible(uint32_t bits) {
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    const bool plausibleFloat = value >= 0.5f && value <= 1000.0f;
    const bool plausibleInteger = bits >= 1 && bits <= 10000;
    return plausibleFloat || plausibleInteger;
}

int main(int argc, char** argv) {
    if (argc < 3 || argc > 4) {
        std::fprintf(stderr, "usage: combat_trace.exe PID DELAY_MS [ROUNDS]\n");
        return 2;
    }
    const DWORD pid = std::strtoul(argv[1], nullptr, 10);
    const DWORD delay = std::strtoul(argv[2], nullptr, 10);
    const unsigned rounds = argc == 4 ? std::strtoul(argv[3], nullptr, 10) : 1;
    HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_SUSPEND_RESUME, FALSE, pid);
    if (!process) return 3;

    std::vector<Candidate> candidates;
    MEMORY_BASIC_INFORMATION mbi{};
    uintptr_t cursor = 0;
    while (VirtualQueryEx(process, reinterpret_cast<void*>(cursor), &mbi, sizeof(mbi)) == sizeof(mbi)) {
        const DWORD p = mbi.Protect & 0xff;
        const bool readableWritable = p == PAGE_READWRITE || p == PAGE_WRITECOPY ||
                                      p == PAGE_EXECUTE_READWRITE || p == PAGE_EXECUTE_WRITECOPY;
        if (mbi.State == MEM_COMMIT && readableWritable && !(mbi.Protect & PAGE_GUARD) && mbi.RegionSize <= 32u * 1024u * 1024u) {
            std::vector<unsigned char> bytes(mbi.RegionSize);
            SIZE_T got = 0;
            if (ReadProcessMemory(process, mbi.BaseAddress, bytes.data(), bytes.size(), &got)) {
                for (SIZE_T offset = 0; offset + 4 <= got; offset += 4) {
                    uint32_t bits;
                    std::memcpy(&bits, bytes.data() + offset, 4);
                    if (Plausible(bits)) candidates.push_back({reinterpret_cast<uintptr_t>(mbi.BaseAddress) + offset, bits});
                }
            }
        }
        const uintptr_t next = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (next <= cursor) break;
        cursor = next;
    }
    using NtProcessFn = LONG (NTAPI*)(HANDLE);
    auto suspend = reinterpret_cast<NtProcessFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtSuspendProcess"));
    auto resume = reinterpret_cast<NtProcessFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtResumeProcess"));
    std::fprintf(stderr, "baseline candidates=%zu delay_ms=%lu rounds=%u\n", candidates.size(), delay, rounds);
    if (rounds > 1 && suspend) suspend(process);
    for (unsigned round = 0; round < rounds; ++round) {
        if (rounds > 1 && resume) resume(process);
        Sleep(delay);
        if (rounds > 1 && suspend) suspend(process);
        candidates.erase(std::remove_if(candidates.begin(), candidates.end(), [&](Candidate& c) {
            uint32_t now = 0; SIZE_T got = 0;
            if (!ReadProcessMemory(process, reinterpret_cast<void*>(c.address), &now, 4, &got) || got != 4 || !Plausible(now)) return true;
            float oldFloat, newFloat; std::memcpy(&oldFloat, &c.bits, 4); std::memcpy(&newFloat, &now, 4);
            const bool decreased = (oldFloat >= 0.5f && oldFloat <= 1000.0f && newFloat >= 0.0f && newFloat < oldFloat) ||
                                   (c.bits >= 1 && c.bits <= 10000 && now < c.bits);
            c.bits = now;
            return !decreased;
        }), candidates.end());
        std::fprintf(stderr, "round=%u decreasing=%zu\n", round + 1, candidates.size());
        if (candidates.size() <= 100) {
            for (const Candidate& c : candidates) {
                float value;
                std::memcpy(&value, &c.bits, 4);
                std::fprintf(stderr, "  0x%08zx u:%u f:%g\n",
                             static_cast<size_t>(c.address), c.bits, value);
            }
        }
    }
    if (rounds > 1 && resume) resume(process);
    for (const Candidate& c : candidates) {
        uint32_t now = 0;
        SIZE_T got = 0;
        if (!ReadProcessMemory(process, reinterpret_cast<void*>(c.address), &now, 4, &got) || got != 4) now = c.bits;
        float oldFloat, newFloat;
        std::memcpy(&oldFloat, &c.bits, 4);
        std::memcpy(&newFloat, &now, 4);
        std::printf("0x%08zx u:%u f:%g\n", static_cast<size_t>(c.address), c.bits, oldFloat);
    }
    CloseHandle(process);
    return 0;
}
