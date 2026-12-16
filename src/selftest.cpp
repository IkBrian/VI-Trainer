// Offline check against game_scarlett_master.exe on disk: the build matches, the native stubs are found,
// every native the trainer uses exists, and the hook site is unique and has the expected prologue.
// Usage: selftest.exe "C:\path\to\game_scarlett_master.exe"
#include <Windows.h>

#include <cstdio>
#include <string>

#include "natives.hpp"
#include "runtime.hpp"

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) {
        std::printf("usage: selftest <game_scarlett_master.exe>\n");
        return 2;
    }
    // mapped as an image (sections at their RVAs) without running or resolving anything
    const HMODULE h = LoadLibraryExW(argv[1], nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!h) {
        std::printf("FAIL: couldn't map the exe (error %lu)\n", GetLastError());
        return 1;
    }
    const auto base = reinterpret_cast<std::uintptr_t>(h) & ~static_cast<std::uintptr_t>(3);
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
        failures += ok ? 0 : 1;
    };

    check(rt::image_matches(base), "PE header is Scarlett 1.0.2.1");
    rt::Image img;
    check(rt::read_sections(base, img), ".text and .pdata found");
    const auto count = rt::collect_handlers(img);
    std::printf("      %zu native handlers\n", count);
    check(count > 5000, "native handlers collected");
    for (const auto hash : native::kAll) {
        if (!rt::has_native(hash)) {
            std::printf("FAIL: native 0x%016llX missing\n", static_cast<unsigned long long>(hash));
            ++failures;
        }
    }
    check(true, "all trainer natives checked");
    std::string error;
    const auto update = rt::find_update_function(img, error);
    check(update != 0, update ? "script-update function is unique" : error.c_str());
    if (update) std::printf("      at RVA 0x%llX\n", static_cast<unsigned long long>(update - base));

    // every internal game function we call must be the start of a real function in .pdata
    const auto* fns = reinterpret_cast<const RUNTIME_FUNCTION*>(img.pdata);
    const std::pair<std::uintptr_t, const char*> functions[] = {
        {game_rva::CREATE_VEHICLE, "vehicle spawn"}, {game_rva::RESOLVE_PED, "resolve ped"},
        {game_rva::PED_INVENTORY, "ped inventory"}, {game_rva::SUBMIT_WEAPON, "weapon request"},
        {game_rva::CASH_OWNER, "cash owner"}, {game_rva::CASH_BALANCE, "cash balance"},
        {game_rva::CASH_GRANT, "cash grant"}, {game_rva::ENTITY_TO_GUID, "entity to GUID"},
        {game_rva::VEHICLE_PART, "vehicle part"}};
    for (const auto& [rva, what] : functions) {
        bool start = false;
        for (std::uint32_t i = 0; i < img.pdata_count && !start; ++i) start = fns[i].BeginAddress == rva;
        // tiny leaf functions have no unwind entry: accept one that starts right after int3 padding
        if (!start) start = *reinterpret_cast<const std::uint8_t*>(base + rva - 1) == 0xCC && *reinterpret_cast<const std::uint8_t*>(base + rva) != 0xCC;
        const std::string text = std::string(what) + " entry is a function start";
        check(start, text.c_str());
    }
    // the weather table pointers live inside the image's data, past .text
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto size = nt->OptionalHeader.SizeOfImage;
    check(game_rva::WEATHER_COUNT < size && game_rva::WEATHER_TABLE < size && base + game_rva::WEATHER_TABLE > img.text_end,
          "weather table addresses are inside the image data");
    for (const auto rva : {game_rva::INVALID_TRANSACTION, game_rva::VEHICLE_POOL, game_rva::CASH_REQUEST_VTABLE, game_rva::RELATIONSHIP})
        check(rva < size && base + rva > img.text_end, "data address is inside the image data");

    FreeLibrary(h);
    std::printf(failures ? "\n%d check(s) failed\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
