/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_cloud.h"
#include "opal/opal_lang.h"

#include "base/timer.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "core/click_handler_types.h"
#include "lang/lang_keys.h"
#include "opal/opal_backup.h"
#include "opal/opal_colors.h"
#include "opal/opal_data.h"
#include "opal/opal_vault.h"
#include "opal/opal_version.h"
#include "settings/settings_common.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/text/format_values.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/wrap/slide_wrap.h"
#include "window/themes/window_theme.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

#include <QtCore/QDateTime>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSysInfo>
#include <QtCore/QUrlQuery>
#include <QtGui/QDesktopServices>
#include <QtGui/QLinearGradient>
#include <QtGui/QPainter>
#include <QtGui/QRadialGradient>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

namespace Opal {
namespace {

constexpr auto kPollPeriod = crl::time(2000);
constexpr auto kPollTimeout = 10 * 60 * crl::time(1000);
constexpr auto kMaxEnvelope = 5 * 1024 * 1024;

const auto kSessionKey = u"cloud_session"_q;
const auto kUserKey = u"cloud_user"_q;
const auto kPromptOffKey = u"cloud_prompt_off"_q;
const auto kAnnounceSeenKey = u"announce_seen"_q;
const auto kAnnounceListKey = u"announce_list"_q;

const auto kAutoOnKey = u"cloud_auto_on"_q;
const auto kAutoEveryKey = u"cloud_auto_every"_q; // Hours.
const auto kAutoVaultKey = u"cloud_auto_vault"_q;
const auto kAutoSecretKey = u"cloud_auto_secret"_q;
const auto kAutoLastKey = u"cloud_auto_last"_q;
const auto kAutoStatusKey = u"cloud_auto_status"_q;
constexpr auto kAutoFirstDelay = crl::time(20000);
constexpr auto kAutoCheckPeriod = 30 * 60 * crl::time(1000);

constexpr auto kPromptDelay = crl::time(2500);
constexpr auto kAnnounceFirstDelay = crl::time(6000);
constexpr auto kAnnouncePeriod = 4 * 60 * 60 * crl::time(1000);
constexpr auto kAnnounceKeep = 20;
constexpr auto kMaxTitle = 200;
constexpr auto kMaxBody = 5000;

// "Opal/1.2 (Windows 11)", as the server's session list shows it.
[[nodiscard]] QString UserAgent() {
	auto system = QSysInfo::productType();
	if (!system.isEmpty()) {
		system[0] = system[0].toUpper();
	}
	const auto version = QSysInfo::productVersion();
	return u"Opal/%1 (%2%3)"_q.arg(
		QString::fromLatin1(OpalVersionStr),
		system.isEmpty() ? Opal::Tr(u"Unknown"_q) : system,
		version.isEmpty() ? QString() : (u" "_q + version));
}

[[nodiscard]] QString BaseUrl() {
	return u"https://opal.orreinis.me"_q;
}

[[nodiscard]] QUrl ApiUrl(const QString &path) {
	return QUrl(BaseUrl() + u"/api"_q + path);
}

[[nodiscard]] QNetworkAccessManager *Manager() {
	static const auto result = new QNetworkAccessManager(
		QCoreApplication::instance());
	return result;
}

[[nodiscard]] QString Token() {
	return StoredValue(kSessionKey).toString();
}

[[nodiscard]] QNetworkRequest Request(const QString &path) {
	auto result = QNetworkRequest(ApiUrl(path));
	result.setHeader(QNetworkRequest::UserAgentHeader, UserAgent());
	result.setHeader(
		QNetworkRequest::ContentTypeHeader,
		u"application/json"_q);
	result.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	if (const auto token = Token(); !token.isEmpty()) {
		result.setRawHeader(
			"Authorization",
			"Bearer " + token.toLatin1());
	}
	return result;
}

void DisableAutoBackup() {
	SetStoredValue(kAutoOnKey, false);
	SetStoredValue(kAutoSecretKey, QJsonValue());
	SetStoredValue(kAutoStatusKey, QJsonValue());
}

void ClearCloudSession() {
	DisableAutoBackup();
	SetStoredValue(kSessionKey, QJsonValue());
	SetStoredValue(kUserKey, QJsonValue());
}

struct Answer {
	int status = 0;
	QJsonDocument json;
	bool network = false; // Never reached the server.
};

void Finish(
		QNetworkReply *reply,
		Fn<void(Answer)> done) {
	QObject::connect(reply, &QNetworkReply::finished, [=] {
		reply->deleteLater();
		auto answer = Answer{
			.status = reply->attribute(
				QNetworkRequest::HttpStatusCodeAttribute).toInt(),
		};
		answer.network = !answer.status;
		answer.json = QJsonDocument::fromJson(reply->readAll());
		if (answer.status == 401
			&& CloudLinked()
			&& reply->request().rawHeader("Authorization")
				== "Bearer " + Token().toLatin1()) {
			ClearCloudSession();
		}
		done(std::move(answer));
	});
}

void Get(const QString &path, Fn<void(Answer)> done) {
	Finish(Manager()->get(Request(path)), std::move(done));
}

void Post(const QString &path, const QJsonObject &body, Fn<void(Answer)> done) {
	Finish(
		Manager()->post(
			Request(path),
			QJsonDocument(body).toJson(QJsonDocument::Compact)),
		std::move(done));
}

void Delete(const QString &path, Fn<void(Answer)> done) {
	Finish(Manager()->deleteResource(Request(path)), std::move(done));
}

[[nodiscard]] QString ErrorText(const Answer &answer) {
	if (answer.network) {
		return Opal::Tr(u"Could not reach opal.orreinis.me. Check your connection."_q);
	} else if (answer.status == 401) {
		return Opal::Tr(u"Your cloud session ended. Link your account again."_q);
	} else if (answer.status == 413 || answer.status == 507) {
		// "Over 5 MB" or "the server is full": the server says which.
		const auto error = answer.json.object().value(u"error"_q).toString();
		return !error.isEmpty()
			? error.left(200)
			: (answer.status == 413)
			? Opal::Tr(u"This backup is too big for the cloud (5 MB at most)."_q)
			: Opal::Tr(u"The cloud is full right now. Try again later."_q);
	} else if (answer.status == 429) {
		return Opal::Tr(u"Too many tries. Wait a minute and try again."_q);
	}
	const auto error = answer.json.object().value(u"error"_q).toString();
	return error.isEmpty()
		? Opal::Tr(u"The cloud answered with an error (%1)."_q).arg(answer.status)
		: error;
}

[[nodiscard]] QString DeviceName() {
	auto result = QSysInfo::machineHostName();
	if (result.isEmpty()) {
		result = u"PC"_q;
	}
	return result + u" (Opal "_q + QString::fromLatin1(OpalVersionStr) + ')';
}

// Waiting for the user to confirm in the bot. This outlives the box: opening
// the bot chat inside Opal closes layers, and the login must still finish.
struct LinkWait {
	base::Timer poll;
	crl::time started = 0;
	bool waiting = false;
	bool done = false;
	QPointer<Ui::FlatLabel> status;
	QPointer<Ui::GenericBox> box;
	base::weak_ptr<Window::SessionController> controller;
	std::shared_ptr<LinkWait> keep;
};

void StopLinkWait(const std::shared_ptr<LinkWait> &state) {
	state->done = true;
	state->poll.cancel();
	state->keep = nullptr;
}

void StartLinkPolling(
		std::shared_ptr<LinkWait> state,
		const QString &nonce) {
	state->keep = state;
	state->started = crl::now();
	const auto say = [=](const QString &text) {
		if (state->status) {
			state->status->setText(text);
		}
	};
	state->poll.setCallback([=] {
		if (state->done || state->waiting) {
			return;
		} else if (crl::now() - state->started > kPollTimeout) {
			say(Opal::Tr(u"The code expired. Close this and try again."_q));
			StopLinkWait(state);
			return;
		}
		state->waiting = true;
		auto query = QUrlQuery();
		query.addQueryItem(u"nonce"_q, nonce);
		Get(u"/auth/poll?"_q + query.toString(QUrl::FullyEncoded), [=](
				Answer answer) {
			state->waiting = false;
			if (state->done) {
				return;
			}
			const auto object = answer.json.object();
			const auto status = object.value(u"status"_q).toString();
			if (answer.status == 400
				|| answer.status == 404
				|| answer.status == 410
				|| (answer.status == 200 && status == u"expired"_q)) {
				// A bad or old code. (429 is the rate limit: keep polling.)
				say(Opal::Tr(u"The code expired. Close this and try again."_q));
				StopLinkWait(state);
				return;
			} else if (answer.status != 200 || status != u"ok"_q) {
				return;
			}
			const auto user = object.value(u"user"_q).toObject();
			const auto name = user.value(u"name"_q).toString();
			if (CloudLinked()) {
				StopLinkWait(state);
				return;
			}
			DisableAutoBackup();
			SetStoredValue(kSessionKey, object.value(u"token"_q).toString());
			SetStoredValue(kUserKey, name);
			if (state->box) {
				state->box->closeBox();
			}
			if (const auto strong = state->controller.get()) {
				strong->showToast(Opal::Tr(u"Opal Cloud is linked to %1."_q).arg(name));
			}
			StopLinkWait(state);
		});
	});
	state->poll.callEach(kPollPeriod);
}

void ShowLinkBox(
		not_null<Window::SessionController*> controller,
		const QString &nonce,
		const QString &link) {
	const auto weak = base::make_weak(controller);
	const auto state = std::make_shared<LinkWait>();
	state->controller = weak;
	StartLinkPolling(state, nonce);
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		state->box = box.get();
		box->setTitle(rpl::single(Opal::Tr(u"Link your Telegram account"_q)));
		box->setWidth(st::boxWideWidth);
		state->status = box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(Opal::Tr(u"Confirm in Telegram: press Sign in in the Opal "
				"Cloud bot chat. Only your name and Telegram id are shared; "
				"backups stay end-to-end encrypted."_q)),
			st::boxLabel));
		box->addButton(rpl::single(Opal::Tr(u"Open the bot again"_q)), [=] {
			if (const auto strong = weak.get()) {
				UrlClickHandler::Open(
					link,
					QVariant::fromValue(ClickHandlerContext{
						.sessionWindow = weak,
					}));
			}
		});
		box->addButton(tr::lng_cancel(), [=] {
			StopLinkWait(state);
			box->closeBox();
		});
	}));
	UrlClickHandler::Open(
		link,
		QVariant::fromValue(ClickHandlerContext{ .sessionWindow = weak }));
}

