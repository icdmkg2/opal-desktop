/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_chat_color.h"

#include "data/data_peer.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "opal/opal_colors.h"
#include "opal/opal_data.h"
#include "opal/opal_lang.h"
#include "ui/chat/chat_theme.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/style/style_core_palette.h"
#include "ui/widgets/color_editor.h"
#include "ui/widgets/labels.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace Opal {
namespace {

const auto kKey = u"chat_colors"_q;
constexpr auto kSampleSize = 30;
constexpr auto kSampleSkip = 12;

struct Chat {
	QString user;
	QString peer;
};

[[nodiscard]] Chat ChatOf(not_null<const PeerData*> peer) {
	return {
		.user = QString::number(peer->session().userId().bare),
		.peer = QString::number(SerializePeerId(peer->id)),
	};
}

[[nodiscard]] bool Same(const QJsonObject &object, const Chat &chat) {
	return (object.value(u"u"_q).toString() == chat.user)
		&& (object.value(u"p"_q).toString() == chat.peer);
}

// Shares the background of the theme it is made from and follows it.
struct Colored {
	std::shared_ptr<Ui::ChatTheme> base;
	Ui::ChatTheme theme;
	qint64 prepared = 0;
	qint64 gradient = 0;
	std::optional<QColor> fill;
	rpl::lifetime lifetime;
};

void FollowBackground(not_null<Colored*> colored, bool force) {
	const auto &background = colored->base->background();
	const auto prepared = background.prepared.cacheKey();
	const auto gradient = background.gradientForFill.cacheKey();
	if (!force
		&& (colored->prepared == prepared)
		&& (colored->gradient == gradient)
		&& (colored->fill == background.colorForFill)) {
		return;
	}
	colored->prepared = prepared;
	colored->gradient = gradient;
	colored->fill = background.colorForFill;
	colored->theme.setBackground(Ui::ChatThemeBackground(background));
}

struct CacheEntry {
	std::weak_ptr<Ui::ChatTheme> base;
	std::weak_ptr<Ui::ChatTheme> result;
	QRgb color = 0;
	int version = 0;
};

// Every part of a chat section must get the same theme object.
[[nodiscard]] std::shared_ptr<Ui::ChatTheme> Derive(
		const std::shared_ptr<Ui::ChatTheme> &base,
		QColor color) {
	static auto Cache = std::vector<CacheEntry>();
	const auto version = style::PaletteVersion();
	Cache.erase(ranges::remove_if(Cache, [&](const CacheEntry &entry) {
		return (entry.version != version)
			|| entry.base.expired()
			|| entry.result.expired();
	}), end(Cache));
	for (const auto &entry : Cache) {
		if (entry.color == color.rgb() && entry.base.lock() == base) {
			if (auto result = entry.result.lock()) {
				return result;
			}
		}
	}

	auto palette = std::make_unique<style::palette>();
	*palette = base->palette()
		? *base->palette()
		: *style::main_palette::get();
	palette->finalize(); // An assigned palette can't be read before that.
	ApplyOutgoingBubbleColor(*palette, color);

	const auto colored = std::make_shared<Colored>();
	colored->base = base;
	colored->theme.setPalette(std::move(palette));
	FollowBackground(colored.get(), true);
	base->repaintBackgroundRequests(
	) | rpl::on_next([raw = colored.get()] {
		FollowBackground(raw, false);
	}, colored->lifetime);

	auto result = std::shared_ptr<Ui::ChatTheme>(colored, &colored->theme);
	Cache.push_back({
		.base = base,
		.result = result,
		.color = color.rgb(),
		.version = version,
	});
	return result;
}

void ShowCustomColorBox(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		const auto editor = box->addRow(object_ptr<ColorEditor>(
			box,
			ColorEditor::Mode::HSL,
			ChatColor(peer).value_or(EffectiveColor(ColorSlot::OutBubble))));
		const auto save = [=] {
			SetChatColor(peer, editor->color());
			box->closeBox();
		};
		editor->submitRequests() | rpl::on_next(save, editor->lifetime());
		box->setFocusCallback([=] { editor->setInnerFocus(); });
		box->setTitle(rpl::single(Opal::Tr(u"Chat color"_q)));
		box->setWidth(editor->width());
		box->addButton(tr::lng_settings_save(), save);
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

} // namespace

std::optional<QColor> ChatColor(not_null<const PeerData*> peer) {
	const auto chat = ChatOf(peer);
	for (const auto &value : StoredValue(kKey).toArray()) {
		const auto object = value.toObject();
		if (Same(object, chat)) {
			const auto color = QColor(object.value(u"c"_q).toString());
			return color.isValid() ? std::make_optional(color) : std::nullopt;
		}
	}
	return std::nullopt;
}

void SetChatColor(
		not_null<const PeerData*> peer,
		std::optional<QColor> color) {
	const auto chat = ChatOf(peer);
	auto array = QJsonArray();
	for (const auto &value : StoredValue(kKey).toArray()) {
		if (!Same(value.toObject(), chat)) {
			array.push_back(value);
		}
	}
	if (color) {
		array.push_back(QJsonObject{
			{ u"u"_q, chat.user },
			{ u"p"_q, chat.peer },
			{ u"c"_q, color->name(QColor::HexRgb) },
		});
	}
	SetStoredValue(kKey, array);
}

rpl::producer<std::shared_ptr<Ui::ChatTheme>> ChatColoredTheme(
		not_null<PeerData*> peer,
		rpl::producer<std::shared_ptr<Ui::ChatTheme>> theme) {
	return rpl::combine(
		std::move(theme),
		rpl::single(rpl::empty) | rpl::then(rpl::merge(
			StoredChanges(kKey),
			style::PaletteChanged()))
	) | rpl::map([=](
			const std::shared_ptr<Ui::ChatTheme> &base,
			rpl::empty_value) {
		const auto color = ChatColor(peer);
		return (base && color) ? Derive(base, *color) : base;
	}) | rpl::distinct_until_changed();
}

object_ptr<Ui::RpWidget> MakeColorSamples(
		QWidget *parent,
		std::vector<QColor> colors,
		rpl::producer<int> selected,
		Fn<void(int)> chosen) {
	auto result = object_ptr<Ui::RpWidget>(parent);
	const auto raw = result.data();
	const auto count = int(colors.size());
	const auto current = raw->lifetime().make_state<rpl::variable<int>>(
		std::move(selected));
	const auto columns = [=] {
		return std::max(
			(raw->width() + kSampleSkip) / (kSampleSize + kSampleSkip),
			1);
	};
	const auto rect = [=](int index) {
		const auto step = kSampleSize + kSampleSkip;
		return QRect(
			(index % columns()) * step,
			(index / columns()) * step,
			kSampleSize,
			kSampleSize);
	};
	raw->setCursor(style::cur_pointer);
	raw->widthValue() | rpl::on_next([=](int width) {
		const auto rows = (count + columns() - 1) / columns();
		raw->resize(
			width,
			rows * (kSampleSize + kSampleSkip) - kSampleSkip);
	}, raw->lifetime());
	raw->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(raw);
		auto hq = PainterHighQualityEnabler(p);
		for (auto i = 0; i != count; ++i) {
			const auto r = QRectF(rect(i));
			if (i == current->current()) {
				p.setPen(QPen(colors[i], 2.));
				p.setBrush(Qt::NoBrush);
				p.drawEllipse(r.marginsRemoved({ 1., 1., 1., 1. }));
				p.setPen(Qt::NoPen);
				p.setBrush(colors[i]);
				p.drawEllipse(r.marginsRemoved({ 5., 5., 5., 5. }));
			} else {
				p.setPen(Qt::NoPen);
				p.setBrush(colors[i]);
				p.drawEllipse(r);
			}
		}
	}, raw->lifetime());
	raw->events(
	) | rpl::filter([](not_null<QEvent*> e) {
		return (e->type() == QEvent::MouseButtonRelease);
	}) | rpl::on_next([=](not_null<QEvent*> e) {
		const auto position = static_cast<QMouseEvent*>(e.get())->pos();
		for (auto i = 0; i != count; ++i) {
			if (rect(i).marginsAdded({ 4, 4, 4, 4 }).contains(position)) {
				chosen(i);
				return;
			}
		}
	}, raw->lifetime());
	current->changes() | rpl::on_next([=] {
		raw->update();
	}, raw->lifetime());
	return result;
}

