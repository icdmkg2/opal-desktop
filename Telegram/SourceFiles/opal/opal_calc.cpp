/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_calc.h"
#include "opal/opal_lang.h"

#include "opal/opal_settings.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/widgets/fields/input_field.h"
#include "styles/style_basic.h"

#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

#include <cmath>
#include <numbers>

namespace Opal {
namespace {

constexpr auto kMaxInput = 160;
constexpr auto kRatesLifetime = crl::time(6 * 60 * 60 * 1000);
constexpr auto kRatesRetry = crl::time(60 * 1000);
constexpr auto kRadius = 12;
constexpr auto kSkip = 8;
constexpr auto kPadding = 12;

// ---- Number formatting -------------------------------------------------

[[nodiscard]] QString StripZeros(QString value) {
	if (value.contains('.')) {
		while (value.endsWith('0')) {
			value.chop(1);
		}
		if (value.endsWith('.')) {
			value.chop(1);
		}
	}
	return value;
}

[[nodiscard]] QString FormatNumber(double value, int maxDecimals = 10) {
	if (!std::isfinite(value)) {
		return QString();
	}
	const auto magnitude = std::abs(value);
	if (magnitude >= 1e15 || (magnitude > 0. && magnitude < 1e-9)) {
		return QString::number(value, 'g', 10);
	}
	// Keep about 12 significant digits, so 0.1 + 0.2 shows 0.3.
	const auto rounded = QString::number(value, 'g', 12).toDouble();
	const auto locale = QLocale(QLocale::English);
	auto result = StripZeros(locale.toString(rounded, 'f', maxDecimals));
	if (result == u"-0"_q) {
		result = u"0"_q;
	}
	return result;
}

// ---- Calculator --------------------------------------------------------

class Parser final {
public:
	explicit Parser(const QString &text) : _text(text) {
	}

	[[nodiscard]] std::optional<double> parse() {
		auto result = expression();
		skipSpaces();
		if (!result || _failed || _position != _text.size()) {
			return std::nullopt;
		}
		return result;
	}

	[[nodiscard]] bool hadOperation() const {
		return _operations > 0;
	}

private:
	void skipSpaces() {
		while (_position < _text.size() && _text[_position].isSpace()) {
			++_position;
		}
	}
	[[nodiscard]] QChar peek() {
		skipSpaces();
		return (_position < _text.size()) ? _text[_position] : QChar();
	}
	bool take(QChar ch) {
		if (peek() == ch) {
			++_position;
			return true;
		}
		return false;
	}

	std::optional<double> expression() {
		auto left = term();
		while (left) {
			if (take('+')) {
				const auto right = term();
				if (!right) return std::nullopt;
				left = *left + *right;
				++_operations;
			} else if (take('-')) {
				const auto right = term();
				if (!right) return std::nullopt;
				left = *left - *right;
				++_operations;
			} else {
				break;
			}
		}
		return left;
	}

	std::optional<double> term() {
		auto left = power();
		while (left) {
			if (take('*')) {
				const auto right = power();
				if (!right) return std::nullopt;
				left = *left * *right;
				++_operations;
			} else if (take('/')) {
				const auto right = power();
				if (!right || *right == 0.) return std::nullopt;
				left = *left / *right;
				++_operations;
			} else {
				break;
			}
		}
		return left;
	}

	std::optional<double> power() {
		auto base = unary();
		if (base && take('^')) {
			const auto exponent = power(); // Right associative.
			if (!exponent) return std::nullopt;
			++_operations;
			return std::pow(*base, *exponent);
		}
		return base;
	}

	std::optional<double> unary() {
		if (take('-')) {
			const auto value = unary();
			return value ? std::optional<double>(-*value) : std::nullopt;
		} else if (take('+')) {
			return unary();
		}
		return postfix();
	}

	std::optional<double> postfix() {
		auto value = primary();
		while (value) {
			if (take('%')) {
				value = *value / 100.;
				++_operations;
			} else if (take('!')) {
				if (*value < 0 || *value > 170 || *value != std::floor(*value)) {
					return std::nullopt;
				}
				auto result = 1.;
				for (auto i = 2; i <= int(*value); ++i) {
					result *= i;
				}
				value = result;
				++_operations;
			} else {
				break;
			}
		}
		return value;
	}