[[nodiscard]] QString RelativeBackupAge(TimeId created) {
	if (created <= 0) {
		return QString();
	}
	const auto now = base::unixtime::now();
	const auto diff = std::max<int64>(0, int64(now) - int64(created));
	if (diff < 60) {
		return Opal::Tr(u"Just now"_q);
	} else if (diff < 3600) {
		const auto mins = int(diff / 60);
		return (mins == 1)
			? Opal::Tr(u"1 min ago"_q)
			: Opal::Tr(u"%1 min ago"_q).arg(mins);
	} else if (diff < 86400) {
		const auto hours = int(diff / 3600);
		return (hours == 1)
			? Opal::Tr(u"1 hour ago"_q)
			: Opal::Tr(u"%1 hours ago"_q).arg(hours);
	} else if (diff < 2 * 86400) {
		return Opal::Tr(u"Yesterday"_q);
	}
	const auto days = int(diff / 86400);
	return Opal::Tr(u"%1 days ago"_q).arg(days);
}

[[nodiscard]] QColor RestoreAccentColor() {
	auto accent = Opal::EffectiveColor(Opal::ColorSlot::Accent);
	if (!accent.isValid() || accent.alpha() == 0) {
		accent = st::windowActiveTextFg->c;
	}
	return accent;
}

class RestoreSummaryCard final : public Ui::RpWidget {
public:
	RestoreSummaryCard(not_null<QWidget*> parent, int count)
	: RpWidget(parent)
	, _count(count) {
		resize(width(), 60);
	}

protected:
	void paintEvent(QPaintEvent *) override {
		auto p = Painter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto accent = RestoreAccentColor();
		const auto night = Window::Theme::IsNightMode();
		const auto card = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
		const auto radius = 12.;

		p.setPen(QPen(anim::with_alpha(accent, night ? 0.34 : 0.24), 1.));
		p.setBrush(anim::with_alpha(accent, night ? 0.14 : 0.08));
		p.drawRoundedRect(card, radius, radius);

		auto glow = QRadialGradient(
			QPointF(card.left() + 28., card.center().y()),
			96.);
		glow.setColorAt(0., anim::with_alpha(accent, night ? 0.24 : 0.14));
		glow.setColorAt(1., anim::with_alpha(accent, 0.));
		p.setPen(Qt::NoPen);
		p.setBrush(glow);
		p.drawRoundedRect(card, radius, radius);

		// Leading circular icon badge.
		const auto badgeRect = QRectF(card.left() + 14., card.center().y() - 16., 32., 32.);
		p.setBrush(anim::with_alpha(accent, night ? 0.26 : 0.16));
		p.drawEllipse(badgeRect);
		const auto iconSize = st::menuIconRestore.size();
		st::menuIconRestore.paint(
			p,
			int(badgeRect.center().x() - iconSize.width() / 2.),
			int(badgeRect.center().y() - iconSize.height() / 2.),
			width(),
			accent);

		const auto textLeft = int(badgeRect.right()) + 12;
		const auto textWidth = std::max(0, width() - textLeft - 14);
		const auto title = (_count == 0)
			? Opal::Tr(u"No cloud backups found"_q)
			: (_count == 1)
			? Opal::Tr(u"1 encrypted backup available"_q)
			: Opal::Tr(u"%1 encrypted backups available"_q).arg(_count);
		const auto subtitle = (_count == 0)
			? Opal::Tr(u"Turn on Opal Cloud backup to save your settings."_q)
			: Opal::Tr(u"Choose a snapshot below to restore your Opal settings."_q);

		p.setPen(st::windowBoldFg);
		p.setFont(st::semiboldFont);
		p.drawText(
			QRect(textLeft, 12, textWidth, st::semiboldFont->height),
			st::semiboldFont->elided(title, textWidth),
			style::al_left);

		p.setPen(st::windowSubTextFg);
		p.setFont(st::normalFont);
		p.drawText(
			QRect(textLeft, 14 + st::semiboldFont->height, textWidth, st::normalFont->height),
			st::normalFont->elided(subtitle, textWidth),
			style::al_left);
	}

private:
	int _count = 0;

};

