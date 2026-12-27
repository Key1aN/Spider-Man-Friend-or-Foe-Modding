#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include "event_probe.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace fofprobe {

constexpr uintptr_t kGameManagerPointer = 0x006A9900;
constexpr uintptr_t kWorldContextPointer = 0x006A9974;
constexpr uintptr_t kGameplayStatePointer = 0x006A9988;
constexpr uintptr_t kCharacterVtable = 0x00564528;
constexpr DWORD kSamplePeriodMs = 100;
constexpr DWORD kHistoryMs = 8000;
constexpr size_t kMaxRangeBytes = 1024 * 1024;
constexpr size_t kMaxTotalSampleBytes = 2 * 1024 * 1024;
constexpr LONG kProbeVersion = 1;

enum class ResolveKind { Absolute, Pointer };
enum class MarkerKind { Baseline, Start, Active, End, ManualExport };

struct RangeSpec {
    std::string name;
    ResolveKind kind = ResolveKind::Absolute;
    uintptr_t address = 0;
    std::vector<uint32_t> offsets;
    uint32_t length = 0;
    bool candidate = false;
    bool writerWatch = false;
};

struct Segment {
    std::string name;
    uintptr_t address = 0;
    std::vector<unsigned char> bytes;
    bool readable = false;
};

struct Sample {
    uint64_t ordinal = 0;
    uint64_t qpc = 0;
    DWORD tick = 0;
    LONG renderCallback = 0;
    std::vector<Segment> segments;
};

struct MarkerRecord {
    MarkerKind kind = MarkerKind::Baseline;
    Sample sample;
};

struct WatchedPage {
    uintptr_t page = 0;
    DWORD originalProtect = 0;
};

static CRITICAL_SECTION g_lock;
static bool g_lockReady = false;
static HANDLE g_stopEvent = nullptr;
static HANDLE g_worker = nullptr;
static PVOID g_veh = nullptr;
static volatile LONG g_running = 0;
static volatile LONG g_renderCallback = 0;
static volatile LONG g_writerTracing = 0;
static volatile LONG g_configGeneration = 0;
static volatile LONG g_reloadRequested = 0;
static bool g_keyWasDown[7]{};
static uint64_t g_sampleOrdinal = 0;
static LARGE_INTEGER g_qpcFrequency{};
static std::deque<Sample> g_history;
static std::vector<RangeSpec> g_specs;
static std::vector<RangeSpec> g_watchSpecs;
static std::vector<WatchedPage> g_watchedPages;
static std::map<std::string, std::vector<unsigned char>> g_candidateLast;
static std::vector<MarkerRecord> g_markers;
static std::string g_root;
static std::string g_sessionRoot;
static std::string g_status = "PROBE: OFF";
static FILE* g_liveLog = nullptr;
static FILE* g_candidateLog = nullptr;
static FILE* g_writerLog = nullptr;
static thread_local uintptr_t g_pendingGuardPage = 0;

static void SetStatus(const char* text) {
    EnterCriticalSection(&g_lock);
    g_status = text;
    LeaveCriticalSection(&g_lock);
}

static std::string ModuleDirectory() {
    char path[MAX_PATH]{};
    GetModuleFileNameA(reinterpret_cast<HMODULE>(&__ImageBase), path, MAX_PATH);
    char* slash = std::strrchr(path, '\\');
    if (slash) *slash = 0;
    return path;
}

