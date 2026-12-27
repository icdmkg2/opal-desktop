/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_privacy.h"
#include "opal/opal_lang.h"

#include "base/platform/base_platform_info.h"
#include "base/timer.h"
#include "core/application.h"
#include "lang/lang_keys.h"
#include "main/main_domain.h"
#include "mainwindow.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"
#include "storage/storage_domain.h"
#include "tray.h"
#include "ui/image/image_prepare.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/ui_utility.h"
#include "ui/widgets/labels.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_opal.h"

#include <QtCore/QAbstractNativeEventFilter>
#include <QtCore/QCoreApplication>
#include <QtCore/QJsonObject>
#include <QtGui/QGuiApplication>
#include <QtGui/QKeySequence>
#include <QtGui/QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#elif !defined Q_OS_MAC
#include "platform/linux/opal_x11_hotkey.h"
#ifdef QT_DBUS_LIB
#include "platform/linux/opal_shortcuts.h"
#endif
#ifdef OPAL_KGLOBALACCEL
#include <KGlobalAccel>
#include <QtDBus/QDBusConnectionInterface>
#include <QtDBus/QDBusReply>
#include <QtGui/QAction>
#endif
#endif // Q_OS_WIN

namespace Opal {
namespace {

constexpr auto kCoverDelay = crl::time(200);
constexpr auto kBlurScale = 8;
constexpr auto kBlurRadius = 4;
constexpr auto kDimAlpha = 0.35;

[[nodiscard]] rpl::event_stream<> &ManualRequests() {
	static auto result = rpl::event_stream<>();
	return result;
}

class PrivacyScreen final : public Ui::RpWidget {
public:
	explicit PrivacyScreen(not_null<Ui::RpWidget*> parent);

protected:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;

private:
	void focusChanged(QWindow *focused);
	void cover();
	void uncover();
	[[nodiscard]] bool ownsFocus(QWindow *focused) const;

	const not_null<Ui::RpWidget*> _parent;
	base::Timer _coverTimer;
	QImage _blurred;

};

PrivacyScreen::PrivacyScreen(not_null<Ui::RpWidget*> parent)
: RpWidget(parent)
, _parent(parent)
, _coverTimer([=] {
	if (Enabled(Option::PrivacyBlur) && !QGuiApplication::focusWindow()) {
		cover();
	}
}) {
	hide();
	parent->sizeValue() | rpl::on_next([=](QSize size) {
		setGeometry(QRect(QPoint(), size));
	}, lifetime());
	QObject::connect(
		qGuiApp,
		&QGuiApplication::focusWindowChanged,
		this,
		[=](QWindow *focused) { focusChanged(focused); });
	ManualRequests().events() | rpl::on_next([=] {
		cover();
	}, lifetime());
	EnabledValue(Option::PrivacyBlur) | rpl::skip(1) | rpl::on_next([=](
			bool on) {
		if (!on) {
			_coverTimer.cancel();
			uncover();
		}
	}, lifetime());
}

bool PrivacyScreen::ownsFocus(QWindow *focused) const {
	return focused && (focused == window()->windowHandle());
}

void PrivacyScreen::focusChanged(QWindow *focused) {
	if (ownsFocus(focused)) {
		_coverTimer.cancel();
		uncover();
	} else if (!focused && Enabled(Option::PrivacyBlur)) {
		_coverTimer.callOnce(kCoverDelay);
	}
}

void PrivacyScreen::cover() {
	if (isHidden()) {
		const auto ratio = style::DevicePixelRatio();
		auto image = Ui::GrabWidgetToImage(_parent);
		const auto size = image.size() / (kBlurScale * ratio);
		if (!size.isEmpty()) {
			image = image.scaled(
				size,
				Qt::IgnoreAspectRatio,
				Qt::SmoothTransformation
			).convertToFormat(QImage::Format_ARGB32_Premultiplied);
			_blurred = Images::BlurLargeImage(std::move(image), kBlurRadius);
		} else {
			_blurred = QImage();
		}
	}
	raise();
	show();
	update();
}

void PrivacyScreen::uncover() {
	if (!isHidden()) {
		hide();
		_blurred = QImage();
	}
}

void PrivacyScreen::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	if (_blurred.isNull()) {
		p.fillRect(rect(), st::windowBg);
	} else {
		auto hq = PainterHighQualityEnabler(p);
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		p.drawImage(rect(), _blurred);
	}
	auto dim = QColor(0, 0, 0);
	dim.setAlphaF(kDimAlpha);
	p.fillRect(rect(), dim);

