/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class PeerData;

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Reads the chat's history (up to a cap) and shows when people write
// (a weekday by hour heatmap), who writes most, the most used words and
// how fast each person answers. Everything is computed on this PC.
void ShowDeepStatsBox(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);

} // namespace Opal
