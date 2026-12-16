/*
This file is part of Aether, a Telegram Desktop fork.
*/
#include "senta/senta_settings.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "settings.h"
#include "ui/style/style_core_palette.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtGui/QColor>

#include <deque>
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
constexpr auto kKeyCursorEffect = std::string_view("senta_cursor_effect");
constexpr auto kKeyCursorDensity = std::string_view("senta_cursor_density");
constexpr auto kKeyCursorSize = std::string_view("senta_cursor_size");
constexpr auto kKeyCursorSpeed = std::string_view("senta_cursor_speed");
constexpr auto kKeyAudioEnabled = std::string_view("senta_audio_enabled");
constexpr auto kKeyAudioStyle = std::string_view("senta_audio_style");
constexpr auto kKeyAudioSensitivity = std::string_view("senta_audio_sens");
constexpr auto kKeyAudioBarWidth = std::string_view("senta_audio_bar_w");
constexpr auto kKeyAudioBarGap = std::string_view("senta_audio_bar_gap");
constexpr auto kKeyKeepDeleted = std::string_view("senta_keep_deleted");
constexpr auto kKeyShowSeconds = std::string_view("senta_show_seconds");
constexpr auto kKeyShowPeerIds = std::string_view("senta_show_peer_ids");
constexpr auto kKeyHideTyping = std::string_view("senta_hide_typing");
constexpr auto kKeyHideStories = std::string_view("senta_hide_stories");
constexpr auto kKeyGhostReadMessages = std::string_view("senta_ghost_read_messages");
constexpr auto kKeyGhostReadStories = std::string_view("senta_ghost_read_stories");
constexpr auto kKeySaveEditHistory = std::string_view("senta_save_edit_history");
constexpr auto kKeySaveDisappearingMedia = std::string_view("senta_save_disappearing_media");
constexpr auto kKeyBypassNoForwards = std::string_view("senta_bypass_no_forwards");
constexpr auto kKeyConfirmCalls = std::string_view("senta_confirm_calls");
constexpr auto kKeyEnableDpiBypass = std::string_view("senta_enable_dpi_bypass");
constexpr auto kKeyDpiBypassPreset = std::string_view("senta_dpi_bypass_preset");
constexpr auto kKeyDpiBypassCustomArgs = std::string_view("senta_dpi_bypass_custom_args");
constexpr auto kKeyDpiConfigVersion = std::string_view("senta_dpi_cfg_ver");
constexpr auto kDpiConfigVersion = 2;
constexpr auto kLegacyDpiBypassArgs = "--split 1 --disorder 1 --tlsrec 1+s";
constexpr auto kKeyGlowColor = std::string_view("senta_glow_color");
constexpr auto kKeySpecColor = std::string_view("senta_spec_color");
constexpr auto kKeyCursorColor = std::string_view("senta_cursor_color");
constexpr auto kKeyVisColor = std::string_view("senta_vis_color");
constexpr auto kKeyTextColor = std::string_view("senta_text_color");
constexpr auto kKeyBadgeColor = std::string_view("senta_badge_color");
constexpr auto kKeyGrayTheme = std::string_view("senta_gray_theme");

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
	bool loaded = false;
	std::deque<uint64> order;
	std::unordered_set<uint64> ids;
};

DeletedStore &GlobalDeletedStore() {
	static DeletedStore store;
	return store;
}

uint64 PackFullMsgId(FullMsgId id) {
	return (uint64(id.peer.value) * 11400714819323198485ULL) ^ uint64(id.msg.bare);
}

QString DeletedStoragePath() {
	return cWorkingDir() + u"tdata/aether_deleted.json"_q;
}

void EnsureDeletedLoadedLocked(DeletedStore &store) {
	if (store.loaded) {
		return;
	}
	store.loaded = true;
	QFile file(DeletedStoragePath());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto doc = QJsonDocument::fromJson(file.readAll());
	file.close();
	if (!doc.isArray()) {
		return;
	}
	const auto arr = doc.array();
	for (const auto &v : arr) {
		bool ok = false;
		const auto val = v.toString().toULongLong(&ok);
		if (ok && store.ids.insert(val).second) {
			store.order.push_back(val);
		}
	}
}

void SaveDeletedLocked(const DeletedStore &store) {
	const auto path = DeletedStoragePath();
	QDir().mkpath(QFileInfo(path).absolutePath());
	QJsonArray arr;
	for (const auto v : store.order) {
		arr.append(QString::number(qulonglong(v)));
	}
	QFile file(path);
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		file.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
		file.close();
	}
}

