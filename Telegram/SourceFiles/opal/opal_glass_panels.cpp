/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_glass_panels.h"

#include "base/timer.h"
#include "core/application.h"
#include "opal/opal_settings.h"
#include "ui/chat/chat_theme.h"
#include "ui/image/image_prepare.h"
#include "ui/widgets/popup_menu.h"
#include "ui/layers/layer_widget.h"
#include "ui/painter.h"
#include "styles/style_widgets.h"
#include "mainwindow.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include <QtWidgets/QApplication>

namespace Opal {
namespace {

// The wallpaper is shrunk, blurred and stretched back, which is both
// cheap and gives the soft frosted look.
constexpr auto kScale = 8;
constexpr auto kBlurRadius = 5;
constexpr auto kMinRegenerateDelay = crl::time(400);

struct Backdrop {
	QSize size;
	QPixmap pixmap;
	qint64 sourceKey = 0;
	crl::time generated = 0;
};

base::flat_map<QWidget*, Backdrop> Backdrops; // By top-level window.
std::optional<base::Timer> RefreshTimer;

void RepaintWindows() {
	for (const auto widget : QApplication::topLevelWidgets()) {
		if (widget->isVisible()) {
			widget->update();
		}
	}
}

void ScheduleRefresh() {
	if (!RefreshTimer) {
		RefreshTimer.emplace(RepaintWindows);
	}
	if (!RefreshTimer->isActive()) {
		RefreshTimer->callOnce(kMinRegenerateDelay);
	}
}

[[nodiscard]] Ui::ChatTheme *ThemeFor(not_null<QWidget*> widget) {
	auto window = Core::App().findWindow(widget);
	if (!window) {
		window = Core::App().activePrimaryWindow();
	}
	const auto controller = window ? window->sessionController() : nullptr;
	return controller ? controller->defaultChatTheme().get() : nullptr;
}

// The wallpaper as the chat area last rendered it: asking for another
// size would make the chat re-render its own.
[[nodiscard]] const QPixmap *WallpaperFor(not_null<QWidget*> widget) {
	const auto theme = ThemeFor(widget);
	if (!theme) {
		return nullptr;
	}
	const auto &state = theme->backgroundState(QSize());
	return state.now.pixmap.isNull() ? nullptr : &state.now.pixmap;
}

[[nodiscard]] QPixmap Generate(const QPixmap &source, QSize size) {
	const auto ratio = style::DevicePixelRatio();
	const auto small = QSize(
		std::max(size.width() / kScale, 1),
		std::max(size.height() / kScale, 1));
	auto scaled = source.toImage().scaled(
		small,
		Qt::KeepAspectRatioByExpanding,
		Qt::SmoothTransformation);
	auto image = scaled.copy(
		(scaled.width() - small.width()) / 2,
		(scaled.height() - small.height()) / 2,
		small.width(),
		small.height()
	).convertToFormat(QImage::Format_ARGB32_Premultiplied);
	image = Images::BlurLargeImage(std::move(image), kBlurRadius);
	auto full = image.scaled(
		size * ratio,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	full.setDevicePixelRatio(ratio);
	return QPixmap::fromImage(std::move(full));
}

[[nodiscard]] const QPixmap *BackdropFor(not_null<QWidget*> window) {
	const auto source = WallpaperFor(window);
	if (!source) {
		return nullptr;
	}
	// Round up so resizing the window doesn't regenerate on every step.
	const auto step = 160;
	const auto size = QSize(
		((window->width() + step - 1) / step) * step,
		((window->height() + step - 1) / step) * step);
	auto &backdrop = Backdrops[window];
	const auto key = source->cacheKey();
	const auto stale = backdrop.pixmap.isNull()
		|| (backdrop.size != size)
		|| (backdrop.sourceKey != key);
	if (stale) {
		const auto now = crl::now();
		const auto recent = !backdrop.pixmap.isNull()
			&& (backdrop.size == size)
			&& (now - backdrop.generated < kMinRegenerateDelay);
		if (recent) {
			// The wallpaper is animating: keep the last frame for now.
			ScheduleRefresh();
		} else {
			backdrop.pixmap = Generate(*source, size);
			backdrop.size = size;
			backdrop.sourceKey = key;
			backdrop.generated = now;
		}
	}
	return backdrop.pixmap.isNull() ? nullptr : &backdrop.pixmap;
}

} // namespace

bool GlassPanels() {
	return Enabled(Option::GlassPanels) && Enabled(Option::GlassEnabled);
}

rpl::producer<bool> GlassPanelsValue() {
	return rpl::combine(
		EnabledValue(Option::GlassPanels),
		EnabledValue(Option::GlassEnabled)
	) | rpl::map([](bool panels, bool glass) {
		return panels && glass;
	}) | rpl::distinct_until_changed();
}

QColor GlassPanelTint(const QColor &bg) {
	auto result = bg;
	result.setAlphaF(bg.alphaF() * Get(Number::PanelTint) / 100.);
	return result;
}

namespace {

[[nodiscard]] bool IsDark(const QColor &tint) {
	return tint.lightnessF() < 0.5;
}

// A soft light sheen from the top and an accent glow from the bottom
// left, both laid out over the whole window so neighbor panels match.
void PaintSheen(
		QPainter &p,
		not_null<QWidget*> window,
		QRect clip,
		QPoint origin,
		const QColor &tint) {
	const auto dark = IsDark(tint);
	const auto shift = QPointF(clip.topLeft() - origin);
	const auto width = float64(window->width());
	const auto height = float64(window->height());

	auto sheen = QLinearGradient(
		QPointF(0., 0.) + shift,
		QPointF(0., height * 0.55) + shift);
	sheen.setColorAt(0., QColor(255, 255, 255, dark ? 22 : 90));
	sheen.setColorAt(1., QColor(255, 255, 255, 0));
	p.fillRect(clip, sheen);

	auto accent = st::windowActiveTextFg->c;
	auto glow = QRadialGradient(
		QPointF(0., height) + shift,
		std::max(width, height) * 0.75);
	accent.setAlpha(dark ? 40 : 22);
	glow.setColorAt(0., accent);
	accent.setAlpha(0);
	glow.setColorAt(1., accent);
	p.fillRect(clip, glow);
}

// A white edge disappears on a light panel, so light themes get a faint
// accent-tinted line instead.
[[nodiscard]] QColor EdgeColor(const QColor &tint) {
	if (IsDark(tint)) {
		return QColor(255, 255, 255, 34);
	}
	auto result = st::windowActiveTextFg->c;
	result.setAlpha(46);
	return result;
}

// The backdrop with tint and sheen already applied, one per tint, so a
// repaint (scrolling, typing, online dots) is a single pixmap copy.
struct Composed {
	qint64 backdropKey = 0;
	QRgb tint = 0;
	QSize windowSize;
	QPixmap pixmap;
};
base::flat_map<QWidget*, std::vector<Composed>> ComposedCache;

[[nodiscard]] const QPixmap *ComposedFor(
		not_null<QWidget*> window,
		const QPixmap &backdrop,
		const QColor &tint) {
	auto &list = ComposedCache[window];
	const auto key = backdrop.cacheKey();
	const auto rgba = tint.rgba();
	const auto size = window->size();
	for (auto &entry : list) {
		if (entry.tint == rgba) {
			if (entry.backdropKey != key || entry.windowSize != size) {
				break;
			}
			return &entry.pixmap;
		}
	}
	auto image = QImage(
		backdrop.size(),
		QImage::Format_ARGB32_Premultiplied);
	image.setDevicePixelRatio(backdrop.devicePixelRatio());
	{
		auto q = QPainter(&image);
		const auto full = QRect(QPoint(), backdrop.size()
			/ backdrop.devicePixelRatio());
		q.fillRect(full, QColor(tint.rgb()));
		q.drawPixmap(0, 0, backdrop);
		q.fillRect(full, GlassPanelTint(tint));
		PaintSheen(q, window, full, QPoint(), tint);
	}
	auto pixmap = QPixmap::fromImage(std::move(image));
	for (auto &entry : list) {
		if (entry.tint == rgba) {
			entry.backdropKey = key;
			entry.windowSize = size;
			entry.pixmap = std::move(pixmap);
			return &entry.pixmap;
		}
	}
	if (list.size() >= 6) {
		list.erase(list.begin());
	}
	list.push_back({ key, rgba, size, std::move(pixmap) });
	return &list.back().pixmap;
}

// `origin` is where `clip` starts in `window` coordinates.
void PaintAt(
		QPainter &p,
		not_null<QWidget*> window,
		QRect clip,
		QPoint origin,
		const QColor &tint) {
	if (clip.isEmpty()) {
		return;
	}
	const auto backdrop = BackdropFor(window);
	if (!backdrop) {
		p.fillRect(clip, QColor(tint.rgb()));
		return;
	}
	const auto composed = ComposedFor(window, *backdrop, tint);
	const auto ratio = composed->devicePixelRatio();
	p.drawPixmap(
		clip,
		*composed,
		QRect(
			QPoint(int(origin.x() * ratio), int(origin.y() * ratio)),
			QSize(int(clip.width() * ratio), int(clip.height() * ratio))));
}

// Popup menus are windows of their own: line them up with the app
// window under them.
void PaintPopup(QPainter &p, not_null<QWidget*> menu, QRect inner) {
	auto window = (QWidget*)nullptr;
	if (const auto parent = menu->parentWidget()) {
		window = parent->window();
	}
	if (!window || window == menu.get()) {
		if (const auto primary = Core::App().activePrimaryWindow()) {
			window = primary->widget().get();
		}
	}
	const auto radius = float64(st::defaultPopupMenu.radius);
	const auto global = QRect(
		menu->mapToGlobal(inner.topLeft()),
		inner.size());
	const auto covered = window
		&& menu->parentWidget()
		&& window->isVisible()
		&& !window->isMinimized()
		&& QRect(
			window->mapToGlobal(QPoint()),
			window->size()).contains(global);
	if (!covered) {
		// The tray menu and menus reaching past the window have nothing
		// of the window behind them to frost: paint them solid.
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(st::windowBg);
		p.drawRoundedRect(QRectF(inner), radius, radius);
	} else {
		const auto origin = window->mapFromGlobal(global.topLeft());
		PaintAt(p, window, inner, origin, st::windowBg->c);
	}

	// A thin light rim, like the edge of a glass pane.
	auto hq = PainterHighQualityEnabler(p);
	auto pen = QPen(EdgeColor(st::windowBg->c));
	pen.setWidthF(1.);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	p.drawRoundedRect(
		QRectF(inner).marginsRemoved({ 0.5, 0.5, 0.5, 0.5 }),
		radius,
		radius);
}

} // namespace

void PaintGlassPanel(
		QPainter &p,
		not_null<QWidget*> widget,
		QRect clip,
		const QColor &tint) {
	const auto window = widget->window();
	PaintAt(p, window, clip, widget->mapTo(window, clip.topLeft()), tint);

	// Light edge on the panel's right side.
	const auto line = st::lineWidth;
	const auto edge = widget->width() - line;
	if (clip.right() >= edge) {
		p.fillRect(edge, clip.y(), line, clip.height(), EdgeColor(tint));
	}
}

void PaintGlassRoundedRect(
		QPainter &p,
		not_null<QWidget*> widget,
		QRect rect,
		int radius,
		const QColor &tint) {
	const auto window = widget->window();
	auto path = QPainterPath();
	path.addRoundedRect(QRectF(rect), radius, radius);
	p.save();
	p.setClipPath(path);
	PaintAt(p, window, rect, widget->mapTo(window, rect.topLeft()), tint);
	p.restore();

	auto hq = PainterHighQualityEnabler(p);
	auto pen = QPen(EdgeColor(tint));
	pen.setWidthF(1.);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	p.drawRoundedRect(
		QRectF(rect).marginsRemoved({ 0.5, 0.5, 0.5, 0.5 }),
		radius,
		radius);
}

void StartGlassPanels() {
	Ui::PopupMenu::SetGlass({
		.enabled = [] { return GlassPanels(); },
		.paint = PaintPopup,
	});
	Ui::LayerStackWidget::SetFrostEnabled([] { return GlassPanels(); });
	static auto lifetime = rpl::lifetime();
	lifetime.destroy();
	rpl::merge(
		GlassPanelsValue() | rpl::skip(1) | rpl::to_empty,
		GetValue(Number::PanelTint) | rpl::skip(1) | rpl::to_empty,
		style::PaletteChanged()
	) | rpl::on_next([] {
		Backdrops.clear();
		ComposedCache.clear();
		RepaintWindows();
	}, lifetime);
}

} // namespace Opal
