#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

struct Candidate {
    uintptr_t address;
    uint32_t initialBits;
    uint32_t bits;
    bool asFloat;
};

static bool FloatValue(uint32_t bits, float& value) {
    std::memcpy(&value, &bits, sizeof(value));
    return value >= 0.0f && value <= 1000.0f;
}

static bool BaselineFloat(uint32_t bits, float& value) {
    return FloatValue(bits, value) && value >= 0.01f;
}

static bool IntegerValue(uint32_t bits) {
    return bits <= 10000;
}

static BOOL CALLBACK FindWindowForPid(HWND window, LPARAM parameter) {
    DWORD owner = 0;
    GetWindowThreadProcessId(window, &owner);
    auto* result = reinterpret_cast<std::pair<DWORD, HWND>*>(parameter);
    if (owner == result->first && IsWindowVisible(window) && GetWindow(window, GW_OWNER) == nullptr) {
        result->second = window;
        return FALSE;
    }
    return TRUE;
}

static void Key(WORD virtualKey) {
    INPUT input[2]{};
    input[0].type = INPUT_KEYBOARD;
    input[0].ki.wVk = virtualKey;
    input[1] = input[0];
    input[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, input, sizeof(INPUT));
}

static void Attack() {
    INPUT input[2]{};
    input[0].type = INPUT_MOUSE;
    input[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    input[1].type = INPUT_MOUSE;
    input[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, input, sizeof(INPUT));
}

static std::vector<Candidate> Baseline(HANDLE process) {
    std::vector<Candidate> candidates;
    MEMORY_BASIC_INFORMATION mbi{};
    uintptr_t cursor = 0;
    while (VirtualQueryEx(process, reinterpret_cast<void*>(cursor), &mbi, sizeof(mbi)) == sizeof(mbi)) {
        const DWORD protection = mbi.Protect & 0xff;
        const bool writable = protection == PAGE_READWRITE || protection == PAGE_WRITECOPY ||
                              protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY;
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && writable &&
            !(mbi.Protect & PAGE_GUARD) && mbi.RegionSize <= 32u * 1024u * 1024u) {
            std::vector<unsigned char> bytes(mbi.RegionSize);
            SIZE_T got = 0;
            if (ReadProcessMemory(process, mbi.BaseAddress, bytes.data(), bytes.size(), &got)) {
                for (SIZE_T offset = 0; offset + 4 <= got; offset += 4) {
                    uint32_t bits = 0;
                    std::memcpy(&bits, bytes.data() + offset, sizeof(bits));
                    float value = 0.0f;
                    const uintptr_t address = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + offset;
                    if (BaselineFloat(bits, value)) candidates.push_back({address, bits, bits, true});
                    if (bits >= 1 && IntegerValue(bits)) candidates.push_back({address, bits, bits, false});
                }
            }
        }
        const uintptr_t next = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (next <= cursor) break;
        cursor = next;
    }
    return candidates;
}

int main(int argc, char** argv) {
    if (argc != 5 && argc != 6) {
        std::fprintf(stderr, "usage: controlled_combat_trace.exe PID enemy|player ROUNDS ACTIVE_MS [paused]\n");
        return 2;
    }
    const DWORD pid = std::strtoul(argv[1], nullptr, 10);
    const bool attackEnemy = std::strcmp(argv[2], "enemy") == 0;
    const bool observePlayer = std::strcmp(argv[2], "player") == 0;
    const unsigned rounds = std::strtoul(argv[3], nullptr, 10);
    const DWORD activeMs = std::strtoul(argv[4], nullptr, 10);
    if ((!attackEnemy && !observePlayer) || rounds == 0 || activeMs < 250) return 2;

    HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!process) return 3;
    std::pair<DWORD, HWND> target{pid, nullptr};
    EnumWindows(FindWindowForPid, reinterpret_cast<LPARAM>(&target));
    if (!target.second) return 4;
    SetForegroundWindow(target.second);
    Sleep(250);

    // Begin from a paused frame, so baseline and every comparison are quiescent.
    if (argc != 6 || std::strcmp(argv[5], "paused") != 0) Key(VK_ESCAPE);
    Sleep(600);
    auto candidates = Baseline(process);
    std::fprintf(stderr, "mode=%s baseline=%zu rounds=%u active_ms=%lu\n",
                 argv[2], candidates.size(), rounds, activeMs);

    for (unsigned round = 0; round < rounds; ++round) {
        Key(VK_ESCAPE);
        const DWORD step = attackEnemy ? 180 : activeMs;
        const DWORD iterations = attackEnemy ? std::max<DWORD>(1, activeMs / step) : 1;
        for (DWORD i = 0; i < iterations; ++i) {
            if (attackEnemy) Attack();
            Sleep(step);
        }
        Key(VK_ESCAPE);
        Sleep(500);

        candidates.erase(std::remove_if(candidates.begin(), candidates.end(), [&](Candidate& candidate) {
            uint32_t now = 0;
            SIZE_T got = 0;
            if (!ReadProcessMemory(process, reinterpret_cast<void*>(candidate.address), &now, sizeof(now), &got) || got != 4)
                return true;
            bool decreased = false;
            if (candidate.asFloat) {
                float before = 0.0f, after = 0.0f;
                if (!FloatValue(candidate.bits, before) || !FloatValue(now, after)) return true;
                decreased = after + 0.00001f < before;
            } else {
                if (!IntegerValue(now)) return true;
                decreased = now < candidate.bits;
            }
            candidate.bits = now;
            return !decreased;
        }), candidates.end());
        std::fprintf(stderr, "round=%u candidates=%zu\n", round + 1, candidates.size());
    }

    for (const Candidate& candidate : candidates) {
        float initial = 0.0f, value = 0.0f;
        std::memcpy(&initial, &candidate.initialBits, sizeof(initial));
        std::memcpy(&value, &candidate.bits, sizeof(value));
        std::printf("0x%08zx type:%s initial_u:%u final_u:%u initial_f:%g final_f:%g\n",
                    static_cast<size_t>(candidate.address), candidate.asFloat ? "float" : "int",
                    candidate.initialBits, candidate.bits, initial, value);
    }
    // Leave the game paused for safe inspection and the next controlled run.
    CloseHandle(process);
    return 0;
}