struct RestoreItem {
	QString id;
	QString device;
	QString dateText;
	QString sizeText;
	QString ageText;
	TimeId created = 0;
	int64 size = 0;
};

class RestoreBackupRow final : public Ui::AbstractButton {
public:
	RestoreBackupRow(
		not_null<QWidget*> parent,
		RestoreItem item,
		bool latest)
	: AbstractButton(parent)
	, _item(std::move(item))
	, _latest(latest) {
		setPointerCursor(true);
		resize(width(), 64);
	}

protected:
	void paintEvent(QPaintEvent *) override {
		auto p = Painter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto accent = RestoreAccentColor();
		const auto night = Window::Theme::IsNightMode();
		const auto over = isOver();
		const auto down = isDown();
		const auto card = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
		const auto radius = 12.;

		const auto baseBg = _latest
			? anim::with_alpha(accent, night ? 0.12 : 0.06)
			: (night
				? anim::with_alpha(st::windowFg->c, 0.045)
				: anim::with_alpha(st::boxBg->c, 0.96));
		const auto hoverBg = _latest
			? anim::with_alpha(accent, night ? 0.20 : 0.12)
			: anim::with_alpha(st::windowFg->c, night ? 0.085 : 0.055);
		const auto border = _latest
			? anim::with_alpha(accent, over ? 0.58 : 0.36)
			: anim::with_alpha(st::windowFg->c, over ? 0.18 : 0.10);

		p.setPen(QPen(border, 1.));
		p.setBrush((over || down) ? hoverBg : baseBg);
		p.drawRoundedRect(card, radius, radius);

		// Restore action pill on the right.
		const auto pillText = Opal::Tr(u"Restore"_q);
		const auto pillTextW = st::semiboldFont->width(pillText);
		const auto pillW = pillTextW + 24;
		const auto pillH = 28;
		const auto pillRect = QRectF(
			card.right() - pillW - 12.,
			card.center().y() - pillH / 2.,
			pillW,
			pillH);
		const auto pillFill = _latest || over
			? accent
			: anim::with_alpha(accent, night ? 0.18 : 0.12);
		const auto pillFg = (_latest || over)
			? ((accent.lightnessF() > 0.62)
				? QColor(20, 20, 28)
				: QColor(255, 255, 255))
			: accent;
		p.setPen(Qt::NoPen);
		p.setBrush(pillFill);
		p.drawRoundedRect(pillRect, pillH / 2., pillH / 2.);
		p.setPen(pillFg);
		p.setFont(st::semiboldFont);
		p.drawText(pillRect, pillText, style::al_center);

		// Leading icon circle.
		const auto badgeRect = QRectF(card.left() + 12., card.center().y() - 16., 32., 32.);
		p.setBrush(_latest
			? anim::with_alpha(accent, night ? 0.28 : 0.18)
			: anim::with_alpha(st::windowFg->c, night ? 0.08 : 0.06));
		p.drawEllipse(badgeRect);
		const auto iconSize = st::menuIconArchive.size();
		st::menuIconArchive.paint(
			p,
			int(badgeRect.center().x() - iconSize.width() / 2.),
			int(badgeRect.center().y() - iconSize.height() / 2.),
			width(),
			_latest ? accent : st::windowSubTextFg->c);

		// Text content.
		const auto textLeft = int(badgeRect.right()) + 12;
		const auto textRight = int(pillRect.left()) - 12;
		const auto maxTextW = std::max(0, textRight - textLeft);

		const auto topY = 12;
		auto titleW = maxTextW;
		if (_latest) {
			const auto tag = Opal::Tr(u"LATEST"_q);
			const auto tagFont = style::font(
				std::max(9, st::normalFont->size() - 3),
				style::FontFlag::Bold,
				st::normalFont->family());
			const auto tagW = tagFont->width(tag) + 12;
			const auto tagH = tagFont->height + 4;
			const auto shownTitleW = std::min(
				st::semiboldFont->width(_item.dateText),
				std::max(0, maxTextW - tagW - 8));
			titleW = shownTitleW;
			const auto tagRect = QRectF(
				textLeft + shownTitleW + 8,
				topY + (st::semiboldFont->height - tagH) / 2.,
				tagW,
				tagH);
			p.setPen(Qt::NoPen);
			p.setBrush(anim::with_alpha(accent, night ? 0.28 : 0.16));
			p.drawRoundedRect(tagRect, 5., 5.);
			p.setPen(night ? QColor(245, 242, 255) : accent);
			p.setFont(tagFont);
			p.drawText(tagRect, tag, style::al_center);
		}
		p.setPen(st::windowBoldFg);
		p.setFont(st::semiboldFont);
		p.drawText(
			QRect(textLeft, topY, titleW, st::semiboldFont->height),
			st::semiboldFont->elided(_item.dateText, titleW),
			style::al_left);

		auto metaParts = QStringList();
		if (!_item.device.isEmpty()) {
			metaParts.push_back(_item.device);
		}
		if (!_item.sizeText.isEmpty()) {
			metaParts.push_back(_item.sizeText);
		}
		if (!_item.ageText.isEmpty()) {
			metaParts.push_back(_item.ageText);
		}
		const auto meta = metaParts.join(u" · "_q);
		p.setPen(st::windowSubTextFg);
		p.setFont(st::normalFont);
		p.drawText(
			QRect(textLeft, topY + st::semiboldFont->height + 4, maxTextW, st::normalFont->height),
			st::normalFont->elided(meta, maxTextW),
			style::al_left);
	}

	void onStateChanged(State was, StateChangeSource source) override {
		AbstractButton::onStateChanged(was, source);
		update();
	}

private:
	RestoreItem _item;
	bool _latest = false;

};

