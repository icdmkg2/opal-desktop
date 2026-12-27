/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_chat_lock.h"
#include "opal/opal_lang.h"

#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"
#include "base/system_unlock.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/password_input.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/painter.h"
#include "ui/vertical_list.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QJsonArray>

namespace Opal {
namespace {

const auto kHiddenKey = u"hidden_chats"_q;
const auto kLockedKey = u"locked_chats"_q;
const auto kCodeKey = u"chat_code"_q;

struct Cache {
	base::flat_set<QString> hidden;
	base::flat_set<QString> locked;
	bool loaded = false;
	rpl::lifetime lifetime;
};

// The one chat opened with the code; it locks again when another opens.
QString Unlocked;

[[nodiscard]] QString KeyFor(uint64 user, PeerId peer) {
	return QString::number(user)
		+ ':'
		+ QString::number(SerializePeerId(peer));
}

[[nodiscard]] QString KeyFor(not_null<const PeerData*> peer) {
	return KeyFor(peer->session().userId().bare, peer->id);
}

[[nodiscard]] base::flat_set<QString> ReadSet(const QString &key) {
	auto result = base::flat_set<QString>();
	for (const auto &value : StoredValue(key).toArray()) {
		result.emplace(value.toString());
	}
	return result;
}

void WriteSet(const QString &key, const base::flat_set<QString> &set) {
	auto array = QJsonArray();
	for (const auto &value : set) {
		array.push_back(value);
	}
	SetStoredValue(key, array);
}

[[nodiscard]] Cache &Instance() {
	static auto result = Cache();
	if (!result.loaded) {
		result.loaded = true;
		result.hidden = ReadSet(kHiddenKey);
		result.locked = ReadSet(kLockedKey);
		StoredChanges(kHiddenKey) | rpl::on_next([] {
			Instance().hidden = ReadSet(kHiddenKey);
		}, result.lifetime);
		StoredChanges(kLockedKey) | rpl::on_next([] {
			Instance().locked = ReadSet(kLockedKey);
		}, result.lifetime);
	}
	return result;
}

[[nodiscard]] QString Hash(const QString &code) {
	return QString::fromLatin1(QCryptographicHash::hash(
		(u"opal-chat-code:"_q + code).toUtf8(),
		QCryptographicHash::Sha256).toHex());
}

[[nodiscard]] bool CodeMatches(const QString &code) {
	return !code.isEmpty()
		&& (StoredValue(kCodeKey).toString() == Hash(code));
}

void UpdateListPresence(not_null<PeerData*> peer) {
	if (const auto history = peer->owner().historyLoaded(peer)) {
		history->updateChatListExistence();
	}
}

// Password fields aren't layout widgets: each sits in a plain row.
[[nodiscard]] not_null<Ui::PasswordInput*> AddCodeField(
		not_null<Ui::GenericBox*> box,
		const QString &placeholder) {
	const auto wrap = box->addRow(object_ptr<Ui::RpWidget>(box));
	const auto field = Ui::CreateChild<Ui::PasswordInput>(
		wrap,
		st::defaultInputField,
		rpl::single(placeholder));
	wrap->resize(wrap->width(), field->height());
	wrap->widthValue() | rpl::on_next([=](int width) {
		field->resize(width, field->height());
		field->moveToLeft(0, 0);
	}, field->lifetime());
	return field;
}

// System authentication as a second way in: offered once the box shows, and
// again from its left button.
void AddSystemUnlock(not_null<Ui::GenericBox*> box, Fn<void()> done) {
	if (!Enabled(Option::ChatLockHello)) {
		return;
	}
	base::SystemUnlockStatus(
	) | rpl::filter([](base::SystemUnlockAvailability status) {
		return status.known;
	}) | rpl::take(1) | rpl::on_next([=](
			base::SystemUnlockAvailability status) {
		if (!status.available) {
			return;
		}
		const auto weak = base::make_weak(box.get());
		const auto busy = box->lifetime().make_state<bool>(false);
		const auto unlock = [=] {
			const auto strong = weak.get();
			if (!strong || *busy) {
				return;
			}
			*busy = true;
			base::SuggestSystemUnlock(
				strong,
				Opal::Tr(u"Unlock the chat in Opal"_q),
				[=](base::SystemUnlockResult result) {
					crl::on_main([=] {
						const auto strong = weak.get();
						if (!strong) {
							return;
						}
						*busy = false;
						if (result == base::SystemUnlockResult::Success) {
							strong->closeBox();
							done();
						}
					});
				});
		};
		const auto title =
#ifdef Q_OS_WIN
			u"Windows Hello"_q;
#else
			Opal::Tr(u"System authentication"_q);
#endif
		box->addLeftButton(rpl::single(title), unlock);
		InvokeQueued(box, unlock);
	}, box->lifetime());
}

void ShowCodeBox(
		not_null<Window::SessionController*> controller,
		QString title,
		Fn<void()> done) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(title));
		const auto field = AddCodeField(box, Opal::Tr(u"Chat code"_q));
		const auto submit = [=] {
			if (CodeMatches(field->getLastText())) {
				box->closeBox();
				done();
			} else {
				field->selectAll();
				field->showError();
			}
		};
		QObject::connect(field, &Ui::MaskedInputField::submitted, submit);
		box->setFocusCallback([=] { field->setFocusFast(); });
		box->addButton(rpl::single(Opal::Tr(u"Unlock"_q)), submit);
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
		AddSystemUnlock(box, done);
	}));
}

