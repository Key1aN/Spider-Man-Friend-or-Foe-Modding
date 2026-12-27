#define _WIN32_WINNT 0x0600
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

struct ModuleInfo {
    uintptr_t base;
    uint32_t size;
    std::wstring path;
};

static uint32_t ReadImageSize(HANDLE process, uintptr_t base) {
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS32 nt{};
    SIZE_T read = 0;
    if (!ReadProcessMemory(process, reinterpret_cast<void*>(base), &dos, sizeof(dos), &read) ||
        dos.e_magic != IMAGE_DOS_SIGNATURE) return 0;
    if (!ReadProcessMemory(process, reinterpret_cast<void*>(base + dos.e_lfanew), &nt, sizeof(nt), &read) ||
        nt.Signature != IMAGE_NT_SIGNATURE) return 0;
    return nt.OptionalHeader.SizeOfImage;
}

static std::wstring PathFromHandle(HANDLE file) {
    if (!file || file == INVALID_HANDLE_VALUE) return L"<unknown>";
    wchar_t path[2048]{};
    const DWORD count = GetFinalPathNameByHandleW(file, path, 2048, FILE_NAME_NORMALIZED);
    return count && count < 2048 ? std::wstring(path, count) : L"<unknown>";
}

static const ModuleInfo* FindModule(const std::vector<ModuleInfo>& modules, uintptr_t address) {
    for (const auto& module : modules)
        if (address >= module.base && address < module.base + module.size) return &module;
    return nullptr;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) {
        std::fwprintf(stderr, L"usage: crash_capture.exe <game.exe> <output-directory>\n");
        return 2;
    }
    SetCurrentDirectoryW(argv[2]);
    std::wstring command = L"\"" + std::wstring(argv[1]) + L"\"";
    std::vector<wchar_t> commandLine(command.begin(), command.end());
    commandLine.push_back(0);

    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION processInfo{};
    if (!CreateProcessW(argv[1], commandLine.data(), nullptr, nullptr, FALSE,
                        DEBUG_ONLY_THIS_PROCESS | CREATE_NEW_PROCESS_GROUP,
                        nullptr, argv[2], &startup, &processInfo)) {
        std::fwprintf(stderr, L"CreateProcess failed: %lu\n", GetLastError());
        return 3;
    }

    const std::wstring logPath = std::wstring(argv[2]) + L"\\FoFDev-crash-capture.txt";
    const std::wstring dumpPath = std::wstring(argv[2]) + L"\\FoFDev-crash-capture.dmp";
    FILE* log = _wfopen(logPath.c_str(), L"wb");
    if (!log) return 4;
    std::vector<ModuleInfo> modules;
    bool captured = false;
    DEBUG_EVENT event{};

    while (WaitForDebugEvent(&event, INFINITE)) {
        DWORD disposition = DBG_CONTINUE;
        if (event.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT) {
            const auto& info = event.u.CreateProcessInfo;
            modules.push_back({reinterpret_cast<uintptr_t>(info.lpBaseOfImage),
                               ReadImageSize(processInfo.hProcess, reinterpret_cast<uintptr_t>(info.lpBaseOfImage)),
                               PathFromHandle(info.hFile)});
            if (info.hFile) CloseHandle(info.hFile);
        } else if (event.dwDebugEventCode == LOAD_DLL_DEBUG_EVENT) {
            const auto& info = event.u.LoadDll;
            modules.push_back({reinterpret_cast<uintptr_t>(info.lpBaseOfDll),
                               ReadImageSize(processInfo.hProcess, reinterpret_cast<uintptr_t>(info.lpBaseOfDll)),
                               PathFromHandle(info.hFile)});
            if (info.hFile) CloseHandle(info.hFile);
        } else if (event.dwDebugEventCode == EXCEPTION_DEBUG_EVENT) {
            const auto& exception = event.u.Exception.ExceptionRecord;
            if (exception.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && !captured) {
                captured = true;
                HANDLE thread = OpenThread(THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, event.dwThreadId);
                CONTEXT context{};
                context.ContextFlags = CONTEXT_FULL;
                GetThreadContext(thread, &context);
                std::fprintf(log, "exception=0x%08lX first_chance=%lu address=0x%08lX operation=%llu target=0x%08llX\r\n",
                             exception.ExceptionCode, event.u.Exception.dwFirstChance,
                             reinterpret_cast<uintptr_t>(exception.ExceptionAddress),
                             exception.NumberParameters > 0 ? exception.ExceptionInformation[0] : 0,
                             exception.NumberParameters > 1 ? exception.ExceptionInformation[1] : 0);
                std::fprintf(log, "EAX=%08lX EBX=%08lX ECX=%08lX EDX=%08lX ESI=%08lX EDI=%08lX EBP=%08lX ESP=%08lX EIP=%08lX EFLAGS=%08lX\r\n",
                             context.Eax, context.Ebx, context.Ecx, context.Edx, context.Esi,
                             context.Edi, context.Ebp, context.Esp, context.Eip, context.EFlags);
                std::fprintf(log, "\r\nmodules:\r\n");
                std::sort(modules.begin(), modules.end(), [](const ModuleInfo& a, const ModuleInfo& b) { return a.base < b.base; });
                for (const auto& module : modules)
                    std::fwprintf(log, L"%08X-%08X %ls\r\n", static_cast<unsigned>(module.base),
                                  static_cast<unsigned>(module.base + module.size), module.path.c_str());

                uint32_t stack[256]{};
                SIZE_T bytesRead = 0;
                ReadProcessMemory(processInfo.hProcess, reinterpret_cast<void*>(context.Esp), stack, sizeof(stack), &bytesRead);
                std::fprintf(log, "\r\nstack words (%zu read):\r\n", static_cast<size_t>(bytesRead));
                for (size_t i = 0; i < bytesRead / sizeof(uint32_t); ++i) {
                    const ModuleInfo* module = FindModule(modules, stack[i]);
                    if (module)
                        std::fwprintf(log, L"ESP+%03zX %08X -> %ls+0x%X\r\n", i * 4, stack[i],
                                      module->path.c_str(), static_cast<unsigned>(stack[i] - module->base));
                    else if (i < 32)
                        std::fprintf(log, "ESP+%03zX %08X\r\n", i * 4, stack[i]);
                }
                std::fflush(log);

                HANDLE dump = CreateFileW(dumpPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
                if (dump != INVALID_HANDLE_VALUE) {
                    MINIDUMP_EXCEPTION_INFORMATION exceptionInfo{event.dwThreadId, nullptr, FALSE};
                    MiniDumpWriteDump(processInfo.hProcess, processInfo.dwProcessId, dump,
                                      static_cast<MINIDUMP_TYPE>(MiniDumpWithThreadInfo | MiniDumpWithIndirectlyReferencedMemory),
                                      nullptr, nullptr, nullptr);
                    CloseHandle(dump);
                }
                if (thread) CloseHandle(thread);
                disposition = DBG_EXCEPTION_NOT_HANDLED;
            } else if (exception.ExceptionCode == EXCEPTION_BREAKPOINT) {
                disposition = DBG_CONTINUE;
            } else {
                disposition = DBG_EXCEPTION_NOT_HANDLED;
            }
        } else if (event.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) {
            ContinueDebugEvent(event.dwProcessId, event.dwThreadId, disposition);
            break;
        }
        ContinueDebugEvent(event.dwProcessId, event.dwThreadId, disposition);
        if (captured) break;
    }

    std::fclose(log);
    TerminateProcess(processInfo.hProcess, 1);
    CloseHandle(processInfo.hThread);
    CloseHandle(processInfo.hProcess);
    return captured ? 0 : 5;
}
