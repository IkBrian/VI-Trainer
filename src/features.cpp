#include "features.hpp"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <cstring>
#include <mutex>
#include <optional>
#include <sstream>

#include "natives.hpp"
#include "runtime.hpp"

using rt::call;
using rt::Guid;
using rt::Vec3;

namespace features {

std::atomic<bool> god_mode{}, never_wanted{}, infinite_stamina{}, invisible{}, noclip{}, vehicle_god{};
std::atomic<float> noclip_speed{12.0f};
std::atomic<bool> keys_to_game{};
std::atomic<bool> super_jump{}, infinite_ammo{}, no_reload{}, auto_enter{true}, blackout{};
std::atomic<float> move_rate{1.0f}, time_scale{1.0f}, traffic_density{1.0f}, ped_density{1.0f};
std::atomic<bool> teleport_gun{}, gravity_gun{};
std::atomic<float> launch_speed{60.0f};
std::atomic<bool> no_ragdoll{}, auto_heal{}, no_gravity{}, police_ignore{}, everyone_ignore{};
std::atomic<bool> nitro{}, bulletproof_tyres{}, infinite_fuel{}, auto_repair{}, auto_flip{}, handbrake{}, burnout{}, car_invisible{},
    car_no_gravity{};
std::atomic<float> engine_power{1.0f}, top_speed{0.0f};

namespace {

constexpr VehicleModel kVehicles[] = {
#include "vehicles.inc"
};
constexpr Weapon kWeapons[] = {
#include "weapons.inc"
};

// ---------- state touched only on the script thread ----------
bool god_applied{}, wanted_applied{}, invisible_applied{}, vehicle_god_applied{};
Guid god_ped{}, invisible_ped{}, god_vehicle{}, noclip_entity{};
int saved_max_wanted = 5;
ULONGLONG last_reapply{}, last_snapshot{}, last_noclip{};

struct Teleport {
    bool active{}, find_ground{};
    Guid ped{}, entity{};
    Vec3 target{};
    float heading{};
    ULONGLONG started{};
    int ready_samples{};
} tp;

struct Spawn {
    bool active{};
    VehicleModel model{};
    ULONGLONG started{}, next_try{};
} spawn;

// after a spawn: look for the new vehicle in the game's vehicle pool, then put the player in it
struct Enter {
    bool active{};
    std::uint64_t model{};
    Vec3 where{};
    std::vector<std::uint32_t> before;  // pool slot states before the spawn
    ULONGLONG started{}, next{};
} enter;

struct CashJob {
    bool active{}, waiting{};
    long long remaining{}, expected{};
    ULONGLONG submitted{};
} cash;

std::vector<Weapon> weapon_queue;  // "give all": one per tick
int weapon_queue_ammo{}, weapon_queue_given{};
Guid weapon_queue_ped{};

// ---------- shared with the menu ----------
std::mutex g_snapshot_mutex, g_locations_mutex;
Snapshot g_snapshot;
std::vector<Location> g_locations;
bool g_locations_loaded{};

Guid player() { return call<Guid>(native::PLAYER_PED_ID, std::int32_t{0}); }
bool exists(Guid e) { return e.ok() && call<bool>(native::DOES_ENTITY_EXIST, e); }
Guid vehicle_of(Guid ped) { return call<Guid>(native::GET_VEHICLE_PED_IS_IN, ped, false); }
bool finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
// the vehicle you're in, else your character
Guid controlled(Guid ped) {
    const Guid car = vehicle_of(ped);
    return exists(car) ? car : ped;
}

void set_god(Guid entity, bool on) {
    call(native::SET_ENTITY_INVINCIBLE, entity, on);
    call(native::SET_ENTITY_CAN_BE_DAMAGED, entity, !on);
}

std::filesystem::path data_dir() {
    wchar_t base[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    auto dir = std::filesystem::path(n && n < MAX_PATH ? base : L".") / L"VITrainer";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

// locations.txt: one per line, "x y z heading name"
void load_locations() {
    if (g_locations_loaded) return;
    g_locations_loaded = true;
    std::ifstream in(data_dir() / "locations.txt");
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        Location l;
        if (!(s >> l.x >> l.y >> l.z >> l.heading)) continue;
        std::getline(s >> std::ws, l.name);
        if (!l.name.empty()) g_locations.push_back(l);
    }
}
void store_locations() {
    std::ofstream out(data_dir() / "locations.txt", std::ios::trunc);
    for (const auto& l : g_locations) out << l.x << ' ' << l.y << ' ' << l.z << ' ' << l.heading << ' ' << l.name << '\n';
}

void apply_switches(Guid ped, bool alive) {
    // god mode and invisibility follow character switches (Lucia <-> Jason)
    if (god_mode && alive) {
        if (god_applied && !(god_ped == ped) && exists(god_ped)) set_god(god_ped, false);
        set_god(ped, true);
        god_ped = ped;
        god_applied = true;
    } else if (!god_mode && god_applied) {
        if (exists(god_ped)) set_god(god_ped, false);
        god_applied = false;
    }

    if (invisible && alive) {
        if (invisible_applied && !(invisible_ped == ped) && exists(invisible_ped)) call(native::SET_ENTITY_VISIBLE, invisible_ped, true);
        call(native::SET_ENTITY_VISIBLE, ped, false);
        invisible_ped = ped;
        invisible_applied = true;
    } else if (!invisible && invisible_applied) {
        if (exists(invisible_ped)) call(native::SET_ENTITY_VISIBLE, invisible_ped, true);
        invisible_applied = false;
    }

    if (infinite_stamina && alive) {
        const float max = call<float>(native::GET_MAX_STAMINA, ped);
        if (std::isfinite(max) && max > 0) call(native::RESTORE_STAMINA, ped, max);
    }

    if (never_wanted && alive) {
        if (!wanted_applied) {
            const int max = call<std::int32_t>(native::GET_MAX_WANTED_LEVEL);
            saved_max_wanted = (max > 0 && max <= 6) ? max : 5;
            wanted_applied = true;
        }
        call(native::SET_MAX_WANTED_LEVEL, std::int32_t{0});
        if (call<std::int32_t>(native::GET_PLAYER_WANTED_LEVEL, ped) > 0) call(native::SET_PLAYER_WANTED_LEVEL, ped, std::int32_t{0});
    } else if (!never_wanted && wanted_applied) {
        call(native::SET_MAX_WANTED_LEVEL, std::int32_t{saved_max_wanted});
        wanted_applied = false;
    }

    const Guid car = alive ? vehicle_of(ped) : Guid{};
    if (vehicle_god && exists(car)) {
        if (vehicle_god_applied && !(god_vehicle == car) && exists(god_vehicle)) set_god(god_vehicle, false);
        set_god(car, true);
        god_vehicle = car;
        vehicle_god_applied = true;
    } else if (vehicle_god_applied && (!vehicle_god || !(god_vehicle == car))) {
        if (exists(god_vehicle)) set_god(god_vehicle, false);
        vehicle_god_applied = false;
    }
}

void release_noclip() {
    if (noclip_entity.ok() && exists(noclip_entity)) {
        call(native::FREEZE_ENTITY, noclip_entity, false);
        call(native::SET_ENTITY_COLLISION, noclip_entity, true, false, false);
        const Vec3 at = call<Vec3>(native::GET_ENTITY_COORDS, noclip_entity, true);
        if (std::isfinite(at.x)) call(native::REQUEST_COLLISION_AT, at);  // so you land on solid ground
    }
    noclip_entity = {};
    last_noclip = 0;
}

// Noclip: the character (or vehicle) is frozen with collision off and moved along the camera direction.
// WASD moves, Space/Ctrl up/down, Shift 3x speed. Keys only count while the menu is hidden.
// Freeze and collision are set when it starts and renewed once a second; nothing is requested from the
// streaming system per frame (asking it to load collision every frame crashed the game within seconds).
ULONGLONG last_noclip_log{};
void noclip_step(Guid ped, bool alive) {
    if (!noclip || !alive || tp.active) {
        if (noclip_entity.ok()) {
            release_noclip();
            rt::log("Noclip off.");
        }
        return;
    }
    const Guid entity = controlled(ped);
    if (!(entity == noclip_entity)) {
        release_noclip();
        noclip_entity = entity;
        call(native::FREEZE_ENTITY, entity, true);
        call(native::SET_ENTITY_COLLISION, entity, false, false, false);
        call(native::SET_ENTITY_VELOCITY, entity, Vec3{});
        rt::log("Noclip on.");
    }
    static ULONGLONG last_hold = 0;
    if (GetTickCount64() - last_hold >= 1000) {  // the game can undo these, so they're renewed once a second
        last_hold = GetTickCount64();
        call(native::FREEZE_ENTITY, entity, true);
        call(native::SET_ENTITY_COLLISION, entity, false, false, false);
    }
    call(native::SET_ENTITY_VELOCITY, entity, Vec3{});
    const ULONGLONG now = GetTickCount64();
    const float dt = last_noclip ? std::min((now - last_noclip) / 1000.0f, 0.05f) : 0.0f;
    last_noclip = now;
    Vec3 pos = call<Vec3>(native::GET_ENTITY_COORDS, entity, true);
    if (!finite(pos)) return;
    if (now - last_noclip_log >= 2000) {  // if the game crashes, the log shows where
        last_noclip_log = now;
        rt::log("Noclip at %.0f, %.0f, %.0f", pos.x, pos.y, pos.z);
    }
    if (!keys_to_game) return;
    const auto key = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) ? 1.0f : 0.0f; };
    const float forward = key('W') - key('S'), side = key('D') - key('A'), up = key(VK_SPACE) - key(VK_CONTROL);
    const float length = std::sqrt(forward * forward + side * side + up * up);
    if (length <= 0) return;
    const Vec3 rot = call<Vec3>(native::GET_CAM_ROTATION, std::int32_t{2});
    if (!finite(rot)) return;
    const float yaw = rot.z, pitch = rot.x;
    const float step = noclip_speed.load() * dt * (key(VK_SHIFT) ? 3.0f : 1.0f) / length;
    pos.x += (-std::sin(yaw) * std::cos(pitch) * forward + std::cos(yaw) * side) * step;
    pos.y += (std::cos(yaw) * std::cos(pitch) * forward + std::sin(yaw) * side) * step;
    pos.z = std::clamp(pos.z + (std::sin(pitch) * forward + up) * step, -150.0f, 2500.0f);  // stay inside the world
    call(native::MOVE_ENTITY, entity, pos, call<float>(native::GET_ENTITY_HEADING, entity), false, std::int32_t{0}, 0.0f);
}

void end_teleport(const std::string& message) {
    tp.active = false;
    call(native::CLEAR_FOCUS);
    rt::set_status(message);
}

// Far teleports: move the game's streaming focus to the target so it loads that area, find the ground,
// wait until collision is really there, then move. Moving straight away drops you through the map.
void teleport_step() {
    const ULONGLONG now = GetTickCount64();
    const Guid ped = player();
    const Guid entity = exists(ped) ? controlled(ped) : Guid{};
    if (!(ped == tp.ped) || !(entity == tp.entity) || !exists(entity)) return end_teleport("Teleport cancelled: you changed character or vehicle.");
    if (now - tp.started > 25000) return end_teleport("Teleport timed out: the area didn't load. Try again.");
    call(native::SET_FOCUS_POS, tp.target, Vec3{});
    call(native::REQUEST_COLLISION_AT, tp.target);
    if (tp.find_ground) {
        float ground = 0;
        Vec3 normal{}, probe = tp.target;
        probe.z = std::max(probe.z, 1000.0f);
        if (!call<bool>(native::GET_GROUND_Z, probe, &ground, &normal) || !std::isfinite(ground)) return;
        tp.target.z = ground + (entity == ped ? 0.5f : 1.0f);
        tp.find_ground = false;
    }
    if (!call<bool>(native::IS_COLLISION_LOADED_AT, tp.target)) {
        tp.ready_samples = 0;
        return;
    }
    if (++tp.ready_samples < 3 || now - tp.started < 300) return;
    call(native::MOVE_ENTITY, entity, tp.target, tp.heading, false, std::int32_t{0}, 0.0f);
    const Vec3 after = call<Vec3>(native::GET_ENTITY_COORDS, entity, true);
    const bool landed = finite(after) && std::hypot(after.x - tp.target.x, after.y - tp.target.y) < 5.0f;
    end_teleport(landed ? "Teleported." : "Teleport sent, but your position didn't change. Check the log.");
}

void start_teleport(Vec3 target, std::optional<float> heading, bool find_ground) {
    const Guid ped = player();
    if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
    tp = {};
    tp.active = true;
    tp.ped = ped;
    tp.entity = controlled(ped);
    tp.target = target;
    tp.find_ground = find_ground;
    tp.heading = heading ? *heading : call<float>(native::GET_ENTITY_HEADING, tp.entity);
    tp.started = GetTickCount64();
    call(native::SET_FOCUS_POS, target, Vec3{});
    rt::set_status("Teleporting: loading the area...");
}

// ---------- the game's vehicle pool ----------
struct Pool {
    std::uintptr_t storage{};
    std::uint32_t stride{}, capacity{};
    std::uintptr_t slots{};
    std::uint32_t mask{};
};
bool read_pool(Pool& p) {
    const auto base = rt::game_base();
    std::uintptr_t at = 0;
    if (!base || !rt::read_memory(base + game_rva::VEHICLE_POOL, &at, 8) || !at) return false;
    return rt::read_memory(at, &p.storage, 8) && rt::read_memory(at + 8, &p.stride, 4) && rt::read_memory(at + 0xC, &p.capacity, 4) &&
           rt::read_memory(at + 0x28, &p.slots, 8) && rt::read_memory(at + 0x30, &p.mask, 4) && p.storage && p.slots &&
           p.stride == 0x100 && p.capacity > 0 && p.capacity <= 16384 && p.mask == 0x1FFFF;
}
void pool_states(std::vector<std::uint32_t>& out) {
    out.clear();
    Pool p;
    if (!read_pool(p)) return;
    out.resize(p.capacity);
    if (!rt::read_memory(p.slots, out.data(), out.size() * 4)) out.clear();
}
struct GuidArgs {
    std::uintptr_t entity;
    Guid out;
};
void entity_to_guid_call(void* p) {
    auto* a = static_cast<GuidArgs*>(p);
    reinterpret_cast<void (*)(void*, Guid*, int)>(rt::game_base() + game_rva::ENTITY_TO_GUID)(reinterpret_cast<void*>(a->entity), &a->out, 2);
}

// A slot whose state changed since the spawn, holding a vehicle (type 2) of our model near the spawn point.
void enter_step() {
    const ULONGLONG now = GetTickCount64();
    if (now - enter.started > 6000) {
        enter.active = false;
        return rt::set_status("Spawned, but couldn't find the new vehicle to put you in.");
    }
    if (now < enter.next) return;
    enter.next = now + 100;
    Pool p;
    std::vector<std::uint32_t> states;
    if (!read_pool(p) || (pool_states(states), states.size() != enter.before.size())) return;
    for (std::size_t i = 0; i < states.size(); ++i) {
        if (states[i] == enter.before[i] || (states[i] & p.mask) == p.mask) continue;
        const std::uintptr_t entity = p.storage + i * p.stride;
        std::uint8_t type = 0;
        std::uintptr_t archetype = 0;
        std::uint64_t model = 0;
        if (!rt::read_memory(entity + 0x30, &type, 1) || type != 2 || !rt::read_memory(entity + 0x20, &archetype, 8) || !archetype ||
            !rt::read_memory(archetype + 0x60, &model, 8) || model != enter.model)
            continue;
        GuidArgs g{entity, {}};
        if (!rt::guarded(&entity_to_guid_call, &g) || !exists(g.out)) continue;
        const Vec3 at = call<Vec3>(native::GET_ENTITY_COORDS, g.out, true);
        if (!finite(at) || std::hypot(at.x - enter.where.x, at.y - enter.where.y) > 25.0f) continue;
        const Guid ped = player();
        enter.active = false;
        if (!exists(ped)) return;
        call(native::SET_VEHICLE_DOORS_LOCKED, g.out, std::int32_t{1});
        call(native::SET_PED_INTO_VEHICLE, ped, g.out, std::int32_t{-1});
        return rt::set_status("In the driver's seat.");
    }
}

// ---------- weapons (the game's own inventory request) ----------
struct WeaponArgs {
    Guid ped;
    std::uint32_t weapon, ammo, transaction;
};
void weapon_call(void* p) {
    auto* a = static_cast<WeaponArgs*>(p);
    const auto base = rt::game_base();
    const auto entity = reinterpret_cast<std::uintptr_t>(reinterpret_cast<void* (*)(const Guid*)>(base + game_rva::RESOLVE_PED)(&a->ped));
    if (!entity) return;
    const auto id = *reinterpret_cast<const std::uint32_t*>(entity + 0x9C);
    const auto inventory = reinterpret_cast<std::uintptr_t>(reinterpret_cast<void* (*)(std::uint32_t)>(base + game_rva::PED_INVENTORY)(id));
    if (!inventory) return;
    alignas(16) std::uint8_t request[0x90]{};
    const std::uint64_t slot_override = 0x100000001ULL;
    std::memcpy(request + 0x28, &slot_override, 8);
    std::memcpy(request + 0x64, &a->weapon, 4);
    const std::uint32_t reason = 0xE5191663, slot = 0xA1212100;
    std::memcpy(request + 0x70, &reason, 4);
    std::memcpy(request + 0x74, &a->ammo, 4);
    std::memcpy(request + 0x78, &slot, 4);
    alignas(16) std::uint64_t callbacks[13]{};
    reinterpret_cast<void (*)(void*, std::uint32_t*, void*, void*)>(base + game_rva::SUBMIT_WEAPON)(
        reinterpret_cast<void*>(inventory + 0x190), &a->transaction, request, callbacks);
}
// true when the inventory accepted the request
bool submit_weapon(Guid ped, std::uint32_t weapon, int ammo) {
    std::uint32_t invalid = 0;
    if (!rt::read_memory(rt::game_base() + game_rva::INVALID_TRANSACTION, &invalid, 4)) return false;
    WeaponArgs a{ped, weapon, static_cast<std::uint32_t>(std::clamp(ammo, 1, 9999)), invalid};
    return rt::guarded(&weapon_call, &a) && a.transaction != invalid;
}
bool owns(Guid ped, std::uint32_t weapon) { return call<bool>(native::HAS_PED_GOT_WEAPON, ped, weapon, std::int32_t{0}, false); }

void weapon_queue_step() {
    const Guid ped = player();
    if (!(ped == weapon_queue_ped) || !exists(ped)) {
        weapon_queue.clear();
        return rt::set_status("Stopped giving weapons: your character changed.");
    }
    const Weapon w = weapon_queue.back();
    weapon_queue.pop_back();
    if (call<bool>(native::IS_WEAPON_VALID, w.key) && !owns(ped, w.key)) {
        const bool explosive = std::strcmp(w.category, "Explosives") == 0;
        if (submit_weapon(ped, w.key, explosive ? std::min(weapon_queue_ammo, 25) : weapon_queue_ammo)) ++weapon_queue_given;
    }
    if (weapon_queue.empty()) rt::set_status("Gave you " + std::to_string(weapon_queue_given) + " weapons and items.");
}

// ---------- cash (a reward transaction, confirmed by reading the balance back) ----------
struct CashArgs {
    void* owner;
    long long balance, amount;
    std::uint32_t transaction;
    bool ok;
};
void cash_owner_call(void* p) { static_cast<CashArgs*>(p)->owner = reinterpret_cast<void* (*)()>(rt::game_base() + game_rva::CASH_OWNER)(); }
void cash_balance_call(void* p) {
    auto* a = static_cast<CashArgs*>(p);
    a->balance = reinterpret_cast<long long (*)(void*, std::uint32_t, std::uint32_t)>(rt::game_base() + game_rva::CASH_BALANCE)(a->owner, 0x7C407083, 0x96F2DE61);
}
void cash_grant_call(void* p) {
    auto* a = static_cast<CashArgs*>(p);
    const auto base = rt::game_base();
    struct Reward {
        std::uint32_t hash;
        float amount;
        std::uint32_t flags;
    } reward{0x64C35A35, static_cast<float>(a->amount), 0};
    alignas(16) std::uint8_t request[0x40]{};
    const std::uintptr_t vtable = base + game_rva::CASH_REQUEST_VTABLE, rewards = reinterpret_cast<std::uintptr_t>(&reward);
    const std::uint32_t type = 0xBC9403C8, reason = 0xE9458527, one = 1;
    std::memcpy(request + 0x00, &vtable, 8);
    std::memcpy(request + 0x10, &type, 4);
    std::memcpy(request + 0x18, &reason, 4);
    std::memcpy(request + 0x20, &one, 4);  // capacity
    std::memcpy(request + 0x24, &one, 4);  // count
    std::memcpy(request + 0x28, &rewards, 8);
    reinterpret_cast<void (*)(void*, std::uint32_t*, const void*, std::uint8_t)>(base + game_rva::CASH_GRANT)(a->owner, &a->transaction, request, 2);
}
bool read_cash(long long& balance) {
    CashArgs a{};
    if (!rt::guarded(&cash_owner_call, &a) || !a.owner || !rt::guarded(&cash_balance_call, &a) || a.balance < 0) return false;
    balance = a.balance;
    return true;
}
void cash_step() {
    const ULONGLONG now = GetTickCount64();
    long long balance = 0;
    if (!read_cash(balance)) {
        cash.active = false;
        return rt::set_status("Couldn't read your money. Nothing more was added.");
    }
    if (cash.waiting) {
        if (balance == cash.expected) {
            cash.waiting = false;
        } else if (balance > cash.expected || now - cash.submitted > 10000) {
            cash.active = false;
            return rt::set_status("Money stopped: the game didn't confirm the last step (balance $" + std::to_string(balance) + ").");
        } else {
            return;
        }
    }
    if (cash.remaining <= 0) {
        cash.active = false;
        return rt::set_status("Money added. Balance: $" + std::to_string(balance) + ".");
    }
    CashArgs a{};
    if (!rt::guarded(&cash_owner_call, &a) || !a.owner) return;
    std::uint32_t invalid = 0;
    rt::read_memory(rt::game_base() + game_rva::INVALID_TRANSACTION, &invalid, 4);
    a.amount = std::min(cash.remaining, 100000LL);  // a float holds every whole number up to this exactly
    a.transaction = invalid;
    if (!rt::guarded(&cash_grant_call, &a) || a.transaction == invalid) {
        cash.active = false;
        return rt::set_status("The game refused the money request.");
    }
    cash.remaining -= a.amount;
    cash.expected = balance + a.amount;
    cash.waiting = true;
    cash.submitted = now;
}

// ---------- teleport gun and gravity gun ----------
// Aim direction comes from the gameplay camera (radians); rays start just in front of the character's head.
Vec3 aim_direction() {
    const Vec3 r = call<Vec3>(native::GET_CAM_ROTATION, std::int32_t{2});
    if (!finite(r)) return {};
    return Vec3{-std::sin(r.z) * std::cos(r.x), std::cos(r.z) * std::cos(r.x), std::sin(r.x), 0};
}
Vec3 aim_origin(Guid ped) {
    Vec3 p = call<Vec3>(native::GET_ENTITY_COORDS, ped, true);
    p.z += 0.6f;
    return p;
}

struct Probe {
    int handle{};
    int frames{};
    bool for_grab{};  // true: gravity gun looking for something to grab; false: teleport gun shot
} probe;

struct Grab {
    Guid entity{};
    bool is_ped{};
    float distance{};
} grab;
bool lmb_was_down{};
bool wait_rmb_release{};  // after a throw: no new grab until right mouse is let go
int last_probe_kind{-1};
ULONGLONG next_grab_probe{};

void start_probe(Guid ped, bool for_grab) {
    const Vec3 d = aim_direction();
    if (d.x == 0 && d.y == 0 && d.z == 0) return;
    const Vec3 o = aim_origin(ped);
    const Vec3 from{o.x + d.x, o.y + d.y, o.z + d.z, 0}, to{o.x + d.x * 150, o.y + d.y * 150, o.z + d.z * 150, 0};
    const int handle = call<std::int32_t>(native::START_SHAPE_TEST, from, to, std::int32_t{31}, ped, std::int32_t{0});
    if (handle) probe = {handle, 0, for_grab};
}

void release_grab(const char* why) {
    if (grab.entity.ok() && exists(grab.entity) && !grab.is_ped) call(native::SET_ENTITY_VELOCITY, grab.entity, Vec3{});
    grab = {};
    if (why) rt::set_status(why);
}

void guns_step(Guid ped, bool alive) {
    const ULONGLONG now = GetTickCount64();
    if (!alive || (!teleport_gun && !gravity_gun)) {
        probe = {};
        if (grab.entity.ok()) release_grab(nullptr);
        return;
    }
    const bool rmb = keys_to_game && (GetAsyncKeyState(VK_RBUTTON) & 0x8000);
    const bool lmb = keys_to_game && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
    const bool clicked = lmb && !lmb_was_down;
    lmb_was_down = lmb;

    // a ray test in flight: collect it (the game answers within a few frames)
    if (probe.handle) {
        int hit = 0;
        alignas(16) Vec3 end{}, normal{};
        Guid entity{};
        const int state = call<std::int32_t>(native::GET_SHAPE_TEST_RESULT, std::int32_t{probe.handle}, &hit, &end, &normal, &entity, false);
        if (state != 2 && ++probe.frames < 8) return;
        const Probe done = probe;
        probe = {};
        if (state != 2 || !hit || !finite(end)) return;
        if (!done.for_grab) {
            if (teleport_gun && !gravity_gun) {
                const Guid me = controlled(ped);
                call(native::MOVE_ENTITY, me, Vec3{end.x, end.y, end.z + 1.0f, 0}, call<float>(native::GET_ENTITY_HEADING, me), false,
                     std::int32_t{0}, 0.0f);
            }
            return;
        }
        if (done.for_grab) {  // what the aim hits (nothing / ground / thing / person), logged when it changes
            const int kind = !hit ? 0 : !entity.ok() ? 1 : call<bool>(native::IS_ENTITY_A_PED, entity) ? 3 : 2;
            if (kind != last_probe_kind) rt::log("gravity gun aim: %s", kind == 0 ? "nothing" : kind == 1 ? "ground" : kind == 2 ? "object or vehicle" : "person");
            last_probe_kind = kind;
        }
        if (gravity_gun && rmb && !wait_rmb_release && !grab.entity.ok() && entity.ok() && !(entity == ped) && !(entity == vehicle_of(ped)) && exists(entity)) {
            const Vec3 o = aim_origin(ped), at = call<Vec3>(native::GET_ENTITY_COORDS, entity, true);
            grab.entity = entity;
            grab.is_ped = call<bool>(native::IS_ENTITY_A_PED, entity);
            grab.distance = std::clamp(std::hypot(at.x - o.x, at.y - o.y, at.z - o.z), 5.0f, 25.0f);
            rt::set_status(grab.is_ped ? "Grabbed a person. Left click to launch." : "Grabbed it. Left click to launch.");
        }
        return;
    }

    if (!rmb) wait_rmb_release = false;
    if (gravity_gun) {
        if (grab.entity.ok()) {
            if (!exists(grab.entity)) return release_grab(nullptr);
            const Vec3 d = aim_direction(), o = aim_origin(ped);
            if (clicked) {  // throw it where you're looking
                const float speed = launch_speed.load();
                const Vec3 v{d.x * speed, d.y * speed, d.z * speed + 4.0f, 0};
                call(native::SET_ENTITY_VELOCITY, grab.entity, v);
                // type 1 = impulse, scaled by mass so people and cars fly at the same speed; this also knocks people over
                if (grab.is_ped)
                    call(native::APPLY_FORCE_TO_ENTITY, grab.entity, std::int32_t{1}, v, Vec3{}, std::int32_t{0}, false, true, true, std::int32_t{0},
                         false);
                grab = {};
                wait_rmb_release = true;
                return rt::set_status("Launched!");
            }
            if (!rmb) return release_grab("Dropped it.");
            const Vec3 target{o.x + d.x * grab.distance, o.y + d.y * grab.distance, o.z + d.z * grab.distance + 0.5f, 0};
            if (grab.is_ped) {  // people are carried directly; physics would let them stand back up
                call(native::MOVE_ENTITY, grab.entity, target, call<float>(native::GET_ENTITY_HEADING, grab.entity), false, std::int32_t{0}, 0.0f);
                call(native::SET_ENTITY_VELOCITY, grab.entity, Vec3{});
            } else {  // vehicles follow the aim point under physics, so they swing and collide
                const Vec3 at = call<Vec3>(native::GET_ENTITY_COORDS, grab.entity, true);
                if (!finite(at)) return;
                Vec3 v{(target.x - at.x) * 8, (target.y - at.y) * 8, (target.z - at.z) * 8, 0};
                const float len = std::hypot(v.x, v.y, v.z);
                if (len > 40) v = Vec3{v.x * 40 / len, v.y * 40 / len, v.z * 40 / len, 0};
                call(native::SET_ENTITY_VELOCITY, grab.entity, v);
            }
            return;
        }
        if (rmb && !wait_rmb_release && now >= next_grab_probe) {  // aiming: look for something under the crosshair a few times a second
            next_grab_probe = now + 120;
            return start_probe(ped, true);
        }
    }
    if (teleport_gun && !gravity_gun && call<bool>(native::IS_PED_SHOOTING, ped)) start_probe(ped, false);
}

// ---------- movement, weapons and world switches (script thread) ----------
bool move_applied{}, ammo_applied{}, scale_applied{}, blackout_applied{};
Guid move_ped{}, ammo_ped{};
ULONGLONG last_ammo{}, last_clip{}, jump_at{};
bool space_was_down{};

void extras_step(Guid ped, bool alive) {
    const ULONGLONG now = GetTickCount64();
    // fast run / swim
    const float rate = move_rate.load();
    if (alive && rate != 1.0f) {
        if (move_applied && !(move_ped == ped) && exists(move_ped)) call(native::SET_PED_MOVE_RATE, move_ped, 1.0f);
        call(native::SET_PED_MOVE_RATE, ped, rate);
        move_ped = ped, move_applied = true;
    } else if (move_applied) {
        if (exists(move_ped)) call(native::SET_PED_MOVE_RATE, move_ped, 1.0f);
        move_applied = false;
    }
    // super jump: shortly after you press Space on foot, add a strong upward push to the jump
    const bool space = keys_to_game && (GetAsyncKeyState(VK_SPACE) & 0x8000);
    if (super_jump && alive && !noclip && space && !space_was_down && !exists(vehicle_of(ped))) jump_at = now + 120;
    space_was_down = space;
    if (jump_at && now >= jump_at) {
        jump_at = 0;
        Vec3 v = call<Vec3>(native::GET_ENTITY_SPEED_VECTOR, ped, false);
        if (finite(v)) call(native::SET_ENTITY_VELOCITY, ped, Vec3{v.x * 1.6f, v.y * 1.6f, 14.0f, 0});
    }
    // infinite ammo
    if (infinite_ammo && alive) {
        if (!ammo_applied || !(ammo_ped == ped) || now - last_ammo >= 1000) {
            if (ammo_applied && !(ammo_ped == ped) && exists(ammo_ped)) {
                call(native::SET_INFINITE_AMMO, ammo_ped, false);
                call(native::SET_INFINITE_AMMO_ALT, ammo_ped, false);
            }
            call(native::SET_INFINITE_AMMO, ped, true);
            call(native::SET_INFINITE_AMMO_ALT, ped, true);
            ammo_ped = ped, ammo_applied = true, last_ammo = now;
        }
    } else if (ammo_applied) {
        if (exists(ammo_ped)) {
            call(native::SET_INFINITE_AMMO, ammo_ped, false);
            call(native::SET_INFINITE_AMMO_ALT, ammo_ped, false);
        }
        ammo_applied = false;
    }
    // no reload: keep the magazine of the weapon in your hands full
    if (no_reload && alive && now - last_clip >= 150) {
        last_clip = now;
        std::uint32_t weapon = 0;
        if (call<bool>(native::GET_CURRENT_PED_WEAPON, ped, &weapon, std::int32_t{0}, false) && weapon) {
            const int max = call<std::int32_t>(native::GET_MAX_AMMO_IN_CLIP, ped, weapon);
            if (max > 0) call<bool>(native::SET_AMMO_IN_CLIP, ped, weapon, max);
        }
    }
    // game speed
    const float scale = time_scale.load();
    if (scale != 1.0f) {
        call(native::SET_TIME_SCALE, scale);
        scale_applied = true;
    } else if (scale_applied) {
        call(native::SET_TIME_SCALE, 1.0f);
        scale_applied = false;
    }
    // traffic and pedestrians: these only last one frame, so they're sent every frame
    const float traffic = traffic_density.load(), peds = ped_density.load();
    if (traffic != 1.0f) {
        call(native::SET_VEHICLE_DENSITY, traffic);
        call(native::SET_RANDOM_VEHICLE_DENSITY, traffic);
        call(native::SET_PARKED_VEHICLE_DENSITY, traffic);
    }
    if (peds != 1.0f) {
        call(native::SET_PED_DENSITY, peds);
        call(native::SET_SCENARIO_PED_DENSITY, peds);
        call(native::SET_AMBIENT_PED_DENSITY, peds);
    }
    if (blackout != blackout_applied) {
        blackout_applied = blackout;
        call(native::DISABLE_FAR_LIGHTS, blackout_applied);
    }
}

// ---------- held settings: body, police, vehicle extras ----------
// A setting that sits on one entity: applied to the current target and undone on the old one when
// the target changes (other character, other car) or the switch goes off.
struct Hold {
    Guid target{};
    bool applied{};
};
template <class On, class Off>
void hold(Hold& h, bool want, Guid target, On on, Off off) {
    const bool live = want && exists(target);
    if (h.applied && (!live || !(h.target == target))) {
        if (exists(h.target)) off(h.target);
        h.applied = false;
    }
    if (!live) return;
    on(target, !h.applied);  // second argument: first time on this target
    h.target = target, h.applied = true;
}
Hold h_ragdoll, h_heal, h_gravity, h_police, h_everyone, h_tyres, h_invisible_car, h_car_gravity, h_handbrake, h_burnout,
    h_power, h_speed, h_nitro;
ULONGLONG last_auto_repair{};

constexpr std::uint32_t kNitroCategory = 0xCF237743, kNitroPart = 0x587B20F4;
std::uint32_t nitro_original{};
struct PartArgs {
    Guid vehicle;
    std::uint32_t part;
};
void part_call(void* p) {
    auto* a = static_cast<PartArgs*>(p);
    const auto base = rt::game_base();
    const auto entity = reinterpret_cast<std::uintptr_t>(reinterpret_cast<void* (*)(const Guid*)>(base + game_rva::RESOLVE_PED)(&a->vehicle));
    if (!entity) return;
    const auto id = *reinterpret_cast<const std::uint32_t*>(entity + 0x9C);
    reinterpret_cast<void (*)(std::uint32_t*, std::uint32_t, std::uint32_t)>(base + game_rva::VEHICLE_PART)(&a->part, id, kNitroCategory);
}
bool nitro_slot(Guid car, std::uint32_t& part) {
    PartArgs a{car, 0};
    if (!rt::guarded(&part_call, &a)) return false;
    part = a.part;
    return true;
}

void held_step(Guid ped, bool alive) {
    const Guid me = alive ? ped : Guid{};
    const auto ped_switch = [&](Hold& h, bool want, std::uint64_t native, bool on_value) {
        hold(h, want, me, [&](Guid t, bool) { call(native, t, on_value); }, [&](Guid t) { call(native, t, !on_value); });
    };
    ped_switch(h_ragdoll, no_ragdoll, native::SET_PED_CAN_RAGDOLL, false);
    ped_switch(h_gravity, no_gravity, native::SET_PED_GRAVITY, false);
    ped_switch(h_police, police_ignore, native::SET_POLICE_IGNORE, true);
    ped_switch(h_everyone, everyone_ignore, native::SET_EVERYONE_IGNORE, true);
    const int index = call<std::int32_t>(native::GET_PLAYER_INDEX);
    hold(h_heal, auto_heal, me, [&](Guid, bool) { call(native::SET_HEALTH_RECHARGE, index, 10.0f); },
         [&](Guid) { call(native::SET_HEALTH_RECHARGE, index, 1.0f); });

    const Guid car = alive ? vehicle_of(ped) : Guid{};
    const auto car_switch = [&](Hold& h, bool want, std::uint64_t native, bool on_value) {
        hold(h, want, car, [&](Guid t, bool) { call(native, t, on_value); }, [&](Guid t) { call(native, t, !on_value); });
    };
    car_switch(h_tyres, bulletproof_tyres, native::SET_TYRES_CAN_BURST, false);
    car_switch(h_invisible_car, car_invisible, native::SET_ENTITY_VISIBLE, false);
    car_switch(h_car_gravity, car_no_gravity, native::SET_VEHICLE_GRAVITY, false);
    car_switch(h_handbrake, handbrake, native::SET_VEHICLE_HANDBRAKE, true);
    car_switch(h_burnout, burnout, native::SET_VEHICLE_BURNOUT, true);
    const float power = engine_power.load(), speed = top_speed.load();
    hold(h_power, power != 1.0f, car, [&](Guid t, bool) { call(native::SET_VEHICLE_POWER, t, power); },
         [](Guid t) { call(native::SET_VEHICLE_POWER, t, 1.0f); });
    // shortcut: 0 is assumed to restore the stock top speed (as in earlier games); unverified on this build
    hold(h_speed, speed > 0, car, [&](Guid t, bool) { call(native::SET_VEHICLE_MAX_SPEED, t, speed); },
         [](Guid t) { call(native::SET_VEHICLE_MAX_SPEED, t, 0.0f); });
    // nitro: fit the game's nitro part (putting back what was there when switched off), then keep it full
    hold(h_nitro, nitro, car,
         [](Guid t, bool first) {
             if (first) {
                 std::uint32_t part = 0;
                 if (!nitro_slot(t, part)) {
                     nitro = false;
                     return rt::set_status("Couldn't fit nitro to this vehicle.");
                 }
                 nitro_original = part;
                 if (part != kNitroPart) {
                     if (part) call(native::VEHICLE_PART_REMOVE, t, part);
                     call(native::VEHICLE_PART_ADD, t, kNitroPart);
                 }
                 rt::set_status("Nitro fitted. Use the game's nitro button.");
             }
             call(native::SET_NITRO_FILL, t, 1.0f);
         },
         [](Guid t) {
             if (nitro_original == kNitroPart) return;
             call(native::VEHICLE_PART_REMOVE, t, kNitroPart);
             if (nitro_original) call(native::VEHICLE_PART_ADD, t, nitro_original);
         });

    if (!exists(car)) return;
    if (infinite_fuel) call(native::SET_VEHICLE_FUEL, car, 1.0f);
    const ULONGLONG now = GetTickCount64();
    if (auto_repair && now - last_auto_repair >= 2000) {
        const float body = call<float>(native::GET_VEHICLE_BODY_HEALTH, car);
        if (std::isfinite(body) && body < 0.999f) {
            call(native::SET_VEHICLE_FIXED, car);
            last_auto_repair = now;
        }
    }
    if (auto_flip && call<bool>(native::IS_ENTITY_UPSIDE_DOWN, car)) call<bool>(native::SET_VEHICLE_ON_GROUND, car, true, std::int32_t{0}, false);
}

// ---------- character progress ----------
constexpr std::uint32_t kCharacters[]{0x2FE5AF54 /* joaat("lucia") */, 0x257E5BAC /* joaat("jason") */};
const char* const kCharacterNames[]{"Lucia", "Jason"};
const char* const kRecordNames[]{"Clean", "Low", "Medium", "High"};

struct WriteArgs {
    std::uintptr_t at;
    const void* from;
    std::size_t size;
};
void write_call(void* p) {
    auto* a = static_cast<WriteArgs*>(p);
    std::memcpy(reinterpret_cast<void*>(a->at), a->from, a->size);
}
template <class T>
bool poke(std::uintptr_t at, T value) {
    WriteArgs a{at, &value, sizeof(T)};
    return rt::guarded(&write_call, &a);
}

// The relationship setters refuse values outside the object's current cap/floor and while it is locked,
// so both are opened up for the one call and put back right after.
std::uintptr_t relationship_object() {
    std::uintptr_t o = 0;
    rt::read_memory(rt::game_base() + game_rva::RELATIONSHIP, &o, 8);
    return o;
}
template <class F>
bool with_relationship_unlocked(std::uintptr_t o, int points, bool widen, F f) {
    int cap = 0, floor = 0;
    std::uint8_t locked = 0;
    if (!o || !rt::read_memory(o + 0x188, &cap, 4) || !rt::read_memory(o + 0x18C, &floor, 4) || !rt::read_memory(o + 0x191, &locked, 1))
        return false;
    bool ok = poke<std::uint8_t>(o + 0x191, 0);
    if (ok && widen) ok = poke(o + 0x188, std::max(cap, points)) && poke(o + 0x18C, std::min(floor, points));
    if (ok) f();
    poke(o + 0x188, cap), poke(o + 0x18C, floor), poke(o + 0x191, locked);
    return ok;
}
struct {
    int points{-1};
    std::uintptr_t object{};
    ULONGLONG due{};
} relation;

// The criminal record moves one level per game event; after six tries it falls back to setting the score.
struct Record {
    bool active{};
    int target{}, steps{};
    bool fallback{};
    ULONGLONG started{}, due{};
} records[2];
int record_level(int c, int& raw) {
    raw = call<std::int32_t>(native::CRIMINAL_LEVEL, kCharacters[c]);
    return raw == 2 ? 0 : raw == 4 ? 1 : raw == 5 ? 2 : raw == 7 ? 3 : -1;
}

void progress_step() {
    const ULONGLONG now = GetTickCount64();
    if (relation.points >= 0 && now >= relation.due) {
        const int points = relation.points, grade = points < 21 ? 0 : points < 61 ? 1 : points < 86 ? 2 : 3;
        relation.points = -1;
        const bool same = relationship_object() == relation.object;
        const bool ok = same && with_relationship_unlocked(relation.object, points, false, [&] { call(native::RELATIONSHIP_GRADE, std::int32_t{grade}); });
        const float now_points = call<float>(native::RELATIONSHIP_GET);
        rt::set_status(ok && std::isfinite(now_points) && std::abs(now_points - points) < 0.5f
                           ? "Relationship set to " + std::to_string(points) + "."
                           : std::string("The game didn't take the relationship change."));
    }
    for (int c = 0; c < 2; ++c) {
        Record& r = records[c];
        if (!r.active || now < r.due) continue;
        int raw = 0;
        const int level = record_level(c, raw);
        if (level == r.target) {
            r.active = false;
            rt::set_status(std::string(kCharacterNames[c]) + "'s criminal record is now " + kRecordNames[level] + ".");
        } else if (level < 0 || r.fallback || now - r.started > 20000) {
            r.active = false;
            rt::log("criminal record: %s wanted %d, game level %d", kCharacterNames[c], r.target, raw);
            rt::set_status(std::string("Couldn't change ") + kCharacterNames[c] + "'s criminal record.");
        } else if (r.steps >= 6) {
            constexpr float scores[]{-85.0f, -56.0f, -26.0f, 0.0f};
            call(native::CRIMINAL_SCORE, kCharacters[c], scores[r.target]);
            r.fallback = true, r.due = now + 1500;
        } else {
            if (call<std::int32_t>(native::CRIMINAL_STATE, kCharacters[c]) == 3) call(native::CRIMINAL_RESET, kCharacters[c], std::int32_t{0});
            const std::uint32_t event = level < r.target ? 0xA03E7082u : raw == 4 ? 0x6D9937B9u : 0x5BF31C91u;  // up, or down from Low / higher
            call(native::CRIMINAL_EVENT, kCharacters[c], event, Vec3{});
            ++r.steps, r.due = now + 1500;
        }
    }
}

// ---------- vehicle spawning ----------
// The game's own "create vehicle" job (not a native): fill its 0xC0-byte request, pass three empty
// callback slots, and it queues the vehicle. Layout from gta6master's analysis of this build.
struct CreateArgs {
    std::uint8_t* request;
    std::uint8_t* callbacks;
    std::int32_t status;
    std::uint32_t id;
};
void create_vehicle_call(void* p) {
    auto* a = static_cast<CreateArgs*>(p);
    using Fn = std::uint32_t (*)(void*, const void*, std::int32_t*);
    a->id = reinterpret_cast<Fn>(rt::game_base() + game_rva::CREATE_VEHICLE)(a->request, a->callbacks, &a->status);
}

template <class T>
void put(std::uint8_t* buffer, std::size_t offset, T value) {
    std::memcpy(buffer + offset, &value, sizeof(T));
}

void end_spawn(const std::string& message) {
    call(native::RELEASE_MODEL, spawn.model.key);
    spawn.active = false;
    rt::set_status(message);
}

void spawn_step() {
    const ULONGLONG now = GetTickCount64();
    if (now - spawn.started > 15000) return end_spawn(std::string("Couldn't load the ") + spawn.model.name + " in time.");
    if (now < spawn.next_try) return;
    call(native::REQUEST_MODEL, spawn.model.key);
    if (!call<bool>(native::HAS_MODEL_LOADED, spawn.model.key)) return;
    const Guid ped = player();
    if (!exists(ped)) return end_spawn("Your character isn't loaded.");
    const Guid me = controlled(ped);
    const Vec3 pos = call<Vec3>(native::GET_ENTITY_COORDS, me, true);
    const Vec3 fwd = call<Vec3>(native::GET_ENTITY_FORWARD, me);
    const float heading = call<float>(native::GET_ENTITY_HEADING, me);
    if (!finite(pos) || !finite(fwd) || !std::isfinite(heading)) return end_spawn("Couldn't read your position.");
    const float distance = (me == ped) ? 6.0f : 9.0f;

    alignas(16) std::uint8_t request[0xC0]{};
    alignas(16) std::uint8_t callbacks[0x60]{};
    put(request, 0x00, spawn.model.key);
    put(request, 0x1C, std::int32_t{-1});
    put(request, 0x20, Vec3{pos.x + fwd.x * distance, pos.y + fwd.y * distance, pos.z + 0.5f, 0});
    put(request, 0x30, heading);  // radians, same as the heading getter
    request[0x3A] = 1;
    request[0x45] = 1;
    put(request, 0x54, 3.0f);
    put(request, 0x60, std::uint32_t{9});  // inline mod list: capacity 9, count 0
    put(request, 0x68, reinterpret_cast<std::uintptr_t>(request + 0x70));
    put(request, 0xB4, std::int32_t{-1});

    std::vector<std::uint32_t> before;
    pool_states(before);
    CreateArgs args{request, callbacks, 0, 0xFFFFFFFF};
    if (!rt::guarded(&create_vehicle_call, &args)) return end_spawn("The game refused the spawn (it faulted). Check the log.");
    rt::log("Spawn %s: status %d, id %u", spawn.model.model, args.status, args.id);
    switch (args.status) {
        case 5:
            if (auto_enter && !before.empty()) {
                enter = {};
                enter.active = true;
                enter.model = spawn.model.key;
                enter.where = Vec3{pos.x + fwd.x * distance, pos.y + fwd.y * distance, pos.z, 0};
                enter.before = std::move(before);
                enter.started = now;
            }
            return end_spawn(std::string("Spawned a ") + spawn.model.name + ".");
        case 1: spawn.next_try = now + 250; return;  // the game's spawn queue is busy: try again shortly
        case 2: return end_spawn("No room to spawn there. Move to an open spot and try again.");
        case 3: return end_spawn(std::string(spawn.model.name) + " can't be spawned (not a usable vehicle model).");
        default: return end_spawn("The game couldn't create the vehicle (status " + std::to_string(args.status) + ").");
    }
}

constexpr std::uint32_t joaat(const char* s) {
    std::uint32_t h = 0;
    for (; *s; ++s) {
        h += static_cast<unsigned char>(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

}  // namespace

// ---------- the tick ----------

void tick() {
    const ULONGLONG now = GetTickCount64();
    const Guid ped = player();
    const bool alive = exists(ped);
    if (tp.active) teleport_step();
    if (spawn.active) spawn_step();
    if (enter.active) enter_step();
    if (!weapon_queue.empty()) weapon_queue_step();
    if (cash.active && now - cash.submitted >= 150) cash_step();
    noclip_step(ped, alive);
    extras_step(ped, alive);
    guns_step(ped, alive);
    if (now - last_reapply >= 500) {  // the game resets some of these, so they're reapplied twice a second
        last_reapply = now;
        apply_switches(ped, alive);
        held_step(ped, alive);
    }
    progress_step();
    if (now - last_snapshot >= 250) {
        last_snapshot = now;
        Snapshot s;
        s.in_game = alive;
        if (alive) {
            s.health = call<std::int32_t>(native::GET_ENTITY_HEALTH, ped);
            s.max_health = call<std::int32_t>(native::GET_ENTITY_MAX_HEALTH, ped, false);
            s.wanted = call<std::int32_t>(native::GET_PLAYER_WANTED_LEVEL, ped);
            s.in_vehicle = exists(vehicle_of(ped));
            const Vec3 p = call<Vec3>(native::GET_ENTITY_COORDS, ped, true);
            s.x = p.x, s.y = p.y, s.z = p.z;
        }
        s.hour = call<std::int32_t>(native::GET_CLOCK_HOURS);
        s.minute = call<std::int32_t>(native::GET_CLOCK_MINUTES);
        static long long cash_seen = -1;
        static ULONGLONG cash_read = 0;
        if (alive && now - cash_read >= 1000) {  // money once a second is plenty
            cash_read = now;
            long long b = 0;
            cash_seen = read_cash(b) ? b : -1;
        }
        s.cash = cash_seen;
        std::lock_guard lock(g_snapshot_mutex);
        g_snapshot = s;
    }
}

Snapshot snapshot() {
    std::lock_guard lock(g_snapshot_mutex);
    return g_snapshot;
}

// ---------- player ----------

void heal() {
    rt::post([] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        const int max = call<std::int32_t>(native::GET_ENTITY_MAX_HEALTH, ped, false);
        if (max <= 0) return rt::set_status("Couldn't read your maximum health.");
        call(native::SET_ENTITY_HEALTH, ped, max, Guid{}, false, std::int32_t{0});
        int armour = 0;
        for (int part = 0; part < 6; ++part) {
            const float m = call<float>(native::GET_ARMOUR_MAX, ped, part);
            if (!std::isfinite(m) || m <= 0) continue;
            call(native::SET_ARMOUR, ped, m, part);
            ++armour;
        }
        rt::set_status("Healed to " + std::to_string(max) + " health" + (armour ? ", armour refilled." : "."));
    });
}

void refill_armour() {
    rt::post([] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        int parts = 0;
        for (int part = 0; part < 6; ++part) {
            const float m = call<float>(native::GET_ARMOUR_MAX, ped, part);
            if (!std::isfinite(m) || m <= 0) continue;
            call(native::SET_ARMOUR, ped, m, part);
            ++parts;
        }
        rt::set_status(parts ? "Body armour refilled." : "You're not wearing body armour, so there's nothing to refill.");
    });
}

void give_cash(long long amount) {
    rt::post([amount] {
        if (cash.active) return rt::set_status("Still adding the previous amount.");
        if (amount <= 0 || amount > 10000000) return rt::set_status("Pick an amount between $1 and $10,000,000.");
        long long balance = 0;
        if (!read_cash(balance)) return rt::set_status("Couldn't read your money right now.");
        cash = {};
        cash.active = true;
        cash.remaining = amount;
        rt::set_status("Adding $" + std::to_string(amount) + "...");
    });
}

const Weapon* weapon_list(std::size_t& count) {
    count = std::size(kWeapons);
    return kWeapons;
}

void give_weapon(const Weapon& weapon, int ammo) {
    rt::post([weapon, ammo] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        if (!call<bool>(native::IS_WEAPON_VALID, weapon.key)) return rt::set_status(std::string(weapon.name) + " isn't in this game build.");
        const bool had = owns(ped, weapon.key);
        if (!submit_weapon(ped, weapon.key, ammo)) return rt::set_status("The game refused " + std::string(weapon.name) + ".");
        rt::set_status(had ? std::string("Requested ") + std::to_string(ammo) + " more ammo for the " + weapon.name + "."
                           : std::string("Gave you the ") + weapon.name + ".");
    });
}

