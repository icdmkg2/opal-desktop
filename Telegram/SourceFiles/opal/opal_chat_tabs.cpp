/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_chat_tabs.h"
#include "base/flat_map.h"
#include "base/random.h"
#include "base/timer.h"

#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_thread.h"
#include "dialogs/dialogs_key.h"
#include "history/history.h"
#include "history/view/history_view_chat_preview.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "opal/opal_chat_color.h"
#include "opal/opal_chat_lock.h"
#include "opal/opal_data.h"
#include "opal/opal_lang.h"
#include "opal/opal_settings.h"
#include "ui/color_contrast.h"
#include "ui/effects/animations.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/popup_menu.h"
#include "ui/empty_userpic.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "window/window_separate_id.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_chat.h"
#include "styles/style_dialogs.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace Opal {
namespace {

constexpr auto kHeight = 30;
constexpr auto kTop = 8;
constexpr auto kSkip = 6;
constexpr auto kPadding = 6;
constexpr auto kUserpic = 20;
constexpr auto kClose = 14;
constexpr auto kMaxName = 120;
constexpr auto kMaxTabs = 10;
constexpr auto kMaxClosed = 20;
constexpr auto kMaxGroupName = 24;
constexpr auto kDragThreshold = 5;
constexpr auto kDragOpacity = 0.8;
constexpr auto kMoveDuration = crl::time(150);
constexpr auto kPreviewDelay = crl::time(500);
constexpr auto kPreviewSwitchDelay = crl::time(150);
constexpr auto kPreviewSkip = 8;
constexpr auto kPreviewMinHeight = 200;

const auto kPinnedKey = u"pinned_chat_tabs"_q;
const auto kGroupsKey = u"chat_tab_groups"_q;

[[nodiscard]] const std::vector<QColor> &GroupColors() {
	static const auto result = std::vector<QColor>{
		QColor(0x7b, 0x61, 0xe8),
		QColor(0x2f, 0x8c, 0xe5),
		QColor(0x1f, 0xa3, 0x96),
		QColor(0x4c, 0xaf, 0x50),
		QColor(0xe8, 0x9b, 0x1e),
		QColor(0xe8, 0x5d, 0x4a),
		QColor(0xe0, 0x4f, 0x8f),
		QColor(0x6b, 0x72, 0x80),
	};
	return result;
}

using Peers = std::vector<not_null<PeerData*>>;

struct GroupData {
	QString id;
	QString name;
	int color = 0;
	bool folded = false;
	std::vector<PeerId> ids;

	friend inline bool operator==(
		const GroupData&,
		const GroupData&) = default;
};

struct Group {
	GroupData data;
	Peers peers; // The ones that can be shown now.

	friend inline bool operator==(const Group&, const Group&) = default;
};

struct ClosedTab {
	not_null<PeerData*> peer;
	QString group;
	int index = 0;
};

// Chat sections are created anew for every chat, so the open tabs live
// with the window, and each strip only shows them: the pinned ones first,
// then the groups, then the others. Pinned tabs and groups are stored and
// shared by all windows of the account.
struct SharedTabs {
	Peers pinned;
	std::vector<Group> groups;
	Peers other;
	std::vector<ClosedTab> closed;
	std::optional<ClosedTab> reopening;
	PeerData *closing = nullptr;
	rpl::event_stream<> changes;

