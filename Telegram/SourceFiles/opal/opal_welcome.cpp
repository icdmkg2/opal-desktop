/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_welcome.h"
#include "opal/opal_lang.h"

#include "base/call_delayed.h"
#include "base/weak_ptr.h"
#include "core/application.h"
#include "lottie/lottie_icon.h"
#include "opal/opal_colors.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"
#include "opal/opal_version.h"
#include "settings/sections/settings_opal.h"
#include "ui/effects/animations.h"
#include "ui/emoji_config.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/style/style_core.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"

#include <QtGui/QPainterPath>
#include <QtGui/QRadialGradient>

namespace Opal {
namespace {

// Raise to show the tour again after an update with new features.
constexpr auto kWelcomeVersion = 1;

constexpr auto kWidth = 460;
constexpr auto kHeight = 548;
constexpr auto kHero = 166;
constexpr auto kSticker = 112;
constexpr auto kSide = 22;
constexpr auto kRowsTop = kHero + 12;
constexpr auto kRowHeight = 64;
constexpr auto kFooter = 88;
constexpr auto kBlock = 66;

constexpr auto kNext = 1;
constexpr auto kSecondary = 2;
constexpr auto kSticker_ = 3;
constexpr auto kDot = 100;
constexpr auto kToggle = 200;
constexpr auto kSwatch = 300;
constexpr auto kTheme = 400;
constexpr auto kBubble = 500;

constexpr auto kBubbleRadii = std::array{ 4, 18, 24 };

constexpr auto kGhostOptions = std::array{
	Option::GhostReadReceipts,
	Option::GhostTyping,
	Option::GhostOnline,
	Option::GhostStories,
};

const auto kLastSeenKey = u"last_seen_version"_q;

[[nodiscard]] QString Key() {
	return u"welcome_version"_q;
}

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] style::font Font(int size, bool semibold) {
	const auto &base = semibold ? st::semiboldFont : st::normalFont;
	return style::font(S(size), base->flags(), base->family());
}

struct Feature {
	QString emoji;
	QString title;
	QString text;
	bool shy = false; // The monkey hides its eyes over it (or when on).
	Fn<bool()> on; // Set for switches.
	Fn<void()> toggle;
	bool needsNight = false; // Turning it on switches to night mode.
};

struct Page {
	QString sticker;
	QString title;
	QString subtitle;
	std::vector<Feature> features;
	bool monkey = false; // The sticker covers its eyes instead of playing.
	bool custom = false; // Color, theme and bubble pickers above the rows.
};

[[nodiscard]] Feature Switch(
		QString emoji,
		QString title,
		QString text,
		Option option) {
	return {
		.emoji = std::move(emoji),
		.title = title,
		.text = text,
		.on = [=] { return Enabled(option); },
		.toggle = [=] { SetEnabled(option, !Enabled(option)); },
	};
}

[[nodiscard]] std::vector<Page> Pages() {
	auto ghost = Feature{
		.emoji = u"👻"_q,
		.title = Opal::Tr(u"Ghost mode"_q),
		.text = Opal::Tr(u"Hide read receipts, typing and online status."_q),
		.shy = true,
		.on = [] {
			return ranges::all_of(kGhostOptions, [](Option option) {
				return Enabled(option);
			});
		},
	};
	ghost.toggle = [on = ghost.on] {
		const auto value = !on();
		for (const auto option : kGhostOptions) {
			SetEnabled(option, value);
		}
	};
	auto amoled = Switch(
		u"🌙"_q,
		Opal::Tr(u"AMOLED black"_q),
		Opal::Tr(u"Pure black night mode, switches to night if needed."_q),
		Option::AmoledBlack);
	amoled.needsNight = true;
	const auto info = [](
			QString emoji,
			QString title,
			QString text,
			bool shy = false) {
		return Feature{
			.emoji = std::move(emoji),
			.title = title,
			.text = text,
			.shy = shy,
		};
	};
	return {
		{
			.sticker = u"greeting"_q,
			.title = Opal::Tr(u"Welcome to Opal"_q),
			.subtitle = Opal::Tr(u"Everything you love about Telegram, plus tools for "
				"privacy, speed and style. Here is a quick look."_q),
			.features = {
				info(u"👻"_q, Opal::Tr(u"Private by design"_q),
					Opal::Tr(u"Ghost mode, kept deleted messages, locked chats."_q)),
				info(u"🔎"_q, Opal::Tr(u"Faster everywhere"_q),
					Opal::Tr(u"A command palette, chat tabs and text snippets."_q)),
				info(u"🎨"_q, Opal::Tr(u"Looks the way you want"_q),
					Opal::Tr(u"Liquid glass, your own colors and a live aurora."_q)),
				info(u"🧰"_q, Opal::Tr(u"Power tools built in"_q),
					Opal::Tr(u"Media downloads, chat stats, inline answers."_q)),
			},
		},
		{

			.sticker = u"cloud_password/password_input"_q,
			.title = Opal::Tr(u"Privacy, your way"_q),
			.subtitle = Opal::Tr(u"Decide what others can see, and keep what "
				"matters to you."_q),
			.features = {
				info(u"👻"_q, Opal::Tr(u"Ghost mode"_q),
					Opal::Tr(u"Read, type and watch stories without being seen."_q),
					true),
				info(u"🗂"_q, Opal::Tr(u"Deleted and edited messages"_q),
					Opal::Tr(u"Removed messages and earlier edits stay with you."_q)),
				info(u"🔒"_q, Opal::Tr(u"Hidden and locked chats"_q),
					Opal::Tr(u"Hide chats from the list or lock them with a code."_q),
					true),
				info(u"🔗"_q, Opal::Tr(u"Clean links"_q),
					Opal::Tr(u"Tracking parameters are cut from links you send."_q)),
			},
			.monkey = true,
		},
		{

			.sticker = u"search"_q,
			.title = Opal::Tr(u"Move faster"_q),
			.subtitle = Opal::Tr(u"Shortcuts that take you anywhere in a couple "
				"of keys."_q),
			.features = {
				info(u"🔎"_q, Opal::Tr(u"Command palette"_q),
					Opal::Tr(u"Press Ctrl+K to jump to any chat, action or setting."_q)),
				info(u"💬"_q, Opal::Tr(u"Chat tabs"_q),
					Opal::Tr(u"Keep the chats you are working in one click away."_q)),
				info(u"✍"_q, Opal::Tr(u"Text snippets"_q),
					Opal::Tr(u"Save replies you type often and insert them fast."_q)),
				info(u"⭐"_q, Opal::Tr(u"Bookmarks and folder presets"_q),
					Opal::Tr(u"Star messages for later, set up folders in a tap."_q)),
			},
		},
		{

			.sticker = u"palette"_q,
			.title = Opal::Tr(u"Your style"_q),
			.subtitle = Opal::Tr(u"An interface that feels light, modern and "
				"personal."_q),
			.features = {
				info(u"🫧"_q, Opal::Tr(u"Liquid glass"_q),
					Opal::Tr(u"Frosted panels and bars over your wallpaper."_q)),
				info(u"🎨"_q, Opal::Tr(u"Colors and themes"_q),
					Opal::Tr(u"Pick accent and bubble colors, share them as a theme."_q)),
				info(u"🌌"_q, Opal::Tr(u"Animated aurora"_q),
					Opal::Tr(u"Soft moving light behind your chats."_q)),
				info(u"✨"_q, Opal::Tr(u"Icon packs and bubble shapes"_q),
					Opal::Tr(u"Swap icon styles, round or sharpen the corners."_q)),
			},
		},
		{

			.sticker = u"stats"_q,
			.title = Opal::Tr(u"Power tools"_q),
			.subtitle = Opal::Tr(u"The little extras that save time every day."_q),
			.features = {
				info(u"📥"_q, Opal::Tr(u"Download all media"_q),
					Opal::Tr(u"Save every photo and video from a chat at once."_q)),
				info(u"📊"_q, Opal::Tr(u"Chat stats"_q),
					Opal::Tr(u"See who talks the most and when, in any chat."_q)),
				info(u"💡"_q, Opal::Tr(u"Inline answers"_q),
					Opal::Tr(u"Type a sum, a unit or a currency, get the result."_q)),
				info(u"🎧"_q, Opal::Tr(u"Playback speed"_q),
					Opal::Tr(u"Default speeds for voice messages and videos."_q)),
			},
		},
		{

			.sticker = u"chat/sparkles_emoji"_q,
			.title = Opal::Tr(u"Pick your look"_q),
			.subtitle = Opal::Tr(u"Try a few, the app changes as you click."_q),
			.features = {
				Switch(
					u"🫧"_q,
					Opal::Tr(u"Glass panels"_q),
					Opal::Tr(u"Frosted chat list, bars and menus."_q),
					Option::GlassPanels),
			},
			.custom = true,
		},
		{
			.sticker = u"winners"_q,
			.title = Opal::Tr(u"You’re all set"_q),
			.subtitle = Opal::Tr(u"Choose what to turn on before you start chatting."_q),
			.features = {
				ghost,
				Switch(
					u"💬"_q,
					Opal::Tr(u"Chat tabs"_q),
					Opal::Tr(u"Tabs for your open chats above the messages."_q),
					Option::ChatTabs),
				Switch(
					u"🌌"_q,
					Opal::Tr(u"Animated aurora"_q),
					Opal::Tr(u"Moving light behind the chat wallpaper."_q),
					Option::AnimatedAurora),
				amoled,
			},
		},
	};
}

// Shown once after an update to this version, never on a fresh install.
constexpr auto kWhatsNewFor = "1.2";

[[nodiscard]] std::vector<Page> WhatsNewPages() {
	const auto info = [](
			QString emoji,
			QString title,
			QString text) {
		return Feature{ .emoji = std::move(emoji), .title = title, .text = text };
	};
	return {
		{
			.sticker = u"greeting"_q,
			.title = Opal::Tr(u"What's new in Opal 1.2"_q),
			.subtitle = Opal::Tr(u"Keep what matters, safely, wherever you are."_q),
			.features = {
				info(u"🔒"_q, Opal::Tr(u"Message vault"_q),
					Opal::Tr(u"Save any message to an encrypted copy on this PC."_q)),
				info(u"☁"_q, Opal::Tr(u"Cloud backup"_q),
					Opal::Tr(u"End-to-end encrypted, log in with Telegram."_q)),
				info(u"👻"_q, Opal::Tr(u"Ghost mode per chat"_q),
					Opal::Tr(u"Pick reads, typing or stories, or exempt a chat."_q)),
				info(u"📁"_q, Opal::Tr(u"Backup files"_q),
					Opal::Tr(u"Everything Opal keeps in one file, with a password."_q)),
			},
		},
		{
			.sticker = u"search"_q,
			.title = Opal::Tr(u"Get more done"_q),
			.subtitle = Opal::Tr(u"Ctrl+K knows about your selection now."_q),
			.features = {
				info(u"📨"_q, Opal::Tr(u"Act on selected messages"_q),
					Opal::Tr(u"Forward, translate, copy or vault from the palette."_q)),
				info(u"✅"_q, Opal::Tr(u"Select chats"_q),
					Opal::Tr(u"Mute, archive, read or file many chats at once."_q)),
				info(u"📊"_q, Opal::Tr(u"Deep stats"_q),
					Opal::Tr(u"When people write, top words, reply times."_q)),
				info(u"🎨"_q, Opal::Tr(u"Theme preview"_q),
					Opal::Tr(u"Try a store theme before keeping it."_q)),
			},
		},
		{

			.sticker = u"palette"_q,
			.title = Opal::Tr(u"Your look, your hours"_q),
			.subtitle = Opal::Tr(u"Turn these on now or later in Opal Preferences."_q),
			.features = {
				Switch(
					u"⏰"_q,
					Opal::Tr(u"Night mode on a schedule"_q),
					Opal::Tr(u"Dark from 21:00 to 07:00, times are adjustable."_q),
					Option::NightSchedule),
				Switch(
					u"💬"_q,
					Opal::Tr(u"Compact density"_q),
					Opal::Tr(u"Shorter chat rows and tighter messages."_q),
					Option::CompactDensity),
			},
		},
	};
}

// The hero gradient: the accent color, turning a little on each page.
[[nodiscard]] std::pair<QColor, QColor> HeroColors(float64 position) {
	auto h = 0, s = 0, v = 0;
	st::activeButtonBg->c.getHsv(&h, &s, &v);
	if (h < 0) {
		h = 250;
	}
	s = std::max(s, 140);
	v = std::clamp(v, 170, 235);
	// A gentle swing around the accent, so warm accents stay warm.
	const auto hue = (int(std::lround(h + (position - 3.) * 5.)) + 360) % 360;
	return {
		QColor::fromHsv(hue, s, v),
		QColor::fromHsv((hue + 30) % 360, std::min(s + 30, 255), v * 3 / 4),
	};
}

class Tour final : public Ui::RpWidget {
public:
	Tour(
		QWidget *parent,
		std::vector<Page> pages,
		bool whatsNew,
		Fn<void()> close,
		Fn<void()> preferences,
		Fn<void()> toggleNight);

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;
	void keyPressEvent(QKeyEvent *e) override;

private:
	struct Hit {
		QRect rect;
		int id = 0;
	};
	struct Pickers {
		std::vector<QRect> swatches;
		std::vector<QRect> themes;
		std::vector<QRect> bubbles;
		std::array<int, 3> labels = {};
	};

