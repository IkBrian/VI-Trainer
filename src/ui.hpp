#pragma once
#include <Windows.h>

namespace ui {
// Runs the menu window on the calling thread until the user unloads the trainer.
void run(HMODULE module, bool start_visible = false);
}
