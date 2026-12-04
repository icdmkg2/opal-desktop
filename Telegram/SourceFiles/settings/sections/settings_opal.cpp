/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "settings/sections/settings_opal.h"
#include "window/themes/window_theme.h"
#include "opal/opal_iconpacks.h"
#include "opal/opal_colors.h"
#include "opal/opal_snippets.h"
#include "opal/opal_chat_lock.h"
#include "opal/opal_chat_tools.h"
#include "ui/widgets/color_editor.h"

#include "core/file_utilities.h"
#include "opal/opal_history.h"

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
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/ui_utility.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/chat_filters_tabs_mode.h"
#include "ui/widgets/continuous_sliders.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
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

enum class Category {
	General,
	Appearance,
	Chats,
	Other,
};

void AddToggle(
		not_null<Ui::VerticalLayout*> container,
		const QString &text,
		Option option) {
	const auto button = AddButtonWithIcon(
		container,
		rpl::single(text),
		st::settingsButtonNoIcon);
	button->toggleOn(::Opal::EnabledValue(option));
	button->toggledChanges(
	) | rpl::on_next([=](bool enabled) {
		::Opal::SetEnabled(option, enabled);
	}, button->lifetime());
}

void AddSlider(
		not_null<Ui::VerticalLayout*> container,
		const QString &title,
		Number number,
		int step,
		Fn<QString(int)> format) {
	const auto range = ::Opal::NumberRange(number);
	const auto count = (range.max - range.min) / step + 1;
	Ui::AddSubsectionTitle(container, rpl::single(title));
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

[[nodiscard]] QString TabsModeText(Ui::ChatsFiltersTabsMode mode) {
	using Mode = Ui::ChatsFiltersTabsMode;
	switch (mode) {
	case Mode::TextAndIcons: return u"Text and icons"_q;
	case Mode::IconsOnly: return u"Icons only"_q;
	case Mode::TextOnly: return u"Text only"_q;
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

void SetupGeneral(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Ghost mode"_q));
	AddToggle(container, u"Don't send read receipts"_q, Option::GhostReadReceipts);
	AddToggle(container, u"Don't send typing status"_q, Option::GhostTyping);
	AddToggle(container, u"Always appear offline"_q, Option::GhostOnline);
	AddToggle(container, u"Don't mark stories as viewed"_q, Option::GhostStories);
	AddToggle(container, u"Read chat when replying"_q, Option::GhostReadOnSend);
	AddButtonWithIcon(
		container,
		rpl::single(u"Ghost chats"_q),
		st::settingsButtonNoIcon
	)->setClickedCallback([=] {
		::Opal::ShowGhostChatsBox(controller);
	});
	AddAbout(
		container,
		u"Messages you read stay unread for the sender. "
		"Chats still look read on this device. When you reply, "
		"the chat can be marked as read for the sender. Ghost chats "
		"keep ghost mode in chosen chats only: right-click a chat and "
		"choose Ghost mode in this chat."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Details"_q));
	AddToggle(container, u"Show IDs"_q, Option::ShowIds);
	AddToggle(container, u"Hide my phone number"_q, Option::HidePhoneNumber);
	AddToggle(container, u"Admin shortcuts"_q, Option::AdminShortcuts);
	AddToggle(container, u"Hide sponsored messages"_q, Option::AdBlock);
	AddToggle(container, u"Filter zalgo text"_q, Option::FilterZalgo);
	AddAbout(
		container,
		u"Show IDs adds user, chat and message IDs to profiles and "
		"menus, with one-click copy. Hide my phone number masks it in "
		"Settings and your profile, handy for screenshots. Admin "
		"shortcuts adds Permissions, Administrators, Members and "
		"Recent actions to the three-dot menu of chats you manage. "
		"Filter zalgo text trims the stacked accent marks some "
		"people use to make text spill over messages."_q);
	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Hidden and locked chats"_q));
	const auto codeButton = AddButtonWithLabel(
		container,
		rpl::single(u"Chat code"_q),
		rpl::single(rpl::empty) | rpl::then(
			::Opal::ChatLockChanges()
		) | rpl::map([] {
			return ::Opal::HasChatCode() ? u"Set"_q : u"Not set"_q;
		}),
		st::settingsButtonNoIcon);
	codeButton->setClickedCallback([=] {
		::Opal::ShowSetChatCodeBox(controller);
	});
	AddButtonWithIcon(
		container,
		rpl::single(u"Hidden chats"_q),
		st::settingsButtonNoIcon
	)->setClickedCallback([=] {
		::Opal::ShowHiddenChatsBox(controller);
	});
	AddAbout(
		container,
		u"Right-click a chat to hide it from the list or lock it. Both ask "
		"for the chat code to open. Notifications still arrive."_q);
	AddToggle(
		container,
		u"Unlock with Windows Hello"_q,
		Option::ChatLockHello);
	AddAbout(
		container,
		u"Opens locked and hidden chats with your fingerprint, face or "
		"Windows PIN. The chat code still works. For Opal itself, set a "
		"local passcode in Privacy and Security and turn on Windows "
		"Hello there."_q);
}

void AddAppIconPicker(not_null<Ui::VerticalLayout*> container) {
	const auto &icons = ::Opal::AppIcons();
	const auto count = int(icons.size());
	const auto size = st::opalIconPickerSize;
	const auto skip = st::opalIconPickerSkip;
	const auto labelSkip = st::opalIconPickerLabelSkip;
	const auto &font = st::defaultFlatLabel.style.font;
	const auto cell = QSize(size + skip, size + labelSkip + font->height + skip);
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
			(index / columns) * cell.height() + st::opalIconPickerRing,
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
				const auto ring = st::opalIconPickerRing;
				const auto outer = QRectF(r).marginsAdded(
					{ ring * 1., ring * 1., ring * 1., ring * 1. });
				const auto radius = size * 116. / 512. + ring;
				p.setBrush(Qt::NoBrush);
				p.setPen(QPen(st::activeButtonBg, ring / 1.5));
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
			box->addLeftButton(rpl::single(u"Use theme color"_q), [=] {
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
		::Opal::ColorSlot slot) {
	const auto button = AddButtonWithIcon(
		container,
		rpl::single(::Opal::ColorSlotTitle(slot)),
		st::settingsButtonNoIcon);
	const auto size = 22;
	const auto swatch = Ui::CreateChild<Ui::RpWidget>(button.get());
	swatch->resize(size, size);
	swatch->setAttribute(Qt::WA_TransparentForMouseEvents);
	button->sizeValue(
	) | rpl::on_next([=](QSize outer) {
		swatch->move(
			outer.width() - st::settingsButtonNoIcon.padding.right() - size,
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
		st::settingsButtonNoIcon);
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
	const auto filter = u"Opal theme (*.opaltheme *.json)"_q;
	AddButtonWithIcon(
		container,
		rpl::single(u"Theme store"_q),
		st::settingsButton,
		{ &st::menuIconPalette }
	)->setClickedCallback([=] {
		::Opal::ShowThemeStoreBox(controller);
	});
	AddButtonWithIcon(
		container,
		rpl::single(u"Share theme"_q),
		st::settingsButton,
		{ &st::menuIconShare }
	)->setClickedCallback([=] {
		FileDialog::GetWritePath(
			controller->widget().get(),
			u"Save Opal theme"_q,
			filter,
			u"my-theme.opaltheme"_q,
			[=](QString &&path) {
				auto file = QFile(path);
				if (file.open(QIODevice::WriteOnly)) {
					file.write(::Opal::ExportTheme());
					file.close();
					controller->showToast(u"Theme saved. Send the file "
						"to anyone using Opal."_q);
				} else {
					controller->showToast(u"Could not write the file."_q);
				}
			});
	});
	AddButtonWithIcon(
		container,
		rpl::single(u"Load theme"_q),
		st::settingsButton,
		{ &st::menuIconImportTheme }
	)->setClickedCallback([=] {
		FileDialog::GetOpenPath(
			controller->widget().get(),
			u"Load Opal theme"_q,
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
					? u"Theme loaded."_q
					: u"This file is not an Opal theme."_q);
			});
	});
}

void SetupColors(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Colors"_q));
	AddAccentPresets(container);
	using Slot = ::Opal::ColorSlot;
	for (const auto slot : {
			Slot::Accent,
			Slot::OutBubble,
			Slot::InBubble,
			Slot::ChatList,
			Slot::Glass }) {
		AddColorRow(container, controller, slot);
	}
	const auto reset = AddButtonWithIcon(
		container,
		rpl::single(u"Reset colors"_q),
		st::settingsAttentionButton);
	reset->setClickedCallback([=] {
		::Opal::ResetCustomColors();
	});
	AddAbout(
		container,
		u"Day and night mode keep their own colors: switch modes to set "
		"the other one. Text on bubbles and the chat list turns light or "
		"dark to stay readable."_q);
	AddThemeFileButtons(container, controller);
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
	box->setTitle(rpl::single(u"Icon packs"_q));
	box->setWidth(st::boxWideWidth);

	const auto content = box->verticalLayout();
	const auto inner = content->add(object_ptr<Ui::VerticalLayout>(content));
	const auto weak = base::make_weak(box.get());

	const auto remove = [=](int index) {
		const auto title = ::Opal::IconPackTitle(index);
		controller->show(Ui::MakeConfirmBox({
			.text = u"Remove the \"%1\" icon pack?"_q.arg(title),
			.confirmed = [=](Fn<void()> close) {
				::Opal::RemoveCustomIconPack(index);
				close();
			},
			.confirmText = u"Remove"_q,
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
		Ui::AddSubsectionTitle(inner, rpl::single(u"Base packs"_q));
		auto base = std::vector<int>();
		for (auto i = 0; i != ::Opal::BaseIconPacksCount(); ++i) {
			base.push_back(i);
		}
		addCard(std::move(base));
		AddAbout(
			inner,
			u"The default pack is used for icons another pack doesn't "
			"replace. To add your own pack, pick a folder of SVG files "
			"named like the menu icons, for example menu_copy.svg."_q);

		const auto count = ::Opal::IconPacksCount();
		if (count > ::Opal::BaseIconPacksCount()) {
			Ui::AddSkip(inner);
			Ui::AddSubsectionTitle(inner, rpl::single(u"Custom packs"_q));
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

	box->addLeftButton(rpl::single(u"Add pack"_q), [=] {
		FileDialog::GetFolder(
			box.get(),
			u"Choose an icon pack folder"_q,
			QString(),
			[=](QString &&folder) {
				if (folder.isEmpty()) {
					return;
				}
				const auto error = ::Opal::AddCustomIconPack(folder);
				if (!error.isEmpty()) {
					controller->showToast(error);
				} else if (const auto strong = weak.get()) {
					strong->showToast(u"Icon pack added."_q);
				}
			});
	});
	box->addButton(tr::lng_box_done(), [=] { box->closeBox(); });
}

void SetupAppearance(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"App icon"_q));
	AddAppIconPicker(container);
	AddAbout(
		container,
		u"Changes the icon in the taskbar, the tray and notifications."_q);

	SetupColors(container, controller);

	Ui::AddSkip(container);
	const auto pack = AddButtonWithLabel(
		container,
		rpl::single(u"Icon pack"_q),
		::Opal::GetValue(Number::IconPack) | rpl::map(::Opal::IconPackTitle),
		st::settingsButtonNoIcon);
	pack->setClickedCallback([=] {
		controller->show(Box(IconPacksBox, controller));
	});
	AddAbout(
		container,
		u"Changes the icons in menus and settings. Remix Icon (Apache "
		"2.0); Solar icons by 480 Design (CC BY 4.0)."_q);

	Ui::AddSkip(container);
	AddSlider(container, u"Avatar corners"_q, Number::AvatarRadius, 5, [](
			int value) {
		return QString::number(value * 2) + '%';
	});
	AddAbout(
		container,
		u"100% keeps avatars round, 0% makes them square."_q);

	Ui::AddSkip(container);
	AddToggle(container, u"Animated aurora"_q, Option::AnimatedAurora);
	AddSlider(container, u"Bubble corners"_q, Number::BubbleRadius, 1, [](
			int value) {
		return QString::number(value) + u"px"_q;
	});
	AddFontButton(container, controller);
	AddAbout(
		container,
		u"Animated aurora drifts soft lights over the chat wallpaper "
		"while the window is active. "
		"Bubble corners go from square (0px) to pill-like (24px); "
		"18px is Telegram's own. Changing the font restarts Opal."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Folder tabs"_q));
	const auto mode = container->lifetime().make_state<
		rpl::variable<Ui::ChatsFiltersTabsMode>>(
			Core::App().settings().chatFiltersTabsMode());
	const auto style = AddButtonWithLabel(
		container,
		rpl::single(u"Tab style"_q),
		mode->value() | rpl::map(TabsModeText),
		st::settingsButtonNoIcon);
	style->setClickedCallback([=] {
		const auto next = NextTabsMode(mode->current());
		*mode = next;
		Core::App().settings().setChatFiltersTabsMode(next);
		Core::App().saveSettingsDelayed();
	});
	AddToggle(container, u"Hide \"All chats\" tab"_q, Option::HideAllChatsTab);
	AddToggle(container, u"Hide unread counters"_q, Option::HideTabCounters);
	AddToggle(container, u"Hide stories"_q, Option::HideStories);
	AddAbout(container, u"Click Tab style to switch between styles."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Chat header"_q));
	AddToggle(container, u"Hide status line"_q, Option::HideHeaderStatus);
	AddToggle(container, u"Center title"_q, Option::CenterTitle);
	AddAbout(
		container,
		u"Hide status line removes \"online\", \"typing\" and member "
		"counts under the chat name."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Settings"_q));
	AddToggle(
		container,
		u"Hide Premium, Stars and Gifts"_q,
		Option::HidePremiumButtons);
	AddAbout(
		container,
		u"Removes the Telegram Premium section from Settings."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Seasonal"_q));
	AddToggle(container, u"Falling snow"_q, Option::SnowEffect);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Night mode"_q));
	AddToggle(container, u"Pure black (AMOLED)"_q, Option::AmoledBlack);
	Opal::EnabledValue(
		Option::AmoledBlack
	) | rpl::skip(1) | rpl::on_next([](bool) {
		if (Window::Theme::IsNightMode()) {
			Window::Theme::Apply(Window::Theme::NightThemePath());
			Window::Theme::KeepApplied();
		}
	}, container->lifetime());

	Ui::AddSkip(container);
	AddToggle(container, u"Glass effect"_q, Option::GlassEnabled);
	Ui::AddSkip(container);
	AddSlider(container, u"Glass blur"_q, Number::BlurRadius, 1, [](
			int value) {
		return QString::number(value);
	});
	AddSlider(container, u"Glass tint"_q, Number::GlassTint, 5, [](
			int value) {
		return QString::number(value) + '%';
	});
	AddAbout(
		container,
		u"Controls the frosted glass behind the chat header, "
		"pinned bar and message field."_q);

	Ui::AddSkip(container);
	AddToggle(container, u"Frosted chat list"_q, Option::GlassPanels);
	AddSlider(container, u"Panel tint"_q, Number::PanelTint, 5, [](
			int value) {
		return QString::number(value) + '%';
	});
	AddAbout(
		container,
		u"Shows the wallpaper blurred behind the chat list and the "
		"folder rail. Lower tint lets more of it through."_q);
}

void AddMaskToggles(
		not_null<Ui::VerticalLayout*> container,
		Number number,
		const std::vector<QString> &titles) {
	for (auto i = 0; i != int(titles.size()); ++i) {
		const auto bit = (1 << i);
		const auto button = AddButtonWithIcon(
			container,
			rpl::single(titles[i]),
			st::settingsButtonNoIcon);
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

void SetupChats(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Message history"_q));
	AddToggle(container, u"Keep deleted messages"_q, Option::KeepDeleted);
	AddToggle(container, u"Keep edit history"_q, Option::KeepEditHistory);
	AddButtonWithIcon(
		container,
		rpl::single(u"Search kept messages"_q),
		st::settingsButtonNoIcon
	)->setClickedCallback([=] {
		::Opal::ShowKeptSearchBox(controller);
	});
	AddAbout(
		container,
		u"Messages deleted by others stay in the chat, marked as "
		"\"deleted\". Right-click an edited message to see its edit "
		"history. Search kept messages finds text in both, across all "
		"chats. They are kept until you restart Opal."_q);

	Ui::AddSkip(container);
	AddSlider(container, u"Sticker size"_q, Number::StickerSize, 10, [](
			int value) {
		return QString::number(value) + '%';
	});
	AddAbout(
		container,
		u"Reopen a chat to see the new size."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Media"_q));
	const auto speedTitle = [](int index) {
		return index
			? (QString::number(::Opal::VoiceSpeedValue(index)) + 'x')
			: u"Last used"_q;
	};
	const auto speed = AddButtonWithLabel(
		container,
		rpl::single(u"Voice message speed"_q),
		::Opal::GetValue(Number::VoiceSpeed) | rpl::map(speedTitle),
		st::settingsButtonNoIcon);
	speed->setClickedCallback([=] {
		::Opal::Set(
			Number::VoiceSpeed,
			(::Opal::Get(Number::VoiceSpeed) + 1)
				% ::Opal::VoiceSpeedsCount());
	});
	const auto video = AddButtonWithLabel(
		container,
		rpl::single(u"Video speed"_q),
		::Opal::GetValue(Number::VideoSpeed) | rpl::map(speedTitle),
		st::settingsButtonNoIcon);
	video->setClickedCallback([=] {
		::Opal::Set(
			Number::VideoSpeed,
			(::Opal::Get(Number::VideoSpeed) + 1)
				% ::Opal::VoiceSpeedsCount());
	});
	AddAbout(
		container,
		u"Click to cycle the speed voice and round video messages, and "
		"videos in the media viewer, start "
		"at. Right-click a sticker to save it as PNG; open a chat's "
		"three-dot menu to download all its media."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Ask before sending"_q));
	AddToggle(container, u"Stickers"_q, Option::ConfirmStickers);
	AddToggle(container, u"GIFs"_q, Option::ConfirmGifs);
	AddToggle(container, u"Voice messages"_q, Option::ConfirmVoice);
	AddAbout(
		container,
		u"Shows a confirmation before the chosen kind of message is sent, "
		"so a misclick doesn't send it. Cancelling a voice message "
		"discards the recording."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Word filter"_q));
	AddToggle(container, u"Hide messages with words"_q, Option::FilterWordsEnabled);
	const auto wordsCount = [](const QStringList &words) {
		return words.isEmpty()
			? u"None"_q
			: QString::number(words.size());
	};
	const auto words = AddButtonWithLabel(
		container,
		rpl::single(u"Filtered words"_q),
		::Opal::FilterWordsValue() | rpl::map(wordsCount),
		st::settingsButtonNoIcon);
	words->setClickedCallback([=] {
		controller->show(Box([=](not_null<Ui::GenericBox*> box) {
			box->setTitle(rpl::single(u"Filtered words"_q));
			box->setWidth(st::boxWideWidth);
			const auto field = box->addRow(object_ptr<Ui::InputField>(
				box,
				st::defaultInputField,
				Ui::InputField::Mode::MultiLine,
				rpl::single(u"One word or phrase per line"_q),
				::Opal::FilterWords().join('\n')));
			field->setMaxHeight(st::boxWideWidth);
			box->setFocusCallback([=] {
				field->setFocusFast();
			});
			box->addButton(rpl::single(u"Save"_q), [=] {
				::Opal::SetFilterWords(field->getLastText().split('\n'));
				box->closeBox();
			});
			box->addButton(tr::lng_cancel(), [=] {
				box->closeBox();
			});
		}));
	});
	AddAbout(
		container,
		u"Messages from others that contain one of the words are hidden "
		"behind a spoiler; click to read. Matching ignores case. Reopen "
		"a chat to apply changes."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Navigation"_q));
	AddToggle(container, u"Chat tabs"_q, Option::ChatTabs);
	AddButtonWithIcon(
		container,
		rpl::single(u"Folder presets"_q),
		st::settingsButtonNoIcon
	)->setClickedCallback([=] {
		::Opal::ShowFolderPresetsBox(controller);
	});
	AddButtonWithIcon(
		container,
		rpl::single(u"Smart folders"_q),
		st::settingsButtonNoIcon
	)->setClickedCallback([=] {
		::Opal::ShowSmartFoldersBox(controller);
	});
	AddAbout(
		container,
		u"Chats you open get a tab over the messages; middle-click or the "
		"cross closes one. Press Ctrl+K anywhere to search chats and "
		"actions. Smart folders gather unread mentions, chats waiting "
		"for your reply, bots and unread chats."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Links"_q));
	AddToggle(container, u"Strip tracking from links"_q, Option::StripTracking);
	AddToggle(container, u"Send without link previews"_q, Option::NoLinkPreviews);
	AddAbout(
		container,
		u"Links you send lose utm_ tags, fbclid, gclid and similar "
		"tracking parameters. Previews you add by hand are still sent."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Scheduling"_q));
	AddToggle(
		container,
		u"Repeat scheduled messages without Premium"_q,
		Option::FreeRepeat);
	AddButtonWithIcon(
		container,
		rpl::single(u"Recurring messages"_q),
		st::settingsButtonNoIcon
	)->setClickedCallback([=] {
		::Opal::ShowRecurringBox(controller);
	});
	AddAbout(
		container,
		u"Schedule a text message and pick Repeat, for example every "
		"week. Opal keeps the next copies scheduled on Telegram's "
		"servers, so they are sent on time even while Opal is closed, as "
		"long as you open it now and then."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Translation"_q));
	AddToggle(
		container,
		u"Translate chats without Premium"_q,
		Option::FreeTranslation);
	AddAbout(
		container,
		u"Chats in another language get a Translate bar at the top: one "
		"click shows every message in your language. From the bar's menu, "
		"Always translate this chat translates it each time it opens. "
		"Turn on Translate entire chats in Settings, Chat settings, "
		"Translate messages."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Text snippets"_q));
	AddToggle(container, u"Expand snippets"_q, Option::Snippets);
	const auto snippetsCount = [] {
		const auto count = int(::Opal::Snippets().size());
		return count ? QString::number(count) : u"None"_q;
	};
	const auto snippets = AddButtonWithLabel(
		container,
		rpl::single(u"Edit snippets"_q),
		rpl::single(rpl::empty) | rpl::then(
			::Opal::SnippetsChanged()
		) | rpl::map(snippetsCount),
		st::settingsButtonNoIcon);
	snippets->setClickedCallback([=] {
		controller->show(Box([=](not_null<Ui::GenericBox*> box) {
			box->setTitle(rpl::single(u"Text snippets"_q));
			box->setWidth(st::boxWideWidth);
			const auto field = box->addRow(object_ptr<Ui::InputField>(
				box,
				st::defaultInputField,
				Ui::InputField::Mode::MultiLine,
				rpl::single(u"addr = 221B Baker Street"_q),
				::Opal::SnippetsToText()));
			field->setMaxHeight(st::boxWideWidth);
			box->setFocusCallback([=] {
				field->setFocusFast();
			});
			box->addButton(rpl::single(u"Save"_q), [=] {
				::Opal::SetSnippetsFromText(field->getLastText());
				box->closeBox();
			});
			box->addButton(tr::lng_cancel(), [=] {
				box->closeBox();
			});
		}));
	});
	AddAbout(
		container,
		u"One snippet per line as key = text; write \\n for a line "
		"break. Type ;key and a space in any chat to paste the text."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Stickers"_q));
	AddToggle(container, u"Hide sticker time"_q, Option::HideStickerTime);
	AddToggle(
		container,
		u"Unlimited recent stickers"_q,
		Option::UnlimitedRecentStickers);
	AddAbout(
		container,
		u"Hide sticker time removes the time badge under stickers. "
		"Unlimited recent stickers shows every recent sticker the "
		"server keeps instead of the last 20."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Messages"_q));
	AddToggle(container, u"Show seconds in time"_q, Option::ShowSeconds);
	AddToggle(container, u"Show full numbers"_q, Option::FullNumbers);
	AddToggle(container, u"Hide share button"_q, Option::HideShareButton);
	AddToggle(container, u"Hide reactions"_q, Option::HideReactions);
	AddToggle(container, u"Hide \"edited\" label"_q, Option::HideEditedMark);
	AddToggle(container, u"Pencil instead of \"edited\""_q, Option::EditedIcon);
	AddToggle(container, u"Wide channel posts"_q, Option::WidePosts);
	AddToggle(container, u"Show forwards count"_q, Option::ShowForwardsCount);
	AddToggle(container, u"Remove bubble tails"_q, Option::RemoveMessageTail);
	AddToggle(container, u"Show spoilers"_q, Option::DisableSpoilers);
	AddAbout(
		container,
		u"Full numbers shows 12,345 views instead of 12.3K. "
		"The share button is the round arrow next to channel posts. "
		"Show spoilers reveals hidden text and media right away. "
		"Reopen a chat to apply these."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Replies"_q));
	AddToggle(container, u"Colored replies"_q, Option::ReplyColors);
	AddToggle(container, u"Emoji in replies"_q, Option::ReplyEmoji);
	AddToggle(container, u"Reply background"_q, Option::ReplyBackground);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Reactions"_q));
	AddMaskToggles(
		container,
		Number::HiddenReactionsIn,
		{
			u"In private chats"_q,
			u"In groups"_q,
			u"In channels"_q,
		});
	AddAbout(
		container,
		u"Turn off where you don't want to see reactions under "
		"messages. Reopen a chat to apply."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Message menu"_q));
	AddMaskToggles(
		container,
		Number::HiddenMenuItems,
		::Opal::HideableMenuItemTitles());
	AddAbout(
		container,
		u"Turn off items you never use to keep the right-click menu "
		"short. Message details and Copy Message ID appear when "
		"Show IDs is on."_q);
	Ui::AddSkip(container);
	AddToggle(
		container,
		u"Save to Saved Messages"_q,
		Option::ShowSaveMessage);
	AddToggle(container, u"Repeat"_q, Option::ShowRepeatMessage);
	AddAbout(
		container,
		u"Extra menu items: save a message to Saved Messages in one "
		"click, or send it again in the same chat."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Message field"_q));
	AddMaskToggles(
		container,
		Number::HiddenComposeButtons,
		{
			u"Gift button"_q,
			u"Bot commands button"_q,
			u"Silent broadcast button"_q,
			u"Suggest post button"_q,
			u"Send as button"_q,
		});
	AddToggle(
		container,
		u"Add comma after mention"_q,
		Option::AddCommaAfterMention);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Inline results"_q));
	AddToggle(container, u"Show inline results"_q, Option::InlineResults);
	AddToggle(container, u"Calculator"_q, Option::InlineCalculator);
	AddToggle(container, u"Unit converter"_q, Option::InlineUnits);
	AddToggle(container, u"Currency converter"_q, Option::InlineCurrency);
	AddAbout(
		container,
		u"Type 12*(3+4), 5 km, 70 f to c or 100 usd to eur in the "
		"message field and the answer shows above it. Click it to put "
		"it in the field. Currency rates come from open.er-api.com and "
		"refresh every 6 hours; only the request for rates is sent."_q);
	AddAbout(
		container,
		u"Turn off buttons you don't want next to the message field. "
		"Reopen a chat to apply."_q);
}

void SetupOther(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Updates"_q));
	AddButtonWithIcon(
		container,
		rpl::single(u"Check for updates"_q),
		st::settingsButton,
		{ &st::menuIconRestore }
	)->setClickedCallback([=] {
		::Opal::CheckForUpdates(controller);
	});
	AddToggle(
		container,
		u"Check automatically"_q,
		Option::AutoUpdateCheck);
	AddAbout(
		container,
		u"Opal looks for new versions on GitHub and installs them when "
		"you agree. Only the request for the latest release is sent."_q);

	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(u"Backup"_q));
	const auto filter = u"Opal preferences (*.json)"_q;
	AddButtonWithIcon(
		container,
		rpl::single(u"Export preferences"_q),
		st::settingsButton,
		{ &st::menuIconDownload }
	)->setClickedCallback([=] {
		FileDialog::GetWritePath(
			controller->widget().get(),
			u"Export Opal preferences"_q,
			filter,
			u"opal-preferences.json"_q,
			[=](QString &&path) {
				auto file = QFile(path);
				if (file.open(QIODevice::WriteOnly)) {
					file.write(::Opal::ExportJson());
					file.close();
					controller->showToast(u"Preferences exported."_q);
				} else {
					controller->showToast(u"Could not write the file."_q);
				}
			});
	});
	AddButtonWithIcon(
		container,
		rpl::single(u"Import preferences"_q),
		st::settingsButton,
		{ &st::menuIconImportTheme }
	)->setClickedCallback([=] {
		FileDialog::GetOpenPath(
			controller->widget().get(),
			u"Import Opal preferences"_q,
			filter,
			[=](FileDialog::OpenResult &&result) {
				auto bytes = result.remoteContent;
				if (bytes.isEmpty() && !result.paths.isEmpty()) {
					auto file = QFile(result.paths.front());
					if (file.open(QIODevice::ReadOnly)) {
						bytes = file.readAll();
					}
				}
				controller->showToast(::Opal::ImportJson(bytes)
					? u"Preferences imported."_q
					: u"This file is not Opal preferences."_q);
			});
	});
	AddAbout(
		container,
		u"Save your Opal preferences to a file, or load them on "
		"another computer."_q);

	Ui::AddSkip(container);
	const auto reset = AddButtonWithIcon(
		container,
		rpl::single(u"Reset Opal preferences"_q),
		st::settingsAttentionButton);
	reset->setClickedCallback([=] {
		controller->show(Ui::MakeConfirmBox({
			.text = u"Reset all Opal preferences to their defaults?"_q,
			.confirmed = [](Fn<void()> close) {
				::Opal::ResetAll();
				close();
			},
			.confirmText = u"Reset"_q,
			.confirmStyle = &st::attentionBoxButton,
		}));
	});
	AddAbout(
		container,
		u"Telegram settings are not affected."_q);
}

[[nodiscard]] QString CategoryTitle(Category category) {
	switch (category) {
	case Category::General: return u"General"_q;
	case Category::Appearance: return u"Appearance"_q;
	case Category::Chats: return u"Chats"_q;
	case Category::Other: return u"Other"_q;
	}
	Unexpected("Category in CategoryTitle.");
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
			u"Version %1"_q.arg(QString::fromLatin1(OpalVersionStr)),
			style::al_top);
	}, header->lifetime());
}

template <Category kCategory>
class OpalPage : public Section<OpalPage<kCategory>> {
public:
	OpalPage(
			QWidget *parent,
			not_null<Window::SessionController*> controller)
	: Section<OpalPage<kCategory>>(parent, controller) {
		const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
		switch (kCategory) {
		case Category::General: SetupGeneral(content, controller); break;
		case Category::Appearance:
			SetupAppearance(content, controller);
			break;
		case Category::Chats: SetupChats(content, controller); break;
		case Category::Other: SetupOther(content, controller); break;
		}
		Ui::ResizeFitChild(this, content);
	}

	[[nodiscard]] rpl::producer<QString> title() override {
		return rpl::single(CategoryTitle(kCategory));
	}

};

class OpalPreferences : public Section<OpalPreferences> {
public:
	OpalPreferences(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void addCategory(
		not_null<Ui::VerticalLayout*> container,
		Category category,
		const style::icon &icon,
		Type type);

};

OpalPreferences::OpalPreferences(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);

	MakeHeader(content);
	Ui::AddDivider(content);
	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(content, rpl::single(u"Categories"_q));
	addCategory(
		content,
		Category::General,
		st::menuIconManage,
		OpalPage<Category::General>::Id());
	addCategory(
		content,
		Category::Appearance,
		st::menuIconPalette,
		OpalPage<Category::Appearance>::Id());
	addCategory(
		content,
		Category::Chats,
		st::menuIconChatBubble,
		OpalPage<Category::Chats>::Id());
	addCategory(
		content,
		Category::Other,
		st::menuIconStar,
		OpalPage<Category::Other>::Id());
	Ui::AddSkip(content);
	Ui::AddDivider(content);

	Ui::ResizeFitChild(this, content);
}

rpl::producer<QString> OpalPreferences::title() {
	return rpl::single(u"Opal Preferences"_q);
}

void OpalPreferences::addCategory(
		not_null<Ui::VerticalLayout*> container,
		Category category,
		const style::icon &icon,
		Type type) {
	const auto button = AddButtonWithIcon(
		container,
		rpl::single(CategoryTitle(category)),
		st::settingsButton,
		{ &icon });
	button->setClickedCallback([=] {
		showOther(type);
	});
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
