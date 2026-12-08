/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class QPainter;

namespace Ui {
class VerticalLayout;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Cloud backup on opal.orreinis.me. Backups are sealed here with the
// backup password (PBKDF2-SHA512 + AES-256-GCM) before upload; the server
// only ever stores the envelope.
//
// Linking: Opal asks the server for a one-time code, opens the Opal bot
// with it inside Telegram, and the user taps Start. The bot tells the
// server which Telegram account tapped it, and Opal picks up a session
// token. The token stays on this PC (opal_data "cloud_session") and is
// never part of a backup.
[[nodiscard]] bool CloudLinked();
[[nodiscard]] rpl::producer<bool> CloudLinkedValue();
[[nodiscard]] QString CloudUserName();

void CloudLink(not_null<Window::SessionController*> controller);
void CloudUnlink(not_null<Window::SessionController*> controller);
void CloudBackupNow(not_null<Window::SessionController*> controller);
void CloudRestore(not_null<Window::SessionController*> controller);
void CloudOpenAccountPage();

// At launch: asks to sign in to Opal Cloud when this PC isn't linked
// (unless the user said not to ask again), and checks for changelogs and
// announcements posted on opal.orreinis.me, then again every few hours.
// Neither ever blocks startup; network errors are silent.
void StartCloud(not_null<Window::SessionController*> controller);

// Changelogs and announcements already received, newest first.
void ShowAnnouncements(not_null<Window::SessionController*> controller);

// The Opal Cloud logo: a purple cloud with the Opal chat tail and sparkle,
// on a dark rounded tile with a soft glow. Fills the rect.
void PaintCloudBadge(QPainter &p, QRect rect, int radius);

// The "Cloud backup" block of the Opal settings page.
void AddCloudBackupSection(
	not_null<Ui::VerticalLayout*> container,
	not_null<Window::SessionController*> controller);

} // namespace Opal
