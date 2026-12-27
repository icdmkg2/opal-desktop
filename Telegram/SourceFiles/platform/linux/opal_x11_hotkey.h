#pragma once

#include <QtCore/QObject>
#include <functional>
#include <memory>

namespace Opal {

[[nodiscard]] std::unique_ptr<QObject> GrabX11Hotkey(
	int keysym,
	Qt::KeyboardModifiers modifiers,
	std::function<void()> trigger);

} // namespace Opal