	std::optional<double> primary() {
		const auto ch = peek();
		if (ch.isDigit() || ch == '.') {
			return number();
		} else if (take('(')) {
			const auto value = expression();
			if (!value || !take(')')) return std::nullopt;
			return value;
		} else if (ch.isLetter()) {
			return function();
		}
		return std::nullopt;
	}

	std::optional<double> number() {
		const auto start = _position;
		auto dot = false;
		while (_position < _text.size()) {
			const auto ch = _text[_position];
			if (ch.isDigit()) {
				++_position;
			} else if (ch == '.' && !dot) {
				dot = true;
				++_position;
			} else {
				break;
			}
		}
		const auto part = _text.mid(start, _position - start);
		// "050" looks like a phone number or a date, not math.
		if (part.size() > 1 && part[0] == '0' && part[1].isDigit()) {
			_failed = true;
			return std::nullopt;
		}
		auto ok = false;
		const auto value = part.toDouble(&ok);
		return ok ? std::optional<double>(value) : std::nullopt;
	}

	std::optional<double> function() {
		const auto start = _position;
		while (_position < _text.size() && _text[_position].isLetter()) {
			++_position;
		}
		const auto name = _text.mid(start, _position - start);
		if (name == u"pi"_q || name == QString(QChar(0x03C0))) {
			return std::numbers::pi;
		} else if (name == u"e"_q) {
			return std::numbers::e;
		}
		using Fn = double(*)(double);
		static const auto functions = base::flat_map<QString, Fn>{
			{ u"sqrt"_q, [](double v) { return std::sqrt(v); } },
			{ u"abs"_q, [](double v) { return std::abs(v); } },
			{ u"ln"_q, [](double v) { return std::log(v); } },
			{ u"log"_q, [](double v) { return std::log10(v); } },
			{ u"sin"_q, [](double v) { return std::sin(v * std::numbers::pi / 180.); } },
			{ u"cos"_q, [](double v) { return std::cos(v * std::numbers::pi / 180.); } },
			{ u"tan"_q, [](double v) { return std::tan(v * std::numbers::pi / 180.); } },
			{ u"round"_q, [](double v) { return std::round(v); } },
			{ u"floor"_q, [](double v) { return std::floor(v); } },
			{ u"ceil"_q, [](double v) { return std::ceil(v); } },
		};
		const auto i = functions.find(name);
		if (i == end(functions) || !take('(')) {
			return std::nullopt;
		}
		const auto value = expression();
		if (!value || !take(')')) {
			return std::nullopt;
		}
		++_operations;
		return i->second(*value);
	}

