#include "runtime.hpp"

#include <Windows.h>
#include <TlHelp32.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace rt {
namespace {

using Handler = void (*)(Call*);
std::unordered_map<std::uint64_t, Handler> g_handlers;

std::mutex g_log_mutex, g_status_mutex, g_queue_mutex;
std::string g_status = "Starting...";
std::vector<std::function<void()>> g_queue;

// the hook: the first 19 bytes of the update function are five whole instructions with no
// RIP-relative operands (push r15 / push r14 / push rsi / push rdi / push rbp / push rbx /
// sub rsp,28h / lea rsi,[rcx+710h]), so they can be copied to a trampoline as they are.
constexpr std::size_t kPatchSize = 19;
constexpr const char* kUpdateSignature = "41 57 41 56 56 57 55 53 48 83 EC 28 48 8D B1 10 07 00 00";

std::uintptr_t g_update{};
std::uint8_t g_saved[kPatchSize]{};
std::uint8_t* g_trampoline{};
void (*g_original)(void*) = nullptr;
std::atomic<bool> g_live{};
std::atomic<int> g_inflight{};
std::atomic<void (*)()> g_tick{};
Image g_image{};
bool g_added_unwind{};

int fault_filter(DWORD code) {
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION:
        case EXCEPTION_IN_PAGE_ERROR:
        case EXCEPTION_ILLEGAL_INSTRUCTION:
        case EXCEPTION_PRIV_INSTRUCTION:
        case EXCEPTION_INT_DIVIDE_BY_ZERO:
            return EXCEPTION_EXECUTE_HANDLER;
        default:
            return EXCEPTION_CONTINUE_SEARCH;
    }
}
// SEH only (no C++ objects in here): a native fed a handle that is being created or destroyed
// can fault inside the game; that becomes a failed call instead of a crash.
bool guarded_native(Handler h, Call* c) {
    __try {
        h(c);
        return true;
    } __except (fault_filter(GetExceptionCode())) {
        return false;
    }
}
bool guarded_tick(void (*fn)()) {
    __try {
        fn();
        return true;
    } __except (fault_filter(GetExceptionCode())) {
        return false;
    }
}