	const auto title = Opal::Tr(u"Opal is hidden"_q);
	const auto text = Opal::Tr(u"Click to show"_q);
	const auto &titleFont = st::opalPrivacyTitleFont;
	const auto &textFont = st::opalPrivacyTextFont;
	const auto padding = st::opalPrivacyPadding;
	const auto inner = QSize(
		std::max(titleFont->width(title), textFont->width(text)),
		titleFont->height + st::opalPrivacyLineSkip + textFont->height);
	const auto outer = QRect(
		(width() - inner.width()) / 2 - padding.left(),
		(height() - inner.height()) / 2 - padding.top(),
		inner.width() + padding.left() + padding.right(),
		inner.height() + padding.top() + padding.bottom());
	{
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(st::boxBg);
		p.drawRoundedRect(
			outer,
			st::opalPrivacyRadius,
			st::opalPrivacyRadius);
	}
	const auto left = outer.x() + padding.left();
	const auto top = outer.y() + padding.top();
	p.setPen(st::windowBoldFg);
	p.setFont(titleFont);
	p.drawText(
		left + (inner.width() - titleFont->width(title)) / 2,
		top + titleFont->ascent,
		title);
	p.setPen(st::windowSubTextFg);
	p.setFont(textFont);
	p.drawText(
		left + (inner.width() - textFont->width(text)) / 2,
		top + titleFont->height + st::opalPrivacyLineSkip + textFont->ascent,
		text);
}

void PrivacyScreen::mousePressEvent(QMouseEvent *e) {
	uncover();
}

void HideWindow(not_null<::MainWindow*> window) {
	if (Core::App().tray().has()) {
		window->hide();
	} else {
		window->setWindowState(window->windowState() | Qt::WindowMinimized);
	}
}

void ToggleWindow() {
	const auto controller = Core::App().activePrimaryWindow();
	if (!controller) {
		return;
	}
	const auto window = controller->widget();
	if (window->isVisible()
		&& !window->isMinimized()
		&& window->isActiveWindow()) {
		HideWindow(window);
	} else {
		window->showFromTray();
	}
}

struct HotkeyValue {
	int modifiers = 0;
	int key = 0;
	QString text;
	int keysym = 0;
};

struct HotkeyEntry {
	Hotkey hotkey;
	QString key;
	int id = 0;
	HotkeyValue fallback;
};

#ifdef Q_OS_WIN
constexpr auto kModControl = MOD_CONTROL;
constexpr auto kModAlt = MOD_ALT;
constexpr auto kModShift = MOD_SHIFT;
constexpr auto kModWin = MOD_WIN;
#else // Q_OS_WIN
constexpr auto kModControl = 0x2;
constexpr auto kModAlt = 0x1;
constexpr auto kModShift = 0x4;
constexpr auto kModWin = 0x8;
#endif // Q_OS_WIN

const auto kHotkeysKey = u"hotkeys"_q;

[[nodiscard]] const std::array<HotkeyEntry, 2> &Entries() {
	static const auto result = std::array<HotkeyEntry, 2>{ {
		{
			Hotkey::ToggleWindow,
			u"toggle"_q,
			0x0A51,
			{ kModControl | kModAlt, 'O', u"Ctrl+Alt+O"_q },
		},
		{ Hotkey::Panic, u"panic"_q, 0x0A52, {} },
	} };
	return result;
}

[[nodiscard]] const HotkeyEntry &EntryFor(Hotkey hotkey) {
	for (const auto &entry : Entries()) {
		if (entry.hotkey == hotkey) {
			return entry;
		}
	}
	Unexpected("Hotkey in Opal::EntryFor.");
}

[[nodiscard]] HotkeyValue Read(Hotkey hotkey) {
	const auto &entry = EntryFor(hotkey);
	const auto all = StoredValue(kHotkeysKey).toObject();
	if (!all.contains(entry.key)) {
		return entry.fallback;
	}
	const auto object = all.value(entry.key).toObject();
	return {
		.modifiers = object.value(u"mods"_q).toInt(),
		.key = object.value(u"vk"_q).toInt(),
		.text = object.value(u"text"_q).toString(),
		.keysym = object.value(u"keysym"_q).toInt(),
	};
}

void Write(Hotkey hotkey, const HotkeyValue &value) {
	auto all = StoredValue(kHotkeysKey).toObject();
	auto object = QJsonObject();
	object.insert(u"mods"_q, value.modifiers);
	object.insert(u"vk"_q, value.key);
	object.insert(u"text"_q, value.text);
	if (value.keysym) {
		object.insert(u"keysym"_q, value.keysym);
	}
	all.insert(EntryFor(hotkey).key, object);
	SetStoredValue(kHotkeysKey, all);
}

struct HotkeyState {
	rpl::variable<QString> label;
	bool registered = false;
#if !defined Q_OS_WIN && !defined Q_OS_MAC
	std::unique_ptr<QObject> shortcut;
#ifdef OPAL_KGLOBALACCEL
	QAction *action = nullptr;
#endif
#endif
};

void Trigger(int id);

#if !defined Q_OS_WIN && !defined Q_OS_MAC
#ifdef QT_DBUS_LIB
ShortcutPortal *Portal = nullptr;
#endif

[[nodiscard]] bool HasKGlobalAccel() {
#ifdef OPAL_KGLOBALACCEL
	const auto service = QDBusConnection::sessionBus().interface();
	return service && service->isServiceRegistered(
		u"org.kde.kglobalaccel"_q).value();
#else
	return false;
#endif
}

#endif

[[nodiscard]] base::flat_map<Hotkey, HotkeyState> &States() {
	static auto result = base::flat_map<Hotkey, HotkeyState>();
	return result;
}

void Unregister(const HotkeyEntry &entry) {
	auto &state = States()[entry.hotkey];
#ifdef Q_OS_WIN
	if (state.registered) {
		UnregisterHotKey(nullptr, entry.id);
	}
#elif !defined Q_OS_MAC
	state.shortcut.reset();
#ifdef OPAL_KGLOBALACCEL
	if (state.action) {
		KGlobalAccel::self()->removeAllShortcuts(state.action);
		delete std::exchange(state.action, nullptr);
	}
#endif
#endif // Q_OS_WIN
	state.registered = false;
}

void Register(const HotkeyEntry &entry) {
	Unregister(entry);
	auto &state = States()[entry.hotkey];
	const auto value = Read(entry.hotkey);
	if (!value.key) {
		state.label = Opal::Tr(u"Off"_q);
		return;
	}
#ifdef Q_OS_WIN
	state.registered = (RegisterHotKey(
		nullptr,
		entry.id,
		UINT(value.modifiers) | MOD_NOREPEAT,
		UINT(value.key)) != FALSE);
#elif !defined Q_OS_MAC
	const auto id = entry.id;
	auto modifiers = Qt::KeyboardModifiers();
	if (value.modifiers & kModControl) {
		modifiers |= Qt::ControlModifier;
	}
	if (value.modifiers & kModShift) {
		modifiers |= Qt::ShiftModifier;
	}
	if (value.modifiers & kModAlt) {
		modifiers |= Qt::AltModifier;
	}
	if (value.modifiers & kModWin) {
		modifiers |= Qt::MetaModifier;
	}
	if (Platform::IsX11()) {
		state.shortcut = GrabX11Hotkey(
			value.keysym ? value.keysym : value.key,
			modifiers,
			[=] { crl::on_main([=] { Trigger(id); }); });
		state.registered = (state.shortcut != nullptr);
	}
#ifdef OPAL_KGLOBALACCEL
	else if (HasKGlobalAccel()) {
		const auto sequence = QKeySequence(QKeyCombination(
			modifiers,
			Qt::Key(value.key)));
		const auto action = state.action = new QAction(
			Opal::Tr((entry.hotkey == Hotkey::ToggleWindow)
				? u"Show or hide Opal"_q
				: u"Panic key"_q),
			QCoreApplication::instance());
		const auto component = u"me.orreinis.opal"_q;
		action->setObjectName(entry.key);
		action->setProperty("componentName", component);
		action->setProperty("componentDisplayName", u"Opal"_q);
		action->setAutoRepeat(false);
		QObject::connect(action, &QAction::triggered, action, [=] {
			Trigger(id);
		});
		const auto accel = KGlobalAccel::self();
		const auto available = KGlobalAccel::isGlobalShortcutAvailable(sequence)
			|| accel->globalShortcut(component, entry.key).contains(sequence);
		state.registered = available
			&& accel->setShortcut(action, { sequence }, KGlobalAccel::NoAutoloading)
			&& accel->globalShortcut(component, entry.key).contains(sequence);
	}
#endif
#endif // Q_OS_WIN
	state.label = state.registered
		? value.text
		: (value.text + Opal::Tr(u" (in use)"_q));
}

void RegisterAll() {
	for (const auto &entry : Entries()) {
		Register(entry);
	}
}

void UnregisterAll() {
	for (const auto &entry : Entries()) {
		Unregister(entry);
	}
}

void Trigger(int id) {
	for (const auto &entry : Entries()) {
		if (entry.id != id) {
			continue;
		}
		switch (entry.hotkey) {
		case Hotkey::ToggleWindow: ToggleWindow(); break;
		case Hotkey::Panic: PanicHide(); break;
		}
	}
}

#ifdef Q_OS_WIN
class HotkeyFilter final : public QAbstractNativeEventFilter {
public:
	bool nativeEventFilter(
			const QByteArray &eventType,
			void *message,
			qintptr *result) override {
		const auto msg = static_cast<MSG*>(message);
		if (msg->message != WM_HOTKEY) {
			return false;
		}
		const auto id = int(msg->wParam);
		for (const auto &entry : Entries()) {
			if (entry.id == id) {
				crl::on_main([=] { Trigger(id); });
				return true;
			}
		}
		return false;
	}

};
#endif // Q_OS_WIN

[[nodiscard]] int NativeModifiers(Qt::KeyboardModifiers modifiers) {
	auto result = 0;
	if (modifiers & Qt::ControlModifier) {
		result |= kModControl;
	}
	if (modifiers & Qt::AltModifier) {
		result |= kModAlt;
	}
	if (modifiers & Qt::ShiftModifier) {
		result |= kModShift;
	}
	if (modifiers & Qt::MetaModifier) {
		result |= kModWin;
	}
	return result;
}

[[nodiscard]] bool IsModifierKey(int key, int vk) {
#ifdef Q_OS_WIN
	if ((vk >= VK_SHIFT && vk <= VK_MENU)
		|| (vk >= VK_LSHIFT && vk <= VK_RMENU)
		|| vk == VK_LWIN
		|| vk == VK_RWIN) {
		return true;
	}
#endif // Q_OS_WIN
	return (key == Qt::Key_Control)
		|| (key == Qt::Key_Alt)
		|| (key == Qt::Key_Shift)
		|| (key == Qt::Key_Meta)
		|| (key == Qt::Key_AltGr)
		|| (key == Qt::Key_unknown);
}

[[nodiscard]] bool IsFunctionKey(int key, int vk) {
#ifdef Q_OS_WIN
	if (vk >= VK_F1 && vk <= VK_F24) {
		return true;
	}
#endif // Q_OS_WIN
	return (key >= Qt::Key_F1) && (key <= Qt::Key_F24);
}

[[nodiscard]] QString ModifiersText(Qt::KeyboardModifiers modifiers) {
	auto result = QString();
	if (modifiers & Qt::ControlModifier) {
		result += u"Ctrl+"_q;
	}
	if (modifiers & Qt::AltModifier) {
		result += u"Alt+"_q;
	}
	if (modifiers & Qt::ShiftModifier) {
		result += u"Shift+"_q;
	}
	if (modifiers & Qt::MetaModifier) {
		result += Platform::IsWindows() ? u"Win+"_q : u"Super+"_q;
	}
	return result;
}

// Named from the virtual key, so the name doesn't depend on the layout
// or on what Qt makes of Ctrl and Alt.
[[nodiscard]] QString KeyText(int key, int vk) {
#ifdef Q_OS_WIN
	if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) {
		return QString(QChar(vk));
	} else if (vk >= VK_F1 && vk <= VK_F24) {
		return u"F"_q + QString::number(vk - VK_F1 + 1);
	}
	const auto scan = MapVirtualKeyW(UINT(vk), MAPVK_VK_TO_VSC);
	if (scan) {
		wchar_t buffer[64] = { 0 };
		const auto size = GetKeyNameTextW(
			LONG(scan << 16),
			buffer,
			int(std::size(buffer)));
		if (size > 0) {
			return QString::fromWCharArray(buffer, size);
		}
	}
#endif // Q_OS_WIN
	return QKeySequence(QKeyCombination(Qt::Key(key))).toString(
		QKeySequence::NativeText);
}

