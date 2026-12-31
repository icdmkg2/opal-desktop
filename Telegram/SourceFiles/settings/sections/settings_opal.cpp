/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "settings/sections/settings_opal.h"
#include "opal/opal_lang.h"
#include "window/themes/window_theme.h"
#include "opal/opal_iconpacks.h"
#include "opal/opal_backup.h"
#include "opal/opal_cloud.h"
#include "opal/opal_colors.h"
#include "opal/opal_snippets.h"
#include "opal/opal_chat_lock.h"
#include "opal/opal_chat_tools.h"
#include "ui/widgets/color_editor.h"

#include "base/platform/base_platform_info.h"
#include "base/system_unlock.h"
#include "core/file_utilities.h"
#include "opal/opal_history.h"
#include "opal/opal_alerts.h"
#include "opal/opal_privacy.h"
#include "opal/opal_media_duplicates.h"

#include "opal/opal_icons.h"

#include "opal/opal_updater.h"
#include "opal/opal_ghost.h"
#include "opal/opal_recurring.h"
#include "opal/opal_smart_folders.h"
#include "opal/opal_theme_store.h"
#include "opal/opal_version.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "storage/localstorage.h"
#include "ui/boxes/choose_font_box.h"
#include "ui/chat/chat_theme.h"
#include "window/section_widget.h"
#include "core/version.h"
#include "opal/opal_settings.h"
#include "settings/settings_common.h"
#include "settings/settings_common_session.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/fields/input_field.h"
#include "lang/lang_keys.h"
#include "lang/lang_instance.h"

#include "lang_auto_counts.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/search_field_controller.h"
#include "ui/ui_utility.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/chat_filters_tabs_mode.h"
#include "ui/widgets/continuous_sliders.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/wrap/slide_wrap.h"
#include "mainwindow.h"
#include "window/main_window.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_opal.h"
#include "styles/style_settings.h"

namespace Settings {
namespace {

using Option = ::Opal::Option;
using Number = ::Opal::Number;

[[nodiscard]] QString UnlockLabel() {
	return Platform::IsWindows()
		? u"Unlock with Windows Hello"_q
		: u"Unlock with system authentication"_q;
}

[[nodiscard]] bool UnlockSupported() {
	return !Platform::IsLinux() || rpl::variable<base::SystemUnlockAvailability>(
		base::SystemUnlockStatus()).current().available;
}

enum class Category {
	Privacy,
	Locks,
	Appearance,
	Effects,
	Interface,
	Messages,
	Menus,
	Sending,
	Media,
	History,
	Tools,
	Cloud,
	Updates,
};

struct CategoryInfo {
	Category id = Category::Privacy;
	QString title;
	QString summary;
	QString intro;
	const style::icon *icon = nullptr;
	QColor color;
	QColor color2;
};

struct CategoryGroup {
	QString title;
	std::vector<Category> list;
};

[[nodiscard]] const std::vector<CategoryInfo> &Categories() {
	static const auto result = std::vector<CategoryInfo>{
		{
			Category::Privacy,
			Opal::Tr(u"Privacy"_q),
			Opal::Tr(u"Ghost mode, privacy screen, hotkeys"_q),
			Opal::Tr(u"Read and type without being seen, and hide Opal the moment "
				"someone looks at your screen."_q),
			&st::opalCategoryIconPrivacy,
			QColor(0x4c, 0xb8, 0x4f),
		},
		{
			Category::Locks,
			Opal::Tr(u"Locked chats"_q),
			Opal::Tr(Platform::IsWindows()
				? u"Chat code, hidden chats, Windows Hello"_q
				: UnlockSupported()
				? u"Chat code, hidden chats, system authentication"_q
				: u"Chat code, hidden chats"_q),
			Opal::Tr(u"Keep chosen chats behind a code, or out of the list "
				"altogether."_q),
			&st::opalCategoryIconLocks,
			QColor(0x5b, 0x7a, 0x9c),
		},
		{
			Category::Appearance,
			Opal::Tr(u"Appearance"_q),
			Opal::Tr(u"App icon, colors, icon pack, font"_q),
			Opal::Tr(u"Make Opal yours: its icon, its colors and the shapes it is "
				"drawn with."_q),
			&st::opalCategoryIconAppearance,
			QColor(0xe2, 0x5f, 0xa8),
		},
		{
			Category::Effects,
			Opal::Tr(u"Glass and effects"_q),
			Opal::Tr(u"Blur, frosted panels, aurora, snow"_q),
			Opal::Tr(u"The frosted glass over your chats, and a little motion "
				"behind them."_q),
			&st::opalCategoryIconEffects,
			QColor(0x2f, 0xb4, 0xd4),
		},
		{
			Category::Interface,
			Opal::Tr(u"Chat layout"_q),
			Opal::Tr(u"Folders, tabs, chat header"_q),
			Opal::Tr(u"Organize chats into folders and adjust the chat list "
				"and header."_q),
			&st::opalCategoryIconInterface,
			QColor(0x3d, 0x8b, 0xf0),
		},
		{
			Category::Messages,
			Opal::Tr(u"Messages"_q),
			Opal::Tr(u"Bubbles, replies, reactions, stickers"_q),
			Opal::Tr(u"How messages look: their bubbles, the details under them and "
				"what sits around them."_q),
			&st::opalCategoryIconMessages,
			QColor(0xf2, 0x9b, 0x2a),
		},
		{
			Category::Menus,
			Opal::Tr(u"Menus and field"_q),
			Opal::Tr(u"Right-click menu, message field buttons"_q),
			Opal::Tr(u"Choose what the right-click menu and the message field "
				"offer."_q),
			&st::opalCategoryIconMenus,
			QColor(0x5d, 0x6c, 0xe8),
		},
		{
			Category::Sending,
			Opal::Tr(u"Sending"_q),
			Opal::Tr(u"Confirmations, links, snippets, calculator"_q),
			Opal::Tr(u"Fewer misclicks and cleaner links, plus shortcuts for what "
				"you type often."_q),
			&st::opalCategoryIconSending,
			QColor(0x27, 0x9c, 0xe6),
		},
		{
			Category::Media,
			Opal::Tr(u"Media"_q),
			Opal::Tr(u"Playback speed, downloads"_q),
			Opal::Tr(u"How voice messages and videos start playing."_q),
			&st::opalCategoryIconMedia,
			QColor(0xa8, 0x5c, 0xe0),
		},
		{
			Category::History,
			Opal::Tr(u"History and alerts"_q),
			Opal::Tr(u"Ads, filters, keyword alerts, kept messages"_q),
			Opal::Tr(u"Keep what others delete or edit, hear about the words that "
				"matter and hide the ones that don't."_q),
			&st::opalCategoryIconHistory,
			QColor(0xe5, 0x4d, 0x5c),
		},
		{
			Category::Tools,
			Opal::Tr(u"Tools"_q),
			Opal::Tr(u"IDs, admin shortcuts, translation"_q),
			Opal::Tr(u"Extra tools for power users, admins and multilingual "
				"chats."_q),
			&st::opalCategoryIconTools,
			QColor(0x22, 0xa3, 0x93),
		},
		{
			Category::Cloud,
			u"Opal Cloud"_q,
			Opal::Tr(u"Encrypted backup, sign in with Telegram, news"_q),
			Opal::Tr(u"Sign in with Telegram to keep an end-to-end encrypted copy "
				"of your Opal setup in the cloud, and restore it on any "
				"computer."_q),
			&st::opalCategoryIconUpdates,
			QColor(0x3d, 0x8b, 0xf0),
			QColor(0xa8, 0x5c, 0xe0),
		},
		{
			Category::Updates,
			Opal::Tr(u"Updates and backup"_q),
			Opal::Tr(u"Updates, export, reset"_q),
			Opal::Tr(u"Keep Opal current and carry your preferences to another "
				"computer."_q),
			&st::opalCategoryIconUpdates,
			QColor(0x86, 0x8b, 0x96),
		},
	};
	return result;
}

[[nodiscard]] const std::vector<CategoryGroup> &CategoryGroups() {
	static const auto result = std::vector<CategoryGroup>{
		{
			Opal::Tr(u"Privacy and safety"_q),
			{ Category::Privacy, Category::Locks, Category::History },
		},
		{
			Opal::Tr(u"Look and feel"_q),
			{ Category::Appearance, Category::Effects, Category::Messages },
		},
		{
			Opal::Tr(u"Chats"_q),
			{
				Category::Interface,
				Category::Sending,
				Category::Menus,
				Category::Media,
				Category::Tools,
			},
		},
		{
			Opal::Tr(u"App and backups"_q),
			{ Category::Updates, Category::Cloud },
		},
	};
	return result;
}

[[nodiscard]] const CategoryInfo &InfoFor(Category category) {
	for (const auto &info : Categories()) {
		if (info.id == category) {
			return info;
		}
	}
	Unexpected("Category in InfoFor.");
}

void PaintTile(
		QPainter &p,
		QRect rect,
		int radius,
		QColor color,
		const style::icon &icon,
		const QImage &large = QImage(),
		QColor second = QColor(),
		bool cloud = false) {
	if (cloud) {
		::Opal::PaintCloudBadge(p, rect, radius);
		return;
	}
	auto gradient = second.isValid()
		? QLinearGradient(rect.topLeft(), rect.bottomRight())
		: QLinearGradient(rect.topLeft(), rect.bottomLeft());
	gradient.setColorAt(0., second.isValid() ? color : color.lighter(118));
	gradient.setColorAt(1., second.isValid() ? second : color);
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawRoundedRect(rect, radius, radius);
	if (large.isNull()) {
		icon.paintInCenter(p, rect, QColor(255, 255, 255));
	} else {
		const auto size = QSizeF(large.size()) / large.devicePixelRatio();
		p.drawImage(
			QRectF(
				rect.x() + (rect.width() - size.width()) / 2.,
				rect.y() + (rect.height() - size.height()) / 2.,
				size.width(),
				size.height()),
			large);
	}
}

constexpr auto kTileGlyphPercent = 125;
constexpr auto kHeroGlyphPercent = 220;

// A category on the main page: colored tile, name and what is inside.
class CategoryRow final : public Ui::RippleButton {
public:
	CategoryRow(QWidget *parent, const CategoryInfo &info)
	: RippleButton(parent, st::settingsButton.ripple)
	, _info(info) {
		setAccessibleName(_info.title);
		setAccessibleDescription(_info.summary);
		resize(width(), st::opalCategoryHeight);
		renderGlyph();
		style::PaletteChanged() | rpl::on_next([=] {
			renderGlyph();
			update();
		}, lifetime());
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		const auto radius = st::opalCategoryRowRadius;
		if (isOver() || isDown()) {
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(st::settingsButton.textBgOver);
			p.drawRoundedRect(rect(), radius, radius);
		}
		{
			auto clip = QPainterPath();
			clip.addRoundedRect(rect(), radius, radius);
			p.setClipPath(clip);
			paintRipple(p, 0, 0);
			p.setClipping(false);
		}
		{
			auto hq = PainterHighQualityEnabler(p);
			const auto size = st::opalCategoryTileSize;
			PaintTile(
				p,
				QRect(
					st::opalCategoryTileLeft,
					(height() - size) / 2,
					size,
					size),
				st::opalCategoryTileRadius,
				_info.color,
				*_info.icon,
				_glyph,
				_info.color2,
				_info.id == Category::Cloud);
		}
		const auto left = st::opalCategoryTextLeft;
		const auto available = width() - left - st::opalCategoryTextRight;
		const auto &title = st::opalCategoryTitleFont;
		const auto &sub = st::opalCategorySubFont;
		p.setPen(st::windowBoldFg);
		p.setFont(title);
		p.drawText(
			left,
			st::opalCategoryTitleTop + title->ascent,
			title->elided(_info.title, available));
		p.setPen(st::windowSubTextFg);
		p.setFont(sub);
		p.drawText(
			left,
			st::opalCategorySubTop + sub->ascent,
			sub->elided(_info.summary, available));
	}

private:
	void renderGlyph() {
		_glyph = _info.icon->instance(
			QColor(255, 255, 255),
			style::Scale() * kTileGlyphPercent / 100);
	}

