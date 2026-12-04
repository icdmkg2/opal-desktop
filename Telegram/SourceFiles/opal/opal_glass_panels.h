/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Opal {

// Frosted panels: the chat list, the folder rail, popup menus and boxes
// show the chat wallpaper blurred under a tint of their usual color.
[[nodiscard]] bool GlassPanels();
[[nodiscard]] rpl::producer<bool> GlassPanelsValue();

// Paints the blurred wallpaper under `clip` (in `widget` coordinates),
// lined up with the window, then the tint. Paints the plain tint when no
// wallpaper is ready.
void PaintGlassPanel(
	QPainter &p,
	not_null<QWidget*> widget,
	QRect clip,
	const QColor &tint);

// The same inside a rounded rect, with a light rim, for floating
// panels such as the emoji and sticker panel.
void PaintGlassRoundedRect(
	QPainter &p,
	not_null<QWidget*> widget,
	QRect rect,
	int radius,
	const QColor &tint);

// The tint for a panel whose usual background is `bg`.
[[nodiscard]] QColor GlassPanelTint(const QColor &bg);

void StartGlassPanels();

} // namespace Opal
