/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_snippets.h"

#include "opal/opal_data.h"
#include "opal/opal_palette.h"
#include "opal/opal_settings.h"
#include "ui/widgets/fields/input_field.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtGui/QTextBlock>
#include <QtGui/QTextCursor>
#include <QtWidgets/QTextEdit>

namespace Opal {
namespace {

const auto kKey = u"snippets"_q;

[[nodiscard]] bool IsKeyChar(QChar ch) {
	return ch.isLetterOrNumber() || ch == '_' || ch == '-';
}

[[nodiscard]] QString NormalizeKey(QString key) {
	key = key.trimmed();
	if (key.startsWith(';')) {
		key = key.mid(1);
	}
	for (const auto ch : key) {
		if (!IsKeyChar(ch)) {
			return QString();
		}
	}
	return key.toLower();
}

[[nodiscard]] std::optional<QString> Find(const QString &key) {
	const auto lower = key.toLower();
	for (const auto &snippet : Snippets()) {
		if (snippet.key == lower) {
			return snippet.text;
		}
	}
	return std::nullopt;
}

// Expands the ";key" that ends right before `position - 1` (the space or
// line break just typed).
void TryExpand(not_null<Ui::InputField*> field) {
	auto cursor = field->textCursor();
	if (cursor.hasSelection()) {
		return;
	}
	const auto block = cursor.block();
	const auto text = block.text();
	const auto inBlock = cursor.positionInBlock();
	if (inBlock < 3 || inBlock > text.size()) {
		return;
	}
	const auto typed = text[inBlock - 1];
	if (typed != ' ') {
		return;
	}
	auto start = inBlock - 2;
	while (start >= 0 && IsKeyChar(text[start])) {
		--start;
	}
	if (start < 0 || text[start] != ';' || start == inBlock - 2) {
		return;
	}
	if (start > 0 && !text[start - 1].isSpace()) {
		return;
	}
	const auto key = text.mid(start + 1, inBlock - start - 2);
	const auto found = Find(key);
	if (!found) {
		return;
	}
	const auto blockStart = block.position();
	cursor.setPosition(blockStart + start);
	cursor.setPosition(blockStart + inBlock, QTextCursor::KeepAnchor);
	cursor.insertText(*found + ' ');
	field->setTextCursor(cursor);
}

} // namespace

std::vector<Snippet> Snippets() {
	auto result = std::vector<Snippet>();
	for (const auto &value : StoredValue(kKey).toArray()) {
		const auto object = value.toObject();
		const auto key = NormalizeKey(object.value(u"key"_q).toString());
		const auto text = object.value(u"text"_q).toString();
		if (!key.isEmpty() && !text.isEmpty()) {
			result.push_back({ key, text });
		}
	}
	return result;
}

rpl::producer<> SnippetsChanged() {
	return StoredChanges(kKey);
}

void SetSnippets(std::vector<Snippet> snippets) {
	auto array = QJsonArray();
	auto keys = QStringList();
	for (const auto &snippet : snippets) {
		const auto key = NormalizeKey(snippet.key);
		if (key.isEmpty() || snippet.text.isEmpty() || keys.contains(key)) {
			continue;
		}
		keys.push_back(key);
		array.push_back(QJsonObject{
			{ u"key"_q, key },
			{ u"text"_q, snippet.text },
		});
	}
	SetStoredValue(kKey, array);
}

QString SnippetsToText() {
	auto lines = QStringList();
	for (const auto &snippet : Snippets()) {
		auto text = snippet.text;
		lines.push_back(snippet.key
			+ u" = "_q
			+ text.replace(QChar('\\'), u"\\\\"_q).replace(QChar('\n'), u"\\n"_q));
	}
	return lines.join('\n');
}

void SetSnippetsFromText(const QString &text) {
	auto snippets = std::vector<Snippet>();
	for (const auto &line : text.split('\n')) {
		const auto equals = line.indexOf('=');
		if (equals <= 0) {
			continue;
		}
		auto value = line.mid(equals + 1).trimmed();
		auto unescaped = QString();
		for (auto i = 0; i < value.size(); ++i) {
			if (value[i] == '\\' && i + 1 < value.size()) {
				const auto next = value[++i];
				unescaped.append((next == 'n') ? QChar('\n') : next);
			} else {
				unescaped.append(value[i]);
			}
		}
		snippets.push_back({ line.left(equals), unescaped });
	}
	SetSnippets(std::move(snippets));
}

void SetupSnippets(not_null<Ui::InputField*> field) {
	InstallCommandPaletteKey(field->rawTextEdit());
	const auto busy = field->lifetime().make_state<bool>(false);
	field->changes(
	) | rpl::filter([=] {
		return !*busy && Enabled(Option::Snippets);
	}) | rpl::on_next([=] {
		// Out of the change notification, the document is in flux there.
		crl::on_main(field, [=] {
			*busy = true;
			TryExpand(field);
			*busy = false;
		});
	}, field->lifetime());
}

} // namespace Opal