	const CategoryInfo _info;
	QImage _glyph;

};

// Top of each category page: the category's tile, larger, over a line
// saying what the page is for.
void AddPageHero(
		not_null<Ui::VerticalLayout*> container,
		const CategoryInfo &info) {
	const auto hero = container->add(object_ptr<Ui::RpWidget>(container));
	const auto glyph = hero->lifetime().make_state<QImage>();
	const auto render = [=] {
		*glyph = info.icon->instance(
			QColor(255, 255, 255),
			std::min(style::kScaleMax, style::Scale() * kHeroGlyphPercent / 100));
	};
	render();
	style::PaletteChanged() | rpl::on_next([=] {
		render();
		hero->update();
	}, hero->lifetime());

	const auto flags = int(Qt::AlignHCenter | Qt::TextWordWrap);
	const auto textRect = [=](int width) {
		const auto textWidth = std::min(
			st::opalHeroTextWidth,
			width - 2 * st::opalCategoryTextRight);
		const auto top = st::opalHeroTop
			+ st::opalHeroTileSize
			+ st::opalHeroTextSkip;
		const auto bounds = QFontMetrics(st::opalHeroFont->f).boundingRect(
			QRect(0, 0, textWidth, 4 * st::opalHeroTileSize),
			flags,
			info.intro);
		return QRect(
			(width - textWidth) / 2,
			top,
			textWidth,
			bounds.height());
	};
	hero->widthValue(
	) | rpl::on_next([=](int width) {
		const auto text = textRect(width);
		hero->resize(width, text.y() + text.height() + st::opalHeroBottom);
	}, hero->lifetime());
	hero->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(hero);
		{
			auto hq = PainterHighQualityEnabler(p);
			const auto size = st::opalHeroTileSize;
			PaintTile(
				p,
				QRect(
					(hero->width() - size) / 2,
					st::opalHeroTop,
					size,
					size),
				st::opalHeroTileRadius,
				info.color,
				*info.icon,
				*glyph,
				info.color2,
				info.id == Category::Cloud);
		}
		p.setPen(st::windowSubTextFg);
		p.setFont(st::opalHeroFont);
		p.drawText(textRect(hero->width()), flags, info.intro);
	}, hero->lifetime());
	Ui::AddDivider(container);
}

[[nodiscard]] not_null<Ui::SettingsButton*> AddRow(
		not_null<Ui::VerticalLayout*> container,
		const QString &text,
		const style::icon &icon) {
	const auto button = AddButtonWithIcon(
		container,
		rpl::single(text),
		st::settingsButton,
		{ &icon });
	button->setObjectName(text);
	return button;
}

[[nodiscard]] not_null<Ui::SettingsButton*> AddLabeledRow(
		not_null<Ui::VerticalLayout*> container,
		const QString &text,
		rpl::producer<QString> label,
		const style::icon &icon) {
	const auto button = AddButtonWithLabel(
		container,
		rpl::single(text),
		std::move(label),
		st::settingsButton,
		{ &icon });
	button->setObjectName(text);
	return button;
}

void AddToggle(
		not_null<Ui::VerticalLayout*> container,
		const QString &text,
		Option option,
		const style::icon &icon) {
	const auto button = AddRow(container, text, icon);
	button->toggleOn(::Opal::EnabledValue(option));
	button->toggledChanges(
	) | rpl::on_next([=](bool enabled) {
		::Opal::SetEnabled(option, enabled);
	}, button->lifetime());
}

// Each bit of the number hides one thing; the toggle shows it.
void AddMaskToggles(
		not_null<Ui::VerticalLayout*> container,
		Number number,
		const std::vector<QString> &titles,
		const std::vector<const style::icon*> &icons) {
	for (auto i = 0; i != int(titles.size()); ++i) {
		const auto bit = (1 << i);
		const auto button = AddRow(
			container,
			titles[i],
			*icons[std::min(i, int(icons.size()) - 1)]);
		button->toggleOn(::Opal::GetValue(number) | rpl::map([=](int mask) {
			return !(mask & bit);
		}));
		button->toggledChanges(
		) | rpl::on_next([=](bool shown) {
			const auto mask = ::Opal::Get(number);
			::Opal::Set(number, shown ? (mask & ~bit) : (mask | bit));
		}, button->lifetime());
	}
}

void AddSection(
		not_null<Ui::VerticalLayout*> container,
		const QString &title) {
	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(title))->setObjectName(title);
}

void AddSlider(
		not_null<Ui::VerticalLayout*> container,
		const QString &title,
		Number number,
		int step,
		Fn<QString(int)> format) {
	const auto range = ::Opal::NumberRange(number);
	const auto count = (range.max - range.min) / step + 1;
	Ui::AddSubsectionTitle(container, rpl::single(title))->setObjectName(title);
	auto made = MakeSliderWithLabel(
		container,
		st::settingsScale,
		st::settingsScaleLabel,
		st::normalFont->spacew * 2,
		st::settingsScaleLabel.style.font->width(u"0000%"_q),
		true);
	container->add(std::move(made.widget), st::settingsBigScalePadding);
	const auto slider = made.slider;
	const auto label = made.label;
	const auto update = [=](int value) {
		label->setText(format(value));
	};
	update(::Opal::Get(number));
	slider->setPseudoDiscrete(
		count,
		[=](int index) { return range.min + index * step; },
		::Opal::Get(number),
		[=](int value) {
			update(value);
			::Opal::Set(number, value);
		});
}

void AddAbout(
		not_null<Ui::VerticalLayout*> container,
		const QString &text) {
	Ui::AddSkip(container);
	Ui::AddDividerText(container, rpl::single(text));
}

void ShowListBox(
		not_null<Window::SessionController*> controller,
		const QString &title,
		const QString &placeholder,
		const QString &current,
		Fn<void(QString)> save) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(title));
		box->setWidth(st::boxWideWidth);
		const auto field = box->addRow(object_ptr<Ui::InputField>(
			box,
			st::defaultInputField,
			Ui::InputField::Mode::MultiLine,
			rpl::single(placeholder),
			current));
		field->setMaxHeight(st::boxWideWidth);
		box->setFocusCallback([=] {
			field->setFocusFast();
		});
		box->addButton(rpl::single(Opal::Tr(u"Save"_q)), [=] {
			save(field->getLastText());
			box->closeBox();
		});
		box->addButton(tr::lng_cancel(), [=] {
			box->closeBox();
		});
	}));
}

[[nodiscard]] QString CountText(int count) {
	return count ? QString::number(count) : Opal::Tr(u"None"_q);
}

[[nodiscard]] QString TabsModeText(Ui::ChatsFiltersTabsMode mode) {
	using Mode = Ui::ChatsFiltersTabsMode;
	switch (mode) {
	case Mode::TextAndIcons: return Opal::Tr(u"Text and icons"_q);
	case Mode::IconsOnly: return Opal::Tr(u"Icons only"_q);
	case Mode::TextOnly: return Opal::Tr(u"Text only"_q);
	}
	return u"Default"_q;
}

[[nodiscard]] Ui::ChatsFiltersTabsMode NextTabsMode(
		Ui::ChatsFiltersTabsMode mode) {
	using Mode = Ui::ChatsFiltersTabsMode;
	switch (mode) {
	case Mode::Default: return Mode::TextAndIcons;
	case Mode::TextAndIcons: return Mode::IconsOnly;
	case Mode::IconsOnly: return Mode::TextOnly;
	}
	return Mode::Default;
}

void SetupPrivacy(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Ghost mode"_q));
	AddToggle(
		container,
		Opal::Tr(u"Don't send read receipts"_q),
		Option::GhostReadReceipts,
		st::menuIconMarkRead);
	AddToggle(
		container,
		Opal::Tr(u"Don't send typing status"_q),
		Option::GhostTyping,
		st::menuIconEdit);
	AddToggle(
		container,
		Opal::Tr(u"Always appear offline"_q),
		Option::GhostOnline,
		st::menuIconUserHide);
	AddToggle(
		container,
		Opal::Tr(u"Don't mark stories as viewed"_q),
		Option::GhostStories,
		st::menuIconStoriesPosted);
	AddToggle(
		container,
		Opal::Tr(u"Read chat when replying"_q),
		Option::GhostReadOnSend,
		st::menuIconReply);
	AddRow(
		container,
		Opal::Tr(u"Ghost chats"_q),
		st::menuIconStealthLocked
	)->setClickedCallback([=] {
		::Opal::ShowGhostChatsBox(controller);
	});
	AddAbout(
		container,
		Opal::Tr(u"Messages you read stay unread for the sender. Ghost chats keep "
		"ghost mode in chosen chats only: right-click a chat to add it."_q));

	AddSection(container, Opal::Tr(u"Privacy screen"_q));
	AddToggle(
		container,
		Opal::Tr(u"Blur when another app is focused"_q),
		Option::PrivacyBlur,
		st::menuIconSpoiler);
	if (::Opal::GlobalHotkeysSupported()) {
		using Hotkey = ::Opal::Hotkey;
		const auto addHotkey = [&](
				QString title,
				Hotkey hotkey,
				const style::icon &icon) {
			AddLabeledRow(
				container,
				title,
				::Opal::HotkeyLabelValue(hotkey),
				icon
			)->setClickedCallback([=] {
				::Opal::ShowHotkeyBox(controller, hotkey);
			});
		};
		addHotkey(
			Opal::Tr(u"Show or hide Opal"_q),
			Hotkey::ToggleWindow,
			st::menuIconKeysLegend);
		addHotkey(Opal::Tr(u"Panic key"_q), Hotkey::Panic, st::menuIconBlock);
	}
	AddToggle(
		container,
		Opal::Tr(u"Hide my phone number"_q),
		Option::HidePhoneNumber,
		st::menuIconPhone);
	AddAbout(
		container,
		Opal::Tr(u"For streams and screen sharing. Both keys work from any app; "
		"the panic key hides every window and locks Opal if you set a "
		"local passcode."_q));
	Ui::AddSkip(container);
}

void SetupLocks(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Chat code"_q));
	AddLabeledRow(
		container,
		Opal::Tr(u"Chat code"_q),
		rpl::single(rpl::empty) | rpl::then(
			::Opal::ChatLockChanges()
		) | rpl::map([] {
			return ::Opal::HasChatCode() ? Opal::Tr(u"Set"_q) : Opal::Tr(u"Not set"_q);
		}),
		st::menuIconLock
	)->setClickedCallback([=] {
		::Opal::ShowSetChatCodeBox(controller);
	});
	AddRow(
		container,
		Opal::Tr(u"Hidden chats"_q),
		st::menuIconArchive
	)->setClickedCallback([=] {
		::Opal::ShowHiddenChatsBox(controller);
	});
	if (UnlockSupported()) {
		AddToggle(
			container,
			Opal::Tr(UnlockLabel()),
			Option::ChatLockHello,
			Platform::IsWindows() ? st::menuIconWinHello : st::menuIconSystemPwd);
	}
	AddAbout(
		container,
		Opal::Tr(u"Right-click a chat to hide it or lock it; both ask for the chat "
		"code to open. Notifications still arrive. To lock Opal itself, "
		"set a local passcode in Privacy and Security."_q));
	Ui::AddSkip(container);
}

