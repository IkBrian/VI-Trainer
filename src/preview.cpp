// Opens the menu outside the game (nothing to hook, so it shows "Waiting for the game") to check the layout.
#include <Windows.h>

#include "ui.hpp"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    ui::run(instance, true);
    return 0;
}
