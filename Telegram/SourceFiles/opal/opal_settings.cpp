/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_settings.h"
#include "opal/opal_iconpacks.h"
#include "opal/opal_colors.h"
#include "opal/opal_crypto.h"
#include "opal/opal_glass_panels.h"
#include "opal/opal_palette.h"
#include "opal/opal_history.h"
#include "opal/opal_privacy.h"
#include "opal/opal_reminders.h"
#include "ui/chat/chat_style_radius.h"

#include "base/timer.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "tray.h"
#include "window/themes/window_theme.h"

#include "ui/effects/glass_surface.h"
#include "ui/userpic_roundness.h"
#include "ui/widgets/scroll_area.h"

#include "styles/style_chat.h"
#include "styles/style_dialogs.h"

#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>
#include <QtCore/QTime>

namespace Opal {
namespace {

struct OptionEntry {
	Option option;
	QString key;
	bool fallback = false;
};

struct NumberEntry {
	Number number;
	QString key;
	int fallback = 0;
	Range range;
};

const auto kOptions = std::array<OptionEntry, 66>{ {
	{ Option::GhostReadReceipts, u"ghost_read_receipts"_q },
	{ Option::GhostTyping, u"ghost_typing"_q },
	{ Option::GhostOnline, u"ghost_online"_q },
	{ Option::GhostStories, u"ghost_stories"_q },
	{ Option::KeepDeleted, u"keep_deleted"_q },
	{ Option::KeepEditHistory, u"keep_edit_history"_q },
	{ Option::ShowIds, u"show_ids"_q },
	{ Option::HideAllChatsTab, u"hide_all_chats_tab"_q },
	{ Option::HideTabCounters, u"hide_tab_counters"_q },
	{ Option::ShowSeconds, u"show_seconds"_q },
	{ Option::HideStories, u"hide_stories"_q },
	{ Option::GlassEnabled, u"glass_enabled"_q, true },
	{ Option::FullNumbers, u"full_numbers"_q },
	{ Option::HideShareButton, u"hide_share_button"_q },
	{ Option::GhostReadOnSend, u"ghost_read_on_send"_q, true },
	{ Option::HideHeaderStatus, u"hide_header_status"_q },
	{ Option::CenterTitle, u"center_title"_q },
	{ Option::HidePremiumButtons, u"hide_premium_buttons"_q },
	{ Option::DisableSpoilers, u"disable_spoilers"_q },
	{ Option::HideReactions, u"hide_reactions"_q },
	{ Option::HideEditedMark, u"hide_edited_mark"_q },
	{ Option::HideStickerTime, u"hide_sticker_time"_q },
	{ Option::UnlimitedRecentStickers, u"unlimited_recent_stickers"_q },
	{ Option::SnowEffect, u"snow_effect"_q },
	{ Option::AdminShortcuts, u"admin_shortcuts"_q, true },
	{ Option::HidePhoneNumber, u"hide_phone_number"_q },
	{ Option::EditedIcon, u"edited_icon"_q },
	{ Option::WidePosts, u"wide_posts"_q },
	{ Option::AdBlock, u"ad_block"_q, true },
	{ Option::RemoveMessageTail, u"remove_message_tail"_q },
	{ Option::ReplyColors, u"reply_colors"_q, true },
	{ Option::ReplyEmoji, u"reply_emoji"_q, true },
	{ Option::ReplyBackground, u"reply_background"_q, true },
	{ Option::FilterZalgo, u"filter_zalgo"_q, true },
	{ Option::AddCommaAfterMention, u"add_comma_after_mention"_q },
	{ Option::ShowSaveMessage, u"show_save_message"_q },
	{ Option::ShowRepeatMessage, u"show_repeat_message"_q },
	{ Option::ShowForwardsCount, u"show_forwards_count"_q },
	{ Option::InlineResults, u"inline_results"_q, true },
	{ Option::InlineCalculator, u"inline_calculator"_q, true },
	{ Option::InlineUnits, u"inline_units"_q, true },
	{ Option::InlineCurrency, u"inline_currency"_q, true },
	{ Option::AmoledBlack, u"amoled_black"_q, false },
	{ Option::FilterWordsEnabled, u"filter_words_enabled"_q, false },
	{ Option::ConfirmStickers, u"confirm_stickers"_q, false },
	{ Option::ConfirmGifs, u"confirm_gifs"_q, false },
	{ Option::ConfirmVoice, u"confirm_voice"_q, false },
	{ Option::GlassPanels, u"glass_panels"_q, true },
	{ Option::StripTracking, u"strip_tracking"_q, true },
	{ Option::NoLinkPreviews, u"no_link_previews"_q, false },
	{ Option::Snippets, u"snippets"_q, true },
	{ Option::ChatTabs, u"chat_tabs"_q, true },
	{ Option::AnimatedAurora, u"animated_aurora"_q, false },
	{ Option::AutoUpdateCheck, u"auto_update_check"_q, true },
	{ Option::ChatLockHello, u"chat_lock_hello"_q, true },
	{ Option::FreeTranslation, u"free_translation"_q, true },
	{ Option::FreeRepeat, u"free_repeat"_q, true },
	{ Option::NotifyReactions, u"notify_reactions"_q, true },
	{ Option::KeepOnDisk, u"keep_on_disk"_q, true },
	{ Option::KeywordAlerts, u"keyword_alerts"_q, false },
	{ Option::PrivacyBlur, u"privacy_blur"_q, false },
	{ Option::SmoothScrolling, u"smooth_scrolling"_q, true },
	{ Option::NightSchedule, u"night_schedule"_q, false },
	{ Option::CompactDensity, u"compact_density"_q, false },
	{ Option::LocalFolderTags, u"local_folder_tags"_q, false },
	{ Option::ChatTabPreview, u"chat_tab_preview"_q, true },
} };

const auto kNumbers = std::array<NumberEntry, 16>{ {
	{ Number::AvatarRadius, u"avatar_radius"_q, 50, { 0, 50 } },
	{ Number::StickerSize, u"sticker_size"_q, 100, { 50, 150 } },
	{ Number::BlurRadius, u"blur_radius"_q, 6, { 1, 16 } },
	{ Number::GlassTint, u"glass_tint"_q, 72, { 0, 100 } },
	{ Number::AppIcon, u"app_icon"_q, 0, { 0, 6 } },
	{ Number::HiddenMenuItems, u"hidden_menu_items"_q, 0, { 0, 1023 } },
	{ Number::HiddenComposeButtons, u"hidden_compose_buttons"_q, 0, { 0, 31 } },
	{ Number::HiddenReactionsIn, u"hidden_reactions_in"_q, 0, { 0, 7 } },
	{ Number::IconPack, u"icon_pack"_q, 0, { 0, 63 } },
	{ Number::VoiceSpeed, u"voice_speed"_q, 0, { 0, 5 } },
	{ Number::PanelTint, u"panel_tint"_q, 40, { 20, 100 } },
	{ Number::BubbleRadius, u"bubble_radius"_q, 18, { 0, 24 } },
	{ Number::VideoSpeed, u"video_speed"_q, 0, { 0, 5 } },
	{ Number::OutgoingTranslateTo, u"outgoing_translate_to"_q, 0, { 0, 9999 } },
	{ Number::NightFrom, u"night_from"_q, 21 * 60, { 0, 24 * 60 - 1 } },
	{ Number::NightTo, u"night_to"_q, 7 * 60, { 0, 24 * 60 - 1 } },
} };

constexpr auto kVoiceSpeeds = std::array<float64, 6>{
	0., 1., 1.25, 1.5, 1.75, 2.
};

const auto kFilterWordsKey = u"filter_words"_q;

[[nodiscard]] QStringList ReadWords(const QJsonValue &value) {
	auto result = QStringList();
	for (const auto &word : value.toArray()) {
		const auto trimmed = word.toString().trimmed();
		if (!trimmed.isEmpty() && !result.contains(trimmed, Qt::CaseInsensitive)) {
			result.push_back(trimmed);
		}
	}
	return result;
}

[[nodiscard]] QJsonArray WriteWords(const QStringList &words) {
	auto result = QJsonArray();
	for (const auto &word : words) {
		result.push_back(word);
	}
	return result;
}

[[nodiscard]] QString FilePath() {
	return cWorkingDir() + u"tdata/opal.json"_q;
}

[[nodiscard]] const NumberEntry &Find(Number number) {
	for (const auto &entry : kNumbers) {
		if (entry.number == number) {
			return entry;
		}
	}
	Unexpected("Number in Opal::Find.");
}

class Store final {
public:
	Store();

