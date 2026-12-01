/*
This file is part of Herogram, a Telegram Desktop fork.
*/
#pragma once

namespace Ui {
class GenericBox;
} // namespace Ui

namespace Window {
class Controller;
} // namespace Window

namespace Senta {

void BuildSettingsBox(
	not_null<Ui::GenericBox*> box,
	Window::Controller *window);

} // namespace Senta
