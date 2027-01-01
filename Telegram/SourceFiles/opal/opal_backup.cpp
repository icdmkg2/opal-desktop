/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_backup.h"
#include "opal/opal_lang.h"

#include "base/unixtime.h"
#include "core/file_utilities.h"
#include "lang/lang_keys.h"
#include "opal/opal_colors.h"
#include "opal/opal_crypto.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"
#include "opal/opal_vault.h"
#include "opal/opal_version.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/fields/password_input.h"
#include "ui/widgets/labels.h"
#include "ui/ui_utility.h"
#include "window/window_session_controller.h"
#include "mainwindow.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>

namespace Opal {
namespace {

constexpr auto kBackupVersion = 2;
constexpr auto kMinPassword = 6;

// opal_data keys that never leave this PC.
[[nodiscard]] bool Private(const QString &key) {
	static const auto keys = base::flat_set<QString>{
		u"chat_code"_q,
		u"locked_chats"_q,
		u"recurring_messages"_q,
		// Legacy lists have no account identity on another device.
		u"ghost_chats"_q,
		u"ghost_except"_q,
		u"cloud_session"_q,
		u"cloud_user"_q,
		u"cloud_auto_on"_q,
		u"cloud_auto_every"_q,
		u"cloud_auto_vault"_q,
		u"cloud_auto_secret"_q,
		u"cloud_auto_last"_q,
		u"cloud_auto_status"_q,
		u"welcome_version"_q,
		u"last_seen_version"_q,
		u"update_checked_at"_q,
		u"update_skipped"_q,
	};
	return keys.contains(key);
}

[[nodiscard]] QString FileFilter() {
	return Opal::Tr(u"Opal backup (*.opalbackup);;Opal preferences (*.json);;"
		"All files (*.*)"_q);
}

} // namespace

QByteArray BuildBackup(BackupContents contents) {
	auto data = QJsonObject();
	const auto all = StoredAll();
	for (auto i = all.begin(); i != all.end(); ++i) {
		if (!Private(i.key())) {
			data.insert(i.key(), i.value());
		}
	}
	auto object = QJsonObject();
	object.insert(u"opal_backup"_q, kBackupVersion);
	object.insert(u"app_version"_q, QString::fromLatin1(OpalVersionStr));
	object.insert(u"created"_q, qint64(base::unixtime::now()));
	object.insert(
		u"settings"_q,
		QJsonDocument::fromJson(ExportJson()).object());
	object.insert(u"colors"_q, ExportCustomColors());
	object.insert(u"data"_q, data);
	if (contents.vault) {
		object.insert(u"vault"_q, VaultExport());
	}
	return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

RestoreResult RestoreBackup(const QByteArray &json) {
	auto error = QJsonParseError();
	const auto document = QJsonDocument::fromJson(json, &error);
	if (error.error != QJsonParseError::NoError || !document.isObject()) {
		return RestoreResult::NotBackup;
	}
	const auto object = document.object();
	if (!object.contains(u"opal_backup"_q)) {
		// A 1.1 preferences file is just the settings object.
		return ImportJson(json)
			? RestoreResult::Done
			: RestoreResult::NotBackup;
	}
	if (object.value(u"opal_backup"_q).toInt() > kBackupVersion) {
		return RestoreResult::NotBackup;
	}
	const auto settings = object.value(u"settings"_q).toObject();
	if (!settings.isEmpty()) {
		[[maybe_unused]] const auto ok = ImportJson(
			QJsonDocument(settings).toJson(QJsonDocument::Compact));
	}
	if (object.value(u"colors"_q).isObject()) {
		ImportCustomColors(object.value(u"colors"_q).toObject());
	}
	const auto data = object.value(u"data"_q).toObject();
	for (auto i = data.begin(); i != data.end(); ++i) {
		if (!Private(i.key())) {
			SetStoredValue(i.key(), i.value());
		}
	}
	if (object.value(u"vault"_q).isArray()) {
		VaultImport(object.value(u"vault"_q).toArray());
	}
	return RestoreResult::Done;
}

void AskBackupPassword(
		not_null<Window::SessionController*> controller,
		const QString &title,
		const QString &about,
		bool confirm,
		Fn<void(QString)> done) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(title));
		box->setWidth(st::boxWideWidth);
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(about),
			st::boxDividerLabel));
		// PasswordInput is a QLineEdit, not an RpWidget, so it can't be a
		// box row by itself: give it a holder that follows the row width.
		const auto addPassword = [&](const QString &placeholder) {
			const auto holder = box->addRow(object_ptr<Ui::RpWidget>(box));
			const auto field = Ui::CreateChild<Ui::PasswordInput>(
				holder,
				st::defaultInputField,
				rpl::single(placeholder));
			holder->resize(holder->width(), field->height());
			holder->widthValue() | rpl::on_next([=](int width) {
				field->resize(width, field->height());
				field->moveToLeft(0, 0);
			}, field->lifetime());
			return field;
		};
		const auto first = addPassword(Opal::Tr(u"Backup password"_q));
		const auto second = confirm
			? addPassword(Opal::Tr(u"Repeat the password"_q))
			: nullptr;
		const auto submit = [=] {
			const auto password = first->getLastText();
			if (password.size() < (confirm ? kMinPassword : 1)) {
				first->showError();
				return;
			} else if (second && second->getLastText() != password) {
				second->showError();
				return;
			}
			box->closeBox();
			done(password);
		};
		QObject::connect(first, &Ui::MaskedInputField::submitted, [=] {
			if (second) {
				second->setFocusFast();
			} else {
				submit();
			}
		});
		if (second) {
			QObject::connect(
				second,
				&Ui::MaskedInputField::submitted,
				submit);
		}
		box->setFocusCallback([=] { first->setFocusFast(); });
		box->addButton(rpl::single(Opal::Tr(u"Continue"_q)), submit);
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void SealBackupAsync(
		QString password,
		QByteArray plain,
		Fn<void(QByteArray envelope)> done) {
	crl::async([
		password = std::move(password),
		plain = std::move(plain),
		done = std::move(done)
	]() mutable {
		auto envelope = Crypto::SealWithPassword(password, plain);
		crl::on_main([done = std::move(done), envelope = std::move(envelope)] {
			done(envelope);
		});
	});
}