	[[nodiscard]] bool contains(not_null<PeerData*> peer) const {
		return ranges::contains(pinned, peer)
			|| ranges::contains(other, peer)
			|| ranges::any_of(groups, [&](const Group &group) {
				return ranges::contains(group.peers, peer);
			});
	}
};

base::flat_map<
	not_null<Window::SessionController*>,
	SharedTabs*> AllTabs;

[[nodiscard]] QString UserKey(not_null<Main::Session*> session) {
	return QString::number(session->userId().bare);
}

[[nodiscard]] std::vector<PeerId> LoadPins(
		not_null<Main::Session*> session) {
	const auto user = UserKey(session);
	auto result = std::vector<PeerId>();
	for (const auto &value : StoredValue(kPinnedKey).toArray()) {
		const auto object = value.toObject();
		if (object.value(u"u"_q).toString() == user) {
			result.push_back(DeserializePeerId(
				object.value(u"p"_q).toString().toULongLong()));
		}
	}
	return result;
}

// `visible` goes first. Pins that can't be shown now (the chat is hidden
// or not loaded yet) are kept after them, except for the `removed` one.
void SavePins(
		not_null<Main::Session*> session,
		std::vector<PeerId> visible,
		PeerId removed = 0) {
	for (const auto id : LoadPins(session)) {
		if (id != removed && !ranges::contains(visible, id)) {
			visible.push_back(id);
		}
	}
	const auto user = UserKey(session);
	auto array = QJsonArray();
	for (const auto &value : StoredValue(kPinnedKey).toArray()) {
		if (value.toObject().value(u"u"_q).toString() != user) {
			array.push_back(value);
		}
	}
	for (const auto id : visible) {
		array.push_back(QJsonObject{
			{ u"u"_q, user },
			{ u"p"_q, QString::number(SerializePeerId(id)) },
		});
	}
	SetStoredValue(kPinnedKey, array);
}

[[nodiscard]] std::vector<GroupData> LoadGroups(
		not_null<Main::Session*> session) {
	const auto user = UserKey(session);
	const auto colors = int(GroupColors().size());
	auto result = std::vector<GroupData>();
	for (const auto &value : StoredValue(kGroupsKey).toArray()) {
		const auto object = value.toObject();
		if (object.value(u"u"_q).toString() != user) {
			continue;
		}
		auto group = GroupData{
			.id = object.value(u"i"_q).toString(),
			.name = object.value(u"n"_q).toString(),
			.color = std::clamp(object.value(u"c"_q).toInt(), 0, colors - 1),
			.folded = object.value(u"f"_q).toBool(),
		};
		for (const auto &id : object.value(u"p"_q).toArray()) {
			group.ids.push_back(
				DeserializePeerId(id.toString().toULongLong()));
		}
		result.push_back(std::move(group));
	}
	return result;
}

// Groups without chats are dropped.
void SaveGroups(
		not_null<Main::Session*> session,
		const std::vector<GroupData> &groups) {
	const auto user = UserKey(session);
	auto array = QJsonArray();
	for (const auto &value : StoredValue(kGroupsKey).toArray()) {
		if (value.toObject().value(u"u"_q).toString() != user) {
			array.push_back(value);
		}
	}
	for (const auto &group : groups) {
		if (group.ids.empty()) {
			continue;
		}
		auto ids = QJsonArray();
		for (const auto id : group.ids) {
			ids.push_back(QString::number(SerializePeerId(id)));
		}
		array.push_back(QJsonObject{
			{ u"u"_q, user },
			{ u"i"_q, group.id },
			{ u"n"_q, group.name },
			{ u"c"_q, group.color },
			{ u"f"_q, group.folded },
			{ u"p"_q, ids },
		});
	}
	SetStoredValue(kGroupsKey, array);
}

void RemoveFromGroups(std::vector<GroupData> &groups, PeerId id) {
	for (auto &group : groups) {
		group.ids.erase(ranges::remove(group.ids, id), end(group.ids));
	}
}

void ApplyStored(
		not_null<Window::SessionController*> controller,
		SharedTabs &shared) {
	const auto session = &controller->session();
	auto used = Peers();
	const auto resolve = [&](const std::vector<PeerId> &ids) {
		auto result = Peers();
		for (const auto id : ids) {
			const auto peer = session->data().peerLoaded(id);
			if (peer
				&& !IsChatHidden(peer)
				&& !ranges::contains(used, not_null(peer))) {
				used.push_back(peer);
				result.push_back(peer);
			}
		}
		return result;
	};
	auto pinned = resolve(LoadPins(session));
	auto groups = std::vector<Group>();
	for (auto &data : LoadGroups(session)) {
		auto peers = resolve(data.ids);
		groups.push_back({ std::move(data), std::move(peers) });
	}
	// Unpinned and ungrouped tabs stay open as ordinary ones.
	auto other = Peers();
	const auto keep = [&](const Peers &list) {
		for (const auto &peer : list) {
			if (peer.get() != shared.closing
				&& !IsChatHidden(peer)
				&& !ranges::contains(used, peer)) {
				used.push_back(peer);
				other.push_back(peer);
			}
		}
	};
	keep(shared.pinned);
	for (const auto &group : shared.groups) {
		keep(group.peers);
	}
	keep(shared.other);

	if (shared.pinned != pinned
		|| shared.groups != groups
		|| shared.other != other) {
		shared.pinned = std::move(pinned);
		shared.groups = std::move(groups);
		shared.other = std::move(other);
		shared.changes.fire({});
	}
}

// Some stored chats may be not loaded yet.
[[nodiscard]] bool HasMissing(
		not_null<Main::Session*> session,
		const SharedTabs &shared) {
	return (shared.pinned.size() < LoadPins(session).size())
		|| ranges::any_of(shared.groups, [](const Group &group) {
			return group.peers.size() < group.data.ids.size();
		});
}

void PinTab(not_null<PeerData*> peer) {
	const auto session = &peer->session();
	auto ids = LoadPins(session);
	if (!ranges::contains(ids, peer->id)) {
		ids.push_back(peer->id);
		SavePins(session, std::move(ids));
	}
	auto groups = LoadGroups(session);
	RemoveFromGroups(groups, peer->id);
	SaveGroups(session, groups);
}

void UnpinTab(not_null<PeerData*> peer) {
	const auto session = &peer->session();
	auto ids = LoadPins(session);
	ids.erase(ranges::remove(ids, peer->id), end(ids));
	SavePins(session, std::move(ids), peer->id);
}

void MoveToGroup(not_null<PeerData*> peer, GroupData group) {
	const auto session = &peer->session();
	auto groups = LoadGroups(session);
	RemoveFromGroups(groups, peer->id);
	auto i = ranges::find(groups, group.id, &GroupData::id);
	if (i == end(groups)) {
		groups.push_back(std::move(group));
		i = end(groups) - 1;
	}
	i->ids.push_back(peer->id);
	SaveGroups(session, groups);
	UnpinTab(peer);
}

void RemoveFromGroup(not_null<PeerData*> peer) {
	const auto session = &peer->session();
	auto groups = LoadGroups(session);
	RemoveFromGroups(groups, peer->id);
	SaveGroups(session, groups);
}

void UpdateGroup(
		not_null<Main::Session*> session,
		const QString &id,
		Fn<void(GroupData&)> change) {
	auto groups = LoadGroups(session);
	const auto i = ranges::find(groups, id, &GroupData::id);
	if (i != end(groups)) {
		change(*i);
		SaveGroups(session, groups);
	}
}

void EditGroupBox(
		not_null<Ui::GenericBox*> box,
		GroupData group,
		Fn<void(GroupData)> done) {
	const auto color = box->lifetime().make_state<rpl::variable<int>>(
		group.color);
	box->setTitle(rpl::single(group.ids.empty() && group.name.isEmpty()
		? Opal::Tr(u"New tab group"_q)
		: Opal::Tr(u"Edit tab group"_q)));
	const auto name = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(Opal::Tr(u"Group name"_q)),
		group.name));
	name->setMaxLength(kMaxGroupName);
	box->addRow(
		MakeColorSamples(box, GroupColors(), color->value(), [=](int index) {
			*color = index;
		}),
		st::boxRowPadding + QMargins(0, 20, 0, 8));
	const auto save = [=] {
		const auto text = name->getLastText().trimmed();
		if (text.isEmpty()) {
			name->showError();
			return;
		}
		auto copy = group;
		copy.name = text;
		copy.color = color->current();
		const auto callback = done;
		box->closeBox();
		callback(std::move(copy));
	};
	name->submits() | rpl::on_next(save, name->lifetime());
	box->setFocusCallback([=] { name->setFocusFast(); });
	box->addButton(tr::lng_settings_save(), save);
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

