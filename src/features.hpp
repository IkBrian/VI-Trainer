#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace features {

// switches: the menu flips them, the script-thread tick applies them
extern std::atomic<bool> god_mode, never_wanted, infinite_stamina, invisible, noclip, vehicle_god;
extern std::atomic<bool> super_jump, infinite_ammo, no_reload, auto_enter, blackout;
extern std::atomic<bool> teleport_gun, gravity_gun;
extern std::atomic<float> launch_speed;   // gravity gun: how hard a grabbed thing is thrown (m/s)
extern std::atomic<bool> no_ragdoll, auto_heal, no_gravity, police_ignore, everyone_ignore;
extern std::atomic<bool> nitro, bulletproof_tyres, infinite_fuel, auto_repair, auto_flip, handbrake, burnout, car_invisible,
    car_no_gravity;
extern std::atomic<float> engine_power;  // 1 = stock
extern std::atomic<float> top_speed;     // m/s, 0 = stock
extern std::atomic<float> move_rate;       // fast run: 1 = normal
extern std::atomic<float> time_scale;      // game speed: 1 = normal
extern std::atomic<float> traffic_density, ped_density;  // 1 = normal, 0 = none
extern std::atomic<float> noclip_speed;    // metres per second (Shift = 3x)
extern std::atomic<bool> keys_to_game;     // set by the menu: game focused and menu hidden, so WASD is for noclip

// what the menu shows, refreshed by the tick a few times a second
struct Snapshot {
    bool in_game{};
    int health{}, max_health{}, wanted{};
    bool in_vehicle{};
    float x{}, y{}, z{};
    int hour{}, minute{};
    long long cash{-1};  // -1 = unknown
};
Snapshot snapshot();

// player
void heal();
void refill_armour();
void clear_wanted();
void give_cash(long long amount);  // added in steps of up to 100,000, each confirmed by the balance
void clean_character();
void bring_other_character();
void explode_ahead(int type);  // 0-80
// character progress: character 0 = Lucia, 1 = Jason
void set_stats(int character, const int ranks[4]);  // max health, stamina, melee stamina, focus ranks 0-100
void set_relationship(int points);                  // 0-100
void set_criminal_record(int character, int level); // 0 clean - 3 high

// weapons
struct Weapon {
    std::uint32_t key;
    const char* name;
    const char* category;
};
const Weapon* weapon_list(std::size_t& count);
void give_weapon(const Weapon& weapon, int ammo);
void give_all_weapons(int ammo);
void equip_weapon(const Weapon& weapon);
void refill_ammo();

// teleport
void teleport_to_waypoint();
struct Location {
    std::string name;
    float x{}, y{}, z{}, heading{};
};
std::vector<Location> locations();
void save_current_location(const std::string& name);
void delete_location(std::size_t index);
void teleport_to(const Location& where);
void teleport_to_other_character();
void teleport_forward(float metres);
void teleport_up(float metres);

// vehicles
struct VehicleModel {
    std::uint64_t key;
    const char* name;
    const char* model;
};
const VehicleModel* vehicle_models(std::size_t& count);
void spawn_vehicle(const VehicleModel& model);
void repair_vehicle();
void flip_vehicle();
void boost_vehicle(float speed);
void vehicle_doors(bool open);
void vehicle_lights(int mode);  // 0 normal, 1 off, 2 on
void vehicle_alarm(bool on);
void vehicle_dirt(float level); // 0 clean - 1 dirty

// world
void set_time(int hour, int minute);
void set_clock_paused(bool paused);
std::vector<std::uint32_t> weather_types();  // from the game's weather table
std::string weather_name(std::uint32_t hash);  // "" if the name isn't known
void set_weather(std::uint32_t hash);
void reset_weather();

void tick();      // runs on the script thread after every script update
void shutdown();  // switch everything off in the game (call before unhooking)

}  // namespace features
