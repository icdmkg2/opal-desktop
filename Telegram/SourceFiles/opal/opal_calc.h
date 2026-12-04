/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Ui {
class RpWidget;
class InputField;
} // namespace Ui

namespace Opal {

struct InlineResult {
	QString value; // What gets put into the field.
	QString label; // Small gray line under it.
};

// "2+2*3", "5 km", "70 f to c", "100 usd", "$20 to eur".
// Currency results need rates, they are requested on first use and
// `ratesUpdated` fires when they arrive.
[[nodiscard]] std::vector<InlineResult> EvaluateInline(const QString &text);
[[nodiscard]] rpl::producer<> InlineRatesUpdated();

// Shows the results in a small panel above `anchor` while typing.
void SetupInlineResults(
	not_null<Ui::RpWidget*> parent,
	not_null<Ui::RpWidget*> anchor,
	not_null<Ui::InputField*> field);

} // namespace Opal
