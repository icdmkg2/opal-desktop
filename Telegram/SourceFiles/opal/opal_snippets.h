/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Ui {
class InputField;
} // namespace Ui

namespace Opal {

struct Snippet {
	QString key; // Typed after ';', like ";addr".
	QString text;
};

[[nodiscard]] std::vector<Snippet> Snippets();
[[nodiscard]] rpl::producer<> SnippetsChanged();
void SetSnippets(std::vector<Snippet> snippets);

// "key = text" lines, as the settings box edits them.
[[nodiscard]] QString SnippetsToText();
void SetSnippetsFromText(const QString &text);

// Typing ";key" and a space or Enter puts the snippet in its place.
void SetupSnippets(not_null<Ui::InputField*> field);

} // namespace Opal
