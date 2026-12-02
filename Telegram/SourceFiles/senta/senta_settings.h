/*
This file is part of Herogram, a Telegram Desktop fork.
*/
#pragma once

namespace Window {
class Controller;
} // namespace Window

namespace Senta {

enum class AudioStyle {
	Mirror = 0,
	Bars = 1,
	Wave = 2,
};

struct Settings {
	bool enabled = true;
	int particleCount = 65;       // 10..250
	int particleSpeed = 50;       // 10..150 (multiplier = value / 50.0)
	int particleSize = 100;       // 50..200 (scale = value / 100.0)
	bool mouseInteract = true;
	int bgGlowIntensity = 70;     // 0..100
	bool logoEnabled = true;
	QString logoText = u".senta"_q;
	int logoGlowIntensity = 65;   // 0..100
	bool showParticlesInChat = true;
	bool showParticlesInDialogs = true;
	bool showVisualizerInChat = true;
	bool showLogoInOpenChat = true;
	bool uiGlowEnabled = true;
	bool audioEnabled = true;
	AudioStyle audioStyle = AudioStyle::Mirror;
	int audioSensitivity = 130;   // 20..250
};

[[nodiscard]] Settings CurrentSettings();
void SaveSettings(const Settings &settings);
[[nodiscard]] rpl::producer<> SettingsChanges();

[[nodiscard]] QString ThemePath();
void ApplyTheme(Window::Controller *window = nullptr);

} // namespace Senta