static std::string Timestamp() {
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char value[64]{};
    std::sprintf(value, "%04u%02u%02u-%02u%02u%02u-%03u", t.wYear, t.wMonth, t.wDay,
                 t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    return value;
}

static void EnsureDirectory(const std::string& path) {
    std::string partial;
    partial.reserve(path.size());
    for (size_t i = 0; i < path.size(); ++i) {
        partial.push_back(path[i]);
        if ((path[i] == '\\' || path[i] == '/') && partial.size() > 3) CreateDirectoryA(partial.c_str(), nullptr);
    }
    CreateDirectoryA(path.c_str(), nullptr);
}

static void EnsureSessionRoot() {
    if (!g_sessionRoot.empty()) return;
    g_sessionRoot = g_root + "\\FoFDev-event-probe\\sessions\\" + Timestamp();
    EnsureDirectory(g_sessionRoot);
}

static void WriteCsvField(FILE* file, const char* value) {
    std::fputc('"', file);
    if (value) {
        for (const char* cursor = value; *cursor; ++cursor) {
            if (*cursor == '"') std::fputc('"', file);
            std::fputc(*cursor, file);
        }
    }
    std::fputc('"', file);
}

static const char* MarkerName(MarkerKind kind) {
    switch (kind) {
        case MarkerKind::Baseline: return "baseline";
        case MarkerKind::Start: return "event-start";
        case MarkerKind::Active: return "event-active";
        case MarkerKind::End: return "event-end";
        default: return "manual-export";
    }
}

static void LogLine(const char* format, ...) {
    if (!g_liveLog) return;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    std::fprintf(g_liveLog, "[%02u:%02u:%02u.%03u] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list args;
    va_start(args, format);
    std::vfprintf(g_liveLog, format, args);
    va_end(args);
    std::fputc('\n', g_liveLog);
    std::fflush(g_liveLog);
}

static bool IsReadable(const void* pointer, size_t size = 1) {
    if (!pointer || !size) return false;
    MEMORY_BASIC_INFORMATION info{};
    if (!VirtualQuery(pointer, &info, sizeof(info)) || info.State != MEM_COMMIT) return false;
    const DWORD p = info.Protect & 0xff;
    if ((info.Protect & PAGE_GUARD) || p == PAGE_NOACCESS || p == PAGE_EXECUTE) return false;
    const uintptr_t start = reinterpret_cast<uintptr_t>(pointer);
    const uintptr_t end = start + size;
    const uintptr_t regionEnd = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
    return end >= start && end <= regionEnd;
}

static bool SafeCopy(uintptr_t address, unsigned char* output, size_t length) {
    if (!IsReadable(reinterpret_cast<void*>(address), length)) return false;
    SIZE_T copied = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), output, length, &copied) &&
           copied == length;
}

static bool ReadU32(uintptr_t address, uint32_t& value) {
    return SafeCopy(address, reinterpret_cast<unsigned char*>(&value), sizeof(value));
}

static uintptr_t Resolve(const RangeSpec& spec) {
    if (spec.kind == ResolveKind::Absolute) return spec.address;
    uint32_t current = 0;
    if (!ReadU32(spec.address, current) || !current) return 0;
    uintptr_t result = current;
    for (uint32_t offset : spec.offsets) {
        if (!ReadU32(result + offset, current) || !current) return 0;
        result = current;
    }
    return result;
}

static std::string Trim(std::string value) {
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front()))) value.erase(value.begin());
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) value.pop_back();
    return value;
}

static bool ParseNumber(const std::string& text, uint32_t& value) {
    char* end = nullptr;
    unsigned long parsed = std::strtoul(text.c_str(), &end, 0);
    if (!end || *end) return false;
    value = static_cast<uint32_t>(parsed);
    return true;
}

static std::vector<std::string> Split(const std::string& text, char separator) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t next = text.find(separator, start);
        out.push_back(Trim(text.substr(start, next == std::string::npos ? next : next - start)));
        if (next == std::string::npos) break;
        start = next + 1;
    }
    return out;
}

static void AddBuiltInSpecs(std::vector<RangeSpec>& specs) {
    specs.push_back({"engine-globals", ResolveKind::Absolute, 0x0069E000, {}, 0xC000, false, false});
    specs.push_back({"game-manager", ResolveKind::Pointer, kGameManagerPointer, {}, 0x500, false, false});
    specs.push_back({"world-context", ResolveKind::Pointer, kWorldContextPointer, {}, 0x500, false, false});
    specs.push_back({"gameplay-state", ResolveKind::Pointer, kGameplayStatePointer, {}, 0x500, false, false});
    for (unsigned i = 0; i < 8; ++i) {
        RangeSpec entity;
        char name[32]{};
        std::sprintf(name, "encounter-slot-%u", i);
        entity.name = name;
        entity.kind = ResolveKind::Pointer;
        entity.address = kGameManagerPointer;
        entity.offsets = {static_cast<uint32_t>(0x0C + i * 4)};
        entity.length = 0x500;
        specs.push_back(entity);
    }
}