void ShowRestoreList(
		not_null<Window::SessionController*> controller,
		const QJsonArray &backups) {
	const auto weak = base::make_weak(controller);
	auto items = std::vector<RestoreItem>();
	items.reserve(backups.size());
	for (const auto &value : backups) {
		const auto object = value.toObject();
		const auto id = object.value(u"id"_q).toVariant().toString();
		const auto createdValue = object.value(u"createdAt"_q);
		const auto created = createdValue.isString()
			? TimeId(QDateTime::fromString(
				createdValue.toString(),
				Qt::ISODateWithMs).toSecsSinceEpoch())
			: TimeId(createdValue.toInteger());
		const auto size = object.value(u"size"_q).toInteger();
		const auto device = object.value(u"device"_q).toString().trimmed();
		items.push_back({
			.id = id,
			.device = device,
			.dateText = (created > 0)
				? Ui::FormatDateTime(base::unixtime::parse(created))
				: Opal::Tr(u"Unknown date"_q),
			.sizeText = (size > 0) ? Ui::FormatSizeText(size) : QString(),
			.ageText = RelativeBackupAge(created),
			.created = created,
			.size = size,
		});
	}
	std::sort(items.begin(), items.end(), [](const RestoreItem &a, const RestoreItem &b) {
		return a.created > b.created;
	});

	const auto restore = [=](const RestoreItem &item) {
		if (const auto strong = weak.get()) {
			strong->showToast(Opal::Tr(u"Loading backup..."_q));
		}
		Get(u"/backups/"_q + item.id, [=](Answer answer) {
			const auto strong = weak.get();
			if (!strong) {
				return;
			} else if (answer.status != 200) {
				strong->showToast(ErrorText(answer));
				return;
			}
			const auto envelope = answer.json.object().value(
				u"envelope"_q).toString().toUtf8();
			const auto detail = !item.device.isEmpty()
				? Opal::Tr(u"Enter the password for the backup from %1 (%2)."_q).arg(
					item.dateText,
					item.device)
				: Opal::Tr(u"Enter the password for the backup from %1."_q).arg(
					item.dateText);
			AskBackupPassword(
				strong,
				Opal::Tr(u"Restore backup"_q),
				detail,
				false,
				[=](QString password) {
					OpenBackupAsync(password, envelope, [=](
							std::optional<QByteArray> plain) {
						const auto strong = weak.get();
						if (!strong) {
							return;
						} else if (!plain) {
							strong->showToast(Opal::Tr(u"Wrong password."_q));
							return;
						}
						strong->showToast((RestoreBackup(*plain)
								== RestoreResult::Done)
							? Opal::Tr(u"Backup restored from the cloud."_q)
							: Opal::Tr(u"This backup could not be read."_q));
					});
				});
		});
	};

	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Restore from the cloud"_q)));
		box->setWidth(st::boxWideWidth);
		box->setNoContentMargin(false);

		box->addRow(
			object_ptr<RestoreSummaryCard>(box, int(items.size())),
			st::boxRowPadding + QMargins(0, 2, 0, 12));

		for (auto i = std::size_t(0); i != items.size(); ++i) {
			const auto item = items[i];
			const auto row = box->addRow(
				object_ptr<RestoreBackupRow>(box, item, i == 0),
				st::boxRowPadding + QMargins(0, 0, 0, 8));
			row->setClickedCallback([=] {
				box->closeBox();
				restore(item);
			});
		}

		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

// Plain text only: no links, markdown or entities from the server.
[[nodiscard]] QString Clean(QString text, int limit) {
	text.replace(QChar(0x2028), QChar('\n'));
	text.remove(QChar('\r'));
	auto result = QString();
	result.reserve(std::min(int(text.size()), limit));
	for (const auto ch : text) {
		const auto plain = !ch.isNonCharacter()
			&& (ch.category() != QChar::Other_Control)
			&& (ch.category() != QChar::Other_Format);
		if (ch == QChar('\n') || ch == QChar('\t') || plain) {
			result.append(ch);
		}
		if (result.size() >= limit) {
			break;
		}
	}
	return result.trimmed();
}

// Only a plain https address with a host, checked again here even though
// the server already checks it.
[[nodiscard]] QUrl SafeLink(const QJsonValue &value) {
	if (!value.isString()) {
		return QUrl();
	}
	const auto url = QUrl(value.toString(), QUrl::StrictMode);
	return (url.isValid()
		&& url.scheme() == u"https"_q
		&& !url.host().isEmpty()
		&& url.userInfo().isEmpty())
		? url
		: QUrl();
}

struct NewsPost {
	qint64 id = 0;
	QString kind;
	QString title;
	QString body;
	QString version;
	QUrl link;
	QDateTime published;
};

[[nodiscard]] std::optional<NewsPost> ParsePost(const QJsonObject &object) {
	const auto id = object.value(u"id"_q).toVariant().toLongLong();
	if (id <= 0) {
		return std::nullopt;
	}
	auto result = NewsPost{
		.id = id,
		.kind = object.value(u"kind"_q).toString(),
		.title = Clean(object.value(u"title"_q).toString(), kMaxTitle),
		.body = Clean(object.value(u"body"_q).toString(), kMaxBody),
		.version = Clean(object.value(u"version"_q).toString(), 40),
		.link = SafeLink(object.value(u"link"_q)),
		.published = QDateTime::fromString(
			object.value(u"publishedAt"_q).toString(),
			Qt::ISODateWithMs),
	};
	if (result.kind != u"changelog"_q
		&& result.kind != u"important"_q) {
		result.kind = u"announcement"_q;
	}
	if (result.title.isEmpty() && result.body.isEmpty()) {
		return std::nullopt;
	}
	return result;
}

[[nodiscard]] QJsonObject SerializePost(const NewsPost &post) {
	auto result = QJsonObject();
	result.insert(u"id"_q, double(post.id));
	result.insert(u"kind"_q, post.kind);
	result.insert(u"title"_q, post.title);
	result.insert(u"body"_q, post.body);
	result.insert(u"version"_q, post.version);
	result.insert(u"link"_q, post.link.isEmpty()
		? QJsonValue()
		: QJsonValue(post.link.toString()));
	result.insert(
		u"publishedAt"_q,
		post.published.toString(Qt::ISODateWithMs));
	return result;
}

[[nodiscard]] std::vector<NewsPost> StoredPosts() {
	auto result = std::vector<NewsPost>();
	for (const auto &value : StoredValue(kAnnounceListKey).toArray()) {
		if (auto post = ParsePost(value.toObject())) {
			result.push_back(std::move(*post));
		}
	}
	return result;
}

void RememberPosts(const std::vector<NewsPost> &fresh) {
	auto all = fresh;
	for (auto &post : StoredPosts()) {
		if (!ranges::contains(all, post.id, &NewsPost::id)) {
			all.push_back(std::move(post));
		}
	}
	ranges::sort(all, ranges::greater(), &NewsPost::id);
	if (int(all.size()) > kAnnounceKeep) {
		all.resize(kAnnounceKeep);
	}
	auto array = QJsonArray();
	for (const auto &post : all) {
		array.push_back(SerializePost(post));
	}
	SetStoredValue(kAnnounceListKey, array);
}

[[nodiscard]] QString KindTitle(const QString &kind) {
	return (kind == u"changelog"_q)
		? u"CHANGELOG"_q
		: (kind == u"important"_q)
		? u"IMPORTANT"_q
		: u"ANNOUNCEMENT"_q;
}

void ShowPostsBox(
		not_null<Window::SessionController*> controller,
		std::vector<NewsPost> posts,
		const QString &title) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(title));
		box->setWidth(st::boxWideWidth);
		box->setMaxHeight(st::boxMaxListHeight + style::ConvertScale(80));
		if (posts.empty()) {
			box->addRow(object_ptr<Ui::FlatLabel>(
				box,
				Opal::Tr(u"Nothing posted yet."_q),
				st::boxLabel));
		}
		auto first = true;
		for (const auto &post : posts) {
			if (!first) {
				Ui::AddSkip(box->verticalLayout());
				const auto line = box->addRow(
					object_ptr<Ui::RpWidget>(box),
					st::boxRowPadding);
				line->resize(line->width(), st::lineWidth);
				line->paintRequest(
				) | rpl::on_next([=](QRect clip) {
					QPainter(line).fillRect(clip, st::shadowFg);
				}, line->lifetime());
			}
			first = false;
			auto meta = QStringList{ KindTitle(post.kind) };
			if (!post.version.isEmpty()) {
				meta.push_back(post.version);
			}
			if (post.published.isValid()) {
				meta.push_back(Ui::FormatDateTime(
					post.published.toLocalTime()).section(' ', 0, 0));
			}
			const auto metaLabel = box->addRow(
				object_ptr<Ui::FlatLabel>(
					box,
					meta.join(u" \u00B7 "_q),
					st::boxDividerLabel),
				st::boxRowPadding + QMargins(0, 8, 0, 0));
			if (post.kind == u"important"_q) {
				metaLabel->setTextColorOverride(st::attentionButtonFg->c);
			}
			if (!post.title.isEmpty()) {
				box->addRow(
					object_ptr<Ui::FlatLabel>(
						box,
						post.title,
						st::boxTitle),
					st::boxRowPadding + QMargins(0, 2, 0, 0));
			}
			if (!post.body.isEmpty()) {
				const auto body = box->addRow(
					object_ptr<Ui::FlatLabel>(
						box,
						post.body,
						st::boxLabel),
					st::boxRowPadding + QMargins(0, 6, 0, 0));
				body->setSelectable(true);
			}
			if (!post.link.isEmpty()) {
				const auto url = post.link;
				const auto button = box->addRow(
					object_ptr<Ui::RoundButton>(
						box,
						rpl::single(Opal::Tr(u"Open %1"_q).arg(url.host())),
						st::defaultLightButton),
					st::boxRowPadding + QMargins(0, 8, 0, 0));
				button->setTextTransform(
					Ui::RoundButtonTextTransform::NoTransform);
				button->setClickedCallback([=] {
					if (url.scheme() == u"https"_q) {
						QDesktopServices::openUrl(url);
					}
				});
			}
		}
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

