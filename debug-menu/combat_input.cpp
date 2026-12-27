#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

static BOOL CALLBACK FindWindow(HWND window, LPARAM parameter) {
    DWORD owner = 0;
    GetWindowThreadProcessId(window, &owner);
    auto* result = reinterpret_cast<std::pair<DWORD, HWND>*>(parameter);
    if (owner == result->first && IsWindowVisible(window) && GetWindow(window, GW_OWNER) == nullptr) {
        result->second = window;
        return FALSE;
    }
    return TRUE;
}

static void Key(WORD key) {
    INPUT input[2]{};
    input[0].type = INPUT_KEYBOARD;
    input[0].ki.wVk = key;
    input[1] = input[0];
    input[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, input, sizeof(INPUT));
}

static void Click() {
    INPUT input[2]{};
    input[0].type = INPUT_MOUSE;
    input[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    input[1].type = INPUT_MOUSE;
    input[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, input, sizeof(INPUT));
}

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) return 2;
    const DWORD pid = std::strtoul(argv[1], nullptr, 10);
    std::pair<DWORD, HWND> target{pid, nullptr};
    EnumWindows(FindWindow, reinterpret_cast<LPARAM>(&target));
    if (!target.second) return 3;
    SetForegroundWindow(target.second);
    Sleep(100);
    const bool alreadyUnpaused = argc == 3 &&
        (std::strcmp(argv[2], "unpaused") == 0 || std::strcmp(argv[2], "unpaused-no-pause") == 0);
    const bool leaveUnpaused = argc == 3 && std::strcmp(argv[2], "unpaused-no-pause") == 0;
    if (!alreadyUnpaused) {
        Key(VK_ESCAPE);
        Sleep(100);
    }
    Click();
    Sleep(700);
    if (!leaveUnpaused) Key(VK_ESCAPE); // pause before a second hit can land
    return 0;
}
