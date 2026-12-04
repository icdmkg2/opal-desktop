/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_chat_tabs.h"
#include "base/flat_map.h"

#include "data/data_peer.h"
#include "data/data_thread.h"
#include "dialogs/dialogs_key.h"
#include "history/history.h"
#include "main/main_session.h"
#include "opal/opal_chat_lock.h"
#include "opal/opal_settings.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "window/window_session_controller.h"
#include "styles/style_widgets.h"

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

// Chat sections are created anew for every chat, so the open tabs live
// with the window, and each strip only shows them.
struct SharedTabs {
	std::vector<not_null<PeerData*>> peers;
	rpl::event_stream<> changes;
};

base::flat_map<
	not_null<Window::SessionController*>,
	SharedTabs*> AllTabs;

[[nodiscard]] SharedTabs &TabsFor(
		not_null<Window::SessionController*> controller) {
	auto i = AllTabs.find(controller);
	if (i == end(AllTabs)) {
		const auto state = controller->lifetime().make_state<SharedTabs>();
		i = AllTabs.emplace(controller, state).first;
		controller->lifetime().add([=] {
			AllTabs.remove(controller);
		});
	}
	return *i->second;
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
	void leaveEventHook(QEvent *e) override;

private:
	struct Tab {
		not_null<PeerData*> peer;
		Ui::PeerUserpicView userpic;
		QRect rect;
	};

	void activate(PeerData *peer);
	void close(int index);
	void sync();
	void relayout();
	[[nodiscard]] QRect closeRect(const Tab &tab) const;
	[[nodiscard]] int tabWidth(not_null<PeerData*> peer) const;

	const not_null<Window::SessionController*> _controller;
	std::vector<Tab> _tabs;
	PeerData *_current = nullptr;
	int _available = 0;
	int _over = -1;
	int _pressed = -1;
	bool _overClose = false;
	rpl::variable<bool> _hasContent = false;

};

