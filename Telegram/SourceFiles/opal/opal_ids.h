/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class PeerData;

namespace Opal {

[[nodiscard]] QString PeerApiId(not_null<PeerData*> peer);

// Data center of the peer's profile photo, 0 when it has none.
[[nodiscard]] int PeerDcId(not_null<PeerData*> peer);

} // namespace Opal
