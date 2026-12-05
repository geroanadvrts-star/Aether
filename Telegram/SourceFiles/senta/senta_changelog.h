/*
This file is part of Aether, a Telegram Desktop fork.
*/
#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>

#include <vector>

namespace Senta {

struct ChangelogEntry {
	QString version;
	QString date;
	QStringList itemsRu;
	QStringList itemsEn;
};

inline const std::vector<ChangelogEntry> &ChangelogEntries() {
	static const std::vector<ChangelogEntry> kEntries = {
		{
			QString::fromUtf8("v1.0.2"),
			QString::fromUtf8("2026-12-05"),
			{
				QString::fromUtf8("Фирменная иконка Aether (обсидиановый стеклянный сквиркл с серебряным бумажным самолётиком и светящимся орбитальным ореолом) для исполняемого файла, панели задач, трея и окна."),
				QString::fromUtf8("Новая тёмно-серая графитовая тема .senta Gray Theme со светлым текстом и сохранением состояния между перезапусками."),
				QString::fromUtf8("Ярко-белые цифры счётчиков непрочитанных сообщений в тёмных темах (Black и Gray) в едином стиле со счётчиками папок."),
			},
			{
				QString::fromUtf8("Custom Aether desktop icon (obsidian glass squircle with silver paper-plane and glowing orbital halo) across executable, taskbar, tray, and window resources."),
				QString::fromUtf8("New .senta Gray Theme dark-gray graphite preset with light text and persistent state across restarts."),
				QString::fromUtf8("Bright white unread badge numbers in dark themes (Black & Gray), matching the folder sidebar badges."),
			},
		},
		{
			QString::fromUtf8("v1.0.1"),
			QString::fromUtf8("2026-12-05"),
			{
				QString::fromUtf8("Ребрендинг клиента в Aether (заголовок окна, брендинг, имя файла пресетов aether-senta-preset.json и релизные сборки) с сохранением визуального движка .senta."),
				QString::fromUtf8("Переливающаяся полноэкранная скруглённая рамка (60 FPS) вокруг модальных окон .senta с попиксельно точной обрезкой и адаптацией под тему и кастомные цвета."),
				QString::fromUtf8("Встроенная панель журнала обновлений (Update Logs / Changelog) в настройках .senta Visuals с автоматическим выбором языка аккаунта (Русский / English)."),
				QString::fromUtf8("Исправлено переключение между .senta Black Theme и .senta White Theme в один клик (больше не нужно нажимать дважды)."),
			},
			{
				QString::fromUtf8("Rebranded the client to Aether (window title, branding, preset filename aether-senta-preset.json, and release artifacts) while keeping .senta as the visual engine."),
				QString::fromUtf8("Full-window 60 FPS shimmering rounded border on .senta modal windows with pixel-accurate clipping, adapting to the active theme and custom colors."),
				QString::fromUtf8("Built-in Update Logs / Changelog panel in .senta Visuals, automatically adapting to the active account language (Russian / English)."),
				QString::fromUtf8("Fixed single-click switching between .senta Black Theme and .senta White Theme (no longer requires clicking twice)."),
			},
		},
		{
			QString::fromUtf8("v1.0.0"),
			QString::fromUtf8("2026-12-05"),
			{
				QString::fromUtf8("Космический фон .senta с настраиваемыми частицами, звёздами в списке чатов, водяным знаком и плавным свечением панелей интерфейса (30 FPS)."),
				QString::fromUtf8("7 режимов эффектов курсора: None, Antigravity Halo, Constellation Web, Orbital Vortex, Sonar Ripples, Comet Trail и Magnetic Matrix с настройкой плотности, размера и скорости."),
				QString::fromUtf8("Аудиовизуализатор в реальном времени (Mirror, Bars, Wave) с регулировкой чувствительности, ширины и отступа полос."),
				QString::fromUtf8("Готовые темы .senta Black Theme и .senta White Theme, а также HSL-палитра для свечения, частиц, курсора, визуализатора, текста и бейджей уведомлений."),
				QString::fromUtf8("Anti-Delete: сохранение удалённых сообщений с визуальной пометкой."),
				QString::fromUtf8("QoL-функции: секунды во времени сообщений (HH:MM:SS), User/Chat ID и DC в профиле, скрытие статуса «печатает...», скрытие панели историй и переход к первому сообщению чата."),
				QString::fromUtf8("Экспорт и импорт пресетов настроек .senta в формате JSON."),
			},
			{
				QString::fromUtf8("Cosmic .senta background with customizable particles, chat-list stars, watermark, and smooth 30 FPS UI panel glow."),
				QString::fromUtf8("7 cursor effect modes: None, Antigravity Halo, Constellation Web, Orbital Vortex, Sonar Ripples, Comet Trail, and Magnetic Matrix with density, size, and speed sliders."),
				QString::fromUtf8("Real-time audio visualizer (Mirror, Bars, Wave) with sensitivity, bar width, and bar spacing controls."),
				QString::fromUtf8("Built-in .senta Black Theme and .senta White Theme presets plus an HSL color picker for glow, particles, cursor, visualizer, text, and notification badges."),
				QString::fromUtf8("Anti-Delete: preserves deleted messages with a visual marker."),
				QString::fromUtf8("QoL features: seconds in message timestamps (HH:MM:SS), User/Chat ID & DC in profiles, hide typing status, hide Stories bar, and Jump to First Message."),
				QString::fromUtf8("Export and import .senta settings presets as JSON."),
			},
		},
	};
	return kEntries;
}

} // namespace Senta
