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
import java.util.Set;

public final class SentaConfig {
    private static final String PREFS_NAME = "aether_senta_prefs";

    public static final int THEME_BLACK = 0;
    public static final int THEME_GRAY = 1;
    public static final int THEME_WHITE = 2;

    public static boolean enabled = true;
    public static boolean showParticlesInChat = true;
    public static boolean showParticlesInDialogs = true;
    public static boolean uiGlowEnabled = true;

    // 6 mobile visual mechanics
    public static boolean gyroParallax = true;
    public static boolean scrollWarp = true;
    public static boolean constellationEnabled = false;
    public static boolean shootingStars = true;
    public static boolean messagePulse = true;
    public static boolean audioVisualizer = true;

    public static int particleCount = 55;     // 10..180
    public static int particleSpeed = 50;     // 10..150
    public static int particleSize = 100;     // 50..200
    public static int bgGlowIntensity = 70;   // 0..100
    public static int themePreset = THEME_BLACK;

    public static String glowColor = "";      // #RRGGBB or empty = auto
    public static String specColor = "";      // #RRGGBB or empty = auto

    // QoL mechanics
    public static boolean keepDeletedMessages = true;
    public static boolean showSecondsInTime = false;
    public static boolean showPeerIds = true;
    public static boolean hideTypingStatus = false;
    public static boolean hideStories = false;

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
        messagePulse = p.getBoolean("messagePulse", messagePulse);
        audioVisualizer = p.getBoolean("audioVisualizer", audioVisualizer);
        particleCount = clamp(p.getInt("particleCount", particleCount), 10, 180);
        particleSpeed = clamp(p.getInt("particleSpeed", particleSpeed), 10, 150);
        particleSize = clamp(p.getInt("particleSize", particleSize), 50, 200);
        bgGlowIntensity = clamp(p.getInt("bgGlowIntensity", bgGlowIntensity), 0, 100);
        themePreset = clamp(p.getInt("themePreset", themePreset), THEME_BLACK, THEME_WHITE);
        glowColor = p.getString("glowColor", "");
        specColor = p.getString("specColor", "");
        keepDeletedMessages = p.getBoolean("keepDeletedMessages", keepDeletedMessages);
        showSecondsInTime = p.getBoolean("showSecondsInTime", showSecondsInTime);
        showPeerIds = p.getBoolean("showPeerIds", showPeerIds);
        hideTypingStatus = p.getBoolean("hideTypingStatus", hideTypingStatus);
        hideStories = p.getBoolean("hideStories", hideStories);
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
                .putBoolean("messagePulse", messagePulse)
                .putBoolean("audioVisualizer", audioVisualizer)
                .putInt("particleCount", clamp(particleCount, 10, 180))
                .putInt("particleSpeed", clamp(particleSpeed, 10, 150))
                .putInt("particleSize", clamp(particleSize, 50, 200))
                .putInt("bgGlowIntensity", clamp(bgGlowIntensity, 0, 100))
                .putInt("themePreset", clamp(themePreset, THEME_BLACK, THEME_WHITE))
                .putString("glowColor", glowColor == null ? "" : glowColor)
                .putString("specColor", specColor == null ? "" : specColor)
                .putBoolean("keepDeletedMessages", keepDeletedMessages)
                .putBoolean("showSecondsInTime", showSecondsInTime)
                .putBoolean("showPeerIds", showPeerIds)
                .putBoolean("hideTypingStatus", hideTypingStatus)
                .putBoolean("hideStories", hideStories)
                .apply();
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
        messagePulse = true;
        audioVisualizer = true;
        particleCount = 55;
        particleSpeed = 50;
        particleSize = 100;
        bgGlowIntensity = 70;
        glowColor = "";
        specColor = "";
        keepDeletedMessages = true;
        showSecondsInTime = false;
        showPeerIds = true;
        hideTypingStatus = false;
        hideStories = false;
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
            obj.put("messagePulse", messagePulse);
            obj.put("audioVisualizer", audioVisualizer);
            obj.put("particleCount", particleCount);
            obj.put("particleSpeed", particleSpeed);
            obj.put("particleSize", particleSize);
            obj.put("bgGlowIntensity", bgGlowIntensity);
            obj.put("themePreset", themePreset);
            obj.put("glowColor", glowColor);
            obj.put("specColor", specColor);
            obj.put("keepDeletedMessages", keepDeletedMessages);
            obj.put("showSecondsInTime", showSecondsInTime);
            obj.put("showPeerIds", showPeerIds);
            obj.put("hideTypingStatus", hideTypingStatus);
            obj.put("hideStories", hideStories);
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
            messagePulse = obj.optBoolean("messagePulse", messagePulse);
            audioVisualizer = obj.optBoolean("audioVisualizer", audioVisualizer);
            particleCount = clamp(obj.optInt("particleCount", particleCount), 10, 180);
            particleSpeed = clamp(obj.optInt("particleSpeed", particleSpeed), 10, 150);
            particleSize = clamp(obj.optInt("particleSize", particleSize), 50, 200);
            bgGlowIntensity = clamp(obj.optInt("bgGlowIntensity", bgGlowIntensity), 0, 100);
            themePreset = clamp(obj.optInt("themePreset", themePreset), THEME_BLACK, THEME_WHITE);
            glowColor = obj.optString("glowColor", glowColor);
            specColor = obj.optString("specColor", specColor);
            keepDeletedMessages = obj.optBoolean("keepDeletedMessages", keepDeletedMessages);
            showSecondsInTime = obj.optBoolean("showSecondsInTime", showSecondsInTime);
            showPeerIds = obj.optBoolean("showPeerIds", showPeerIds);
            hideTypingStatus = obj.optBoolean("hideTypingStatus", hideTypingStatus);
            hideStories = obj.optBoolean("hideStories", hideStories);
            save();
            return true;
        } catch (Exception e) {
            return false;
        }
    }

    public static void markMessageDeleted(int account, long dialogId, int msgId) {
        deletedMessageKeys.add(account + ":" + dialogId + ":" + msgId);
    }

    public static boolean isMessageDeleted(int account, long dialogId, int msgId) {
        return deletedMessageKeys.contains(account + ":" + dialogId + ":" + msgId);
    }

    private static int clamp(int v, int min, int max) {
        return Math.max(min, Math.min(max, v));
    }
}