bool readable(std::uintptr_t address, std::size_t size) {
    MEMORY_BASIC_INFORMATION m{};
    if (!VirtualQuery(reinterpret_cast<void*>(address), &m, sizeof(m)) || m.State != MEM_COMMIT) return false;
    if (m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    return address + size <= reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize;
}

// "41 57 ?? 56" -> bytes + mask
struct Pattern {
    std::vector<std::uint8_t> bytes;
    std::vector<bool> any;
};
Pattern parse(const char* text) {
    Pattern p;
    for (const char* s = text; *s;) {
        if (*s == ' ') { ++s; continue; }
        if (s[0] == '?') {
            p.bytes.push_back(0);
            p.any.push_back(true);
            s += (s[1] == '?') ? 2 : 1;
            continue;
        }
        p.bytes.push_back(static_cast<std::uint8_t>(std::strtoul(std::string(s, 2).c_str(), nullptr, 16)));
        p.any.push_back(false);
        s += 2;
    }
    return p;
}
std::vector<std::uintptr_t> find_all(std::uintptr_t start, std::uintptr_t end, const Pattern& p, std::size_t limit) {
    std::vector<std::uintptr_t> hits;
    const auto* data = reinterpret_cast<const std::uint8_t*>(start);
    const std::size_t n = end - start, k = p.bytes.size();
    for (std::size_t i = 0; i + k <= n && hits.size() < limit; ++i) {
        if (data[i] != p.bytes[0]) continue;
        std::size_t j = 1;
        while (j < k && (p.any[j] || data[i + j] == p.bytes[j])) ++j;
        if (j == k) hits.push_back(start + i);
    }
    return hits;
}

// A native's stub starts by checking the argument count (cmp dword ptr [rcx+10h], 0) and jumps on a
// negative count to an error path that loads the native's 64-bit hash (mov r64, imm64). Reading that
// immediate tells us which native the function is.
bool stub_hash(const std::uint8_t* fn, std::uint32_t size, const Image& img, std::uint64_t& hash) {
    const std::uint32_t limit = size < 64 ? size : 64;
    for (std::uint32_t i = 0; i + 12 < limit; ++i) {
        if (!(fn[i] == 0x83 && fn[i + 1] == 0x79 && fn[i + 2] == 0x10 && fn[i + 3] == 0x00)) continue;
        const std::uint8_t* target = nullptr;
        for (std::uint32_t j = i + 4; j < i + 16 && j + 6 <= limit; ++j) {
            if (fn[j] == 0x78) {  // js rel8
                target = fn + j + 2 + static_cast<std::int8_t>(fn[j + 1]);
                break;
            }
            if (fn[j] == 0x0F && fn[j + 1] == 0x88) {  // js rel32
                std::int32_t rel;
                std::memcpy(&rel, fn + j + 2, 4);
                target = fn + j + 6 + rel;
                break;
            }
        }
        const auto t = reinterpret_cast<std::uintptr_t>(target);
        if (!target || t < img.text || t + 32 > img.text_end) return false;
        for (int k = 0; k < 16; ++k) {
            if (target[k] == 0x48 && target[k + 1] >= 0xB8 && target[k + 1] <= 0xBF) {
                std::memcpy(&hash, target + k + 2, 8);
                return hash != 0;
            }
        }
        return false;
    }
    return false;
}

void hooked_update(void* threads) {
    g_inflight.fetch_add(1);
    g_original(threads);
    if (g_live.load()) {
        std::vector<std::function<void()>> work;
        {
            std::lock_guard lock(g_queue_mutex);
            const std::size_t n = g_queue.size() < 64 ? g_queue.size() : 64;
            work.assign(std::make_move_iterator(g_queue.begin()), std::make_move_iterator(g_queue.begin() + n));
            g_queue.erase(g_queue.begin(), g_queue.begin() + n);
        }
        for (auto& w : work) {
            try {
                w();
            } catch (...) {
                log("A queued action threw an exception.");
            }
        }
        if (auto tick = g_tick.load(); tick && !guarded_tick(tick)) log("The feature tick faulted once.");
    }
    g_inflight.fetch_sub(1);
}

// Writes the patch while every other thread is paused and none of them is inside the bytes being changed.
bool patch_code(std::uintptr_t at, const std::uint8_t* bytes, std::size_t size) {
    for (int attempt = 0; attempt < 100; ++attempt) {
        std::vector<HANDLE> paused;
        bool busy = false;
        const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE) return false;
        THREADENTRY32 te{sizeof(te)};
        for (BOOL more = Thread32First(snap, &te); more; more = Thread32Next(snap, &te)) {
            if (te.th32OwnerProcessID != GetCurrentProcessId() || te.th32ThreadID == GetCurrentThreadId()) continue;
            const HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, te.th32ThreadID);
            if (!t) continue;
            if (SuspendThread(t) == static_cast<DWORD>(-1)) { CloseHandle(t); continue; }
            paused.push_back(t);
            CONTEXT ctx{};
            ctx.ContextFlags = CONTEXT_CONTROL;
            if (GetThreadContext(t, &ctx) && ctx.Rip >= at && ctx.Rip < at + size) busy = true;
        }
        CloseHandle(snap);
        bool done = false;
        if (!busy) {
            DWORD old;
            if (VirtualProtect(reinterpret_cast<void*>(at), size, PAGE_EXECUTE_READWRITE, &old)) {
                std::memcpy(reinterpret_cast<void*>(at), bytes, size);
                VirtualProtect(reinterpret_cast<void*>(at), size, old, &old);
                FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(at), size);
                done = true;
            }
        }
        for (HANDLE t : paused) {
            ResumeThread(t);
            CloseHandle(t);
        }
        if (done) return true;
        if (!busy) return false;
        Sleep(1);
    }
    return false;
}

void absolute_jump(std::uint8_t* at, std::uintptr_t to) {  // jmp qword ptr [rip+0]; dq to
    at[0] = 0xFF;
    at[1] = 0x25;
    std::memset(at + 2, 0, 4);
    std::memcpy(at + 6, &to, 8);
}

}  // namespace