void give_all_weapons(int ammo) {
    rt::post([ammo] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        weapon_queue.assign(std::begin(kWeapons), std::end(kWeapons));
        weapon_queue_ped = ped;
        weapon_queue_ammo = ammo;
        weapon_queue_given = 0;
        rt::set_status("Giving every weapon...");
    });
}

void equip_weapon(const Weapon& weapon) {
    rt::post([weapon] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        if (!owns(ped, weapon.key)) return rt::set_status(std::string("You don't have the ") + weapon.name + " yet. Give it first.");
        call(native::SET_CURRENT_PED_WEAPON, ped, weapon.key, true, std::int32_t{0}, false, false, std::int32_t{4});
        rt::set_status(std::string("Equipped the ") + weapon.name + ".");
    });
}

void refill_ammo() {
    rt::post([] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        rt::set_status(call<bool>(native::REFILL_AMMO_CURRENT, ped) ? "Ammo refilled for the weapon in your hands." : "Hold a weapon first.");
    });
}

void clear_wanted() {
    rt::post([] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        call(native::SET_PLAYER_WANTED_LEVEL, ped, std::int32_t{0});
        const int level = call<std::int32_t>(native::GET_PLAYER_WANTED_LEVEL, ped);
        rt::set_status(level == 0 ? "Wanted level cleared." : "The game kept your wanted level at " + std::to_string(level) + ".");
    });
}