void FetchAnnouncements(base::weak_ptr<Window::SessionController> weak) {
	const auto seen = StoredValue(kAnnounceSeenKey).toVariant().toLongLong();
	const auto firstRun = StoredValue(kAnnounceSeenKey).isUndefined()
		|| StoredValue(kAnnounceSeenKey).isNull();
	Get(u"/announcements?after=%1"_q.arg(seen), [=](Answer answer) {
		if (answer.status != 200 || !answer.json.isArray()) {
			return; // Silent: never in the way.
		}
		auto fresh = std::vector<NewsPost>();
		auto highest = seen;
		for (const auto &value : answer.json.array()) {
			if (auto post = ParsePost(value.toObject())) {
				if (post->id > seen) {
					highest = std::max(highest, post->id);
					fresh.push_back(std::move(*post));
				}
			}
		}
		if (fresh.empty()) {
			if (firstRun) {
				SetStoredValue(kAnnounceSeenKey, double(seen));
			}
			return;
		}
		ranges::sort(fresh, ranges::greater(), &NewsPost::id);
		RememberPosts(fresh);
		SetStoredValue(kAnnounceSeenKey, double(highest));
		// A new install starts quietly: only important notices pop up, the
		// rest wait in the news list.
		if (firstRun) {
			fresh.erase(ranges::remove_if(fresh, [](const NewsPost &post) {
				return post.kind != u"important"_q;
			}), end(fresh));
		}
		const auto strong = weak.get();
		if (!strong || fresh.empty()) {
			return;
		}
		ShowPostsBox(strong, std::move(fresh), Opal::Tr(u"News from Opal"_q));
	});
}

// Scheduled backups. The backup password is kept on this PC, wrapped with
// system protection, so a backup can run without asking. None of these keys
// ever leave this PC (see Private in opal_backup.cpp).
[[nodiscard]] bool AutoOn() {
	return StoredValue(kAutoOnKey).toBool()
		&& !StoredValue(kAutoSecretKey).toString().isEmpty();
}

[[nodiscard]] rpl::producer<bool> AutoOnValue() {
	return rpl::single(
		AutoOn()
	) | rpl::then(rpl::merge(
		StoredChanges(kAutoOnKey),
		StoredChanges(kAutoSecretKey)
	) | rpl::map([] { return AutoOn(); }));
}

[[nodiscard]] int AutoEveryHours() {
	const auto hours = StoredValue(kAutoEveryKey).toInt(24);
	return (hours == 24 || hours == 168 || hours == 720) ? hours : 24;
}

[[nodiscard]] QString AutoEveryText(int hours) {
	return (hours == 168)
		? Opal::Tr(u"Every week"_q)
		: (hours == 720)
		? Opal::Tr(u"Every month"_q)
		: Opal::Tr(u"Every day"_q);
}

[[nodiscard]] bool AutoDue() {
	const auto last = StoredValue(kAutoLastKey).toVariant().toLongLong();
	return !last
		|| (base::unixtime::now() - last) >= AutoEveryHours() * 3600LL;
}

[[nodiscard]] QString AutoStatusText() {
	if (!AutoOn()) {
		return Opal::Tr(u"Back up on a schedule without being asked each time. "
			"Your backup password is kept on this PC, protected by your "
			"user account. Backups stay end-to-end encrypted, and the "
			"cloud keeps your 10 latest."_q);
	}
	const auto last = StoredValue(kAutoLastKey).toVariant().toLongLong();
	const auto status = StoredValue(kAutoStatusKey).toString();
	auto result = last
		? Opal::Tr(u"Last automatic backup: %1."_q).arg(QLocale().toString(
			QDateTime::fromSecsSinceEpoch(last),
			QLocale::ShortFormat))
		: Opal::Tr(u"No automatic backup yet."_q);
	if (!status.isEmpty()) {
		result += ' ' + status;
	}
	return result;
}

[[nodiscard]] rpl::producer<QString> AutoStatusValue() {
	return rpl::single(
		AutoStatusText()
	) | rpl::then(rpl::merge(
		StoredChanges(kAutoOnKey),
		StoredChanges(kAutoSecretKey),
		StoredChanges(kAutoLastKey),
		StoredChanges(kAutoStatusKey)
	) | rpl::map([] { return AutoStatusText(); }));
}

void RunAutoBackup(bool force = false) {
	static auto running = false;
	if (running || !CloudLinked() || !AutoOn() || (!force && !AutoDue())) {
		return;
	}
	const auto secret = QByteArray::fromBase64(
		StoredValue(kAutoSecretKey).toString().toLatin1());
	const auto password = QString::fromUtf8(UnprotectForThisPc(secret));
	if (password.isEmpty()) {
		// Another user, or the secret is damaged.
		SetStoredValue(kAutoOnKey, false);
		SetStoredValue(
			kAutoStatusKey,
			Opal::Tr(u"Turned off: the backup password couldn't be read."_q));
		return;
	}
	running = true;
	const auto withVault = StoredValue(kAutoVaultKey).toBool(true);
	const auto token = Token();
	const auto current = [=] {
		return AutoOn()
			&& token == Token()
			&& secret == QByteArray::fromBase64(
				StoredValue(kAutoSecretKey).toString().toLatin1())
			&& withVault == StoredValue(kAutoVaultKey).toBool(true);
	};
	const auto plain = BuildBackup({ .vault = withVault });
	SealBackupAsync(password, plain, [=](QByteArray sealed) {
		if (!current()) {
			running = false;
			return;
		}
		if (sealed.isEmpty() || sealed.size() > kMaxEnvelope) {
			running = false;
			SetStoredValue(kAutoStatusKey, sealed.isEmpty()
				? Opal::Tr(u"Couldn't encrypt the backup."_q)
				: Opal::Tr(u"Too big for the cloud. Turn off the vault."_q));
			return;
		}
		auto body = QJsonObject();
		body.insert(u"device"_q, DeviceName());
		body.insert(u"kind"_q, withVault ? u"full"_q : u"settings"_q);
		body.insert(u"envelope"_q, QString::fromUtf8(sealed));
		Post(u"/backups"_q, body, [=](Answer answer) {
			running = false;
			if (!current()) {
				return;
			}
			if (answer.status == 200 || answer.status == 201) {
				SetStoredValue(kAutoStatusKey, QJsonValue());
				SetStoredValue(kAutoLastKey, double(base::unixtime::now()));
			} else {
				SetStoredValue(kAutoStatusKey, ErrorText(answer));
			}
		});
	});
}

