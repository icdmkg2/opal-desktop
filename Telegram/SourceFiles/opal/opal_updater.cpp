/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_updater.h"
#include "opal/opal_lang.h"

#include "base/call_delayed.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"
#include "opal/opal_version.h"
#include "settings.h"
#include "ui/layers/generic_box.h"
#include "ui/text/text_entity.h"
#include "ui/widgets/labels.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QProcess>
#include <QtCore/QStandardPaths>
#include <QtGui/QDesktopServices>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

namespace Opal {
namespace {

constexpr auto kFirstCheckDelay = crl::time(20'000);
constexpr auto kLayerRetryDelay = crl::time(30'000);
constexpr auto kLayerRetries = 20;
constexpr auto kCheckPeriod = 60 * 60; // Seconds between auto checks.
constexpr auto kRecheckDelay = crl::time(30 * 60 * 1000);
constexpr auto kNotesLimit = 1600;

const auto kCheckedKey = u"update_checked_at"_q;
const auto kSkippedKey = u"update_skipped"_q;

struct Release {
	QString version; // "1.2", without the "v".
	QString notes;
	QString page; // The release page on GitHub.
	QString assetUrl;
	QString assetName;
	QByteArray sha256; // Raw bytes, empty when GitHub gave no digest.
	int64 assetSize = 0;
};

[[nodiscard]] QNetworkAccessManager *Manager() {
	static const auto result = new QNetworkAccessManager(
		QCoreApplication::instance());
	return result;
}

[[nodiscard]] QNetworkRequest Request(const QUrl &url) {
	auto result = QNetworkRequest(url);
	// GitHub refuses API requests without a User-Agent.
	result.setHeader(QNetworkRequest::UserAgentHeader, u"Opal-Desktop"_q);
	result.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	return result;
}

[[nodiscard]] QVector<int> VersionParts(QString version) {
	if (version.startsWith('v') || version.startsWith('V')) {
		version = version.mid(1);
	}
	auto result = QVector<int>();
	for (const auto &part : version.split('.')) {
		auto digits = QString();
		for (const auto ch : part) {
			if (!ch.isDigit()) {
				break;
			}
			digits += ch;
		}
		result.push_back(digits.toInt());
	}
	return result;
}

[[nodiscard]] bool IsNewer(const QString &version, const QString &than) {
	const auto a = VersionParts(version);
	const auto b = VersionParts(than);
	for (auto i = 0, count = int(std::max(a.size(), b.size())); i != count; ++i) {
		const auto x = (i < a.size()) ? a[i] : 0;
		const auto y = (i < b.size()) ? b[i] : 0;
		if (x != y) {
			return x > y;
		}
	}
	return false;
}

[[nodiscard]] std::optional<Release> ParseRelease(const QByteArray &json) {
	const auto object = QJsonDocument::fromJson(json).object();
	if (object.isEmpty()
		|| object.value(u"draft"_q).toBool()
		|| object.value(u"prerelease"_q).toBool()) {
		return std::nullopt;
	}
	auto result = Release{
		.version = object.value(u"tag_name"_q).toString(),
		.notes = object.value(u"body"_q).toString().trimmed(),
		.page = object.value(u"html_url"_q).toString(),
	};
	if (result.version.startsWith('v') || result.version.startsWith('V')) {
		result.version = result.version.mid(1);
	}
	if (result.version.isEmpty()) {
		return std::nullopt;
	}
	for (const auto &value : object.value(u"assets"_q).toArray()) {
		const auto asset = value.toObject();
		const auto name = asset.value(u"name"_q).toString();
		if (!name.startsWith(u"OpalSetup-x64"_q, Qt::CaseInsensitive)
			|| !name.endsWith(u".exe"_q, Qt::CaseInsensitive)) {
			continue;
		}
		result.assetName = name;
		result.assetUrl = asset.value(u"browser_download_url"_q).toString();
		result.assetSize = int64(asset.value(u"size"_q).toDouble());
		const auto digest = asset.value(u"digest"_q).toString();
		if (digest.startsWith(u"sha256:"_q)) {
			result.sha256 = QByteArray::fromHex(digest.mid(7).toLatin1());
		}
		break;
	}
	return result;
}

// Only an install made by our installer can be updated in place: a build
// run from a source tree has no uninstaller next to it.
[[nodiscard]] bool CanInstallInPlace() {
	return QFile::exists(cExeDir() + u"unins000.exe"_q);
}

void FetchLatest(Fn<void(std::optional<Release>, bool failed)> done) {
	const auto url = QUrl(u"https://api.github.com/repos/%1/releases/latest"_q
		.arg(QString::fromLatin1(kUpdateRepository)));
	auto request = Request(url);
	request.setRawHeader("Accept", "application/vnd.github+json");
	const auto reply = Manager()->get(request);
	QObject::connect(reply, &QNetworkReply::finished, [=] {
		reply->deleteLater();
		const auto status = reply->attribute(
			QNetworkRequest::HttpStatusCodeAttribute).toInt();
		if (status == 404) {
			// No published release yet.
			done(std::nullopt, false);
			return;
		} else if (reply->error() != QNetworkReply::NoError) {
			done(std::nullopt, true);
			return;
		}
		const auto release = ParseRelease(reply->readAll());
		done(release, !release.has_value());
	});
}

[[nodiscard]] rpl::variable<QString> &PendingVersion() {
	static auto result = rpl::variable<QString>();
	return result;
}

[[nodiscard]] std::optional<Release> *PendingRelease() {
	static auto result = std::optional<Release>();
	return &result;
}

void SetPending(const Release &release) {
	*PendingRelease() = release;
	PendingVersion() = release.version;
}

void ClearPending() {
	*PendingRelease() = std::nullopt;
	PendingVersion() = QString();
}

// Turns the GitHub markdown release notes into plain text with bold ranges:
// "## Title" lines and **bold** spans become bold, "- item" becomes a bullet.
[[nodiscard]] TextWithEntities FormattedNotes(QString notes) {
	notes.replace(u"\r\n"_q, u"\n"_q);
	auto result = TextWithEntities();
	auto first = true;
	for (auto line : notes.split(u'\n')) {
		line = line.trimmed();
		if (line.isEmpty()) {
			if (!first && !result.text.endsWith(u"\n\n"_q)) {
				result.text += u'\n';
			}
			continue;
		}
		if (result.text.size() > kNotesLimit) {
			result.text = result.text.trimmed() + QString::fromUtf8("…");
			break;
		}
		if (!first && !result.text.endsWith(u'\n')) {
			result.text += u'\n';
		}
		first = false;
		auto heading = false;
		if (line.startsWith(u'#')) {
			heading = true;
			while (line.startsWith(u'#')) {
				line.remove(0, 1);
			}
			line = line.trimmed();
		} else if (line.startsWith(u"- "_q) || line.startsWith(u"* "_q)) {
			line = QString::fromUtf8("• ") + line.mid(2);
		}
		const auto lineStart = result.text.size();
		auto bold = false;
		auto boldFrom = 0;
		auto i = 0;
		while (i < line.size()) {
			if (line.mid(i, 2) == u"**"_q) {
				if (bold) {
					const auto length = result.text.size() - boldFrom;
					if (length > 0) {
						result.entities.push_back(EntityInText(
							EntityType::Bold,
							boldFrom,
							length));
					}
				} else {
					boldFrom = result.text.size();
				}
				bold = !bold;
				i += 2;
				continue;
			}
			if (line[i] != u'`') {
				result.text += line[i];
			}
			++i;
		}
		if (heading) {
			result.entities.push_back(EntityInText(
				EntityType::Bold,
				lineStart,
				result.text.size() - lineStart));
		}
	}
	return result;
}

void UpdateBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		Release release) {
	box->setTitle(rpl::single(Opal::Tr(u"Update available"_q)));
	box->setWidth(st::boxWideWidth);

	const auto intro = Opal::Tr(u"Opal %1 is ready. You have %2."_q).arg(
		release.version,
		QString::fromLatin1(OpalVersionStr));
	box->addRow(
		object_ptr<Ui::FlatLabel>(box, rpl::single(intro), st::boxLabel),
		st::boxRowPadding + QMargins(0, 0, 0, 12));
	if (!release.notes.isEmpty()) {
		box->addRow(
			object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(FormattedNotes(release.notes)),
				st::boxDividerLabel),
			st::boxRowPadding + QMargins(0, 0, 0, 12));
	}
	const auto status = box->addRow(
		object_ptr<Ui::FlatLabel>(box, QString(), st::boxDividerLabel),
		st::boxRowPadding);
	status->hide();

	struct State {
		QPointer<QNetworkReply> reply;
		std::unique_ptr<QFile> file;
		std::unique_ptr<QCryptographicHash> hash;
		bool busy = false;
	};
	const auto state = box->lifetime().make_state<State>();
	box->lifetime().add([=] {
		if (const auto reply = state->reply.data()) {
			reply->abort();
		}
	});

	const auto version = release.version;
	const auto page = release.page;
	const auto openPage = [=] {
		QDesktopServices::openUrl(QUrl(page));
		box->closeBox();
	};
	const auto fail = [=](const QString &text) {
		state->busy = false;
		if (state->file) {
			state->file->remove();
			state->file = nullptr;
		}
		status->setText(text);
		status->show();
	};
	const auto install = [=](QString path) {
		// The installer closes Opal, installs over the current folder and
		// starts it again.
		const auto dir = QDir::toNativeSeparators(
			QDir(cExeDir()).absolutePath());
		const auto started = QProcess::startDetached(path, {
			u"/SILENT"_q,
			u"/SP-"_q,
			u"/SUPPRESSMSGBOXES"_q,
			u"/NOCANCEL"_q,
			u"/DIR="_q + dir,
			u"/OPALWORKDIR="_q + QDir::toNativeSeparators(
				QDir(cWorkingDir()).absolutePath()),
		});
		if (!started) {
			fail(Opal::Tr(u"Could not start the installer."_q));
			return;
		}
		Core::Quit();
	};
	const auto download = [=] {
		if (state->busy) {
			return;
		}
		state->busy = true;
		const auto folder = QStandardPaths::writableLocation(
			QStandardPaths::TempLocation);
		const auto path = folder + u"/"_q + release.assetName;
		state->file = std::make_unique<QFile>(path);
		if (!state->file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			fail(Opal::Tr(u"Could not save the update."_q));
			return;
		}
		state->hash = std::make_unique<QCryptographicHash>(
			QCryptographicHash::Sha256);
		status->setText(Opal::Tr(u"Downloading..."_q));
		status->show();

		const auto reply = Manager()->get(Request(QUrl(release.assetUrl)));
		state->reply = reply;
		QObject::connect(reply, &QNetworkReply::readyRead, box.get(), [=] {
			const auto bytes = reply->readAll();
			if (state->file) {
				state->file->write(bytes);
				state->hash->addData(bytes);
			}
		});
		QObject::connect(
			reply,
			&QNetworkReply::downloadProgress,
			box.get(),
			[=](qint64 received, qint64 total) {
				if (total <= 0) {
					total = release.assetSize;
				}
				if (total > 0) {
					status->setText(u"Downloading... %1%"_q.arg(
						int(received * 100 / total)));
				}
			});
		QObject::connect(reply, &QNetworkReply::finished, box.get(), [=] {
			reply->deleteLater();
			if (!state->file) {
				return;
			}
			if (reply->error() != QNetworkReply::NoError) {
				fail(Opal::Tr(u"The download failed. Try again later."_q));
				return;
			}
			const auto tail = reply->readAll();
			state->file->write(tail);
			state->hash->addData(tail);
			state->file->close();
			if (!release.sha256.isEmpty()
				&& state->hash->result() != release.sha256) {
				fail(Opal::Tr(u"The download is damaged. Try again later."_q));
				return;
			}
			const auto path = state->file->fileName();
			state->file = nullptr;
			status->setText(Opal::Tr(u"Installing..."_q));
			install(path);
		});
	};

	if (CanInstallInPlace() && !release.assetUrl.isEmpty()) {
		box->addButton(rpl::single(Opal::Tr(u"Update now"_q)), download);
	} else {
		box->addButton(rpl::single(Opal::Tr(u"Open download page"_q)), openPage);
	}
	box->addButton(rpl::single(Opal::Tr(u"Later"_q)), [=] { box->closeBox(); });
	box->addLeftButton(rpl::single(Opal::Tr(u"Skip this version"_q)), [=] {
		SetStoredValue(kSkippedKey, version);
		ClearPending();
		box->closeBox();
	});
}

void ShowUpdateBox(
		not_null<Window::SessionController*> controller,
		Release release) {
	controller->show(Box(UpdateBox, controller, std::move(release)));
}

void ShowWhenFree(
		base::weak_ptr<Window::SessionController> weak,
		Release release,
		int retries) {
	const auto strong = weak.get();
	if (!strong) {
		return;
	} else if (strong->isLayerShown() && retries > 0) {
		// Don't cover the welcome tour or another box.
		base::call_delayed(kLayerRetryDelay, [=] {
			ShowWhenFree(weak, release, retries - 1);
		});
		return;
	}
	ShowUpdateBox(strong, release);
}

} // namespace

void ScheduleUpdateCheck(not_null<Window::SessionController*> controller) {
	const auto weak = base::make_weak(controller);
	// Checks shortly after start and then keeps checking while Opal runs.
	// The time of a check is stored only after it succeeded, so a failed or
	// early attempt never delays the next one.
	const auto check = std::make_shared<Fn<void()>>();
	*check = [=] {
		if (!weak.get()) {
			return;
		}
		base::call_delayed(kRecheckDelay, [=] { (*check)(); });
		if (!Enabled(Option::AutoUpdateCheck)) {
			return;
		}
		const auto now = base::unixtime::now();
		const auto last = int64(StoredValue(kCheckedKey).toDouble());
		if (last > 0 && now - last < kCheckPeriod && now >= last) {
			return;
		}
		FetchLatest([=](std::optional<Release> release, bool failed) {
			if (failed) {
				return;
			}
			SetStoredValue(kCheckedKey, double(base::unixtime::now()));
			if (!release || !IsNewer(release->version, OpalVersionStr)) {
				ClearPending();
				return;
			} else if (StoredValue(kSkippedKey).toString()
				== release->version) {
				return;
			}
			SetPending(*release);
			ShowWhenFree(weak, *release, kLayerRetries);
		});
	};
	base::call_delayed(kFirstCheckDelay, [=] { (*check)(); });
}

void CheckForUpdates(not_null<Window::SessionController*> controller) {
	const auto weak = base::make_weak(controller);
	controller->showToast(Opal::Tr(u"Checking for updates..."_q));
	FetchLatest([=](std::optional<Release> release, bool failed) {
		const auto strong = weak.get();
		if (!strong) {
			return;
		} else if (failed) {
			strong->showToast(Opal::Tr(u"Could not reach the update server."_q));
		} else if (!release || !IsNewer(release->version, OpalVersionStr)) {
			ClearPending();
			strong->showToast(Opal::Tr(u"You have the latest version, Opal %1."_q).arg(
				QString::fromLatin1(OpalVersionStr)));
		} else {
			SetStoredValue(kSkippedKey, QString());
			SetPending(*release);
			ShowUpdateBox(strong, *release);
		}
	});
}

rpl::producer<QString> PendingUpdateValue() {
	return PendingVersion().value();
}

bool HasPendingUpdate() {
	return PendingRelease()->has_value();
}

void ShowPendingUpdate(not_null<Window::SessionController*> controller) {
	if (const auto release = PendingRelease(); release->has_value()) {
		ShowUpdateBox(controller, **release);
	}
}

} // namespace Opal