static bool LoadConfig() {
    std::vector<RangeSpec> next;
    std::vector<RangeSpec> watches;
    AddBuiltInSpecs(next);
    const std::string path = g_root + "\\FoFDev-event-probe.ini";
    FILE* file = std::fopen(path.c_str(), "r");
    if (file) {
        char line[2048]{};
        while (std::fgets(line, sizeof(line), file)) {
            std::string text = Trim(line);
            if (text.empty() || text[0] == '#' || text[0] == ';' || text[0] == '[') continue;
            const size_t equals = text.find('=');
            if (equals == std::string::npos) continue;
            const std::string type = Trim(text.substr(0, equals));
            const auto fields = Split(text.substr(equals + 1), ',');
            if (fields.size() < 3) continue;
            uint32_t address = 0, length = 0;
            if (!ParseNumber(fields[1], address)) continue;
            RangeSpec spec;
            spec.name = fields[0];
            spec.address = address;
            if (type == "range" || type == "candidate" || type == "watch") {
                if (!ParseNumber(fields[2], length) || !length || length > kMaxRangeBytes) continue;
                spec.length = length;
                spec.candidate = type == "candidate";
                spec.writerWatch = type == "watch";
            } else if (type == "pointer_range") {
                if (fields.size() < 4 || !ParseNumber(fields.back(), length) || !length || length > kMaxRangeBytes) continue;
                spec.kind = ResolveKind::Pointer;
                spec.length = length;
                bool valid = true;
                for (size_t i = 2; i + 1 < fields.size(); ++i) {
                    uint32_t offset = 0;
                    if (!ParseNumber(fields[i], offset)) { valid = false; break; }
                    spec.offsets.push_back(offset);
                }
                if (!valid) continue;
            } else continue;
            if (spec.writerWatch) watches.push_back(spec);
            else next.push_back(spec);
        }
        std::fclose(file);
    }
    EnterCriticalSection(&g_lock);
    g_specs.swap(next);
    g_watchSpecs.swap(watches);
    g_candidateLast.clear();
    InterlockedIncrement(&g_configGeneration);
    LeaveCriticalSection(&g_lock);
    LogLine("config loaded: %u sample ranges, %u writer watches", (unsigned)g_specs.size(), (unsigned)g_watchSpecs.size());
    return true;
}

static Sample CaptureSample() {
    Sample sample;
    sample.ordinal = ++g_sampleOrdinal;
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    sample.qpc = static_cast<uint64_t>(now.QuadPart);
    sample.tick = GetTickCount();
    sample.renderCallback = InterlockedCompareExchange(&g_renderCallback, 0, 0);
    std::vector<RangeSpec> specs;
    EnterCriticalSection(&g_lock);
    specs = g_specs;
    LeaveCriticalSection(&g_lock);
    size_t total = 0;
    for (const auto& spec : specs) {
        if (total + spec.length > kMaxTotalSampleBytes) break;
        Segment segment;
        segment.name = spec.name;
        segment.address = Resolve(spec);
        segment.bytes.resize(spec.length);
        segment.readable = segment.address && SafeCopy(segment.address, segment.bytes.data(), segment.bytes.size());
        if (!segment.readable) segment.bytes.clear();
        total += segment.bytes.size();
        sample.segments.push_back(std::move(segment));
    }
    return sample;
}

static const Segment* FindSegment(const Sample& sample, const std::string& name) {
    for (const auto& segment : sample.segments) if (segment.name == name) return &segment;
    return nullptr;
}

static void LogCandidateChanges(const Sample& sample) {
    if (!g_candidateLog) return;
    for (const auto& spec : g_specs) {
        if (!spec.candidate) continue;
        const Segment* segment = FindSegment(sample, spec.name);
        if (!segment || !segment->readable) continue;
        auto found = g_candidateLast.find(spec.name);
        if (found != g_candidateLast.end() && found->second != segment->bytes) {
            std::fprintf(g_candidateLog, "%llu,%lu,%ld,%s,0x%08lX,",
                         (unsigned long long)sample.ordinal, (unsigned long)sample.tick,
                         (long)sample.renderCallback, spec.name.c_str(), (unsigned long)segment->address);
            for (unsigned char byte : found->second) std::fprintf(g_candidateLog, "%02X", byte);
            std::fputc(',', g_candidateLog);
            for (unsigned char byte : segment->bytes) std::fprintf(g_candidateLog, "%02X", byte);
            std::fputc('\n', g_candidateLog);
            std::fflush(g_candidateLog);
        }
        g_candidateLast[spec.name] = segment->bytes;
    }
}