// ---------- logging / status ----------

void log(const char* fmt, ...) {
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    std::lock_guard lock(g_log_mutex);
    static std::FILE* file = [] {
        char base[MAX_PATH];
        const DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", base, MAX_PATH);
        if (!n || n >= MAX_PATH) return static_cast<std::FILE*>(nullptr);
        const auto dir = std::filesystem::path(base) / "VITrainer";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        return _wfsopen((dir / "trainer.log").c_str(), L"w", _SH_DENYNO);  // fresh each start
    }();
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (file) {
        std::fprintf(file, "[%02d:%02d:%02d] %s\n", t.wHour, t.wMinute, t.wSecond, line);
        std::fflush(file);
    }
}
std::string status() {
    std::lock_guard lock(g_status_mutex);
    return g_status;
}
void set_status(const std::string& text) {
    {
        std::lock_guard lock(g_status_mutex);
        g_status = text;
    }
    log("%s", text.c_str());
}

// ---------- the game image ----------

bool image_matches(std::uintptr_t base) {
    if (!readable(base, 0x400)) return false;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x300) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    return nt->Signature == IMAGE_NT_SIGNATURE && nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
           nt->FileHeader.TimeDateStamp == kBuildTimestamp && nt->OptionalHeader.SizeOfImage == kBuildImageSize;
}

bool read_sections(std::uintptr_t base, Image& out) {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    const auto* sec = IMAGE_FIRST_SECTION(nt);
    out = {};
    out.base = base;
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(sec[i].Name, ".text", 6) == 0) {
            out.text = base + sec[i].VirtualAddress;
            out.text_end = out.text + (sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize : sec[i].SizeOfRawData);
        }
    }
    const auto& ex = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    out.pdata = ex.VirtualAddress ? base + ex.VirtualAddress : 0;
    out.pdata_count = ex.Size / sizeof(RUNTIME_FUNCTION);
    return out.text && out.pdata && out.pdata_count;
}

// The runner maps the Xbox executable itself, so it may not be in the module list: walk the address
// space for an allocation that starts with this build's PE header.
bool find_live_image(Image& out) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    auto at = reinterpret_cast<std::uintptr_t>(si.lpMinimumApplicationAddress);
    const auto max = reinterpret_cast<std::uintptr_t>(si.lpMaximumApplicationAddress);
    std::uintptr_t found = 0;
    MEMORY_BASIC_INFORMATION m{};
    while (at < max && VirtualQuery(reinterpret_cast<void*>(at), &m, sizeof(m))) {
        const auto base = reinterpret_cast<std::uintptr_t>(m.BaseAddress);
        if (m.State == MEM_COMMIT && m.BaseAddress == m.AllocationBase && image_matches(base)) {
            if (found) {
                log("Two copies of the game image are mapped; not guessing which one is live.");
                return false;
            }
            found = base;
        }
        if (base + m.RegionSize <= at) break;
        at = base + m.RegionSize;
    }
    return found && read_sections(found, out);
}

std::size_t collect_handlers(const Image& img) {
    g_handlers.clear();
    const auto* fns = reinterpret_cast<const RUNTIME_FUNCTION*>(img.pdata);
    for (std::uint32_t i = 0; i < img.pdata_count; ++i) {
        if (fns[i].EndAddress <= fns[i].BeginAddress) continue;
        const auto start = img.base + fns[i].BeginAddress;
        const auto size = fns[i].EndAddress - fns[i].BeginAddress;
        if (start < img.text || start + size > img.text_end) continue;
        std::uint64_t hash;
        if (stub_hash(reinterpret_cast<const std::uint8_t*>(start), size, img, hash))
            g_handlers.emplace(hash, reinterpret_cast<Handler>(start));
    }
    return g_handlers.size();
}

bool has_native(std::uint64_t hash) { return g_handlers.count(hash) != 0; }