	void go(int page);
	void next();
	void activate(int id);
	[[nodiscard]] float64 position() const;
	[[nodiscard]] bool last() const;
	[[nodiscard]] QString primaryText() const;
	[[nodiscard]] QString secondaryText() const;
	[[nodiscard]] std::vector<Hit> hits() const;
	[[nodiscard]] int hitAt(QPoint point) const;
	[[nodiscard]] int rowAt(QPoint point) const;
	[[nodiscard]] bool finalPage(int index) const;
	[[nodiscard]] QRect rowRect(int page, int index) const;
	[[nodiscard]] int rowOffset(int page) const;
	[[nodiscard]] QRect stickerRect(int page, int shift) const;
	[[nodiscard]] QRect progressRect(int index) const;
	[[nodiscard]] Pickers pickers(int shift) const;

	[[nodiscard]] Lottie::Icon *sticker(int index);
	void updateHero();
	void playSticker();
	void updateMonkey();
	void reactToPage();

	void paintHero(QPainter &p, float64 position);
	void paintHeroContent(QPainter &p, int index, float64 opacity, int shift);
	void paintPage(QPainter &p, int index, float64 opacity, int shift);
	void paintPickers(QPainter &p, int index, int shift);
	void paintFooter(QPainter &p, float64 position);

	const std::vector<Page> _pages;
	const bool _whatsNew = false;
	const Fn<void()> _close;
	const Fn<void()> _preferences;
	const Fn<void()> _toggleNight;
	std::vector<std::unique_ptr<Lottie::Icon>> _stickers;
	int _page = 0;
	int _over = 0;
	int _overRow = -1;
	Ui::Animations::Simple _slide;
	Ui::Animations::Basic _ambient;
	crl::time _started = 0;

};

Tour::Tour(
	QWidget *parent,
	std::vector<Page> pages,
	bool whatsNew,
	Fn<void()> close,
	Fn<void()> preferences,
	Fn<void()> toggleNight)
: RpWidget(parent)
, _pages(std::move(pages))
, _whatsNew(whatsNew)
, _close(std::move(close))
, _preferences(std::move(preferences))
, _toggleNight(std::move(toggleNight))
, _ambient([=] { updateHero(); })
, _started(crl::now()) {
	_stickers.resize(_pages.size());
	resize(S(kWidth), S(kHeight));
	setMouseTracking(true);
	setFocusPolicy(Qt::StrongFocus);
	_ambient.start();

	// Accent, night mode and AMOLED all repaint the whole tour.
	style::PaletteChanged() | rpl::on_next([=] {
		update();
	}, lifetime());

	// A moment after the box opens, the sticker says hello.
	base::call_delayed(350, this, [=] { reactToPage(); });
}

float64 Tour::position() const {
	return _slide.value(_page);
}

bool Tour::last() const {
	return (_page + 1 == int(_pages.size()));
}

QString Tour::primaryText() const {
	return last()
		? Opal::Tr(u"Start messaging"_q)
		: !_page
		? (_whatsNew ? Opal::Tr(u"Show me"_q) : Opal::Tr(u"Take the tour"_q))
		: Opal::Tr(u"Next"_q);
}

QString Tour::secondaryText() const {
	return !_page
		? Opal::Tr(u"Skip"_q)
		: last()
		? Opal::Tr(u"All preferences"_q)
		: Opal::Tr(u"Back"_q);
}

Lottie::Icon *Tour::sticker(int index) {
	if (index < 0 || index >= int(_pages.size())) {
		return nullptr;
	}
	auto &result = _stickers[index];
	if (!result && !_pages[index].sticker.isEmpty()) {
		result = Lottie::MakeIcon({
			.name = _pages[index].sticker,
			.sizeOverride = QSize(S(kSticker), S(kSticker)),
			.limitFps = true,
		});
		if (!result->valid()) {
			result = nullptr;
		}
	}
	return result.get();
}

void Tour::updateHero() {
	update(0, 0, width(), S(kHero));
}

void Tour::playSticker() {
	const auto icon = sticker(_page);
	if (!icon) {
		return;
	}
	if (_pages[_page].monkey) {
		// A quick peek through the fingers, then back.
		const auto count = icon->framesCount();
		icon->animate([=] { updateHero(); }, count / 2, count - 1);
		return;
	}
	icon->animate([=] { updateHero(); }, 0, icon->framesCount() - 1);
}

void Tour::updateMonkey() {
	const auto &page = _pages[_page];
	const auto icon = sticker(_page);
	if (!page.monkey || !icon) {
		return;
	}
	auto covered = false;
	for (auto i = 0; i != int(page.features.size()); ++i) {
		const auto &feature = page.features[i];
		if (feature.shy
			&& ((_overRow == i) || (feature.on && feature.on()))) {
			covered = true;
		}
	}
	const auto from = icon->frameIndex();
	const auto to = covered ? (icon->framesCount() / 2 - 1) : 0;
	if (from != to) {
		icon->animate([=] { updateHero(); }, from, to);
	}
}

void Tour::reactToPage() {
	if (_pages[_page].monkey) {
		if (const auto icon = sticker(_page)) {
			icon->jumpTo(0, [=] { updateHero(); });
		}
		updateMonkey();
	} else {
		playSticker();
	}
}

void Tour::go(int page) {
	page = std::clamp(page, 0, int(_pages.size()) - 1);
	if (page == _page) {
		return;
	}
	const auto from = position();
	_page = page;
	_slide.start([=] { update(); }, from, page, 340, anim::easeOutCubic);
	const auto cursor = mapFromGlobal(QCursor::pos());
	_over = hitAt(cursor);
	_overRow = rowAt(cursor);
	reactToPage();
	update();
}

void Tour::next() {
	if (last()) {
		_close();
	} else {
		go(_page + 1);
	}
}

void Tour::activate(int id) {
	const auto &page = _pages[_page];
	if (id == kNext) {
		next();
	} else if (id == kSecondary) {
		if (!_page) {
			_close();
		} else if (last()) {
			const auto preferences = _preferences;
			_close();
			preferences();
		} else {
			go(_page - 1);
		}
	} else if (id == kSticker_) {
		playSticker();
	} else if (id >= kBubble) {
		Set(Number::BubbleRadius, kBubbleRadii[id - kBubble]);
		playSticker();
		update();
	} else if (id >= kTheme) {
		const auto night = (id - kTheme) == 1;
		if (Window::Theme::IsNightMode() != night) {
			_toggleNight();
		}
		playSticker();
	} else if (id >= kSwatch) {
		const auto index = id - kSwatch;
		SetCustomColorEverywhere(
			ColorSlot::Accent,
			index
				? std::make_optional(AccentPresets()[index - 1].accent)
				: std::nullopt);
		playSticker();
		update();
	} else if (id >= kToggle) {
		const auto &feature = page.features[id - kToggle];
		if (feature.toggle) {
			feature.toggle();
			if (feature.needsNight
				&& feature.on
				&& feature.on()
				&& !Window::Theme::IsNightMode()) {
				// AMOLED only changes the night palette, so show it.
				_toggleNight();
			}
			if (page.monkey) {
				updateMonkey();
			} else {
				playSticker();
			}
			update();
		}
	} else if (id >= kDot) {
		go(id - kDot);
	}
}

int Tour::rowOffset(int page) const {
	return _pages[page].custom ? 3 : 0;
}

bool Tour::finalPage(int index) const {
	return !_whatsNew && index + 1 == int(_pages.size());
}

QRect Tour::rowRect(int page, int index) const {
	if (finalPage(page)) {
		const auto gap = S(10);
		const auto left = S(kSide);
		const auto tileWidth = (width() - 2 * left - gap) / 2;
		return {
			left + (index % 2) * (tileWidth + gap),
			S(kRowsTop) + (index / 2) * S(118),
			tileWidth,
			S(108),
		};
	}
	index += rowOffset(page);
	return QRect(
		S(kSide) - S(10),
		S(kRowsTop) + index * S(kRowHeight),
		width() - 2 * (S(kSide) - S(10)),
		S(kRowHeight) - S(4));
}

QRect Tour::stickerRect(int page, int shift) const {
	if (finalPage(page)) {
		const auto side = S(96);
		return { (width() - side) / 2 + shift, S(3), side, side };
	}
	const auto size = S(kSticker);
	return QRect(
		width() - S(kSide) - size + shift,
		(S(kHero) - size) / 2,
		size,
		size);
}

QRect Tour::progressRect(int index) const {
	const auto count = int(_pages.size());
	const auto gap = S(5);
	const auto span = width() - 2 * S(kSide) + gap;
	const auto left = index * span / count;
	const auto right = (index + 1) * span / count;
	return { S(kSide) + left, height() - S(kFooter) + S(5),
		right - left - gap, S(20) };
}

Tour::Pickers Tour::pickers(int shift) const {
	auto result = Pickers();
	const auto left = S(kSide) + shift;
	const auto available = width() - 2 * S(kSide);
	const auto top = S(kRowsTop) - S(4);
	const auto height = S(36);
	for (auto i = 0; i != 3; ++i) {
		result.labels[i] = top + i * S(kBlock) + S(12);
	}
	const auto controls = [&](int block) {
		return top + block * S(kBlock) + S(22);
	};

	// The theme's own accent first, then the presets.
	const auto count = int(AccentPresets().size()) + 1;
	const auto size = S(34);
	const auto gap = (available - count * size) / std::max(count - 1, 1);
	for (auto i = 0; i != count; ++i) {
		result.swatches.push_back(QRect(
			left + i * (size + gap),
			controls(0) + (height - size) / 2,
			size,
			size));
	}

	const auto chips = [&](int block, int n, std::vector<QRect> &to) {
		const auto skip = S(10);
		const auto w = (available - (n - 1) * skip) / n;
		for (auto i = 0; i != n; ++i) {
			to.push_back(QRect(
				left + i * (w + skip),
				controls(block),
				w,
				height));
		}
	};
	chips(1, 2, result.themes);
	chips(2, int(kBubbleRadii.size()), result.bubbles);
	return result;
}

std::vector<Tour::Hit> Tour::hits() const {
	auto result = std::vector<Tour::Hit>();
	const auto center = height() - S(31);

	const auto font = Font(14, true);
	const auto primary = primaryText();
	const auto finish = finalPage(_page);
	const auto pw = finish ? width() - 2 * S(kSide) : font->width(primary) + S(48);
	const auto ph = S(40);
	const auto primaryRect = QRect(
		width() - S(kSide) - pw,
		center - ph / 2,
		pw,
		ph);
	result.push_back({ primaryRect, kNext });

	const auto secondary = secondaryText();
	const auto sw = font->width(secondary) + S(24);
	result.push_back({
		(finish
			? QRect((width() - sw) / 2, height() - S(kFooter + 38), sw, S(30))
			: QRect(primaryRect.x() - S(8) - sw, center - ph / 2, sw, ph)),
		kSecondary,
	});

	for (auto i = 0; i != int(_pages.size()); ++i) {
		result.push_back({ progressRect(i), kDot + i });
	}

	if (!_pages[_page].sticker.isEmpty()) {
		result.push_back({ stickerRect(_page, 0), kSticker_ });
	}

	const auto &page = _pages[_page];
	for (auto i = 0; i != int(page.features.size()); ++i) {
		if (page.features[i].toggle) {
			result.push_back({ rowRect(_page, i), kToggle + i });
		}
	}
	if (page.custom) {
		const auto all = pickers(0);
		for (auto i = 0; i != int(all.swatches.size()); ++i) {
			result.push_back({ all.swatches[i], kSwatch + i });
		}
		for (auto i = 0; i != int(all.themes.size()); ++i) {
			result.push_back({ all.themes[i], kTheme + i });
		}
		for (auto i = 0; i != int(all.bubbles.size()); ++i) {
			result.push_back({ all.bubbles[i], kBubble + i });
		}
	}
	return result;
}

int Tour::hitAt(QPoint point) const {
	for (const auto &hit : hits()) {
		if (hit.rect.contains(point)) {
			return hit.id;
		}
	}
	return 0;
}

int Tour::rowAt(QPoint point) const {
	const auto &page = _pages[_page];
	for (auto i = 0; i != int(page.features.size()); ++i) {
		if (rowRect(_page, i).contains(point)) {
			return i;
		}
	}
	return -1;
}

void Tour::mouseMoveEvent(QMouseEvent *e) {
	const auto over = hitAt(e->pos());
	if (_over != over) {
		_over = over;
		setCursor(over ? style::cur_pointer : style::cur_default);
		update();
	}
	const auto row = rowAt(e->pos());
	if (_overRow != row) {
		_overRow = row;
		if (_pages[_page].monkey) {
			updateMonkey();
		} else if (row >= 0) {
			// Each row the cursor visits gets a little reaction.
			const auto icon = sticker(_page);
			if (icon && !icon->animating()) {
				playSticker();
			}
		}
	}
}

void Tour::leaveEventHook(QEvent *e) {
	if (_over) {
		_over = 0;
		setCursor(style::cur_default);
		update();
	}
	if (_overRow >= 0) {
		_overRow = -1;
		updateMonkey();
	}
}

void Tour::mouseReleaseEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton) {
		return;
	}
	if (const auto id = hitAt(e->pos())) {
		activate(id);
	}
}

