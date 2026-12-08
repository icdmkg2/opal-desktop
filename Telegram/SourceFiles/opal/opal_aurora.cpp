/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_aurora.h"

#include "base/flat_map.h"
#include "base/timer.h"
#include "opal/opal_settings.h"
#include "ui/painter.h"
#include "styles/style_basic.h"

#include <QtCore/QPointer>
#include <QtWidgets/QWidget>

namespace Opal {
namespace {

constexpr auto kFrameDelay = crl::time(66);
constexpr auto kDownscale = 8;

struct Light {
	QColor color;
	float64 speedX = 0.;
	float64 speedY = 0.;
	float64 phase = 0.;
	float64 baseY = 0.;
	float64 size = 0.;
};

// One frame per widget, drawn small and scaled up once, so a repaint
// is a single pixmap copy instead of three full-size gradients.
struct Frame {
	crl::time index = -1;
	QSize size;
	QRgb accent = 0;
	bool dark = false;
	QPixmap pixmap;
};

std::vector<QPointer<QWidget>> Widgets;
base::flat_map<QWidget*, Frame> Frames;
std::optional<base::Timer> Timer;

void Tick() {
	auto any = false;
	for (auto i = begin(Widgets); i != end(Widgets);) {
		const auto widget = i->data();
		if (!widget) {
			i = Widgets.erase(i);
			continue;
		}
		if (widget->isVisible() && widget->window()->isActiveWindow()) {
			widget->update();
			any = true;
		}
		++i;
	}
	for (auto i = begin(Frames); i != end(Frames);) {
		const auto alive = ranges::contains(
			Widgets,
			i->first,
			[](const QPointer<QWidget> &w) { return w.data(); });
		i = alive ? std::next(i) : Frames.erase(i);
	}
	if (!any || !Enabled(Option::AnimatedAurora)) {
		// Painting registers the widgets again when they come back.
		Widgets.clear();
		Frames.clear();
		Timer->cancel();
	}
}

void Register(not_null<QWidget*> widget) {
	if (!ranges::contains(Widgets, widget.get(), [](const QPointer<QWidget> &w) {
			return w.data();
		})) {
		Widgets.push_back(widget.get());
	}
	if (!Timer) {
		Timer.emplace(Tick);
	}
	if (!Timer->isActive()) {
		Timer->callEach(kFrameDelay);
	}
}

[[nodiscard]] QPixmap Render(QSize fill, crl::time now, bool dark) {
	const auto accent = st::windowActiveTextFg->c;
	const auto lights = std::array<Light, 3>{ {
		{ QColor(40, 220, 190), 0.11, 0.07, 0.0, 0.25, 0.60 },
		{ QColor(150, 90, 255), 0.08, 0.10, 2.1, 0.55, 0.70 },
		{ accent, 0.06, 0.05, 4.2, 0.80, 0.55 },
	} };
	const auto t = now / 1000.;
	const auto small = QSize(
		std::max(fill.width() / kDownscale, 1),
		std::max(fill.height() / kDownscale, 1));
	const auto w = float64(small.width());
	const auto h = float64(small.height());
	const auto extent = std::max(w, h);

	auto image = QImage(small, QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::transparent);
	{
		auto p = QPainter(&image);
		auto hq = PainterHighQualityEnabler(p);
		for (const auto &light : lights) {
			const auto x = w
				* (0.5 + 0.42 * std::sin(t * light.speedX + light.phase));
			const auto y = h * (light.baseY
				+ 0.18 * std::cos(t * light.speedY + light.phase * 1.7));
			const auto radius = extent * light.size
				* (0.9 + 0.1 * std::sin(t * 0.3 + light.phase));
			auto color = light.color;
			color.setAlpha(dark ? 80 : 46);
			auto gradient = QRadialGradient(QPointF(x, y), radius);
			gradient.setColorAt(0., color);
			color.setAlpha(dark ? 30 : 16);
			gradient.setColorAt(0.5, color);
			color.setAlpha(0);
			gradient.setColorAt(1., color);
			p.fillRect(image.rect(), gradient);
		}
	}
	const auto ratio = style::DevicePixelRatio();
	auto result = QPixmap::fromImage(image.scaled(
		fill * ratio,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation));
	result.setDevicePixelRatio(ratio);
	return result;
}

} // namespace

void PaintAurora(
		QPainter &p,
		not_null<QWidget*> widget,
		QSize fill,
		QRect clip) {
	if (!Enabled(Option::AnimatedAurora) || fill.isEmpty()) {
		return;
	}
	Register(widget);

	const auto now = crl::now();
	const auto dark = (st::windowBg->c.lightnessF() < 0.5);
	const auto accent = st::windowActiveTextFg->c.rgba();
	auto &frame = Frames[widget.get()];
	const auto index = now / kFrameDelay;
	if (frame.index != index
		|| frame.size != fill
		|| frame.dark != dark
		|| frame.accent != accent) {
		frame.pixmap = Render(fill, now, dark);
		frame.index = index;
		frame.size = fill;
		frame.dark = dark;
		frame.accent = accent;
	}
	const auto ratio = frame.pixmap.devicePixelRatio();
	const auto target = clip.intersected(QRect(QPoint(), fill));
	p.drawPixmap(
		target.topLeft(),
		frame.pixmap,
		QRect(target.topLeft() * ratio, target.size() * ratio));
}

} // namespace Opal