class HotkeyField final : public Ui::RpWidget {
public:
	explicit HotkeyField(QWidget *parent, HotkeyValue value);

	[[nodiscard]] HotkeyValue value() const {
		return _value;
	}
	[[nodiscard]] rpl::producer<QString> hints() const {
		return _hints.events();
	}

protected:
	void paintEvent(QPaintEvent *e) override;
	void keyPressEvent(QKeyEvent *e) override;
	void keyReleaseEvent(QKeyEvent *e) override;

private:
	HotkeyValue _value;
	QString _preview;
	rpl::event_stream<QString> _hints;

};

HotkeyField::HotkeyField(QWidget *parent, HotkeyValue value)
: RpWidget(parent)
, _value(std::move(value)) {
	setFocusPolicy(Qt::StrongFocus);
	resize(width(), st::opalHotkeyFieldHeight);
}

void HotkeyField::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	{
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(st::windowBgOver);
		p.drawRoundedRect(
			rect(),
			st::opalPrivacyRadius,
			st::opalPrivacyRadius);
	}
	const auto text = !_preview.isEmpty()
		? _preview
		: _value.key
		? _value.text
		: Opal::Tr(u"Off"_q);
	p.setFont(st::opalHotkeyFont);
	p.setPen(_preview.isEmpty() ? st::windowBoldFg : st::windowSubTextFg);
	p.drawText(rect(), Qt::AlignCenter, text);
}