Tabs::Tabs(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: RpWidget(parent)
, _controller(controller) {
	setMouseTracking(true);
	setCursor(style::cur_pointer);
	controller->activeChatValue(
	) | rpl::on_next([=](Dialogs::Key key) {
		const auto history = key.owningHistory();
		activate(history ? history->peer.get() : nullptr);
	}, lifetime());
	TabsFor(controller).changes.events(
	) | rpl::on_next([=] {
		sync();
	}, lifetime());
	controller->session().downloaderTaskFinished(
	) | rpl::on_next([=] {
		update();
	}, lifetime());
	EnabledValue(Option::ChatTabs) | rpl::on_next([=] {
		relayout();
	}, lifetime());
}

int Tabs::tabWidth(not_null<PeerData*> peer) const {
	const auto name = std::min(
		st::semiboldFont->width(peer->name()),
		kMaxName);
	return kPadding + kUserpic + kPadding + name + kPadding + kClose
		+ kPadding;
}

QRect Tabs::closeRect(const Tab &tab) const {
	return QRect(
		tab.rect.x() + tab.rect.width() - kPadding - kClose,
		tab.rect.y() + (kHeight - kClose) / 2,
		kClose,
		kClose);
}

void Tabs::activate(PeerData *peer) {
	if (peer && IsChatHidden(peer)) {
		peer = nullptr;
	}
	_current = peer;
	auto &shared = TabsFor(_controller);
	if (peer && !ranges::contains(shared.peers, not_null(peer))) {
		shared.peers.push_back(peer);
		if (int(shared.peers.size()) > kMaxTabs) {
			shared.peers.erase(begin(shared.peers));
		}
		shared.changes.fire({});
	}
	sync();
}

void Tabs::sync() {
	const auto &peers = TabsFor(_controller).peers;
	auto now = std::vector<Tab>();
	now.reserve(peers.size());
	for (const auto &peer : peers) {
		const auto i = ranges::find(_tabs, peer, &Tab::peer);
		now.push_back((i != end(_tabs))
			? std::move(*i)
			: Tab{ .peer = peer });
	}
	_tabs = std::move(now);
	_over = -1;
	relayout();
}

void Tabs::close(int index) {
	if (index < 0 || index >= int(_tabs.size())) {
		return;
	}
	const auto peer = _tabs[index].peer;
	auto &shared = TabsFor(_controller);
	shared.peers.erase(
		ranges::remove(shared.peers, peer),
		end(shared.peers));
	shared.changes.fire({});
	if (peer == _current && !shared.peers.empty()) {
		const auto next = shared.peers[
			std::min(index, int(shared.peers.size()) - 1)];
		_controller->showPeerHistory(
			next,
			Window::SectionShow::Way::ClearStack);
	}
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

void Tabs::relayout() {
	// Drop the oldest tabs that don't fit, never the current one.
	const auto fits = [&] {
		auto total = kSkip;
		for (const auto &tab : _tabs) {
			total += tabWidth(tab.peer) + kSkip;
		}
		return total <= _available;
	};
	while (_tabs.size() > 1 && _available > 0 && !fits()) {
		const auto i = ranges::find_if(_tabs, [&](const Tab &tab) {
			return tab.peer.get() != _current;
		});
		if (i == end(_tabs)) {
			break;
		}
		auto &shared = TabsFor(_controller).peers;
		shared.erase(ranges::remove(shared, i->peer), end(shared));
		_tabs.erase(i);
	}
	auto x = kSkip;
	for (auto &tab : _tabs) {
		const auto w = tabWidth(tab.peer);
		tab.rect = QRect(x, kTop, w, kHeight);
		x += w + kSkip;
	}
	const auto show = Enabled(Option::ChatTabs)
		&& (_tabs.size() > 1)
		&& (_current != nullptr);
	resize(std::max(x, 1), kTop + kHeight + kSkip);
	_hasContent = show;
	update();
}

void Tabs::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto radius = kHeight / 2.;
	for (auto i = 0; i != int(_tabs.size()); ++i) {
		auto &tab = _tabs[i];
		const auto current = (tab.peer.get() == _current);
		const auto over = (i == _over);
		auto bg = current
			? st::activeButtonBg->c
			: over
			? st::windowBgOver->c
			: st::windowBg->c;
		if (!current) {
			bg.setAlphaF(0.9);
		}
		p.setPen(current ? Qt::NoPen : QPen(st::shadowFg));
		p.setBrush(bg);
		p.drawRoundedRect(QRectF(tab.rect).marginsRemoved(
			{ 0.5, 0.5, 0.5, 0.5 }), radius, radius);

		tab.peer->paintUserpic(
			p,
			tab.userpic,
			tab.rect.x() + kPadding,
			tab.rect.y() + (kHeight - kUserpic) / 2,
			kUserpic);

		const auto fg = current ? st::activeButtonFg : st::windowFg;
		const auto textLeft = tab.rect.x() + kPadding + kUserpic + kPadding;
		const auto textWidth = closeRect(tab).x() - kPadding - textLeft;
		p.setPen(fg);
		p.setFont(st::semiboldFont);
		p.drawText(
			textLeft,
			tab.rect.y()
				+ (kHeight - st::semiboldFont->height) / 2
				+ st::semiboldFont->ascent,
			st::semiboldFont->elided(tab.peer->name(), textWidth));

		// A small cross, brighter when hovered.
		const auto close = closeRect(tab);
		auto pen = QPen(current
			? st::activeButtonFg->c
			: st::windowSubTextFg->c);
		pen.setWidthF((over && _overClose) ? 2. : 1.5);
		if (!(over && _overClose)) {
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
}

void Tabs::mouseMoveEvent(QMouseEvent *e) {
	auto over = -1;
	auto overClose = false;
	for (auto i = 0; i != int(_tabs.size()); ++i) {
		if (_tabs[i].rect.contains(e->pos())) {
			over = i;
			overClose = closeRect(_tabs[i]).marginsAdded(
				{ 4, 4, 4, 4 }).contains(e->pos());
		}
	}
	if (_over != over || _overClose != overClose) {
		_over = over;
		_overClose = overClose;
		update();
	}
}

void Tabs::mousePressEvent(QMouseEvent *e) {
	_pressed = _over;
}

void Tabs::mouseReleaseEvent(QMouseEvent *e) {
	const auto pressed = std::exchange(_pressed, -1);
	if (pressed < 0 || pressed != _over) {
		return;
	}
	if (e->button() == Qt::MiddleButton
		|| (e->button() == Qt::LeftButton && _overClose)) {
		close(pressed);
	} else if (e->button() == Qt::LeftButton) {
		const auto peer = _tabs[pressed].peer;
		if (peer.get() != _current) {
			_controller->showPeerHistory(
				peer,
				Window::SectionShow::Way::ClearStack);
		}
	}
}

void Tabs::leaveEventHook(QEvent *e) {
	if (_over >= 0) {
		_over = -1;
		_overClose = false;
		update();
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

} // namespace Opal
