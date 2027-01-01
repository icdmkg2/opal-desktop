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
#include "main/main_account.h"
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
	QString chatsKey;
	QString exceptKey;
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
[[nodiscard]] base::flat_map<uint64, int> ReadGhost(const QString &key) {
	auto result = base::flat_map<uint64, int>();
	for (const auto &value : StoredValue(key).toArray()) {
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

[[nodiscard]] QString AccountKey(const QString &key, uint64 account) {
	return key + '_' + QString::number(account);
}

void MigrateGhost(const QString &key) {
	const auto legacy = StoredValue(key);
	if (!legacy.isArray()) {
		return;
	}
	const auto &domain = Core::App().domain();
	if (!domain.accountsAuthedCount()) {
		return;
	}
	// Preserve existing protection, but never guess who may reveal activity.
	if (key == kExceptKey && domain.accountsAuthedCount() > 1) {
		SetStoredValue(key, QJsonObject{ { u"unassigned"_q, legacy } });
		return;
	}
	for (const auto &[index, account] : domain.accounts()) {
		if (const auto session = account->maybeSession()) {
			const auto scoped = AccountKey(key, session->uniqueId());
			if (StoredValue(scoped).isUndefined()) {
				SetStoredValue(scoped, legacy);
			}
		}
	}
	SetStoredValue(key, QJsonValue());
}

[[nodiscard]] const Cache &Instance(Main::Session &session) {
	static auto caches = base::flat_map<Main::Session*, Cache*>();
	if (const auto i = caches.find(&session); i != end(caches)) {
		return *i->second;
	}
	MigrateGhost(kKey);
	MigrateGhost(kExceptKey);
	auto &lifetime = session.lifetime();
	const auto cache = lifetime.make_state<Cache>();
	caches.emplace(&session, cache);
	lifetime.add([owner = &session] { caches.remove(owner); });
	cache->chatsKey = AccountKey(kKey, session.uniqueId());
	cache->exceptKey = AccountKey(kExceptKey, session.uniqueId());
	cache->peers = ReadGhost(cache->chatsKey);
	cache->except = Read(cache->exceptKey);
	StoredChanges(cache->chatsKey) | rpl::on_next([=] {
		cache->peers = ReadGhost(cache->chatsKey);
	}, lifetime);
	StoredChanges(cache->exceptKey) | rpl::on_next([=] {
		cache->except = Read(cache->exceptKey);
	}, lifetime);
	return *cache;
}

[[nodiscard]] rpl::producer<> GhostChatsChanges(Main::Session &session) {
	const auto &cache = Instance(session);
	return rpl::merge(
		StoredChanges(cache.chatsKey),
		StoredChanges(cache.exceptKey));
}

void Write(const QString &key, const base::flat_set<uint64> &peers) {
	auto array = QJsonArray();
	for (const auto id : peers) {
		array.push_back(QString::number(id));
	}
	SetStoredValue(key, array);
}

void WriteGhost(
		const QString &key,
		const base::flat_map<uint64, int> &peers) {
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
	SetStoredValue(key, array);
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

[[nodiscard]] base::flat_set<const PeerData*> &AllowedReads() {
	static auto result = base::flat_set<const PeerData*>();
	return result;
}

[[nodiscard]] bool GlobalFor(Option option, not_null<const PeerData*> peer) {
	return Enabled(option) && !IsGhostException(peer);
}

} // namespace

int GhostChatFlags(not_null<const PeerData*> peer) {
	if (!peer->id) {
		return 0;
	}
	const auto &peers = Instance(peer->session()).peers;
	const auto i = peers.find(SerializePeerId(peer->id));
	return (i != end(peers)) ? i->second : 0;
}

void SetGhostChatFlags(not_null<const PeerData*> peer, int flags) {
	flags &= GhostFlag::All;
	if (!peer->id || GhostChatFlags(peer) == flags) {
		return;
	}
	const auto &cache = Instance(peer->session());
	auto peers = cache.peers;
	if (flags) {
		peers[SerializePeerId(peer->id)] = flags;
	} else {
		peers.remove(SerializePeerId(peer->id));
	}
	WriteGhost(cache.chatsKey, peers);
}

bool IsGhostChat(not_null<const PeerData*> peer) {
	return GhostChatFlags(peer) != 0;
}

void SetGhostChat(not_null<const PeerData*> peer, bool ghost) {
	SetGhostChatFlags(peer, ghost ? GhostFlag::All : 0);
}

bool IsGhostException(not_null<const PeerData*> peer) {
	return Instance(peer->session()).except.contains(SerializePeerId(peer->id));
}

void SetGhostException(not_null<const PeerData*> peer, bool except) {
	if (!peer->id || IsGhostException(peer) == except) {
		return;
	}
	const auto &cache = Instance(peer->session());
	auto peers = cache.except;
	if (except) {
		peers.emplace(SerializePeerId(peer->id));
	} else {
		peers.remove(SerializePeerId(peer->id));
	}
	Write(cache.exceptKey, peers);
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

void AllowNextRead(not_null<const PeerData*> peer) {
	AllowedReads().emplace(peer.get());
}

bool ReadAllowed(not_null<const PeerData*> peer) {
	return AllowedReads().contains(peer.get());
}

bool ConsumeAllowedRead(not_null<const PeerData*> peer) {
	return AllowedReads().remove(peer.get());
}

bool GhostReadsFor(not_null<const PeerData*> peer) {
	return GlobalFor(Option::GhostReadReceipts, peer)
		|| (GhostChatFlags(peer) & GhostFlag::Reads);
}

bool GhostTypingFor(not_null<const PeerData*> peer) {
	return GlobalFor(Option::GhostTyping, peer)
		|| (GhostChatFlags(peer) & GhostFlag::Typing);
}

bool GhostStoriesFor(not_null<const PeerData*> peer) {
	return GlobalFor(Option::GhostStories, peer)
		|| (GhostChatFlags(peer) & GhostFlag::Stories);
}

void ToggleGhostChat(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto ghost = !IsGhostChat(peer);
	SetGhostChat(peer, ghost);
	controller->showToast(ghost
		? Opal::Tr(u"Ghost mode is on in %1: no read receipts, typing or story "
			"views go out here."_q).arg(peer->name())
		: Opal::Tr(u"Ghost mode is off in %1."_q).arg(peer->name()));
}

void ToggleGhostException(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto except = !IsGhostException(peer);
	SetGhostException(peer, except);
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
				return (GhostChatFlags(peer) & flag) != 0;
			};
			button->toggleOn(rpl::single(
				on()
			) | rpl::then(GhostChatsChanges(peer->session()) | rpl::map(on)));
			button->toggledChanges(
			) | rpl::on_next([=](bool on) {
				const auto flags = GhostChatFlags(peer);
				SetGhostChatFlags(peer, on ? (flags | flag) : (flags & ~flag));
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
			for (const auto &[id, flags] : Instance(*session).peers) {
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
			for (const auto id : Instance(*session).except) {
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
					button->setClickedCallback([=] {
						SetGhostException(peer, false);
					});
				}
			}
			list->resizeToWidth(st::boxWideWidth);
		};
		fill();
		GhostChatsChanges(controller->session()) | rpl::on_next(
			fill, box->lifetime());
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

} // namespace Opal