void Tour::keyPressEvent(QKeyEvent *e) {
	switch (e->key()) {
	case Qt::Key_Right:
	case Qt::Key_Return:
	case Qt::Key_Enter:
	case Qt::Key_Space:
		next();
		return;
	case Qt::Key_Left:
		go(_page - 1);
		return;
	}
	RpWidget::keyPressEvent(e);
}

void Tour::paintHero(QPainter &p, float64 position) {
	const auto hero = QRect(0, 0, width(), S(kHero));
	auto gradient = QLinearGradient(hero.topLeft(), hero.bottomRight());
	gradient.setColorAt(0., QColor(0x33, 0x20, 0x49));
	gradient.setColorAt(0.52, QColor(0x1C, 0x18, 0x2C));
	gradient.setColorAt(1., QColor(0x17, 0x34, 0x48));
	p.fillRect(hero, gradient);

	const auto t = (crl::now() - _started) / 1000.;
	const auto accent = HeroColors(position).first;
	auto glow = QRadialGradient(
		QPointF(width() * (0.77 + 0.06 * std::sin(t * 0.35)), S(40)),
		S(177));
	auto tint = accent;
	tint.setAlpha(96);
	glow.setColorAt(0., tint);
	tint.setAlpha(0);
	glow.setColorAt(1., tint);
	p.fillRect(hero, glow);

	p.save();
	p.translate(width() / 2., hero.height() * 0.43);
	p.rotate(-9.);
	p.setPen(QColor(0xDA, 0xC6, 0xFF, 46));
	p.drawEllipse(QRectF(-width() * 0.7, -S(40), width() * 1.4, S(88)));
	p.restore();
}

