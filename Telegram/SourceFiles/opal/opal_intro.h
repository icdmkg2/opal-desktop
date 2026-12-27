/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/object_ptr.h"

namespace Ui {
class RpWidget;
class MaskedInputField;
} // namespace Ui

namespace Opal {

// A rounded outline drawn under a sign-in field, which must be transparent
// and borderless. An optional label sits in a gap of the top border. The
// outline turns to the accent color while the field has focus.
void AddIntroFieldFrame(
	not_null<QWidget*> field,
	QString label = QString());

// The app icon on a soft accent glow, for the top of a sign-in step.
[[nodiscard]] object_ptr<Ui::RpWidget> CreateIntroPhoneEmoji(QWidget *parent);

// The cloud password monkey: eyes open while the password is hidden
// behind dots, covered while it is shown as plain text.
struct IntroMonkey {
	object_ptr<Ui::RpWidget> widget = { nullptr };
	Fn<void(bool typing, bool shown)> update;
};
[[nodiscard]] IntroMonkey CreateIntroMonkey(QWidget *parent);

// An eye button inside the right end of a password field that switches
// between dots and plain text.
void AddPasswordEye(
	not_null<Ui::MaskedInputField*> field,
	Fn<void(bool shown)> changed);

} // namespace Opal