// Changing what is hidden or locked asks for the code, or to make one.
void WithCode(
		not_null<Window::SessionController*> controller,
		QString title,
		Fn<void()> done) {
	if (!HasChatCode()) {
		ShowSetChatCodeBox(controller, done);
	} else {
		ShowCodeBox(controller, title, done);
	}
}

class Row final : public Ui::RippleButton {
public:
	Row(QWidget *parent, not_null<PeerData*> peer)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _peer(peer) {
		resize(width(), st::defaultPeerListItem.height);
		setMouseTracking(true);
	}

	[[nodiscard]] bool overUnhide() const {
		return _overUnhide;
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.fillRect(rect(), (isOver() || isDown())
			? st::windowBgOver
			: st::windowBg);
		paintRipple(p, 0, 0);
		const auto left = st::boxRowPadding.left();
		const auto size = st::defaultPeerListItem.photoSize;
		_peer->paintUserpic(p, _userpic, left, (height() - size) / 2, size);
		const auto unhide = Opal::Tr(u"Unhide"_q);
		const auto unhideWidth = st::semiboldFont->width(unhide);
		const auto textLeft = left + size + 14;
		const auto available = width()
			- textLeft
			- st::boxRowPadding.right()
			- unhideWidth
			- 12;
		p.setFont(st::semiboldFont);
		p.setPen(st::windowFg);
		const auto baseline = (height() - st::semiboldFont->height) / 2
			+ st::semiboldFont->ascent;
		p.drawText(
			textLeft,
			baseline,
			st::semiboldFont->elided(_peer->name(), available));
		p.setPen(_overUnhide ? st::windowActiveTextFg : st::windowSubTextFg);
		p.drawText(unhideRect().x(), baseline, unhide);
	}
	void mouseMoveEvent(QMouseEvent *e) override {
		RippleButton::mouseMoveEvent(e);
		const auto over = unhideRect().marginsAdded(
			{ 8, 0, 8, 0 }).contains(e->pos());
		if (_overUnhide != over) {
			_overUnhide = over;
			update();
		}
	}

private:
	[[nodiscard]] QRect unhideRect() const {
		const auto w = st::semiboldFont->width(Opal::Tr(u"Unhide"_q));
		return QRect(
			width() - st::boxRowPadding.right() - w,
			0,
			w,
			height());
	}

	const not_null<PeerData*> _peer;
	Ui::PeerUserpicView _userpic;
	bool _overUnhide = false;

};

void FillHidden(
		not_null<Ui::GenericBox*> box,
		not_null<Ui::VerticalLayout*> list,
		not_null<Window::SessionController*> controller) {
	while (list->count()) {
		delete list->widgetAt(0);
	}
	const auto session = &controller->session();
	const auto prefix = QString::number(session->userId().bare) + ':';
	auto peers = std::vector<not_null<PeerData*>>();
	for (const auto &key : Instance().hidden) {
		if (key.startsWith(prefix)) {
			const auto id = DeserializePeerId(
				key.mid(prefix.size()).toULongLong());
			peers.push_back(session->data().peer(id));
		}
	}
	if (peers.empty()) {
		list->add(
			object_ptr<Ui::FlatLabel>(
				list,
				rpl::single(Opal::Tr(u"No hidden chats. Right-click a chat and "
					"choose Hide chat."_q)),
				st::boxLabel),
			st::boxRowPadding + QMargins(0, 12, 0, 12));
	}
	for (const auto &peer : peers) {
		const auto row = list->add(object_ptr<Row>(list, peer));
		row->setClickedCallback([=] {
			const auto key = KeyFor(peer);
			if (row->overUnhide()) {
				auto set = Instance().hidden;
				set.remove(key);
				WriteSet(kHiddenKey, set);
				UpdateListPresence(peer);
				return;
			}
			Unlocked = key;
			box->closeBox();
			controller->showPeerHistory(peer);
		});
	}
	list->resizeToWidth(st::boxWideWidth);
}

} // namespace

bool IsChatHidden(not_null<const PeerData*> peer) {
	const auto &cache = Instance();
	return !cache.hidden.empty() && cache.hidden.contains(KeyFor(peer));
}

bool IsChatLocked(not_null<const PeerData*> peer) {
	const auto &cache = Instance();
	return !cache.locked.empty() && cache.locked.contains(KeyFor(peer));
}