void Tour::paintHeroContent(
		QPainter &p,
		int index,
		float64 opacity,
		int shift) {
	const auto &page = _pages[index];
	const auto art = stickerRect(index, shift);
	const auto finish = finalPage(index);
	const auto left = S(kSide) + shift;
	const auto available = finish ? width() - 2 * S(kSide) : art.x() - left - S(12);
	p.setOpacity(opacity);

	const auto title = Font(26, true);
	p.setFont(title);
	p.setPen(QColor(0xF8, 0xF6, 0xFF));
	const auto heading = QRect(left, S(finish ? 94 : 23), available, S(62));
	const auto alignment = finish ? Qt::AlignHCenter : Qt::AlignLeft;
	auto bounds = QRect();
	p.drawText(
		heading,
		Qt::TextWordWrap | alignment | Qt::AlignTop,
		page.title,
		&bounds);

	p.setFont(Font(13, false));
	p.setPen(QColor(0xD6, 0xCB, 0xE7));
	const auto top = bounds.bottom() + S(10);
	p.drawText(
		QRect(left, top, available, S(kHero) - top - S(10)),
		Qt::TextWordWrap | alignment | Qt::AlignTop,
		page.subtitle);

	if (const auto icon = sticker(index)) {
		icon->paintInCenter(p, art);
	}
	p.setOpacity(1.);
}