void AddAppIconPicker(not_null<Ui::VerticalLayout*> container) {
	const auto &icons = ::Opal::AppIcons();
	const auto count = int(icons.size());
	const auto size = st::opalIconPickerSize;
	const auto skip = st::opalIconPickerSkip;
	const auto labelSkip = st::opalIconPickerLabelSkip;
	const auto &font = st::defaultFlatLabel.style.font;
	// The selection ring sits outside the icon with a small gap.
	const auto gap = st::opalIconPickerRing;
	const auto stroke = std::max(st::lineWidth * 2, 2);
	const auto halo = gap + stroke;
	const auto cell = QSize(
		size + skip,
		halo + size + labelSkip + font->height + skip);
	const auto ratio = style::DevicePixelRatio();

	auto images = std::vector<QImage>();
	images.reserve(count);
	for (auto i = 0; i != count; ++i) {
		auto image = ::Opal::AppIconImage(i, false).scaled(
			size * ratio,
			size * ratio,
			Qt::IgnoreAspectRatio,
			Qt::SmoothTransformation);
		image.setDevicePixelRatio(ratio);
		images.push_back(std::move(image));
	}

	const auto widget = container->add(
		object_ptr<Ui::RpWidget>(container),
		st::opalIconPickerPadding);
	widget->setCursor(style::cur_pointer);
	const auto perRow = [=](int width) {
		return std::max((width + skip) / cell.width(), 1);
	};
	const auto rect = [=](int index, int width) {
		const auto columns = perRow(width);
		const auto used = columns * cell.width() - skip;
		const auto left = std::max((width - used) / 2, 0);
		return QRect(
			left + (index % columns) * cell.width(),
			(index / columns) * cell.height() + halo,
			size,
			size);
	};
	widget->widthValue(
	) | rpl::on_next([=](int width) {
		const auto rows = (count + perRow(width) - 1) / perRow(width);
		widget->resize(width, rows * cell.height());
	}, widget->lifetime());

	widget->paintRequest(
	) | rpl::on_next([=, images = std::move(images)] {
		auto p = QPainter(widget);
		auto hq = PainterHighQualityEnabler(p);
		const auto chosen = ::Opal::Get(::Opal::Number::AppIcon);
		p.setFont(font);
		for (auto i = 0; i != count; ++i) {
			const auto r = rect(i, widget->width());
			p.drawImage(r, images[i]);
			const auto active = (i == chosen);
			if (active) {
				// Concentric with the icon's own corners.
				const auto grow = gap + stroke / 2.;
				const auto outer = QRectF(r).marginsAdded(
					{ grow, grow, grow, grow });
				const auto radius = size * 116. / 512. + grow;
				p.setBrush(Qt::NoBrush);
				p.setPen(QPen(st::activeButtonBg, stroke));
				p.drawRoundedRect(outer, radius, radius);
			}
			p.setPen(active ? st::windowActiveTextFg : st::windowSubTextFg);
			p.drawText(
				QRect(
					r.x() - skip / 2,
					r.y() + size + labelSkip,
					size + skip,
					font->height),
				icons[i].title,
				style::al_top);
		}
	}, widget->lifetime());

	widget->events(
	) | rpl::filter([](not_null<QEvent*> e) {
		return (e->type() == QEvent::MouseButtonRelease);
	}) | rpl::on_next([=](not_null<QEvent*> e) {
		const auto position = static_cast<QMouseEvent*>(e.get())->pos();
		for (auto i = 0; i != count; ++i) {
			const auto r = rect(i, widget->width());
			if (r.marginsAdded({ skip / 2, skip / 2, skip / 2, skip / 2 })
				.contains(position)) {
				::Opal::Set(::Opal::Number::AppIcon, i);
				return;
			}
		}
	}, widget->lifetime());

	::Opal::GetValue(
		::Opal::Number::AppIcon
	) | rpl::on_next([=] {
		widget->update();
	}, widget->lifetime());
}

void ShowColorEditor(
		not_null<Window::SessionController*> controller,
		::Opal::ColorSlot slot) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		const auto editor = box->addRow(object_ptr<ColorEditor>(
			box,
			ColorEditor::Mode::HSL,
			::Opal::EffectiveColor(slot)));
		const auto save = [=] {
			::Opal::SetCustomColor(slot, editor->color());
			box->closeBox();
		};
		editor->submitRequests(
		) | rpl::on_next(save, editor->lifetime());
		box->setFocusCallback([=] {
			editor->setInnerFocus();
		});
		box->setTitle(rpl::single(::Opal::ColorSlotTitle(slot)));
		box->setWidth(editor->width());
		box->addButton(tr::lng_settings_save(), save);
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
		if (::Opal::CustomColor(slot)) {
			box->addLeftButton(rpl::single(Opal::Tr(u"Use theme color"_q)), [=] {
				::Opal::SetCustomColor(slot, std::nullopt);
				box->closeBox();
			});
		}
	}));
}

// Row of accent presets: each a filled circle, the picked one ringed.
void AddAccentPresets(not_null<Ui::VerticalLayout*> container) {
	const auto &presets = ::Opal::AccentPresets();
	const auto count = int(presets.size());
	const auto size = 30;
	const auto skip = 12;
	const auto height = size + 2 * 10;
	const auto widget = container->add(
		object_ptr<Ui::RpWidget>(container),
		style::margins(
			st::settingsButtonNoIcon.padding.left(),
			0,
			st::settingsButtonNoIcon.padding.right(),
			0));
	widget->resize(widget->width(), height);
	widget->setCursor(style::cur_pointer);

	const auto rect = [=](int i) {
		return QRect(i * (size + skip), (height - size) / 2, size, size);
	};
	const auto selectedIndex = [=] {
		const auto custom = ::Opal::CustomColor(::Opal::ColorSlot::Accent);
		if (!custom) {
			return 0;
		}
		for (auto i = 0; i != count; ++i) {
			if (presets[i].accent.rgb() == custom->rgb()) {
				return i;
			}
		}
		return -1;
	};

	widget->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(widget);
		auto hq = PainterHighQualityEnabler(p);
		const auto selected = selectedIndex();
		for (auto i = 0; i != count; ++i) {
			const auto r = rect(i);
			if (r.right() > widget->width()) {
				break;
			}
			p.setPen(Qt::NoPen);
			p.setBrush(presets[i].accent);
			if (i == selected) {
				auto pen = QPen(presets[i].accent);
				pen.setWidthF(2.);
				p.setPen(pen);
				p.setBrush(Qt::NoBrush);
				p.drawEllipse(QRectF(r).marginsRemoved({ 1., 1., 1., 1. }));
				p.setPen(Qt::NoPen);
				p.setBrush(presets[i].accent);
				p.drawEllipse(QRectF(r).marginsRemoved({ 5., 5., 5., 5. }));
			} else {
				p.drawEllipse(r);
			}
		}
	}, widget->lifetime());

	widget->events(
	) | rpl::filter([](not_null<QEvent*> e) {
		return (e->type() == QEvent::MouseButtonRelease);
	}) | rpl::on_next([=](not_null<QEvent*> e) {
		const auto position = static_cast<QMouseEvent*>(e.get())->pos();
		for (auto i = 0; i != count; ++i) {
			if (rect(i).marginsAdded({ 4, 4, 4, 4 }).contains(position)) {
				::Opal::SetCustomColor(
					::Opal::ColorSlot::Accent,
					i ? std::make_optional(presets[i].accent) : std::nullopt);
				return;
			}
		}
	}, widget->lifetime());

	rpl::merge(
		::Opal::CustomColorsChanged(),
		style::PaletteChanged()
	) | rpl::on_next([=] {
		widget->update();
	}, widget->lifetime());
}

void AddColorRow(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller,
		::Opal::ColorSlot slot,
		const style::icon &icon) {
	const auto button = AddRow(
		container,
		::Opal::ColorSlotTitle(slot),
		icon);
	const auto size = 22;
	const auto swatch = Ui::CreateChild<Ui::RpWidget>(button.get());
	swatch->resize(size, size);
	swatch->setAttribute(Qt::WA_TransparentForMouseEvents);
	button->sizeValue(
	) | rpl::on_next([=](QSize outer) {
		swatch->move(
			outer.width() - st::settingsButton.padding.right() - size,
			(outer.height() - size) / 2);
	}, swatch->lifetime());
	swatch->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(swatch);
		auto hq = PainterHighQualityEnabler(p);
		auto pen = QPen(st::windowSubTextFg);
		pen.setWidthF(1.);
		p.setPen(pen);
		p.setBrush(::Opal::EffectiveColor(slot));
		p.drawEllipse(QRectF(swatch->rect()).marginsRemoved(
			{ 0.5, 0.5, 0.5, 0.5 }));
	}, swatch->lifetime());
	rpl::merge(
		::Opal::CustomColorsChanged(),
		style::PaletteChanged()
	) | rpl::on_next([=] {
		swatch->update();
	}, swatch->lifetime());
	button->setClickedCallback([=] {
		ShowColorEditor(controller, slot);
	});
}

void AddFontButton(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	const auto settings = &Core::App().settings();
	const auto family = container->lifetime().make_state<
		rpl::variable<QString>
	>(settings->customFontFamily());
	auto label = family->value() | rpl::map([](QString family) {
		return family.isEmpty()
			? tr::lng_font_default(tr::now)
			: (family == style::SystemFontTag())
			? tr::lng_font_system(tr::now)
			: family;
	});
	const auto button = AddButtonWithLabel(
		container,
		tr::lng_settings_font_family(),
		std::move(label),
		st::settingsButton,
		{ &st::menuIconFont });
	button->setObjectName(tr::lng_settings_font_family(tr::now));
	const auto themeLifetime = container->lifetime().make_state<
		rpl::lifetime
	>();
	button->setClickedCallback([=] {
		const auto save = [=](QString chosen) {
			*family = chosen;
			settings->setCustomFontFamily(chosen);
			Local::writeSettings();
			Core::Restart();
		};
		themeLifetime->destroy();
		const auto theme = std::shared_ptr<Ui::ChatTheme>(
			Window::Theme::DefaultChatThemeOn(*themeLifetime));
		const auto generateBg = [=] {
			const auto size = st::boxWidth;
			const auto ratio = style::DevicePixelRatio();
			auto result = QImage(
				QSize(size, size) * ratio,
				QImage::Format_ARGB32_Premultiplied);
			auto p = QPainter(&result);
			Window::SectionWidget::PaintBackground(
				p,
				theme.get(),
				QSize(size, size * 3),
				QRect(0, 0, size, size));
			p.end();
			return result;
		};
		controller->show(
			Box(Ui::ChooseFontBox, generateBg, family->current(), save));
	});
}

void AddThemeFileButtons(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	const auto filter = Opal::Tr(u"Opal theme (*.opaltheme *.json)"_q);
	AddButtonWithIcon(
		container,
		rpl::single(Opal::Tr(u"Theme store"_q)),
		st::settingsButton,
		{ &st::menuIconPalette }
	)->setClickedCallback([=] {
		::Opal::ShowThemeStoreBox(controller);
	});
	AddButtonWithIcon(
		container,
		rpl::single(Opal::Tr(u"Share theme"_q)),
		st::settingsButton,
		{ &st::menuIconShare }
	)->setClickedCallback([=] {
		FileDialog::GetWritePath(
			controller->widget().get(),
			Opal::Tr(u"Save Opal theme"_q),
			filter,
			u"my-theme.opaltheme"_q,
			[=](QString &&path) {
				auto file = QFile(path);
				if (file.open(QIODevice::WriteOnly)) {
					file.write(::Opal::ExportTheme());
					file.close();
					controller->showToast(Opal::Tr(u"Theme saved. Send the file "
						"to anyone using Opal."_q));
				} else {
					controller->showToast(Opal::Tr(u"Could not write the file."_q));
				}
			});
	});
	AddButtonWithIcon(
		container,
		rpl::single(Opal::Tr(u"Load theme"_q)),
		st::settingsButton,
		{ &st::menuIconImportTheme }
	)->setClickedCallback([=] {
		FileDialog::GetOpenPath(
			controller->widget().get(),
			Opal::Tr(u"Load Opal theme"_q),
			filter,
			[=](FileDialog::OpenResult &&result) {
				auto bytes = result.remoteContent;
				if (bytes.isEmpty() && !result.paths.isEmpty()) {
					auto file = QFile(result.paths.front());
					if (file.open(QIODevice::ReadOnly)) {
						bytes = file.readAll();
					}
				}
				controller->showToast(::Opal::ImportTheme(bytes)
					? Opal::Tr(u"Theme loaded."_q)
					: Opal::Tr(u"This file is not an Opal theme."_q));
			});
	});
}

