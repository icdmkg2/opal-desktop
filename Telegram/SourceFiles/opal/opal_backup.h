/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Preferences, colors, snippets, bookmarks, account-specific ghost chats,
// hidden chats and, optionally, the vault. Recurring schedules, lock codes,
// locked chats, the cloud session and update bookkeeping stay local.
struct BackupContents {
	bool vault = true;
};
[[nodiscard]] QByteArray BuildBackup(BackupContents contents = {});

enum class RestoreResult {
	Done,
	NotBackup,
};
// Merges: options, numbers and colors are replaced, stored lists are
// replaced key by key, vault entries are added to the ones already here.
// Also accepts 1.1 preference files (opal-preferences.json).
[[nodiscard]] RestoreResult RestoreBackup(const QByteArray &json);

// Asks for a password (twice when `confirm`) and derives keys off the main
// thread; `done` gets the password, never called on cancel.
void AskBackupPassword(
	not_null<Window::SessionController*> controller,
	const QString &title,
	const QString &about,
	bool confirm,
	Fn<void(QString)> done);

// Runs SealWithPassword / OpenWithPassword on a worker thread.
void SealBackupAsync(
	QString password,
	QByteArray plain,
	Fn<void(QByteArray envelope)> done);
void OpenBackupAsync(
	QString password,
	QByteArray envelope,
	Fn<void(std::optional<QByteArray> plain)> done);

// The settings page rows: save to a file (plain or with a password) and
// restore from one.
void ExportBackupToFile(not_null<Window::SessionController*> controller);
void ImportBackupFromFile(not_null<Window::SessionController*> controller);

} // namespace Opal