template <class F>
void with_player(F f) {
    rt::post([f] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        f(ped);
    });
}

void clean_character() {
    with_player([](Guid ped) {
        call(native::CLEAR_PED_BLOOD, ped);
        call(native::CLEAR_PED_WETNESS, ped);
        rt::set_status("All cleaned up.");
    });
}

void bring_other_character() {
    with_player([](Guid ped) {
        const Guid other = call<Guid>(native::GET_SECONDARY_PLAYER_PED);
        if (!exists(other) || other == ped) return rt::set_status("The other character isn't loaded right now.");
        const Vec3 p = call<Vec3>(native::GET_ENTITY_COORDS, ped, true), f = call<Vec3>(native::GET_ENTITY_FORWARD, ped);
        if (!finite(p) || !finite(f)) return rt::set_status("Couldn't read your position.");
        call(native::MOVE_ENTITY, other, Vec3{p.x + f.x * 3, p.y + f.y * 3, p.z, 0}, call<float>(native::GET_ENTITY_HEADING, ped) + 3.14159f,
             false, std::int32_t{0}, 0.0f);
        rt::set_status("Brought the other character to you.");
    });
}

void explode_ahead(int type) {
    with_player([type](Guid ped) {
        const Guid e = controlled(ped);
        const Vec3 p = call<Vec3>(native::GET_ENTITY_COORDS, e, true), f = call<Vec3>(native::GET_ENTITY_FORWARD, e);
        if (!finite(p) || !finite(f)) return rt::set_status("Couldn't read your position.");
        call(native::ADD_EXPLOSION, Vec3{p.x + f.x * 12, p.y + f.y * 12, p.z + f.z * 12, 0}, std::int32_t{std::clamp(type, 0, 80)}, 1.0f,
             true, false, 1.0f);
        rt::set_status("Boom.");
    });
}