std::uintptr_t find_update_function(const Image& img, std::string& error) {
    const auto hits = find_all(img.text, img.text_end, parse(kUpdateSignature), 3);
    if (hits.size() != 1) {
        error = "Expected one script-update function, found " + std::to_string(hits.size()) + ".";
        return 0;
    }
    return hits[0];
}

bool invoke_raw(std::uint64_t hash, Call& c) {
    const auto it = g_handlers.find(hash);
    if (it == g_handlers.end()) return false;
    return guarded_native(it->second, &c);
}

// ---------- start / stop ----------

std::uintptr_t game_base() { return g_update ? g_image.base : 0; }

bool guarded(void (*fn)(void*), void* arg) {
    __try {
        fn(arg);
        return true;
    } __except (fault_filter(GetExceptionCode())) {
        return false;
    }
}

bool read_memory(std::uintptr_t address, void* out, std::size_t size) {
    if (!readable(address, size)) return false;
    std::memcpy(out, reinterpret_cast<const void*>(address), size);
    return true;
}

void set_tick(void (*fn)()) { g_tick.store(fn); }

void post(std::function<void()> work) {
    std::lock_guard lock(g_queue_mutex);
    if (g_queue.size() < 256) g_queue.push_back(std::move(work));
}

bool start(std::string& error) {
    if (!find_live_image(g_image)) {
        error = "GTA VI (Scarlett 1.0.2.1) isn't loaded in this process yet.";
        return false;
    }
    log("Game image at 0x%llx.", static_cast<unsigned long long>(g_image.base));
    const auto count = collect_handlers(g_image);
    log("Found %zu native handlers.", count);
    if (count < 1000) {
        error = "Only " + std::to_string(count) + " game functions were found; this doesn't look like build 1.0.2.1.";
        return false;
    }
    g_update = find_update_function(g_image, error);
    if (!g_update) return false;

    // without unwind data for the game's code, a fault inside a native couldn't reach our handler
    DWORD64 image_base = 0;
    if (!RtlLookupFunctionEntry(static_cast<DWORD64>(g_update), &image_base, nullptr)) {
        g_added_unwind = RtlAddFunctionTable(reinterpret_cast<PRUNTIME_FUNCTION>(g_image.pdata), g_image.pdata_count,
                                             static_cast<DWORD64>(g_image.base)) != FALSE;
        log("Registered the game's unwind data: %s.", g_added_unwind ? "yes" : "failed");
    }

    g_trampoline = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!g_trampoline) {
        error = "Couldn't allocate the hook trampoline.";
        return false;
    }
    std::memcpy(g_saved, reinterpret_cast<void*>(g_update), kPatchSize);
    std::memcpy(g_trampoline, g_saved, kPatchSize);
    absolute_jump(g_trampoline + kPatchSize, g_update + kPatchSize);
    g_original = reinterpret_cast<void (*)(void*)>(g_trampoline);

    std::uint8_t patch[kPatchSize];
    std::memset(patch, 0x90, sizeof(patch));
    absolute_jump(patch, reinterpret_cast<std::uintptr_t>(&hooked_update));
    g_live = true;
    if (!patch_code(g_update, patch, kPatchSize)) {
        g_live = false;
        error = "Couldn't install the script-update hook.";
        return false;
    }
    log("Script-update hook installed at 0x%llx.", static_cast<unsigned long long>(g_update));
    return true;
}

void stop() {
    g_live = false;
    g_tick = nullptr;
    if (g_update && !patch_code(g_update, g_saved, kPatchSize)) log("Couldn't remove the hook!");
    // let a frame that is already inside our hook finish before this DLL goes away
    for (int i = 0; i < 200 && g_inflight.load() != 0; ++i) Sleep(5);
    Sleep(100);
    if (g_added_unwind) RtlDeleteFunctionTable(reinterpret_cast<PRUNTIME_FUNCTION>(g_image.pdata));
    // the trampoline stays allocated: 64 bytes, and nothing can still be jumping into freed memory
    {
        std::lock_guard lock(g_queue_mutex);
        g_queue.clear();
    }
    g_update = 0;
    log("Hook removed.");
}

}  // namespace rt
