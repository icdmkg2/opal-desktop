/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtGui/QImage>

namespace Ui {

// Opal: corner radius of round userpics, in percent of the size (0..50).
// 50 keeps them circles. Defined in ui/userpic_view.cpp.
void SetUserpicRoundness(int percent);
[[nodiscard]] int UserpicRoundness();
[[nodiscard]] bool UserpicIsCircle();
[[nodiscard]] QImage RoundUserpicImage(QImage image);

} // namespace Ui