	[[nodiscard]] rpl::variable<bool> &option(Option option);
	[[nodiscard]] rpl::variable<int> &number(Number number);
	[[nodiscard]] rpl::variable<QStringList> &words() {
		return _words;
	}
	void save();

private:
	rpl::variable<QStringList> _words;
	base::flat_map<Option, rpl::variable<bool>> _options;
	base::flat_map<Number, rpl::variable<int>> _numbers;

};

Store::Store() {
	auto object = QJsonObject();
	auto file = QFile(FilePath());
	if (file.open(QIODevice::ReadOnly)) {
		object = QJsonDocument::fromJson(file.readAll()).object();
	}
	for (const auto &entry : kOptions) {
		_options.emplace(
			entry.option,
			object.value(entry.key).toBool(entry.fallback));
	}
	for (const auto &entry : kNumbers) {
		_numbers.emplace(
			entry.number,
			std::clamp(
				object.value(entry.key).toInt(entry.fallback),
				entry.range.min,
				entry.range.max));
	}
	_words = ReadWords(object.value(kFilterWordsKey));
}

rpl::variable<bool> &Store::option(Option option) {
	return _options[option];
}

rpl::variable<int> &Store::number(Number number) {
	return _numbers[number];
}

void Store::save() {
	auto object = QJsonObject();
	for (const auto &entry : kOptions) {
		object.insert(entry.key, _options[entry.option].current());
	}
	for (const auto &entry : kNumbers) {
		object.insert(entry.key, _numbers[entry.number].current());
	}
	object.insert(kFilterWordsKey, WriteWords(_words.current()));
	auto file = QSaveFile(FilePath());
	if (file.open(QIODevice::WriteOnly)) {
		file.write(QJsonDocument(object).toJson());
		file.commit();
	}
}

[[nodiscard]] Store &Instance() {
	static auto result = Store();
	return result;
}

} // namespace

bool Enabled(Option option) {
	return Instance().option(option).current();
}

rpl::producer<bool> EnabledValue(Option option) {
	return Instance().option(option).value();
}

void SetEnabled(Option option, bool enabled) {
	auto &value = Instance().option(option);
	if (value.current() != enabled) {
		value = enabled;
		Instance().save();
	}
}

int Get(Number number) {
	return Instance().number(number).current();
}

rpl::producer<int> GetValue(Number number) {
	return Instance().number(number).value();
}

void Set(Number number, int value) {
	const auto range = Find(number).range;
	value = std::clamp(value, range.min, range.max);
	auto &variable = Instance().number(number);
	if (variable.current() != value) {
		variable = value;
		Instance().save();
	}
}

Range NumberRange(Number number) {
	return Find(number).range;
}

base::flat_set<uint64> &AllowedReads() {
	static auto result = base::flat_set<uint64>();
	return result;
}

void AllowNextRead(uint64 peerId) {
	AllowedReads().emplace(peerId);
}

bool ReadAllowed(uint64 peerId) {
	return AllowedReads().contains(peerId);
}

bool ConsumeAllowedRead(uint64 peerId) {
	return AllowedReads().remove(peerId);
}

QByteArray ExportJson() {
	auto &store = Instance();
	auto object = QJsonObject();
	for (const auto &entry : kOptions) {
		object.insert(entry.key, store.option(entry.option).current());
	}
	for (const auto &entry : kNumbers) {
		object.insert(entry.key, store.number(entry.number).current());
	}
	object.insert(kFilterWordsKey, WriteWords(store.words().current()));
	return QJsonDocument(object).toJson();
}

bool ImportJson(const QByteArray &json) {
	auto error = QJsonParseError();
	const auto document = QJsonDocument::fromJson(json, &error);
	if (error.error != QJsonParseError::NoError || !document.isObject()) {
		return false;
	}
	const auto object = document.object();
	auto &store = Instance();
	for (const auto &entry : kOptions) {
		const auto value = object.value(entry.key);
		if (value.isBool()) {
			store.option(entry.option) = value.toBool();
		}
	}
	for (const auto &entry : kNumbers) {
		const auto value = object.value(entry.key);
		if (value.isDouble()) {
			store.number(entry.number) = std::clamp(
				value.toInt(),
				entry.range.min,
				entry.range.max);
		}
	}
	if (object.value(kFilterWordsKey).isArray()) {
		store.words() = ReadWords(object.value(kFilterWordsKey));
	}
	store.save();
	return true;
}

namespace {

const auto kThemeOptions = { Option::GlassEnabled, Option::GlassPanels,
	Option::AmoledBlack, Option::RemoveMessageTail };
const auto kThemeNumbers = { Number::BlurRadius, Number::GlassTint,
	Number::PanelTint, Number::BubbleRadius, Number::AvatarRadius };

} // namespace

QByteArray ExportTheme() {
	auto object = QJsonObject();
	object.insert(u"opal_theme"_q, 1);
	object.insert(u"colors"_q, ExportCustomColors());
	auto values = QJsonObject();
	for (const auto option : kThemeOptions) {
		for (const auto &entry : kOptions) {
			if (entry.option == option) {
				values.insert(entry.key, Enabled(option));
			}
		}
	}
	for (const auto number : kThemeNumbers) {
		values.insert(Find(number).key, Get(number));
	}
	object.insert(u"values"_q, values);
	return QJsonDocument(object).toJson();
}

bool ImportTheme(const QByteArray &json) {
	auto error = QJsonParseError();
	const auto document = QJsonDocument::fromJson(json, &error);
	if (error.error != QJsonParseError::NoError
		|| !document.isObject()
		|| !document.object().contains(u"opal_theme"_q)) {
		return false;
	}
	const auto object = document.object();
	const auto values = object.value(u"values"_q).toObject();
	for (const auto option : kThemeOptions) {
		for (const auto &entry : kOptions) {
			if (entry.option == option && values.value(entry.key).isBool()) {
				SetEnabled(option, values.value(entry.key).toBool());
			}
		}
	}
	for (const auto number : kThemeNumbers) {
		const auto value = values.value(Find(number).key);
		if (value.isDouble()) {
			Set(number, value.toInt());
		}
	}
	ImportCustomColors(object.value(u"colors"_q).toObject());
	return true;
}

QStringList FilterWords() {
	return Instance().words().current();
}

rpl::producer<> MessageLookChanges() {
	return rpl::make_producer<>([](const auto &consumer) {
		auto lifetime = rpl::lifetime();
		auto result = std::vector<rpl::producer<>>();
		for (const auto option : {
			Option::ShowSeconds,
			Option::FullNumbers,
			Option::HideShareButton,
			Option::DisableSpoilers,
			Option::HideReactions,
			Option::HideEditedMark,
			Option::HideStickerTime,
			Option::EditedIcon,
			Option::WidePosts,
			Option::RemoveMessageTail,
			Option::ReplyColors,
			Option::ReplyEmoji,
			Option::ReplyBackground,
			Option::FilterZalgo,
			Option::ShowForwardsCount,
			Option::FilterWordsEnabled,
			Option::CompactDensity,
		}) {
			result.push_back(EnabledValue(option) | rpl::skip(1) | rpl::to_empty);
		}
		for (const auto number : {
			Number::StickerSize,
			Number::HiddenReactionsIn,
		}) {
			result.push_back(GetValue(number) | rpl::skip(1) | rpl::to_empty);
		}
		result.push_back(FilterWordsValue() | rpl::skip(1) | rpl::to_empty);
		for (auto &producer : result) {
			std::move(producer) | rpl::on_next([=] {
				consumer.put_next({});
			}, lifetime);
		}
		return lifetime;
	});
}

rpl::producer<QStringList> FilterWordsValue() {
	return Instance().words().value();
}

void SetFilterWords(QStringList words) {
	auto array = QJsonArray();
	for (const auto &word : words) {
		array.push_back(word);
	}
	words = ReadWords(array);
	auto &variable = Instance().words();
	if (variable.current() != words) {
		variable = words;
		Instance().save();
	}
}

bool MatchesFilterWords(const QString &text) {
	if (!Enabled(Option::FilterWordsEnabled) || text.isEmpty()) {
		return false;
	}
	for (const auto &word : Instance().words().current()) {
		if (text.contains(word, Qt::CaseInsensitive)) {
			return true;
		}
	}
	return false;
}

bool ComposeButtonHidden(int index) {
	return (Get(Number::HiddenComposeButtons) & (1 << index)) != 0;
}

float64 VoiceSpeedValue(int index) {
	return kVoiceSpeeds[std::clamp(index, 0, VoiceSpeedsCount() - 1)];
}

int VoiceSpeedsCount() {
	return int(kVoiceSpeeds.size());
}

bool NightScheduledNow() {
	const auto from = Get(Number::NightFrom);
	const auto to = Get(Number::NightTo);
	const auto time = QTime::currentTime();
	const auto now = time.hour() * 60 + time.minute();
	if (from == to) {
		return false;
	}
	return (from < to)
		? (now >= from && now < to)
		: (now >= from || now < to);
}

namespace {

// Compact density rewrites the default chat row and the message margin in
// place. Those style objects are not const (only their st:: references
// are), and Opal::Start() runs right after style::StartManager().
void ApplyDensity(bool compact) {
	static const auto row = st::defaultDialogRow;
	static const auto margin = st::msgMargin;
	auto &r = const_cast<style::DialogRow&>(st::defaultDialogRow);
	auto &m = const_cast<style::margins&>(st::msgMargin);
	if (!compact) {
		r = row;
		m = margin;
		return;
	}
	const auto px = [](int value) { return style::ConvertScale(value); };
	r.height = px(56);
	r.padding = style::margins(
		row.padding.left(),
		px(7),
		row.padding.right(),
		px(7));
	r.photoSize = px(42);
	r.nameLeft = r.textLeft = row.padding.left() + r.photoSize + px(12);
	r.nameTop = px(8);
	r.textTop = px(29);
	m = style::margins(margin.left(), px(3), margin.right(), px(1));
}

// Acts only when the scheduled state flips (or the schedule is turned on),
// so a manual night mode toggle sticks until the next boundary.
void StartNightSchedule(rpl::lifetime &lifetime) {
	struct State {
		base::Timer timer;
		base::Timer first;
		std::optional<bool> last;
	};
	const auto state = lifetime.make_state<State>();
	const auto check = [=](bool force) {
		if (!Enabled(Option::NightSchedule)) {
			state->last = std::nullopt;
			return;
		}
		const auto night = NightScheduledNow();
		if (!force && state->last == night) {
			return;
		}
		state->last = night;
		if (Window::Theme::IsNightMode() != night) {
			Window::Theme::ToggleNightMode();
			Window::Theme::KeepApplied();
		}
	};
	state->timer.setCallback([=] { check(false); });
	const auto updateTimer = [=] {
		if (!Enabled(Option::NightSchedule)) {
			state->timer.cancel();
			state->first.cancel();
		} else if (!state->timer.isActive()) {
			state->timer.callEach(30 * crl::time(1000));
		}
	};
	rpl::merge(
		EnabledValue(Option::NightSchedule) | rpl::skip(1) | rpl::to_empty,
		GetValue(Number::NightFrom) | rpl::skip(1) | rpl::to_empty,
		GetValue(Number::NightTo) | rpl::skip(1) | rpl::to_empty
	) | rpl::on_next([=] {
		updateTimer();
		if (Enabled(Option::NightSchedule)
			&& Core::App().settings().systemDarkModeEnabled()) {
			// Following the OS would fight the schedule.
			Core::App().settings().setSystemDarkModeEnabled(false);
			Core::App().saveSettingsDelayed();
		}
		check(true);
	}, lifetime);
	// The theme is ready a moment after start.
	state->first.setCallback([=] { check(true); });
	if (Enabled(Option::NightSchedule)) {
		updateTimer();
		state->first.callOnce(3 * crl::time(1000));
	}
}

} // namespace

void Start() {
	if (!Crypto::SelfTest()) {
		LOG(("Opal Error: crypto self test failed."));
	}
	StartIconPacks();
	StartColors();
	StartGlassPanels();
	StartCommandPalette();
	StartKept();
	StartGlobalHotkeys();
	StartReminders();
	static auto lifetime = rpl::lifetime();
	lifetime.destroy();
	GetValue(Number::BubbleRadius) | rpl::on_next([](int value) {
		Ui::SetBubbleRadiusOverride((value == 18)
			? std::nullopt
			: std::make_optional(value));
	}, lifetime);
	GetValue(Number::BubbleRadius) | rpl::skip(1) | rpl::on_next([] {
		// Chat styles rebuild their cached corners on palette changes.
		style::NotifyPaletteChanged();
	}, lifetime);
	EnabledValue(Option::SmoothScrolling) | rpl::on_next([](bool value) {
		Ui::ScrollArea::SetSmoothWheel(value);
	}, lifetime);
	GetValue(Number::AvatarRadius) | rpl::on_next([](int value) {
		Ui::SetUserpicRoundness(value);
	}, lifetime);
	GetValue(Number::GlassTint) | rpl::on_next([](int value) {
		Ui::SetGlassTintOpacity(value / 100.);
	}, lifetime);
	GetValue(Number::AppIcon) | rpl::skip(1) | rpl::on_next([] {
		Core::App().refreshApplicationIcon();
		Core::App().tray().updateIconCounters();
	}, lifetime);
	EnabledValue(Option::GlassEnabled) | rpl::on_next([](bool value) {
		Ui::SetGlassEnabled(value);
	}, lifetime);
	// Before any chat list or chat subscribes to MessageLookChanges().
	EnabledValue(Option::CompactDensity) | rpl::on_next([](bool compact) {
		ApplyDensity(compact);
	}, lifetime);
	StartNightSchedule(lifetime);
	// Wherever AMOLED is switched (settings, the welcome tour, the command
	// palette, a theme from the store), swap the night palette right away.
	EnabledValue(Option::AmoledBlack) | rpl::skip(1) | rpl::on_next([] {
		if (Window::Theme::IsNightMode()) {
			Window::Theme::Apply(Window::Theme::NightThemePath());
			Window::Theme::KeepApplied();
		}
	}, lifetime);
}

void ResetAll() {
	auto &store = Instance();
	for (const auto &entry : kOptions) {
		store.option(entry.option) = entry.fallback;
	}
	for (const auto &entry : kNumbers) {
		store.number(entry.number) = entry.fallback;
	}
	store.save();
}

} // namespace Opal
