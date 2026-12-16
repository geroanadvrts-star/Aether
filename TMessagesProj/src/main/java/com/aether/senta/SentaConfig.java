/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Color;

import org.json.JSONObject;
import org.telegram.messenger.ApplicationLoader;

import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

public final class SentaConfig {
    private static final String PREFS_NAME = "aether_senta_prefs";
    private static final String KEY_DELETED_IDS = "deleted_msg_keys";

    public static final int THEME_BLACK = 0;
    public static final int THEME_GRAY = 1;
    public static final int THEME_WHITE = 2;
    public static final String DEFAULT_DPI_BYPASS_ARGS = "-T 3 --oob 1 --auto=torst --disorder 1 --auto=torst --split 1 --disorder 3 --auto=torst --fake -1 --ttl 8 --split 2";
    private static final String LEGACY_DPI_BYPASS_ARGS = "--split 1 --disorder 1 --tlsrec 1+s";
    private static final int DPI_CONFIG_VERSION = 2;

    public static boolean enabled = true;
    public static boolean showParticlesInChat = true;
    public static boolean showParticlesInDialogs = true;
    public static boolean uiGlowEnabled = true;

    // Mobile visual mechanics + 3 grand cosmic effects
    public static boolean gyroParallax = true;
    public static boolean scrollWarp = true;
    public static boolean constellationEnabled = false;
    public static boolean shootingStars = true;
    public static boolean galaxyVortex = true;
    public static boolean matrixFields = true;
    public static boolean stardustBreath = true;
    public static boolean audioVisualizer = true;

    // Sliders
    public static int particleCount = 55;     // 10..180
    public static int particleSpeed = 50;     // 10..150
    public static int particleSize = 100;     // 50..200
    public static int bgGlowIntensity = 70;   // 0..100
    public static int effectIntensity = 75;   // 0..100
    public static int themePreset = THEME_BLACK;

    // Custom colors (#RRGGBB or empty = auto)
    public static String glowColor = "";
    public static String specColor = "";
    public static String visualizerColor = "";
    public static String customTextColor = "";
    public static String customBadgeColor = "";

    // QoL mechanics
    public static boolean keepDeletedMessages = true;
    public static boolean showSecondsInTime = false;
    public static boolean hideTypingStatus = false;
    public static boolean hideStories = false;

    // Privacy & QoL (next update)
    public static boolean ghostReadMessages = false;
    public static boolean ghostReadStories = false;
    public static boolean saveEditHistory = false;
    public static boolean saveDisappearingMedia = false;
    public static boolean bypassNoForwards = false;
    public static boolean confirmCalls = false;
    public static boolean showUserId = false;

    // Built-in local DPI bypass (ciadpi, no VPN)
    public static boolean enableDpiBypass = true;
    public static int dpiBypassPreset = 0;
    public static String dpiBypassCustomArgs = DEFAULT_DPI_BYPASS_ARGS;

    private static boolean loaded = false;
    private static final Set<String> deletedMessageKeys = Collections.synchronizedSet(new HashSet<>());

    private SentaConfig() {
    }

    private static SharedPreferences prefs() {
        return ApplicationLoader.applicationContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
    }

