/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_admin.h"

#include "boxes/peers/edit_participants_box.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "history/admin_log/history_admin_log_section.h"
#include "lang/lang_keys.h"
#include "opal/opal_settings.h"
#include "window/window_session_controller.h"
#include "styles/style_menu_icons.h"

namespace Opal {

void AddAdminShortcuts(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer,
		const Ui::Menu::MenuCallback &addAction) {
	if (!Enabled(Option::AdminShortcuts)) {
		return;
	}
	const auto channel = peer->asChannel();
	const auto chat = peer->asChat();
	if (!channel && !chat) {
		return;
	}
	const auto amAdmin = channel
		? (channel->hasAdminRights() || channel->amCreator())
		: (chat->hasAdminRights() || chat->amCreator());
	if (!amAdmin) {
		return;
	}
	const auto isGroup = chat || channel->isMegagroup();
	const auto canEditPermissions = channel
		? channel->canEditPermissions()
		: chat->canEditPermissions();
	const auto canViewAdmins = channel ? channel->canViewAdmins() : true;
	const auto canViewMembers = channel ? channel->canViewMembers() : true;
	using Role = ParticipantsBoxController::Role;
	if (canEditPermissions && isGroup) {
		addAction(tr::lng_manage_peer_permissions(tr::now), [=] {
			ShowEditPermissions(controller, peer);
		}, &st::menuIconPermissions);
	}
	if (canViewAdmins) {
		addAction(tr::lng_manage_peer_administrators(tr::now), [=] {
			ParticipantsBoxController::Start(controller, peer, Role::Admins);
		}, &st::menuIconAdmin);
	}
	if (canViewMembers) {
		addAction(
			(isGroup
				? tr::lng_manage_peer_members(tr::now)
				: tr::lng_manage_peer_subscribers(tr::now)),
			[=] {
				ParticipantsBoxController::Start(
					controller,
					peer,
					Role::Members);
			},
			&st::menuIconGroups);
	}
	if (channel) {
		addAction(tr::lng_manage_peer_recent_actions(tr::now), [=] {
			controller->showSection(
				std::make_shared<AdminLog::SectionMemento>(channel));
		}, &st::menuIconGroupLog);
	}
}

} // namespace Opal