struct State {
	bool loaded = false;
	bool paletteHooked = false;
	bool applyingPalette = false;
	bool switchingTheme = false;
	Settings cached;
	rpl::event_stream<> changes;
	rpl::lifetime paletteLifetime;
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
	s.cursorEffect = static_cast<CursorEffect>(std::clamp(int(s.cursorEffect), 0, 6));
	s.glowColor = NormalizeHexColor(s.glowColor);
	s.specColor = NormalizeHexColor(s.specColor);
	s.cursorFieldColor = NormalizeHexColor(s.cursorFieldColor);
	s.visualizerColor = NormalizeHexColor(s.visualizerColor);
	s.customTextColor = NormalizeHexColor(s.customTextColor);
	s.customBadgeColor = NormalizeHexColor(s.customBadgeColor);
	const auto styleInt = std::clamp(int(s.audioStyle), 0, 2);
	s.audioStyle = static_cast<AudioStyle>(styleInt);
	if (s.logoText.trimmed().isEmpty()) {
		s.logoText = u".senta"_q;
	}
	s.dpiBypassPreset = std::clamp(s.dpiBypassPreset, 0, 4);
	if (s.dpiBypassCustomArgs.trimmed().isEmpty()) {
		s.dpiBypassCustomArgs = QString::fromLatin1(kDefaultDpiBypassArgs);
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
	s.cursorEffect = static_cast<CursorEffect>(
		prefs.readPref<int>(kKeyCursorEffect, int(s.cursorEffect)));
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
	s.showSecondsInTime = prefs.readPref<bool>(kKeyShowSeconds, s.showSecondsInTime);
	s.showPeerIds = prefs.readPref<bool>(kKeyShowPeerIds, s.showPeerIds);
	s.hideTypingStatus = prefs.readPref<bool>(kKeyHideTyping, s.hideTypingStatus);
	s.hideStories = prefs.readPref<bool>(kKeyHideStories, s.hideStories);
	s.ghostReadMessages = prefs.readPref<bool>(kKeyGhostReadMessages, s.ghostReadMessages);
	s.ghostReadStories = prefs.readPref<bool>(kKeyGhostReadStories, s.ghostReadStories);
	s.saveEditHistory = prefs.readPref<bool>(kKeySaveEditHistory, s.saveEditHistory);
	s.saveDisappearingMedia = prefs.readPref<bool>(kKeySaveDisappearingMedia, s.saveDisappearingMedia);
	s.bypassNoForwards = prefs.readPref<bool>(kKeyBypassNoForwards, s.bypassNoForwards);
	s.confirmCalls = prefs.readPref<bool>(kKeyConfirmCalls, s.confirmCalls);
	s.enableDpiBypass = prefs.readPref<bool>(kKeyEnableDpiBypass, s.enableDpiBypass);
	s.dpiBypassPreset = prefs.readPref<int>(kKeyDpiBypassPreset, s.dpiBypassPreset);
	if (const auto rawArgs = prefs.readPref<QByteArray>(kKeyDpiBypassCustomArgs); !rawArgs.isEmpty()) {
		s.dpiBypassCustomArgs = QString::fromUtf8(rawArgs);
	}
	if (prefs.readPref<int>(kKeyDpiConfigVersion, 0) < kDpiConfigVersion) {
		s.enableDpiBypass = true;
		if (s.dpiBypassCustomArgs.trimmed() == QString::fromLatin1(kLegacyDpiBypassArgs)) {
			s.dpiBypassCustomArgs = QString::fromLatin1(kDefaultDpiBypassArgs);
		}
		prefs.writePref<int>(kKeyDpiConfigVersion, kDpiConfigVersion);
		prefs.writePref<bool>(kKeyEnableDpiBypass, s.enableDpiBypass);
		prefs.writePref<QByteArray>(kKeyDpiBypassCustomArgs, s.dpiBypassCustomArgs.toUtf8());
	}
	const auto readStr = [&](std::string_view key) {
		const auto raw = prefs.readPref<QByteArray>(key);
		return raw.isEmpty() ? QString() : QString::fromUtf8(raw);
	};
	s.glowColor = readStr(kKeyGlowColor);
	s.specColor = readStr(kKeySpecColor);
	s.cursorFieldColor = readStr(kKeyCursorColor);
	s.visualizerColor = readStr(kKeyVisColor);
	s.customTextColor = readStr(kKeyTextColor);
	s.customBadgeColor = readStr(kKeyBadgeColor);
	s.grayTheme = prefs.readPref<bool>(kKeyGrayTheme, s.grayTheme);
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
		prefs.writePref<int>(kKeyCursorEffect, int(clean.cursorEffect));
		prefs.writePref<int>(kKeyCursorDensity, clean.cursorFieldDensity);
		prefs.writePref<int>(kKeyCursorSize, clean.cursorFieldSize);
		prefs.writePref<int>(kKeyCursorSpeed, clean.cursorFollowSpeed);
		prefs.writePref<bool>(kKeyAudioEnabled, clean.audioEnabled);
		prefs.writePref<int>(kKeyAudioStyle, int(clean.audioStyle));
		prefs.writePref<int>(kKeyAudioSensitivity, clean.audioSensitivity);
		prefs.writePref<int>(kKeyAudioBarWidth, clean.audioBarWidth);
		prefs.writePref<int>(kKeyAudioBarGap, clean.audioBarGap);
		prefs.writePref<bool>(kKeyKeepDeleted, clean.keepDeletedMessages);
		prefs.writePref<bool>(kKeyShowSeconds, clean.showSecondsInTime);
		prefs.writePref<bool>(kKeyShowPeerIds, clean.showPeerIds);
		prefs.writePref<bool>(kKeyHideTyping, clean.hideTypingStatus);
		prefs.writePref<bool>(kKeyHideStories, clean.hideStories);
		prefs.writePref<bool>(kKeyGhostReadMessages, clean.ghostReadMessages);
		prefs.writePref<bool>(kKeyGhostReadStories, clean.ghostReadStories);
		prefs.writePref<bool>(kKeySaveEditHistory, clean.saveEditHistory);
		prefs.writePref<bool>(kKeySaveDisappearingMedia, clean.saveDisappearingMedia);
		prefs.writePref<bool>(kKeyBypassNoForwards, clean.bypassNoForwards);
		prefs.writePref<bool>(kKeyConfirmCalls, clean.confirmCalls);
		prefs.writePref<bool>(kKeyEnableDpiBypass, clean.enableDpiBypass);
		prefs.writePref<int>(kKeyDpiBypassPreset, clean.dpiBypassPreset);
		prefs.writePref<QByteArray>(kKeyDpiBypassCustomArgs, clean.dpiBypassCustomArgs.toUtf8());
		prefs.writePref<QByteArray>(kKeyGlowColor, clean.glowColor.toUtf8());
		prefs.writePref<QByteArray>(kKeySpecColor, clean.specColor.toUtf8());
		prefs.writePref<QByteArray>(kKeyCursorColor, clean.cursorFieldColor.toUtf8());
		prefs.writePref<QByteArray>(kKeyVisColor, clean.visualizerColor.toUtf8());
		prefs.writePref<QByteArray>(kKeyTextColor, clean.customTextColor.toUtf8());
		prefs.writePref<QByteArray>(kKeyBadgeColor, clean.customBadgeColor.toUtf8());
		prefs.writePref<bool>(kKeyGrayTheme, clean.grayTheme);
		Core::App().saveSettingsDelayed();
	}
	ApplyCustomPaletteColors();
	state.changes.fire({});
}

