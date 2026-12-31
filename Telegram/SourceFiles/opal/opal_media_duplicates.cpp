/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_media_duplicates.h"
#include "opal/opal_lang.h"

#include "core/file_utilities.h"
#include "mainwindow.h"
#include "ui/boxes/confirm_box.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QMimeDatabase>

#include <vector>

namespace Opal {
namespace {

struct Result {
	struct Duplicate {
		QString path;
		QString keepPath;
		QByteArray hash;
	};

	qint64 bytes = 0;
	std::vector<Duplicate> duplicates;
};

[[nodiscard]] bool IsMedia(const QFileInfo &info, const QMimeDatabase &database) {
	const auto mime = database.mimeTypeForFile(
		info,
		QMimeDatabase::MatchExtension).name();
	return mime.startsWith(u"audio/"_q)
		|| mime.startsWith(u"image/"_q)
		|| mime.startsWith(u"video/"_q);
}

[[nodiscard]] QByteArray HashFile(const QString &path) {
	auto file = QFile(path);
	if (!file.open(QIODevice::ReadOnly)) {
		return {};
	}
	auto hash = QCryptographicHash(QCryptographicHash::Sha256);
	while (!file.atEnd()) {
		hash.addData(file.read(1024 * 1024));
	}
	return hash.result();
}

[[nodiscard]] QString FormatBytes(qint64 bytes) {
	if (bytes < 1024) {
		return u"%1 B"_q.arg(bytes);
	} else if (bytes < 1024 * 1024) {
		return u"%1 KB"_q.arg(bytes / 1024);
	} else if (bytes < 1024 * 1024 * 1024) {
		return u"%1 MB"_q.arg(bytes / (1024 * 1024));
	}
	return u"%1 GB"_q.arg(bytes / (1024 * 1024 * 1024));
}

[[nodiscard]] Result Scan(const QString &folder) {
	auto result = Result();
	auto bySize = QHash<qint64, QStringList>();
	auto database = QMimeDatabase();
	auto iterator = QDirIterator(
		folder,
		QDir::Files | QDir::NoSymLinks,
		QDirIterator::Subdirectories);
	while (iterator.hasNext()) {
		const auto path = iterator.next();
		const auto info = iterator.fileInfo();
		if (IsMedia(info, database)) {
			bySize[info.size()].push_back(path);
		}
	}

	for (const auto &paths : bySize) {
		if (paths.size() < 2) {
			continue;
		}
		auto hashes = QHash<QByteArray, QString>();
		for (const auto &path : paths) {
			const auto hash = HashFile(path);
			if (hash.isEmpty()) {
				continue;
			} else if (hashes.contains(hash)) {
				result.duplicates.push_back({
					path,
					hashes.value(hash),
					hash,
				});
				result.bytes += QFileInfo(path).size();
			} else {
				hashes.insert(hash, path);
			}
		}
	}
	return result;
}

} // namespace

void FindAndRemoveDuplicateMedia(
		not_null<Window::SessionController*> controller) {
	const auto weak = base::make_weak(controller);
	FileDialog::GetFolder(
		controller->widget().get(),
		Opal::Tr(u"Select a folder to scan for duplicate media"_q),
		QString(),
		[=](QString &&folder) {
			if (folder.isEmpty()) {
				return;
			}
			const auto strong = weak.get();
			if (!strong) {
				return;
			}
			strong->showToast(Opal::Tr(u"Scanning for duplicate media…"_q));
			crl::async([weak, folder = std::move(folder)]() mutable {
				const auto result = Scan(folder);
				crl::on_main([weak, result] {
					const auto strong = weak.get();
					if (!strong) {
						return;
					}
					if (result.duplicates.empty()) {
						strong->showToast(Opal::Tr(u"No duplicate media found."_q));
						return;
					}
					strong->show(Ui::MakeConfirmBox({
						.text = Opal::Tr(
							u"Found %1 duplicate media files (%2). Delete them?"_q)
							.arg(int(result.duplicates.size()))
							.arg(FormatBytes(result.bytes)),
						.confirmed = [=](Fn<void()> close) {
							crl::async([
								weak,
								paths = result.duplicates,
								close = std::move(close)
							]() mutable {
								auto removed = 0;
								auto freed = qint64(0);
								for (const auto &duplicate : paths) {
									if (HashFile(duplicate.keepPath) != duplicate.hash
										|| HashFile(duplicate.path) != duplicate.hash) {
										continue;
									}
									const auto size = QFileInfo(duplicate.path).size();
									if (QFile::remove(duplicate.path)) {
										++removed;
										freed += size;
									}
								}
								crl::on_main([
									weak,
									removed,
									freed,
									close = std::move(close)
								]() mutable {
									close();
									if (const auto strong = weak.get()) {
										strong->showToast(
											Opal::Tr(
												u"Removed %1 duplicate media files and freed %2."_q)
											.arg(removed)
											.arg(FormatBytes(freed)));
									}
								});
							});
						},
						.confirmText = Opal::Tr(u"Delete"_q),
						.confirmStyle = &st::attentionBoxButton,
					}));
				});
			});
		});
}

} // namespace Opal
