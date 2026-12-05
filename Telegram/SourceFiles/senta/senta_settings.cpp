/*
This file is part of Herogram, a Telegram Desktop fork.
*/
#include "senta/senta_settings.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "ui/style/style_core_palette.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"

#include <QtGui/QColor>

#include <mutex>
#include <unordered_set>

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
constexpr auto kKeyCursorField = std::string_view("senta_cursor_field");
constexpr auto kKeyCursorDensity = std::string_view("senta_cursor_density");
constexpr auto kKeyCursorSize = std::string_view("senta_cursor_size");
constexpr auto kKeyCursorSpeed = std::string_view("senta_cursor_speed");
constexpr auto kKeyAudioEnabled = std::string_view("senta_audio_enabled");
constexpr auto kKeyAudioStyle = std::string_view("senta_audio_style");
constexpr auto kKeyAudioSensitivity = std::string_view("senta_audio_sens");
constexpr auto kKeyAudioBarWidth = std::string_view("senta_audio_bar_w");
constexpr auto kKeyAudioBarGap = std::string_view("senta_audio_bar_gap");
constexpr auto kKeyKeepDeleted = std::string_view("senta_keep_deleted");
constexpr auto kKeyGlowColor = std::string_view("senta_glow_color");
constexpr auto kKeyCursorColor = std::string_view("senta_cursor_color");
constexpr auto kKeyVisColor = std::string_view("senta_vis_color");
constexpr auto kKeyTextColor = std::string_view("senta_text_color");
constexpr auto kKeyBadgeColor = std::string_view("senta_badge_color");

QString NormalizeHexColor(const QString &raw) {
	const auto trimmed = raw.trimmed();
	if (trimmed.isEmpty()) {
		return QString();
	}
	const auto candidate = trimmed.startsWith('#') ? trimmed : (u"#"_q + trimmed);
	const auto parsed = QColor(candidate);
	return parsed.isValid() ? parsed.name(QColor::HexRgb).toUpper() : QString();
}

struct DeletedStore {
	std::mutex mutex;
	std::unordered_set<uint64> ids;
};

DeletedStore &GlobalDeletedStore() {
	static DeletedStore store;
	return store;
}

uint64 PackFullMsgId(FullMsgId id) {
	return (uint64(id.peer.value) * 11400714819323198485ULL) ^ uint64(id.msg.bare);
}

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
	s.cursorFieldDensity = std::clamp(s.cursorFieldDensity, 15, 100);
	s.cursorFieldSize = std::clamp(s.cursorFieldSize, 40, 200);
	s.cursorFollowSpeed = std::clamp(s.cursorFollowSpeed, 10, 100);
	s.audioSensitivity = std::clamp(s.audioSensitivity, 20, 250);
	s.audioBarWidth = std::clamp(s.audioBarWidth, 1, 6);
	s.audioBarGap = std::clamp(s.audioBarGap, 1, 8);
	s.glowColor = NormalizeHexColor(s.glowColor);
	s.cursorFieldColor = NormalizeHexColor(s.cursorFieldColor);
	s.visualizerColor = NormalizeHexColor(s.visualizerColor);
	s.customTextColor = NormalizeHexColor(s.customTextColor);
	s.customBadgeColor = NormalizeHexColor(s.customBadgeColor);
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
	s.cursorFieldEnabled = prefs.readPref<bool>(kKeyCursorField, s.cursorFieldEnabled);
	s.cursorFieldDensity = prefs.readPref<int>(kKeyCursorDensity, s.cursorFieldDensity);
	s.cursorFieldSize = prefs.readPref<int>(kKeyCursorSize, s.cursorFieldSize);
	s.cursorFollowSpeed = prefs.readPref<int>(kKeyCursorSpeed, s.cursorFollowSpeed);
	s.audioEnabled = prefs.readPref<bool>(kKeyAudioEnabled, s.audioEnabled);
	s.audioStyle = static_cast<AudioStyle>(
		prefs.readPref<int>(kKeyAudioStyle, int(s.audioStyle)));
	s.audioSensitivity = prefs.readPref<int>(kKeyAudioSensitivity, s.audioSensitivity);
	s.audioBarWidth = prefs.readPref<int>(kKeyAudioBarWidth, s.audioBarWidth);
	s.audioBarGap = prefs.readPref<int>(kKeyAudioBarGap, s.audioBarGap);
	s.keepDeletedMessages = prefs.readPref<bool>(kKeyKeepDeleted, s.keepDeletedMessages);
	const auto readStr = [&](std::string_view key) {
		const auto raw = prefs.readPref<QByteArray>(key);
		return raw.isEmpty() ? QString() : QString::fromUtf8(raw);
	};
	s.glowColor = readStr(kKeyGlowColor);
	s.cursorFieldColor = readStr(kKeyCursorColor);
	s.visualizerColor = readStr(kKeyVisColor);
	s.customTextColor = readStr(kKeyTextColor);
	s.customBadgeColor = readStr(kKeyBadgeColor);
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
		prefs.writePref<bool>(kKeyCursorField, clean.cursorFieldEnabled);
		prefs.writePref<int>(kKeyCursorDensity, clean.cursorFieldDensity);
		prefs.writePref<int>(kKeyCursorSize, clean.cursorFieldSize);
		prefs.writePref<int>(kKeyCursorSpeed, clean.cursorFollowSpeed);
		prefs.writePref<bool>(kKeyAudioEnabled, clean.audioEnabled);
		prefs.writePref<int>(kKeyAudioStyle, int(clean.audioStyle));
		prefs.writePref<int>(kKeyAudioSensitivity, clean.audioSensitivity);
		prefs.writePref<int>(kKeyAudioBarWidth, clean.audioBarWidth);
		prefs.writePref<int>(kKeyAudioBarGap, clean.audioBarGap);
		prefs.writePref<bool>(kKeyKeepDeleted, clean.keepDeletedMessages);
		prefs.writePref<QByteArray>(kKeyGlowColor, clean.glowColor.toUtf8());
		prefs.writePref<QByteArray>(kKeyCursorColor, clean.cursorFieldColor.toUtf8());
		prefs.writePref<QByteArray>(kKeyVisColor, clean.visualizerColor.toUtf8());
		prefs.writePref<QByteArray>(kKeyTextColor, clean.customTextColor.toUtf8());
		prefs.writePref<QByteArray>(kKeyBadgeColor, clean.customBadgeColor.toUtf8());
		Core::App().saveSettingsDelayed();
	}
	ApplyCustomPaletteColors();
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
			ApplyCustomPaletteColors();
		});
		return;
	} else {
		Window::Theme::ToggleNightMode(path);
		Window::Theme::KeepApplied();
	}
	ApplyCustomPaletteColors();
}