rpl::producer<> SettingsChanges() {
	return GlobalState().changes.events();
}

QByteArray ExportSettingsJson() {
	const auto s = CurrentSettings();
	QJsonObject obj;
	obj[u"enabled"_q] = s.enabled;
	obj[u"particleCount"_q] = s.particleCount;
	obj[u"particleSpeed"_q] = s.particleSpeed;
	obj[u"particleSize"_q] = s.particleSize;
	obj[u"mouseInteract"_q] = s.mouseInteract;
	obj[u"bgGlowIntensity"_q] = s.bgGlowIntensity;
	obj[u"logoEnabled"_q] = s.logoEnabled;
	obj[u"logoText"_q] = s.logoText;
	obj[u"logoGlowIntensity"_q] = s.logoGlowIntensity;
	obj[u"showParticlesInChat"_q] = s.showParticlesInChat;
	obj[u"showParticlesInDialogs"_q] = s.showParticlesInDialogs;
	obj[u"showVisualizerInChat"_q] = s.showVisualizerInChat;
	obj[u"showLogoInOpenChat"_q] = s.showLogoInOpenChat;
	obj[u"uiGlowEnabled"_q] = s.uiGlowEnabled;
	obj[u"cursorEffect"_q] = int(s.cursorEffect);
	obj[u"cursorFieldDensity"_q] = s.cursorFieldDensity;
	obj[u"cursorFieldSize"_q] = s.cursorFieldSize;
	obj[u"cursorFollowSpeed"_q] = s.cursorFollowSpeed;
	obj[u"audioEnabled"_q] = s.audioEnabled;
	obj[u"audioStyle"_q] = int(s.audioStyle);
	obj[u"audioSensitivity"_q] = s.audioSensitivity;
	obj[u"audioBarWidth"_q] = s.audioBarWidth;
	obj[u"audioBarGap"_q] = s.audioBarGap;
	obj[u"keepDeletedMessages"_q] = s.keepDeletedMessages;
	obj[u"showSecondsInTime"_q] = s.showSecondsInTime;
	obj[u"showPeerIds"_q] = s.showPeerIds;
	obj[u"hideTypingStatus"_q] = s.hideTypingStatus;
	obj[u"hideStories"_q] = s.hideStories;
	obj[u"ghostReadMessages"_q] = s.ghostReadMessages;
	obj[u"ghostReadStories"_q] = s.ghostReadStories;
	obj[u"saveEditHistory"_q] = s.saveEditHistory;
	obj[u"saveDisappearingMedia"_q] = s.saveDisappearingMedia;
	obj[u"bypassNoForwards"_q] = s.bypassNoForwards;
	obj[u"confirmCalls"_q] = s.confirmCalls;
	obj[u"enableDpiBypass"_q] = s.enableDpiBypass;
	obj[u"dpiBypassPreset"_q] = s.dpiBypassPreset;
	obj[u"dpiBypassCustomArgs"_q] = s.dpiBypassCustomArgs;
	obj[u"glowColor"_q] = s.glowColor;
	obj[u"specColor"_q] = s.specColor;
	obj[u"cursorFieldColor"_q] = s.cursorFieldColor;
	obj[u"visualizerColor"_q] = s.visualizerColor;
	obj[u"customTextColor"_q] = s.customTextColor;
	obj[u"customBadgeColor"_q] = s.customBadgeColor;
	obj[u"grayTheme"_q] = s.grayTheme;
	return QJsonDocument(obj).toJson(QJsonDocument::Indented);
}

