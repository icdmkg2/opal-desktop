/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_colors.h"
#include "opal/opal_lang.h"

#include "ui/color_contrast.h"
#include "ui/style/style_palette_colorizer.h"
#include "window/themes/window_theme.h"

#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>

namespace Opal {
namespace {

// The theme color the accent picker replaces.
constexpr auto kAccentKey = "windowActiveTextFg";

// Low enough to leave the light themes' own colors alone.
constexpr auto kMinLinkContrast = 2.5;
constexpr auto kMinShapeContrast = 1.7;
constexpr auto kInactiveWaveformRatio = 0.5;

const auto kLightText = QColor(255, 255, 255);
const auto kDarkText = QColor(0x1d, 0x16, 0x36);

const auto kSlotKeys = std::array<QString, kColorSlotsCount>{
	u"accent"_q,
	u"out_bubble"_q,
	u"in_bubble"_q,
	u"chat_list"_q,
	u"glass"_q,
};

const auto kSlotTitles = std::array<QString, kColorSlotsCount>{
	u"Accent"_q,
	u"Outgoing bubbles"_q,
	u"Incoming bubbles"_q,
	u"Chat list"_q,
	u"Glass tint"_q,
};

using Slots = std::array<std::optional<QColor>, kColorSlotsCount>;
Slots Day;
Slots Night;
rpl::event_stream<> Changes;

// What the theme itself set for each palette entry, and what Opal wrote
// over it. A value that differs from the last written one is fresh from
// a theme, so it becomes the new original.
std::vector<QLatin1String> Names;
std::vector<int> Indices;
std::vector<QColor> Originals;
std::vector<std::optional<QColor>> Written;
base::flat_map<QLatin1String, int> Positions;
bool Applying = false;

[[nodiscard]] QString FilePath() {
	return cWorkingDir() + u"tdata/opal_colors.json"_q;
}

[[nodiscard]] Slots &Current() {
	return Window::Theme::IsNightMode() ? Night : Day;
}

[[nodiscard]] QJsonObject WriteSlots(const Slots &slots) {
	auto result = QJsonObject();
	for (auto i = 0; i != kColorSlotsCount; ++i) {
		if (slots[i]) {
			result.insert(kSlotKeys[i], slots[i]->name(QColor::HexRgb));
		}
	}
	return result;
}

void ReadSlots(Slots &slots, const QJsonObject &object) {
	for (auto i = 0; i != kColorSlotsCount; ++i) {
		const auto value = object.value(kSlotKeys[i]).toString();
		const auto color = QColor(value);
		slots[i] = (!value.isEmpty() && color.isValid())
			? std::make_optional(color)
			: std::nullopt;
	}
}

void Save() {
	auto object = QJsonObject();
	object.insert(u"day"_q, WriteSlots(Day));
	object.insert(u"night"_q, WriteSlots(Night));
	auto file = QSaveFile(FilePath());
	if (file.open(QIODevice::WriteOnly)) {
		file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
		file.commit();
	}
}

void Load() {
	auto file = QFile(FilePath());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto object = QJsonDocument::fromJson(file.readAll()).object();
	ReadSlots(Day, object.value(u"day"_q).toObject());
	ReadSlots(Night, object.value(u"night"_q).toObject());
}

void CollectNames() {
	if (!Names.empty()) {
		return;
	}
	for (const auto &row : style::main_palette::data()) {
		const auto index = style::internal::GetPaletteIndex(row.name);
		if (index < 0) {
			continue;
		}
		Positions.emplace(row.name, int(Names.size()));
		Names.push_back(row.name);
		Indices.push_back(index);
	}
	Originals.resize(Names.size());
	Written.resize(Names.size());
}

[[nodiscard]] int Position(const char *name) {
	const auto i = Positions.find(QLatin1String(name));
	return (i != end(Positions)) ? i->second : -1;
}

// Plain RGB spec, so colors compare by value whatever made them.
[[nodiscard]] QColor Normal(const QColor &color) {
	return QColor::fromRgba(color.rgba());
}

[[nodiscard]] float64 Luminance(const QColor &color) {
	return 0.2126 * color.redF()
		+ 0.7152 * color.greenF()
		+ 0.0722 * color.blueF();
}

[[nodiscard]] QColor Mix(QColor a, QColor b, float64 ratio) {
	return QColor::fromRgbF(
		a.redF() * (1. - ratio) + b.redF() * ratio,
		a.greenF() * (1. - ratio) + b.greenF() * ratio,
		a.blueF() * (1. - ratio) + b.blueF() * ratio,
		a.alphaF());
}

// A slightly lifted or sunk variant for hover and selected states.
[[nodiscard]] QColor Shade(QColor color, float64 amount) {
	const auto toward = (Luminance(color) > 0.5) ? QColor(0, 0, 0) : QColor(255, 255, 255);
	return Mix(color, toward, amount);
}

[[nodiscard]] bool ColorizeIgnored(QLatin1String name) {
	const auto key = QString(name);
	return key.startsWith(u"historyPeer"_q)
		|| key.contains(u"Userpic"_q)
		|| key.contains(u"Good"_q)
		|| key.contains(u"Error"_q)
		|| key.contains(u"attention"_q, Qt::CaseInsensitive)
		|| key.startsWith(u"callIcon"_q)
		|| key.startsWith(u"premium"_q)
		|| key.startsWith(u"creditsBg"_q)
		|| key.startsWith(u"mediaview"_q)
		|| key.startsWith(u"callBg"_q)
		|| key.startsWith(u"groupCall"_q);
}

void SetDesired(std::vector<QColor> &desired, const char *name, QColor c) {
	const auto position = Position(name);
	if (position >= 0) {
		desired[position] = c;
	}
}

// Keeps text readable on a recolored bubble or list.
void FixText(
		std::vector<QColor> &desired,
		const char *name,
		QColor background,
		QColor light,
		QColor dark) {
	const auto position = Position(name);
	if (position < 0) {
		return;
	}
	const auto text = desired[position];
	if (std::abs(Luminance(text) - Luminance(background)) >= 0.45) {
		return;
	}
	auto replaced = (Luminance(background) > 0.5) ? dark : light;
	replaced.setAlpha(text.alpha());
	desired[position] = replaced;
}

// Sets the outgoing bubble color, if any, and keeps what is drawn on the
// bubble visible.
void FixOutgoing(
		std::vector<QColor> &desired,
		const std::optional<QColor> &out) {
	// White while it is readable, so everything on a bubble matches.
	const auto foreground = [](const QColor &background) {
		return (Ui::CountContrast(kLightText, background) >= 3.)
			? kLightText
			: kDarkText;
	};
	if (out) {
		const auto fg = foreground(*out);
		const auto away = (fg == kLightText)
			? QColor(0, 0, 0)
			: QColor(255, 255, 255);
		auto faded = fg;
		faded.setAlphaF(0.75);
		SetDesired(desired, "msgOutBg", *out);
		SetDesired(desired, "msgOutBgSelected", Mix(*out, away, 0.18));
		for (const auto name : {
			"historyTextOutFg",
			"historyTextOutFgSelected",
			"historyFileNameOutFg",
			"historyFileNameOutFgSelected",
			"msgOutServiceFg",
			"msgOutServiceFgSelected",
			"historyOutIconFg",
			"historyOutIconFgSelected",
			"historySendingOutIconFg",
			"msgOutReplyBarColor",
			"msgOutReplyBarSelColor",
		}) {
			SetDesired(desired, name, fg);
		}
		for (const auto name : {
			"msgOutDateFg",
			"msgOutDateFgSelected",
			"mediaOutFg",
			"mediaOutFgSelected",
		}) {
			SetDesired(desired, name, faded);
		}
	}
	// Check the final palette, including accent changes and cached themes.
	const auto ensureContrast = [&](
			const char *name,
			const char *bg,
			float64 floor) {
		const auto i = Position(name);
		const auto j = Position(bg);
		if (i < 0 || j < 0) {
			return false;
		}
		const auto &background = desired[j];
		const auto visible = Mix(background, desired[i], desired[i].alphaF());
		if (Ui::CountContrast(visible, background) >= floor) {
			return false;
		}
		desired[i] = foreground(background);
		return true;
	};
	ensureContrast("historyOutIconFg", "msgOutBg", 3.);
	ensureContrast("historyOutIconFgSelected", "msgOutBgSelected", 3.);
	ensureContrast("historySendingOutIconFg", "msgOutBg", 3.);

	// Links, bot commands, monospace and file buttons.
	// Once the normal color had to change, the selected one follows easier.
	const auto ensureTextContrast = [&](
			const char *name,
			const char *selected) {
		const auto replaced = ensureContrast(
			name,
			"msgOutBg",
			kMinLinkContrast);
		ensureContrast(
			selected,
			"msgOutBgSelected",
			replaced ? 3. : kMinLinkContrast);
	};
	ensureTextContrast("historyLinkOutFg", "historyLinkOutFgSelected");
	ensureTextContrast(
		"msgFileThumbLinkOutFg",
		"msgFileThumbLinkOutFgSelected");
	ensureTextContrast("msgOutMonoFg", "msgOutMonoFgSelected");

	// Voice messages and files: the round button, then the waveform.
	const auto ensureMediaContrast = [&](
			const char *bubble,
			const char *button,
			const char *icon,
			const char *radial,
			const char *active,
			const char *inactive) {
		const auto background = Position(bubble);
		if (background < 0) {
			return;
		}
		if (out) {
			// Made for the previous bubble color, maybe already replaced.
			const auto fg = foreground(desired[background]);
			SetDesired(desired, button, fg);
			SetDesired(desired, active, fg);
		}
		const auto buttonReplaced = ensureContrast(
			button,
			bubble,
			kMinShapeContrast) || out.has_value();
		if (buttonReplaced) {
			// The glyph is cut out of the button in the bubble color.
			SetDesired(desired, icon, desired[background]);
			SetDesired(desired, radial, desired[background]);
		}
		const auto activeReplaced = ensureContrast(
			active,
			bubble,
			kMinShapeContrast);
		const auto played = Position(active);
		if (played >= 0 && (buttonReplaced || activeReplaced)) {
			SetDesired(desired, inactive, Mix(
				desired[background],
				desired[played],
				kInactiveWaveformRatio));
		}
	};
	ensureMediaContrast(
		"msgOutBg",
		"msgFileOutBg",
		"historyFileOutIconFg",
		"historyFileOutRadialFg",
		"msgWaveformOutActive",
		"msgWaveformOutInactive");
	ensureMediaContrast(
		"msgOutBgSelected",
		"msgFileOutBgSelected",
		"historyFileOutIconFgSelected",
		"historyFileOutRadialFgSelected",
		"msgWaveformOutActiveSelected",
		"msgWaveformOutInactiveSelected");
}

void Apply() {
	if (Applying) {
		return;
	}
	CollectNames();
	const auto palette = style::main_palette::get();
	const auto count = int(Names.size());

	// Pick up what the theme set since the last pass.
	auto current = std::vector<QColor>(count);
	for (auto i = 0; i != count; ++i) {
		current[i] = Normal(palette->colorAtIndex(Indices[i])->c);
		if (!Written[i] || Written[i]->rgba() != current[i].rgba()) {
			Originals[i] = current[i];
			Written[i] = std::nullopt;
		}
	}

	auto desired = Originals;
	const auto &slots = Current();
	const auto light = kLightText;
	const auto dark = kDarkText;

	if (const auto accent = slots[int(ColorSlot::Accent)]) {
		const auto base = Position(kAccentKey);
		if (base >= 0) {
			auto with = style::colorizer();
			with.hueThreshold = 15;
			Originals[base].getHsv(
				&with.was.hue,
				&with.was.saturation,
				&with.was.value);
			accent->getHsv(
				&with.now.hue,
				&with.now.saturation,
				&with.now.value);
			for (auto i = 0; i != count; ++i) {
				if (ColorizeIgnored(Names[i])) {
					continue;
				}
				const auto &original = Originals[i];
				if (auto changed = style::colorize(original, with)) {
					changed->setAlpha(original.alpha());
					desired[i] = Normal(*changed);
				}
			}
		}
	}
	FixOutgoing(desired, slots[int(ColorSlot::OutBubble)]);
	if (const auto in = slots[int(ColorSlot::InBubble)]) {
		SetDesired(desired, "msgInBg", *in);
		SetDesired(desired, "msgInBgSelected", Shade(*in, 0.12));
		FixText(desired, "historyTextInFg", *in, light, dark);
		FixText(desired, "msgInDateFg", *in, light, dark);
		FixText(desired, "msgInServiceFg", *in, light, dark);
	}
	if (const auto list = slots[int(ColorSlot::ChatList)]) {
		SetDesired(desired, "dialogsBg", *list);
		SetDesired(desired, "dialogsBgOver", Shade(*list, 0.06));
		SetDesired(desired, "dialogsRippleBg", Shade(*list, 0.12));
		SetDesired(desired, "sideBarBg", Shade(*list, 0.04));
		FixText(desired, "dialogsNameFg", *list, light, dark);
		FixText(desired, "dialogsTextFg", *list, light, dark);
	}
	if (const auto glass = slots[int(ColorSlot::Glass)]) {
		const auto position = Position("glassBg");
		if (position >= 0) {
			auto tinted = *glass;
			tinted.setAlpha(Originals[position].alpha());
			desired[position] = tinted;
		}
	}

	auto changed = false;
	for (auto i = 0; i != count; ++i) {
		const auto want = Normal(desired[i]);
		if (want.rgba() != current[i].rgba()) {
			style::main_palette::setColor(
				Names[i],
				uchar(want.red()),
				uchar(want.green()),
				uchar(want.blue()),
				uchar(want.alpha()));
			changed = true;
		}
		Written[i] = (want.rgba() != Originals[i].rgba())
			? std::make_optional(want)
			: std::nullopt;
	}
	if (changed) {
		Applying = true;
		style::NotifyPaletteChanged();
		Applying = false;
	}
}

} // namespace

void ApplyOutgoingBubbleColor(style::palette &palette, QColor color) {
	CollectNames();
	const auto count = int(Names.size());
	auto was = std::vector<QColor>(count);
	for (auto i = 0; i != count; ++i) {
		was[i] = Normal(palette.colorAtIndex(Indices[i])->c);
	}
	auto desired = was;
	FixOutgoing(desired, color);
	for (auto i = 0; i != count; ++i) {
		const auto want = Normal(desired[i]);
		if (want.rgba() != was[i].rgba()) {
			palette.setColor(
				Names[i],
				uchar(want.red()),
				uchar(want.green()),
				uchar(want.blue()),
				uchar(want.alpha()));
		}
	}
}

QString ColorSlotTitle(ColorSlot slot) {
	return Opal::Tr(kSlotTitles[int(slot)]);
}

std::optional<QColor> CustomColor(ColorSlot slot) {
	return Current()[int(slot)];
}

QColor EffectiveColor(ColorSlot slot) {
	if (const auto custom = CustomColor(slot)) {
		return *custom;
	}
	switch (slot) {
	case ColorSlot::Accent: return st::windowActiveTextFg->c;
	case ColorSlot::OutBubble: return st::msgOutBg->c;
	case ColorSlot::InBubble: return st::msgInBg->c;
	case ColorSlot::ChatList: return st::dialogsBg->c;
	case ColorSlot::Glass: {
		auto result = st::glassBg->c;
		result.setAlpha(255);
		return result;
	}
	}
	Unexpected("Slot in Opal::EffectiveColor.");
}

void SetCustomColor(ColorSlot slot, std::optional<QColor> color) {
	if (color) {
		color->setAlpha(255);
	}
	auto &value = Current()[int(slot)];
	if (value == color) {
		return;
	}
	value = color;
	Save();
	Apply();
	Changes.fire({});
}

void SetCustomColorEverywhere(ColorSlot slot, std::optional<QColor> color) {
	if (color) {
		color->setAlpha(255);
	}
	Day[int(slot)] = color;
	Night[int(slot)] = color;
	Save();
	Apply();
	Changes.fire({});
}

void ResetCustomColors() {
	Current() = Slots();
	Save();
	Apply();
	Changes.fire({});
}

QJsonObject ExportCustomColors() {
	auto object = QJsonObject();
	object.insert(u"day"_q, WriteSlots(Day));
	object.insert(u"night"_q, WriteSlots(Night));
	return object;
}

void ImportCustomColors(const QJsonObject &object) {
	ReadSlots(Day, object.value(u"day"_q).toObject());
	ReadSlots(Night, object.value(u"night"_q).toObject());
	Save();
	Apply();
	Changes.fire({});
}

const std::vector<ColorPreset> &AccentPresets() {
	static const auto result = std::vector<ColorPreset>{
		{ u"Opal"_q, QColor(0x7b, 0x61, 0xe8) },
		{ Opal::Tr(u"Ocean"_q), QColor(0x2f, 0x8c, 0xe5) },
		{ Opal::Tr(u"Teal"_q), QColor(0x1f, 0xa3, 0x96) },
		{ Opal::Tr(u"Lime"_q), QColor(0x4c, 0xaf, 0x50) },
		{ Opal::Tr(u"Amber"_q), QColor(0xe8, 0x9b, 0x1e) },
		{ Opal::Tr(u"Coral"_q), QColor(0xe8, 0x5d, 0x4a) },
		{ Opal::Tr(u"Rose"_q), QColor(0xe0, 0x4f, 0x8f) },
		{ Opal::Tr(u"Graphite"_q), QColor(0x6b, 0x72, 0x80) },
	};
	return result;
}

rpl::producer<> CustomColorsChanged() {
	return Changes.events();
}

QByteArray SavePaletteWithoutCustomColors() {
	const auto main = style::main_palette::get();
	if (Names.empty()) {
		return style::main_palette::save();
	}
	auto copy = style::palette();
	copy = *main;
	for (auto i = 0; i != int(Names.size()); ++i) {
		if (!Written[i]
			|| main->colorAtIndex(Indices[i])->c.rgba() != Written[i]->rgba()) {
			continue;
		}
		const auto &original = Originals[i];
		copy.setColor(
			Names[i],
			uchar(original.red()),
			uchar(original.green()),
			uchar(original.blue()),
			uchar(original.alpha()));
	}
	return copy.save();
}

void StartColors() {
	static auto started = false;
	if (started) {
		return;
	}
	started = true;
	Load();
	static auto lifetime = rpl::lifetime();
	style::PaletteChanged(
	) | rpl::on_next([] {
		Apply();
	}, lifetime);
	crl::on_main([] { Apply(); });
}

} // namespace Opal