void EnableAutoBackup(not_null<Window::SessionController*> controller) {
	const auto token = Token();
	const auto weak = base::make_weak(controller);
	AskBackupPassword(
		controller,
		Opal::Tr(u"Backup password"_q),
		Opal::Tr(u"Scheduled backups use this password. It is kept on this PC, "
			"protected by your user account, so they can run without "
			"asking. Use the same one as your other backups."_q),
		true,
		[=](QString password) {
			if (token.isEmpty() || token != Token()) {
				return;
			}
			const auto wrapped = ProtectForThisPc(password.toUtf8());
			if (wrapped.isEmpty()) {
				if (const auto strong = weak.get()) {
					strong->showToast(
						Opal::Tr(u"Couldn't keep the password safely on this PC."_q));
				}
				return;
			}
			SetStoredValue(
				kAutoSecretKey,
				QString::fromLatin1(wrapped.toBase64()));
			SetStoredValue(kAutoStatusKey, QJsonValue());
			SetStoredValue(kAutoLastKey, QJsonValue());
			SetStoredValue(kAutoOnKey, true);
			RunAutoBackup(true);
		});
}

void ShowAutoScheduleBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Backup schedule"_q)));
		box->setWidth(st::boxWideWidth);
		const auto group = std::make_shared<Ui::RadiobuttonGroup>(
			AutoEveryHours());
		for (const auto hours : { 24, 168, 720 }) {
			box->addRow(
				object_ptr<Ui::Radiobutton>(
					box,
					group,
					hours,
					AutoEveryText(hours),
					st::defaultBoxCheckbox),
				st::boxRowPadding + QMargins(0, 6, 0, 6));
		}
		box->addButton(rpl::single(Opal::Tr(u"Save"_q)), [=] {
			SetStoredValue(kAutoEveryKey, group->current());
			box->closeBox();
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

// A gradient card with the Opal Cloud badge, like the welcome screen's hero.

[[nodiscard]] object_ptr<Ui::RpWidget> MakeCloudBanner(
		QWidget *parent,
		rpl::producer<QString> title,
		rpl::producer<QString> subtitle,
		int height) {
	auto result = object_ptr<Ui::RpWidget>(parent);
	const auto raw = result.data();
	raw->resize(raw->width(), height);
	struct State {
		QString title;
		QString subtitle;
	};
	const auto state = raw->lifetime().make_state<State>();
	rpl::combine(
		std::move(title),
		std::move(subtitle)
	) | rpl::on_next([=](QString title, QString subtitle) {
		state->title = std::move(title);
		state->subtitle = std::move(subtitle);
		raw->update();
	}, raw->lifetime());
	raw->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(raw);
		auto hq = PainterHighQualityEnabler(p);
		const auto rect = raw->rect();
		auto gradient = QLinearGradient(rect.topLeft(), rect.bottomRight());
		gradient.setColorAt(0., QColor(0x3d, 0x8b, 0xf0));
		gradient.setColorAt(0.55, QColor(0x7b, 0x61, 0xe8));
		gradient.setColorAt(1., QColor(0xe0, 0x4f, 0x8f));
		auto clip = QPainterPath();
		clip.addRoundedRect(rect, 14, 14);
		p.setClipPath(clip);
		p.fillRect(rect, gradient);
		const auto glow = [&](QPointF at, qreal r, int alpha) {
			auto radial = QRadialGradient(at, r);
			radial.setColorAt(0., QColor(255, 255, 255, alpha));
			radial.setColorAt(1., QColor(255, 255, 255, 0));
			p.fillRect(rect, radial);
		};
		glow(QPointF(rect.width() * 0.2, rect.height() * 0.2), 150, 70);
		glow(QPointF(rect.width() * 0.9, rect.height() * 0.9), 170, 50);
		p.setClipping(false);

		const auto badge = std::min(64, rect.height() - 32);
		const auto left = 20;
		const auto top = (rect.height() - badge) / 2;
		PaintCloudBadge(p, QRect(left, top, badge, badge), badge / 4);

		const auto textLeft = left + badge + 16;
		const auto available = rect.width() - textLeft - 16;
		p.setPen(QColor(255, 255, 255));
		p.setFont(st::semiboldFont);
		p.drawText(
			textLeft,
			rect.height() / 2 - 4,
			st::semiboldFont->elided(state->title, available));
		p.setPen(QColor(255, 255, 255, 205));
		p.setFont(st::normalFont);
		p.drawText(
			textLeft,
			rect.height() / 2 + 6 + st::normalFont->ascent,
			st::normalFont->elided(state->subtitle, available));
	}, raw->lifetime());
	return result;
}

void ShowSignInPrompt(not_null<Window::SessionController*> controller) {
	const auto weak = base::make_weak(controller);
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Sign in to Opal Cloud"_q)));
		box->setWidth(st::boxWideWidth);
		box->addRow(
			MakeCloudBanner(
				box,
				rpl::single(u"Opal Cloud"_q),
				rpl::single(Opal::Tr(u"End-to-end encrypted backups"_q)),
				96),
			st::boxRowPadding + QMargins(0, 4, 0, 10));
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			Opal::Tr(u"Keep an end-to-end encrypted backup of your Opal settings, "
				"themes and vault on opal.orreinis.me. You sign in with "
				"Telegram, and only your backup password can open the "
				"backups."_q),
			st::boxLabel));
		const auto never = box->addRow(
			object_ptr<Ui::Checkbox>(
				box,
				Opal::Tr(u"Don't ask again"_q),
				false,
				st::defaultBoxCheckbox),
			st::boxRowPadding + QMargins(0, 12, 0, 0));
		const auto remember = [=] {
			if (never->checked()) {
				SetStoredValue(kPromptOffKey, true);
			}
		};
		box->addButton(rpl::single(Opal::Tr(u"Sign in with Telegram"_q)), [=] {
			remember();
			box->closeBox();
			if (const auto strong = weak.get()) {
				CloudLink(strong);
			}
		});
		box->addButton(rpl::single(Opal::Tr(u"Not now"_q)), [=] {
			remember();
			box->closeBox();
		});
	}));
}

} // namespace

bool CloudLinked() {
	return !Token().isEmpty();
}

rpl::producer<bool> CloudLinkedValue() {
	return rpl::single(
		CloudLinked()
	) | rpl::then(StoredChanges(kSessionKey) | rpl::map(CloudLinked));
}

QString CloudUserName() {
	return StoredValue(kUserKey).toString();
}