bool ImportSettingsJson(const QByteArray &data) {
	QJsonParseError err;
	const auto doc = QJsonDocument::fromJson(data, &err);
	if (err.error != QJsonParseError::NoError || !doc.isObject()) {
		return false;
	}
	const auto obj = doc.object();
	auto s = CurrentSettings();
	const auto readBool = [&](const QString &k, bool &dst) {
		if (obj.contains(k) && obj[k].isBool()) dst = obj[k].toBool();
	};
	const auto readInt = [&](const QString &k, int &dst) {
		if (obj.contains(k) && obj[k].isDouble()) dst = obj[k].toInt();
	};
	const auto readStr = [&](const QString &k, QString &dst) {
		if (obj.contains(k) && obj[k].isString()) dst = obj[k].toString();
	};
	readBool(u"enabled"_q, s.enabled);
	readInt(u"particleCount"_q, s.particleCount);
	readInt(u"particleSpeed"_q, s.particleSpeed);
	readInt(u"particleSize"_q, s.particleSize);
	readBool(u"mouseInteract"_q, s.mouseInteract);
	readInt(u"bgGlowIntensity"_q, s.bgGlowIntensity);
	readBool(u"logoEnabled"_q, s.logoEnabled);
	readStr(u"logoText"_q, s.logoText);
	readInt(u"logoGlowIntensity"_q, s.logoGlowIntensity);
	readBool(u"showParticlesInChat"_q, s.showParticlesInChat);
	readBool(u"showParticlesInDialogs"_q, s.showParticlesInDialogs);
	readBool(u"showVisualizerInChat"_q, s.showVisualizerInChat);
	readBool(u"showLogoInOpenChat"_q, s.showLogoInOpenChat);
	readBool(u"uiGlowEnabled"_q, s.uiGlowEnabled);
	auto ce = int(s.cursorEffect);
	readInt(u"cursorEffect"_q, ce);
	s.cursorEffect = static_cast<CursorEffect>(ce);
	readInt(u"cursorFieldDensity"_q, s.cursorFieldDensity);
	readInt(u"cursorFieldSize"_q, s.cursorFieldSize);
	readInt(u"cursorFollowSpeed"_q, s.cursorFollowSpeed);
	readBool(u"audioEnabled"_q, s.audioEnabled);
	auto as = int(s.audioStyle);
	readInt(u"audioStyle"_q, as);
	s.audioStyle = static_cast<AudioStyle>(as);
	readInt(u"audioSensitivity"_q, s.audioSensitivity);
	readInt(u"audioBarWidth"_q, s.audioBarWidth);
	readInt(u"audioBarGap"_q, s.audioBarGap);
	readBool(u"keepDeletedMessages"_q, s.keepDeletedMessages);
	readBool(u"showSecondsInTime"_q, s.showSecondsInTime);
	readBool(u"showPeerIds"_q, s.showPeerIds);
	readBool(u"hideTypingStatus"_q, s.hideTypingStatus);
	readBool(u"hideStories"_q, s.hideStories);
	readBool(u"ghostReadMessages"_q, s.ghostReadMessages);
	readBool(u"ghostReadStories"_q, s.ghostReadStories);
	readBool(u"saveEditHistory"_q, s.saveEditHistory);
	readBool(u"saveDisappearingMedia"_q, s.saveDisappearingMedia);
	readBool(u"bypassNoForwards"_q, s.bypassNoForwards);
	readBool(u"confirmCalls"_q, s.confirmCalls);
	readBool(u"enableDpiBypass"_q, s.enableDpiBypass);
	readInt(u"dpiBypassPreset"_q, s.dpiBypassPreset);
	readStr(u"dpiBypassCustomArgs"_q, s.dpiBypassCustomArgs);
	readStr(u"glowColor"_q, s.glowColor);
	readStr(u"specColor"_q, s.specColor);
	readStr(u"cursorFieldColor"_q, s.cursorFieldColor);
	readStr(u"visualizerColor"_q, s.visualizerColor);
	readStr(u"customTextColor"_q, s.customTextColor);
	readStr(u"customBadgeColor"_q, s.customBadgeColor);
	readBool(u"grayTheme"_q, s.grayTheme);
	SaveSettings(s);
	return true;
}

