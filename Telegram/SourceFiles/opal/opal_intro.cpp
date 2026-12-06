/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_intro.h"

#include "base/event_filter.h"
#include "lottie/lottie_icon.h"
#include "opal/opal_icons.h"
#include "ui/abstract_button.h"
#include "ui/effects/animations.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/style/style_core.h"
#include "ui/widgets/fields/masked_input_field.h"
#include "styles/style_intro.h"
#include "styles/style_widgets.h"

#include <QtGui/QPainterPath>
#include <QtGui/QRadialGradient>

namespace Opal {
namespace {

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] style::font Font(int size, bool semibold) {
	const auto &base = semibold ? st::semiboldFont : st::normalFont;
	return style::font(S(size), base->flags(), base->family());
}

[[nodiscard]] QColor WithAlpha(QColor color, float64 alpha) {
	color.setAlphaF(color.alphaF() * alpha);
	return color;
}

// Room above the field for the label in the top border.
[[nodiscard]] int LabelSkip() {
	return S(8);
}

class FieldFrame final : public Ui::RpWidget {
public:
	FieldFrame(QWidget *parent, QString label);

	void setFocused(bool focused);
	void setHovered(bool hovered);

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	const QString _label;
	bool _focused = false;
	bool _hovered = false;
	Ui::Animations::Simple _focus;

};

FieldFrame::FieldFrame(QWidget *parent, QString label)
: RpWidget(parent)
, _label(std::move(label)) {
	setAttribute(Qt::WA_TransparentForMouseEvents);
	style::PaletteChanged() | rpl::on_next([=] {
		update();
	}, lifetime());
}

void FieldFrame::setFocused(bool focused) {
	if (_focused == focused) {
		return;
	}
	_focused = focused;
	_focus.start(
		[=] { update(); },
		focused ? 0. : 1.,
		focused ? 1. : 0.,
		st::defaultInputField.duration);
}

void FieldFrame::setHovered(bool hovered) {
	if (_hovered != hovered) {
		_hovered = hovered;
		update();
	}
}

void FieldFrame::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	PainterHighQualityEnabler hq(p);

	const auto focus = _focus.value(_focused ? 1. : 0.);
	const auto accent = st::activeLineFg->c;
	const auto dim = WithAlpha(
		st::windowSubTextFg->c,
		_hovered ? 0.65 : 0.38);
	const auto line = st::lineWidth * (1. + focus);
	const auto radius = S(12);
	const auto box = QRectF(
		0,
		LabelSkip(),
		width(),
		height() - LabelSkip()).marginsRemoved(
			{ line / 2., line / 2., line / 2., line / 2. });

	// A faint fill that brightens a little with focus.
	auto fill = st::windowBgOver->c;
	fill.setAlphaF(0.35 * (1. - focus));
	p.setPen(Qt::NoPen);
	p.setBrush(fill);
	p.drawRoundedRect(box, radius, radius);

	const auto font = Font(12, true);
	const auto labelLeft = S(14);
	const auto labelWidth = _label.isEmpty() ? 0 : font->width(_label);
	if (labelWidth) {
		// Leave a gap in the top border for the label.
		auto clip = QRegion(rect());
		clip -= QRect(
			labelLeft - S(5),
			0,
			labelWidth + S(10),
			LabelSkip() * 2);
		p.setClipRegion(clip);
	}
	p.setBrush(Qt::NoBrush);
	auto pen = QPen(anim::color(dim, accent, focus));
	pen.setWidthF(line);
	p.setPen(pen);
	p.drawRoundedRect(box, radius, radius);
	p.setClipping(false);

	if (labelWidth) {
		p.setFont(font);
		p.setPen(anim::color(st::windowSubTextFg->c, accent, focus));
		p.drawText(
			labelLeft,
			LabelSkip() - font->height / 2 + font->ascent,
			_label);
	}
}

