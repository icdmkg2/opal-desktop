/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "ui/widgets/menu/menu_add_action_callback.h"

class PeerData;

namespace Window {
class SessionController;
class SessionNavigation;
} // namespace Window

namespace Opal {

// Permissions / Administrators / Members / Recent actions in the chat
// menu, for groups and channels you manage.
void AddAdminShortcuts(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer,
	const Ui::Menu::MenuCallback &addAction);

// Defined in boxes/peers/edit_peer_info_box.cpp.
void ShowEditPermissions(
	not_null<Window::SessionNavigation*> navigation,
	not_null<PeerData*> peer);

} // namespace Opal