void Tour::paintPickers(QPainter &p, int index, int shift) {
	const auto all = pickers(shift);
	const auto active = (index == _page);
	const auto left = S(kSide) + shift;
	const auto accent = QColor(st::activeButtonBg->c);

	const auto label = Font(12, true);
	p.setFont(label);
	p.setPen(st::windowSubTextFg);
	const auto titles = std::array{
		Opal::Tr(u"ACCENT COLOR"_q),
		u"THEME"_q,
		Opal::Tr(u"MESSAGE BUBBLES"_q),
	};
	for (auto i = 0; i != 3; ++i) {
		p.drawText(left, all.labels[i], titles[i]);
	}

	// Accent swatches.
	const auto &presets = AccentPresets();
	const auto custom = CustomColor(ColorSlot::Accent);
	for (auto i = 0; i != int(all.swatches.size()); ++i) {
		const auto rect = QRectF(all.swatches[i]);
		const auto color = i
			? presets[i - 1].accent
			: EffectiveColor(ColorSlot::Accent);
		const auto chosen = i
			? (custom && custom->rgb() == color.rgb())
			: !custom.has_value();
		const auto hovered = active && (_over == kSwatch + i);
		const auto inset = chosen ? S(5) : hovered ? S(1) : S(3);
		p.setPen(Qt::NoPen);
		if (chosen) {
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(color, S(2)));
			p.drawEllipse(rect.marginsRemoved({ 1., 1., 1., 1. }));
			p.setPen(Qt::NoPen);
		}
		if (i) {
			p.setBrush(color);
		} else {
			// The theme's own color: a rainbow until it is picked.
			auto conical = QConicalGradient(rect.center(), 90.);
			const auto stops = std::array{
				QColor(0xe0, 0x4f, 0x8f),
				QColor(0x7b, 0x61, 0xe8),
				QColor(0x2f, 0x8c, 0xe5),
				QColor(0x1f, 0xa3, 0x96),
				QColor(0xe8, 0x9b, 0x1e),
				QColor(0xe0, 0x4f, 0x8f),
			};
			for (auto j = 0; j != int(stops.size()); ++j) {
				conical.setColorAt(j / float64(stops.size() - 1), stops[j]);
			}
			p.setBrush(chosen ? QBrush(color) : QBrush(conical));
		}
		p.drawEllipse(rect.marginsRemoved({
			float64(inset),
			float64(inset),
			float64(inset),
			float64(inset) }));
		if (chosen) {
			p.setBrush(QColor(255, 255, 255));
			const auto dot = S(4);
			p.drawEllipse(rect.center(), dot, dot);
		}
	}

	const auto chip = [&](QRect rect, bool chosen, bool hovered) {
		auto fill = chosen
			? accent
			: hovered
			? st::windowBgOver->c
			: st::windowBgOver->c;
		if (chosen) {
			fill.setAlphaF(0.14);
		} else if (!hovered) {
			fill.setAlphaF(0.6);
		}
		p.setBrush(fill);
		p.setPen(chosen
			? QPen(accent, S(3) / 2.)
			: QPen(Qt::NoPen));
		p.drawRoundedRect(
			QRectF(rect).marginsRemoved({ .75, .75, .75, .75 }),
			S(12),
			S(12));
	};
	const auto chipText = Font(13, true);

	// Day and night.
	const auto night = Window::Theme::IsNightMode();
	const auto themeNames = std::array{ Opal::Tr(u"Day"_q), Opal::Tr(u"Night"_q) };
	const auto themeColors = std::array{
		QColor(0xff, 0xff, 0xff),
		QColor(0x1c, 0x1c, 0x22),
	};
	for (auto i = 0; i != int(all.themes.size()); ++i) {
		const auto rect = all.themes[i];
		const auto chosen = (night == (i == 1));
		chip(rect, chosen, active && (_over == kTheme + i));
		const auto dot = S(18);
		const auto circle = QRect(
			rect.x() + S(12),
			rect.y() + (rect.height() - dot) / 2,
			dot,
			dot);
		auto border = st::windowSubTextFg->c;
		border.setAlphaF(0.4);
		p.setPen(QPen(border, 1.));
		p.setBrush(themeColors[i]);
		p.drawEllipse(circle);
		if (i == 1) {
			// A crescent cut into the night circle.
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(0xf5, 0xd0, 0x6b));
			auto path = QPainterPath();
			path.addEllipse(QRectF(circle).marginsRemoved({ 4., 4., 4., 4. }));
			auto cut = QPainterPath();
			cut.addEllipse(QRectF(circle).marginsRemoved({ 4., 4., 4., 4. })
				.translated(S(4), -S(3)));
			p.drawPath(path.subtracted(cut));
		} else {
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(0xf5, 0xb0, 0x2e));
			p.drawEllipse(QRectF(circle).marginsRemoved({ 5., 5., 5., 5. }));
		}
		p.setFont(chipText);
		p.setPen(chosen ? QPen(accent) : QPen(st::windowFg));
		p.drawText(
			circle.x() + circle.width() + S(10),
			rect.y() + (rect.height() - chipText->height) / 2
				+ chipText->ascent,
			themeNames[i]);
	}

	// Bubble corners.
	const auto radius = Get(Number::BubbleRadius);
	const auto bubbleNames = std::array{
		Opal::Tr(u"Sharp"_q),
		Opal::Tr(u"Classic"_q),
		Opal::Tr(u"Round"_q),
	};
	for (auto i = 0; i != int(all.bubbles.size()); ++i) {
		const auto rect = all.bubbles[i];
		const auto chosen = (radius == kBubbleRadii[i]);
		chip(rect, chosen, active && (_over == kBubble + i));
		const auto bubble = QRectF(
			rect.x() + S(12),
			rect.y() + (rect.height() - S(16)) / 2.,
			S(26),
			S(16));
		const auto r = std::min(
			bubble.height() / 2.,
			kBubbleRadii[i] * bubble.height() / 2. / 24. * 1.0
				+ (i ? 0. : 1.));
		auto fill = accent;
		fill.setAlphaF(chosen ? 1. : 0.55);
		p.setPen(Qt::NoPen);
		p.setBrush(fill);
		p.drawRoundedRect(bubble, r, r);
		p.setFont(chipText);
		p.setPen(chosen ? QPen(accent) : QPen(st::windowFg));
		p.drawText(
			int(bubble.right()) + S(10),
			rect.y() + (rect.height() - chipText->height) / 2
				+ chipText->ascent,
			chipText->elided(
				bubbleNames[i],
				rect.right() - int(bubble.right()) - S(14)));
	}
}

