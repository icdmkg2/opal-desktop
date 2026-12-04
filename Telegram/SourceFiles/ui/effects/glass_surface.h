/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Ui {

using GlassBackdrop = Fn<QImage(not_null<QWidget*> widget, QRect rect)>;

void SetGlassTintOpacity(float64 opacity);
void SetGlassEnabled(bool enabled);

void PaintGlass(
	QPainter &p,
	QRect rect,
	int radius,
	const QImage &backdrop = QImage());

void PaintGlassFade(
	QPainter &p,
	QRect rect,
	const QImage &backdrop,
	bool opaqueTop);

} // namespace Ui
