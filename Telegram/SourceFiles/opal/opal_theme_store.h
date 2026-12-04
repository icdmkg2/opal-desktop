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

// A gallery of .opaltheme looks: the ones built into Opal and the shared
// ones listed in themes/index.json of the Opal repository.
void ShowThemeStoreBox(not_null<Window::SessionController*> controller);

} // namespace Opal