void set_stats(int character, const int ranks[4]) {
    if (character < 0 || character > 1) return;
    std::array<int, 4> v{};
    for (int i = 0; i < 4; ++i) v[i] = std::clamp(ranks[i], 0, 100);
    rt::post([character, v] {
        // each attribute has a rank (and a second copy at +30) plus two stat entries the save game reads
        constexpr std::uint32_t items[]{0x9DCAFF51, 0xBCE54899, 0x5370CE85, 0x3FCF821A};
        constexpr std::uint32_t scopes[]{0xB3634B85, 0x25350E5C};
        struct StatId {
            std::uint32_t kind, item, scope;
            std::int32_t index;
        };
        for (int a = 0; a < 4; ++a) {
            call(native::STAT_RANK_SET, kCharacters[character], std::int32_t{a}, std::int32_t{v[a]});
            call(native::STAT_RANK_SET, kCharacters[character], std::int32_t{a + 30}, std::int32_t{v[a]});
            for (const std::uint32_t kind : {0xE118B47Eu, 0x87F41B44u}) {
                StatId id{kind, items[a], scopes[character], -1};
                if (!call<bool>(native::STAT_SET_INT, &id, std::int32_t{v[a]}))
                    return rt::set_status(std::string("The game refused ") + kCharacterNames[character] + "'s stats.");
            }
        }
        rt::set_status(std::string(kCharacterNames[character]) + "'s stats updated.");
    });
}