static DWORD WINAPI WorkerMain(void*) {
    while (WaitForSingleObject(g_stopEvent, kSamplePeriodMs) == WAIT_TIMEOUT) {
        if (InterlockedExchange(&g_reloadRequested, 0)) LoadConfig();
        Sample sample = CaptureSample();
        EnterCriticalSection(&g_lock);
        LogCandidateChanges(sample);
        g_history.push_back(std::move(sample));
        const DWORD newest = g_history.back().tick;
        while (!g_history.empty() && newest - g_history.front().tick > kHistoryMs) g_history.pop_front();
        LeaveCriticalSection(&g_lock);
    }
    return 0;
}

static void WriteSampleFile(const Sample& sample, const std::string& prefix) {
    const std::string manifestPath = prefix + ".segments.csv";
    FILE* manifest = std::fopen(manifestPath.c_str(), "w");
    if (!manifest) return;
    std::fprintf(manifest, "name,address,length,readable,file\n");
    unsigned index = 0;
    for (const auto& segment : sample.segments) {
        char leaf[128]{};
        std::sprintf(leaf, "%02u-%s.bin", index++, segment.name.c_str());
        std::string safeLeaf = leaf;
        for (char& c : safeLeaf) if (!(std::isalnum((unsigned char)c) || c == '.' || c == '-')) c = '_';
        if (segment.readable) {
            FILE* output = std::fopen((prefix + "." + safeLeaf).c_str(), "wb");
            if (output) { std::fwrite(segment.bytes.data(), 1, segment.bytes.size(), output); std::fclose(output); }
        }
        std::fprintf(manifest, "%s,0x%08lX,%u,%u,%s\n", segment.name.c_str(),
                     (unsigned long)segment.address, (unsigned)segment.bytes.size(), segment.readable ? 1 : 0,
                     segment.readable ? safeLeaf.c_str() : "");
    }
    std::fclose(manifest);
}

static bool LooksLikePointer(uint32_t value) {
    if (value < 0x10000 || value >= 0x80000000 || (value & 3)) return false;
    MEMORY_BASIC_INFORMATION info{};
    return VirtualQuery(reinterpret_cast<void*>(value), &info, sizeof(info)) && info.State == MEM_COMMIT;
}

static const char* Classify(uint32_t b, uint32_t s, uint32_t a, uint32_t e) {
    if (b == e && (s != b || a != b)) {
        if (LooksLikePointer(b) || LooksLikePointer(s) || LooksLikePointer(a)) return "temporary_pointer_switch";
        return "event_only_change";
    }
    if (b >= s && s >= a && a >= e && b != e) return "monotonic_decrease";
    if (b <= s && s <= a && a <= e && b != e) return "monotonic_increase";
    if (b != s || s != a || a != e) return "changed";
    return nullptr;
}

