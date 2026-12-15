# Aether Changelog

История обновлений настольного клиента **Aether** (форк Telegram Desktop с визуальным движком `.senta`).

## v1.1.0 — 2026-12-15

### Русский
- **Встроенный обход DPI (без VPN)** на базе ByeDPI (`ciadpi`): 5 стратегий (Базовый, Мобильные операторы, Проводной интернет, Агрессивный, Свой пресет с кастомными флагами), автоподбор порта от `127.0.0.1:10808`, автоподключение в настройках прокси и автозапуск при старте клиента.
- **Режим призрака**: чтение без галочек (`ghostReadMessages`) с ручным пунктом «Отметить прочитанным» в меню чата, а также анонимный просмотр историй (`ghostReadStories`).
- **История редактирования сообщений** (`saveEditHistory`): сохранение предыдущих версий текста и времени редактирования с диалогом «История изменений» в контекстном меню сообщения.
- **Сохранение исчезающих фото и видео** (`saveDisappearingMedia`): автосохранение TTL-медиа в `Pictures/Aether/Disappearing/` до удаления по таймеру и снятие защиты от скриншотов в просмотрщике.
- **Снятие запрета на копирование и пересылку** (`bypassNoForwards`): клиентский обход ограничений `noforwards` для чатов, каналов и историй.
- **Подтверждение перед звонком** (`confirmCalls`): диалог подтверждения перед началом аудио-, видео- или группового звонка.
- Обновлённый экран настроек `.senta` с группировкой по разделам «Приватность (Призрак)», «Обход блокировок (Без VPN)» и «Чаты и интерфейс».

### English
- **Built-in DPI Bypass (No VPN)** powered by ByeDPI (`ciadpi`): 5 presets (Basic, Mobile carriers, Wired ISP, Aggressive, Custom preset with custom flags), automatic free-port selection from `127.0.0.1:10808`, automatic SOCKS5 registration, and autostart on launch.
- **Ghost Mode**: read messages without sending read receipts (`ghostReadMessages`) with a manual "Mark as read" action in the chat menu, plus anonymous story viewing (`ghostReadStories`).
- **Message Edit History** (`saveEditHistory`): records previous message versions and edit timestamps, accessible via "Edit History" in the message context menu.
- **Save Disappearing Media** (`saveDisappearingMedia`): automatically saves TTL photos & videos to `Pictures/Aether/Disappearing/` before expiry and disables screenshot protection in the media viewer.
- **Bypass NoForwards** (`bypassNoForwards`): client-side bypass for copying, forwarding, and saving media in protected chats, channels, and stories.
- **Confirm Calls** (`confirmCalls`): confirmation dialog before starting outgoing voice, video, or group calls.
- Reorganized `.senta` settings into **Privacy (Ghost)**, **DPI Bypass (No VPN)**, and **Chats & Interface** sections.

## v1.0.2 — 2026-12-05

### Русский
- Фирменная иконка **Aether** (обсидиановый стеклянный сквиркл с серебряным бумажным самолётиком и светящимся орбитальным ореолом) для исполняемого файла, панели задач, трея и окна.
- Новая тёмно-серая графитовая тема **`.senta Gray Theme`** со светлым текстом и сохранением состояния между перезапусками.
- Ярко-белые цифры счётчиков непрочитанных сообщений в тёмных темах (Black и Gray) в едином стиле со счётчиками папок.

### English
- Custom **Aether** desktop icon (obsidian glass squircle with silver paper-plane and glowing orbital halo) across executable, taskbar, tray, and window resources.
- New **`.senta Gray Theme`** dark-gray graphite preset with light text and persistent state across restarts.
- Bright white unread badge numbers in dark themes (Black & Gray), matching the folder sidebar badges.

## v1.0.1 — 2026-12-05

### Русский
- Ребрендинг клиента в **Aether** (заголовок окна, брендинг, имя файла пресетов `aether-senta-preset.json` и релизные сборки) с сохранением визуального движка `.senta`.
- Переливающаяся полноэкранная скруглённая рамка (60 FPS) вокруг модальных окон `.senta` с попиксельно точной обрезкой и адаптацией под тему и кастомные цвета.
- Встроенная панель журнала обновлений (`Update Logs / Changelog`) в настройках `.senta Visuals` с автоматическим выбором языка аккаунта (Русский / English).
- Исправлено переключение между `.senta Black Theme` и `.senta White Theme` в один клик (больше не нужно нажимать дважды).

### English
- Rebranded the client to **Aether** (window title, branding, preset filename `aether-senta-preset.json`, and release artifacts) while keeping `.senta` as the visual engine.
- Full-window 60 FPS shimmering rounded border on `.senta` modal windows with pixel-accurate clipping, adapting to the active theme and custom colors.
- Built-in Update Logs / Changelog panel in `.senta Visuals`, automatically adapting to the active account language (Russian / English).
- Fixed single-click switching between `.senta Black Theme` and `.senta White Theme` (no longer requires clicking twice).

## v1.0.0 — 2026-12-05

### Русский
- Космический фон `.senta` с настраиваемыми частицами, звёздами в списке чатов, водяным знаком и плавным свечением панелей интерфейса (30 FPS).
- 7 режимов эффектов курсора: `None`, `Antigravity Halo`, `Constellation Web`, `Orbital Vortex`, `Sonar Ripples`, `Comet Trail` и `Magnetic Matrix` с настройкой плотности, размера и скорости.
- Аудиовизуализатор в реальном времени (`Mirror`, `Bars`, `Wave`) с регулировкой чувствительности, ширины и отступа полос.
- Готовые темы `.senta Black Theme` и `.senta White Theme`, а также HSL-палитра для свечения, частиц, курсора, визуализатора, текста и бейджей уведомлений.
- **Anti-Delete**: сохранение удалённых сообщений с визуальной пометкой.
- **QoL-функции**: секунды во времени сообщений (`HH:MM:SS`), User/Chat ID и DC в профиле, скрытие статуса «печатает...», скрытие панели историй и переход к первому сообщению чата (`Jump to First Message`).
- Экспорт и импорт пресетов настроек `.senta` в формате JSON.

### English
- Cosmic `.senta` background with customizable particles, chat-list stars, watermark, and smooth 30 FPS UI panel glow.
- 7 cursor effect modes: `None`, `Antigravity Halo`, `Constellation Web`, `Orbital Vortex`, `Sonar Ripples`, `Comet Trail`, and `Magnetic Matrix` with density, size, and speed sliders.
- Real-time audio visualizer (`Mirror`, `Bars`, `Wave`) with sensitivity, bar width, and bar spacing controls.
- Built-in `.senta Black Theme` and `.senta White Theme` presets plus an HSL color picker for glow, particles, cursor, visualizer, text, and notification badges.
- **Anti-Delete**: preserves deleted messages with a visual marker.
- **QoL features**: seconds in message timestamps (`HH:MM:SS`), User/Chat ID & DC in profiles, hide typing status, hide Stories bar, and `Jump to First Message`.
- Export and import `.senta` settings presets as JSON.
