/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Opal {

enum class Option {
	GhostReadReceipts,
	GhostTyping,
	GhostOnline,
	GhostStories,
	KeepDeleted,
	KeepEditHistory,
	ShowIds,
	HideAllChatsTab,
	HideTabCounters,
	ShowSeconds,
	HideStories,
	GlassEnabled,
	FullNumbers,
	HideShareButton,
	GhostReadOnSend,
	HideHeaderStatus,
	CenterTitle,
	HidePremiumButtons,
	DisableSpoilers,
	HideReactions,
	HideEditedMark,
	HideStickerTime,
	UnlimitedRecentStickers,
	SnowEffect,
	AdminShortcuts,
	HidePhoneNumber,
	EditedIcon,
	WidePosts,
	AdBlock,
	RemoveMessageTail,
	ReplyColors,
	ReplyEmoji,
	ReplyBackground,
	FilterZalgo,
	AddCommaAfterMention,
	ShowSaveMessage,
	ShowRepeatMessage,
	ShowForwardsCount,
	InlineResults,
	InlineCalculator,
	InlineUnits,
	InlineCurrency,
	AmoledBlack,
	FilterWordsEnabled,
	ConfirmStickers,
	ConfirmGifs,
	ConfirmVoice,
	GlassPanels,
	StripTracking,
	NoLinkPreviews,
	Snippets,
	ChatTabs,
	AnimatedAurora,
	AutoUpdateCheck,
	ChatLockHello,
	FreeTranslation,
	FreeRepeat,
	NotifyReactions,
	KeepOnDisk,
	KeywordAlerts,
	PrivacyBlur,
	SmoothScrolling,
	NightSchedule,
	CompactDensity,
	LocalFolderTags,
	ChatTabPreview,
};

enum class Number {
	AvatarRadius,
	StickerSize,
	BlurRadius,
	GlassTint,
	AppIcon,
	HiddenMenuItems,
	HiddenComposeButtons,
	HiddenReactionsIn,
	IconPack,
	VoiceSpeed,
	PanelTint,
	BubbleRadius,
	VideoSpeed,
	// QLocale::Language last picked for translating outgoing messages.
	OutgoingTranslateTo,
	// Night schedule window, in minutes after midnight (local time).
	NightFrom,
	NightTo,
};

[[nodiscard]] bool Enabled(Option option);
[[nodiscard]] rpl::producer<bool> EnabledValue(Option option);
void SetEnabled(Option option, bool enabled);

[[nodiscard]] int Get(Number number);
[[nodiscard]] rpl::producer<int> GetValue(Number number);
void Set(Number number, int value);

struct Range {
	int min = 0;
	int max = 0;
};
[[nodiscard]] Range NumberRange(Number number);

// Bits of Number::HiddenComposeButtons: gift, bot commands,
// silent, suggest post, send as.
[[nodiscard]] bool ComposeButtonHidden(int index);

// Number::VoiceSpeed: 0 keeps the last used speed, otherwise the speed
// every voice or round video message starts with.
[[nodiscard]] float64 VoiceSpeedValue(int index);
[[nodiscard]] int VoiceSpeedsCount();

// Messages containing one of these words (case-insensitive) are collapsed
// when Option::FilterWordsEnabled is on.
[[nodiscard]] QStringList FilterWords();
[[nodiscard]] rpl::producer<QStringList> FilterWordsValue();
void SetFilterWords(QStringList words);
[[nodiscard]] bool MatchesFilterWords(const QString &text);

// Fires (after the change) when an option that changes how messages are
// laid out or drawn is switched, so open chats can rebuild their views.
[[nodiscard]] rpl::producer<> MessageLookChanges();

// Whether the night schedule window covers the current local time.
[[nodiscard]] bool NightScheduledNow();

void ResetAll();

// Colors, glass and bubble shape as a shareable theme file.
[[nodiscard]] QByteArray ExportTheme();
bool ImportTheme(const QByteArray &json);

// Backup of all Opal preferences as JSON.
[[nodiscard]] QByteArray ExportJson();
bool ImportJson(const QByteArray &json);

// Lets one read request through ghost mode, used when replying.
void AllowNextRead(uint64 peerId);
[[nodiscard]] bool ConsumeAllowedRead(uint64 peerId);
[[nodiscard]] bool ReadAllowed(uint64 peerId);

// Applies the stored values to the UI and keeps them in sync.
void Start();

} // namespace Opal