void SetupColors(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Colors"_q));
	AddAccentPresets(container);
	using Slot = ::Opal::ColorSlot;
	AddColorRow(container, controller, Slot::Accent, st::menuIconPalette);
	AddColorRow(container, controller, Slot::OutBubble, st::menuIconSend);
	AddColorRow(container, controller, Slot::InBubble, st::menuIconReply);
	AddColorRow(container, controller, Slot::ChatList, st::menuIconChats);
	AddColorRow(
		container,
		controller,
		Slot::Glass,
		st::menuIconTransparent);
	const auto reset = AddButtonWithIcon(
		container,
		rpl::single(Opal::Tr(u"Reset colors"_q)),
		st::settingsAttentionButtonWithIcon,
		{ &st::menuIconRestoreAttention });
	reset->setClickedCallback([=] {
		::Opal::ResetCustomColors();
	});
	AddAbout(
		container,
		Opal::Tr(u"Day and night mode keep their own colors: switch modes to set "
		"the other one. Text on bubbles and the chat list turns light or "
		"dark to stay readable."_q));

	AddSection(container, Opal::Tr(u"Themes"_q));
	AddThemeFileButtons(container, controller);
	Ui::AddSkip(container);
	Ui::AddDivider(container);
}

// One rounded card of icon packs, styled like a mobile settings list:
// a 2x2 preview of the pack's icons, its name and author, and a radio.
class IconPackCard final : public Ui::RpWidget {
public:
	IconPackCard(
		QWidget *parent,
		std::vector<int> indices,
		Fn<void(int)> remove);

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;
	int resizeGetHeight(int newWidth) override;

private:
	enum class Part {
		None,
		Row,
		Link,
		Remove,
	};
	struct Over {
		int row = -1;
		Part part = Part::None;

		friend inline bool operator==(Over, Over) = default;
	};
	struct Row {
		int index = 0;
		::Opal::IconPackInfo info;
		std::array<QImage, 4> icons;
	};

	static constexpr auto kRowHeight = 72;
	static constexpr auto kIconsLeft = 16;
	static constexpr auto kIconSize = 24;
	static constexpr auto kIconGap = 4;
	static constexpr auto kTextLeft = kIconsLeft + 2 * kIconSize + kIconGap + 18;
	static constexpr auto kRadioRight = 22;
	static constexpr auto kRadioRadius = 10;

	void refreshIcons();
	void setOver(Over over);
	[[nodiscard]] Over overAt(QPoint position) const;
	[[nodiscard]] QRect linkRect(int row) const;
	[[nodiscard]] QRect removeRect(int row) const;
	[[nodiscard]] QRect radioRect(int row) const;

	std::vector<Row> _rows;
	Fn<void(int)> _remove;
	Over _over;
	Over _pressed;

};

IconPackCard::IconPackCard(
	QWidget *parent,
	std::vector<int> indices,
	Fn<void(int)> remove)
: RpWidget(parent)
, _remove(std::move(remove)) {
	const auto packs = ::Opal::IconPacks();
	for (const auto index : indices) {
		if (index >= 0 && index < int(packs.size())) {
			_rows.push_back({ .index = index, .info = packs[index] });
		}
	}
	setMouseTracking(true);
	refreshIcons();
	style::PaletteChanged(
	) | rpl::on_next([=] {
		refreshIcons();
		update();
	}, lifetime());
	::Opal::GetValue(
		::Opal::Number::IconPack
	) | rpl::on_next([=] {
		update();
	}, lifetime());
}

void IconPackCard::refreshIcons() {
	const auto icons = std::array<const style::icon*, 4>{
		&st::menuIconStickers,
		&st::menuIconLink,
		&st::menuIconPin,
		&st::menuIconPhoto,
	};
	const auto color = st::windowSubTextFg->c;
	for (auto &row : _rows) {
		for (auto i = 0; i != 4; ++i) {
			row.icons[i] = ::Opal::IconPackPreview(
				row.index,
				*icons[i],
				color);
		}
	}
}

int IconPackCard::resizeGetHeight(int newWidth) {
	return int(_rows.size()) * kRowHeight;
}

QRect IconPackCard::radioRect(int row) const {
	const auto size = kRadioRadius * 2;
	return QRect(
		width() - kRadioRight - size,
		row * kRowHeight + (kRowHeight - size) / 2,
		size,
		size);
}

QRect IconPackCard::removeRect(int row) const {
	if (!_rows[row].info.custom) {
		return QRect();
	}
	const auto radio = radioRect(row);
	const auto size = 32;
	return QRect(
		radio.x() - 14 - size,
		row * kRowHeight + (kRowHeight - size) / 2,
		size,
		size);
}

QRect IconPackCard::linkRect(int row) const {
	const auto &info = _rows[row].info;
	if (info.url.isEmpty()) {
		return QRect();
	}
	const auto title = st::settingsButtonNoIcon.style.font;
	const auto font = st::normalFont;
	const auto top = row * kRowHeight
		+ (kRowHeight - title->height - 3 - font->height) / 2
		+ title->height
		+ 3;
	return QRect(kTextLeft, top, font->width(info.author), font->height);
}

IconPackCard::Over IconPackCard::overAt(QPoint position) const {
	if (!rect().contains(position)) {
		return {};
	}
	const auto row = position.y() / kRowHeight;
	if (row < 0 || row >= int(_rows.size())) {
		return {};
	}
	if (removeRect(row).contains(position)) {
		return { row, Part::Remove };
	} else if (linkRect(row).contains(position)) {
		return { row, Part::Link };
	}
	return { row, Part::Row };
}

void IconPackCard::setOver(Over over) {
	if (_over == over) {
		return;
	}
	_over = over;
	setCursor((over.part == Part::None)
		? style::cur_default
		: style::cur_pointer);
	update();
}

void IconPackCard::mouseMoveEvent(QMouseEvent *e) {
	setOver(overAt(e->pos()));
}

void IconPackCard::leaveEventHook(QEvent *e) {
	setOver({});
}

void IconPackCard::mousePressEvent(QMouseEvent *e) {
	if (e->button() == Qt::LeftButton) {
		_pressed = overAt(e->pos());
	}
}

void IconPackCard::mouseReleaseEvent(QMouseEvent *e) {
	const auto pressed = base::take(_pressed);
	if (e->button() != Qt::LeftButton
		|| pressed.part == Part::None
		|| !(overAt(e->pos()) == pressed)) {
		return;
	}
	const auto &row = _rows[pressed.row];
	switch (pressed.part) {
	case Part::Link:
		File::OpenUrl(row.info.url);
		break;
	case Part::Remove:
		if (_remove) {
			_remove(row.index);
		}
		break;
	default:
		::Opal::Set(::Opal::Number::IconPack, row.index);
		break;
	}
}

void IconPackCard::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);

	const auto radius = st::boxRadius;
	auto path = QPainterPath();
	path.addRoundedRect(QRectF(rect()), radius, radius);
	p.setClipPath(path);
	p.fillRect(rect(), st::windowBgOver);

	const auto current = ::Opal::Get(::Opal::Number::IconPack);
	const auto title = st::settingsButtonNoIcon.style.font;
	const auto font = st::normalFont;
	const auto ratio = style::DevicePixelRatio();
	for (auto i = 0; i != int(_rows.size()); ++i) {
		const auto &row = _rows[i];
		const auto top = i * kRowHeight;
		if (_over.row == i && _over.part != Part::None) {
			p.fillRect(0, top, width(), kRowHeight, st::windowBgRipple);
		}
		if (i > 0) {
			p.fillRect(
				kTextLeft,
				top,
				width() - kTextLeft,
				st::lineWidth,
				st::shadowFg);
		}

		// 2x2 preview of the pack's own icons.
		const auto grid = 2 * kIconSize + kIconGap;
		const auto gridTop = top + (kRowHeight - grid) / 2;
		for (auto j = 0; j != 4; ++j) {
			const auto &image = row.icons[j];
			if (image.isNull()) {
				continue;
			}
			const auto cell = QRect(
				kIconsLeft + (j % 2) * (kIconSize + kIconGap),
				gridTop + (j / 2) * (kIconSize + kIconGap),
				kIconSize,
				kIconSize);
			const auto size = image.size() / ratio;
			p.drawImage(
				QRect(
					cell.x() + (cell.width() - size.width()) / 2,
					cell.y() + (cell.height() - size.height()) / 2,
					size.width(),
					size.height()),
				image);
		}

		// Name and author.
		const auto textTop = top
			+ (kRowHeight - title->height - 3 - font->height) / 2;
		const auto radio = radioRect(i);
		const auto remove = removeRect(i);
		const auto textRight = (remove.isEmpty() ? radio.x() : remove.x())
			- 12;
		const auto available = textRight - kTextLeft;
		p.setFont(title);
		p.setPen(st::windowBoldFg);
		p.drawText(
			kTextLeft,
			textTop + title->ascent,
			title->elided(row.info.title, available));
		const auto link = !row.info.url.isEmpty();
		const auto linkOver = link
			&& (_over.row == i)
			&& (_over.part == Part::Link);
		p.setFont(linkOver ? font->underline() : font);
		p.setPen(link ? st::windowActiveTextFg : st::windowSubTextFg);
		p.drawText(
			kTextLeft,
			textTop + title->height + 3 + font->ascent,
			font->elided(row.info.author, available));

		// Remove button for custom packs.
		if (!remove.isEmpty()) {
			const auto over = (_over.row == i)
				&& (_over.part == Part::Remove);
			const auto &icon = st::menuIconDelete;
			icon.paint(
				p,
				remove.x() + (remove.width() - icon.width()) / 2,
				remove.y() + (remove.height() - icon.height()) / 2,
				width(),
				over ? st::attentionButtonFg->c : st::windowSubTextFg->c);
		}

		// Radio.
		const auto selected = (row.index == current);
		const auto ring = 2.;
		auto pen = QPen(selected ? st::activeButtonBg : st::windowSubTextFg);
		pen.setWidthF(ring);
		p.setPen(pen);
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(QRectF(radio).marginsRemoved(
			{ ring / 2, ring / 2, ring / 2, ring / 2 }));
		if (selected) {
			p.setPen(Qt::NoPen);
			p.setBrush(st::activeButtonBg);
			const auto inner = ring + 3.;
			p.drawEllipse(QRectF(radio).marginsRemoved(
				{ inner, inner, inner, inner }));
		}
	}
}

void IconPacksBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(rpl::single(Opal::Tr(u"Icon packs"_q)));
	box->setWidth(st::boxWideWidth);

	const auto content = box->verticalLayout();
	const auto inner = content->add(object_ptr<Ui::VerticalLayout>(content));
	const auto weak = base::make_weak(box.get());

	const auto remove = [=](int index) {
		const auto title = ::Opal::IconPackTitle(index);
		controller->show(Ui::MakeConfirmBox({
			.text = Opal::Tr(u"Remove the \"%1\" icon pack?"_q).arg(title),
			.confirmed = [=](Fn<void()> close) {
				::Opal::RemoveCustomIconPack(index);
				close();
			},
			.confirmText = Opal::Tr(u"Remove"_q),
			.confirmStyle = &st::attentionBoxButton,
		}));
	};

	const auto addCard = [=](std::vector<int> indices) {
		const auto card = inner->add(
			object_ptr<IconPackCard>(inner, std::move(indices), remove),
			style::margins(
				st::boxRowPadding.left() - 8,
				0,
				st::boxRowPadding.right() - 8,
				0));
		card->resizeToWidth(card->width());
	};

	const auto fill = [=] {
		inner->clear();
		Ui::AddSkip(inner);
		Ui::AddSubsectionTitle(inner, rpl::single(Opal::Tr(u"Base packs"_q)));
		auto base = std::vector<int>();
		for (auto i = 0; i != ::Opal::BaseIconPacksCount(); ++i) {
			base.push_back(i);
		}
		addCard(std::move(base));
		AddAbout(
			inner,
			Opal::Tr(u"The default pack is used for icons another pack doesn't "
			"replace. To add your own pack, pick a folder of SVG files "
			"named like the menu icons, for example menu_copy.svg."_q));

		const auto count = ::Opal::IconPacksCount();
		if (count > ::Opal::BaseIconPacksCount()) {
			Ui::AddSkip(inner);
			Ui::AddSubsectionTitle(inner, rpl::single(Opal::Tr(u"Custom packs"_q)));
			auto custom = std::vector<int>();
			for (auto i = ::Opal::BaseIconPacksCount(); i != count; ++i) {
				custom.push_back(i);
			}
			addCard(std::move(custom));
			Ui::AddSkip(inner);
		}
		inner->resizeToWidth(content->width());
	};
	fill();

	::Opal::IconPacksChanged(
	) | rpl::on_next(fill, box->lifetime());

	box->addLeftButton(rpl::single(Opal::Tr(u"Add pack"_q)), [=] {
		FileDialog::GetFolder(
			box.get(),
			Opal::Tr(u"Choose an icon pack folder"_q),
			QString(),
			[=](QString &&folder) {
				if (folder.isEmpty()) {
					return;
				}
				const auto error = ::Opal::AddCustomIconPack(folder);
				if (!error.isEmpty()) {
					controller->showToast(error);
				} else if (const auto strong = weak.get()) {
					strong->showToast(Opal::Tr(u"Icon pack added."_q));
				}
			});
	});
	box->addButton(tr::lng_box_done(), [=] { box->closeBox(); });
}

void SetupAppearance(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"App icon"_q));
	AddAppIconPicker(container);
	AddAbout(
		container,
		Opal::Tr(u"Used in the taskbar, the tray and notifications."_q));

	SetupColors(container, controller);

	AddSection(container, Opal::Tr(u"Shapes and type"_q));
	AddLabeledRow(
		container,
		Opal::Tr(u"Icon pack"_q),
		::Opal::GetValue(Number::IconPack) | rpl::map(::Opal::IconPackTitle),
		st::menuIconEmojiObjects
	)->setClickedCallback([=] {
		controller->show(Box(IconPacksBox, controller));
	});
	AddFontButton(container, controller);
	AddToggle(
		container,
		Opal::Tr(u"Pure black night mode"_q),
		Option::AmoledBlack,
		st::menuIconNightMode);
	// Opal::Start() re-applies the night theme when this changes.
	AddToggle(
		container,
		Opal::Tr(u"Night mode on a schedule"_q),
		Option::NightSchedule,
		st::menuIconSchedule);
	const auto schedule = container->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			container,
			object_ptr<Ui::VerticalLayout>(container)));
	const auto times = schedule->entity();
	const auto clock = [](int minutes) {
		return u"%1:%2"_q
			.arg(minutes / 60, 2, 10, QChar('0'))
			.arg(minutes % 60, 2, 10, QChar('0'));
	};
	AddSlider(times, Opal::Tr(u"Night starts"_q), Number::NightFrom, 15, clock);
	AddSlider(times, Opal::Tr(u"Night ends"_q), Number::NightTo, 15, clock);
	schedule->toggleOn(::Opal::EnabledValue(Option::NightSchedule));
	AddToggle(
		container,
		Opal::Tr(u"Compact density"_q),
		Option::CompactDensity,
		st::menuIconChats);
	Ui::AddSkip(container);
	AddSlider(container, Opal::Tr(u"Avatar corners"_q), Number::AvatarRadius, 5, [](
			int value) {
		return QString::number(value * 2) + '%';
	});
	AddAbout(
		container,
		Opal::Tr(u"Icon packs change the icons in menus and settings: Remix Icon "
		"(Apache 2.0), Solar by 480 Design (CC BY 4.0). Changing the font "
		"restarts Opal. Avatars go from round (100%) to square (0%)."_q));
}

void SetupEffects(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Glass"_q));
	AddToggle(
		container,
		Opal::Tr(u"Glass bars"_q),
		Option::GlassEnabled,
		st::menuIconTransparent);
	Ui::AddSkip(container);
	AddSlider(container, Opal::Tr(u"Blur"_q), Number::BlurRadius, 1, [](int value) {
		return QString::number(value);
	});
	AddSlider(container, Opal::Tr(u"Tint"_q), Number::GlassTint, 5, [](int value) {
		return QString::number(value) + '%';
	});
	AddAbout(
		container,
		Opal::Tr(u"The frosted pills of the chat header, pinned bar and message "
		"field."_q));

	AddSection(container, Opal::Tr(u"Frosted panels"_q));
	AddToggle(
		container,
		Opal::Tr(u"Frosted chat list"_q),
		Option::GlassPanels,
		st::menuIconChats);
	Ui::AddSkip(container);
	AddSlider(container, Opal::Tr(u"Panel tint"_q), Number::PanelTint, 5, [](
			int value) {
		return QString::number(value) + '%';
	});
	AddAbout(
		container,
		Opal::Tr(u"Shows the wallpaper blurred behind the chat list, the folder "
		"rail, menus and boxes. Less tint lets more of it through."_q));

	AddSection(container, Opal::Tr(u"Motion"_q));
	AddToggle(
		container,
		Opal::Tr(u"Smooth scrolling"_q),
		Option::SmoothScrolling,
		st::menuIconDownload);
	AddToggle(
		container,
		Opal::Tr(u"Animated aurora"_q),
		Option::AnimatedAurora,
		st::menuIconPalette);
	AddToggle(
		container,
		Opal::Tr(u"Falling snow"_q),
		Option::SnowEffect,
		st::menuIconEmoji);
	AddAbout(
		container,
		Opal::Tr(u"Smooth scrolling makes each mouse wheel step glide instead of "
		"jumping; touchpads are not affected. The aurora drifts soft "
		"light over the wallpaper while the window is active."_q));
}

void SetupInterface(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Chat list and tabs"_q));
	AddToggle(
		container,
		Opal::Tr(u"Show quick chat tabs"_q),
		Option::ChatTabs,
		st::menuIconNewWindow);
	AddToggle(
		container,
		Opal::Tr(u"Preview chats when hovering their tabs"_q),
		Option::ChatTabPreview,
		st::menuIconShowInChat);
	AddToggle(
		container,
		Opal::Tr(u"Hide stories above chats"_q),
		Option::HideStories,
		st::menuIconStoriesArchived);

	AddSection(container, Opal::Tr(u"Folders"_q));
	AddRow(
		container,
		Opal::Tr(u"Folder presets"_q),
		st::menuIconAddToFolder
	)->setClickedCallback([=] {
		::Opal::ShowFolderPresetsBox(controller);
	});
	AddRow(
		container,
		Opal::Tr(u"Smart folders"_q),
		st::menuIconShowAll
	)->setClickedCallback([=] {
		::Opal::ShowSmartFoldersBox(controller);
	});
	AddAbout(
		container,
		Opal::Tr(u"Smart folders gather unread mentions, chats waiting for your "
		"reply, bots and unread chats. Ctrl+K searches chats and actions "
		"from anywhere."_q));

	AddToggle(
		container,
		Opal::Tr(u"Folder tags without Premium"_q),
		Option::LocalFolderTags,
		st::menuIconTagFilter);
	AddAbout(
		container,
		Opal::Tr(u"Shows folder tags under chat names and lets you pick a tag "
		"color in each folder's settings. The colors are kept on this PC "
		"only, so other devices don't see them."_q));

	AddSection(container, Opal::Tr(u"Folder tabs"_q));
	const auto mode = container->lifetime().make_state<
		rpl::variable<Ui::ChatsFiltersTabsMode>>(
			Core::App().settings().chatFiltersTabsMode());
	AddLabeledRow(
		container,
		Opal::Tr(u"Tab style"_q),
		mode->value() | rpl::map(TabsModeText),
		st::menuIconAddToFolder
	)->setClickedCallback([=] {
		const auto next = NextTabsMode(mode->current());
		*mode = next;
		Core::App().settings().setChatFiltersTabsMode(next);
		Core::App().saveSettingsDelayed();
	});
	AddToggle(
		container,
		Opal::Tr(u"Hide \"All chats\" tab"_q),
		Option::HideAllChatsTab,
		st::menuIconShowAll);
	AddToggle(
		container,
		Opal::Tr(u"Hide unread counters"_q),
		Option::HideTabCounters,
		st::menuIconMarkUnread);
	AddAbout(container, Opal::Tr(u"Click Tab style to cycle through the styles."_q));

	AddSection(container, Opal::Tr(u"Chat header"_q));
	AddToggle(
		container,
		Opal::Tr(u"Hide status line"_q),
		Option::HideHeaderStatus,
		st::menuIconInfo);
	AddToggle(
		container,
		Opal::Tr(u"Center title"_q),
		Option::CenterTitle,
		st::menuIconCustomize);
	AddAbout(
		container,
		Opal::Tr(u"The status line is the \"online\", \"typing\" or member count "
		"under the name."_q));

	AddSection(container, Opal::Tr(u"Settings"_q));
	AddToggle(
		container,
		Opal::Tr(u"Hide Premium, Stars and Gifts"_q),
		Option::HidePremiumButtons,
		st::menuIconPremium);
	AddAbout(
		container,
		Opal::Tr(u"Removes the Telegram Premium section from Settings."_q));
}

void SetupMessages(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Bubbles"_q));
	AddToggle(
		container,
		Opal::Tr(u"Remove bubble tails"_q),
		Option::RemoveMessageTail,
		st::menuIconChatBubble);
	AddToggle(
		container,
		Opal::Tr(u"Wide channel posts"_q),
		Option::WidePosts,
		st::menuIconEnlarge);
	Ui::AddSkip(container);
	AddSlider(container, Opal::Tr(u"Bubble corners"_q), Number::BubbleRadius, 1, [](
			int value) {
		return QString::number(value) + u"px"_q;
	});
	AddAbout(
		container,
		Opal::Tr(u"Corners go from square (0px) to pill-like (24px); 18px is "
		"Telegram's own."_q));

	AddSection(container, Opal::Tr(u"Details"_q));
	AddToggle(
		container,
		Opal::Tr(u"Show seconds in time"_q),
		Option::ShowSeconds,
		st::menuIconTimer);
	AddToggle(
		container,
		Opal::Tr(u"Show full numbers"_q),
		Option::FullNumbers,
		st::menuIconStats);
	AddToggle(
		container,
		Opal::Tr(u"Show forwards count"_q),
		Option::ShowForwardsCount,
		st::menuIconForward);
	AddToggle(
		container,
		Opal::Tr(u"Hide \"edited\" label"_q),
		Option::HideEditedMark,
		st::menuIconEdit);
	AddToggle(
		container,
		Opal::Tr(u"Pencil instead of \"edited\""_q),
		Option::EditedIcon,
		st::menuIconDraw);
	AddToggle(
		container,
		Opal::Tr(u"Hide share button"_q),
		Option::HideShareButton,
		st::menuIconShareOff);
	AddToggle(
		container,
		Opal::Tr(u"Show spoilers"_q),
		Option::DisableSpoilers,
		st::menuIconSpoiler);
	AddAbout(
		container,
		Opal::Tr(u"Full numbers shows 12,345 views instead of 12.3K. Show spoilers "
		"reveals hidden text and media right away."_q));

	AddSection(container, Opal::Tr(u"Replies"_q));
	AddToggle(
		container,
		Opal::Tr(u"Colored replies"_q),
		Option::ReplyColors,
		st::menuIconChangeColors);
	AddToggle(
		container,
		Opal::Tr(u"Emoji in replies"_q),
		Option::ReplyEmoji,
		st::menuIconEmoji);
	AddToggle(
		container,
		Opal::Tr(u"Reply background"_q),
		Option::ReplyBackground,
		st::menuIconReply);
	Ui::AddSkip(container);
	Ui::AddDivider(container);

	AddSection(container, Opal::Tr(u"Reactions"_q));
	AddToggle(
		container,
		Opal::Tr(u"Hide all reactions"_q),
		Option::HideReactions,
		st::menuIconReactions);
	AddMaskToggles(
		container,
		Number::HiddenReactionsIn,
		{
			Opal::Tr(u"In private chats"_q),
			Opal::Tr(u"In groups"_q),
			Opal::Tr(u"In channels"_q),
		},
		{ &st::menuIconProfile, &st::menuIconGroups, &st::menuIconChannel });
	AddAbout(
		container,
		Opal::Tr(u"Turn a chat type off to stop showing reactions under its "
		"messages."_q));

	AddSection(container, Opal::Tr(u"Stickers"_q));
	AddToggle(
		container,
		Opal::Tr(u"Hide sticker time"_q),
		Option::HideStickerTime,
		st::menuIconStickers);
	AddToggle(
		container,
		Opal::Tr(u"Unlimited recent stickers"_q),
		Option::UnlimitedRecentStickers,
		st::menuIconFave);
	Ui::AddSkip(container);
	AddSlider(container, Opal::Tr(u"Sticker size"_q), Number::StickerSize, 10, [](
			int value) {
		return QString::number(value) + '%';
	});
	AddAbout(
		container,
		Opal::Tr(u"Unlimited recent stickers shows every recent sticker the server "
		"keeps, not just 20."_q));
}