	const QString _text;
	int _position = 0;
	int _operations = 0;
	bool _failed = false;

};

[[nodiscard]] QString NormalizeMath(QString text) {
	text = text.trimmed().toLower();
	text.replace(QChar(0x00D7), '*'); // ×
	text.replace(QChar(0x00F7), '/'); // ÷
	text.replace(QChar(0x2212), '-'); // −
	text.replace(QChar(0x221A), u"sqrt"_q); // √
	// "3x4" means 3 * 4.
	static const auto times = QRegularExpression(u"(?<=[\\d)])\\s*x\\s*(?=[\\d(])"_q);
	text.replace(times, u"*"_q);
	// Thousands separators: 1,000,000.
	static const auto thousands = QRegularExpression(u"(?<=\\d),(?=\\d{3}(\\D|$))"_q);
	text.replace(thousands, QString());
	text.replace(',', '.');
	if (text.endsWith('=')) {
		text.chop(1);
	}
	return text.trimmed();
}

[[nodiscard]] std::optional<InlineResult> EvaluateMath(const QString &text) {
	const auto normalized = NormalizeMath(text);
	static const auto allowed = QRegularExpression(
		u"^[0-9a-z.+\\-*/^%!()\\s\\x{03C0}]+$"_q);
	if (normalized.isEmpty()
		|| !allowed.match(normalized).hasMatch()
		|| !normalized.contains(QRegularExpression(u"\\d"_q))) {
		return std::nullopt;
	}
	auto parser = Parser(normalized);
	const auto value = parser.parse();
	if (!value || !parser.hadOperation() || !std::isfinite(*value)) {
		return std::nullopt;
	}
	const auto formatted = FormatNumber(*value);
	if (formatted.isEmpty()) {
		return std::nullopt;
	}
	return InlineResult{ formatted, Opal::Tr(u"Calculator"_q) };
}

// ---- Units -------------------------------------------------------------

enum class Category {
	Length,
	Mass,
	Volume,
	Speed,
	Data,
	Time,
	Area,
	Temperature,
};

struct Unit {
	QString id;
	QString title;
	Category category = Category::Length;
	double factor = 1.; // To the category base unit.
	QString defaultTarget;
	std::vector<QString> aliases;
};

[[nodiscard]] const std::vector<Unit> &Units() {
	static const auto result = std::vector<Unit>{
		{ "mm", "mm", Category::Length, 0.001, "in", { "mm", "millimeter", "millimeters", "millimetre", "millimetres" } },
		{ "cm", "cm", Category::Length, 0.01, "in", { "cm", "centimeter", "centimeters", "centimetre", "centimetres" } },
		{ "m", "m", Category::Length, 1., "ft", { "m", "meter", "meters", "metre", "metres" } },
		{ "km", "km", Category::Length, 1000., "mi", { "km", "kilometer", "kilometers", "kilometre", "kilometres" } },
		{ "in", "in", Category::Length, 0.0254, "cm", { "in", "inch", "inches", "\"" } },
		{ "ft", "ft", Category::Length, 0.3048, "m", { "ft", "foot", "feet", "'" } },
		{ "yd", "yd", Category::Length, 0.9144, "m", { "yd", "yard", "yards" } },
		{ "mi", "mi", Category::Length, 1609.344, "km", { "mi", "mile", "miles" } },

		{ "mg", "mg", Category::Mass, 1e-6, "g", { "mg", "milligram", "milligrams" } },
		{ "g", "g", Category::Mass, 0.001, "oz", { "g", "gram", "grams", "gr" } },
		{ "kg", "kg", Category::Mass, 1., "lb", { "kg", "kilogram", "kilograms", "kilo", "kilos", "kgs" } },
		{ "t", "t", Category::Mass, 1000., "lb", { "t", "ton", "tons", "tonne", "tonnes" } },
		{ "oz", "oz", Category::Mass, 0.028349523125, "g", { "oz", "ounce", "ounces" } },
		{ "lb", "lb", Category::Mass, 0.45359237, "kg", { "lb", "lbs", "pound", "pounds" } },
		{ "st", "st", Category::Mass, 6.35029318, "kg", { "st", "stone", "stones" } },

		{ "ml", "ml", Category::Volume, 0.001, "fl oz", { "ml", "milliliter", "milliliters", "millilitre", "millilitres" } },
		{ "l", "l", Category::Volume, 1., "gal", { "l", "liter", "liters", "litre", "litres" } },
		{ "gal", "gal", Category::Volume, 3.785411784, "l", { "gal", "gallon", "gallons" } },
		{ "qt", "qt", Category::Volume, 0.946352946, "l", { "qt", "quart", "quarts" } },
		{ "pt", "pt", Category::Volume, 0.473176473, "l", { "pt", "pint", "pints" } },
		{ "fl oz", "fl oz", Category::Volume, 0.0295735295625, "ml", { "fl oz", "floz", "fluid ounce", "fluid ounces" } },
		{ "cup", "cups", Category::Volume, 0.2365882365, "ml", { "cup", "cups" } },

		{ "m/s", "m/s", Category::Speed, 1., "km/h", { "m/s", "mps" } },
		{ "km/h", "km/h", Category::Speed, 1. / 3.6, "mph", { "km/h", "kmh", "kph", "kmph" } },
		{ "mph", "mph", Category::Speed, 0.44704, "km/h", { "mph", "mi/h" } },
		{ "kn", "kn", Category::Speed, 0.514444, "km/h", { "kn", "knot", "knots" } },

		{ "B", "B", Category::Data, 1., "KB", { "b", "byte", "bytes" } },
		{ "KB", "KB", Category::Data, 1024., "MB", { "kb", "kilobyte", "kilobytes" } },
		{ "MB", "MB", Category::Data, 1048576., "GB", { "mb", "megabyte", "megabytes" } },
		{ "GB", "GB", Category::Data, 1073741824., "MB", { "gb", "gigabyte", "gigabytes" } },
		{ "TB", "TB", Category::Data, 1099511627776., "GB", { "tb", "terabyte", "terabytes" } },

		{ "ms", "ms", Category::Time, 0.001, "s", { "ms", "millisecond", "milliseconds" } },
		{ "s", "s", Category::Time, 1., "min", { "s", "sec", "secs", "second", "seconds" } },
		{ "min", "min", Category::Time, 60., "h", { "min", "mins", "minute", "minutes" } },
		{ "h", "h", Category::Time, 3600., "min", { "h", "hr", "hrs", "hour", "hours" } },
		{ "d", "days", Category::Time, 86400., "h", { "d", "day", "days" } },
		{ "wk", "weeks", Category::Time, 604800., "d", { "wk", "week", "weeks" } },

		{ "m2", "m²", Category::Area, 1., "ft2", { "m2", "m²", "sqm", "sq m" } },
		{ "km2", "km²", Category::Area, 1e6, "ha", { "km2", "km²", "sq km" } },
		{ "ha", "ha", Category::Area, 1e4, "acre", { "ha", "hectare", "hectares" } },
		{ "acre", "acres", Category::Area, 4046.8564224, "ha", { "acre", "acres" } },
		{ "ft2", "ft²", Category::Area, 0.09290304, "m2", { "ft2", "ft²", "sqft", "sq ft" } },

		{ "C", "°C", Category::Temperature, 1., "F", { "c", "°c", "celsius" } },
		{ "F", "°F", Category::Temperature, 1., "C", { "f", "°f", "fahrenheit" } },
		{ "K", "K", Category::Temperature, 1., "C", { "k", "kelvin" } },
	};
	return result;
}

[[nodiscard]] const Unit *FindUnit(const QString &name) {
	const auto lower = name.trimmed().toLower();
	for (const auto &unit : Units()) {
		for (const auto &alias : unit.aliases) {
			if (alias == lower) {
				return &unit;
			}
		}
	}
	return nullptr;
}

[[nodiscard]] const Unit *FindUnitById(const QString &id) {
	for (const auto &unit : Units()) {
		if (unit.id == id) {
			return &unit;
		}
	}
	return nullptr;
}

[[nodiscard]] double ToKelvin(const Unit &unit, double value) {
	return (unit.id == u"C"_q)
		? (value + 273.15)
		: (unit.id == u"F"_q)
		? ((value - 32.) * 5. / 9. + 273.15)
		: value;
}

[[nodiscard]] double FromKelvin(const Unit &unit, double value) {
	return (unit.id == u"C"_q)
		? (value - 273.15)
		: (unit.id == u"F"_q)
		? ((value - 273.15) * 9. / 5. + 32.)
		: value;
}

[[nodiscard]] double Convert(const Unit &from, const Unit &to, double value) {
	if (from.category == Category::Temperature) {
		return FromKelvin(to, ToKelvin(from, value));
	}
	return value * from.factor / to.factor;
}

[[nodiscard]] std::optional<double> ParseAmount(QString text) {
	text = text.trimmed();
	text.remove(QRegularExpression(u"(?<=\\d)[,\\s](?=\\d{3}(\\D|$))"_q));
	text.replace(',', '.');
	auto ok = false;
	const auto value = text.toDouble(&ok);
	return ok ? std::optional<double>(value) : std::nullopt;
}

[[nodiscard]] std::optional<InlineResult> EvaluateUnits(const QString &text) {
	static const auto pattern = QRegularExpression(
		u"^\\s*(-?\\d[\\d,. ]*)\\s*([^\\d\\s][^\\d]*?)"
		"(?:\\s+(?:to|in|into|->|=)\\s+([^\\d]+?))?\\s*$"_q,
		QRegularExpression::CaseInsensitiveOption);
	const auto match = pattern.match(text);
	if (!match.hasMatch()) {
		return std::nullopt;
	}
	const auto amount = ParseAmount(match.captured(1));
	const auto from = FindUnit(match.captured(2));
	if (!amount || !from) {
		return std::nullopt;
	}
	const auto targetName = match.captured(3);
	const auto to = targetName.isEmpty()
		? FindUnitById(from->defaultTarget)
		: FindUnit(targetName);
	if (!to || to == from || to->category != from->category) {
		return std::nullopt;
	}
	const auto value = Convert(*from, *to, *amount);
	const auto formatted = FormatNumber(value, 4);
	if (formatted.isEmpty()) {
		return std::nullopt;
	}
	return InlineResult{
		formatted + ' ' + to->title,
		FormatNumber(*amount) + ' ' + from->title + u" in "_q + to->title,
	};
}

// ---- Currency ----------------------------------------------------------

struct Rates {
	base::flat_map<QString, double> perUsd;
	crl::time loaded = 0;
	crl::time requested = 0;
	bool loading = false;
	rpl::event_stream<> updated;
	QNetworkAccessManager *manager = nullptr; // Owned by the app.
};

[[nodiscard]] Rates &CurrentRates() {
	static auto result = Rates();
	return result;
}

void RequestRates() {
	auto &rates = CurrentRates();
	const auto now = crl::now();
	if (rates.loading
		|| (rates.loaded && now - rates.loaded < kRatesLifetime)
		|| (rates.requested && now - rates.requested < kRatesRetry)) {
		return;
	}
	rates.loading = true;
	rates.requested = now;
	if (!rates.manager) {
		rates.manager = new QNetworkAccessManager(
			QCoreApplication::instance());
	}
	// Free endpoint, no key and nothing about the user is sent.
	const auto reply = rates.manager->get(QNetworkRequest(
		QUrl(u"https://open.er-api.com/v6/latest/USD"_q)));
	QObject::connect(reply, &QNetworkReply::finished, [=] {
		auto &rates = CurrentRates();
		rates.loading = false;
		reply->deleteLater();
		if (reply->error() != QNetworkReply::NoError) {
			return;
		}
		const auto document = QJsonDocument::fromJson(reply->readAll());
		const auto list = document.object().value(u"rates"_q).toObject();
		if (list.isEmpty()) {
			return;
		}
		rates.perUsd.clear();
		for (auto i = list.begin(); i != list.end(); ++i) {
			const auto value = i.value().toDouble();
			if (value > 0.) {
				rates.perUsd.emplace(i.key().toUpper(), value);
			}
		}
		rates.loaded = crl::now();
		rates.updated.fire({});
	});
}

[[nodiscard]] QString CurrencyCode(QString text) {
	text = text.trimmed();
	static const auto symbols = base::flat_map<QString, QString>{
		{ u"$"_q, u"USD"_q },
		{ QString(QChar(0x20AC)), u"EUR"_q },
		{ QString(QChar(0x00A3)), u"GBP"_q },
		{ QString(QChar(0x20AA)), u"ILS"_q },
		{ QString(QChar(0x00A5)), u"JPY"_q },
		{ QString(QChar(0x20BD)), u"RUB"_q },
		{ QString(QChar(0x20B4)), u"UAH"_q },
		{ QString(QChar(0x20B9)), u"INR"_q },
		{ QString(QChar(0x20BA)), u"TRY"_q },
		{ u"nis"_q, u"ILS"_q },
		{ u"shekel"_q, u"ILS"_q },
		{ u"shekels"_q, u"ILS"_q },
		{ u"dollar"_q, u"USD"_q },
		{ u"dollars"_q, u"USD"_q },
		{ u"euro"_q, u"EUR"_q },
		{ u"euros"_q, u"EUR"_q },
	};
	const auto i = symbols.find(text.toLower());
	if (i != end(symbols)) {
		return i->second;
	}
	if (text.size() == 3
		&& text[0].isLetter()
		&& text[1].isLetter()
		&& text[2].isLetter()) {
		return text.toUpper();
	}
	return QString();
}

[[nodiscard]] bool KnownCurrency(const QString &code) {
	const auto &rates = CurrentRates();
	if (!rates.perUsd.empty()) {
		return rates.perUsd.contains(code);
	}
	static const auto common = base::flat_set<QString>{
		"USD", "EUR", "GBP", "ILS", "JPY", "CNY", "RUB", "UAH", "INR",
		"CAD", "AUD", "CHF", "SEK", "NOK", "PLN", "TRY", "BRL", "MXN",
		"KRW", "AED", "SAR", "CZK", "HUF", "DKK", "SGD", "HKD", "NZD",
		"ZAR", "THB", "KZT", "BYN", "GEL", "EGP",
	};
	return common.contains(code);
}

[[nodiscard]] QString DefaultTargetCurrency(const QString &from) {
	const auto local = QLocale::system().currencySymbol(
		QLocale::CurrencyIsoCode).toUpper();
	if (!local.isEmpty() && local != from && KnownCurrency(local)) {
		return local;
	}
	return (from == u"USD"_q) ? u"EUR"_q : u"USD"_q;
}

[[nodiscard]] std::optional<InlineResult> EvaluateCurrency(
		const QString &text) {
	static const auto amountFirst = QRegularExpression(
		u"^\\s*(-?\\d[\\d,. ]*)\\s*([^\\d\\s]{1,7})"
		"(?:\\s+(?:to|in|into|->|=)\\s+([^\\d\\s]{1,7}))?\\s*$"_q,
		QRegularExpression::CaseInsensitiveOption);
	static const auto symbolFirst = QRegularExpression(
		u"^\\s*([^\\d\\s\\-]{1,3})\\s*(\\d[\\d,. ]*)"
		"(?:\\s+(?:to|in|into|->|=)\\s+([^\\d\\s]{1,7}))?\\s*$"_q,
		QRegularExpression::CaseInsensitiveOption);
	auto amountText = QString();
	auto fromText = QString();
	auto toText = QString();
	if (const auto match = amountFirst.match(text); match.hasMatch()) {
		amountText = match.captured(1);
		fromText = match.captured(2);
		toText = match.captured(3);
	} else if (const auto match = symbolFirst.match(text); match.hasMatch()) {
		fromText = match.captured(1);
		amountText = match.captured(2);
		toText = match.captured(3);
	} else {
		return std::nullopt;
	}
	const auto amount = ParseAmount(amountText);
	const auto from = CurrencyCode(fromText);
	if (!amount || from.isEmpty() || !KnownCurrency(from)) {
		return std::nullopt;
	}
	const auto to = toText.isEmpty()
		? DefaultTargetCurrency(from)
		: CurrencyCode(toText);
	if (to.isEmpty() || to == from || !KnownCurrency(to)) {
		return std::nullopt;
	}
	auto &rates = CurrentRates();
	RequestRates();
	const auto fromRate = rates.perUsd.find(from);
	const auto toRate = rates.perUsd.find(to);
	if (fromRate == end(rates.perUsd) || toRate == end(rates.perUsd)) {
		return std::nullopt;
	}
	const auto value = *amount / fromRate->second * toRate->second;
	const auto locale = QLocale(QLocale::English);
	return InlineResult{
		locale.toString(value, 'f', 2) + ' ' + to,
		FormatNumber(*amount) + ' ' + from + u" in "_q + to
			+ u" · open.er-api.com"_q,
	};
}

// ---- Panel -------------------------------------------------------------

class Panel final : public Ui::RpWidget {
public:
	Panel(QWidget *parent, not_null<Ui::InputField*> field);

