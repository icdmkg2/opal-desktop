/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_ghost.h"
#include "opal/opal_lang.h"

#include "core/application.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"
#include "ui/layers/generic_box.h"
#include "ui/ui_utility.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace Opal {
namespace {

const auto kKey = u"ghost_chats"_q;
const auto kExceptKey = u"ghost_except"_q;
const auto kTranslateKey = u"auto_translate_chats"_q;

struct Cache {
	// Ghost chats with their GhostFlag bits.
	base::flat_map<uint64, int> peers;
	base::flat_set<uint64> except;
	bool loaded = false;
	rpl::lifetime lifetime;
};

[[nodiscard]] base::flat_set<uint64> Read(const QString &key) {
	auto result = base::flat_set<uint64>();
	for (const auto &value : StoredValue(key).toArray()) {
		const auto id = value.toString().toULongLong();
		if (id) {
			result.emplace(id);
		}
	}
	return result;
}

// Entries are "id" (1.1, every kind) or {"id":"...","f":flags}.
[[nodiscard]] base::flat_map<uint64, int> ReadGhost() {
	auto result = base::flat_map<uint64, int>();
	for (const auto &value : StoredValue(kKey).toArray()) {
		if (value.isString()) {
			if (const auto id = value.toString().toULongLong()) {
				result.emplace(id, GhostFlag::All);
			}
		} else if (value.isObject()) {
			const auto object = value.toObject();
			const auto id = object.value(u"id"_q).toString().toULongLong();
			const auto flags = object.value(u"f"_q).toInt() & GhostFlag::All;
			if (id && flags) {
				result.emplace(id, flags);
			}
		}
	}
	return result;
}

[[nodiscard]] Cache &Instance() {
	static auto result = Cache();
	if (!result.loaded) {
		result.loaded = true;
		result.peers = ReadGhost();
		result.except = Read(kExceptKey);
		StoredChanges(kKey) | rpl::on_next([] {
			Instance().peers = ReadGhost();
		}, result.lifetime);
		StoredChanges(kExceptKey) | rpl::on_next([] {
			Instance().except = Read(kExceptKey);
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

void WriteGhost(const base::flat_map<uint64, int> &peers) {
	auto array = QJsonArray();
	for (const auto &[id, flags] : peers) {
		if (flags == GhostFlag::All) {
			array.push_back(QString::number(id));
		} else if (flags) {
			auto object = QJsonObject();
			object.insert(u"id"_q, QString::number(id));
			object.insert(u"f"_q, flags);
			array.push_back(object);
		}
	}
	SetStoredValue(kKey, array);
}

[[nodiscard]] QString TranslateKey(not_null<PeerData*> peer) {
	const auto key = kTranslateKey + '_' + QString::number(
		peer->session().uniqueId());
	const auto legacy = StoredValue(kTranslateKey);
	if (legacy.isArray()) {
		// Old preferences have no owner. Never guess between accounts.
		if (Core::App().domain().accountsAuthedCount() == 1
			&& StoredValue(key).isUndefined()) {
			SetStoredValue(key, legacy);
			SetStoredValue(kTranslateKey, QJsonValue());
		} else {
			SetStoredValue(kTranslateKey, QJsonObject{ { u"unassigned"_q, legacy } });
		}
	}
	return key;
}

[[nodiscard]] bool GlobalFor(Option option, PeerId peer) {
	return Enabled(option) && !IsGhostException(peer);
}

} // namespace

int GhostChatFlags(PeerId peer) {
	if (!peer) {
		return 0;
	}
	const auto &peers = Instance().peers;
	const auto i = peers.find(SerializePeerId(peer));
	return (i != end(peers)) ? i->second : 0;
}

void SetGhostChatFlags(PeerId peer, int flags) {
	flags &= GhostFlag::All;
	if (!peer || GhostChatFlags(peer) == flags) {
		return;
	}
	auto peers = Instance().peers;
	if (flags) {
		peers[SerializePeerId(peer)] = flags;
	} else {
		peers.remove(SerializePeerId(peer));
	}
	WriteGhost(peers);
}

bool IsGhostChat(PeerId peer) {
	return GhostChatFlags(peer) != 0;
}

void SetGhostChat(PeerId peer, bool ghost) {
	SetGhostChatFlags(peer, ghost ? GhostFlag::All : 0);
}

bool IsGhostException(PeerId peer) {
	return peer && Instance().except.contains(SerializePeerId(peer));
}

void SetGhostException(PeerId peer, bool except) {
	if (!peer || IsGhostException(peer) == except) {
		return;
	}
	auto peers = Instance().except;
	if (except) {
		peers.emplace(SerializePeerId(peer));
	} else {
		peers.remove(SerializePeerId(peer));
	}
	Write(kExceptKey, peers);
}

bool IsAutoTranslateChat(not_null<PeerData*> peer) {
	return Read(TranslateKey(peer)).contains(SerializePeerId(peer->id));
}

void SetAutoTranslateChat(not_null<PeerData*> peer, bool enabled) {
	const auto key = TranslateKey(peer);
	auto peers = Read(key);
	const auto id = SerializePeerId(peer->id);
	if (peers.contains(id) == enabled) {
		return;
	}
	if (enabled) {
		peers.emplace(id);
	} else {
		peers.remove(id);
	}
	Write(key, peers);
}

int GhostChatsCount() {
	return int(Instance().peers.size());
}

rpl::producer<> GhostChatsChanges() {
	return rpl::merge(StoredChanges(kKey), StoredChanges(kExceptKey));
}

bool GhostReadsFor(PeerId peer) {
	return GlobalFor(Option::GhostReadReceipts, peer)
		|| (GhostChatFlags(peer) & GhostFlag::Reads);
}

bool GhostTypingFor(PeerId peer) {
	return GlobalFor(Option::GhostTyping, peer)
		|| (GhostChatFlags(peer) & GhostFlag::Typing);
}

bool GhostStoriesFor(PeerId peer) {
	return GlobalFor(Option::GhostStories, peer)
		|| (GhostChatFlags(peer) & GhostFlag::Stories);
}

void ToggleGhostChat(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto ghost = !IsGhostChat(peer->id);
	SetGhostChat(peer->id, ghost);
	controller->showToast(ghost
		? Opal::Tr(u"Ghost mode is on in %1: no read receipts, typing or story "
			"views go out here."_q).arg(peer->name())
		: Opal::Tr(u"Ghost mode is off in %1."_q).arg(peer->name()));
}

void ToggleGhostException(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto except = !IsGhostException(peer->id);
	SetGhostException(peer->id, except);
	controller->showToast(except
		? Opal::Tr(u"%1 now sees your read receipts, typing and story views, even "
			"with ghost mode on."_q).arg(peer->name())
		: Opal::Tr(u"Ghost mode covers %1 again."_q).arg(peer->name()));
}

void ShowGhostChatBox(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Ghost in %1"_q).arg(peer->name())));
		box->setWidth(st::boxWideWidth);
		box->setNoContentMargin(true);
		const auto add = [&](const QString &text, int flag) {
			const auto button = box->addRow(
				object_ptr<Ui::SettingsButton>(
					box,
					rpl::single(text),
					st::settingsButtonNoIcon),
				style::margins());
			const auto on = [=] {
				return (GhostChatFlags(peer->id) & flag) != 0;
			};
			button->toggleOn(rpl::single(
				on()
			) | rpl::then(GhostChatsChanges() | rpl::map(on)));
			button->toggledChanges(
			) | rpl::on_next([=](bool on) {
				const auto flags = GhostChatFlags(peer->id);
				SetGhostChatFlags(peer->id, on ? (flags | flag) : (flags & ~flag));
			}, button->lifetime());
		};
		add(Opal::Tr(u"Hide read receipts"_q), GhostFlag::Reads);
		add(Opal::Tr(u"Hide typing"_q), GhostFlag::Typing);
		add(Opal::Tr(u"Watch stories unseen"_q), GhostFlag::Stories);
		box->addRow(
			object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(Opal::Tr(u"Online status can only be hidden for "
					"everyone, in Opal settings."_q)),
				st::boxDividerLabel),
			st::boxRowPadding + QMargins(0, 8, 0, 8));
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

void ShowGhostChatsBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Ghost chats"_q)));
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
			const auto loaded = [&](uint64 id) {
				return session->data().peerLoaded(DeserializePeerId(id));
			};
			const auto label = [&](const QString &text) {
				list->add(
					object_ptr<Ui::FlatLabel>(
						list,
						rpl::single(text),
						st::boxDividerLabel),
					st::boxRowPadding + QMargins(0, 12, 0, 8));
			};
			const auto describe = [](int flags) {
				if (flags == GhostFlag::All) {
					return Opal::Tr(u"Reads, typing and stories"_q);
				}
				auto parts = QStringList();
				if (flags & GhostFlag::Reads) {
					parts.push_back(u"reads"_q);
				}
				if (flags & GhostFlag::Typing) {
					parts.push_back(u"typing"_q);
				}
				if (flags & GhostFlag::Stories) {
					parts.push_back(u"stories"_q);
				}
				auto result = parts.join(u", "_q);
				if (!result.isEmpty()) {
					result[0] = result[0].toUpper();
				}
				return result;
			};
			auto ghosts = std::vector<std::pair<not_null<PeerData*>, int>>();
			for (const auto &[id, flags] : Instance().peers) {
				if (const auto peer = loaded(id)) {
					ghosts.emplace_back(peer, flags);
				}
			}
			label(ghosts.empty()
				? Opal::Tr(u"No ghost chats yet. Right-click a chat and choose "
					"Ghost mode in this chat."_q)
				: Opal::Tr(u"Ghost mode in these chats only. Click one to choose "
					"what stays hidden there."_q));
			for (const auto &[peer, flags] : ghosts) {
				const auto button = list->add(object_ptr<Ui::SettingsButton>(
					list,
					rpl::single(peer->name()),
					st::settingsButtonNoIcon));
				const auto details = Ui::CreateChild<Ui::FlatLabel>(
					button,
					describe(flags),
					st::settingsUpdateState);
				details->setAttribute(Qt::WA_TransparentForMouseEvents);
				button->widthValue() | rpl::on_next([=](int width) {
					details->moveToRight(
						st::settingsButtonNoIcon.padding.right(),
						st::settingsButtonNoIcon.padding.top(),
						width);
				}, details->lifetime());
				const auto raw = peer;
				button->setClickedCallback([=] {
					ShowGhostChatBox(controller, raw);
				});
			}
			auto excepted = std::vector<not_null<PeerData*>>();
			for (const auto id : Instance().except) {
				if (const auto peer = loaded(id)) {
					excepted.push_back(peer);
				}
			}
			if (!excepted.empty()) {
				label(Opal::Tr(u"Never ghosted: these chats see you even with ghost "
					"mode on. Click one to remove it."_q));
				for (const auto &peer : excepted) {
					const auto button = list->add(
						object_ptr<Ui::SettingsButton>(
							list,
							rpl::single(peer->name()),
							st::settingsButtonNoIcon));
					const auto id = peer->id;
					button->setClickedCallback([=] {
						SetGhostException(id, false);
					});
				}
			}
			list->resizeToWidth(st::boxWideWidth);
		};
		fill();
		GhostChatsChanges() | rpl::on_next(fill, box->lifetime());
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

} // namespace Opal