void SetupMenus(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Right-click menu"_q));
	AddMaskToggles(
		container,
		Number::HiddenMenuItems,
		::Opal::HideableMenuItemTitles(),
		{
			&st::menuIconReply,
			&st::menuIconCopy,
			&st::menuIconForward,
			&st::menuIconPin,
			&st::menuIconSelect,
			&st::menuIconReport,
			&st::menuIconTranslate,
			&st::menuIconLink,
			&st::menuIconDelete,
		});
	AddToggle(
		container,
		Opal::Tr(u"Save to Saved Messages"_q),
		Option::ShowSaveMessage,
		st::menuIconSavedMessages);
	AddToggle(
		container,
		Opal::Tr(u"Repeat"_q),
		Option::ShowRepeatMessage,
		st::menuIconReschedule);
	AddAbout(
		container,
		Opal::Tr(u"Turn off what you never use. Save and Repeat are Opal's own: "
		"one click to Saved Messages, or the same message sent again."_q));

	AddSection(container, Opal::Tr(u"Message field"_q));
	AddMaskToggles(
		container,
		Number::HiddenComposeButtons,
		{
			Opal::Tr(u"Gift button"_q),
			Opal::Tr(u"Bot commands button"_q),
			Opal::Tr(u"Silent broadcast button"_q),
			Opal::Tr(u"Suggest post button"_q),
			Opal::Tr(u"Send as button"_q),
		},
		{
			&st::menuIconGiftPremium,
			&st::menuIconBotCommands,
			&st::menuIconSilent,
			&st::menuIconArticle,
			&st::menuIconProfile,
		});
	AddToggle(
		container,
		Opal::Tr(u"Add comma after mention"_q),
		Option::AddCommaAfterMention,
		st::menuIconUsername);
	AddAbout(
		container,
		Opal::Tr(u"Hidden buttons disappear next to the message field. Reopen a "
		"chat to apply."_q));
}

void SetupSending(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Ask before sending"_q));
	AddToggle(
		container,
		Opal::Tr(u"Stickers"_q),
		Option::ConfirmStickers,
		st::menuIconStickers);
	AddToggle(container, u"GIFs"_q, Option::ConfirmGifs, st::menuIconGif);
	AddToggle(
		container,
		Opal::Tr(u"Voice messages"_q),
		Option::ConfirmVoice,
		st::menuIconSoundOn);
	AddAbout(
		container,
		Opal::Tr(u"A misclick no longer sends. Cancelling a voice message discards "
		"the recording."_q));

	AddSection(container, Opal::Tr(u"Links"_q));
	AddToggle(
		container,
		Opal::Tr(u"Strip tracking from links"_q),
		Option::StripTracking,
		st::menuIconLinks);
	AddToggle(
		container,
		Opal::Tr(u"Send without link previews"_q),
		Option::NoLinkPreviews,
		st::menuIconCaptionHide);
	AddAbout(
		container,
		Opal::Tr(u"Removes utm_ tags, fbclid, gclid and the like. Previews you add "
		"by hand are still sent."_q));

	AddSection(container, Opal::Tr(u"Text snippets"_q));
	AddToggle(
		container,
		Opal::Tr(u"Expand snippets"_q),
		Option::Snippets,
		st::menuIconShortcut);
	AddLabeledRow(
		container,
		Opal::Tr(u"Edit snippets"_q),
		rpl::single(rpl::empty) | rpl::then(
			::Opal::SnippetsChanged()
		) | rpl::map([] {
			return CountText(int(::Opal::Snippets().size()));
		}),
		st::menuIconEdit
	)->setClickedCallback([=] {
		ShowListBox(
			controller,
			Opal::Tr(u"Text snippets"_q),
			u"addr = 221B Baker Street"_q,
			::Opal::SnippetsToText(),
			[](QString text) { ::Opal::SetSnippetsFromText(text); });
	});
	AddAbout(
		container,
		Opal::Tr(u"One per line as key = text, with \\n for a line break. Type ;key "
		"and a space in any chat to paste it."_q));

	AddSection(container, Opal::Tr(u"Inline results"_q));
	AddToggle(
		container,
		Opal::Tr(u"Show inline results"_q),
		Option::InlineResults,
		st::menuIconSearch);
	AddToggle(
		container,
		Opal::Tr(u"Calculator"_q),
		Option::InlineCalculator,
		st::menuIconOrderNumber);
	AddToggle(
		container,
		Opal::Tr(u"Unit converter"_q),
		Option::InlineUnits,
		st::menuIconReplace);
	AddToggle(
		container,
		Opal::Tr(u"Currency converter"_q),
		Option::InlineCurrency,
		st::menuIconPayment);
	AddAbout(
		container,
		Opal::Tr(u"Type 12*(3+4), 5 km, 70 f to c or 100 usd to eur and the answer "
		"shows above the field; click it to use it. Rates come from "
		"open.er-api.com every 6 hours."_q));

	AddSection(container, Opal::Tr(u"Scheduling"_q));
	AddToggle(
		container,
		Opal::Tr(u"Repeat without Premium"_q),
		Option::FreeRepeat,
		st::menuIconReschedule);
	AddRow(
		container,
		Opal::Tr(u"Recurring messages"_q),
		st::menuIconSchedule
	)->setClickedCallback([=] {
		::Opal::ShowRecurringBox(controller);
	});
	AddAbout(
		container,
		Opal::Tr(u"Schedule a text message and pick Repeat. Opal keeps the next "
		"copies scheduled on Telegram's servers, so they go out even "
		"while it is closed, as long as you open it now and then."_q));
}

void SetupMedia(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Playback"_q));
	const auto speedTitle = [](int index) {
		return index
			? (QString::number(::Opal::VoiceSpeedValue(index)) + 'x')
			: Opal::Tr(u"Last used"_q);
	};
	const auto cycle = [](Number number) {
		::Opal::Set(
			number,
			(::Opal::Get(number) + 1) % ::Opal::VoiceSpeedsCount());
	};
	AddLabeledRow(
		container,
		Opal::Tr(u"Voice message speed"_q),
		::Opal::GetValue(Number::VoiceSpeed) | rpl::map(speedTitle),
		st::menuIconSoundOn
	)->setClickedCallback([=] {
		cycle(Number::VoiceSpeed);
	});
	AddLabeledRow(
		container,
		Opal::Tr(u"Video speed"_q),
		::Opal::GetValue(Number::VideoSpeed) | rpl::map(speedTitle),
		st::menuIconVideoChat
	)->setClickedCallback([=] {
		cycle(Number::VideoSpeed);
	});
	AddAbout(
		container,
		Opal::Tr(u"Click to cycle the speed voice and round messages, and videos in "
		"the media viewer, start at. Right-click a sticker to save it as "
		"PNG; a chat's three-dot menu downloads all its media."_q));
	AddSection(container, Opal::Tr(u"Cleanup"_q));
	AddRow(
		container,
		Opal::Tr(u"Find duplicate media"_q),
		st::menuIconStorage
	)->setClickedCallback([=] {
		::Opal::FindAndRemoveDuplicateMedia(controller);
	});
	AddAbout(
		container,
		Opal::Tr(u"Choose a folder. Opal compares media by content and removes "
		"duplicate copies, keeping the first file it finds."_q));
}

void SetupHistory(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Filters"_q));
	AddToggle(
		container,
		Opal::Tr(u"Block Telegram ads"_q),
		Option::AdBlock,
		st::menuIconAntispam);
	AddAbout(
		container,
		Opal::Tr(u"Hide sponsored results in search, the news feed, channels, "
		"bot chats and videos. Regular channel posts stay visible."_q));
	AddToggle(
		container,
		Opal::Tr(u"Hide messages with words"_q),
		Option::FilterWordsEnabled,
		st::menuIconSpoiler);
	AddLabeledRow(
		container,
		Opal::Tr(u"Filtered words"_q),
		::Opal::FilterWordsValue() | rpl::map([](const QStringList &words) {
			return CountText(words.size());
		}),
		st::menuIconTagFilter
	)->setClickedCallback([=] {
		ShowListBox(
			controller,
			Opal::Tr(u"Filtered words"_q),
			Opal::Tr(u"One word or phrase per line"_q),
			::Opal::FilterWords().join('\n'),
			[](QString text) { ::Opal::SetFilterWords(text.split('\n')); });
	});
	AddToggle(
		container,
		Opal::Tr(u"Filter zalgo text"_q),
		Option::FilterZalgo,
		st::menuIconFont);
	AddAbout(
		container,
		Opal::Tr(u"Messages with a filtered word hide behind a spoiler; click to "
		"read. Zalgo filtering trims the stacked accents that make text "
		"spill over messages."_q));

	AddSection(container, Opal::Tr(u"Keyword alerts"_q));
	AddToggle(
		container,
		Opal::Tr(u"Notify about keywords"_q),
		Option::KeywordAlerts,
		st::menuIconNotifications);
	AddLabeledRow(
		container,
		Opal::Tr(u"Keywords"_q),
		::Opal::AlertWordsValue() | rpl::map([](const QStringList &words) {
			return CountText(words.size());
		}),
		st::menuIconTagEdit
	)->setClickedCallback([=] {
		ShowListBox(
			controller,
			Opal::Tr(u"Keywords"_q),
			Opal::Tr(u"One word or phrase per line"_q),
			::Opal::AlertWords().join('\n'),
			[](QString text) { ::Opal::SetAlertWords(text.split('\n')); });
	});
	AddAbout(
		container,
		Opal::Tr(u"Notifies with sound when someone writes one of these words, even "
		"in muted chats. Whole words, any case: try your name."_q));

	AddSection(container, Opal::Tr(u"Kept messages"_q));
	AddToggle(
		container,
		Opal::Tr(u"Keep deleted messages"_q),
		Option::KeepDeleted,
		st::menuIconDelete);
	AddToggle(
		container,
		Opal::Tr(u"Keep edit history"_q),
		Option::KeepEditHistory,
		st::menuIconEdit);
	AddToggle(
		container,
		Opal::Tr(u"Keep them after a restart"_q),
		Option::KeepOnDisk,
		st::menuIconStorage);
	AddRow(
		container,
		Opal::Tr(u"Search kept messages"_q),
		st::menuIconSearch
	)->setClickedCallback([=] {
		::Opal::ShowKeptSearchBox(controller);
	});
	const auto action = AddButtonWithIcon(
		container,
		rpl::single(Opal::Tr(u"Clear kept messages"_q)),
		st::settingsAttentionButtonWithIcon,
		{ &st::menuIconDeleteAttention }
	);
	action->setObjectName(Opal::Tr(u"Clear kept messages"_q));
	action->setClickedCallback([=] {
		const auto count = ::Opal::KeptCount();
		controller->show(Ui::MakeConfirmBox({
			.text = count
				? Opal::Tr(u"Forget all %1 kept deleted messages and edit "
					"histories? This can't be undone."_q).arg(count)
				: Opal::Tr(u"Nothing is kept right now."_q),
			.confirmed = [=](Fn<void()> close) {
				::Opal::ClearKept();
				close();
			},
			.confirmText = rpl::single(Opal::Tr(u"Clear"_q)),
			.confirmStyle = &st::attentionBoxButton,
		}));
	});
	AddAbout(
		container,
		Opal::Tr(u"Deleted messages stay in the chat, marked \"deleted\"; right-click "
		"an edited one for its history. After a restart up to 5000 are kept, "
		"unencrypted in Opal's data folder."_q));
}