void ApplyLightTheme(Window::Controller *window) {
	if (!Window::Theme::IsNightMode()) {
		Window::Theme::ApplyDefaultWithPath(QString());
		Window::Theme::KeepApplied();
	} else if (window) {
		Window::Theme::ToggleNightModeWithConfirmation(window, [=] {
			Window::Theme::ToggleNightMode();
			Window::Theme::KeepApplied();
			ApplyCustomPaletteColors();
		});
		return;
	} else {
		Window::Theme::ToggleNightMode();
		Window::Theme::KeepApplied();
	}
	ApplyCustomPaletteColors();
}

void ApplyCustomPaletteColors() {
	const auto s = CurrentSettings();
	auto changed = false;

	const auto setKey = [&](const char *key, const QColor &c) {
		const auto res = style::main_palette::setColor(
			QLatin1String(key),
			uchar(c.red()),
			uchar(c.green()),
			uchar(c.blue()),
			uchar(c.alpha()));
		if (res == style::palette::SetResult::Ok) {
			changed = true;
		}
	};

	const auto applyToKeys = [&](const QString &hex, std::initializer_list<const char*> keys) {
		if (hex.isEmpty()) {
			return;
		}
		const auto c = QColor(hex);
		if (!c.isValid()) {
			return;
		}
		for (const auto *key : keys) {
			setKey(key, c);
		}
	};

	// Make the left folders sidebar crisp white in Light Mode.
	if (!Window::Theme::IsNightMode()) {
		setKey("sideBarBg", QColor(255, 255, 255));
		setKey("sideBarBgActive", QColor(238, 243, 252));
		setKey("sideBarBgRipple", QColor(226, 234, 248));
		setKey("sideBarTextFg", QColor(91, 107, 127));
		setKey("sideBarTextFgActive", QColor(37, 99, 235));
		setKey("sideBarIconFg", QColor(100, 116, 139));
		setKey("sideBarIconFgActive", QColor(37, 99, 235));
	}

	applyToKeys(s.customTextColor, {
		"windowFg",
		"windowBoldFg",
		"windowFgOver",
		"historyTextInFg",
		"historyTextOutFg",
		"dialogsNameFg",
		"dialogsNameFgOver",
		"dialogsNameFgActive",
		"dialogsTextFg",
		"dialogsTextFgOver",
		"dialogsTextFgActive",
		"topBarTitleFg",
		"historyComposeAreaFg",
	});

	applyToKeys(s.customBadgeColor, {
		"dialogsUnreadBg",
		"dialogsUnreadBgOver",
		"dialogsUnreadBgActive",
		"dialogsUnreadBgMuted",
		"dialogsUnreadBgMutedOver",
		"dialogsUnreadBgMutedActive",
		"sideBarBadgeBg",
		"sideBarBadgeBgMuted",
		"mainMenuCloudBg",
	});

	if (changed) {
		style::NotifyPaletteChanged();
	}
}

void MarkMessageDeleted(FullMsgId id) {
	auto &store = GlobalDeletedStore();
	std::lock_guard<std::mutex> lock(store.mutex);
	store.ids.insert(PackFullMsgId(id));
}

bool IsMessageDeleted(FullMsgId id) {
	auto &store = GlobalDeletedStore();
	std::lock_guard<std::mutex> lock(store.mutex);
	return store.ids.find(PackFullMsgId(id)) != store.ids.end();
}

} // namespace Senta
