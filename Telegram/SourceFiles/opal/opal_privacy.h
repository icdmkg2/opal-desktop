/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Ui {
class RpWidget;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// A blurred cover over the window. It shows when another app takes the
// focus (while Option::PrivacyBlur is on) or on request, and goes away
// when Opal is focused again or the cover is clicked.
void InstallPrivacyScreen(not_null<Ui::RpWidget*> parent);
void ShowPrivacyScreen();

// Covers and hides every window, then locks with the local passcode
// if one is set.
void PanicHide();

// System-wide hotkeys (Windows RegisterHotKey), kept in opal_data.json.
enum class Hotkey {
	ToggleWindow,
	Panic,
};
[[nodiscard]] rpl::producer<QString> HotkeyLabelValue(Hotkey hotkey);
void ShowHotkeyBox(
	not_null<Window::SessionController*> controller,
	Hotkey hotkey);
[[nodiscard]] bool GlobalHotkeysSupported();
void StartGlobalHotkeys();

} // namespace Opal
