// Native hashes and code addresses for GTA VI Scarlett 1.0.2.1, from oakboat/gta6master's published
// analysis of this build. Comments give the argument layout as passed to rt::call.
#pragma once
#include <cstdint>

namespace native {
// player / entities
constexpr std::uint64_t PLAYER_PED_ID = 0x2DFE46C8D8A0DAA1;           // (int 0) -> Guid
constexpr std::uint64_t DOES_ENTITY_EXIST = 0xD1F0E9882BD42914;       // (Guid) -> bool
constexpr std::uint64_t SET_ENTITY_INVINCIBLE = 0x3BD903475A3C78C9;   // (Guid, bool)
constexpr std::uint64_t SET_ENTITY_CAN_BE_DAMAGED = 0x46F179E0F2F92ADD;  // (Guid, bool)
constexpr std::uint64_t SET_ENTITY_VISIBLE = 0x37B27ED0E86B4B03;      // (Guid, bool)
constexpr std::uint64_t FREEZE_ENTITY = 0x294E68AB82610485;           // (Guid, bool)
constexpr std::uint64_t SET_ENTITY_COLLISION = 0xF6BAC47309907DF6;    // (Guid, bool, false, false)
constexpr std::uint64_t SET_ENTITY_VELOCITY = 0x91692E90E3664484;     // (Guid, Vec3)
constexpr std::uint64_t GET_ENTITY_HEALTH = 0x158C3F087DC97878;       // (Guid) -> int
constexpr std::uint64_t GET_ENTITY_MAX_HEALTH = 0x92E8F3C3EA28A89F;   // (Guid, false) -> int
constexpr std::uint64_t SET_ENTITY_HEALTH = 0x742054EA53D89812;       // (Guid, int, Guid{}, false, int 0)
constexpr std::uint64_t GET_ARMOUR_MAX = 0x9B2B5774602469A3;          // (Guid, int part) -> float
constexpr std::uint64_t SET_ARMOUR = 0xC3357AF4A6E5DEC9;              // (Guid, float, int part)
constexpr std::uint64_t GET_MAX_STAMINA = 0x49EC11AA34BD501D;         // (Guid) -> float
constexpr std::uint64_t RESTORE_STAMINA = 0x76405DE098A97F2F;         // (Guid, float)
constexpr std::uint64_t GET_ENTITY_COORDS = 0x6C660BB25792A0F9;       // (Guid, true) -> Vec3
constexpr std::uint64_t GET_ENTITY_HEADING = 0x91D0AAF83DCF226A;      // (Guid) -> float (radians)
constexpr std::uint64_t GET_ENTITY_FORWARD = 0xA44F6468DBED263F;      // (Guid) -> Vec3
constexpr std::uint64_t MOVE_ENTITY = 0xA3DF0FC3F6E71CA9;             // (Guid, Vec3, float heading, false, int 0, 0.0f)
constexpr std::uint64_t GET_CAM_ROTATION = 0xA7D6A859FDAD2D4A;        // (int 2) -> Vec3 radians (x pitch, z yaw)

// wanted level
constexpr std::uint64_t GET_PLAYER_WANTED_LEVEL = 0xF6740262543ACD06; // (Guid) -> int
constexpr std::uint64_t SET_PLAYER_WANTED_LEVEL = 0x88C97E5E37D82C5F; // (Guid, int)
constexpr std::uint64_t SET_MAX_WANTED_LEVEL = 0x11DC91E6D75B42D3;    // (int)
constexpr std::uint64_t GET_MAX_WANTED_LEVEL = 0x1D4867B52FB3052E;    // () -> int

// teleport / streaming
constexpr std::uint64_t IS_WAYPOINT_ACTIVE = 0x3954A11BDFD4E440;      // () -> bool
constexpr std::uint64_t GET_WAYPOINT_COORDS = 0x3C0878C4D64CF2F8;     // () -> Vec3
constexpr std::uint64_t SET_FOCUS_POS = 0x99BABF1DDA091077;           // (Vec3, Vec3{}) streaming centre
constexpr std::uint64_t CLEAR_FOCUS = 0x1B6C104179335083;             // ()
constexpr std::uint64_t REQUEST_COLLISION_AT = 0xAF2E76B07C5728E9;    // (Vec3)
constexpr std::uint64_t IS_COLLISION_LOADED_AT = 0xEC63BA54940423B9;  // (Vec3) -> bool
constexpr std::uint64_t GET_GROUND_Z = 0x9CE61954D5D63565;            // (Vec3, float*, Vec3*) -> bool

// vehicles
constexpr std::uint64_t GET_VEHICLE_PED_IS_IN = 0xE5D157829F6B52FE;   // (Guid, false) -> Guid
constexpr std::uint64_t SET_VEHICLE_FIXED = 0x562E51A9867EED7D;       // (Guid)
constexpr std::uint64_t SET_VEHICLE_FORWARD_SPEED = 0x60ED09180606D50B;  // (Guid, float m/s, false)
constexpr std::uint64_t SET_VEHICLE_ON_GROUND = 0xFE1F80AD8D9CCCDA;   // (Guid, true, int 0, false) -> bool
constexpr std::uint64_t IS_MODEL_VALID = 0xF848F103C6D37271;          // (uint64 model) -> bool
constexpr std::uint64_t IS_MODEL_A_VEHICLE = 0xD21824F5CAB09D98;      // (uint64 model) -> bool
constexpr std::uint64_t REQUEST_MODEL = 0x9DB903CF05D701C5;           // (uint64 model)
constexpr std::uint64_t HAS_MODEL_LOADED = 0x622A2E49ED7C4747;        // (uint64 model) -> bool
constexpr std::uint64_t RELEASE_MODEL = 0xD742B065B5269106;           // (uint64 model)

// world
constexpr std::uint64_t GET_CLOCK_HOURS = 0x3D4E6E6637D30DF7;         // () -> int
constexpr std::uint64_t GET_CLOCK_MINUTES = 0x47DC2440B1E9DDCE;       // () -> int
constexpr std::uint64_t SET_CLOCK_TIME = 0x04D21127C5AD3A60;          // (int h, int m, int s, false)
constexpr std::uint64_t PAUSE_CLOCK = 0x6D40C881B2E5A6F3;             // (bool)
constexpr std::uint64_t SET_WEATHER_NOW = 0x5E2192A205C1C357;         // (uint32 prev, uint32 next, float blend, bool freeze)
constexpr std::uint64_t CLEAR_OVERRIDE_WEATHER = 0x9001C33C7F5C670E;  // ()
constexpr std::uint64_t SET_TIME_SCALE = 0xAF7AB7A9697D509F;          // (float 0..1)
constexpr std::uint64_t SET_VEHICLE_DENSITY = 0x03D84ECC9F9C8B14;     // (float) every frame
constexpr std::uint64_t SET_RANDOM_VEHICLE_DENSITY = 0x6F1E15F3E06E2BBB;  // (float) every frame
constexpr std::uint64_t SET_PARKED_VEHICLE_DENSITY = 0xC729E2B501205689;  // (float) every frame
constexpr std::uint64_t SET_PED_DENSITY = 0x20E10293D13ADD21;         // (float) every frame
constexpr std::uint64_t SET_SCENARIO_PED_DENSITY = 0x5E3FC76785AA9EBC;  // (float) every frame
constexpr std::uint64_t SET_AMBIENT_PED_DENSITY = 0x1DF591DA54F2AAC0;  // (float) every frame
constexpr std::uint64_t DISABLE_FAR_LIGHTS = 0x953D811632D7B1D0;      // (bool) distant artificial lights off

// player extras
constexpr std::uint64_t GET_SECONDARY_PLAYER_PED = 0xDA47D31E9BE29968;  // () -> Guid (the other protagonist)
constexpr std::uint64_t SET_PED_MOVE_RATE = 0x5AF5C62EF7A407F0;       // (Guid, float) 1 = normal
constexpr std::uint64_t GET_ENTITY_SPEED_VECTOR = 0x95BE623A0D24F67E; // (Guid, bool relative) -> Vec3

// weapons
constexpr std::uint64_t IS_WEAPON_VALID = 0xA30CCB4C6C838EE9;         // (u32 weapon) -> bool
constexpr std::uint64_t HAS_PED_GOT_WEAPON = 0x770BD74372134FD0;      // (Guid, u32 weapon, int 0, false) -> bool
constexpr std::uint64_t GET_CURRENT_PED_WEAPON = 0x465FE2ABC5781BB4;  // (Guid, u32* out, int 0, false) -> bool
constexpr std::uint64_t SET_CURRENT_PED_WEAPON = 0xAB6883F352096D4D;  // (Guid, u32, true, int 0, false, false, int 4)
constexpr std::uint64_t REFILL_AMMO_CURRENT = 0x543FAA0BF5D54848;     // (Guid) -> bool
constexpr std::uint64_t GET_MAX_AMMO_IN_CLIP = 0x15769D055C723003;    // (Guid, u32 weapon) -> int
constexpr std::uint64_t SET_AMMO_IN_CLIP = 0x29A34B68232D56CB;        // (Guid, u32 weapon, int) -> bool
constexpr std::uint64_t SET_INFINITE_AMMO = 0x494358BE0455E1F9;       // (Guid, bool)
constexpr std::uint64_t SET_INFINITE_AMMO_ALT = 0xB97496400434A90C;   // (Guid, bool) the PC reference menu's infinite ammo

// aiming: the game's ray test (asynchronous: start it, then poll the result for a few frames)
constexpr std::uint64_t IS_PED_SHOOTING = 0x32F80E5ECB9E97D7;         // (Guid) -> bool
constexpr std::uint64_t START_SHAPE_TEST = 0x5CE1AA79C886F927;        // (Vec3 from, Vec3 to, int flags 31, Guid ignore, int 0) -> int handle
constexpr std::uint64_t GET_SHAPE_TEST_RESULT = 0xAEF704E212175383;   // (int handle, int* hit, Vec3* end, Vec3* normal, Guid* entity, false) -> int (2 = ready)
constexpr std::uint64_t IS_ENTITY_A_PED = 0xD225B15A307E896E;         // (Guid) -> bool
constexpr std::uint64_t APPLY_FORCE_TO_ENTITY = 0xCCC0F63B0EA170A2;   // (Guid, int type, Vec3 force, Vec3 offset, int bone, bool rel, bool, bool mass, int 0, bool clamp)

// entering vehicles
constexpr std::uint64_t SET_PED_INTO_VEHICLE = 0xEE3A097B6582F6EB;    // (Guid ped, Guid vehicle, int seat -1 = driver)
constexpr std::uint64_t SET_VEHICLE_DOORS_LOCKED = 0xF8A2AA2669087595;  // (Guid, int 1 = unlocked)

// player: body, police, progress
constexpr std::uint64_t GET_PLAYER_INDEX = 0x26A8372BB81C7A4F;        // () -> int
constexpr std::uint64_t SET_HEALTH_RECHARGE = 0x14308F2177663DBB;     // (int player, float multiplier)
constexpr std::uint64_t SET_PED_CAN_RAGDOLL = 0xA95AB1D54ED7C88F;     // (Guid, bool)
constexpr std::uint64_t SET_PED_GRAVITY = 0x495269F5600BB849;         // (Guid, bool)
constexpr std::uint64_t SET_POLICE_IGNORE = 0x3CDC5451252F7504;       // (Guid, bool)
constexpr std::uint64_t SET_EVERYONE_IGNORE = 0x76DA47ADCB9CF589;     // (Guid, bool)
constexpr std::uint64_t CLEAR_PED_BLOOD = 0x5A5BA7E8701DD98A;         // (Guid)
constexpr std::uint64_t CLEAR_PED_WETNESS = 0x255BC181638DF889;       // (Guid)
constexpr std::uint64_t ADD_EXPLOSION = 0x6256DACF8290A709;           // (Vec3, int type 0-80, 1.0f, true, false, 1.0f)
constexpr std::uint64_t STAT_RANK_SET = 0xC9441974E6FA0BD7;           // (u32 character, int attribute, int rank 0-100)
constexpr std::uint64_t STAT_SET_INT = 0x6A19A1115B220A20;            // (StatId*, int) -> bool
constexpr std::uint64_t RELATIONSHIP_SET = 0xE511D254B392363D;        // (int points, u32 0)
constexpr std::uint64_t RELATIONSHIP_GRADE = 0x3F29BC097139E9E0;      // (int grade 0-3)
constexpr std::uint64_t RELATIONSHIP_GET = 0x90E741FD01D39097;        // () -> float points
constexpr std::uint64_t CRIMINAL_SCORE = 0x4FA3A918D3A62600;          // (u32 character, float score)
constexpr std::uint64_t CRIMINAL_LEVEL = 0x6FD083FFCF8D1155;          // (u32 character) -> int (2, 4, 5, 7)
constexpr std::uint64_t CRIMINAL_STATE = 0x8E7E5529D775CC9F;          // (u32 character) -> int
constexpr std::uint64_t CRIMINAL_RESET = 0xB99BA0E3611EFFBB;          // (u32 character, int 0)
constexpr std::uint64_t CRIMINAL_EVENT = 0x708516B9C4A33070;          // (u32 character, u32 action, Vec3{})

// vehicle extras
constexpr std::uint64_t SET_TYRES_CAN_BURST = 0xCAEF901A142F5B16;     // (Guid, bool)
constexpr std::uint64_t SET_VEHICLE_FUEL = 0x27AF2B2CB362AC7B;        // (Guid, float 0-1)
constexpr std::uint64_t GET_VEHICLE_BODY_HEALTH = 0x81CC3E91BDEEC47A; // (Guid) -> float 0-1
constexpr std::uint64_t IS_ENTITY_UPSIDE_DOWN = 0xBE5526B5EF621C25;   // (Guid) -> bool
constexpr std::uint64_t SET_VEHICLE_GRAVITY = 0x588ADBCC60B33179;     // (Guid, bool)
constexpr std::uint64_t SET_VEHICLE_POWER = 0xAD41E5E73182066B;       // (Guid, float 1 = stock)
constexpr std::uint64_t SET_VEHICLE_MAX_SPEED = 0xD264EE6C33562751;   // (Guid, float m/s)
constexpr std::uint64_t SET_VEHICLE_DOOR_OPEN = 0x5B98DBEDAAF31C6D;   // (Guid, int door, false, true)
constexpr std::uint64_t SET_VEHICLE_DOORS_SHUT = 0xA4EE0DA55B00329B;  // (Guid, true)
constexpr std::uint64_t SET_VEHICLE_LIGHTS = 0x6AD351829D60F5F1;      // (Guid, int 0 normal, 1 off, 2 on)
constexpr std::uint64_t SET_VEHICLE_ALARM = 0xAF1B44ADE11A2AB3;       // (Guid, bool)
constexpr std::uint64_t SET_VEHICLE_HANDBRAKE = 0x3B1668EF6E41AE51;   // (Guid, bool)
constexpr std::uint64_t SET_VEHICLE_BURNOUT = 0x59D3075D3CDA5945;     // (Guid, bool)
constexpr std::uint64_t SET_VEHICLE_DIRT = 0x116EA2F58A73CB9F;        // (Guid, float 0 clean - 1 dirty)
constexpr std::uint64_t VEHICLE_PART_ADD = 0xF8D9720AB9633C40;        // (Guid, u32 part)
constexpr std::uint64_t VEHICLE_PART_REMOVE = 0xBAF45734DD937C4E;     // (Guid, u32 part)
constexpr std::uint64_t SET_NITRO_FILL = 0xF8608BD96BB7A1E7;          // (Guid, float 0-1)

constexpr std::uint64_t kAll[] = {
    PLAYER_PED_ID, DOES_ENTITY_EXIST, SET_ENTITY_INVINCIBLE, SET_ENTITY_CAN_BE_DAMAGED, SET_ENTITY_VISIBLE,
    FREEZE_ENTITY, SET_ENTITY_COLLISION, SET_ENTITY_VELOCITY, GET_ENTITY_HEALTH, GET_ENTITY_MAX_HEALTH,
    SET_ENTITY_HEALTH, GET_ARMOUR_MAX, SET_ARMOUR, GET_MAX_STAMINA, RESTORE_STAMINA, GET_ENTITY_COORDS,
    GET_ENTITY_HEADING, GET_ENTITY_FORWARD, MOVE_ENTITY, GET_CAM_ROTATION, GET_PLAYER_WANTED_LEVEL,
    SET_PLAYER_WANTED_LEVEL, SET_MAX_WANTED_LEVEL, GET_MAX_WANTED_LEVEL, IS_WAYPOINT_ACTIVE, GET_WAYPOINT_COORDS,
    SET_FOCUS_POS, CLEAR_FOCUS, REQUEST_COLLISION_AT, IS_COLLISION_LOADED_AT, GET_GROUND_Z, GET_VEHICLE_PED_IS_IN,
    SET_VEHICLE_FIXED, SET_VEHICLE_FORWARD_SPEED, SET_VEHICLE_ON_GROUND, IS_MODEL_VALID, IS_MODEL_A_VEHICLE,
    REQUEST_MODEL, HAS_MODEL_LOADED, RELEASE_MODEL, GET_CLOCK_HOURS, GET_CLOCK_MINUTES, SET_CLOCK_TIME, PAUSE_CLOCK,
    SET_WEATHER_NOW, CLEAR_OVERRIDE_WEATHER, SET_TIME_SCALE, SET_VEHICLE_DENSITY, SET_RANDOM_VEHICLE_DENSITY,
    SET_PARKED_VEHICLE_DENSITY, SET_PED_DENSITY, SET_SCENARIO_PED_DENSITY, SET_AMBIENT_PED_DENSITY, DISABLE_FAR_LIGHTS,
    GET_SECONDARY_PLAYER_PED, SET_PED_MOVE_RATE, GET_ENTITY_SPEED_VECTOR, IS_WEAPON_VALID, HAS_PED_GOT_WEAPON,
    GET_CURRENT_PED_WEAPON, SET_CURRENT_PED_WEAPON, REFILL_AMMO_CURRENT, GET_MAX_AMMO_IN_CLIP, SET_AMMO_IN_CLIP,
    SET_INFINITE_AMMO, SET_INFINITE_AMMO_ALT, SET_PED_INTO_VEHICLE, SET_VEHICLE_DOORS_LOCKED, IS_PED_SHOOTING,
    START_SHAPE_TEST, GET_SHAPE_TEST_RESULT, IS_ENTITY_A_PED, GET_PLAYER_INDEX, SET_HEALTH_RECHARGE, SET_PED_CAN_RAGDOLL,
    SET_PED_GRAVITY, SET_POLICE_IGNORE, SET_EVERYONE_IGNORE, CLEAR_PED_BLOOD, CLEAR_PED_WETNESS, ADD_EXPLOSION, STAT_RANK_SET,
    STAT_SET_INT, RELATIONSHIP_SET, RELATIONSHIP_GRADE, RELATIONSHIP_GET, CRIMINAL_SCORE, CRIMINAL_LEVEL, CRIMINAL_STATE,
    CRIMINAL_RESET, CRIMINAL_EVENT, SET_TYRES_CAN_BURST, SET_VEHICLE_FUEL, GET_VEHICLE_BODY_HEALTH, IS_ENTITY_UPSIDE_DOWN,
    SET_VEHICLE_GRAVITY, SET_VEHICLE_POWER, SET_VEHICLE_MAX_SPEED, SET_VEHICLE_DOOR_OPEN, SET_VEHICLE_DOORS_SHUT,
    SET_VEHICLE_LIGHTS, SET_VEHICLE_ALARM, SET_VEHICLE_HANDBRAKE, SET_VEHICLE_BURNOUT, SET_VEHICLE_DIRT, VEHICLE_PART_ADD,
    VEHICLE_PART_REMOVE, SET_NITRO_FILL, APPLY_FORCE_TO_ENTITY,
};
}  // namespace native