    public static void ensureLoaded() {
        if (loaded || ApplicationLoader.applicationContext == null) {
            return;
        }
        loaded = true;
        SharedPreferences p = prefs();
        enabled = p.getBoolean("enabled", enabled);
        showParticlesInChat = p.getBoolean("showParticlesInChat", showParticlesInChat);
        showParticlesInDialogs = p.getBoolean("showParticlesInDialogs", showParticlesInDialogs);
        uiGlowEnabled = p.getBoolean("uiGlowEnabled", uiGlowEnabled);
        gyroParallax = p.getBoolean("gyroParallax", gyroParallax);
        scrollWarp = p.getBoolean("scrollWarp", scrollWarp);
        constellationEnabled = p.getBoolean("constellationEnabled", constellationEnabled);
        shootingStars = p.getBoolean("shootingStars", shootingStars);
        galaxyVortex = p.getBoolean("galaxyVortex", galaxyVortex);
        matrixFields = p.getBoolean("matrixFields", matrixFields);
        stardustBreath = p.getBoolean("stardustBreath", stardustBreath);
        audioVisualizer = p.getBoolean("audioVisualizer", audioVisualizer);
        particleCount = clamp(p.getInt("particleCount", particleCount), 10, 180);
        particleSpeed = clamp(p.getInt("particleSpeed", particleSpeed), 10, 150);
        particleSize = clamp(p.getInt("particleSize", particleSize), 50, 200);
        bgGlowIntensity = clamp(p.getInt("bgGlowIntensity", bgGlowIntensity), 0, 100);
        effectIntensity = clamp(p.getInt("effectIntensity", effectIntensity), 0, 100);
        themePreset = clamp(p.getInt("themePreset", themePreset), THEME_BLACK, THEME_WHITE);
        glowColor = p.getString("glowColor", "");
        specColor = p.getString("specColor", "");
        visualizerColor = p.getString("visualizerColor", "");
        customTextColor = p.getString("customTextColor", "");
        customBadgeColor = p.getString("customBadgeColor", "");
        keepDeletedMessages = p.getBoolean("keepDeletedMessages", keepDeletedMessages);
        showSecondsInTime = p.getBoolean("showSecondsInTime", showSecondsInTime);
        hideTypingStatus = p.getBoolean("hideTypingStatus", hideTypingStatus);
        hideStories = p.getBoolean("hideStories", hideStories);
        ghostReadMessages = p.getBoolean("ghostReadMessages", ghostReadMessages);
        ghostReadStories = p.getBoolean("ghostReadStories", ghostReadStories);
        saveEditHistory = p.getBoolean("saveEditHistory", saveEditHistory);
        saveDisappearingMedia = p.getBoolean("saveDisappearingMedia", saveDisappearingMedia);
        bypassNoForwards = p.getBoolean("bypassNoForwards", bypassNoForwards);
        confirmCalls = p.getBoolean("confirmCalls", confirmCalls);
        showUserId = p.getBoolean("showUserId", showUserId);
        enableDpiBypass = p.getBoolean("enableDpiBypass", enableDpiBypass);
        dpiBypassPreset = Math.max(0, p.getInt("dpiBypassPreset", dpiBypassPreset));
        String savedDpiArgs = p.getString("dpiBypassCustomArgs", DEFAULT_DPI_BYPASS_ARGS);
        dpiBypassCustomArgs = savedDpiArgs == null ? DEFAULT_DPI_BYPASS_ARGS : savedDpiArgs;
        if (p.getInt("dpiConfigVersion", 0) < DPI_CONFIG_VERSION) {
            enableDpiBypass = true;
            if (LEGACY_DPI_BYPASS_ARGS.equals(dpiBypassCustomArgs.trim())) {
                dpiBypassCustomArgs = DEFAULT_DPI_BYPASS_ARGS;
            }
            p.edit()
                    .putInt("dpiConfigVersion", DPI_CONFIG_VERSION)
                    .putBoolean("enableDpiBypass", enableDpiBypass)
                    .putString("dpiBypassCustomArgs", dpiBypassCustomArgs)
                    .apply();
        }

        Set<String> savedDeleted = p.getStringSet(KEY_DELETED_IDS, null);
        if (savedDeleted != null) {
            deletedMessageKeys.addAll(savedDeleted);
        }
    }