static void WriteDiffReport() {
    const MarkerRecord* baseline = nullptr;
    const MarkerRecord* start = nullptr;
    const MarkerRecord* active = nullptr;
    const MarkerRecord* end = nullptr;
    for (const auto& marker : g_markers) {
        if (marker.kind == MarkerKind::Baseline) baseline = &marker;
        else if (marker.kind == MarkerKind::Start) start = &marker;
        else if (marker.kind == MarkerKind::Active) active = &marker;
        else if (marker.kind == MarkerKind::End) end = &marker;
    }
    if (!baseline || !start || !active || !end) return;
    FILE* report = std::fopen((g_sessionRoot + "\\automatic-diff.csv").c_str(), "w");
    if (!report) return;
    FILE* candidates = std::fopen((g_sessionRoot + "\\known-address-candidates.csv").c_str(), "w");
    std::fprintf(report, "classification,segment,offset,address,baseline,start,active,end\n");
    if (candidates) std::fprintf(candidates, "address,label,evidence,confidence,status\n");
    for (const auto& baseSegment : baseline->sample.segments) {
        const Segment* ss = FindSegment(start->sample, baseSegment.name);
        const Segment* as = FindSegment(active->sample, baseSegment.name);
        const Segment* es = FindSegment(end->sample, baseSegment.name);
        if (!baseSegment.readable || !ss || !as || !es || !ss->readable || !as->readable || !es->readable) continue;
        const size_t length = std::min({baseSegment.bytes.size(), ss->bytes.size(), as->bytes.size(), es->bytes.size()});
        for (size_t offset = 0; offset + 4 <= length; offset += 4) {
            uint32_t b = 0, s = 0, a = 0, e = 0;
            std::memcpy(&b, baseSegment.bytes.data() + offset, 4);
            std::memcpy(&s, ss->bytes.data() + offset, 4);
            std::memcpy(&a, as->bytes.data() + offset, 4);
            std::memcpy(&e, es->bytes.data() + offset, 4);
            const char* classification = Classify(b, s, a, e);
            if (classification) {
                const uintptr_t address = baseSegment.address + offset;
                std::fprintf(report, "%s,%s,0x%X,0x%08lX,0x%08X,0x%08X,0x%08X,0x%08X\n",
                    classification, baseSegment.name.c_str(), (unsigned)offset,
                    (unsigned long)address, b, s, a, e);
                if (candidates) std::fprintf(candidates,
                    "0x%08lX,%s+0x%X %s,automatic-diff.csv,Low,Needs static and repeated runtime corroboration\n",
                    (unsigned long)address, baseSegment.name.c_str(), (unsigned)offset, classification);
            }
        }
    }
    std::fclose(report);
    if (candidates) std::fclose(candidates);
}

static void WriteResearchExport() {
    FILE* md = std::fopen((g_sessionRoot + "\\research-export.md").c_str(), "w");
    if (!md) return;
    std::fprintf(md, "## Event probe capture %s\n\n", g_sessionRoot.substr(g_sessionRoot.find_last_of("\\/") + 1).c_str());
    std::fprintf(md, "- Probe schema: v%ld\n- Sample period: %lu ms\n- Pre-event ring: %lu ms\n",
                 (long)kProbeVersion, (unsigned long)kSamplePeriodMs, (unsigned long)kHistoryMs);
    for (const auto& marker : g_markers) {
        std::fprintf(md, "- `%s`: sample %llu, tick %lu, render callback %ld\n", MarkerName(marker.kind),
                     (unsigned long long)marker.sample.ordinal, (unsigned long)marker.sample.tick,
                     (long)marker.sample.renderCallback);
    }
    std::fprintf(md, "\nSee `automatic-diff.csv`, `candidate-changes.csv`, and `writer-events.csv`. Findings remain candidates until corroborated.\n");
    std::fclose(md);
}

static void ExportHistory(const char* reason) {
    EnsureSessionRoot();
    FILE* timeline = std::fopen((g_sessionRoot + "\\ring-history.csv").c_str(), "w");
    FILE* binary = std::fopen((g_sessionRoot + "\\ring-history.bin").c_str(), "wb");
    if (timeline) {
        std::fprintf(timeline, "sample,qpc,tick,render_callback,segment,address,readable,binary_offset,length\n");
        for (const auto& sample : g_history) {
            for (const auto& segment : sample.segments) {
                const long offset = binary ? std::ftell(binary) : -1;
                if (binary && segment.readable && !segment.bytes.empty())
                    std::fwrite(segment.bytes.data(), 1, segment.bytes.size(), binary);
                std::fprintf(timeline, "%llu,%llu,%lu,%ld,%s,0x%08lX,%u,%ld,%u\n",
                    (unsigned long long)sample.ordinal, (unsigned long long)sample.qpc,
                    (unsigned long)sample.tick, (long)sample.renderCallback, segment.name.c_str(),
                    (unsigned long)segment.address, segment.readable ? 1 : 0, offset,
                    (unsigned)segment.bytes.size());
            }
        }
        std::fclose(timeline);
    }
    if (binary) std::fclose(binary);
    unsigned index = 0;
    for (const auto& marker : g_markers) {
        char prefix[128]{};
        std::sprintf(prefix, "\\marker-%02u-%s-s%llu", index++, MarkerName(marker.kind),
                     (unsigned long long)marker.sample.ordinal);
        WriteSampleFile(marker.sample, g_sessionRoot + prefix);
    }
    WriteDiffReport();
    WriteResearchExport();
    if (g_candidateLog) std::fflush(g_candidateLog);
    if (g_writerLog) std::fflush(g_writerLog);
    CopyFileA((g_root + "\\FoFDev-event-probe\\candidate-changes.csv").c_str(),
              (g_sessionRoot + "\\candidate-changes.csv").c_str(), FALSE);
    CopyFileA((g_root + "\\FoFDev-event-probe\\writer-events.csv").c_str(),
              (g_sessionRoot + "\\writer-events.csv").c_str(), FALSE);
    LogLine("exported session (%s): %s", reason, g_sessionRoot.c_str());
}

