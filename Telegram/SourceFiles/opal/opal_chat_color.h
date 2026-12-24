/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class PeerData;

namespace Ui {
class ChatTheme;
class RpWidget;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// The color of outgoing bubbles in one chat, kept on this computer.
[[nodiscard]] std::optional<QColor> ChatColor(not_null<const PeerData*> peer);
void SetChatColor(
	not_null<const PeerData*> peer,
	std::optional<QColor> color);
void ShowChatColorBox(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);

// The theme of the chat with its own bubble color, if it has one.
[[nodiscard]] rpl::producer<std::shared_ptr<Ui::ChatTheme>> ChatColoredTheme(
	not_null<PeerData*> peer,
	rpl::producer<std::shared_ptr<Ui::ChatTheme>> theme);

// A row of round color samples. `selected` is ringed, -1 for none.
[[nodiscard]] object_ptr<Ui::RpWidget> MakeColorSamples(
	QWidget *parent,
	std::vector<QColor> colors,
	rpl::producer<int> selected,
	Fn<void(int)> chosen);

} // namespace Opal