    public static void save() {
        if (ApplicationLoader.applicationContext == null) {
            return;
        }
        loaded = true;
        prefs().edit()
                .putBoolean("enabled", enabled)
                .putBoolean("showParticlesInChat", showParticlesInChat)
                .putBoolean("showParticlesInDialogs", showParticlesInDialogs)
                .putBoolean("uiGlowEnabled", uiGlowEnabled)
                .putBoolean("gyroParallax", gyroParallax)
                .putBoolean("scrollWarp", scrollWarp)
                .putBoolean("constellationEnabled", constellationEnabled)
                .putBoolean("shootingStars", shootingStars)
                .putBoolean("galaxyVortex", galaxyVortex)
                .putBoolean("matrixFields", matrixFields)
                .putBoolean("stardustBreath", stardustBreath)
                .putBoolean("audioVisualizer", audioVisualizer)
                .putInt("particleCount", clamp(particleCount, 10, 180))
                .putInt("particleSpeed", clamp(particleSpeed, 10, 150))
                .putInt("particleSize", clamp(particleSize, 50, 200))
                .putInt("bgGlowIntensity", clamp(bgGlowIntensity, 0, 100))
                .putInt("effectIntensity", clamp(effectIntensity, 0, 100))
                .putInt("themePreset", clamp(themePreset, THEME_BLACK, THEME_WHITE))
                .putString("glowColor", glowColor == null ? "" : glowColor)
                .putString("specColor", specColor == null ? "" : specColor)
                .putString("visualizerColor", visualizerColor == null ? "" : visualizerColor)
                .putString("customTextColor", customTextColor == null ? "" : customTextColor)
                .putString("customBadgeColor", customBadgeColor == null ? "" : customBadgeColor)
                .putBoolean("keepDeletedMessages", keepDeletedMessages)
                .putBoolean("showSecondsInTime", showSecondsInTime)
                .putBoolean("hideTypingStatus", hideTypingStatus)
                .putBoolean("hideStories", hideStories)
                .putBoolean("ghostReadMessages", ghostReadMessages)
                .putBoolean("ghostReadStories", ghostReadStories)
                .putBoolean("saveEditHistory", saveEditHistory)
                .putBoolean("saveDisappearingMedia", saveDisappearingMedia)
                .putBoolean("bypassNoForwards", bypassNoForwards)
                .putBoolean("confirmCalls", confirmCalls)
                .putBoolean("showUserId", showUserId)
                .putBoolean("enableDpiBypass", enableDpiBypass)
                .putInt("dpiBypassPreset", Math.max(0, dpiBypassPreset))
                .putString("dpiBypassCustomArgs", dpiBypassCustomArgs == null ? DEFAULT_DPI_BYPASS_ARGS : dpiBypassCustomArgs)
                .apply();
    }

    public static void resetCustomColors() {
        glowColor = "";
        specColor = "";
        visualizerColor = "";
        customTextColor = "";
        customBadgeColor = "";
        save();
    }

    public static void resetDefaults() {
        enabled = true;
        showParticlesInChat = true;
        showParticlesInDialogs = true;
        uiGlowEnabled = true;
        gyroParallax = true;
        scrollWarp = true;
        constellationEnabled = false;
        shootingStars = true;
        galaxyVortex = true;
        matrixFields = true;
        stardustBreath = true;
        audioVisualizer = true;
        particleCount = 55;
        particleSpeed = 50;
        particleSize = 100;
        bgGlowIntensity = 70;
        effectIntensity = 75;
        glowColor = "";
        specColor = "";
        visualizerColor = "";
        customTextColor = "";
        customBadgeColor = "";
        keepDeletedMessages = true;
        showSecondsInTime = false;
        hideTypingStatus = false;
        hideStories = false;
        ghostReadMessages = false;
        ghostReadStories = false;
        saveEditHistory = false;
        saveDisappearingMedia = false;
        bypassNoForwards = false;
        confirmCalls = false;
        showUserId = false;
        enableDpiBypass = true;
        dpiBypassPreset = 0;
        dpiBypassCustomArgs = DEFAULT_DPI_BYPASS_ARGS;
        save();
    }