void SetupTools(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Details"_q));
	AddToggle(container, Opal::Tr(u"Show IDs"_q), Option::ShowIds, st::menuIconInfo);
	AddToggle(
		container,
		Opal::Tr(u"Admin shortcuts"_q),
		Option::AdminShortcuts,
		st::menuIconAdmin);
	AddAbout(
		container,
		Opal::Tr(u"Show IDs adds user, chat and message IDs to profiles and menus. "
		"Admin shortcuts puts Permissions, Administrators, Members and "
		"Recent actions in the three-dot menu of chats you manage."_q));

	AddSection(container, Opal::Tr(u"Translation"_q));
	AddToggle(
		container,
		Opal::Tr(u"Translate chats without Premium"_q),
		Option::FreeTranslation,
		st::menuIconTranslate);
	AddAbout(
		container,
		Opal::Tr(u"Chats in another language get a Translate bar. Its menu has "
		"Always translate this chat. Needs Translate entire chats on, in "
		"Chat settings. When Telegram refuses (no Premium), the text is "
		"translated by Google Translate instead, so it goes to Google."_q));
}

void SetupUpdates(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddSection(container, Opal::Tr(u"Updates"_q));
	AddRow(
		container,
		Opal::Tr(u"Check for updates"_q),
		st::menuIconRestore
	)->setClickedCallback([=] {
		::Opal::CheckForUpdates(controller);
	});
	AddToggle(
		container,
		Opal::Tr(u"Check automatically"_q),
		Option::AutoUpdateCheck,
		st::menuIconTimer);
	AddAbout(
		container,
		Opal::Tr(u"New versions come from GitHub and install when you agree. Only "
		"the request for the latest release is sent."_q));

	AddSection(container, Opal::Tr(u"Backup"_q));
	AddRow(
		container,
		Opal::Tr(u"Save a backup file"_q),
		st::menuIconShare
	)->setClickedCallback([=] {
		::Opal::ExportBackupToFile(controller);
	});
	AddRow(
		container,
		Opal::Tr(u"Restore from a file"_q),
		st::menuIconImportTheme
	)->setClickedCallback([=] {
		::Opal::ImportBackupFromFile(controller);
	});
	const auto action = AddButtonWithIcon(
		container,
		rpl::single(Opal::Tr(u"Reset Opal preferences"_q)),
		st::settingsAttentionButtonWithIcon,
		{ &st::menuIconRestoreAttention }
	);
	action->setObjectName(Opal::Tr(u"Reset Opal preferences"_q));
	action->setClickedCallback([=] {
		controller->show(Ui::MakeConfirmBox({
			.text = Opal::Tr(u"Reset all Opal preferences to their defaults? "
				"Telegram settings are not affected."_q),
			.confirmed = [](Fn<void()> close) {
				::Opal::ResetAll();
				close();
			},
			.confirmText = Opal::Tr(u"Reset"_q),
			.confirmStyle = &st::attentionBoxButton,
		}));
	});
	AddAbout(
		container,
		Opal::Tr(u"A backup file holds your Opal preferences, colors, lists and, if "
		"you choose, the vault. Lock it with a password to encrypt it."_q));
}

void SetupCloud(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	::Opal::AddCloudBackupSection(container, controller);
}

void SetupCategory(
		Category category,
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	AddPageHero(container, InfoFor(category));
	switch (category) {
	case Category::Privacy: SetupPrivacy(container, controller); break;
	case Category::Locks: SetupLocks(container, controller); break;
	case Category::Appearance: SetupAppearance(container, controller); break;
	case Category::Effects: SetupEffects(container, controller); break;
	case Category::Interface: SetupInterface(container, controller); break;
	case Category::Messages: SetupMessages(container, controller); break;
	case Category::Menus: SetupMenus(container, controller); break;
	case Category::Sending: SetupSending(container, controller); break;
	case Category::Media: SetupMedia(container, controller); break;
	case Category::History: SetupHistory(container, controller); break;
	case Category::Tools: SetupTools(container, controller); break;
	case Category::Cloud: SetupCloud(container, controller); break;
	case Category::Updates: SetupUpdates(container, controller); break;
	}
}

void MakeHeader(not_null<Ui::VerticalLayout*> container) {
	const auto header = container->add(
		object_ptr<Ui::RpWidget>(container));
	header->resize(header->width(), st::opalPrefsHeaderHeight);
	header->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(header);
		auto hq = PainterHighQualityEnabler(p);
		const auto size = st::opalPrefsLogoSize;
		const auto width = header->width();
		p.drawImage(
			QRect((width - size) / 2, st::opalPrefsLogoTop, size, size),
			Window::LogoNoMargin());

		p.setPen(st::windowBoldFg);
		p.setFont(st::opalPrefsTitleFont);
		p.drawText(
			QRect(0, st::opalPrefsTitleTop, width, st::opalPrefsTitleFont->height),
			AppDisplayName.utf16(),
			style::al_top);

		p.setPen(st::windowSubTextFg);
		p.setFont(st::opalPrefsVersionFont);
		p.drawText(
			QRect(
				0,
				st::opalPrefsVersionTop,
				width,
				st::opalPrefsVersionFont->height),
			Opal::Tr(u"Version %1"_q).arg(QString::fromLatin1(OpalVersionStr)),
			style::al_top);
	}, header->lifetime());
}

template <Category kCategory>
class OpalPage : public Section<OpalPage<kCategory>> {
public:
	OpalPage(
			QWidget *parent,
			not_null<Window::SessionController*> controller,
			const QString &target = {})
	: Section<OpalPage<kCategory>>(parent, controller) {
		const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
		SetupCategory(kCategory, content, controller);
		Ui::ResizeFitChild(this, content);
		if (!target.isEmpty()) {
			const auto widget = content->template findChild<QWidget*>(target);
			if (widget) {
				const auto guarded = QPointer<QWidget>(widget);
				this->showFinishes() | rpl::take(1) | rpl::on_next([=] {
					InvokeQueued(this, [=] {
						if (guarded && guarded->isVisible()) {
							HighlightWidget(guarded.data());
						}
					});
				}, this->lifetime());
			}
		}
	}

	[[nodiscard]] rpl::producer<QString> title() override {
		return rpl::single(InfoFor(kCategory).title);
	}

};

template <Category kCategory>
struct OpalSearchPageFactory final : AbstractSectionFactory {
	explicit OpalSearchPageFactory(QString target)
	: target(std::move(target)) {
	}

	object_ptr<AbstractSection> create(
			not_null<QWidget*> parent,
			not_null<Window::SessionController*> controller,
			not_null<Ui::ScrollArea*> scroll,
			rpl::producer<Container> containerValue) const override {
		return object_ptr<OpalPage<kCategory>>(parent, controller, target);
	}

	const QString target;
};

template <Category kCategory>
[[nodiscard]] Type MakeOpalPage(const QString &target) {
	return target.isEmpty()
		? OpalPage<kCategory>::Id()
		: std::make_shared<OpalSearchPageFactory<kCategory>>(target);
}

[[nodiscard]] Type PageId(Category category, const QString &target = {}) {
	switch (category) {
	case Category::Privacy: return MakeOpalPage<Category::Privacy>(target);
	case Category::Locks: return MakeOpalPage<Category::Locks>(target);
	case Category::Appearance: return MakeOpalPage<Category::Appearance>(target);
	case Category::Effects: return MakeOpalPage<Category::Effects>(target);
	case Category::Interface: return MakeOpalPage<Category::Interface>(target);
	case Category::Messages: return MakeOpalPage<Category::Messages>(target);
	case Category::Menus: return MakeOpalPage<Category::Menus>(target);
	case Category::Sending: return MakeOpalPage<Category::Sending>(target);
	case Category::Media: return MakeOpalPage<Category::Media>(target);
	case Category::History: return MakeOpalPage<Category::History>(target);
	case Category::Tools: return MakeOpalPage<Category::Tools>(target);
	case Category::Cloud: return MakeOpalPage<Category::Cloud>(target);
	case Category::Updates: return MakeOpalPage<Category::Updates>(target);
	}
	Unexpected("Category in PageId.");
}

struct SearchTarget {
	Category category;
	QString title;
	QStringList terms;
};

[[nodiscard]] QStringList SearchAliases(const QString &name) {
	if (name == u"Block Telegram ads"_q) {
		return { u"adblock ad blocker sponsored advertising"_q,
			u"блокировка рекламы"_q };
	} else if (name == u"Folder tags without Premium"_q) {
		return { u"folder colors labels tags"_q, u"цвета папок"_q,
			tr::lng_settings_section_filters(tr::now) };
	} else if (name == u"Hide stories above chats"_q) {
		return { u"hide stories story strip"_q, u"скрыть сторис"_q,
			tr::lng_sr_chat_column_stories(tr::now) };
	} else if (name == u"Show quick chat tabs"_q) {
		return { u"hide quick chats tabs"_q, u"скрыть быстрые чаты"_q };
	} else if (name == u"Translate chats without Premium"_q) {
		return { tr::lng_context_translate(tr::now),
			tr::lng_settings_language(tr::now) };
	} else if (name == u"Keyword alerts"_q) {
		return { tr::lng_settings_section_notify(tr::now) };
	} else if (name == u"Chat list and tabs"_q) {
		return { tr::lng_settings_section_chat_settings(tr::now) };
	} else if (name == u"Check automatically"_q) {
		return { tr::lng_settings_update_automatically(tr::now) };
	}
	return {};
}

