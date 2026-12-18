/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_split.h"
#include "opal/opal_lang.h"

#include "base/call_delayed.h"
#include "core/application.h"
#include "data/data_thread.h"
#include "dialogs/dialogs_key.h"
#include "mainwindow.h"
#include "ui/delayed_activation.h"
#include "ui/ui_utility.h"
#include "window/window_controller.h"
#include "window/window_separate_id.h"
#include "window/window_session_controller.h"

#include <QtGui/QScreen>
#include <QtGui/QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif // Q_OS_WIN

namespace Opal {
namespace {

#ifdef Q_OS_WIN
// Native placement: Qt's frame sizes don't match the custom title bar,
// so line up the visible bounds (without the invisible resize borders)
// with the monitor's work area in physical pixels.
[[nodiscard]] HWND Handle(not_null<QWidget*> window) {
	return reinterpret_cast<HWND>(window->window()->winId());
}

void PlaceNative(HWND hwnd, RECT area) {
	if (IsZoomed(hwnd) || IsIconic(hwnd)) {
		ShowWindow(hwnd, SW_RESTORE);
	}
	auto outer = RECT();
	auto visible = RECT();
	GetWindowRect(hwnd, &outer);
	if (FAILED(DwmGetWindowAttribute(
			hwnd,
			DWMWA_EXTENDED_FRAME_BOUNDS,
			&visible,
			sizeof(visible)))) {
		visible = outer;
	}
	const auto left = visible.left - outer.left;
	const auto top = visible.top - outer.top;
	const auto right = outer.right - visible.right;
	const auto bottom = outer.bottom - visible.bottom;
	SetWindowPos(
		hwnd,
		nullptr,
		area.left - left,
		area.top - top,
		(area.right - area.left) + left + right,
		(area.bottom - area.top) + top + bottom,
		SWP_NOZORDER | SWP_NOACTIVATE);
}

bool TileNative(not_null<QWidget*> left, not_null<QWidget*> right) {
	const auto l = Handle(left);
	const auto r = Handle(right);
	auto info = MONITORINFO{ sizeof(MONITORINFO) };
	if (!l || !r || !GetMonitorInfo(
			MonitorFromWindow(l, MONITOR_DEFAULTTONEAREST),
			&info)) {
		return false;
	}
	const auto area = info.rcWork;
	const auto half = (area.right - area.left) / 2;
	PlaceNative(l, { area.left, area.top, area.left + half, area.bottom });
	PlaceNative(r, { area.left + half, area.top, area.right, area.bottom });
	return true;
}
#endif // Q_OS_WIN

void Place(not_null<QWidget*> window, QRect area) {
	if (window->isMaximized() || window->isFullScreen()) {
		window->showNormal();
	}
	// setGeometry() places the client area; leave room for the frame.
	const auto frame = window->frameGeometry().size() - window->size();
	window->setGeometry(
		area.x() + frame.width() / 2,
		area.y() + (frame.height() - frame.width() / 2),
		area.width() - frame.width(),
		area.height() - frame.height());
}

void Tile(not_null<QWidget*> left, not_null<QWidget*> right) {
#ifdef Q_OS_WIN
	if (TileNative(left, right)) {
		right->raise();
		right->activateWindow();
		return;
	}
#endif // Q_OS_WIN
	const auto screen = left->screen();
	if (!screen) {
		return;
	}
	const auto area = screen->availableGeometry();
	const auto half = area.width() / 2;
	Place(left, QRect(area.x(), area.y(), half, area.height()));
	Place(right, QRect(area.x() + half, area.y(), area.width() - half, area.height()));
	right->raise();
	right->activateWindow();
}

} // namespace

void OpenInSplitView(
		not_null<Window::SessionController*> controller,
		not_null<Data::Thread*> thread) {
	Ui::PreventDelayedActivation();
	const auto main = &controller->window();
	const auto id = Window::SeparateId(thread);
	controller->showInNewWindow(id);
	const auto separate = Core::App().separateWindowFor(id);
	if (!separate || separate == main) {
		return;
	}
	const auto left = base::make_weak(main->widget().get());
	const auto right = base::make_weak(separate->widget().get());
	const auto tile = [=] {
		const auto l = left.get();
		const auto r = right.get();
		if (l && r) {
			Tile(l, r);
		}
	};
	tile();
	// A new window restores its saved size once shown: tile again after.
	base::call_delayed(200, main->widget(), tile);
}

void SplitActiveChat(not_null<Window::SessionController*> controller) {
	if (const auto thread = controller->activeChatCurrent().thread()) {
		OpenInSplitView(controller, thread);
	} else {
		controller->showToast(
			Opal::Tr(u"Open a chat first, then split it off to see it next to "
				"another."_q));
	}
}

} // namespace Opal
