/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Api {
struct MessageToSend;
} // namespace Api

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Repeating scheduled messages without Premium: a text message scheduled
// with a repeat period becomes a local rule, and Opal keeps the next few
// copies scheduled on the server, so they go out while Opal is closed.
//
// Returns true when the message became a rule: its repeat period is then
// cleared and it is sent as the first, ordinary scheduled copy.
bool TakeRecurring(Api::MessageToSend &message);

// Tops the rules up a little after a session appears and every hour.
void StartRecurring(not_null<Window::SessionController*> controller);

[[nodiscard]] int RecurringCount(not_null<Window::SessionController*> controller);
void ShowRecurringBox(not_null<Window::SessionController*> controller);

} // namespace Opal