void set_relationship(int points) {
    points = std::clamp(points, 0, 100);
    rt::post([points] {
        const std::uintptr_t o = relationship_object();
        if (!with_relationship_unlocked(o, points, true, [&] { call(native::RELATIONSHIP_SET, std::int32_t{points}, std::uint32_t{0}); }))
            return rt::set_status("Couldn't reach the relationship right now.");
        relation = {points, o, GetTickCount64() + 250};  // the level follows a moment later
        rt::set_status("Setting the relationship...");
    });
}

void set_criminal_record(int character, int level) {
    if (character < 0 || character > 1 || level < 0 || level > 3) return;
    rt::post([character, level] {
        if (records[character].active) return rt::set_status("Still changing that criminal record.");
        const ULONGLONG now = GetTickCount64();
        records[character] = {true, level, 0, false, now, now};
        rt::set_status(std::string("Changing ") + kCharacterNames[character] + "'s criminal record...");
    });
}

// ---------- teleport ----------

void teleport_to_waypoint() {
    rt::post([] {
        if (!call<bool>(native::IS_WAYPOINT_ACTIVE)) return rt::set_status("Set a waypoint on the map first.");
        const Vec3 wp = call<Vec3>(native::GET_WAYPOINT_COORDS);
        if (!finite(wp) || (wp.x == 0 && wp.y == 0)) return rt::set_status("The waypoint position isn't valid.");
        start_teleport(wp, std::nullopt, true);
    });
}