void CloudLink(not_null<Window::SessionController*> controller) {
	const auto weak = base::make_weak(controller);
	auto body = QJsonObject();
	body.insert(u"device"_q, QSysInfo::machineHostName());
	Post(u"/auth/start"_q, body, [=](Answer answer) {
		const auto strong = weak.get();
		if (!strong) {
			return;
		}
		const auto object = answer.json.object();
		const auto nonce = object.value(u"nonce"_q).toString();
		const auto link = object.value(u"link"_q).toString();
		if (answer.status != 200 || nonce.isEmpty()) {
			strong->showToast(ErrorText(answer));
			return;
		} else if (!link.startsWith(u"https://t.me/"_q)) {
			// Only ever open a Telegram bot link from this answer.
			strong->showToast(Opal::Tr(u"The cloud gave an unexpected link."_q));
			return;
		}
		ShowLinkBox(strong, nonce, link);
	});
}

void CloudUnlink(not_null<Window::SessionController*> controller) {
	const auto token = Token();
	const auto weak = base::make_weak(controller);
	controller->show(Ui::MakeConfirmBox({
		.text = Opal::Tr(u"Unlink cloud backup on this PC? Your backups stay in the "
			"cloud; manage or delete them on opal.orreinis.me/account."_q),
		.confirmed = [=](Fn<void()> close) {
			if (token.isEmpty() || token != Token()) {
				close();
				return;
			}
			Post(u"/auth/logout"_q, QJsonObject(), [](Answer) {});
			ClearCloudSession();
			close();
			if (const auto strong = weak.get()) {
				strong->showToast(Opal::Tr(u"Cloud backup unlinked."_q));
			}
		},
		.confirmText = Opal::Tr(u"Unlink"_q),
	}));
}

void CloudBackupNow(not_null<Window::SessionController*> controller) {
	const auto token = Token();
	const auto weak = base::make_weak(controller);
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Back up to the cloud"_q)));
		box->setWidth(st::boxWideWidth);
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(Opal::Tr(u"Your Opal preferences, colors, snippets, "
				"bookmarks and folders are encrypted on this PC with your "
				"backup password, then uploaded. The server can't read "
				"them, and can't recover a forgotten password."_q)),
			st::boxLabel));
		const auto vault = box->addRow(object_ptr<Ui::Checkbox>(
			box,
			Opal::Tr(u"Include the vault (%1 messages)"_q).arg(VaultCount()),
			true,
			st::defaultBoxCheckbox));
		box->addButton(rpl::single(Opal::Tr(u"Continue"_q)), [=] {
			const auto withVault = vault->checked();
			const auto plain = BuildBackup({ .vault = withVault });
			box->closeBox();
			const auto strong = weak.get();
			if (!strong) {
				return;
			}
			AskBackupPassword(
				strong,
				Opal::Tr(u"Backup password"_q),
				Opal::Tr(u"Use the same password each time, so any of your backups "
					"opens with it."_q),
				true,
				[=](QString password) {
					SealBackupAsync(password, plain, [=](QByteArray sealed) {
						const auto strong = weak.get();
						if (!strong || token.isEmpty() || token != Token()) {
							return;
						} else if (sealed.isEmpty()) {
							strong->showToast(
								Opal::Tr(u"Could not encrypt the backup."_q));
							return;
						} else if (sealed.size() > kMaxEnvelope) {
							strong->showToast(Opal::Tr(u"This backup is too big for "
								"the cloud. Try without the vault."_q));
							return;
						}
						strong->showToast(Opal::Tr(u"Uploading the backup..."_q));
						auto body = QJsonObject();
						body.insert(u"device"_q, DeviceName());
						body.insert(u"kind"_q, withVault
							? u"full"_q
							: u"settings"_q);
						body.insert(
							u"envelope"_q,
							QString::fromUtf8(sealed));
						Post(u"/backups"_q, body, [=](Answer answer) {
							if (const auto strong = weak.get()) {
								strong->showToast((answer.status == 200
										|| answer.status == 201)
									? Opal::Tr(u"Backed up to the cloud."_q)
									: ErrorText(answer));
							}
						});
					});
				});
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void CloudRestore(not_null<Window::SessionController*> controller) {
	const auto weak = base::make_weak(controller);
	Get(u"/backups"_q, [=](Answer answer) {
		const auto strong = weak.get();
		if (!strong) {
			return;
		} else if (answer.status != 200) {
			strong->showToast(ErrorText(answer));
			return;
		}
		const auto json = answer.json;
		ShowRestoreList(strong, json.isArray()
			? json.array()
			: json.object().value(u"backups"_q).toArray());
	});
}

void CloudOpenAccountPage() {
	QDesktopServices::openUrl(QUrl(BaseUrl() + u"/account"_q));
}

void StartCloud(not_null<Window::SessionController*> controller) {
	struct State {
		base::Timer prompt;
		base::Timer announcements;
		base::Timer autoBackup;
	};
	const auto state = controller->lifetime().make_state<State>();
	const auto weak = base::make_weak(controller);
	state->prompt.setCallback([=] {
		const auto strong = weak.get();
		// Not over the welcome tour or any other box, and not when linked.
		if (!strong
			|| CloudLinked()
			|| StoredValue(kPromptOffKey).toBool()
			|| strong->isLayerShown()) {
			return;
		}
		ShowSignInPrompt(strong);
	});
	state->autoBackup.setCallback([=] {
		RunAutoBackup();
		state->autoBackup.callOnce(kAutoCheckPeriod);
	});
	state->announcements.setCallback([=] {
		FetchAnnouncements(weak);
		state->announcements.callOnce(kAnnouncePeriod);
	});
	Core::App().passcodeLockValue(
	) | rpl::filter([](bool locked) {
		return !locked;
	}) | rpl::take(1) | rpl::on_next([=] {
		state->prompt.callOnce(kPromptDelay);
		state->announcements.callOnce(kAnnounceFirstDelay);
		state->autoBackup.callOnce(kAutoFirstDelay);
	}, controller->lifetime());
}

void ShowAnnouncements(not_null<Window::SessionController*> controller) {
	// Fetch first, so a post made a minute ago is already here.
	const auto weak = base::make_weak(controller);
	Get(u"/announcements"_q, [=](Answer answer) {
		const auto strong = weak.get();
		if (!strong) {
			return;
		}
		if (answer.status == 200 && answer.json.isArray()) {
			auto fresh = std::vector<NewsPost>();
			auto highest = StoredValue(kAnnounceSeenKey).toVariant(
			).toLongLong();
			for (const auto &value : answer.json.array()) {
				if (auto post = ParsePost(value.toObject())) {
					highest = std::max(highest, post->id);
					fresh.push_back(std::move(*post));
				}
			}
			if (!fresh.empty()) {
				RememberPosts(fresh);
				SetStoredValue(kAnnounceSeenKey, double(highest));
			}
		}
		ShowPostsBox(strong, StoredPosts(), Opal::Tr(u"Opal news"_q));
	});
}

void PaintCloudBadge(QPainter &p, QRect rect, int radius) {
	auto hq = PainterHighQualityEnabler(p);
	p.save();
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0x1c, 0x1c, 0x20));
	p.drawRoundedRect(rect, radius, radius);
	p.translate(rect.topLeft());
	const auto k = rect.width() / 160.;
	p.scale(k, k);
	auto glow = QRadialGradient(QPointF(80, 80), 76);
	glow.setColorAt(0., QColor(0x87, 0x74, 0xe1, 140));
	glow.setColorAt(1., QColor(0x87, 0x74, 0xe1, 0));
	p.setBrush(glow);
	p.drawEllipse(QPointF(80, 80), 76, 76);

	p.translate(-3.5, -1);
	auto cloud = QPainterPath();
	cloud.setFillRule(Qt::WindingFill);
	cloud.addEllipse(QPointF(54, 90), 20, 20);
	cloud.addEllipse(QPointF(82, 72), 30, 30);
	cloud.addEllipse(QPointF(111, 88), 22, 22);
	cloud.addRoundedRect(QRectF(40, 84, 85, 26), 13, 13);
	auto tail = QPainterPath();
	tail.moveTo(50, 104);
	tail.quadTo(50, 120, 38, 126);
	tail.quadTo(62, 124, 72, 108);
	tail.closeSubpath();
	cloud = cloud.united(tail).simplified();
	cloud.setFillRule(Qt::WindingFill);

	auto body = QLinearGradient(QPointF(40, 40), QPointF(124, 124));
	body.setColorAt(0., QColor(0xd2, 0xc8, 0xff));
	body.setColorAt(0.45, QColor(0x87, 0x74, 0xe1));
	body.setColorAt(1., QColor(0x5a, 0x46, 0xc4));
	p.setBrush(body);
	p.drawPath(cloud);

	p.save();
	p.setClipPath(cloud);
	auto shine = QLinearGradient(QPointF(0, 36), QPointF(0, 68));
	shine.setColorAt(0., QColor(255, 255, 255, 190));
	shine.setColorAt(1., QColor(255, 255, 255, 0));
	p.setBrush(shine);
	p.drawEllipse(QPointF(78, 52), 40, 16);
	p.restore();

	auto spark = QPainterPath();
	spark.moveTo(82, 60);
	spark.quadTo(85, 72, 97, 75);
	spark.quadTo(85, 78, 82, 90);
	spark.quadTo(79, 78, 67, 75);
	spark.quadTo(79, 72, 82, 60);
	p.setBrush(QColor(255, 255, 255));
	p.drawPath(spark);
	p.restore();
}

