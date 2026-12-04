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

// Ctrl+K: a search box for chats and app actions.
void ShowCommandPalette(not_null<Window::SessionController*> controller);

// Listens for Ctrl+K in every window. Ctrl+K with text selected in a
// message field still edits the link.
void StartCommandPalette();

// For fields that see keys before the application does.
void InstallCommandPaletteKey(not_null<QWidget*> widget);

} // namespace Opal