void Tour::paintPage(QPainter &p, int index, float64 opacity, int shift) {
	const auto &page = _pages[index];
	const auto left = S(kSide) + shift;
	const auto available = width() - 2 * S(kSide);
	p.setOpacity(opacity);

	if (page.custom) {
		paintPickers(p, index, shift);
	}

	const auto name = Font(14, true);
	const auto text = Font(13, false);
	const auto finish = finalPage(index);
	for (auto i = 0; i != int(page.features.size()); ++i) {
		const auto &feature = page.features[i];
		const auto row = rowRect(index, i).translated(shift, 0);
		const auto toggle = (feature.toggle != nullptr);
		const auto on = toggle && feature.on();
		const auto hovered = toggle && index == _page && _over == kToggle + i;
		auto card = (finish && on) ? st::activeButtonBg->c : st::windowBgOver->c;
		card.setAlphaF(card.alphaF()
			* ((finish && on) ? (hovered ? 0.22 : 0.14) : (hovered ? 1. : 0.6)));
		p.setPen(Qt::NoPen);
		p.setBrush(card);
		p.drawRoundedRect(row, S(12), S(12));

		const auto tile = finish
			? QRect(row.x() + S(12), row.y() + S(10), S(27), S(27))
			: QRect(left + S(3),
				row.y() + (row.height() - S(32)) / 2, S(32), S(32));
		if (const auto emoji = Ui::Emoji::Find(feature.emoji)) {
			const auto size = Ui::Emoji::GetSizeLarge();
			const auto scale = tile.width() * float64(style::DevicePixelRatio()) / size;
			p.save();
			p.translate(tile.topLeft());
			p.scale(scale, scale);
			Ui::Emoji::Draw(p, emoji, size, 0, 0);
			p.restore();
		}

		const auto textLeft = finish ? tile.x() : tile.x() + tile.width() + S(14);
		const auto textRight = finish
			? row.right() - S(12)
			: left + available - (toggle ? S(52) : 0);
		const auto nameTop = row.y() + S(finish ? 57 : 24);
		p.setFont(name);
		p.setPen(st::windowBoldFg);
		p.drawText(
			textLeft,
			nameTop,
			name->elided(feature.title, textRight - textLeft));
		p.setFont(text);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			QRect(textLeft, nameTop + S(6), textRight - textLeft, S(38)),
			Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop,
			feature.text);

		if (toggle) {
			const auto track = QRect(
				finish ? row.right() - S(49) : left + available - S(38),
				row.y() + (finish ? S(12) : (row.height() - S(22)) / 2),
				S(38),
				S(22));
			auto off = st::windowSubTextFg->c;
			off.setAlphaF(0.35);
			p.setBrush(on ? QColor(st::activeButtonBg->c) : off);
			p.drawRoundedRect(track, track.height() / 2., track.height() / 2.);
			const auto knob = track.height() - S(4);
			p.setBrush(QColor(255, 255, 255));
			p.drawEllipse(QRect(
				on
					? (track.x() + track.width() - knob - S(2))
					: (track.x() + S(2)),
				track.y() + S(2),
				knob,
				knob));
		}
	}
	p.setOpacity(1.);
}

