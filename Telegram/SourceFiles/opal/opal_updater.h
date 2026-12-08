/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Opal updates come from the GitHub releases of this repository. A release
// is a "vX.Y" tag with an OpalSetup-x64-X.Y.exe asset (the Inno installer).
inline constexpr auto kUpdateRepository = "icdmkg2/opal-desktop";

// Looks for a newer release a little after a session appears, at most
// every few hours, while Option::AutoUpdateCheck is on.
void ScheduleUpdateCheck(not_null<Window::SessionController*> controller);

// A newer release found by any check, empty when there is none. The chats
// list shows an "Update Opal" button while this is not empty.
[[nodiscard]] rpl::producer<QString> PendingUpdateValue();
[[nodiscard]] bool HasPendingUpdate();

// Opens the update box for the pending release.
void ShowPendingUpdate(not_null<Window::SessionController*> controller);

// Checks now and always reports the result, from the settings page or the
// command palette.
void CheckForUpdates(not_null<Window::SessionController*> controller);

} // namespace Opal
