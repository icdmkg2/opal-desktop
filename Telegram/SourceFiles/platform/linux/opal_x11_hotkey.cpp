#include "platform/linux/opal_x11_hotkey.h"

#include <QtCore/QSocketNotifier>
#include <xcb/xcb_keysyms.h>

namespace Opal {

std::unique_ptr<QObject> GrabX11Hotkey(
		int keysym,
		Qt::KeyboardModifiers modifiers,
		std::function<void()> trigger) {
	auto screen = 0;
	const auto connection = std::shared_ptr<xcb_connection_t>(
		xcb_connect(nullptr, &screen),
		xcb_disconnect);
	const auto raw = connection.get();
	if (xcb_connection_has_error(raw)) {
		return nullptr;
	}
	auto roots = xcb_setup_roots_iterator(xcb_get_setup(raw));
	while (screen-- > 0) {
		xcb_screen_next(&roots);
	}
	const auto symbols = xcb_key_symbols_alloc(raw);
	if (!symbols) {
		return nullptr;
	}
	const auto codes = xcb_key_symbols_get_keycode(symbols, keysym);
	const auto code = codes ? codes[0] : 0;
	free(codes);
	xcb_key_symbols_free(symbols);
	if (!code) {
		return nullptr;
	}
	const auto mask = ((modifiers & Qt::ControlModifier) ? XCB_MOD_MASK_CONTROL : 0)
		| ((modifiers & Qt::AltModifier) ? XCB_MOD_MASK_1 : 0)
		| ((modifiers & Qt::ShiftModifier) ? XCB_MOD_MASK_SHIFT : 0)
		| ((modifiers & Qt::MetaModifier) ? XCB_MOD_MASK_4 : 0);
	for (const auto extra : { 0, int(XCB_MOD_MASK_LOCK), int(XCB_MOD_MASK_2),
			XCB_MOD_MASK_LOCK | XCB_MOD_MASK_2 }) {
		const auto cookie = xcb_grab_key_checked(
			raw, false, roots.data->root, mask | extra, code,
			XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC);
		if (const auto error = xcb_request_check(raw, cookie)) {
			free(error);
			return nullptr;
		}
	}
	auto notifier = std::make_unique<QSocketNotifier>(
		xcb_get_file_descriptor(raw),
		QSocketNotifier::Read);
	QObject::connect(notifier.get(), &QSocketNotifier::activated, notifier.get(),
		[=, released = xcb_timestamp_t()]() mutable {
			while (const auto event = xcb_poll_for_event(connection.get())) {
				const auto key = reinterpret_cast<xcb_key_press_event_t*>(event);
				if (event->response_type == XCB_KEY_RELEASE && key->detail == code) {
					released = key->time;
				} else if (event->response_type == XCB_KEY_PRESS
						&& key->detail == code && key->time != released) {
					trigger();
				}
				free(event);
			}
		});
	return notifier;
}

} // namespace Opal