// Code and data inside the game image (offsets from its base).
namespace game_rva {
constexpr std::uintptr_t CREATE_VEHICLE = 0x04ABE250;  // u32 (request*, callbacks[0x60]*, int* status); status 5 = queued
constexpr std::uintptr_t WEATHER_COUNT = 0x0AB45E80;   // u32 number of weather types
constexpr std::uintptr_t WEATHER_TABLE = 0x0AB45EB8;   // pointer to entries of 0x38 bytes, first u32 = name hash
// weapons: resolve the ped, get its inventory, submit a 0x90-byte request (weapon +0x64, reason +0x70, ammo +0x74)
constexpr std::uintptr_t RESOLVE_PED = 0x0526E340;      // void* (const Guid*); entity id u32 at +0x9C
constexpr std::uintptr_t PED_INVENTORY = 0x004DD470;    // void* (u32 entity id)
constexpr std::uintptr_t SUBMIT_WEAPON = 0x02EE4C60;    // void (inventory + 0x190, u32* transaction, request*, callbacks[13]*)
constexpr std::uintptr_t INVALID_TRANSACTION = 0x0AB3CD80;  // u32: transaction id meaning "refused"
// cash: a reward transaction of type 0xBC9403C8 with one {0x64C35A35, float amount, 0} entry
constexpr std::uintptr_t CASH_OWNER = 0x02EDE700;       // void* ()
constexpr std::uintptr_t CASH_BALANCE = 0x00B1EF00;     // int64 (owner, 0x7C407083, 0x96F2DE61)
constexpr std::uintptr_t CASH_GRANT = 0x01BDFAB0;       // void (owner, u32* transaction, request[0x40]*, u8 2)
constexpr std::uintptr_t CASH_REQUEST_VTABLE = 0x0670ED20;
// vehicle pool, to find the vehicle we just spawned
constexpr std::uintptr_t VEHICLE_POOL = 0x0ABBE8C8;     // pointer to {storage, u32 stride 0x100, u32 capacity, ..., +0x28 slot states, +0x30 mask}
constexpr std::uintptr_t ENTITY_TO_GUID = 0x002A6520;   // void (entity*, Guid* out, int 2)
constexpr std::uintptr_t VEHICLE_PART = 0x01244DC0;     // void (u32* part out, u32 entity id, u32 category)
// relationship object: points cap +0x188, floor +0x18C, "locked" byte +0x191 (the setters refuse while locked)
constexpr std::uintptr_t RELATIONSHIP = 0x0A94B7A8;     // pointer
}  // namespace game_rva