void Tour::paintFooter(QPainter &p, float64 position) {
	auto line = st::windowSubTextFg->c;
	line.setAlphaF(0.15);
	p.fillRect(
		QRect(0, height() - S(kFooter), width(), st::lineWidth),
		line);

	const auto accent = st::activeButtonBg->c;
	auto dim = st::windowSubTextFg->c;
	dim.setAlphaF(0.25);
	p.setPen(Qt::NoPen);
	for (auto i = 0; i != int(_pages.size()); ++i) {
		const auto section = progressRect(i);
		const auto visited = std::clamp(position - i + 1., 0., 1.);
		p.setBrush(anim::color(dim, accent,
			(_over == kDot + i) ? std::max(visited, 0.6) : visited));
		p.drawRoundedRect(
			QRect(section.x(), section.center().y() - S(2),
				section.width(), S(4)),
			S(2), S(2));
	}

	if (!finalPage(_page)) {
		const auto counter = Font(12, true);
		p.setFont(counter);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			S(kSide),
			height() - S(31) + counter->ascent - counter->height / 2,
			QString::number(_page + 1) + u" / "_q + QString::number(_pages.size()));
		p.setPen(Qt::NoPen);
	}

	const auto font = Font(14, true);
	for (const auto &hit : hits()) {
		const auto radius = hit.rect.height() / 2.;
		if (hit.id == kNext) {
			const auto over = (_over == kNext);
			p.setBrush(over ? st::activeButtonBgOver : st::activeButtonBg);
			p.drawRoundedRect(hit.rect, radius, radius);
			p.setFont(font);
			p.setPen(st::activeButtonFg);
			p.drawText(hit.rect, primaryText(), style::al_center);
			p.setPen(Qt::NoPen);
		} else if (hit.id == kSecondary) {
			const auto over = (_over == kSecondary);
			if (over) {
				p.setBrush(st::windowBgOver);
				p.drawRoundedRect(hit.rect, radius, radius);
			}
			p.setFont(font);
			p.setPen(over ? st::windowFg : st::windowSubTextFg);
			p.drawText(hit.rect, secondaryText(), style::al_center);
			p.setPen(Qt::NoPen);
		}
	}
}

