/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Ui {
class RpWidget;
} // namespace Ui

namespace Opal {

// Falling snow over the whole window while Option::SnowEffect is on.
void InstallSnow(not_null<Ui::RpWidget*> parent);

} // namespace Opal