    public static int parseColorOrDefault(String hex, int fallback) {
        if (hex == null || hex.trim().isEmpty()) {
            return fallback;
        }
        try {
            String clean = hex.trim();
            if (!clean.startsWith("#")) {
                clean = "#" + clean;
            }
            return Color.parseColor(clean);
        } catch (IllegalArgumentException ignored) {
            return fallback;
        }
    }

    public static String toHexRgb(int color) {
        return String.format("#%06X", (0xFFFFFF & color));
    }

    public static String exportJson() {
        ensureLoaded();
        try {
            JSONObject obj = new JSONObject();
            obj.put("enabled", enabled);
            obj.put("showParticlesInChat", showParticlesInChat);
            obj.put("showParticlesInDialogs", showParticlesInDialogs);
            obj.put("uiGlowEnabled", uiGlowEnabled);
            obj.put("gyroParallax", gyroParallax);
            obj.put("scrollWarp", scrollWarp);
            obj.put("constellationEnabled", constellationEnabled);
            obj.put("shootingStars", shootingStars);
            obj.put("galaxyVortex", galaxyVortex);
            obj.put("matrixFields", matrixFields);
            obj.put("stardustBreath", stardustBreath);
            obj.put("audioVisualizer", audioVisualizer);
            obj.put("particleCount", particleCount);
            obj.put("particleSpeed", particleSpeed);
            obj.put("particleSize", particleSize);
            obj.put("bgGlowIntensity", bgGlowIntensity);
            obj.put("effectIntensity", effectIntensity);
            obj.put("themePreset", themePreset);
            obj.put("glowColor", glowColor);
            obj.put("specColor", specColor);
            obj.put("visualizerColor", visualizerColor);
            obj.put("customTextColor", customTextColor);
            obj.put("customBadgeColor", customBadgeColor);
            obj.put("keepDeletedMessages", keepDeletedMessages);
            obj.put("showSecondsInTime", showSecondsInTime);
            obj.put("hideTypingStatus", hideTypingStatus);
            obj.put("hideStories", hideStories);
            obj.put("ghostReadMessages", ghostReadMessages);
            obj.put("ghostReadStories", ghostReadStories);
            obj.put("saveEditHistory", saveEditHistory);
            obj.put("saveDisappearingMedia", saveDisappearingMedia);
            obj.put("bypassNoForwards", bypassNoForwards);
            obj.put("confirmCalls", confirmCalls);
            obj.put("showUserId", showUserId);
            obj.put("enableDpiBypass", enableDpiBypass);
            obj.put("dpiBypassPreset", dpiBypassPreset);
            obj.put("dpiBypassCustomArgs", dpiBypassCustomArgs == null ? DEFAULT_DPI_BYPASS_ARGS : dpiBypassCustomArgs);
            return obj.toString(2);
        } catch (Exception e) {
            return "{}";
        }
    }