	void setResults(std::vector<InlineResult> results);

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	[[nodiscard]] int rowHeight() const;
	[[nodiscard]] int rowAt(QPoint point) const;
	void choose(int index);

	const not_null<Ui::InputField*> _field;
	std::vector<InlineResult> _results;
	int _selected = -1;

};

Panel::Panel(QWidget *parent, not_null<Ui::InputField*> field)
: RpWidget(parent)
, _field(field) {
	setMouseTracking(true);
	setCursor(style::cur_pointer);
	hide();
}

int Panel::rowHeight() const {
	return kPadding
		+ st::semiboldFont->height
		+ 2
		+ st::normalFont->height
		+ kPadding;
}

void Panel::setResults(std::vector<InlineResult> results) {
	_results = std::move(results);
	_selected = -1;
	if (_results.empty()) {
		hide();
		return;
	}
	auto width = 0;
	for (const auto &result : _results) {
		width = std::max({
			width,
			st::semiboldFont->width(result.value),
			st::normalFont->width(result.label),
		});
	}
	resize(
		std::clamp(width + 2 * kPadding, 180, 420),
		int(_results.size()) * rowHeight() + 2);
	update();
	show();
	raise();
}

int Panel::rowAt(QPoint point) const {
	if (!rect().contains(point)) {
		return -1;
	}
	const auto index = (point.y() - 1) / rowHeight();
	return (index >= 0 && index < int(_results.size())) ? index : -1;
}

void Panel::mouseMoveEvent(QMouseEvent *e) {
	const auto index = rowAt(e->pos());
	if (_selected != index) {
		_selected = index;
		update();
	}
}

void Panel::leaveEventHook(QEvent *e) {
	if (_selected >= 0) {
		_selected = -1;
		update();
	}
}

void Panel::mousePressEvent(QMouseEvent *e) {
	if (e->button() == Qt::LeftButton) {
		choose(rowAt(e->pos()));
	}
}

void Panel::choose(int index) {
	if (index < 0 || index >= int(_results.size())) {
		return;
	}
	const auto value = _results[index].value;
	_field->setTextWithTags({ value, {} });
	_field->setCursorPosition(int(value.size()));
	_field->setFocus();
}

void Panel::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto outer = QRectF(rect()).marginsRemoved({ 0.5, 0.5, 0.5, 0.5 });
	auto path = QPainterPath();
	path.addRoundedRect(outer, kRadius, kRadius);
	p.setPen(QPen(st::shadowFg->c, 1.));
	p.setBrush(st::windowBg);
	p.drawPath(path);
	p.setClipPath(path);
	const auto height = rowHeight();
	for (auto i = 0; i != int(_results.size()); ++i) {
		const auto top = 1 + i * height;
		if (i == _selected) {
			p.fillRect(QRect(0, top, width(), height), st::windowBgOver);
		}
		p.setPen(st::windowFg);
		p.setFont(st::semiboldFont);
		p.drawText(
			kPadding,
			top + kPadding + st::semiboldFont->ascent,
			st::semiboldFont->elided(_results[i].value, width() - 2 * kPadding));
		p.setPen(st::windowSubTextFg);
		p.setFont(st::normalFont);
		p.drawText(
			kPadding,
			top + kPadding + st::semiboldFont->height + 2 + st::normalFont->ascent,
			st::normalFont->elided(_results[i].label, width() - 2 * kPadding));
	}
}

} // namespace