static void RecordMarker(MarkerKind kind) {
    Sample sample = CaptureSample();
    EnterCriticalSection(&g_lock);
    // A manual export is a complete retrospective capture. Start a fresh
    // session so every F12 press gets its own ring history and later notes can
    // be attached to that exact capture.
    if (kind == MarkerKind::Baseline || kind == MarkerKind::ManualExport) {
        g_markers.clear();
        g_sessionRoot.clear();
    }
    g_markers.push_back({kind, sample});
    EnsureSessionRoot();
    char status[96]{};
    std::sprintf(status, "PROBE: %s S%llu", MarkerName(kind), (unsigned long long)sample.ordinal);
    g_status = status;
    LogLine("marker %s: sample=%llu tick=%lu render=%ld", MarkerName(kind),
            (unsigned long long)sample.ordinal, (unsigned long)sample.tick, (long)sample.renderCallback);
    if (kind == MarkerKind::End || kind == MarkerKind::ManualExport) ExportHistory(MarkerName(kind));
    LeaveCriticalSection(&g_lock);
}

static bool AddressInWatch(uintptr_t address, const RangeSpec** match) {
    for (const auto& watch : g_watchSpecs) {
        const uintptr_t base = Resolve(watch);
        if (base && address >= base && address < base + watch.length) {
            if (match) *match = &watch;
            return true;
        }
    }
    return false;
}

static void DisableWriterTracing() {
    InterlockedExchange(&g_writerTracing, 0);
    for (const auto& page : g_watchedPages) {
        DWORD ignored = 0;
        VirtualProtect(reinterpret_cast<void*>(page.page), 0x1000, page.originalProtect, &ignored);
    }
    g_watchedPages.clear();
    SetStatus("PROBE: WRITE TRACE OFF");
    LogLine("writer tracing disabled");
}

static bool EnableWriterTracing() {
    DisableWriterTracing();
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    const uintptr_t mask = ~(static_cast<uintptr_t>(system.dwPageSize) - 1);
    for (const auto& watch : g_watchSpecs) {
        const uintptr_t address = Resolve(watch);
        if (!address) continue;
        const uintptr_t first = address & mask;
        const uintptr_t last = (address + watch.length - 1) & mask;
        for (uintptr_t page = first; page <= last; page += system.dwPageSize) {
            bool duplicate = false;
            for (const auto& existing : g_watchedPages) if (existing.page == page) duplicate = true;
            if (duplicate) continue;
            MEMORY_BASIC_INFORMATION info{};
            if (!VirtualQuery(reinterpret_cast<void*>(page), &info, sizeof(info)) || info.State != MEM_COMMIT) continue;
            DWORD oldProtect = 0;
            if (VirtualProtect(reinterpret_cast<void*>(page), system.dwPageSize, info.Protect | PAGE_GUARD, &oldProtect))
                g_watchedPages.push_back({page, oldProtect});
        }
    }
    if (g_watchedPages.empty()) {
        SetStatus("PROBE: NO WRITE WATCHES");
        return false;
    }
    InterlockedExchange(&g_writerTracing, 1);
    SetStatus("PROBE: WRITE TRACE ON");
    LogLine("writer tracing enabled on %u pages", (unsigned)g_watchedPages.size());
    return true;
}

