/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Opal {

// Slow drifting lights over the chat wallpaper. `fill` is the whole area
// the wallpaper covers, `clip` the part being painted, both in the
// painter's coordinates. Keeps `widget` repainting while it is shown in
// an active window.
void PaintAurora(
	QPainter &p,
	not_null<QWidget*> widget,
	QSize fill,
	QRect clip);

} // namespace Opal