void HotkeyField::keyPressEvent(QKeyEvent *e) {
	const auto key = e->key();
	const auto vk = Platform::IsWindows() ? int(e->nativeVirtualKey()) : key;
	const auto modifiers = e->modifiers() & ~Qt::KeypadModifier;
	if (!modifiers && key == Qt::Key_Escape) {
		e->ignore();
		return;
	} else if (!modifiers
		&& (key == Qt::Key_Backspace || key == Qt::Key_Delete)) {
		_value = HotkeyValue();
		_preview = QString();
		_hints.fire(Opal::Tr(u"Turned off."_q));
		update();
		return;
	} else if (IsModifierKey(key, vk)) {
		_preview = ModifiersText(modifiers);
		update();
		return;
	} else if (!vk) {
		return;
	} else if (!modifiers && !IsFunctionKey(key, vk)) {
		_hints.fire(Opal::Tr(Platform::IsWindows()
			? u"Add Ctrl, Alt, Shift or Win to the key."_q
			: u"Add Ctrl, Alt, Shift or Super to the key."_q));
		return;
	}
	_preview = QString();
	_value = HotkeyValue{
		.modifiers = NativeModifiers(modifiers),
		.key = vk,
		.text = ModifiersText(modifiers) + KeyText(key, vk),
		.keysym = (Platform::IsLinux() && (key < Qt::Key_A || key > Qt::Key_Z))
			? int(e->nativeVirtualKey())
			: 0,
	};
	_hints.fire(QString());
	update();
}

