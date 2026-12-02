/*
This file is part of Herogram, a Telegram Desktop fork.
*/
#include "senta/senta_settings.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"

namespace Senta {
namespace {

constexpr auto kThemePath = ":/gui/senta.tdesktop-theme"_cs;

constexpr auto kKeyEnabled = std::string_view("senta_enabled");
constexpr auto kKeyParticleCount = std::string_view("senta_particle_count");
constexpr auto kKeyParticleSpeed = std::string_view("senta_particle_speed");
constexpr auto kKeyParticleSize = std::string_view("senta_particle_size");
constexpr auto kKeyMouseInteract = std::string_view("senta_mouse_interact");
constexpr auto kKeyBgGlow = std::string_view("senta_bg_glow");
constexpr auto kKeyLogoEnabled = std::string_view("senta_logo_enabled");
constexpr auto kKeyLogoText = std::string_view("senta_logo_text");
constexpr auto kKeyLogoGlow = std::string_view("senta_logo_glow");
constexpr auto kKeyInChat = std::string_view("senta_in_chat");
constexpr auto kKeyInDialogs = std::string_view("senta_in_dialogs");
constexpr auto kKeyVisInChat = std::string_view("senta_vis_in_chat");
constexpr auto kKeyLogoInOpenChat = std::string_view("senta_logo_open_chat");
constexpr auto kKeyUiGlow = std::string_view("senta_ui_glow");
constexpr auto kKeyAudioEnabled = std::string_view("senta_audio_enabled");
constexpr auto kKeyAudioStyle = std::string_view("senta_audio_style");
constexpr auto kKeyAudioSensitivity = std::string_view("senta_audio_sens");

struct State {
	bool loaded = false;
	Settings cached;
	rpl::event_stream<> changes;
};

State &GlobalState() {
	static State state;
	return state;
}

Settings ClampSettings(Settings s) {
	s.particleCount = std::clamp(s.particleCount, 10, 250);
	s.particleSpeed = std::clamp(s.particleSpeed, 10, 150);
	s.particleSize = std::clamp(s.particleSize, 50, 200);
	s.bgGlowIntensity = std::clamp(s.bgGlowIntensity, 0, 100);
	s.logoGlowIntensity = std::clamp(s.logoGlowIntensity, 0, 100);
	s.audioSensitivity = std::clamp(s.audioSensitivity, 20, 250);
	const auto styleInt = std::clamp(int(s.audioStyle), 0, 2);
	s.audioStyle = static_cast<AudioStyle>(styleInt);
	if (s.logoText.trimmed().isEmpty()) {
		s.logoText = u".senta"_q;
	}
	return s;
}

void EnsureLoaded(State &state) {
	if (state.loaded || !Core::IsAppLaunched()) {
		return;
	}
	state.loaded = true;
	auto &prefs = Core::App().settings();
	Settings s;
	s.enabled = prefs.readPref<bool>(kKeyEnabled, s.enabled);
	s.particleCount = prefs.readPref<int>(kKeyParticleCount, s.particleCount);
	s.particleSpeed = prefs.readPref<int>(kKeyParticleSpeed, s.particleSpeed);
	s.particleSize = prefs.readPref<int>(kKeyParticleSize, s.particleSize);
	s.mouseInteract = prefs.readPref<bool>(kKeyMouseInteract, s.mouseInteract);
	s.bgGlowIntensity = prefs.readPref<int>(kKeyBgGlow, s.bgGlowIntensity);
	s.logoEnabled = prefs.readPref<bool>(kKeyLogoEnabled, s.logoEnabled);
	if (const auto rawText = prefs.readPref<QByteArray>(kKeyLogoText); !rawText.isEmpty()) {
		s.logoText = QString::fromUtf8(rawText);
	}
	s.logoGlowIntensity = prefs.readPref<int>(kKeyLogoGlow, s.logoGlowIntensity);
	s.showParticlesInChat = prefs.readPref<bool>(kKeyInChat, s.showParticlesInChat);
	s.showParticlesInDialogs = prefs.readPref<bool>(kKeyInDialogs, s.showParticlesInDialogs);
	s.showVisualizerInChat = prefs.readPref<bool>(kKeyVisInChat, s.showVisualizerInChat);
	s.showLogoInOpenChat = prefs.readPref<bool>(kKeyLogoInOpenChat, s.showLogoInOpenChat);
	s.uiGlowEnabled = prefs.readPref<bool>(kKeyUiGlow, s.uiGlowEnabled);
	s.audioEnabled = prefs.readPref<bool>(kKeyAudioEnabled, s.audioEnabled);
	s.audioStyle = static_cast<AudioStyle>(
		prefs.readPref<int>(kKeyAudioStyle, int(s.audioStyle)));
	s.audioSensitivity = prefs.readPref<int>(kKeyAudioSensitivity, s.audioSensitivity);
	state.cached = ClampSettings(std::move(s));
}

} // namespace

Settings CurrentSettings() {
	auto &state = GlobalState();
	EnsureLoaded(state);
	return state.cached;
}

void SaveSettings(const Settings &settings) {
	auto &state = GlobalState();
	const auto clean = ClampSettings(settings);
	state.cached = clean;
	state.loaded = true;

	if (Core::IsAppLaunched()) {
		auto &prefs = Core::App().settings();
		prefs.writePref<bool>(kKeyEnabled, clean.enabled);
		prefs.writePref<int>(kKeyParticleCount, clean.particleCount);
		prefs.writePref<int>(kKeyParticleSpeed, clean.particleSpeed);
		prefs.writePref<int>(kKeyParticleSize, clean.particleSize);
		prefs.writePref<bool>(kKeyMouseInteract, clean.mouseInteract);
		prefs.writePref<int>(kKeyBgGlow, clean.bgGlowIntensity);
		prefs.writePref<bool>(kKeyLogoEnabled, clean.logoEnabled);
		prefs.writePref<QByteArray>(kKeyLogoText, clean.logoText.toUtf8());
		prefs.writePref<int>(kKeyLogoGlow, clean.logoGlowIntensity);
		prefs.writePref<bool>(kKeyInChat, clean.showParticlesInChat);
		prefs.writePref<bool>(kKeyInDialogs, clean.showParticlesInDialogs);
		prefs.writePref<bool>(kKeyVisInChat, clean.showVisualizerInChat);
		prefs.writePref<bool>(kKeyLogoInOpenChat, clean.showLogoInOpenChat);
		prefs.writePref<bool>(kKeyUiGlow, clean.uiGlowEnabled);
		prefs.writePref<bool>(kKeyAudioEnabled, clean.audioEnabled);
		prefs.writePref<int>(kKeyAudioStyle, int(clean.audioStyle));
		prefs.writePref<int>(kKeyAudioSensitivity, clean.audioSensitivity);
		Core::App().saveSettingsDelayed();
	}
	state.changes.fire({});
}

rpl::producer<> SettingsChanges() {
	return GlobalState().changes.events();
}

QString ThemePath() {
	return kThemePath.utf16();
}

void ApplyTheme(Window::Controller *window) {
	const auto path = ThemePath();
	if (Window::Theme::IsNightMode()) {
		Window::Theme::ApplyDefaultWithPath(path);
		Window::Theme::KeepApplied();
	} else if (window) {
		Window::Theme::ToggleNightModeWithConfirmation(window, [=] {
			Window::Theme::ToggleNightMode(path);
			Window::Theme::KeepApplied();
		});
	} else {
		Window::Theme::ToggleNightMode(path);
		Window::Theme::KeepApplied();
	}
}

} // namespace Senta