void teleport_to(const Location& where) {
    rt::post([where] { start_teleport(Vec3{where.x, where.y, where.z, 0}, where.heading, false); });
}

void teleport_to_other_character() {
    rt::post([] {
        const Guid other = call<Guid>(native::GET_SECONDARY_PLAYER_PED);
        if (!exists(other)) return rt::set_status("The other character isn't loaded right now.");
        const Vec3 at = call<Vec3>(native::GET_ENTITY_COORDS, other, true);
        if (!finite(at) || at.z > 2000) return rt::set_status("Couldn't read where the other character is.");
        start_teleport(Vec3{at.x + 1.5f, at.y, at.z, 0}, std::nullopt, false);
    });
}

void teleport_forward(float metres) {
    rt::post([metres] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        const Guid e = controlled(ped);
        const Vec3 p = call<Vec3>(native::GET_ENTITY_COORDS, e, true), f = call<Vec3>(native::GET_ENTITY_FORWARD, e);
        if (!finite(p) || !finite(f)) return rt::set_status("Couldn't read your position.");
        start_teleport(Vec3{p.x + f.x * metres, p.y + f.y * metres, p.z + 2, 0}, std::nullopt, true);
    });
}

void teleport_up(float metres) {
    rt::post([metres] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        const Guid e = controlled(ped);
        const Vec3 p = call<Vec3>(native::GET_ENTITY_COORDS, e, true);
        if (!finite(p)) return rt::set_status("Couldn't read your position.");
        call(native::MOVE_ENTITY, e, Vec3{p.x, p.y, std::min(p.z + metres, 2000.0f), 0}, call<float>(native::GET_ENTITY_HEADING, e), false,
             std::int32_t{0}, 0.0f);
        rt::set_status("Up you go.");
    });
}

