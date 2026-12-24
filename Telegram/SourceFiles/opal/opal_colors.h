/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QJsonObject>

namespace style {
class palette;
} // namespace style

namespace Opal {

// The client colors a user can pick, kept apart for day and night mode
// in tdata/opal_colors.json and laid over whatever theme is applied.
enum class ColorSlot {
	Accent,
	OutBubble,
	InBubble,
	ChatList,
	Glass,
};
inline constexpr auto kColorSlotsCount = 5;

[[nodiscard]] QString ColorSlotTitle(ColorSlot slot);

// The picked color for the current mode, if any.
[[nodiscard]] std::optional<QColor> CustomColor(ColorSlot slot);

// The color in use now: the picked one or the theme's own.
[[nodiscard]] QColor EffectiveColor(ColorSlot slot);

void SetCustomColor(ColorSlot slot, std::optional<QColor> color);
// The same color for day and night mode.
void SetCustomColorEverywhere(ColorSlot slot, std::optional<QColor> color);
void ResetCustomColors();

struct ColorPreset {
	QString title;
	QColor accent;
};
[[nodiscard]] const std::vector<ColorPreset> &AccentPresets();

[[nodiscard]] rpl::producer<> CustomColorsChanged();

// The main palette as the theme set it, without the picked colors.
// Used when Telegram caches the applied theme.
[[nodiscard]] QByteArray SavePaletteWithoutCustomColors();

// Both modes' picked colors, for theme files.
[[nodiscard]] QJsonObject ExportCustomColors();
void ImportCustomColors(const QJsonObject &object);

void StartColors();

// Recolors outgoing bubbles of one palette, with everything on them.
void ApplyOutgoingBubbleColor(style::palette &palette, QColor color);

} // namespace Opal
