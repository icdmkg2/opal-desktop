/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_snow.h"

#include "base/timer.h"
#include "opal/opal_settings.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"

#include <random>

namespace Opal {
namespace {

constexpr auto kFlakes = 70;
constexpr auto kInterval = crl::time(33);

struct Flake {
	float64 x = 0.;
	float64 y = 0.;
	float64 speed = 0.;
	float64 drift = 0.;
	float64 phase = 0.;
	float64 size = 0.;
	float64 opacity = 0.;
};

class Snow final : public Ui::RpWidget {
public:
	explicit Snow(not_null<Ui::RpWidget*> parent);

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	void setRunning(bool running);
	void tick();
	void reset(Flake &flake, bool anywhere);
	[[nodiscard]] QRect flakeRect(const Flake &flake) const;
	[[nodiscard]] float64 random(float64 from, float64 till);

	std::vector<Flake> _flakes;
	std::mt19937 _engine{ std::random_device()() };
	base::Timer _timer;
	crl::time _last = 0;

};

Snow::Snow(not_null<Ui::RpWidget*> parent)
: RpWidget(parent)
, _timer([=] { tick(); }) {
	setAttribute(Qt::WA_TransparentForMouseEvents);
	parent->sizeValue() | rpl::on_next([=](QSize size) {
		const auto previous = this->size();
		setGeometry(QRect(QPoint(), size));
		if (size.isEmpty() || previous == size) {
			return;
		}
		if (previous.isEmpty()) {
			for (auto &flake : _flakes) {
				reset(flake, true);
			}
		} else {
			const auto scaleX = float64(size.width()) / previous.width();
			const auto scaleY = float64(size.height()) / previous.height();
			for (auto &flake : _flakes) {
				flake.x *= scaleX;
				flake.y *= scaleY;
			}
		}
		update();
	}, lifetime());
	EnabledValue(Option::SnowEffect) | rpl::on_next([=](bool on) {
		setRunning(on);
	}, lifetime());
}

float64 Snow::random(float64 from, float64 till) {
	return std::uniform_real_distribution<float64>(from, till)(_engine);
}

void Snow::reset(Flake &flake, bool anywhere) {
	const auto w = std::max(width(), 1);
	const auto h = std::max(height(), 1);
	flake.size = random(1.5, 4.5);
	flake.x = random(0., w);
	flake.y = anywhere ? random(0., h) : -flake.size * 2;
	flake.speed = 18. + flake.size * random(6., 12.);
	flake.drift = random(8., 24.);
	flake.phase = random(0., 6.28);
	flake.opacity = random(0.35, 0.85);
}

QRect Snow::flakeRect(const Flake &flake) const {
	const auto r = int(std::ceil(flake.size)) + 1;
	return QRect(int(flake.x) - r, int(flake.y) - r, 2 * r + 1, 2 * r + 1);
}

void Snow::setRunning(bool running) {
	if (running) {
		_flakes.resize(kFlakes);
		for (auto &flake : _flakes) {
			reset(flake, true);
		}
		_last = crl::now();
		show();
		raise();
		_timer.callEach(kInterval);
	} else {
		_timer.cancel();
		_flakes.clear();
		hide();
	}
}

void Snow::tick() {
	const auto window = this->window();
	if (!window->isVisible() || window->isMinimized()) {
		_last = crl::now();
		return;
	}
	const auto parent = parentWidget();
	if (!parent->children().isEmpty() && parent->children().back() != this) {
		raise();
	}
	const auto now = crl::now();
	const auto dt = std::min(now - _last, crl::time(100)) / 1000.;
	_last = now;
	auto dirty = QRegion();
	for (auto &flake : _flakes) {
		dirty += flakeRect(flake);
		flake.phase += dt * 1.5;
		flake.y += flake.speed * dt;
		flake.x += std::sin(flake.phase) * flake.drift * dt;
		if (flake.y - flake.size > height()) {
			reset(flake, false);
		}
		dirty += flakeRect(flake);
	}
	update(dirty);
}

void Snow::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(255, 255, 255));
	const auto clip = e->rect();
	for (const auto &flake : _flakes) {
		if (!clip.intersects(flakeRect(flake))) {
			continue;
		}
		p.setOpacity(flake.opacity);
		p.drawEllipse(
			QPointF(flake.x, flake.y),
			flake.size,
			flake.size);
	}
}

} // namespace

void InstallSnow(not_null<Ui::RpWidget*> parent) {
	Ui::CreateChild<Snow>(parent.get());
}

} // namespace Opal