[[nodiscard]] SharedTabs &TabsFor(
		not_null<Window::SessionController*> controller) {
	const auto i = AllTabs.find(controller);
	if (i != end(AllTabs)) {
		return *i->second;
	}
	const auto state = controller->lifetime().make_state<SharedTabs>();
	AllTabs.emplace(controller, state);
	controller->lifetime().add([=] {
		AllTabs.remove(controller);
	});
	// A window opened for one chat doesn't get the stored ones.
	if (controller->windowId().hasChatsList()) {
		ApplyStored(controller, *state);
		rpl::merge(
			StoredChanges(kPinnedKey),
			StoredChanges(kGroupsKey),
			ChatLockChanges(),
			controller->session().data().chatsListChanges(
			) | rpl::filter([=] {
				return HasMissing(&controller->session(), *state);
			}) | rpl::to_empty
		) | rpl::on_next([=] {
			ApplyStored(controller, *state);
		}, controller->lifetime());
	}
	return *state;
}

[[nodiscard]] QString TabName(not_null<PeerData*> peer) {
	return peer->isSelf()
		? tr::lng_saved_messages(tr::now)
		: peer->name();
}

class Tabs final : public Ui::RpWidget {
public:
	Tabs(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	void setAvailableWidth(int width);
	[[nodiscard]] rpl::producer<bool> hasContent() const;

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void contextMenuEvent(QContextMenuEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	// A tab, or the name of a group before its tabs.
	struct Tab {
		PeerData *peer = nullptr;
		QString group;
		bool pinned = false;

		QString name;
		QColor color;
		int count = 0;
		bool folded = false;

		Ui::PeerUserpicView userpic;
		QRect rect;
		Ui::Animations::Simple shift;
	};

	void activate(PeerData *peer);
	void close(int index);
	void closeGroup(const QString &id);
	void relayout();
	void fillTabs(bool foldAll);
	int updatePositions(bool animated);
	void animateFrom(Tab &tab, int left);
	void paintTab(QPainter &p, Tab &tab, bool over);
	void paintGroup(QPainter &p, const Tab &tab, bool over);
	void updateOver(QPoint position);
	void clearOver();
	void updateDrag(int x);
	void finishDrag();
	void fillTabMenu(const Tab &tab);
	void fillGroupMenu(const Tab &tab);
	void schedulePreview();
	void showPreview();
	void hidePreview();
	[[nodiscard]] int find(PeerData *peer) const;
	[[nodiscard]] int indexAt(QPoint position) const;
	[[nodiscard]] int displayLeft(const Tab &tab) const;
	[[nodiscard]] QRect closeRect(QRect rect) const;
	[[nodiscard]] int tabWidth(const Tab &tab) const;

	const not_null<Window::SessionController*> _controller;
	std::vector<Tab> _tabs;
	PeerData *_current = nullptr;
	int _available = 0;
	int _over = -1;
	int _pressed = -1;
	bool _overClose = false;
	bool _pressedClose = false;
	bool _compactPinned = false;
	bool _foldedAll = false;
	QPoint _pressPosition;
	PeerData *_dragged = nullptr;
	int _dragShift = 0;
	int _dragLeft = 0;
	bool _dragReordered = false;
	base::unique_qptr<Ui::PopupMenu> _menu;
	base::unique_qptr<Ui::RpWidget> _preview;
	base::Timer _previewTimer;
	rpl::variable<bool> _hasContent = false;

};

Tabs::Tabs(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: RpWidget(parent)
, _controller(controller)
, _previewTimer([=] { showPreview(); }) {
	setMouseTracking(true);
	setCursor(style::cur_pointer);
	controller->activeChatValue(
	) | rpl::on_next([=](Dialogs::Key key) {
		const auto history = key.owningHistory();
		activate(history ? history->peer.get() : nullptr);
	}, lifetime());
	TabsFor(controller).changes.events(
	) | rpl::on_next([=] {
		relayout();
	}, lifetime());
	shownValue() | rpl::filter(!rpl::mappers::_1) | rpl::on_next([=] {
		clearOver();
	}, lifetime());
	controller->session().downloaderTaskFinished(
	) | rpl::on_next([=] {
		update();
	}, lifetime());
	EnabledValue(Option::ChatTabs) | rpl::on_next([=] {
		relayout();
	}, lifetime());
}

int Tabs::tabWidth(const Tab &tab) const {
	if (!tab.peer) {
		const auto text = tab.folded
			? (tab.name + ' ' + QString::number(tab.count))
			: tab.name;
		return 2 * kPadding + st::semiboldFont->width(text) + kPadding;
	} else if (tab.pinned && _compactPinned) {
		return kPadding + kUserpic + kPadding;
	}
	const auto name = std::min(
		st::semiboldFont->width(TabName(tab.peer)),
		kMaxName);
	return kPadding + kUserpic + kPadding + name + kPadding + kClose
		+ kPadding;
}

QRect Tabs::closeRect(QRect rect) const {
	return QRect(
		rect.x() + rect.width() - kPadding - kClose,
		rect.y() + (kHeight - kClose) / 2,
		kClose,
		kClose);
}

int Tabs::displayLeft(const Tab &tab) const {
	return (_dragged && tab.peer == _dragged)
		? _dragLeft
		: (tab.rect.x() + int(base::SafeRound(tab.shift.value(0.))));
}

void Tabs::activate(PeerData *peer) {
	if (peer && IsChatHidden(peer)) {
		peer = nullptr;
	}
	_current = peer;
	auto &shared = TabsFor(_controller);
	if (peer && !shared.contains(peer)) {
		auto &other = shared.other;
		auto index = int(other.size());
		// Other chats, or none, may be reported before the reopened one.
		if (shared.reopening && shared.reopening->peer.get() == peer) {
			index = std::clamp(shared.reopening->index, 0, index);
			shared.reopening = std::nullopt;
		}
		other.insert(begin(other) + index, peer);
		if (int(other.size()) > kMaxTabs) {
			const auto i = ranges::find_if(other, [&](auto already) {
				return (already.get() != peer);
			});
			other.erase(i);
		}
		shared.changes.fire({});
	} else {
		relayout();
	}
}

void Tabs::close(int index) {
	if (index < 0
		|| index >= int(_tabs.size())
		|| !_tabs[index].peer
		|| _tabs[index].pinned) {
		return;
	}
	const auto peer = not_null(_tabs[index].peer);
	const auto groupId = _tabs[index].group;
	auto next = (PeerData*)nullptr;
	for (auto i = index + 1; !next && i < int(_tabs.size()); ++i) {
		next = _tabs[i].peer;
	}
	for (auto i = index - 1; !next && i >= 0; --i) {
		next = _tabs[i].peer;
	}
	const auto wasCurrent = (peer.get() == _current);

	auto &shared = TabsFor(_controller);
	auto closed = ClosedTab{ .peer = peer, .group = groupId };
	if (groupId.isEmpty()) {
		const auto i = ranges::find(shared.other, peer);
		if (i == end(shared.other)) {
			return;
		}
		closed.index = int(i - begin(shared.other));
	} else {
		const auto i = ranges::find(shared.groups, groupId, [](
				const Group &group) {
			return group.data.id;
		});
		if (i == end(shared.groups)) {
			return;
		}
		closed.index = int(ranges::find(i->data.ids, peer->id)
			- begin(i->data.ids));
	}
	shared.closed.push_back(closed);
	if (int(shared.closed.size()) > kMaxClosed) {
		shared.closed.erase(begin(shared.closed));
	}
	if (groupId.isEmpty()) {
		shared.other.erase(begin(shared.other) + closed.index);
		shared.changes.fire({});
	} else {
		shared.closing = peer;
		RemoveFromGroup(peer);
		shared.closing = nullptr;
	}
	if (wasCurrent && next) {
		_controller->showPeerHistory(
			next,
			Window::SectionShow::Way::ClearStack);
	}
}

void Tabs::closeGroup(const QString &id) {
	const auto weak = base::make_weak(this);
	const auto &shared = TabsFor(_controller);
	const auto i = ranges::find(shared.groups, id, [](const Group &group) {
		return group.data.id;
	});
	if (i == end(shared.groups)) {
		return;
	}
	// The current chat goes last, closing it opens another one.
	auto peers = i->peers;
	ranges::stable_partition(peers, [&](not_null<PeerData*> peer) {
		return (peer.get() != _current);
	});
	const auto folded = i->data.folded;
	if (folded || _foldedAll) {
		// Only visible tabs can be closed.
		UpdateGroup(&_controller->session(), id, [](GroupData &group) {
			group.folded = false;
		});
	}
	for (const auto &peer : peers) {
		if (!weak) {
			return;
		}
		if (const auto index = find(peer); index >= 0) {
			close(index);
		} else {
			auto &shared = TabsFor(_controller);
			shared.closing = peer;
			RemoveFromGroup(peer);
			shared.closing = nullptr;
		}
	}
}

int Tabs::find(PeerData *peer) const {
	const auto i = ranges::find(_tabs, peer, &Tab::peer);
	return (peer && i != end(_tabs)) ? int(i - begin(_tabs)) : -1;
}

void Tabs::setAvailableWidth(int width) {
	if (_available != width) {
		_available = width;
		relayout();
	}
}

rpl::producer<bool> Tabs::hasContent() const {
	return _hasContent.value();
}

void Tabs::fillTabs(bool foldAll) {
	const auto &shared = TabsFor(_controller);
	auto now = std::vector<Tab>();
	const auto take = [&](PeerData *peer, const QString &group) -> Tab& {
		const auto i = ranges::find_if(_tabs, [&](const Tab &tab) {
			return (tab.peer == peer) && (peer || tab.group == group);
		});
		now.push_back((i != end(_tabs)) ? std::move(*i) : Tab());
		if (i != end(_tabs)) {
			_tabs.erase(i);
		}
		auto &result = now.back();
		result.peer = peer;
		result.group = group;
		result.pinned = false;
		return result;
	};
	for (const auto &peer : shared.pinned) {
		take(peer, QString()).pinned = true;
	}
	for (const auto &group : shared.groups) {
		if (group.peers.empty()) {
			continue;
		}
		const auto &data = group.data;
		const auto folded = foldAll || data.folded;
		const auto color = GroupColors()[data.color];
		auto &header = take(nullptr, data.id);
		header.name = data.name;
		header.color = color;
		header.count = int(group.peers.size());
		header.folded = folded;
		for (const auto &peer : group.peers) {
			// The open chat stays visible even in a folded group.
			if (!folded || peer.get() == _current) {
				take(peer, data.id).color = color;
			}
		}
	}
	for (const auto &peer : shared.other) {
		take(peer, QString());
	}
	_tabs = std::move(now);
	_foldedAll = foldAll;
}

void Tabs::relayout() {
	const auto was = _tabs.size();
	_dragged = nullptr;
	_pressed = -1;
	_compactPinned = false;
	fillTabs(false);

	// Drop the oldest ordinary tabs that don't fit, never the current one.
	// When that isn't enough, leave only userpics of the pinned ones, and
	// then fold all the groups.
	const auto fits = [&] {
		auto total = kSkip;
		for (const auto &tab : _tabs) {
			total += tabWidth(tab) + kSkip;
		}
		return (_available <= 0) || (total <= _available);
	};
	while (!fits()) {
		const auto i = ranges::find_if(_tabs, [&](const Tab &tab) {
			return tab.peer
				&& !tab.pinned
				&& tab.group.isEmpty()
				&& (tab.peer != _current);
		});
		if (i == end(_tabs)) {
			break;
		}
		auto &other = TabsFor(_controller).other;
		other.erase(ranges::remove(other, not_null(i->peer)), end(other));
		_tabs.erase(i);
	}
	if (!fits()) {
		_compactPinned = true;
		if (!fits()) {
			fillTabs(true);
		}
	}

	const auto width = updatePositions(was == _tabs.size());
	const auto show = Enabled(Option::ChatTabs)
		&& (_tabs.size() > 1)
		&& (_current != nullptr);
	clearOver();
	resize(std::max(width, 1), kTop + kHeight + kSkip);
	_hasContent = show;
	update();
}

int Tabs::updatePositions(bool animated) {
	auto x = kSkip;
	for (auto &tab : _tabs) {
		const auto was = displayLeft(tab);
		const auto moved = !tab.rect.isEmpty() && (tab.rect.x() != x);
		tab.rect = QRect(x, kTop, tabWidth(tab), kHeight);
		if (moved && (!_dragged || tab.peer != _dragged)) {
			if (animated) {
				animateFrom(tab, was);
			} else {
				tab.shift.stop();
			}
		}
		x += tab.rect.width() + kSkip;
	}
	return x;
}

void Tabs::animateFrom(Tab &tab, int left) {
	// A running animation would ignore the new starting value.
	tab.shift.stop();
	if (left != tab.rect.x()) {
		tab.shift.start(
			[=] { update(); },
			left - tab.rect.x(),
			0.,
			kMoveDuration,
			anim::easeOutCubic);
	}
}

void Tabs::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto dragged = find(_dragged);
	for (auto i = 0; i != int(_tabs.size()); ++i) {
		const auto over = (dragged < 0) && (i == _over);
		if (!_tabs[i].peer) {
			paintGroup(p, _tabs[i], over);
		} else if (i != dragged) {
			paintTab(p, _tabs[i], over);
		}
	}
	if (dragged >= 0) {
		p.setOpacity(kDragOpacity);
		paintTab(p, _tabs[dragged], true);
	}
}

void Tabs::paintGroup(QPainter &p, const Tab &tab, bool over) {
	const auto radius = kHeight / 2.;
	const auto rect = QRect(
		QPoint(displayLeft(tab), tab.rect.y()),
		tab.rect.size());
	const auto light = QColor(255, 255, 255);
	const auto dark = QColor(0x1d, 0x16, 0x36);
	const auto fg = (Ui::CountContrast(light, tab.color) >= 3.)
		? light
		: dark;
	p.setPen(Qt::NoPen);
	p.setBrush(over ? tab.color.lighter(112) : tab.color);
	p.drawRoundedRect(QRectF(rect), radius, radius);
	p.setPen(fg);
	p.setFont(st::semiboldFont);
	p.drawText(
		rect,
		tab.folded
			? (tab.name + ' ' + QString::number(tab.count))
			: tab.name,
		style::al_center);
}

void Tabs::paintTab(QPainter &p, Tab &tab, bool over) {
	const auto radius = kHeight / 2.;
	const auto rect = QRect(
		QPoint(displayLeft(tab), tab.rect.y()),
		tab.rect.size());
	const auto current = (tab.peer == _current);
	const auto dragged = (tab.peer == _dragged);
	auto bg = current
		? st::activeButtonBg->c
		: over
		? st::windowBgOver->c
		: st::windowBg->c;
	if (!current) {
		bg.setAlphaF(0.9);
	}
	const auto grouped = !tab.group.isEmpty();
	const auto line = grouped ? 2. : 1.;
	p.setPen(dragged
		? QPen(st::windowActiveTextFg->c, line)
		: grouped
		? QPen(tab.color, line)
		: current
		? QPen(Qt::NoPen)
		: QPen(st::shadowFg->c, line));
	p.setBrush(bg);
	const auto half = line / 2.;
	p.drawRoundedRect(
		QRectF(rect).marginsRemoved({ half, half, half, half }),
		radius - half,
		radius - half);

	const auto userpicLeft = rect.x() + kPadding;
	const auto userpicTop = rect.y() + (kHeight - kUserpic) / 2;
	if (tab.peer->isSelf()) {
		Ui::EmptyUserpic::PaintSavedMessages(
			p,
			userpicLeft,
			userpicTop,
			width(),
			kUserpic);
	} else {
		tab.peer->paintUserpic(
			p,
			tab.userpic,
			userpicLeft,
			userpicTop,
			kUserpic);
	}
	if (tab.pinned && _compactPinned) {
		return;
	}

	const auto close = closeRect(rect);
	const auto textLeft = rect.x() + kPadding + kUserpic + kPadding;
	const auto textWidth = close.x() - kPadding - textLeft;
	p.setPen(current ? st::activeButtonFg : st::windowFg);
	p.setFont(st::semiboldFont);
	p.drawText(
		textLeft,
		rect.y()
			+ (kHeight - st::semiboldFont->height) / 2
			+ st::semiboldFont->ascent,
		st::semiboldFont->elided(TabName(tab.peer), textWidth));

	const auto iconFg = current
		? st::activeButtonFg->c
		: st::windowSubTextFg->c;
	if (tab.pinned) {
		st::dialogsPinnedIcon.icon.paintInCenter(p, close, iconFg);
		return;
	}

	// A small cross, brighter when hovered.
	const auto overClose = over && !dragged && _overClose;
	auto pen = QPen(iconFg);
	pen.setWidthF(overClose ? 2. : 1.5);
	if (!overClose) {
		auto color = pen.color();
		color.setAlphaF(color.alphaF() * 0.7);
		pen.setColor(color);
	}
	pen.setCapStyle(Qt::RoundCap);
	p.setPen(pen);
	const auto m = 4.;
	const auto r = QRectF(close).marginsRemoved({ m, m, m, m });
	p.drawLine(r.topLeft(), r.bottomRight());
	p.drawLine(r.topRight(), r.bottomLeft());
}

int Tabs::indexAt(QPoint position) const {
	for (auto i = 0; i != int(_tabs.size()); ++i) {
		if (_tabs[i].rect.contains(position)) {
			return i;
		}
	}
	return -1;
}

void Tabs::updateOver(QPoint position) {
	const auto over = indexAt(position);
	const auto overClose = (over >= 0)
		&& _tabs[over].peer
		&& !_tabs[over].pinned
		&& closeRect(_tabs[over].rect).marginsAdded(
			{ 4, 4, 4, 4 }).contains(position);
	const auto changed = (_over != over);
	if (changed || _overClose != overClose) {
		_over = over;
		_overClose = overClose;
		update();
	}
	if (changed) {
		schedulePreview();
	}
}

void Tabs::clearOver() {
	hidePreview();
	if (_over >= 0) {
		_over = -1;
		_overClose = false;
		update();
	}
}

void Tabs::schedulePreview() {
	const auto shown = (_preview != nullptr);
	hidePreview();
	const auto peer = (_over >= 0) ? _tabs[_over].peer : nullptr;
	if (peer
		&& peer != _current
		&& Enabled(Option::ChatTabPreview)
		&& !IsChatLocked(peer)
		&& !IsChatHidden(peer)) {
		_previewTimer.callOnce(shown ? kPreviewSwitchDelay : kPreviewDelay);
	}
}

void Tabs::showPreview() {
	const auto parent = parentWidget();
	const auto peer = (_over >= 0) ? _tabs[_over].peer : nullptr;
	if (!peer || !parent || _dragged || _pressed >= 0 || !isVisible()) {
		return;
	}
	const auto top = y() + height();
	const auto width = st::previewMenu.menu.widthMin;
	const auto height = std::min(
		st::previewMenu.maxHeight,
		parent->height() - top - kPreviewSkip);
	const auto right = parent->width() - width - kPreviewSkip;
	if (height < kPreviewMinHeight || right < kPreviewSkip) {
		return;
	}
	_preview = HistoryView::MakePassiveChatPreview(
		parent,
		peer->owner().history(peer),
		height);
	_preview->move(
		std::clamp(x() + _tabs[_over].rect.x(), kPreviewSkip, right),
		top);
	_preview->show();
	_preview->raise();
}

void Tabs::hidePreview() {
	_previewTimer.cancel();
	_preview = nullptr;
}

void Tabs::mouseMoveEvent(QMouseEvent *e) {
	const auto left = (e->buttons() & Qt::LeftButton);
	if (_dragged) {
		if (left) {
			updateDrag(e->pos().x());
			return;
		}
		// The release went somewhere else.
		finishDrag();
	} else if (left
		&& _pressed >= 0
		&& !_pressedClose
		&& _tabs[_pressed].peer
		&& (std::abs(e->pos().x() - _pressPosition.x())
			>= kDragThreshold)) {
		const auto &tab = _tabs[_pressed];
		_dragShift = _pressPosition.x() - displayLeft(tab);
		_dragReordered = false;
		_dragLeft = displayLeft(tab);
		_dragged = tab.peer;
		updateDrag(e->pos().x());
		return;
	}
	updateOver(e->pos());
}

void Tabs::updateDrag(int x) {
	auto index = find(_dragged);
	if (index < 0) {
		_dragged = nullptr;
		return;
	}
	// Pinned tabs move among the pinned ones, grouped inside the group.
	const auto pinned = _tabs[index].pinned;
	const auto group = _tabs[index].group;
	const auto same = [&](int i) {
		return _tabs[i].peer
			&& (_tabs[i].pinned == pinned)
			&& (_tabs[i].group == group);
	};
	const auto width = _tabs[index].rect.width();
	auto from = index;
	while (from > 0 && same(from - 1)) {
		--from;
	}
	auto till = index + 1;
	while (till < int(_tabs.size()) && same(till)) {
		++till;
	}
	const auto min = _tabs[from].rect.x();
	const auto max = _tabs[till - 1].rect.x()
		+ _tabs[till - 1].rect.width()
		- width;
	_dragLeft = std::clamp(x - _dragShift, min, std::max(min, max));

	const auto swapWithNext = [&](int first) {
		std::swap(_tabs[first], _tabs[first + 1]);
		_dragReordered = true;
		updatePositions(true);
	};
	const auto center = [&](int i) {
		return _tabs[i].rect.x() + _tabs[i].rect.width() / 2;
	};
	while (index + 1 < till && _dragLeft + width > center(index + 1)) {
		swapWithNext(index++);
	}
	while (index > from && _dragLeft < center(index - 1)) {
		swapWithNext(--index);
	}
	update();
}

void Tabs::finishDrag() {
	const auto index = find(_dragged);
	_dragged = nullptr;
	_pressed = -1;
	const auto reordered = std::exchange(_dragReordered, false);
	if (index < 0) {
		return;
	}
	const auto pinned = _tabs[index].pinned;
	const auto group = _tabs[index].group;
	animateFrom(_tabs[index], _dragLeft);
	update();
	if (!reordered) {
		return;
	}
	auto peers = Peers();
	auto ids = std::vector<PeerId>();
	for (const auto &tab : _tabs) {
		if (tab.peer && tab.pinned == pinned && tab.group == group) {
			peers.push_back(tab.peer);
			ids.push_back(tab.peer->id);
		}
	}
	if (pinned) {
		SavePins(&_controller->session(), std::move(ids));
	} else if (!group.isEmpty()) {
		UpdateGroup(&_controller->session(), group, [&](GroupData &data) {
			// The chats that can't be shown now stay at the end.
			for (const auto id : data.ids) {
				if (!ranges::contains(ids, id)) {
					ids.push_back(id);
				}
			}
			data.ids = ids;
		});
	} else {
		auto &shared = TabsFor(_controller);
		shared.other = std::move(peers);
		shared.changes.fire({});
	}
}

void Tabs::mousePressEvent(QMouseEvent *e) {
	if (_dragged) {
		return;
	}
	updateOver(e->pos());
	hidePreview();
	_pressed = _over;
	_pressedClose = _overClose;
	_pressPosition = e->pos();
}

void Tabs::mouseReleaseEvent(QMouseEvent *e) {
	if (_dragged) {
		if (e->button() == Qt::LeftButton) {
			finishDrag();
			updateOver(e->pos());
		}
		return;
	}
	const auto pressed = std::exchange(_pressed, -1);
	if (pressed < 0 || pressed != _over) {
		return;
	}
	if (!_tabs[pressed].peer) {
		if (e->button() == Qt::LeftButton) {
			const auto id = _tabs[pressed].group;
			UpdateGroup(&_controller->session(), id, [](GroupData &group) {
				group.folded = !group.folded;
			});
		}
		return;
	}
	if (e->button() == Qt::MiddleButton
		|| (e->button() == Qt::LeftButton && _overClose)) {
		close(pressed);
	} else if (e->button() == Qt::LeftButton) {
		const auto peer = _tabs[pressed].peer;
		if (peer != _current) {
			_controller->showPeerHistory(
				peer,
				Window::SectionShow::Way::ClearStack);
		}
	}
}

void Tabs::contextMenuEvent(QContextMenuEvent *e) {
	const auto index = indexAt(e->pos());
	if (_dragged
		|| index < 0
		|| !_controller->windowId().hasChatsList()) {
		return;
	}
	_pressed = -1;
	hidePreview();
	_menu = base::make_unique_q<Ui::PopupMenu>(
		this,
		st::popupMenuWithIcons);
	if (_tabs[index].peer) {
		fillTabMenu(_tabs[index]);
	} else {
		fillGroupMenu(_tabs[index]);
	}
	_menu->popup(e->globalPos());
	e->accept();
}

void Tabs::fillTabMenu(const Tab &tab) {
	const auto controller = _controller;
	const auto peer = not_null(tab.peer);
	if (tab.pinned) {
		_menu->addAction(Opal::Tr(u"Unpin tab"_q), [=] {
			UnpinTab(peer);
		}, &st::menuIconUnpin);
	} else {
		_menu->addAction(Opal::Tr(u"Pin tab"_q), [=] {
			PinTab(peer);
		}, &st::menuIconPin);
	}

	const auto create = [=] {
		const auto used = int(LoadGroups(&controller->session()).size());
		const auto group = GroupData{
			.id = QString::number(base::RandomValue<uint64>(), 16),
			.color = used % int(GroupColors().size()),
		};
		controller->show(Box(EditGroupBox, group, [=](GroupData result) {
			MoveToGroup(peer, std::move(result));
		}));
	};
	auto others = std::vector<GroupData>();
	for (const auto &group : TabsFor(controller).groups) {
		if (group.data.id != tab.group) {
			others.push_back(group.data);
		}
	}
	if (others.empty()) {
		_menu->addAction(
			Opal::Tr(u"New tab group\u2026"_q),
			create,
			&st::menuIconAddToFolder);
	} else {
		auto submenu = std::make_unique<Ui::PopupMenu>(
			_menu.get(),
			st::popupMenuWithIcons);
		for (const auto &group : others) {
			submenu->addAction(group.name, [=] {
				MoveToGroup(peer, group);
			}, &st::menuIconGroups);
		}
		submenu->addSeparator();
		submenu->addAction(
			Opal::Tr(u"New tab group\u2026"_q),
			create,
			&st::menuIconAddToFolder);
		_menu->addAction(
			Opal::Tr(u"Move to group"_q),
			std::move(submenu),
			&st::menuIconAddToFolder);
	}
	if (!tab.group.isEmpty()) {
		_menu->addAction(Opal::Tr(u"Remove from group"_q), [=] {
			RemoveFromGroup(peer);
		}, &st::menuIconRemove);
	}
	if (HasClosedTabs(controller)) {
		_menu->addAction(Opal::Tr(u"Reopen closed tab"_q), [=] {
			ReopenClosedTab(controller);
		}, &st::menuIconRestore);
	}
}

void Tabs::fillGroupMenu(const Tab &tab) {
	const auto controller = _controller;
	const auto session = &controller->session();
	const auto id = tab.group;
	_menu->addAction(Opal::Tr(u"Edit group\u2026"_q), [=] {
		const auto groups = LoadGroups(session);
		const auto i = ranges::find(groups, id, &GroupData::id);
		if (i == end(groups)) {
			return;
		}
		controller->show(Box(EditGroupBox, *i, [=](GroupData result) {
			UpdateGroup(session, id, [&](GroupData &group) {
				group.name = result.name;
				group.color = result.color;
			});
		}));
	}, &st::menuIconEdit);
	_menu->addAction(Opal::Tr(u"Ungroup tabs"_q), [=] {
		UpdateGroup(session, id, [](GroupData &group) {
			group.ids.clear();
		});
	}, &st::menuIconRemove);
	_menu->addAction(Opal::Tr(u"Close group"_q), [=] {
		closeGroup(id);
	}, &st::menuIconDelete);
}

void Tabs::leaveEventHook(QEvent *e) {
	if (!_dragged) {
		clearOver();
	}
}

} // namespace

void SetupChatTabs(
		not_null<Ui::RpWidget*> parent,
		not_null<Ui::RpWidget*> messages,
		not_null<Window::SessionController*> controller,
		rpl::producer<int> topSkip) {
	// Inside the message list: the chat widget hides its own children
	// while it animates and only shows back the ones it knows.
	const auto tabs = Ui::CreateChild<Tabs>(messages.get(), controller);
	rpl::combine(
		messages->sizeValue(),
		tabs->hasContent(),
		std::move(topSkip)
	) | rpl::on_next([=](QSize size, bool content, int top) {
		tabs->setAvailableWidth(size.width() - st::lineWidth * 8);
		tabs->move(0, top);
		tabs->setVisible(content);
		tabs->raise();
	}, tabs->lifetime());
}

bool HasClosedTabs(not_null<Window::SessionController*> controller) {
	const auto &shared = TabsFor(controller);
	return Enabled(Option::ChatTabs)
		&& ranges::any_of(shared.closed, [&](const ClosedTab &tab) {
			return !shared.contains(tab.peer) && !IsChatHidden(tab.peer);
		});
}

bool ReopenClosedTab(not_null<Window::SessionController*> controller) {
	if (!Enabled(Option::ChatTabs)) {
		return false;
	}
	auto &shared = TabsFor(controller);
	while (!shared.closed.empty()) {
		const auto tab = shared.closed.back();
		shared.closed.pop_back();
		if (shared.contains(tab.peer) || IsChatHidden(tab.peer)) {
			continue;
		}
		// Into its group, if the group is still there, or else the strip
		// puts it in the old place once the chat is shown.
		if (!tab.group.isEmpty()) {
			UpdateGroup(&controller->session(), tab.group, [&](
					GroupData &group) {
				const auto index = std::clamp(
					tab.index,
					0,
					int(group.ids.size()));
				group.ids.insert(begin(group.ids) + index, tab.peer->id);
			});
		}
		if (!shared.contains(tab.peer)) {
			shared.reopening = tab;
		}
		controller->showPeerHistory(
			tab.peer,
			Window::SectionShow::Way::ClearStack);
		return true;
	}
	return false;
}

} // namespace Opal
