/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class HistoryItem;
class QJsonArray;

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// The message vault: copies of starred messages (text, entities, chat,
// sender, date, media label) kept in tdata/opal_vault.bin, sealed with
// AES-256-GCM. The vault key lives in tdata/opal_vault.key, protected by
// Windows DPAPI (the current Windows user). Copies survive the original
// being deleted or edited.
[[nodiscard]] bool IsInVault(not_null<HistoryItem*> item);
void ToggleVault(not_null<HistoryItem*> item);
[[nodiscard]] int VaultCount();
[[nodiscard]] rpl::producer<> VaultChanges();

// Wraps a small secret with Windows DPAPI (this Windows user only), for
// things that must run unattended, like scheduled cloud backups. Empty on
// failure.
[[nodiscard]] QByteArray ProtectForThisPc(const QByteArray &data);
[[nodiscard]] QByteArray UnprotectForThisPc(const QByteArray &data);

void ShowVaultBox(not_null<Window::SessionController*> controller);

// For backups: the plain records, and merging records back in (entries
// already in the vault are kept, new ones added).
[[nodiscard]] QJsonArray VaultExport();
void VaultImport(const QJsonArray &records);

} // namespace Opal
