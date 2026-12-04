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

// Asks for a folder and saves every photo, video, file, music, voice and
// GIF of the chat into it. Files show up in the Downloads section.
void DownloadAllMedia(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);

} // namespace Opal