void Tour::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	PainterHighQualityEnabler hq(p);
	p.setRenderHint(QPainter::SmoothPixmapTransform);

	const auto position = this->position();
	const auto from = int(std::floor(position));
	const auto till = std::min(from + 1, int(_pages.size()) - 1);
	const auto progress = position - from;
	const auto travel = S(70);

	{
		// The top corners follow the box's rounding.
		auto path = QPainterPath();
		const auto radius = st::boxRadius;
		path.addRoundedRect(
			QRectF(0, 0, width(), S(kHero) + radius * 2),
			radius,
			radius);
		p.save();
		p.setClipPath(path);
		p.setClipRect(QRect(0, 0, width(), S(kHero)), Qt::IntersectClip);
		paintHero(p, position);
		paintHeroContent(p, from, 1. - progress, -int(progress * travel));
		if (till != from) {
			paintHeroContent(
				p,
				till,
				progress,
				int((1. - progress) * travel));
		}
		p.restore();
	}

	p.save();
	p.setClipRect(QRect(
		0,
		S(kHero),
		width(),
		height() - S(kHero) - S(kFooter)));
	paintPage(p, from, 1. - progress, -int(progress * travel));
	if (till != from) {
		paintPage(p, till, progress, int((1. - progress) * travel));
	}
	p.restore();

	paintFooter(p, position);
}

void WelcomeBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		bool whatsNew) {
	static auto boxStyle = std::optional<style::Box>();
	if (!boxStyle) {
		// No button row: the tour paints its own footer.
		boxStyle.emplace(st::defaultBox);
		boxStyle->buttonPadding = QMargins();
		boxStyle->buttonHeight = 0;
	}
	box->setStyle(*boxStyle);
	box->setWidth(S(kWidth));
	box->setNoContentMargin(true);
	const auto weak = base::make_weak(controller);
	const auto tour = box->addRow(
		object_ptr<Tour>(
			box,
			whatsNew ? WhatsNewPages() : Pages(),
			whatsNew,
			[=] { box->closeBox(); },
			[=] {
				if (const auto strong = weak.get()) {
					strong->showSettings(Settings::OpalId());
				}
			},
			[=] {
				if (const auto strong = weak.get()) {
					Window::Theme::ToggleNightModeWithConfirmation(
						&strong->window(),
						[] {
							Window::Theme::ToggleNightMode();
							Window::Theme::KeepApplied();
						});
				}
			}),
		QMargins());
	box->setFocusCallback([=] { tour->setFocus(); });
}

} // namespace

void ShowWelcome(not_null<Window::SessionController*> controller) {
	controller->show(Box(WelcomeBox, controller, false));
}

void ShowWhatsNew(not_null<Window::SessionController*> controller) {
	controller->show(Box(WelcomeBox, controller, true));
}

void ScheduleWelcome(not_null<Window::SessionController*> controller) {
	const auto current = QString::fromLatin1(OpalVersionStr);
	const auto welcome = (StoredValue(Key()).toInt() < kWelcomeVersion);
	// The welcome tour already covers everything in this version.
	const auto whatsNew = !welcome
		&& (current == QString::fromLatin1(kWhatsNewFor))
		&& (StoredValue(kLastSeenKey).toString() != current);
	if (!welcome && !whatsNew) {
		if (StoredValue(kLastSeenKey).toString() != current) {
			SetStoredValue(kLastSeenKey, current);
		}
		return;
	}
	const auto weak = base::make_weak(controller);
	Core::App().passcodeLockValue(
	) | rpl::filter([](bool locked) {
		return !locked;
	}) | rpl::take(1) | rpl::on_next([=] {
		base::call_delayed(900, [=] {
			const auto strong = weak.get();
			if (!strong
				|| (welcome
					? (StoredValue(Key()).toInt() >= kWelcomeVersion)
					: (StoredValue(kLastSeenKey).toString() == current))) {
				return;
			}
			SetStoredValue(kLastSeenKey, current);
			if (welcome) {
				SetStoredValue(Key(), kWelcomeVersion);
				ShowWelcome(strong);
			} else {
				ShowWhatsNew(strong);
			}
		});
	}, controller->lifetime());
}

} // namespace Opal