void AddCloudBackupSection(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller) {
	Ui::AddSkip(container);
	container->add(
		MakeCloudBanner(
			container,
			CloudLinkedValue() | rpl::map([](bool linked) {
				return linked
					? Opal::Tr(u"Signed in"_q)
					: Opal::Tr(u"Not signed in"_q);
			}),
			CloudLinkedValue() | rpl::map([](bool linked) {
				return linked
					? Opal::Tr(u"Telegram account: %1"_q).arg(CloudUserName())
					: Opal::Tr(u"Sign in with Telegram to start"_q);
			}),
			104),
		st::boxRowPadding);
	Ui::AddSkip(container);
	Ui::AddSubsectionTitle(container, rpl::single(Opal::Tr(u"Cloud backup"_q)));
	const auto linked = container->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			container,
			object_ptr<Ui::VerticalLayout>(container)));
	const auto unlinked = container->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			container,
			object_ptr<Ui::VerticalLayout>(container)));
	const auto add = [&](
			not_null<Ui::VerticalLayout*> to,
			const QString &text,
			const style::icon &icon,
			Fn<void()> callback) {
		Settings::AddButtonWithIcon(
			to,
			rpl::single(text),
			st::settingsButton,
			{ &icon }
		)->setClickedCallback(std::move(callback));
	};
	add(
		unlinked->entity(),
		Opal::Tr(u"Link with Telegram"_q),
		st::menuIconLock,
		[=] { CloudLink(controller); });
	add(
		linked->entity(),
		Opal::Tr(u"Back up now"_q),
		st::menuIconShare,
		[=] { CloudBackupNow(controller); });
	add(
		linked->entity(),
		Opal::Tr(u"Restore from the cloud"_q),
		st::menuIconImportTheme,
		[=] { CloudRestore(controller); });
	const auto autoRow = Settings::AddButtonWithIcon(
		linked->entity(),
		rpl::single(Opal::Tr(u"Automatic backups"_q)),
		st::settingsButton,
		{ &st::menuIconTimer });
	const auto revert = autoRow->lifetime().make_state<
		rpl::event_stream<bool>
	>();
	autoRow->toggleOn(rpl::merge(AutoOnValue(), revert->events()));
	autoRow->toggledChanges(
	) | rpl::on_next([=](bool on) {
		if (on == AutoOn()) {
			return;
		} else if (on) {
			// Shown on only once a password is kept.
			revert->fire(false);
			EnableAutoBackup(controller);
		} else {
			DisableAutoBackup();
		}
	}, autoRow->lifetime());
	const auto autoOptions = linked->entity()->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			linked->entity(),
			object_ptr<Ui::VerticalLayout>(linked->entity())));
	autoOptions->toggleOn(AutoOnValue());
	Settings::AddButtonWithLabel(
		autoOptions->entity(),
		rpl::single(Opal::Tr(u"Schedule"_q)),
		rpl::single(
			AutoEveryText(AutoEveryHours())
		) | rpl::then(StoredChanges(kAutoEveryKey) | rpl::map([] {
			return AutoEveryText(AutoEveryHours());
		})),
		st::settingsButton,
		{ &st::menuIconRestore }
	)->setClickedCallback([=] { ShowAutoScheduleBox(controller); });
	const auto vaultRow = Settings::AddButtonWithIcon(
		autoOptions->entity(),
		rpl::single(Opal::Tr(u"Include the vault"_q)),
		st::settingsButton,
		{ &st::menuIconLock });
	vaultRow->toggleOn(rpl::single(
		StoredValue(kAutoVaultKey).toBool(true)
	) | rpl::then(StoredChanges(kAutoVaultKey) | rpl::map([] {
		return StoredValue(kAutoVaultKey).toBool(true);
	})));
	vaultRow->toggledChanges(
	) | rpl::on_next([=](bool on) {
		if (on != StoredValue(kAutoVaultKey).toBool(true)) {
			SetStoredValue(kAutoVaultKey, on);
		}
	}, vaultRow->lifetime());
	add(
		linked->entity(),
		Opal::Tr(u"Manage backups in the browser"_q),
		st::menuIconIpAddress,
		[] { CloudOpenAccountPage(); });
	add(
		linked->entity(),
		Opal::Tr(u"Unlink this PC"_q),
		st::menuIconLeave,
		[=] { CloudUnlink(controller); });
	linked->toggleOn(CloudLinkedValue());
	unlinked->toggleOn(CloudLinkedValue() | rpl::map(!rpl::mappers::_1));
	Ui::AddSkip(container);
	Ui::AddDividerText(
		container,
		rpl::combine(
			CloudLinkedValue(),
			AutoStatusValue()
		) | rpl::map([](bool linked, QString autoStatus) {
			return linked
				? Opal::Tr(u"Linked to %1. Backups are end-to-end encrypted with "
					"your backup password before they leave this PC.\n\n"_q).arg(
						CloudUserName()) + autoStatus
				: Opal::Tr(u"Keep an end-to-end encrypted copy of your Opal setup "
					"on opal.orreinis.me. You log in with Telegram, and "
					"only you can open the backups."_q);
		}));
}

} // namespace Opal
