// Talks to the game: finds the mapped Scarlett 1.0.2.1 image, collects its native handlers, hooks the
// per-frame script update and runs queued work there (natives are only safe on the game's script thread).
#pragma once
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <type_traits>

namespace rt {

// GTA VI entities are 128-bit handles, passed in two argument slots.
struct Guid {
    std::uint64_t lo{}, hi{};
    bool ok() const { return lo || hi; }
    bool operator==(const Guid&) const = default;
};
struct alignas(16) Vec3 { float x{}, y{}, z{}, w{}; };

struct Image {
    std::uintptr_t base{}, text{}, text_end{};
    std::uintptr_t pdata{};
    std::uint32_t pdata_count{};
};

// the build this trainer is written for (PE header of game_scarlett_master.exe)
constexpr std::uint32_t kBuildTimestamp = 0x6AF783D4, kBuildImageSize = 0x0B06D000;

bool image_matches(std::uintptr_t base);
bool find_live_image(Image& out);  // in the running game
bool read_sections(std::uintptr_t base, Image& out);
std::size_t collect_handlers(const Image& img);  // returns how many were found
bool has_native(std::uint64_t hash);
std::uintptr_t find_update_function(const Image& img, std::string& error);

bool start(std::string& error);  // live game: image + handlers + hook
void stop();                     // unhook; after this no more ticks run
void set_tick(void (*fn)());     // called on the script thread after each update
void post(std::function<void()> work);  // run on the script thread at the next update

std::uintptr_t game_base();  // 0 until start() succeeded
// runs fn(arg) and turns an access violation inside the game into a false return
bool guarded(void (*fn)(void*), void* arg);
bool read_memory(std::uintptr_t address, void* out, std::size_t size);  // false if not readable

void log(const char* fmt, ...);
std::string status();
void set_status(const std::string& text);

// the struct the game's native handlers receive (argument count at +0x10 is what each handler checks)
struct Call {
    std::uint64_t* args;
    void* ret;
    std::int32_t argc;
    std::uint32_t unused;
    std::uint64_t spare[2];
    alignas(16) std::uint64_t argv[32];
    alignas(16) std::uint64_t retv[4];
};
bool invoke_raw(std::uint64_t hash, Call& c);  // false: unknown native or it faulted

template <class T>
void push(Call& c, const T& v) {
    static_assert(sizeof(T) <= 16 && std::is_trivially_copyable_v<T>);
    if constexpr (std::is_same_v<T, bool>) {
        c.argv[c.argc++] = v ? 1 : 0;
    } else {
        constexpr int slots = (sizeof(T) + 7) / 8;
        std::memset(&c.argv[c.argc], 0, slots * 8);
        std::memcpy(&c.argv[c.argc], &v, sizeof(T));
        c.argc += slots;
    }
}

// call<int>(hash, args...) runs a native; on failure it returns a zeroed value
template <class R = void, class... A>
R call(std::uint64_t hash, A... a) {
    Call c{};
    c.args = c.argv;
    c.ret = c.retv;
    (push(c, a), ...);
    const bool ok = invoke_raw(hash, c);
    if constexpr (!std::is_void_v<R>) {
        R out{};
        if (ok) {
            if constexpr (std::is_same_v<R, bool>) out = (c.retv[0] & 0xFF) != 0;
            else std::memcpy(&out, c.retv, sizeof(R));
        }
        return out;
    }
}

}  // namespace rt