QString ThemePath() {
	return kThemePath.utf16();
}

void ResetCustomColorsForPreset(bool grayTheme = false) {
	auto s = CurrentSettings();
	s.glowColor.clear();
	s.specColor.clear();
	s.cursorFieldColor.clear();
	s.visualizerColor.clear();
	s.customTextColor.clear();
	s.customBadgeColor.clear();
	s.grayTheme = grayTheme;
	SaveSettings(s);
}

void ApplyTheme(Window::Controller *window) {
	ResetCustomColorsForPreset(false);
	const auto path = ThemePath();
	const auto applyDark = [=] {
		auto &st = GlobalState();
		st.switchingTheme = true;
		{
			const auto guard = gsl::finally([&] {
				st.switchingTheme = false;
			});
			if (Window::Theme::IsNightMode()) {
				Window::Theme::ApplyDefaultWithPath(path);
				Window::Theme::KeepApplied();
			} else {
				Window::Theme::ToggleNightMode(path);
				Window::Theme::KeepApplied();
			}
		}
		ApplyCustomPaletteColors();
	};
	if (Window::Theme::IsNightMode() || !window) {
		applyDark();
	} else {
		Window::Theme::ToggleNightModeWithConfirmation(window, applyDark);
	}
}

void ApplyGrayTheme(Window::Controller *window) {
	ResetCustomColorsForPreset(true);
	const auto path = ThemePath();
	const auto applyGray = [=] {
		auto &st = GlobalState();
		st.switchingTheme = true;
		{
			const auto guard = gsl::finally([&] {
				st.switchingTheme = false;
			});
			if (Window::Theme::IsNightMode()) {
				Window::Theme::ApplyDefaultWithPath(path);
				Window::Theme::KeepApplied();
			} else {
				Window::Theme::ToggleNightMode(path);
				Window::Theme::KeepApplied();
			}
		}
		ApplyCustomPaletteColors();
	};
	if (Window::Theme::IsNightMode() || !window) {
		applyGray();
	} else {
		Window::Theme::ToggleNightModeWithConfirmation(window, applyGray);
	}
}

void ApplyLightTheme(Window::Controller *window) {
	ResetCustomColorsForPreset(false);
	const auto applyLight = [=] {
		auto &st = GlobalState();
		st.switchingTheme = true;
		{
			const auto guard = gsl::finally([&] {
				st.switchingTheme = false;
			});
			if (!Window::Theme::IsNightMode()) {
				Window::Theme::ApplyDefaultWithPath(QString());
				Window::Theme::KeepApplied();
			} else {
				Window::Theme::ToggleNightMode(QString());
				Window::Theme::KeepApplied();
			}
		}
		ApplyCustomPaletteColors();
	};
	if (!Window::Theme::IsNightMode() || !window) {
		applyLight();
	} else {
		Window::Theme::ToggleNightModeWithConfirmation(window, applyLight);
	}
}