void ToggleChatHidden(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto hide = !IsChatHidden(peer);
	const auto apply = [=] {
		auto set = Instance().hidden;
		const auto key = KeyFor(peer);
		if (hide) {
			set.emplace(key);
		} else {
			set.remove(key);
		}
		WriteSet(kHiddenKey, set);
		UpdateListPresence(peer);
		if (hide && Unlocked == key) {
			Unlocked = QString();
		}
		controller->showToast(hide
			? Opal::Tr(u"Chat hidden. Find it in the main menu under Hidden chats."_q)
			: Opal::Tr(u"Chat is back in the list."_q));
	};
	if (hide && HasChatCode()) {
		apply();
	} else {
		WithCode(controller, Opal::Tr(u"Unhide chat"_q), apply);
	}
}

void ToggleChatLocked(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto lock = !IsChatLocked(peer);
	const auto apply = [=] {
		auto set = Instance().locked;
		const auto key = KeyFor(peer);
		if (lock) {
			set.emplace(key);
		} else {
			set.remove(key);
		}
		WriteSet(kLockedKey, set);
		controller->showToast(lock
			? Opal::Tr(u"Chat locked. It asks for your chat code to open."_q)
			: Opal::Tr(u"Chat unlocked."_q));
	};
	if (lock && HasChatCode()) {
		apply();
	} else {
		WithCode(controller, Opal::Tr(u"Unlock chat"_q), apply);
	}
}

bool CheckChatUnlocked(
		not_null<Window::SessionController*> controller,
		PeerId peerId,
		Fn<void()> open) {
	const auto &cache = Instance();
	if (cache.hidden.empty() && cache.locked.empty()) {
		return true;
	}
	const auto peer = controller->session().data().peerLoaded(peerId);
	if (!peer) {
		return true;
	}
	const auto key = KeyFor(peer);
	if (!IsChatHidden(peer) && !IsChatLocked(peer)) {
		Unlocked = QString();
		return true;
	} else if (Unlocked == key || !HasChatCode()) {
		return true;
	}
	ShowCodeBox(controller, peer->name(), [=] {
		Unlocked = key;
		open();
	});
	return false;
}

bool HasChatCode() {
	return !StoredValue(kCodeKey).toString().isEmpty();
}

rpl::producer<> ChatLockChanges() {
	return rpl::merge(
		StoredChanges(kCodeKey),
		StoredChanges(kHiddenKey),
		StoredChanges(kLockedKey));
}

void ShowSetChatCodeBox(
		not_null<Window::SessionController*> controller,
		Fn<void()> done) {
	const auto had = HasChatCode();
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(had
			? Opal::Tr(u"Change chat code"_q)
			: Opal::Tr(u"Create a chat code"_q)));
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(Opal::Tr(u"Hidden and locked chats ask for this code. "
				"It is kept on this computer only."_q)),
			st::boxLabel),
			st::boxRowPadding + QMargins(0, 0, 0, 8));
		const auto current = had
			? AddCodeField(box, Opal::Tr(u"Current code"_q)).get()
			: nullptr;
		const auto code = AddCodeField(box, Opal::Tr(u"New code"_q));
		const auto repeat = AddCodeField(box, Opal::Tr(u"Repeat new code"_q));
		const auto submit = [=] {
			if (current && !CodeMatches(current->getLastText())) {
				current->showError();
				return;
			}
			const auto value = code->getLastText();
			if (value.size() < 4) {
				code->showError();
				return;
			} else if (repeat->getLastText() != value) {
				repeat->showError();
				return;
			}
			SetStoredValue(kCodeKey, Hash(value));
			box->closeBox();
			if (done) {
				done();
			}
		};
		QObject::connect(repeat, &Ui::MaskedInputField::submitted, submit);
		box->setFocusCallback([=] {
			if (current) {
				current->setFocusFast();
			} else {
				code->setFocusFast();
			}
		});
		box->addButton(tr::lng_settings_save(), submit);
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void ShowHiddenChatsBox(not_null<Window::SessionController*> controller) {
	const auto show = [=] {
		controller->show(Box([=](not_null<Ui::GenericBox*> box) {
			box->setTitle(rpl::single(Opal::Tr(u"Hidden chats"_q)));
			box->setWidth(st::boxWideWidth);
			box->setNoContentMargin(true);
			const auto list = box->addRow(
				object_ptr<Ui::VerticalLayout>(box),
				style::margins());
			FillHidden(box, list, controller);
			StoredChanges(kHiddenKey) | rpl::on_next([=] {
				FillHidden(box, list, controller);
			}, box->lifetime());
			box->addButton(tr::lng_close(), [=] { box->closeBox(); });
		}));
	};
	if (HasChatCode()) {
		ShowCodeBox(controller, Opal::Tr(u"Hidden chats"_q), show);
	} else {
		show();
	}
}

} // namespace Opal