class Eye final : public Ui::AbstractButton {
public:
	explicit Eye(QWidget *parent);

	void setShown(bool shown);

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	bool _shown = false;

};

Eye::Eye(QWidget *parent) : AbstractButton(parent) {
	setFocusPolicy(Qt::NoFocus);
	setCursor(style::cur_pointer);
}

void Eye::setShown(bool shown) {
	_shown = shown;
	update();
}

void Eye::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	PainterHighQualityEnabler hq(p);

	const auto color = isOver() ? st::windowFg->c : st::windowSubTextFg->c;
	auto pen = QPen(color, S(3) / 2.);
	pen.setCapStyle(Qt::RoundCap);
	pen.setJoinStyle(Qt::RoundJoin);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);

	const auto center = QPointF(rect().center()) + QPointF(.5, .5);
	const auto w = S(20) / 2.;
	const auto h = S(13) / 2.;
	auto path = QPainterPath();
	path.moveTo(center.x() - w, center.y());
	path.quadTo(
		center.x(), center.y() - h * 2,
		center.x() + w, center.y());
	path.quadTo(
		center.x(), center.y() + h * 2,
		center.x() - w, center.y());
	p.drawPath(path);
	p.drawEllipse(center, S(3), S(3));
	if (_shown) {
		// Crossed out while the password is in plain text.
		p.drawLine(
			QPointF(center.x() - w + S(2), center.y() + h + S(2)),
			QPointF(center.x() + w - S(2), center.y() - h - S(2)));
	}
}

void PaintGlow(QPainter &p, QRectF rect, float64 strength) {
	const auto center = rect.center();
	const auto radius = rect.width() / 2.;
	auto glow = QRadialGradient(center, radius);
	const auto accent = st::activeButtonBg->c;
	glow.setColorAt(0., WithAlpha(accent, 0.38 * strength));
	glow.setColorAt(0.6, WithAlpha(accent, 0.14 * strength));
	glow.setColorAt(1., WithAlpha(accent, 0.));
	p.setPen(Qt::NoPen);
	p.setBrush(glow);
	p.drawEllipse(center, radius, radius);
}

} // namespace

void AddIntroFieldFrame(not_null<QWidget*> field, QString label) {
	const auto parent = field->parentWidget();
	const auto frame = Ui::CreateChild<FieldFrame>(parent, std::move(label));
	const auto sync = [=] {
		frame->setGeometry(
			field->geometry().marginsAdded({ 0, LabelSkip(), 0, 0 }));
		frame->stackUnder(field);
		frame->setVisible(!field->isHidden());
	};
	sync();
	frame->setFocused(field->hasFocus());
	base::install_event_filter(frame, field, [=](not_null<QEvent*> e) {
		switch (e->type()) {
		case QEvent::Move:
		case QEvent::Resize:
		case QEvent::Show:
		case QEvent::Hide: sync(); break;
		case QEvent::FocusIn: frame->setFocused(true); break;
		case QEvent::FocusOut: frame->setFocused(false); break;
		case QEvent::Enter: frame->setHovered(true); break;
		case QEvent::Leave: frame->setHovered(false); break;
		default: break;
		}
		return base::EventFilterResult::Continue;
	});
}

namespace {

// Headers are drawn for their full size and scaled down when a short
// window gives them less room. Returns the full-size rect to paint in.
QRect ScaleToHeader(QPainter &p, not_null<QWidget*> widget, int size) {
	const auto side = std::min(widget->width(), widget->height());
	if (side < size && side > 0) {
		const auto k = side / float64(size);
		p.translate(widget->width() / 2., widget->height() / 2.);
		p.scale(k, k);
		p.translate(-size / 2., -size / 2.);
		return QRect(0, 0, size, size);
	}
	return widget->rect();
}

} // namespace

