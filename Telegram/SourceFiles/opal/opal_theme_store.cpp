/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_theme_store.h"
#include "opal/opal_lang.h"

#include "opal/opal_settings.h"
#include "opal/opal_updater.h"
#include "lang/lang_keys.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/vertical_list.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_chat.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

namespace Opal {
namespace {

struct Theme {
	QString name;
	QString description;
	QByteArray json;
	QString author;
};

struct BuiltIn {
	QString name;
	QString description;
	const char *json = nullptr;
};

const auto kBuiltIn = std::vector<BuiltIn>{
	{ u"Opal"_q, u"The default look: violet accent, soft glass, theme bubbles."_q, R"OPAL({"opal_theme":1,"name":"Opal","colors":{"day":{"accent":"#7b61e8"},"night":{"accent":"#7b61e8"}},"values":{"glass_enabled":true,"glass_panels":true,"amoled_black":false,"blur_radius":6,"glass_tint":72,"panel_tint":40,"bubble_radius":18,"remove_message_tail":false,"avatar_radius":50}})OPAL" },
	{ u"Midnight"_q, u"Pure black panels and indigo bubbles for OLED screens."_q, R"OPAL({"opal_theme":1,"name":"Midnight","colors":{"day":{"accent":"#5b7cfa","out_bubble":"#dfe6ff","in_bubble":"#ffffff"},"night":{"accent":"#5b7cfa","out_bubble":"#2b3a8f","in_bubble":"#141414","chat_list":"#000000","glass":"#0a0a0a"}},"values":{"glass_enabled":true,"glass_panels":false,"amoled_black":true,"blur_radius":4,"glass_tint":85,"panel_tint":60,"bubble_radius":16,"remove_message_tail":false,"avatar_radius":50}})OPAL" },
	{ u"Sakura"_q, u"Pink blossoms, rounder bubbles, light glass."_q, R"OPAL({"opal_theme":1,"name":"Sakura","colors":{"day":{"accent":"#e0598f","out_bubble":"#ffe1ec","in_bubble":"#ffffff"},"night":{"accent":"#e0598f","out_bubble":"#7a2f4f","in_bubble":"#2a2226"}},"values":{"glass_enabled":true,"glass_panels":true,"amoled_black":false,"blur_radius":8,"glass_tint":60,"panel_tint":35,"bubble_radius":22,"remove_message_tail":false,"avatar_radius":50}})OPAL" },
	{ u"Forest"_q, u"Deep greens with a calm, low-contrast glass."_q, R"OPAL({"opal_theme":1,"name":"Forest","colors":{"day":{"accent":"#2e9b6a","out_bubble":"#dcf3e6","in_bubble":"#ffffff"},"night":{"accent":"#2e9b6a","out_bubble":"#1f5a40","in_bubble":"#1d2521"}},"values":{"glass_enabled":true,"glass_panels":true,"amoled_black":false,"blur_radius":7,"glass_tint":70,"panel_tint":45,"bubble_radius":18,"remove_message_tail":false,"avatar_radius":50}})OPAL" },
	{ u"Ocean"_q, u"Blue accent, frosted panels and crisp bubbles."_q, R"OPAL({"opal_theme":1,"name":"Ocean","colors":{"day":{"accent":"#2f8ce5","out_bubble":"#dceeff","in_bubble":"#ffffff"},"night":{"accent":"#2f8ce5","out_bubble":"#1d4f80","in_bubble":"#1c232b"}},"values":{"glass_enabled":true,"glass_panels":true,"amoled_black":false,"blur_radius":10,"glass_tint":55,"panel_tint":30,"bubble_radius":18,"remove_message_tail":false,"avatar_radius":50}})OPAL" },
	{ u"Ember"_q, u"Warm amber and coral, square-ish bubbles."_q, R"OPAL({"opal_theme":1,"name":"Ember","colors":{"day":{"accent":"#e8762c","out_bubble":"#ffe8d6","in_bubble":"#ffffff"},"night":{"accent":"#e8762c","out_bubble":"#7a3d18","in_bubble":"#272220"}},"values":{"glass_enabled":true,"glass_panels":true,"amoled_black":false,"blur_radius":6,"glass_tint":75,"panel_tint":45,"bubble_radius":10,"remove_message_tail":false,"avatar_radius":50}})OPAL" },
	{ u"Graphite"_q, u"Quiet greys, no tails, minimal glass."_q, R"OPAL({"opal_theme":1,"name":"Graphite","colors":{"day":{"accent":"#6b7280","out_bubble":"#e6e8eb","in_bubble":"#ffffff"},"night":{"accent":"#6b7280","out_bubble":"#3a3f48","in_bubble":"#202226"}},"values":{"glass_enabled":true,"glass_panels":false,"amoled_black":false,"blur_radius":3,"glass_tint":90,"panel_tint":70,"bubble_radius":12,"remove_message_tail":true,"avatar_radius":50}})OPAL" },
	{ u"Aurora"_q, u"Teal and violet with the heaviest frost."_q, R"OPAL({"opal_theme":1,"name":"Aurora","colors":{"day":{"accent":"#19b5a5","out_bubble":"#d6f5f1","in_bubble":"#ffffff"},"night":{"accent":"#19b5a5","out_bubble":"#155e57","in_bubble":"#1b2226","glass":"#3b2f6b"}},"values":{"glass_enabled":true,"glass_panels":true,"amoled_black":false,"blur_radius":14,"glass_tint":45,"panel_tint":25,"bubble_radius":20,"remove_message_tail":false,"avatar_radius":50}})OPAL" },
};

[[nodiscard]] QString RawUrl(const QString &path) {
	return u"https://raw.githubusercontent.com/%1/main/themes/%2"_q
		.arg(QString::fromLatin1(kUpdateRepository), path);
}

[[nodiscard]] QNetworkAccessManager *Manager() {
	static const auto result = new QNetworkAccessManager(
		QCoreApplication::instance());
	return result;
}

[[nodiscard]] QNetworkRequest Request(const QString &url) {
	auto result = QNetworkRequest(QUrl(url));
	result.setHeader(QNetworkRequest::UserAgentHeader, u"Opal-Desktop"_q);
	result.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	return result;
}

[[nodiscard]] std::vector<QColor> Swatches(const QByteArray &json) {
	const auto object = QJsonDocument::fromJson(json).object();
	const auto colors = object.value(u"colors"_q).toObject();
	const auto night = colors.value(u"night"_q).toObject();
	const auto day = colors.value(u"day"_q).toObject();
	auto result = std::vector<QColor>();
	const auto add = [&](const QJsonObject &slots, const QString &key) {
		const auto color = QColor(slots.value(key).toString());
		if (color.isValid()) {
			result.push_back(color);
		}
	};
	add(day, u"accent"_q);
	add(day, u"out_bubble"_q);
	add(night, u"out_bubble"_q);
	add(night, u"in_bubble"_q);
	return result;
}

class ThemeRow final : public Ui::RippleButton {
public:
	ThemeRow(QWidget *parent, Theme theme)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _theme(std::move(theme))
	, _swatches(Swatches(_theme.json)) {
		resize(
			width(),
			st::defaultPeerListItem.height + st::normalFont->height);
	}

	[[nodiscard]] const Theme &theme() const {
		return _theme;
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.fillRect(rect(), (isOver() || isDown())
			? st::windowBgOver
			: st::windowBg);
		paintRipple(p, 0, 0);

		const auto left = st::boxRowPadding.left();
		const auto size = st::defaultPeerListItem.photoSize;
		const auto top = (height() - size) / 2;
		{
			// Overlapping circles: accent, then the bubbles.
			auto hq = PainterHighQualityEnabler(p);
			const auto count = int(_swatches.size());
			const auto small = size * 2 / 3;
			p.setPen(QPen(st::windowBg, st::lineWidth * 2));
			if (count > 0) {
				p.setBrush(_swatches[0]);
				p.drawEllipse(left, top, size, size);
			}
			for (auto i = 1; i < count && i < 4; ++i) {
				p.setBrush(_swatches[i]);
				const auto x = left + size - small / 2 + (i - 1) * (small / 2);
				p.drawEllipse(x, top + size - small, small, small);
			}
		}
		const auto textLeft = left + size * 2 + st::boxRowPadding.left() / 2;
		const auto available = width() - textLeft - st::boxRowPadding.right();
		p.setFont(st::semiboldFont);
		p.setPen(st::windowFg);
		const auto lines = DescriptionLines(available);
		const auto textHeight = st::semiboldFont->height
			+ int(lines.size()) * st::normalFont->height;
		const auto nameTop = (height() - textHeight) / 2;
		p.drawText(
			textLeft,
			nameTop + st::semiboldFont->ascent,
			st::semiboldFont->elided(
				_theme.author.isEmpty()
					? _theme.name
					: (_theme.name + u" \u00B7 "_q + _theme.author),
				available));
		p.setFont(st::normalFont);
		p.setPen(st::windowSubTextFg);
		auto lineTop = nameTop + st::semiboldFont->height;
		for (const auto &line : lines) {
			p.drawText(textLeft, lineTop + st::normalFont->ascent, line);
			lineTop += st::normalFont->height;
		}
	}

private:
	// The description in at most two lines, the second elided.
	[[nodiscard]] QStringList DescriptionLines(int available) const {
		const auto &font = st::normalFont;
		const auto words = _theme.description.split(' ', Qt::SkipEmptyParts);
		auto first = QString();
		auto i = 0;
		for (; i != words.size(); ++i) {
			const auto next = first.isEmpty()
				? words[i]
				: (first + ' ' + words[i]);
			if (!first.isEmpty() && font->width(next) > available) {
				break;
			}
			first = next;
		}
		auto result = QStringList{ font->elided(first, available) };
		if (i != words.size()) {
			result.push_back(font->elided(
				QStringList(words.mid(i)).join(' '),
				available));
		}
		return result;
	}

	const Theme _theme;
	const std::vector<QColor> _swatches;

};

// A tiny chat drawn with the live palette: a date pill, an incoming and an
// outgoing bubble. It repaints whenever the palette changes.
void AddMockChat(not_null<Ui::GenericBox*> box) {
	const auto widget = box->addRow(
		object_ptr<Ui::RpWidget>(box),
		st::boxRowPadding + QMargins(0, 8, 0, 8));
	const auto height = style::ConvertScale(150);
	widget->resize(widget->width(), height);
	style::PaletteChanged() | rpl::on_next([=] {
		widget->update();
	}, widget->lifetime());
	widget->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(widget);
		auto hq = PainterHighQualityEnabler(p);
		const auto width = widget->width();
		const auto radius = style::ConvertScale(12);
		const auto pad = style::ConvertScale(10);
		p.setPen(Qt::NoPen);
		p.setBrush(st::windowBgOver);
		p.drawRoundedRect(QRect(0, 0, width, height), radius, radius);

		const auto &font = st::normalFont;
		const auto bubble = [&](
				QString text,
				QString time,
				int top,
				bool out) {
			const auto timeWidth = font->width(time) + pad;
			const auto textWidth = std::min(
				font->width(text),
				width * 2 / 3 - timeWidth - pad * 2);
			const auto w = textWidth + timeWidth + pad * 2;
			const auto h = font->height + pad * 2 - pad / 2;
			const auto left = out ? (width - pad - w) : pad;
			p.setPen(Qt::NoPen);
			p.setBrush(out ? st::msgOutBg : st::msgInBg);
			p.drawRoundedRect(QRect(left, top, w, h), radius, radius);
			p.setFont(font);
			p.setPen(out ? st::historyTextOutFg : st::historyTextInFg);
			p.drawText(
				left + pad,
				top + pad - pad / 4 + font->ascent,
				font->elided(text, textWidth));
			p.setPen(out ? st::msgOutDateFg : st::msgInDateFg);
			p.drawText(
				left + pad + textWidth + pad,
				top + pad - pad / 4 + font->ascent,
				time);
		};
		const auto pill = Opal::Tr(u"Today"_q);
		const auto pillWidth = font->width(pill) + pad * 2;
		const auto pillHeight = font->height + pad / 2;
		p.setBrush(st::msgServiceBg);
		p.drawRoundedRect(
			QRect((width - pillWidth) / 2, pad, pillWidth, pillHeight),
			pillHeight / 2.,
			pillHeight / 2.);
		p.setPen(st::msgServiceFg);
		p.setFont(font);
		p.drawText(
			(width - pillWidth) / 2 + pad,
			pad + pad / 4 + font->ascent,
			pill);
		const auto step = font->height + pad * 2;
		bubble(Opal::Tr(u"Did you try the new theme?"_q), u"21:04"_q,
			pad * 2 + pillHeight, false);
		bubble(Opal::Tr(u"Trying it right now, looks great"_q), u"21:05"_q,
			pad * 2 + pillHeight + step, true);
	}, widget->lifetime());
}

// Applies the theme for real, so the whole window behind the box is the
// preview. Keep leaves it on; Cancel, Escape or closing the box put the
// look from before the preview back.
void ShowThemePreview(
		not_null<Window::SessionController*> controller,
		std::shared_ptr<QByteArray> previous,
		Theme theme) {
	const auto before = ExportTheme();
	if (!ImportTheme(theme.json)) {
		controller->showToast(Opal::Tr(u"This theme could not be read."_q));
		return;
	}
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		const auto kept = box->lifetime().make_state<bool>(false);
		box->setTitle(rpl::single(Opal::Tr(u"Preview: %1"_q).arg(theme.name)));
		box->setWidth(st::boxWideWidth);
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(theme.description.isEmpty()
				? Opal::Tr(u"The whole window shows this theme now."_q)
				: theme.description),
			st::boxDividerLabel));
		AddMockChat(box);
		box->addButton(rpl::single(Opal::Tr(u"Keep it"_q)), [=] {
			*kept = true;
			if (previous->isEmpty()) {
				*previous = before;
			}
			box->closeBox();
			controller->showToast(Opal::Tr(u"%1 applied. Restore previous brings "
				"your old look back."_q).arg(theme.name));
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
		box->boxClosing() | rpl::on_next([=] {
			if (!*kept) {
				ImportTheme(before);
			}
		}, box->lifetime());
	}));
}

void AddThemeRow(
		not_null<Ui::VerticalLayout*> list,
		not_null<Window::SessionController*> controller,
		std::shared_ptr<QByteArray> previous,
		Theme theme) {
	const auto row = list->add(object_ptr<ThemeRow>(list, std::move(theme)));
	row->setClickedCallback([=] {
		ShowThemePreview(controller, previous, row->theme());
	});
}

void LoadOnline(
		not_null<Ui::GenericBox*> box,
		not_null<Ui::VerticalLayout*> list,
		not_null<Ui::FlatLabel*> status,
		not_null<Window::SessionController*> controller,
		std::shared_ptr<QByteArray> previous) {
	const auto reply = Manager()->get(Request(RawUrl(u"index.json"_q)));
	QObject::connect(box.get(), &QObject::destroyed, reply, [=] {
		reply->abort();
	});
	QObject::connect(reply, &QNetworkReply::finished, box.get(), [=] {
		reply->deleteLater();
		const auto failed = [=] {
			status->setText(Opal::Tr(u"The online gallery could not be reached. "
				"It lists themes from the Opal repository once that is "
				"public; the built-in ones above work offline."_q));
		};
		if (reply->error() != QNetworkReply::NoError) {
			failed();
			return;
		}
		const auto index = QJsonDocument::fromJson(reply->readAll());
		const auto themes = index.object().value(u"themes"_q).toArray();
		if (themes.isEmpty()) {
			failed();
			return;
		}
		status->setText(Opal::Tr(u"Shared by Opal users. Click one to apply it."_q));
		for (const auto &value : themes) {
			const auto entry = value.toObject();
			const auto file = entry.value(u"file"_q).toString();
			if (file.isEmpty()
				|| file.contains('/')
				|| file.contains('\\')
				|| !file.endsWith(u".opaltheme"_q)) {
				continue;
			}
			const auto name = entry.value(u"name"_q).toString();
			const auto author = entry.value(u"author"_q).toString();
			const auto description = entry.value(
				u"description"_q).toString();
			const auto themeReply = Manager()->get(Request(RawUrl(file)));
			QObject::connect(
				themeReply,
				&QNetworkReply::finished,
				box.get(),
				[=] {
					themeReply->deleteLater();
					if (themeReply->error() != QNetworkReply::NoError) {
						return;
					}
					const auto json = themeReply->readAll();
					if (json.size() > 64 * 1024) {
						return;
					}
					AddThemeRow(list, controller, previous, {
						.name = name,
						.description = description,
						.json = json,
						.author = author,
					});
					list->resizeToWidth(st::boxWideWidth);
				});
		}
	});
}

} // namespace

void ShowThemeStoreBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Theme store"_q)));
		box->setWidth(st::boxWideWidth);
		box->setNoContentMargin(true);
		const auto previous = std::make_shared<QByteArray>();
		const auto content = box->verticalLayout();

		Ui::AddSkip(content);
		Ui::AddSubsectionTitle(content, rpl::single(Opal::Tr(u"Built in"_q)));
		const auto builtIn = content->add(
			object_ptr<Ui::VerticalLayout>(content));
		for (const auto &theme : kBuiltIn) {
			AddThemeRow(builtIn, controller, previous, {
				.name = theme.name,
				.description = Opal::Tr(theme.description),
				.json = QByteArray(theme.json),
			});
		}

		Ui::AddSkip(content);
		Ui::AddSubsectionTitle(content, rpl::single(Opal::Tr(u"Online"_q)));
		const auto status = content->add(
			object_ptr<Ui::FlatLabel>(
				content,
				rpl::single(Opal::Tr(u"Loading shared themes\u2026"_q)),
				st::boxDividerLabel),
			st::boxRowPadding + QMargins(0, 4, 0, 8));
		const auto online = content->add(
			object_ptr<Ui::VerticalLayout>(content));
		LoadOnline(box, online, status, controller, previous);

		box->addLeftButton(rpl::single(Opal::Tr(u"Restore previous"_q)), [=] {
			if (previous->isEmpty()) {
				controller->showToast(Opal::Tr(u"Nothing to restore yet."_q));
			} else if (ImportTheme(*previous)) {
				previous->clear();
				controller->showToast(Opal::Tr(u"Your previous look is back."_q));
			}
		});
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

} // namespace Opal