void ApplyCustomPaletteColors() {
	auto &state = GlobalState();
	if (state.applyingPalette || state.switchingTheme) {
		return;
	}
	if (!state.paletteHooked) {
		state.paletteHooked = true;
		style::PaletteChanged(
		) | rpl::on_next([] {
			ApplyCustomPaletteColors();
		}, state.paletteLifetime);
	}
	state.applyingPalette = true;
	const auto guard = gsl::finally([&] {
		state.applyingPalette = false;
	});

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

	// Night Mode: always keep unread badge numbers crisp white (matching folder badges),
	// and apply the complete dark-gray graphite palette when .senta Gray Theme is active.
	if (Window::Theme::IsNightMode()) {
		setKey("dialogsUnreadFg", QColor(255, 255, 255));
		setKey("dialogsUnreadFgOver", QColor(255, 255, 255));
		setKey("dialogsUnreadFgActive", QColor(255, 255, 255));
		setKey("sideBarBadgeFg", QColor(255, 255, 255));

		if (s.grayTheme) {
			// Surfaces & windows (dark graphite gray)
			setKey("windowBg", QColor(22, 24, 29));
			setKey("windowBgOver", QColor(31, 34, 42));
			setKey("windowBgRipple", QColor(40, 44, 54));
			setKey("windowFg", QColor(236, 239, 244));
			setKey("windowFgOver", QColor(255, 255, 255));
			setKey("windowBoldFg", QColor(245, 247, 250));
			setKey("windowBoldFgOver", QColor(255, 255, 255));
			setKey("windowSubTextFg", QColor(148, 160, 178));
			setKey("windowSubTextFgOver", QColor(180, 190, 205));
			setKey("titleBg", QColor(22, 24, 29));
			setKey("titleBgActive", QColor(22, 24, 29));
			setKey("titleFg", QColor(148, 160, 178));
			setKey("titleFgActive", QColor(245, 247, 250));
			setKey("topBarBg", QColor(22, 24, 29));
			setKey("historyComposeAreaBg", QColor(22, 24, 29));
			setKey("historyComposeAreaFg", QColor(236, 239, 244));
			setKey("mediaPlayerBg", QColor(22, 24, 29));
			setKey("emojiPanBg", QColor(24, 27, 33));
			setKey("emojiPanCategories", QColor(19, 21, 26));
			setKey("mainMenuBg", QColor(22, 24, 29));
			setKey("mainMenuCoverBg", QColor(30, 33, 41));
			setKey("mainMenuCoverFg", QColor(245, 247, 250));
			setKey("boxBg", QColor(25, 28, 34));
			setKey("boxTitleFg", QColor(245, 247, 250));
			setKey("boxTextFg", QColor(236, 239, 244));

			// Dialogs list
			setKey("dialogsBg", QColor(22, 24, 29));
			setKey("dialogsBgOver", QColor(30, 34, 42));
			setKey("dialogsBgRipple", QColor(39, 44, 54));
			setKey("dialogsBgActive", QColor(37, 43, 54));
			setKey("dialogsNameFg", QColor(240, 243, 247));
			setKey("dialogsNameFgOver", QColor(255, 255, 255));
			setKey("dialogsNameFgActive", QColor(255, 255, 255));
			setKey("dialogsTextFg", QColor(150, 161, 178));
			setKey("dialogsTextFgOver", QColor(178, 188, 203));
			setKey("dialogsTextFgActive", QColor(197, 206, 219));
			setKey("dialogsDateFg", QColor(133, 145, 163));
			setKey("dialogsDateFgOver", QColor(160, 172, 190));
			setKey("dialogsDateFgActive", QColor(175, 186, 204));
			setKey("dialogsUnreadBg", QColor(75, 89, 112));
			setKey("dialogsUnreadBgOver", QColor(88, 104, 130));
			setKey("dialogsUnreadBgActive", QColor(88, 104, 130));
			setKey("dialogsUnreadBgMuted", QColor(47, 53, 66));
			setKey("dialogsUnreadBgMutedOver", QColor(59, 66, 82));
			setKey("dialogsUnreadBgMutedActive", QColor(59, 66, 82));

			// Message bubbles & service pills
			setKey("msgInBg", QColor(32, 36, 44));
			setKey("msgInBgSelected", QColor(44, 52, 66));
			setKey("msgOutBg", QColor(42, 49, 62));
			setKey("msgOutBgSelected", QColor(55, 65, 84));
			setKey("msgServiceBg", QColor(30, 34, 42, 215));
			setKey("msgServiceBgSelected", QColor(44, 51, 64, 230));
			setKey("msgServiceFg", QColor(216, 222, 233));
			setKey("historyTextInFg", QColor(236, 239, 244));
			setKey("historyTextOutFg", QColor(236, 239, 244));
			setKey("msgInDateFg", QColor(142, 153, 171));
			setKey("msgOutDateFg", QColor(157, 169, 188));

			// Folders sidebar
			setKey("sideBarBg", QColor(20, 22, 27));
			setKey("sideBarBgActive", QColor(35, 40, 51));
			setKey("sideBarBgRipple", QColor(44, 50, 64));
			setKey("sideBarTextFg", QColor(148, 160, 178));
			setKey("sideBarTextFgActive", QColor(245, 247, 250));
			setKey("sideBarIconFg", QColor(148, 160, 178));
			setKey("sideBarIconFgActive", QColor(245, 247, 250));
			setKey("sideBarBadgeBg", QColor(75, 89, 112));
			setKey("sideBarBadgeBgActive", QColor(88, 104, 130));
			setKey("sideBarBadgeBgMuted", QColor(47, 53, 66));
			setKey("sideBarBadgeBgMutedActive", QColor(59, 66, 82));
		}
	}

	// Complete cohesive Light Mode (.senta White) palette across all surfaces.
	if (!Window::Theme::IsNightMode()) {
		// Surfaces & windows
		setKey("windowBg", QColor(255, 255, 255));
		setKey("windowBgOver", QColor(241, 245, 251));
		setKey("windowBgRipple", QColor(228, 236, 248));
		setKey("windowFg", QColor(20, 24, 32));
		setKey("windowFgOver", QColor(15, 23, 42));
		setKey("windowBoldFg", QColor(15, 23, 42));
		setKey("windowBoldFgOver", QColor(15, 23, 42));
		setKey("windowSubTextFg", QColor(100, 116, 139));
		setKey("windowSubTextFgOver", QColor(71, 85, 105));
		setKey("windowBgActive", QColor(59, 130, 246));
		setKey("windowActiveTextFg", QColor(37, 99, 235));
		setKey("titleBg", QColor(255, 255, 255));
		setKey("titleBgActive", QColor(255, 255, 255));
		setKey("titleFg", QColor(71, 85, 105));
		setKey("titleFgActive", QColor(15, 23, 42));
		setKey("topBarBg", QColor(255, 255, 255));
		setKey("historyComposeAreaBg", QColor(255, 255, 255));
		setKey("historyComposeAreaFg", QColor(20, 24, 32));
		setKey("mediaPlayerBg", QColor(255, 255, 255));
		setKey("emojiPanBg", QColor(255, 255, 255));
		setKey("emojiPanCategories", QColor(246, 248, 252));
		setKey("mainMenuBg", QColor(255, 255, 255));
		setKey("mainMenuCoverBg", QColor(244, 247, 252));
		setKey("mainMenuCoverFg", QColor(15, 23, 42));
		setKey("boxBg", QColor(255, 255, 255));
		setKey("boxTitleFg", QColor(15, 23, 42));
		setKey("boxTextFg", QColor(20, 24, 32));

		// Dialogs list
		setKey("dialogsBg", QColor(255, 255, 255));
		setKey("dialogsBgOver", QColor(243, 246, 252));
		setKey("dialogsBgRipple", QColor(232, 239, 250));
		setKey("dialogsBgActive", QColor(230, 239, 253));
		setKey("dialogsNameFg", QColor(15, 23, 42));
		setKey("dialogsNameFgOver", QColor(15, 23, 42));
		setKey("dialogsNameFgActive", QColor(15, 23, 42));
		setKey("dialogsTextFg", QColor(100, 116, 139));
		setKey("dialogsTextFgOver", QColor(71, 85, 105));
		setKey("dialogsTextFgActive", QColor(51, 65, 85));
		setKey("dialogsDateFg", QColor(100, 116, 139));
		setKey("dialogsDateFgOver", QColor(71, 85, 105));
		setKey("dialogsDateFgActive", QColor(71, 85, 105));
		setKey("dialogsUnreadBg", QColor(59, 130, 246));
		setKey("dialogsUnreadBgOver", QColor(37, 99, 235));
		setKey("dialogsUnreadBgActive", QColor(37, 99, 235));
		setKey("dialogsUnreadBgMuted", QColor(203, 213, 225));
		setKey("dialogsUnreadBgMutedOver", QColor(148, 163, 184));
		setKey("dialogsUnreadBgMutedActive", QColor(148, 163, 184));
		setKey("dialogsUnreadFg", QColor(255, 255, 255));
		setKey("dialogsUnreadFgOver", QColor(255, 255, 255));
		setKey("dialogsUnreadFgActive", QColor(255, 255, 255));

		// Message bubbles & service pills (clean frost blue-white, no green)
		setKey("msgInBg", QColor(242, 245, 250));
		setKey("msgInBgSelected", QColor(220, 232, 251));
		setKey("msgOutBg", QColor(227, 238, 255));
		setKey("msgOutBgSelected", QColor(199, 222, 255));
		setKey("msgServiceBg", QColor(232, 238, 247, 225));
		setKey("msgServiceBgSelected", QColor(214, 224, 240, 235));
		setKey("msgServiceFg", QColor(71, 85, 105));
		setKey("historyTextInFg", QColor(20, 24, 32));
		setKey("historyTextOutFg", QColor(20, 24, 32));
		setKey("msgInDateFg", QColor(100, 116, 139));
		setKey("msgOutDateFg", QColor(59, 108, 183));

		// Folders sidebar (crisp white)
		setKey("sideBarBg", QColor(255, 255, 255));
		setKey("sideBarBgActive", QColor(232, 240, 254));
		setKey("sideBarBgRipple", QColor(220, 231, 250));
		setKey("sideBarTextFg", QColor(90, 104, 122));
		setKey("sideBarTextFgActive", QColor(37, 99, 235));
		setKey("sideBarIconFg", QColor(100, 116, 139));
		setKey("sideBarIconFgActive", QColor(37, 99, 235));
		setKey("sideBarBadgeBg", QColor(59, 130, 246));
		setKey("sideBarBadgeBgActive", QColor(37, 99, 235));
		setKey("sideBarBadgeBgMuted", QColor(203, 213, 225));
		setKey("sideBarBadgeBgMutedActive", QColor(148, 163, 184));
		setKey("sideBarBadgeFg", QColor(255, 255, 255));
	}

	applyToKeys(s.customTextColor, {
		"windowFg",
		"windowFgOver",
		"windowBoldFg",
		"windowBoldFgOver",
		"windowSubTextFg",
		"windowSubTextFgOver",
		"boxTextFg",
		"boxTitleFg",
		"boxTitleAdditionalFg",
		"historyTextInFg",
		"historyTextInFgSelected",
		"historyTextOutFg",
		"historyTextOutFgSelected",
		"msgInDateFg",
		"msgOutDateFg",
		"dialogsNameFg",
		"dialogsNameFgOver",
		"dialogsNameFgActive",
		"dialogsTextFg",
		"dialogsTextFgOver",
		"dialogsTextFgActive",
		"dialogsDateFg",
		"dialogsDateFgOver",
		"dialogsDateFgActive",
		"historyComposeAreaFg",
		"historyComposeAreaFgService",
		"sideBarTextFg",
		"sideBarTextFgActive",
		"sideBarIconFg",
		"sideBarIconFgActive",
	});

	if (!s.customBadgeColor.isEmpty()) {
		const auto badgeCol = QColor(s.customBadgeColor);
		if (badgeCol.isValid()) {
			applyToKeys(s.customBadgeColor, {
				"dialogsUnreadBg",
				"dialogsUnreadBgOver",
				"dialogsUnreadBgActive",
				"dialogsUnreadBgMuted",
				"dialogsUnreadBgMutedOver",
				"dialogsUnreadBgMutedActive",
				"sideBarBadgeBg",
				"sideBarBadgeBgActive",
				"sideBarBadgeBgMuted",
				"sideBarBadgeBgMutedActive",
				"mainMenuCloudBg",
			});
			const auto badgeFg = (badgeCol.lightness() > 155)
				? QColor(14, 16, 20)
				: QColor(255, 255, 255);
			setKey("dialogsUnreadFg", badgeFg);
			setKey("dialogsUnreadFgOver", badgeFg);
			setKey("dialogsUnreadFgActive", badgeFg);
			setKey("sideBarBadgeFg", badgeFg);
		}
	}

	if (changed) {
		style::NotifyPaletteChanged();
	}
}

void MarkMessageDeleted(FullMsgId id) {
	auto &store = GlobalDeletedStore();
	std::lock_guard<std::mutex> lock(store.mutex);
	EnsureDeletedLoadedLocked(store);
	const auto packed = PackFullMsgId(id);
	if (store.ids.insert(packed).second) {
		store.order.push_back(packed);
		while (store.order.size() > 4000) {
			store.ids.erase(store.order.front());
			store.order.pop_front();
		}
		SaveDeletedLocked(store);
	}
}

bool IsMessageDeleted(FullMsgId id) {
	auto &store = GlobalDeletedStore();
	std::lock_guard<std::mutex> lock(store.mutex);
	EnsureDeletedLoadedLocked(store);
	return store.ids.find(PackFullMsgId(id)) != store.ids.end();
}

} // namespace Senta