void OpenBackupAsync(
		QString password,
		QByteArray envelope,
		Fn<void(std::optional<QByteArray> plain)> done) {
	crl::async([
		password = std::move(password),
		envelope = std::move(envelope),
		done = std::move(done)
	]() mutable {
		auto plain = Crypto::OpenWithPassword(password, envelope);
		crl::on_main([done = std::move(done), plain = std::move(plain)] {
			done(plain);
		});
	});
}

void ExportBackupToFile(not_null<Window::SessionController*> controller) {
	const auto weak = base::make_weak(controller);
	const auto write = [=](QByteArray bytes, bool encrypted) {
		const auto strong = weak.get();
		if (!strong) {
			return;
		}
		FileDialog::GetWritePath(
			strong->widget().get(),
			Opal::Tr(u"Save Opal backup"_q),
			FileFilter(),
			u"opal-backup.opalbackup"_q,
			[=](QString &&path) {
				auto file = QSaveFile(path);
				const auto ok = file.open(QIODevice::WriteOnly)
					&& (file.write(bytes) == bytes.size())
					&& file.commit();
				if (const auto strong = weak.get()) {
					strong->showToast(!ok
						? Opal::Tr(u"Could not write the file."_q)
						: encrypted
						? Opal::Tr(u"Backup saved, locked with your password."_q)
						: Opal::Tr(u"Backup saved."_q));
				}
			});
	};
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Save a backup"_q)));
		box->setWidth(st::boxWideWidth);
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(Opal::Tr(u"Opal preferences, colors, snippets, bookmarks, "
				"folders and ghost chats in one file. Chat lock codes are "
				"never included."_q)),
			st::boxLabel));
		const auto vault = box->addRow(object_ptr<Ui::Checkbox>(
			box,
			Opal::Tr(u"Include the vault (%1 messages)"_q).arg(VaultCount()),
			true,
			st::defaultBoxCheckbox));
		const auto lock = box->addRow(object_ptr<Ui::Checkbox>(
			box,
			Opal::Tr(u"Lock the file with a password"_q),
			true,
			st::defaultBoxCheckbox));
		box->addButton(rpl::single(Opal::Tr(u"Save"_q)), [=] {
			const auto bytes = BuildBackup({ .vault = vault->checked() });
			const auto encrypt = lock->checked();
			box->closeBox();
			if (!encrypt) {
				write(bytes, false);
				return;
			}
			const auto strong = weak.get();
			if (!strong) {
				return;
			}
			AskBackupPassword(
				strong,
				Opal::Tr(u"Backup password"_q),
				Opal::Tr(u"The file is encrypted with this password. Without it "
					"the backup can't be opened, so keep it safe."_q),
				true,
				[=](QString password) {
					SealBackupAsync(password, bytes, [=](QByteArray sealed) {
						if (sealed.isEmpty()) {
							if (const auto strong = weak.get()) {
								strong->showToast(
									Opal::Tr(u"Could not encrypt the backup."_q));
							}
							return;
						}
						write(sealed, true);
					});
				});
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void ImportBackupFromFile(not_null<Window::SessionController*> controller) {
	const auto weak = base::make_weak(controller);
	const auto finish = [=](const QByteArray &plain) {
		if (const auto strong = weak.get()) {
			strong->showToast((RestoreBackup(plain) == RestoreResult::Done)
				? Opal::Tr(u"Backup restored."_q)
				: Opal::Tr(u"This file is not an Opal backup."_q));
		}
	};
	FileDialog::GetOpenPath(
		controller->widget().get(),
		Opal::Tr(u"Restore Opal backup"_q),
		FileFilter(),
		[=](FileDialog::OpenResult &&result) {
			auto bytes = result.remoteContent;
			if (bytes.isEmpty() && !result.paths.isEmpty()) {
				auto file = QFile(result.paths.front());
				if (file.open(QIODevice::ReadOnly)) {
					bytes = file.readAll();
				}
			}
			if (!Crypto::IsPasswordEnvelope(bytes)) {
				finish(bytes);
				return;
			}
			const auto strong = weak.get();
			if (!strong) {
				return;
			}
			AskBackupPassword(
				strong,
				Opal::Tr(u"Backup password"_q),
				Opal::Tr(u"This backup is locked. Enter the password it was saved "
					"with."_q),
				false,
				[=](QString password) {
					OpenBackupAsync(password, bytes, [=](
							std::optional<QByteArray> plain) {
						if (plain) {
							finish(*plain);
						} else if (const auto strong = weak.get()) {
							strong->showToast(
								Opal::Tr(u"Wrong password, or the file is damaged."_q));
						}
					});
				});
		});
}

} // namespace Opal