void ShowChatColorBox(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Chat color"_q)));
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(Opal::Tr(u"The color of your bubbles in this chat. "
				"Only you see it."_q)),
			st::boxLabel));

		auto colors = std::vector<QColor>();
		for (const auto &preset : AccentPresets()) {
			colors.push_back(preset.accent);
		}
		auto selected = rpl::single(
			rpl::empty
		) | rpl::then(StoredChanges(kKey)) | rpl::map([=] {
			const auto color = ChatColor(peer);
			const auto i = color
				? ranges::find(colors, color->rgb(), &QColor::rgb)
				: end(colors);
			return (i != end(colors)) ? int(i - begin(colors)) : -1;
		});
		box->addRow(
			MakeColorSamples(box, colors, std::move(selected), [=](int i) {
				SetChatColor(peer, colors[i]);
			}),
			st::boxRowPadding + QMargins(0, 16, 0, 8));

		box->addButton(tr::lng_box_done(), [=] { box->closeBox(); });
		box->addButton(rpl::single(Opal::Tr(u"Custom"_q)), [=] {
			box->closeBox();
			ShowCustomColorBox(controller, peer);
		});
		if (ChatColor(peer)) {
			box->addLeftButton(
				rpl::single(Opal::Tr(u"Use theme color"_q)),
				[=] {
					SetChatColor(peer, std::nullopt);
					box->closeBox();
				});
		}
	}));
}

} // namespace Opal