[[nodiscard]] std::vector<SearchTarget> SearchIndex() {
	// Index labels without instantiating pages: some load account data.
	const auto labels = std::vector<std::pair<Category, QStringList>>{
		{ Category::Privacy, {
			u"Ghost mode"_q,
			u"Don't send read receipts"_q,
			u"Don't send typing status"_q,
			u"Always appear offline"_q,
			u"Don't mark stories as viewed"_q,
			u"Read chat when replying"_q,
			u"Ghost chats"_q,
			u"Privacy screen"_q,
			u"Blur when another app is focused"_q,
			u"Hide my phone number"_q,
			u"Show or hide Opal"_q,
			u"Panic key"_q,
		} },
		{ Category::Locks, {
			u"Chat code"_q,
			u"Hidden chats"_q,
			UnlockLabel(),
		} },
		{ Category::Appearance, {
			u"Colors"_q,
			u"Themes"_q,
			u"App icon"_q,
			u"Shapes and type"_q,
			u"Icon pack"_q,
			u"Pure black night mode"_q,
			u"Night mode on a schedule"_q,
			u"Compact density"_q,
			u"Avatar corners"_q,
		} },
		{ Category::Effects, {
			u"Glass"_q,
			u"Glass bars"_q,
			u"Blur"_q,
			u"Tint"_q,
			u"Frosted panels"_q,
			u"Frosted chat list"_q,
			u"Panel tint"_q,
			u"Motion"_q,
			u"Smooth scrolling"_q,
			u"Animated aurora"_q,
			u"Falling snow"_q,
		} },
		{ Category::Interface, {
			u"Chat list and tabs"_q,
			u"Show quick chat tabs"_q,
			u"Hide stories above chats"_q,
			u"Folders"_q,
			u"Folder presets"_q,
			u"Smart folders"_q,
			u"Folder tags without Premium"_q,
			u"Folder tabs"_q,
			u"Tab style"_q,
			u"Hide \"All chats\" tab"_q,
			u"Hide unread counters"_q,
			u"Chat header"_q,
			u"Hide status line"_q,
			u"Center title"_q,
			u"Settings"_q,
			u"Hide Premium, Stars and Gifts"_q,
		} },
		{ Category::Messages, {
			u"Bubbles"_q,
			u"Remove bubble tails"_q,
			u"Wide channel posts"_q,
			u"Bubble corners"_q,
			u"Details"_q,
			u"Show seconds in time"_q,
			u"Show full numbers"_q,
			u"Show forwards count"_q,
			u"Hide \"edited\" label"_q,
			u"Pencil instead of \"edited\""_q,
			u"Hide share button"_q,
			u"Show spoilers"_q,
			u"Replies"_q,
			u"Colored replies"_q,
			u"Emoji in replies"_q,
			u"Reply background"_q,
			u"Reactions"_q,
			u"Hide all reactions"_q,
			u"In private chats"_q,
			u"In groups"_q,
			u"In channels"_q,
			u"Stickers"_q,
			u"Hide sticker time"_q,
			u"Unlimited recent stickers"_q,
			u"Sticker size"_q,
		} },
		{ Category::Menus, {
			u"Right-click menu"_q,
			u"Save to Saved Messages"_q,
			u"Repeat"_q,
			u"Message field"_q,
			u"Gift button"_q,
			u"Bot commands button"_q,
			u"Silent broadcast button"_q,
			u"Suggest post button"_q,
			u"Send as button"_q,
			u"Add comma after mention"_q,
		} },
		{ Category::Sending, {
			u"Ask before sending"_q,
			u"Stickers"_q,
			u"GIFs"_q,
			u"Voice messages"_q,
			u"Links"_q,
			u"Strip tracking from links"_q,
			u"Send without link previews"_q,
			u"Text snippets"_q,
			u"Expand snippets"_q,
			u"Edit snippets"_q,
			u"Inline results"_q,
			u"Show inline results"_q,
			u"Calculator"_q,
			u"Unit converter"_q,
			u"Currency converter"_q,
			u"Scheduling"_q,
			u"Repeat without Premium"_q,
			u"Recurring messages"_q,
		} },
		{ Category::Media, {
			u"Playback"_q,
			u"Voice message speed"_q,
			u"Video speed"_q,
		} },
		{ Category::History, {
			u"Filters"_q,
			u"Block Telegram ads"_q,
			u"Hide messages with words"_q,
			u"Filtered words"_q,
			u"Filter zalgo text"_q,
			u"Keyword alerts"_q,
			u"Notify about keywords"_q,
			u"Keywords"_q,
			u"Kept messages"_q,
			u"Keep deleted messages"_q,
			u"Keep edit history"_q,
			u"Keep them after a restart"_q,
			u"Search kept messages"_q,
			u"Clear kept messages"_q,
		} },
		{ Category::Tools, {
			u"Details"_q,
			u"Show IDs"_q,
			u"Admin shortcuts"_q,
			u"Translation"_q,
			u"Translate chats without Premium"_q,
		} },
		{ Category::Updates, {
			u"Updates"_q,
			u"Check for updates"_q,
			u"Check automatically"_q,
			u"Backup"_q,
			u"Save a backup file"_q,
			u"Restore from a file"_q,
			u"Reset Opal preferences"_q,
		} },
	};
	const auto &language = Lang::GetInstance();
	auto translatedTerms = QHash<QString, QStringList>();
	for (const auto &[category, names] : labels) {
		for (const auto &name : names) {
			translatedTerms.insert(name.toCaseFolded(), {});
		}
	}
	for (const auto &info : Categories()) {
		translatedTerms.insert(info.title.toCaseFolded(), {});
	}
	for (auto key = ushort(0); key != Lang::kKeysCount; ++key) {
		const auto original = Lang::GetOriginalValue(key);
		const auto i = translatedTerms.find(original.toCaseFolded());
		if (i != translatedTerms.end()) {
			const auto localized = language.getValue(key);
			if (localized != original) {
				i.value() += SearchWords(localized);
			}
		}
	}
	auto result = std::vector<SearchTarget>();
	for (const auto &info : Categories()) {
		auto terms = SearchWords(info.title + ' ' + info.summary);
		terms += translatedTerms.value(info.title.toCaseFolded());
		if (info.id == Category::Privacy) {
			terms += SearchWords(tr::lng_settings_privacy_title(tr::now));
		}
		result.push_back({ info.id, {}, std::move(terms) });
	}
	for (const auto &[category, names] : labels) {
		for (const auto &name : names) {
			if (name == UnlockLabel() && !UnlockSupported()) {
				continue;
			}
			if ((name == u"Panic key"_q || name == u"Show or hide Opal"_q)
				&& !::Opal::GlobalHotkeysSupported()) {
				continue;
			}
			const auto localized = Opal::Tr(name);
			auto terms = SearchWords(name + ' ' + localized + ' '
				+ Opal::RussianTranslation(name));
			terms += translatedTerms.value(name.toCaseFolded());
			for (const auto &alias : SearchAliases(name)) {
				terms += SearchWords(alias);
			}
			result.push_back({ category, localized, std::move(terms) });
		}
	}
	const auto font = tr::lng_settings_font_family(tr::now);
	result.push_back({
		Category::Appearance,
		font,
		SearchWords(font + u" font family typeface шрифт"_q),
	});
	for (const auto &menu : ::Opal::HideableMenuItemTitles()) {
		result.push_back({
			Category::Menus,
			menu,
			SearchWords(menu + u" right-click menu"_q),
		});
	}
	return result;
}

[[nodiscard]] bool SearchMatches(
		const QStringList &terms,
		const QStringList &query) {
	return ranges::all_of(query, [&](const QString &word) {
		return ranges::any_of(terms, [&](const QString &term) {
			return term.contains(word);
		});
	});
}

class OpalPreferences : public Section<OpalPreferences> {
public:
	OpalPreferences(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;
	void sectionSaveState(std::any &state) override;
	void sectionRestoreState(const std::any &state) override;

private:
	std::unique_ptr<Ui::SearchFieldController> _search;
	Ui::InputField *_searchField = nullptr;

};

OpalPreferences::OpalPreferences(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);

	content->paintRequest(
	) | rpl::on_next([=](QRect clip) {
		QPainter(content).fillRect(clip, st::boxDividerBg);
	}, content->lifetime());

	MakeHeader(content);
	auto search = CreateSectionSearchRow(content);
	_search = std::move(search.controller);
	_searchField = search.field;
	const auto translatedPlaceholder = Opal::Tr(u"Search Opal Preferences"_q);
	const auto placeholder = (translatedPlaceholder == u"Search Opal Preferences"_q)
		? tr::lng_dlg_filter(tr::now)
		: translatedPlaceholder;
	_searchField->setPlaceholder(rpl::single(placeholder));
	_searchField->setAccessibleName(placeholder);
	content->add(object_ptr<Ui::RpWidget>::fromRaw(search.row.get()));
	const auto results = content->add(object_ptr<Ui::VerticalLayout>(content));
	const auto browseWrap = content->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			content, object_ptr<Ui::VerticalLayout>(content)));
	const auto browse = browseWrap->entity();
	for (const auto &group : CategoryGroups()) {
		browse->add(
			object_ptr<Ui::FlatLabel>(
				browse,
				rpl::single(group.title),
				st::defaultSubsectionTitle),
			st::opalGroupTitlePadding);
		const auto card = browse->add(
			object_ptr<Ui::VerticalLayout>(browse),
			st::opalCardMargin);
		card->paintRequest(
		) | rpl::on_next([=] {
			auto p = QPainter(card);
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(st::windowBg);
			const auto radius = st::opalCardRadius;
			p.drawRoundedRect(card->rect(), radius, radius);
		}, card->lifetime());
		const auto &padding = st::opalCardPadding;
		Ui::AddSkip(card, padding.top());
		for (const auto category : group.list) {
			const auto row = card->add(
				object_ptr<CategoryRow>(card, InfoFor(category)),
				QMargins(padding.left(), 0, padding.right(), 0));
			const auto type = PageId(category);
			row->setClickedCallback([=] {
				showOther(type);
			});
		}
		Ui::AddSkip(card, padding.bottom());
	}
	Ui::AddSkip(browse, st::opalCardsBottom);

	const auto index = content->lifetime().make_state<std::vector<SearchTarget>>(
		SearchIndex());
	const auto first = content->lifetime().make_state<Type>();
	_search->queryValue() | rpl::on_next([=](const QString &text) {
		const auto words = SearchWords(text);
		first->reset();
		results->clear();
		browseWrap->toggle(words.isEmpty(), anim::type::instant);
		results->setVisible(!words.isEmpty());
		if (words.isEmpty()) {
			return;
		}
		auto matches = std::vector<const SearchTarget*>();
		for (const auto &entry : *index) {
			if (SearchMatches(entry.terms, words)) {
				matches.push_back(&entry);
			}
		}
		const auto score = [&](const SearchTarget *entry) {
			return (!entry->title.isEmpty() ? 2 : 0)
				+ (MatchesWords(entry->terms, words) ? 1 : 0);
		};
		std::stable_sort(matches.begin(), matches.end(), [&](auto a, auto b) {
			return score(a) > score(b);
		});
		for (const auto entry : matches) {
			auto info = InfoFor(entry->category);
			if (!entry->title.isEmpty()) {
				info.summary = info.title;
				info.title = entry->title;
			}
			const auto row = results->add(
				object_ptr<CategoryRow>(results, info),
				st::opalCardMargin);
			const auto type = PageId(entry->category, entry->title);
			if (!*first) {
				*first = type;
			}
			row->setClickedCallback([=] { showOther(type); });
		}
		if (matches.empty()) {
			const auto localized = Opal::Tr(u"No matching Opal settings"_q);
			AddAbout(results, (localized == u"No matching Opal settings"_q)
				? tr::lng_search_messages_none(tr::now)
				: localized);
		}
	}, content->lifetime());
	_searchField->submits() | rpl::on_next([=] {
		if (*first) {
			showOther(*first);
		}
	}, _searchField->lifetime());

	Ui::ResizeFitChild(this, content);
}

void OpalPreferences::sectionSaveState(std::any &state) {
	state = _search->query();
}

void OpalPreferences::sectionRestoreState(const std::any &state) {
	if (const auto query = std::any_cast<QString>(&state)) {
		_searchField->setText(*query);
	}
}

rpl::producer<QString> OpalPreferences::title() {
	return rpl::single(Opal::Tr(u"Opal Preferences"_q));
}

} // namespace

Type OpalId() {
	return OpalPreferences::Id();
}

void AddOpalLogo(not_null<Ui::RpWidget*> button) {
	const auto logo = Ui::CreateChild<Ui::RpWidget>(button.get());
	const auto size = st::opalPrefsButtonLogoSize;
	logo->resize(size, size);
	logo->setAttribute(Qt::WA_TransparentForMouseEvents);
	button->heightValue(
	) | rpl::on_next([=](int height) {
		logo->move(
			st::settingsButton.iconLeft
				+ (st::menuIconPalette.width() - size) / 2,
			(height - size) / 2);
	}, logo->lifetime());
	logo->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(logo);
		auto hq = PainterHighQualityEnabler(p);
		p.drawImage(QRect(0, 0, size, size), Window::LogoNoMargin());
	}, logo->lifetime());
}

} // namespace Settings