std::vector<Location> locations() {
    std::lock_guard lock(g_locations_mutex);
    load_locations();
    return g_locations;
}

void save_current_location(const std::string& name) {
    rt::post([name] {
        const Guid ped = player();
        if (!exists(ped)) return rt::set_status("Your character isn't loaded.");
        const Guid e = controlled(ped);
        const Vec3 p = call<Vec3>(native::GET_ENTITY_COORDS, e, true);
        const float h = call<float>(native::GET_ENTITY_HEADING, e);
        if (!finite(p)) return rt::set_status("Couldn't read your position.");
        {
            std::lock_guard lock(g_locations_mutex);
            load_locations();
            const auto same = std::find_if(g_locations.begin(), g_locations.end(), [&](const Location& l) { return l.name == name; });
            const Location l{name, p.x, p.y, p.z, std::isfinite(h) ? h : 0.0f};
            if (same != g_locations.end()) *same = l;
            else g_locations.push_back(l);
            store_locations();
        }
        rt::set_status("Saved location \"" + name + "\".");
    });
}

void delete_location(std::size_t index) {
    std::lock_guard lock(g_locations_mutex);
    load_locations();
    if (index >= g_locations.size()) return;
    g_locations.erase(g_locations.begin() + static_cast<std::ptrdiff_t>(index));
    store_locations();
}

