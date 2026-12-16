/*
This file is part of Aether, a Telegram Desktop fork.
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

enum class CursorEffect {
	None = 0,
	AntigravityHalo = 1,
	ConstellationWeb = 2,
	OrbitalVortex = 3,
	SonarRipples = 4,
	CometTrail = 5,
	MagneticMatrix = 6,
};

inline constexpr auto kDefaultDpiBypassArgs = "-T 3 --disorder 1 --auto=torst --oob 1 --auto=torst --split 1 --disorder 3 --auto=torst --fake -1 --ttl 8 --split 2";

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
	CursorEffect cursorEffect = CursorEffect::AntigravityHalo;
	int cursorFieldDensity = 55;  // 15..100
	int cursorFieldSize = 100;    // 40..200 (scale = value / 100.0)
	int cursorFollowSpeed = 50;   // 10..100
	bool audioEnabled = true;
	AudioStyle audioStyle = AudioStyle::Mirror;
	int audioSensitivity = 130;   // 20..250
	int audioBarWidth = 2;        // 1..6 px
	int audioBarGap = 3;          // 1..8 px
	bool keepDeletedMessages = true;
	bool showSecondsInTime = false;
	bool showPeerIds = true;
	bool hideTypingStatus = false;
	bool hideStories = false;
	bool ghostReadMessages = false;
	bool ghostReadStories = false;
	bool saveEditHistory = false;
	bool saveDisappearingMedia = false;
	bool bypassNoForwards = false;
	bool confirmCalls = false;
	bool enableDpiBypass = true;
	int dpiBypassPreset = 0;
	QString dpiBypassCustomArgs = QString::fromLatin1(kDefaultDpiBypassArgs);
	QString glowColor;            // #RRGGBB or empty = auto
	QString specColor;            // #RRGGBB or empty = auto (particles & specular sheen)
	QString cursorFieldColor;     // #RRGGBB or empty = auto
	QString visualizerColor;      // #RRGGBB or empty = auto
	QString customTextColor;      // #RRGGBB or empty = auto
	QString customBadgeColor;     // #RRGGBB or empty = auto
	bool grayTheme = false;       // dark-gray graphite preset when in Night Mode
};

[[nodiscard]] Settings CurrentSettings();
void SaveSettings(const Settings &settings);
[[nodiscard]] rpl::producer<> SettingsChanges();

[[nodiscard]] QByteArray ExportSettingsJson();
[[nodiscard]] bool ImportSettingsJson(const QByteArray &data);

[[nodiscard]] QString ThemePath();
void ApplyTheme(Window::Controller *window = nullptr);
void ApplyGrayTheme(Window::Controller *window = nullptr);
void ApplyLightTheme(Window::Controller *window = nullptr);
void ApplyCustomPaletteColors();

void MarkMessageDeleted(FullMsgId id);
[[nodiscard]] bool IsMessageDeleted(FullMsgId id);

} // namespace Senta
