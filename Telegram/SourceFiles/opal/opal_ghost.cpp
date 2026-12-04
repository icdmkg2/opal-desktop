/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_ghost.h"

#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"

#include <QtCore/QJsonArray>

namespace Opal {
namespace {

const auto kKey = u"ghost_chats"_q;
const auto kTranslateKey = u"auto_translate_chats"_q;

struct Cache {
	base::flat_set<uint64> peers;
	base::flat_set<uint64> translate;
	bool loaded = false;
	rpl::lifetime lifetime;
};

[[nodiscard]] base::flat_set<uint64> Read(const QString &key = kKey) {
	auto result = base::flat_set<uint64>();
	for (const auto &value : StoredValue(key).toArray()) {
		const auto id = value.toString().toULongLong();
		if (id) {
			result.emplace(id);
		}
	}
	return result;
}

[[nodiscard]] Cache &Instance() {
	static auto result = Cache();
	if (!result.loaded) {
		result.loaded = true;
		result.peers = Read();
		result.translate = Read(kTranslateKey);
		StoredChanges(kKey) | rpl::on_next([] {
			Instance().peers = Read();
		}, result.lifetime);
		StoredChanges(kTranslateKey) | rpl::on_next([] {
			Instance().translate = Read(kTranslateKey);
		}, result.lifetime);
	}
	return result;
}

void Write(const QString &key, const base::flat_set<uint64> &peers) {
	auto array = QJsonArray();
	for (const auto id : peers) {
		array.push_back(QString::number(id));
	}
	SetStoredValue(key, array);
}

} // namespace

bool IsGhostChat(PeerId peer) {
	return peer && Instance().peers.contains(SerializePeerId(peer));
}

void SetGhostChat(PeerId peer, bool ghost) {
	if (!peer || IsGhostChat(peer) == ghost) {
		return;
	}
	auto peers = Instance().peers;
	if (ghost) {
		peers.emplace(SerializePeerId(peer));
	} else {
		peers.remove(SerializePeerId(peer));
	}
	Write(kKey, peers);
}

bool IsAutoTranslateChat(PeerId peer) {
	return peer && Instance().translate.contains(SerializePeerId(peer));
}

void SetAutoTranslateChat(PeerId peer, bool enabled) {
	if (!peer || IsAutoTranslateChat(peer) == enabled) {
		return;
	}
	auto peers = Instance().translate;
	if (enabled) {
		peers.emplace(SerializePeerId(peer));
	} else {
		peers.remove(SerializePeerId(peer));
	}
	Write(kTranslateKey, peers);
}

int GhostChatsCount() {
	return int(Instance().peers.size());
}

rpl::producer<> GhostChatsChanges() {
	return StoredChanges(kKey);
}

bool GhostReadsFor(PeerId peer) {
	return Enabled(Option::GhostReadReceipts) || IsGhostChat(peer);
}

bool GhostTypingFor(PeerId peer) {
	return Enabled(Option::GhostTyping) || IsGhostChat(peer);
}

bool GhostStoriesFor(PeerId peer) {
	return Enabled(Option::GhostStories) || IsGhostChat(peer);
}

void ToggleGhostChat(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto ghost = !IsGhostChat(peer->id);
	SetGhostChat(peer->id, ghost);
	controller->showToast(ghost
		? u"Ghost mode is on in %1: no read receipts, typing or story "
			"views go out here."_q.arg(peer->name())
		: u"Ghost mode is off in %1."_q.arg(peer->name()));
}

void ShowGhostChatsBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"Ghost chats"_q));
		box->setWidth(st::boxWideWidth);
		box->setNoContentMargin(true);
		const auto list = box->addRow(
			object_ptr<Ui::VerticalLayout>(box),
			style::margins());
		const auto fill = [=] {
			while (list->count()) {
				delete list->widgetAt(0);
			}
			const auto session = &controller->session();
			auto peers = std::vector<not_null<PeerData*>>();
			for (const auto id : Instance().peers) {
				const auto peerId = DeserializePeerId(id);
				if (const auto peer = session->data().peerLoaded(peerId)) {
					peers.push_back(peer);
				}
			}
			list->add(
				object_ptr<Ui::FlatLabel>(
					list,
					rpl::single(peers.empty()
						? u"No ghost chats yet. Right-click a chat and "
							"choose Ghost mode in this chat."_q
						: u"These chats get no read receipts, typing or "
							"story views from you. Click one to turn its "
							"ghost mode off."_q),
					st::boxDividerLabel),
				st::boxRowPadding + QMargins(0, 12, 0, 8));
			for (const auto &peer : peers) {
				const auto button = list->add(object_ptr<Ui::SettingsButton>(
					list,
					rpl::single(peer->name()),
					st::settingsButtonNoIcon));
				button->setClickedCallback([=] {
					SetGhostChat(peer->id, false);
				});
			}
			list->resizeToWidth(st::boxWideWidth);
		};
		fill();
		GhostChatsChanges() | rpl::on_next(fill, box->lifetime());
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

} // namespace Opal