// ---------- vehicles ----------

const VehicleModel* vehicle_models(std::size_t& count) {
    count = std::size(kVehicles);
    return kVehicles;
}

void spawn_vehicle(const VehicleModel& model) {
    rt::post([model] {
        if (spawn.active) return rt::set_status("Still spawning the previous vehicle.");
        if (!call<bool>(native::IS_MODEL_VALID, model.key) || !call<bool>(native::IS_MODEL_A_VEHICLE, model.key))
            return rt::set_status(std::string(model.name) + " isn't a valid vehicle in this build.");
        spawn = {};
        spawn.active = true;
        spawn.model = model;
        spawn.started = GetTickCount64();
        call(native::REQUEST_MODEL, model.key);
        rt::set_status(std::string("Loading the ") + model.name + "...");
    });
}

template <class F>
void with_vehicle(F f) {
    rt::post([f] {
        const Guid ped = player();
        const Guid car = exists(ped) ? vehicle_of(ped) : Guid{};
        if (!exists(car)) return rt::set_status("Get in a vehicle first.");
        f(car);
    });
}

void repair_vehicle() {
    with_vehicle([](Guid car) {
        call(native::SET_VEHICLE_FIXED, car);
        rt::set_status("Vehicle repaired.");
    });
}

void flip_vehicle() {
    with_vehicle([](Guid car) {
        const bool ok = call<bool>(native::SET_VEHICLE_ON_GROUND, car, true, std::int32_t{0}, false);
        rt::set_status(ok ? "Vehicle flipped upright." : "Couldn't flip the vehicle here.");
    });
}

void boost_vehicle(float speed) {
    with_vehicle([speed](Guid car) {
        call(native::SET_VEHICLE_FORWARD_SPEED, car, speed, false);
        rt::set_status("Boost!");
    });
}

void vehicle_doors(bool open) {
    with_vehicle([open](Guid car) {
        if (open)
            for (std::int32_t door = 0; door < 6; ++door) call(native::SET_VEHICLE_DOOR_OPEN, car, door, false, true);
        else
            call(native::SET_VEHICLE_DOORS_SHUT, car, true);
        rt::set_status(open ? "Doors open." : "Doors shut.");
    });
}

void vehicle_lights(int mode) {
    with_vehicle([mode](Guid car) {
        call(native::SET_VEHICLE_LIGHTS, car, std::int32_t{mode});
        rt::set_status(mode == 1 ? "Lights off." : mode == 2 ? "Lights on." : "Lights back to normal.");
    });
}

void vehicle_alarm(bool on) {
    with_vehicle([on](Guid car) {
        call(native::SET_VEHICLE_ALARM, car, on);
        rt::set_status(on ? "Alarm on." : "Alarm off.");
    });
}

void vehicle_dirt(float level) {
    with_vehicle([level](Guid car) {
        call(native::SET_VEHICLE_DIRT, car, std::clamp(level, 0.0f, 1.0f));
        rt::set_status(level > 0 ? "Vehicle dirtied." : "Vehicle cleaned.");
    });
}

// ---------- world ----------

void set_time(int hour, int minute) {
    rt::post([hour, minute] {
        call(native::SET_CLOCK_TIME, std::int32_t{hour}, std::int32_t{minute}, std::int32_t{0}, false);
        char text[64];
        std::snprintf(text, sizeof(text), "Time set to %02d:%02d.", hour, minute);
        rt::set_status(text);
    });
}

void set_clock_paused(bool paused) {
    rt::post([paused] {
        call(native::PAUSE_CLOCK, paused);
        rt::set_status(paused ? "Clock frozen." : "Clock running again.");
    });
}

std::vector<std::uint32_t> weather_types() {
    std::vector<std::uint32_t> out;
    const auto base = rt::game_base();
    std::uint32_t count = 0;
    std::uintptr_t table = 0;
    if (!base || !rt::read_memory(base + game_rva::WEATHER_COUNT, &count, 4) || count == 0 || count > 256 ||
        !rt::read_memory(base + game_rva::WEATHER_TABLE, &table, 8) || !table)
        return out;
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint32_t hash = 0;
        if (!rt::read_memory(table + i * 0x38, &hash, 4)) break;
        if (hash && std::find(out.begin(), out.end(), hash) == out.end()) out.push_back(hash);
    }
    return out;
}

std::string weather_name(std::uint32_t hash) {
    static const char* known[] = {
        "Extra Sunny", "Clear", "Sunny", "Clouds", "Cloudy", "Overcast", "Rain", "Drizzle", "Light Rain", "Heavy Rain",
        "Thunder", "Thunderstorm", "Storm", "Tropical Storm", "Hurricane", "Fog", "Foggy", "Misty", "Smog", "Haze",
        "Snow", "Snow Light", "Blizzard", "Xmas", "Halloween", "Neutral", "Clearing", "Humid", "Heatwave", "Sandstorm",
        "Hail", "Overcast Dark", "Shower", "Showers",
    };
    for (const char* name : known) {
        std::string key;
        for (const char* c = name; *c; ++c)
            if (*c != ' ') key += *c;
        std::string underscored;
        for (const char* c = name; *c; ++c) underscored += (*c == ' ') ? '_' : *c;
        if (joaat(key.c_str()) == hash || joaat(underscored.c_str()) == hash) return name;
    }
    return {};  // no known name: the menu leaves it out
}

std::uint32_t g_last_weather{};  // script thread

void set_weather(std::uint32_t hash) {
    rt::post([hash] {
        g_last_weather = hash;
        call(native::SET_WEATHER_NOW, hash, hash, 0.0f, true);
        rt::set_status("Weather set to " + weather_name(hash) + ".");
    });
}

void reset_weather() {
    rt::post([] {
        call(native::CLEAR_OVERRIDE_WEATHER);
        // unfreeze: same weather, but the game's normal cycle may change it again
        if (g_last_weather) call(native::SET_WEATHER_NOW, g_last_weather, g_last_weather, 0.0f, false);
        rt::set_status("Weather back to normal.");
    });
}

void shutdown() {
    god_mode = never_wanted = infinite_stamina = invisible = noclip = vehicle_god = false;
    super_jump = infinite_ammo = no_reload = blackout = teleport_gun = gravity_gun = false;
    no_ragdoll = auto_heal = no_gravity = police_ignore = everyone_ignore = false;
    nitro = bulletproof_tyres = infinite_fuel = auto_repair = auto_flip = handbrake = burnout = car_invisible = car_no_gravity = false;
    move_rate = time_scale = traffic_density = ped_density = engine_power = 1.0f;
    top_speed = 0.0f;
    rt::post([] {
        enter.active = cash.active = false;
        weapon_queue.clear();
        if (tp.active) end_teleport("Teleport stopped.");
        if (spawn.active) end_spawn("Spawn stopped.");
        release_noclip();
        const Guid ped = player();
        apply_switches(ped, exists(ped));  // puts everything the switches changed back
        held_step(ped, exists(ped));
        relation.points = -1;
        records[0].active = records[1].active = false;
        extras_step(ped, exists(ped));
        guns_step(ped, exists(ped));
    });
}

}  // namespace features
