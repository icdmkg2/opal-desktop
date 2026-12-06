/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/effects/glass_surface.h"

#include "ui/painter.h"

#include "styles/style_chat.h"
#include "styles/style_opal.h"

namespace Ui {
namespace {

float64 GlassTintOpacity = -1.;
bool GlassEnabled = true;

[[nodiscard]] QColor GlassTint() {
	auto result = st::glassBg->c;
	if (!GlassEnabled) {
		result.setAlphaF(1.);
	} else if (GlassTintOpacity >= 0.) {
		result.setAlphaF(GlassTintOpacity);
	}
	return result;
}

} // namespace

void SetGlassTintOpacity(float64 opacity) {
	GlassTintOpacity = opacity;
}

void SetGlassEnabled(bool enabled) {
	GlassEnabled = enabled;
}

void PaintGlass(
		QPainter &p,
		QRect rect,
		int radius,
		const QImage &backdrop) {
	if (rect.isEmpty()) {
		return;
	}
	auto hq = PainterHighQualityEnabler(p);
	const auto full = QRectF(rect);

	// A soft shadow: a few widening, fading layers instead of one hard
	// offset copy, so the pill floats instead of sitting on a slab.
	p.setPen(Qt::NoPen);
	auto shadow = st::glassShadowFg->c;
	const auto shadowAlpha = shadow.alphaF();
	const auto skip = float64(st::glassShadowSkip);
	constexpr auto kLayers = 3;
	for (auto i = 0; i != kLayers; ++i) {
		const auto spread = skip * (i + 1) / kLayers;
		shadow.setAlphaF(shadowAlpha * (kLayers - i) / (kLayers + 1.));
		p.setBrush(shadow);
		p.drawRoundedRect(
			full.translated(0, skip).marginsAdded(
				{ spread, spread * 0.5, spread, spread }),
			radius + spread,
			radius + spread);
	}

	if (GlassEnabled && !backdrop.isNull()) {
		auto path = QPainterPath();
		path.addRoundedRect(full, radius, radius);
		p.save();
		p.setClipPath(path, Qt::IntersectClip);
		p.drawImage(full, backdrop);
		p.restore();
	}

	const auto tint = GlassTint();
	p.setBrush(tint);
	p.drawRoundedRect(full, radius, radius);

	// Light glass gets a soft top highlight, which gives it the depth the
	// white edge alone cannot on a light background.
	if (GlassEnabled && tint.lightnessF() >= 0.5) {
		auto sheen = QLinearGradient(full.topLeft(), full.bottomLeft());
		sheen.setColorAt(0., QColor(255, 255, 255, 110));
		sheen.setColorAt(0.5, QColor(255, 255, 255, 0));
		p.setBrush(sheen);
		p.drawRoundedRect(full, radius, radius);
	}

	auto edge = QLinearGradient(full.topLeft(), full.bottomLeft());
	edge.setColorAt(0., st::glassBorderTopFg->c);
	edge.setColorAt(1., st::glassBorderBottomFg->c);
	const auto half = st::lineWidth / 2.;
	p.setPen(QPen(QBrush(edge), st::lineWidth));
	p.setBrush(Qt::NoBrush);
	p.drawRoundedRect(
		full.marginsRemoved({ half, half, half, half }),
		radius - half,
		radius - half);
}

void PaintGlassFade(
		QPainter &p,
		QRect rect,
		const QImage &backdrop,
		bool opaqueTop) {
	if (rect.isEmpty()) {
		return;
	}
	const auto from = opaqueTop ? 0. : 1.;
	const auto till = 1. - from;
	if (GlassEnabled && !backdrop.isNull()) {
		auto masked = backdrop.convertToFormat(
			QImage::Format_ARGB32_Premultiplied);
		masked.setDevicePixelRatio(1.);
		auto mask = QLinearGradient(0, 0, 0, masked.height());
		mask.setColorAt(from, QColor(0, 0, 0, 255));
		mask.setColorAt(till, QColor(0, 0, 0, 0));
		{
			auto q = QPainter(&masked);
			q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
			q.fillRect(masked.rect(), mask);
		}
		p.drawImage(QRectF(rect), masked);
	}
	auto tint = QLinearGradient(rect.topLeft(), rect.bottomLeft());
	auto color = GlassTint();
	tint.setColorAt(from, color);
	color.setAlpha(0);
	tint.setColorAt(till, color);
	p.fillRect(rect, tint);
}

} // namespace Ui
