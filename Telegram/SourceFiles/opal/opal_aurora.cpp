/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_aurora.h"

#include "base/timer.h"
#include "opal/opal_settings.h"
#include "ui/painter.h"
#include "styles/style_basic.h"

#include <QtCore/QPointer>
#include <QtWidgets/QWidget>

namespace Opal {
namespace {

constexpr auto kFrameDelay = crl::time(50);

struct Light {
	QColor color;
	float64 speedX = 0.;
	float64 speedY = 0.;
	float64 phase = 0.;
	float64 baseY = 0.;
	float64 size = 0.;
};

std::vector<QPointer<QWidget>> Widgets;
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
	if (!any || !Enabled(Option::AnimatedAurora)) {
		// Painting registers the widgets again when they come back.
		Widgets.clear();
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

	const auto dark = (st::windowBg->c.lightnessF() < 0.5);
	const auto accent = st::windowActiveTextFg->c;
	const auto lights = std::array<Light, 3>{ {
		{ QColor(40, 220, 190), 0.11, 0.07, 0.0, 0.25, 0.60 },
		{ QColor(150, 90, 255), 0.08, 0.10, 2.1, 0.55, 0.70 },
		{ accent, 0.06, 0.05, 4.2, 0.80, 0.55 },
	} };
	const auto t = crl::now() / 1000.;
	const auto w = float64(fill.width());
	const auto h = float64(fill.height());
	const auto extent = std::max(w, h);

	auto hq = PainterHighQualityEnabler(p);
	p.save();
	p.setClipRect(clip);
	if (dark) {
		p.setCompositionMode(QPainter::CompositionMode_Screen);
	}
	for (const auto &light : lights) {
		const auto x = w * (0.5 + 0.42 * std::sin(t * light.speedX + light.phase));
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
		p.fillRect(clip, gradient);
	}
	p.restore();
}

} // namespace Opal