void HotkeyField::keyReleaseEvent(QKeyEvent *e) {
	if (!_preview.isEmpty()) {
		const auto modifiers = e->modifiers() & ~Qt::KeypadModifier;
		_preview = modifiers ? ModifiersText(modifiers) : QString();
		update();
	}
}

} // namespace

void InstallPrivacyScreen(not_null<Ui::RpWidget*> parent) {
	Ui::CreateChild<PrivacyScreen>(parent.get());
}

void ShowPrivacyScreen() {
	ManualRequests().fire({});
}

void PanicHide() {
	ShowPrivacyScreen();
	Core::App().hideMediaView();
	Core::App().enumerateWindows([](not_null<Window::Controller*> window) {
		HideWindow(window->widget());
	});
	if (Core::App().domain().local().hasLocalPasscode()) {
		Core::App().maybeLockByPasscode();
	}
}

rpl::producer<QString> HotkeyLabelValue(Hotkey hotkey) {
	return States()[hotkey].label.value();
}

bool GlobalHotkeysSupported() {
#ifdef Q_OS_WIN
	return true;
#elif defined Q_OS_MAC
	return false;
#else
#ifdef QT_DBUS_LIB
	if (Portal) {
		return true;
	}
#endif
	return Platform::IsX11() || HasKGlobalAccel();
#endif // Q_OS_WIN
}

