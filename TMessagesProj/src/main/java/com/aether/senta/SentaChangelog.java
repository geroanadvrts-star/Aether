/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import org.telegram.messenger.LocaleController;

import java.util.Arrays;
import java.util.List;
import java.util.Locale;

public final class SentaChangelog {
    public static final class Entry {
        public final String version;
        public final String date;
        public final List<String> itemsRu;
        public final List<String> itemsEn;

        public Entry(String version, String date, List<String> itemsRu, List<String> itemsEn) {
            this.version = version;
            this.date = date;
            this.itemsRu = itemsRu;
            this.itemsEn = itemsEn;
        }
    }

    private static final List<Entry> ENTRIES = Arrays.asList(
            new Entry(
                    "v1.1.0",
                    "2026-12-15",
                    Arrays.asList(
                            "Встроенный локальный обход DPI (без VPN) на базе ByeDPI (ciadpi / libbyedpi.so) с 5 стратегиями (Базовый, Мобильные операторы, Проводной интернет, Агрессивный, Свой пресет) и автозапуском.",
                            "Режим призрака: чтение без галочек (с пунктом «Отметить прочитанным» в меню чата) и анонимный просмотр историй.",
                            "История редактирования сообщений: локальное сохранение предыдущих версий текста и времени изменений с просмотром из контекстного меню («История изменений»).",
                            "Сохранение исчезающих фото и видео (TTL) в Pictures/Aether/Disappearing/ до удаления по таймеру и снятие FLAG_SECURE в просмотрщике.",
                            "Снятие запрета на копирование, пересылку, сохранение медиа и скриншоты (обход noforwards и FLAG_SECURE).",
                            "Подтверждение перед исходящим аудио- или видеозвонком и отображение ID и DC в профиле с копированием по нажатию.",
                            "Обновлённый экран настроек Aether с разделами «Приватность (Призрак)», «Обход блокировок (Без VPN)» и «Чаты и интерфейс»."
                    ),
                    Arrays.asList(
                            "Built-in local DPI bypass (no VPN) powered by ByeDPI (ciadpi / libbyedpi.so) with 5 strategy presets (Basic, Mobile carriers, Wired ISP, Aggressive, Custom preset) and autostart.",
                            "Ghost Mode: read messages without read receipts (with manual 'Mark as read' in chat menu) and anonymous story viewing.",
                            "Message edit history: locally saves previous text versions and timestamps, viewable via 'Edit History' in the message menu.",
                            "Auto-save disappearing TTL photos & videos to Pictures/Aether/Disappearing/ before expiry and remove FLAG_SECURE in SecretMediaViewer.",
                            "Bypass noforwards restrictions for copying, forwarding, saving media, and screenshots/screen recording (FLAG_SECURE).",
                            "Outgoing call confirmation dialog and profile ID + DC row with tap-to-copy.",
                            "Reorganized Aether settings into Privacy (Ghost), DPI Bypass (No VPN), and Chats & Interface sections."
                    )
            ),
            new Entry(
                    "v1.0.1",
                    "2026-12-06",
                    Arrays.asList(
                            "Реальный Anti-Delete для личных чатов, групп и каналов с сохранением и пометкой «удалено» прямо во времени сообщения.",
                            "Интерактивная палитра цветов (Hue/Sat/Brightness) для свечения, частиц, галактики/эквалайзера, текста и бейджей уведомлений.",
                            "Плавные встроенные слайдеры прямо в настройках .senta (количество, скорость, размер частиц, яркость свечения и интенсивность эффектов).",
                            "3 новых космических эффекта: Галактический вихрь (3D спираль), Дрейфующая матрица (плавающие круги из светящихся точек/крестиков) и Дыхание звёздной пыли при сообщениях.",
                            "Кнопка быстрого перехода в «Избранное» (закладка) в верхней шапке списка чатов.",
                            "Исправлена контрастность времени и галочек прочтения у своих сообщений в белой теме."
                    ),
                    Arrays.asList(
                            "Full Anti-Delete across PMs, groups, and channels with persistent storage and inline 'deleted' timestamp badge.",
                            "Interactive HSV color picker for glow, spec & particles, galaxy/visualizer, text, and notification badges.",
                            "Smooth inline sliders directly inside .senta Visuals (particle count, speed, size, glow, and effect intensity).",
                            "3 new cosmic effects: Galaxy Vortex (3D spiral), Drifting Matrix Fields (floating circular crosshair/dot grids), and Stardust Breath on messages.",
                            "Quick Saved Messages bookmark button in the top header of the chat list.",
                            "Fixed outgoing message timestamp and read checkmark contrast in .senta White Theme."
                    )
            ),
            new Entry(
                    "v1.0.0",
                    "2026-12-05",
                    Arrays.asList(
                            "Первый релиз Aether для Android (пакет com.aether.messenger, можно установить рядом с официальным Telegram).",
                            "Кастомная иконка Aether с адаптивным обсидиановым фоном и светящимся кольцом.",
                            "Визуальный движок .senta в чатах, списке чатов, новостях, настройках и профиле: космические частицы, 3D-параллакс от гироскопа, инерция скролла, сетка созвездий, падающие звёзды, импульс сообщений и аудиовизуализатор.",
                            "Полноценные темы .senta Black (#000000 AMOLED), .senta Gray (графит #262A34) и .senta White (#FFFFFF).",
                            "QoL-механики: Anti-Delete, секунды во времени (HH:MM:SS), User/Chat ID и DC, скрытие статуса «печатает...», скрытие историй и экспорт/импорт пресетов JSON."
                    ),
                    Arrays.asList(
                            "Initial Aether Android release (package com.aether.messenger, installs side-by-side with official Telegram).",
                            "Custom Aether adaptive app icon with obsidian glass background and glowing orbital halo.",
                            ".senta visual engine across Chats, Dialogs, News Feed, Settings, and Profile: cosmic particles, Gyroscope 3D Parallax, Scroll Warp, Constellation Web, Shooting Stars, Message Send Pulse, and Audio Visualizer.",
                            "Complete .senta Black (#000000 AMOLED), .senta Gray (graphite #262A34), and .senta White (#FFFFFF) themes.",
                            "QoL features: Anti-Delete, seconds in timestamps (HH:MM:SS), User/Chat ID & DC, hide typing status, hide stories, and JSON preset export/import."
                    )
            )
    );

    private SentaChangelog() {
    }

    public static boolean isRussian() {
        try {
            Locale locale = LocaleController.getInstance().getCurrentLocale();
            if (locale != null && locale.getLanguage() != null) {
                return locale.getLanguage().toLowerCase(Locale.US).startsWith("ru");
            }
        } catch (Throwable ignored) {
        }
        return Locale.getDefault().getLanguage().toLowerCase(Locale.US).startsWith("ru");
    }

    public static List<Entry> entries() {
        return ENTRIES;
    }

    public static String buildFormattedText() {
        boolean ru = isRussian();
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < ENTRIES.size(); i++) {
            Entry e = ENTRIES.get(i);
            if (i > 0) {
                sb.append("\n\n");
            }
            sb.append(e.version).append("  ·  ").append(e.date).append("\n");
            List<String> list = ru ? e.itemsRu : e.itemsEn;
            for (String item : list) {
                sb.append("\n• ").append(item);
            }
        }
        return sb.toString();
    }
}
