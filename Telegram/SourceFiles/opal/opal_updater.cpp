/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_updater.h"
#include "opal/opal_lang.h"

#include "base/timer.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"
#include "opal/opal_version.h"
#include "platform/platform_specific.h"
#include "settings.h"
#include "ui/layers/generic_box.h"
#include "ui/text/text_entity.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/buttons.h"
#include "window/window_session_controller.h"
#include "window/window_controller.h"
#include "window/main_window.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QProcess>
#include <QtCore/QProcessEnvironment>
#include <QtCore/QStandardPaths>
#include <QtCore/QTimer>
#include <QtGui/QDesktopServices>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

#ifdef Q_OS_LINUX
#include <cstdio>
#include <unistd.h>
#endif // Q_OS_LINUX

namespace Opal {
namespace {

constexpr auto kFirstCheckDelay = crl::time(3'000);
constexpr auto kPopupRetryDelay = crl::time(2'000);
constexpr auto kForegroundRefreshPeriod = crl::time(2 * 60 * 1000);
constexpr auto kVisibleCheckPeriod = crl::time(10 * 60 * 1000);
constexpr auto kBackgroundCheckPeriod = crl::time(30 * 60 * 1000);
constexpr auto kMetadataTimeout = 12'000;
constexpr auto kNotesLimit = 1600;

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
		const auto supported =
#ifdef Q_OS_WIN
			name.startsWith(u"OpalSetup-x64"_q, Qt::CaseInsensitive)
				&& name.endsWith(u".exe"_q, Qt::CaseInsensitive);
#elif defined Q_OS_MAC
			name.startsWith(u"Opal-"_q, Qt::CaseInsensitive)
				&& name.endsWith(u".dmg"_q, Qt::CaseInsensitive);
#else
			name.startsWith(u"Opal-"_q, Qt::CaseInsensitive)
				&& name.endsWith(u".AppImage"_q, Qt::CaseInsensitive)
#if defined(__aarch64__) || defined(_M_ARM64)
				&& !name.contains(u"x86_64"_q, Qt::CaseInsensitive)
				&& !name.contains(u"amd64"_q, Qt::CaseInsensitive);
#else
				&& !name.contains(u"aarch64"_q, Qt::CaseInsensitive)
				&& !name.contains(u"arm64"_q, Qt::CaseInsensitive);
#endif
#endif
		if (!supported) {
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

#ifdef Q_OS_LINUX
[[nodiscard]] QString RunningAppImagePath() {
	const auto raw = qEnvironmentVariable("APPIMAGE").trimmed();
	if (raw.isEmpty()) {
		return QString();
	}
	const auto info = QFileInfo(raw);
	if (!info.exists() || !info.isFile()) {
		return QString();
	}
	const auto canonical = info.canonicalFilePath();
	return canonical.isEmpty() ? info.absoluteFilePath() : canonical;
}

[[nodiscard]] bool IsElfFile(const QString &path) {
	auto file = QFile(path);
	if (!file.open(QIODevice::ReadOnly)) {
		return false;
	}
	return file.read(4) == QByteArray("\x7f""ELF", 4);
}

[[nodiscard]] QProcessEnvironment CleanAppImageEnvironment() {
	auto env = QProcessEnvironment::systemEnvironment();
	const auto appDir = env.value(u"APPDIR"_q);
	const auto stripAppDir = [&](const QString &name) {
		if (appDir.isEmpty() || !env.contains(name)) {
			return;
		}
		const auto prefix = appDir.endsWith('/') ? appDir : (appDir + '/');
		auto kept = QStringList();
		for (const auto &entry : env.value(name).split(':', Qt::SkipEmptyParts)) {
			if (entry != appDir && !entry.startsWith(prefix)) {
				kept.push_back(entry);
			}
		}
		if (kept.isEmpty()) {
			env.remove(name);
		} else {
			env.insert(name, kept.join(':'));
		}
	};
	stripAppDir(u"LD_LIBRARY_PATH"_q);
	stripAppDir(u"XDG_DATA_DIRS"_q);
	stripAppDir(u"QT_PLUGIN_PATH"_q);
	env.remove(u"APPIMAGE"_q);
	env.remove(u"APPDIR"_q);
	env.remove(u"ARGV0"_q);
	env.remove(u"OWD"_q);
	return env;
}
#endif // Q_OS_LINUX

// Only an install made by our installer (Windows) or a writable AppImage
// (Linux) can be updated in place.
[[nodiscard]] bool CanInstallInPlace() {
#ifdef Q_OS_WIN
	return QFile::exists(cExeDir() + u"unins000.exe"_q);
#elif defined Q_OS_LINUX
	const auto path = RunningAppImagePath();
	if (path.isEmpty()) {
		return false;
	}
	const auto info = QFileInfo(path);
	return QFileInfo(info.absolutePath()).isWritable();
#else
	return false;
#endif
}

using CheckCallback = Fn<void(std::optional<Release>, bool failed)>;

struct CheckState {
	std::vector<CheckCallback> callbacks;
	std::optional<crl::time> lastAttempt;
	crl::time retryAfter = 0;
};

[[nodiscard]] CheckState &CheckStatus() {
	static auto state = CheckState();
	return state;
}

void FetchLatest(CheckCallback done) {
	auto &state = CheckStatus();
	if (crl::now() < state.retryAfter) {
		done(std::nullopt, true);
		return;
	}
	state.callbacks.push_back(std::move(done));
	if (state.callbacks.size() > 1) {
		return;
	}
	state.lastAttempt = crl::now();
	const auto url = QUrl(u"https://api.github.com/repos/%1/releases/latest"_q
		.arg(QString::fromLatin1(kUpdateRepository)));
	auto request = Request(url);
	request.setRawHeader("Accept", "application/vnd.github+json");
	request.setRawHeader("Cache-Control", "no-cache");
	const auto reply = Manager()->get(request);
	QTimer::singleShot(kMetadataTimeout, reply, [=] {
		if (reply->isRunning()) {
			reply->abort();
		}
	});
	QObject::connect(reply, &QNetworkReply::finished, [=] {
		reply->deleteLater();
		const auto status = reply->attribute(
			QNetworkRequest::HttpStatusCodeAttribute).toInt();
		auto &state = CheckStatus();
		if (status == 403 || status == 429) {
			const auto retrySeconds = reply->rawHeader("Retry-After").toLongLong();
			const auto resetsAt = reply->rawHeader("X-RateLimit-Reset").toLongLong();
			const auto untilReset = (reply->rawHeader("X-RateLimit-Remaining") == "0")
				? resetsAt - base::unixtime::now()
				: 0;
			const auto seconds = std::clamp<int64>(
				std::max(retrySeconds, untilReset), 120, 86'400);
			state.retryAfter = crl::now() + seconds * 1000;
		}
		const auto callbacks = base::take(state.callbacks);
		auto release = std::optional<Release>();
		auto failed = false;
		if (status != 404) {
			if (reply->error() == QNetworkReply::NoError) {
				release = ParseRelease(reply->readAll());
			}
			failed = !release.has_value();
		}
		if (failed) {
			LOG(("Opal update check failed (HTTP %1).").arg(status));
		} else if (release) {
			LOG(("Opal update check found version %1.").arg(release->version));
		}
		for (const auto &callback : callbacks) {
			callback(release, failed);
		}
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
		if (state->file) {
			state->file->remove();
			state->file = nullptr;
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
#ifdef Q_OS_WIN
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
#elif defined Q_OS_LINUX
		const auto target = RunningAppImagePath();
		if (target.isEmpty() || !IsElfFile(path)) {
			QFile::remove(path);
			fail(Opal::Tr(u"The download is damaged. Try again later."_q));
			return;
		}
		const auto perms = QFile::permissions(target)
			| QFileDevice::ReadOwner
			| QFileDevice::WriteOwner
			| QFileDevice::ExeOwner
			| QFileDevice::ReadGroup
			| QFileDevice::ExeGroup
			| QFileDevice::ReadOther
			| QFileDevice::ExeOther;
		if (!QFile::setPermissions(path, perms)) {
			QFile::remove(path);
			fail(Opal::Tr(u"Could not save the update."_q));
			return;
		}
		const auto stagedNative = QFile::encodeName(path);
		const auto targetNative = QFile::encodeName(target);
		if (::rename(stagedNative.constData(), targetNative.constData()) != 0) {
			QFile::remove(path);
			fail(Opal::Tr(u"Could not save the update."_q));
			return;
		}
		auto args = QStringList{
			u"-c"_q,
			u"pid=\"$1\"; app=\"$2\"; shift 2; "
			u"i=0; while kill -0 \"$pid\" 2>/dev/null && [ \"$i\" -lt 150 ]; do "
			u"sleep 0.1; i=$((i+1)); done; "
			u"exec \"$app\" \"$@\""_q,
			u"opal-relaunch"_q,
			QString::number(QCoreApplication::applicationPid()),
			target,
		};
		const auto currentWorkDir = QDir(cWorkingDir()).absolutePath();
		const auto defaultWorkDir = QDir(psAppDataPath()).absolutePath();
		if (!currentWorkDir.isEmpty() && currentWorkDir != defaultWorkDir) {
			args << u"-workdir"_q << currentWorkDir;
		}
		auto process = QProcess();
		process.setProgram(u"/bin/sh"_q);
		process.setArguments(args);
		process.setProcessEnvironment(CleanAppImageEnvironment());
		process.setWorkingDirectory(QFileInfo(target).absolutePath());
		if (!process.startDetached()) {
			fail(Opal::Tr(u"Could not start the installer."_q));
			return;
		}
		Core::Quit();
#else
		QFile::remove(path);
		fail(Opal::Tr(u"Could not start the installer."_q));
#endif
	};
	const auto download = [=] {
		if (state->busy) {
			return;
		}
		state->busy = true;
#ifdef Q_OS_LINUX
		const auto appImage = RunningAppImagePath();
		const auto path = !appImage.isEmpty()
			? QFileInfo(appImage).dir().filePath(
				u".%1.update.%2.tmp"_q.arg(
					QFileInfo(appImage).fileName(),
					QString::number(QCoreApplication::applicationPid())))
			: (QStandardPaths::writableLocation(QStandardPaths::TempLocation)
				+ u"/"_q
				+ release.assetName);
#else
		const auto folder = QStandardPaths::writableLocation(
			QStandardPaths::TempLocation);
		const auto path = folder + u"/"_q + release.assetName;
#endif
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
			const auto writeOk = state->file->flush()
				&& (state->file->error() == QFileDevice::NoError);
#ifdef Q_OS_LINUX
			if (writeOk) {
				if (const auto fd = state->file->handle(); fd >= 0) {
					::fsync(fd);
				}
			}
#endif // Q_OS_LINUX
			state->file->close();
			if (!writeOk) {
				fail(Opal::Tr(u"Could not save the update."_q));
				return;
			}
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
	const auto skip = box->addRow(
		object_ptr<Ui::LinkButton>(
			box,
			Opal::Tr(u"Skip this version"_q)),
		st::boxRowPadding);
	skip->setClickedCallback([=] {
		SetStoredValue(kSkippedKey, version);
		ClearPending();
		box->closeBox();
	});
}

[[nodiscard]] QString &PresentedVersion() {
	static auto result = QString();
	return result;
}

void ShowUpdateBox(
		not_null<Window::SessionController*> controller,
		Release release) {
	PresentedVersion() = release.version;
	controller->show(Box(UpdateBox, controller, std::move(release)));
}

[[nodiscard]] bool FullWindowVisible(
		not_null<Window::SessionController*> controller) {
	const auto widget = controller->window().widget();
	return widget->isVisible() && !widget->isMinimized();
}

} // namespace

void ScheduleUpdateCheck(not_null<Window::SessionController*> controller) {
	struct Timers {
		base::Timer check;
		base::Timer popup;
		bool refreshOnShow = false;
	};
	const auto timers = controller->lifetime().make_state<Timers>();
	const auto weak = base::make_weak(controller);
	const auto present = [=] {
		const auto release = PendingRelease();
		if (!Enabled(Option::AutoUpdateCheck)
			|| cNoStartUpdate()
			|| Core::Quitting()
			|| !release->has_value()
			|| PresentedVersion() == (**release).version) {
			timers->popup.cancel();
		} else if (FullWindowVisible(controller)
			&& controller->window().widget()->isActiveWindow()
			&& !controller->window().locked()
			&& !controller->isLayerShown()) {
			timers->popup.cancel();
			ShowUpdateBox(controller, **release);
		} else if (FullWindowVisible(controller)
			&& controller->window().widget()->isActiveWindow()) {
			timers->popup.callOnce(kPopupRetryDelay);
		}
	};
	timers->popup.setCallback(present);

	const auto refresh = [=] {
		if (!Enabled(Option::AutoUpdateCheck)
			|| cNoStartUpdate()
			|| Core::Quitting()) {
			return;
		}
		const auto visible = FullWindowVisible(controller);
		const auto period = visible
			? kVisibleCheckPeriod
			: kBackgroundCheckPeriod;
		const auto &state = CheckStatus();
		const auto now = crl::now();
		const auto cooldown = (visible && base::take(timers->refreshOnShow))
			? kForegroundRefreshPeriod
			: period;
		const auto next = std::max(
			state.lastAttempt ? *state.lastAttempt + cooldown : now,
			state.retryAfter);
		if (next > now) {
			timers->refreshOnShow = (cooldown == kForegroundRefreshPeriod);
			timers->check.callOnce(next - now);
			return;
		}
		timers->check.callOnce(period);
		FetchLatest([=](std::optional<Release> release, bool failed) {
			if (!weak.get() || !Enabled(Option::AutoUpdateCheck)
				|| Core::Quitting() || failed) {
				return;
			}
			if (!release || !IsNewer(release->version, OpalVersionStr)
				|| StoredValue(kSkippedKey).toString() == release->version) {
				ClearPending();
				return;
			}
			SetPending(*release);
		});
	};
	timers->check.setCallback(refresh);

	PendingUpdateValue() | rpl::on_next([=] {
		timers->popup.callOnce(0);
	}, controller->lifetime());

	const auto widget = controller->window().widget();
	rpl::merge(
		Core::App().appDeactivatedValue() | rpl::skip(1) | rpl::to_empty,
		widget->events() | rpl::filter([](not_null<QEvent*> event) {
			return event->type() == QEvent::Show
				|| event->type() == QEvent::Hide
				|| event->type() == QEvent::WindowStateChange;
		}) | rpl::to_empty
	) | rpl::on_next([=] {
		if (!FullWindowVisible(controller) || !widget->isActiveWindow()) {
			timers->popup.cancel();
			return;
		}
		present();
		if (Enabled(Option::AutoUpdateCheck) && !cNoStartUpdate()) {
			timers->refreshOnShow = true;
			timers->check.callOnce(kFirstCheckDelay);
		}
	}, controller->lifetime());

	EnabledValue(Option::AutoUpdateCheck) | rpl::on_next([=](bool enabled) {
		if (enabled && !cNoStartUpdate()) {
			timers->check.callOnce(kFirstCheckDelay);
		} else {
			timers->check.cancel();
			timers->popup.cancel();
		}
	}, controller->lifetime());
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
			PresentedVersion() = release->version;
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
