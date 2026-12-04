/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_ids.h"

#include "ui/image/image_location.h"

#include "data/data_peer.h"

namespace Opal {

QString PeerApiId(not_null<PeerData*> peer) {
	const auto id = peer->id;
	if (peerIsUser(id)) {
		return QString::number(peerToUser(id).bare);
	} else if (peerIsChat(id)) {
		return QString::number(-int64(peerToChat(id).bare));
	}
	return u"-100"_q + QString::number(peerToChannel(id).bare);
}

int PeerDcId(not_null<PeerData*> peer) {
	const auto location = peer->userpicLocation();
	const auto &file = location.file();
	if (const auto storage = std::get_if<StorageFileLocation>(&file.data)) {
		return storage->dcId();
	}
	return 0;
}

} // namespace Opal