    public static boolean importJson(String raw) {
        if (raw == null || raw.trim().isEmpty()) {
            return false;
        }
        try {
            JSONObject obj = new JSONObject(raw);
            enabled = obj.optBoolean("enabled", enabled);
            showParticlesInChat = obj.optBoolean("showParticlesInChat", showParticlesInChat);
            showParticlesInDialogs = obj.optBoolean("showParticlesInDialogs", showParticlesInDialogs);
            uiGlowEnabled = obj.optBoolean("uiGlowEnabled", uiGlowEnabled);
            gyroParallax = obj.optBoolean("gyroParallax", gyroParallax);
            scrollWarp = obj.optBoolean("scrollWarp", scrollWarp);
            constellationEnabled = obj.optBoolean("constellationEnabled", constellationEnabled);
            shootingStars = obj.optBoolean("shootingStars", shootingStars);
            galaxyVortex = obj.optBoolean("galaxyVortex", galaxyVortex);
            matrixFields = obj.optBoolean("matrixFields", matrixFields);
            stardustBreath = obj.optBoolean("stardustBreath", stardustBreath);
            audioVisualizer = obj.optBoolean("audioVisualizer", audioVisualizer);
            particleCount = clamp(obj.optInt("particleCount", particleCount), 10, 180);
            particleSpeed = clamp(obj.optInt("particleSpeed", particleSpeed), 10, 150);
            particleSize = clamp(obj.optInt("particleSize", particleSize), 50, 200);
            bgGlowIntensity = clamp(obj.optInt("bgGlowIntensity", bgGlowIntensity), 0, 100);
            effectIntensity = clamp(obj.optInt("effectIntensity", effectIntensity), 0, 100);
            themePreset = clamp(obj.optInt("themePreset", themePreset), THEME_BLACK, THEME_WHITE);
            glowColor = obj.optString("glowColor", glowColor);
            specColor = obj.optString("specColor", specColor);
            visualizerColor = obj.optString("visualizerColor", visualizerColor);
            customTextColor = obj.optString("customTextColor", customTextColor);
            customBadgeColor = obj.optString("customBadgeColor", customBadgeColor);
            keepDeletedMessages = obj.optBoolean("keepDeletedMessages", keepDeletedMessages);
            showSecondsInTime = obj.optBoolean("showSecondsInTime", showSecondsInTime);
            hideTypingStatus = obj.optBoolean("hideTypingStatus", hideTypingStatus);
            hideStories = obj.optBoolean("hideStories", hideStories);
            ghostReadMessages = obj.optBoolean("ghostReadMessages", ghostReadMessages);
            ghostReadStories = obj.optBoolean("ghostReadStories", ghostReadStories);
            saveEditHistory = obj.optBoolean("saveEditHistory", saveEditHistory);
            saveDisappearingMedia = obj.optBoolean("saveDisappearingMedia", saveDisappearingMedia);
            bypassNoForwards = obj.optBoolean("bypassNoForwards", bypassNoForwards);
            confirmCalls = obj.optBoolean("confirmCalls", confirmCalls);
            showUserId = obj.optBoolean("showUserId", showUserId);
            enableDpiBypass = obj.optBoolean("enableDpiBypass", enableDpiBypass);
            dpiBypassPreset = Math.max(0, obj.optInt("dpiBypassPreset", dpiBypassPreset));
            String importedDpiArgs = obj.optString("dpiBypassCustomArgs", dpiBypassCustomArgs);
            dpiBypassCustomArgs = importedDpiArgs == null ? DEFAULT_DPI_BYPASS_ARGS : importedDpiArgs;
            save();
            return true;
        } catch (Exception e) {
            return false;
        }
    }

    public static void markMessagesDeleted(int account, long dialogId, List<Integer> ids) {
        if (ids == null || ids.isEmpty()) {
            return;
        }
        ensureLoaded();
        synchronized (deletedMessageKeys) {
            for (Integer id : ids) {
                if (id != null && id > 0) {
                    deletedMessageKeys.add(account + ":" + dialogId + ":" + id);
                }
            }
            if (deletedMessageKeys.size() > 4000) {
                deletedMessageKeys.clear();
            }
            if (ApplicationLoader.applicationContext != null) {
                prefs().edit().putStringSet(KEY_DELETED_IDS, new HashSet<>(deletedMessageKeys)).apply();
            }
        }
    }

    public static boolean isMessageDeleted(int account, long dialogId, int msgId) {
        if (msgId <= 0) {
            return false;
        }
        ensureLoaded();
        if (deletedMessageKeys.contains(account + ":" + dialogId + ":" + msgId)) {
            return true;
        }
        // Private chats & basic groups receive TL_updateDeleteMessages with dialogId == 0
        if (dialogId >= 0) {
            return deletedMessageKeys.contains(account + ":0:" + msgId);
        }
        return !org.telegram.messenger.ChatObject.isChannel(-dialogId, account)
                && deletedMessageKeys.contains(account + ":0:" + msgId);
    }

    private static int clamp(int v, int min, int max) {
        return Math.max(min, Math.min(max, v));
    }
}