static LONG CALLBACK VectoredHandler(PEXCEPTION_POINTERS exception) {
    if (!InterlockedCompareExchange(&g_writerTracing, 0, 0)) return EXCEPTION_CONTINUE_SEARCH;
    const DWORD code = exception->ExceptionRecord->ExceptionCode;
    if (code == STATUS_GUARD_PAGE_VIOLATION) {
        const uintptr_t touched = static_cast<uintptr_t>(exception->ExceptionRecord->ExceptionInformation[1]);
        const bool write = exception->ExceptionRecord->ExceptionInformation[0] == 1;
        SYSTEM_INFO system{};
        GetSystemInfo(&system);
        g_pendingGuardPage = touched & ~(static_cast<uintptr_t>(system.dwPageSize) - 1);
        exception->ContextRecord->EFlags |= 0x100;
        const RangeSpec* watch = nullptr;
        if (write && AddressInWatch(touched, &watch) && g_writerLog) {
            std::fprintf(g_writerLog, "%lu,%ld,%s,0x%08lX,0x%08lX",
                         (unsigned long)GetTickCount(), (long)InterlockedCompareExchange(&g_renderCallback, 0, 0),
                         watch ? watch->name.c_str() : "", (unsigned long)touched,
                         (unsigned long)exception->ContextRecord->Eip);
            uintptr_t frame = exception->ContextRecord->Ebp;
            for (unsigned depth = 0; depth < 12 && frame; ++depth) {
                uint32_t next = 0, ret = 0;
                if (!ReadU32(frame, next) || !ReadU32(frame + 4, ret) || next <= frame) break;
                std::fprintf(g_writerLog, ",0x%08X", ret);
                frame = next;
            }
            std::fputc('\n', g_writerLog);
            std::fflush(g_writerLog);
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code == STATUS_SINGLE_STEP && g_pendingGuardPage) {
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<void*>(g_pendingGuardPage), &info, sizeof(info))) {
            DWORD ignored = 0;
            VirtualProtect(reinterpret_cast<void*>(g_pendingGuardPage), 0x1000, info.Protect | PAGE_GUARD, &ignored);
        }
        g_pendingGuardPage = 0;
        exception->ContextRecord->EFlags &= ~0x100;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

bool Initialize(bool supportedBuild) {
    if (!supportedBuild || InterlockedCompareExchange(&g_running, 1, 0)) return supportedBuild && IsRunning();
    InitializeCriticalSection(&g_lock);
    g_lockReady = true;
    QueryPerformanceFrequency(&g_qpcFrequency);
    g_root = ModuleDirectory();
    const std::string outputRoot = g_root + "\\FoFDev-event-probe";
    EnsureDirectory(outputRoot + "\\sessions");
    g_liveLog = std::fopen((outputRoot + "\\probe.log").c_str(), "a");
    g_candidateLog = std::fopen((outputRoot + "\\candidate-changes.csv").c_str(), "w");
    g_writerLog = std::fopen((outputRoot + "\\writer-events.csv").c_str(), "w");
    if (g_candidateLog) std::fprintf(g_candidateLog, "sample,tick,render_callback,name,address,before,after\n");
    if (g_writerLog) std::fprintf(g_writerLog, "tick,render_callback,watch,address,instruction,stack0,stack1,...\n");
    LoadConfig();
    g_veh = AddVectoredExceptionHandler(1, VectoredHandler);
    g_stopEvent = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    g_worker = CreateThread(nullptr, 0, WorkerMain, nullptr, 0, nullptr);
    if (!g_stopEvent || !g_worker) {
        SetStatus("PROBE: INIT FAILED");
        InterlockedExchange(&g_running, 0);
        return false;
    }
    SetStatus("PROBE: READY F6-F9");
    LogLine("event probe v%ld started; sample=%lums history=%lums", (long)kProbeVersion,
            (unsigned long)kSamplePeriodMs, (unsigned long)kHistoryMs);
    return true;
}

void Shutdown() {
    if (!InterlockedExchange(&g_running, 0)) return;
    DisableWriterTracing();
    if (g_stopEvent) SetEvent(g_stopEvent);
    if (g_worker) { WaitForSingleObject(g_worker, 2000); CloseHandle(g_worker); g_worker = nullptr; }
    if (g_stopEvent) { CloseHandle(g_stopEvent); g_stopEvent = nullptr; }
    if (g_veh) { RemoveVectoredExceptionHandler(g_veh); g_veh = nullptr; }
    if (g_liveLog) { std::fclose(g_liveLog); g_liveLog = nullptr; }
    if (g_candidateLog) { std::fclose(g_candidateLog); g_candidateLog = nullptr; }
    if (g_writerLog) { std::fclose(g_writerLog); g_writerLog = nullptr; }
    if (g_lockReady) { DeleteCriticalSection(&g_lock); g_lockReady = false; }
}

void OnRenderCallback() { InterlockedIncrement(&g_renderCallback); }

void UpdateHotkeys() {
    if (!IsRunning()) return;
    const int keys[7] = {VK_F6, VK_F7, VK_F8, VK_F9, VK_F10, VK_F11, VK_F12};
    bool down[7]{};
    for (unsigned i = 0; i < 7; ++i) down[i] = (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
    if (down[0] && !g_keyWasDown[0]) RecordMarker(MarkerKind::Baseline);
    if (down[1] && !g_keyWasDown[1]) RecordMarker(MarkerKind::Start);
    if (down[2] && !g_keyWasDown[2]) RecordMarker(MarkerKind::Active);
    if (down[3] && !g_keyWasDown[3]) RecordMarker(MarkerKind::End);
    if (down[4] && !g_keyWasDown[4]) {
        if (InterlockedCompareExchange(&g_writerTracing, 0, 0)) DisableWriterTracing();
        else EnableWriterTracing();
    }
    if (down[5] && !g_keyWasDown[5]) {
        DisableWriterTracing();
        InterlockedExchange(&g_reloadRequested, 1);
        SetStatus("PROBE: RELOAD QUEUED");
    }
    if (down[6] && !g_keyWasDown[6]) RecordMarker(MarkerKind::ManualExport);
    std::copy(std::begin(down), std::end(down), g_keyWasDown);
}

bool IsRunning() { return InterlockedCompareExchange(&g_running, 0, 0) != 0; }

const char* StatusText() {
    static thread_local std::string copy;
    if (!g_lockReady) return "PROBE: OFF";
    EnterCriticalSection(&g_lock);
    copy = g_status;
    LeaveCriticalSection(&g_lock);
    return copy.c_str();
}

void RecordMarker(Marker marker) {
    const unsigned value = static_cast<unsigned>(marker);
    if (!IsRunning() || value > static_cast<unsigned>(MarkerKind::ManualExport)) return;
    ::fofprobe::RecordMarker(static_cast<MarkerKind>(value));
}

bool SaveObserverNote(const char* topic, const char* question, const char* note) {
    if (!IsRunning() || !g_lockReady) return false;
    EnterCriticalSection(&g_lock);
    EnsureSessionRoot();
    const std::string path = g_sessionRoot + "\\observer-notes.csv";
    const bool newFile = GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES;
    FILE* file = std::fopen(path.c_str(), "a");
    if (!file) {
        g_status = "PROBE: NOTE SAVE FAILED";
        LeaveCriticalSection(&g_lock);
        return false;
    }
    if (newFile) std::fprintf(file, "tick,topic,question,observer_note\n");
    std::fprintf(file, "%lu,", (unsigned long)GetTickCount());
    WriteCsvField(file, topic);
    std::fputc(',', file);
    WriteCsvField(file, question);
    std::fputc(',', file);
    WriteCsvField(file, note);
    std::fputc('\n', file);
    std::fclose(file);
    g_status = "PROBE: OBSERVER NOTE SAVED";
    LogLine("observer note saved: %s", topic ? topic : "");
    LeaveCriticalSection(&g_lock);
    return true;
}

void RecordMarkerForTesting(unsigned marker) {
    if (marker > static_cast<unsigned>(Marker::ManualExport)) return;
    RecordMarker(static_cast<Marker>(marker));
}

void RequestConfigReloadForTesting() { InterlockedExchange(&g_reloadRequested, 1); }

bool ToggleWriterTracingForTesting() {
    if (InterlockedCompareExchange(&g_writerTracing, 0, 0)) { DisableWriterTracing(); return false; }
    return EnableWriterTracing();
}

} // namespace fofprobe