std::vector<InlineResult> EvaluateInline(const QString &text) {
	auto result = std::vector<InlineResult>();
	if (text.isEmpty()
		|| text.size() > kMaxInput
		|| text.contains('\n')
		|| !Enabled(Option::InlineResults)) {
		return result;
	}
	if (Enabled(Option::InlineCalculator)) {
		if (auto math = EvaluateMath(text)) {
			result.push_back(std::move(*math));
			return result;
		}
	}
	if (Enabled(Option::InlineUnits)) {
		if (auto units = EvaluateUnits(text)) {
			result.push_back(std::move(*units));
			return result;
		}
	}
	if (Enabled(Option::InlineCurrency)) {
		if (auto currency = EvaluateCurrency(text)) {
			result.push_back(std::move(*currency));
		}
	}
	return result;
}

rpl::producer<> InlineRatesUpdated() {
	return CurrentRates().updated.events();
}

void SetupInlineResults(
		not_null<Ui::RpWidget*> parent,
		not_null<Ui::RpWidget*> anchor,
		not_null<Ui::InputField*> field) {
	const auto panel = field->lifetime().make_state<
		base::unique_qptr<Panel>
	>(base::make_unique_q<Panel>(parent.get(), field))->get();

	const auto place = [=] {
		const auto geometry = anchor->geometry();
		panel->move(
			geometry.x() + kPadding + kSkip,
			geometry.y() - panel->height() - kSkip);
	};
	const auto refresh = [=] {
		const auto text = field->getLastText().trimmed();
		auto results = EvaluateInline(text);
		// Nothing to show when the result is what was typed.
		if (!results.empty() && results.front().value == text) {
			results.clear();
		}
		panel->setResults(std::move(results));
		place();
	};
	field->changes() | rpl::on_next(refresh, panel->lifetime());
	InlineRatesUpdated() | rpl::on_next(refresh, panel->lifetime());
	anchor->geometryValue() | rpl::on_next(place, panel->lifetime());
	anchor->shownValue() | rpl::on_next([=](bool shown) {
		if (!shown) {
			panel->hide();
		} else {
			refresh();
		}
	}, panel->lifetime());
}

} // namespace Opal