object_ptr<Ui::RpWidget> CreateIntroLogo(QWidget *parent) {
	auto result = object_ptr<Ui::RpWidget>(parent);
	const auto raw = result.data();
	const auto size = st::introHeaderSize;
	raw->resize(size, size);
	struct State {
		QImage icon;
		int version = -1;
	};
	const auto state = raw->lifetime().make_state<State>();
	style::PaletteChanged() | rpl::on_next([=] {
		raw->update();
	}, raw->lifetime());
	raw->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(raw);
		PainterHighQualityEnabler hq(p);
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		const auto full = ScaleToHeader(p, raw, size);
		PaintGlow(p, QRectF(full), 1.);

		const auto side = S(76);
		const auto ratio = style::DevicePixelRatio();
		if (state->version != AppIconVersion()
			|| state->icon.width() != side * ratio) {
			state->version = AppIconVersion();
			state->icon = AppIconImage(false).scaled(
				QSize(side, side) * ratio,
				Qt::IgnoreAspectRatio,
				Qt::SmoothTransformation);
			state->icon.setDevicePixelRatio(ratio);
		}
		const auto target = QRect(
			(full.width() - side) / 2,
			(full.height() - side) / 2,
			side,
			side);
		// A soft shadow under the icon.
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(0, 0, 0, 40));
		p.drawRoundedRect(
			QRectF(target).translated(0, S(4)).marginsRemoved(
				{ 4., 4., 4., 4. }),
			side * 0.24,
			side * 0.24);
		p.drawImage(target, state->icon);
	}, raw->lifetime());
	return result;
}

IntroMonkey CreateIntroMonkey(QWidget *parent) {
	auto widget = object_ptr<Ui::RpWidget>(parent);
	const auto raw = widget.data();
	const auto size = st::introHeaderSize;
	raw->resize(size, size);

	const auto sticker = S(100);
	const auto icon = raw->lifetime().make_state<
		std::unique_ptr<Lottie::Icon>>(Lottie::MakeIcon({
			.name = u"cloud_password/password_input"_q,
			.sizeOverride = QSize(sticker, sticker),
			.limitFps = true,
		}));
	const auto repaint = [=] { raw->update(); };

	raw->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(raw);
		PainterHighQualityEnabler hq(p);
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		const auto full = ScaleToHeader(p, raw, size);
		PaintGlow(p, QRectF(full), 0.8);
		if (*icon) {
			(*icon)->paintInCenter(p, full);
		}
	}, raw->lifetime());

	auto update = [=](bool typing, bool shown) {
		const auto animation = icon->get();
		if (!animation || !animation->valid()) {
			return;
		}
		const auto count = animation->framesCount();
		// Hands go up by about 40% and stay till 60%. The monkey covers
		// its eyes while the password is readable, so it doesn't look.
		const auto to = shown ? (count / 2 - 1) : 0;
		const auto from = animation->frameIndex();
		if (from != to) {
			animation->animate(repaint, from, to);
		}
	};
	return { .widget = std::move(widget), .update = std::move(update) };
}

void AddPasswordEye(
		not_null<Ui::MaskedInputField*> field,
		Fn<void(bool shown)> changed) {
	const auto eye = Ui::CreateChild<Eye>(field->parentWidget());
	const auto shown = eye->lifetime().make_state<bool>(false);
	field->geometryValue() | rpl::on_next([=](QRect geometry) {
		const auto size = S(40);
		eye->setGeometry(
			geometry.x() + geometry.width() - size - S(6),
			geometry.y() + (geometry.height() - size) / 2,
			size,
			size);
		eye->raise();
	}, eye->lifetime());
	field->shownValue() | rpl::on_next([=](bool visible) {
		eye->setVisible(visible);
	}, eye->lifetime());
	eye->setClickedCallback([=] {
		*shown = !*shown;
		eye->setShown(*shown);
		field->setEchoMode(*shown ? QLineEdit::Normal : QLineEdit::Password);
		field->setFocus();
		if (changed) {
			changed(*shown);
		}
	});
}

} // namespace Opal