void ShowHotkeyBox(
		not_null<Window::SessionController*> controller,
		Hotkey hotkey) {
#if !defined Q_OS_WIN && !defined Q_OS_MAC && defined QT_DBUS_LIB
	if (Portal) {
		Portal->configure();
		return;
	}
#endif
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single((hotkey == Hotkey::ToggleWindow)
			? Opal::Tr(u"Show or hide Opal"_q)
			: Opal::Tr(u"Panic key"_q)));
		box->setWidth(st::boxWidth);
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(Opal::Tr(u"Press the new key combination. It works from "
				"any app. Backspace turns it off."_q)),
			st::boxLabel));
		const auto field = box->addRow(
			object_ptr<HotkeyField>(box, Read(hotkey)),
			st::boxRowPadding + QMargins(0, st::boxLittleSkip, 0, 0));
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			field->hints(),
			st::boxDividerLabel));
		UnregisterAll();
		box->boxClosing() | rpl::on_next([] {
			RegisterAll();
		}, box->lifetime());
		box->setFocusCallback([=] { field->setFocus(); });
		box->addButton(rpl::single(Opal::Tr(u"Save"_q)), [=] {
			Write(hotkey, field->value());
			box->closeBox();
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void StartGlobalHotkeys() {
	static auto started = false;
	if (started) {
		return;
	}
	started = true;
#ifdef Q_OS_WIN
	static auto filter = HotkeyFilter();
	QCoreApplication::instance()->installNativeEventFilter(&filter);
#elif !defined Q_OS_MAC
#ifdef QT_DBUS_LIB
	if (Platform::IsWayland() && !HasKGlobalAccel() && ShortcutPortal::Version()) {
		const auto enabled = u"portal_shortcuts"_q;
		auto bindings = ShortcutPortal::Bindings();
		for (const auto &entry : Entries()) {
			const auto toggle = (entry.hotkey == Hotkey::ToggleWindow);
			auto properties = QVariantMap{
				{ u"description"_q, Opal::Tr(toggle
					? u"Show or hide Opal"_q
					: u"Panic key"_q) },
			};
			if (toggle) {
				properties.insert(u"preferred_trigger"_q, u"CTRL+ALT+o"_q);
			}
			bindings.push_back({ entry.key, properties });
			States()[entry.hotkey].label = Opal::Tr(u"Off"_q);
		}
		Portal = new ShortcutPortal(QCoreApplication::instance(),
			std::move(bindings),
			[](QString id) {
				for (const auto &entry : Entries()) {
					if (entry.key == id && States()[entry.hotkey].registered) {
						Trigger(entry.id);
					}
				}
			},
			[=](QMap<QString, QString> labels) {
				for (const auto &entry : Entries()) {
					auto &state = States()[entry.hotkey];
					const auto label = labels.value(entry.key);
					state.registered = !label.isEmpty();
					state.label = state.registered ? label : Opal::Tr(u"Off"_q);
				}
				if (!labels.isEmpty()) {
					SetStoredValue(enabled, true);
				}
			});
		if (StoredValue(enabled).toBool()) {
			Portal->configure();
		}
		return;
	}
#endif
	QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, [] {
		UnregisterAll();
	});
#endif // Q_OS_WIN
	RegisterAll();
}

} // namespace Opal
