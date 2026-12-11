#pragma once
#include <windows.h>

// Keeps mouse/keyboard input away from the game while the overlay is open.
// The game reads both through DirectInput 8 (window messages alone are not enough: moving the
// mouse over the overlay turned the camera, verified 2026-12-11). Our proxy owns
// DirectInput8Create, so we hook IDirectInput8::CreateDevice to learn the system mouse and
// keyboard devices, then hook IDirectInputDevice8::GetDeviceState/GetDeviceData and return
// empty input for those two devices while ui::IsVisible(). Data is still read (and discarded),
// so nothing piles up and the camera does not jump when the overlay closes.
namespace it::ui::input {

// Called by the proxy right after the real DirectInput8Create succeeded. Fail-soft.
void OnDirectInputCreated(void* dinput);

}  // namespace it::ui::input
