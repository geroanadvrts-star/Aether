/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.content.Context;

import org.telegram.messenger.ApplicationLoader;
import org.telegram.messenger.FileLog;
import org.telegram.messenger.NotificationCenter;
import org.telegram.ui.ActionBar.INavigationLayout;
import org.telegram.ui.ActionBar.Theme;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;

public final class SentaThemeHelper {

    private SentaThemeHelper() {
    }

    public static void applyPreset(int preset, INavigationLayout parentLayout) {
        SentaConfig.themePreset = preset;
        SentaConfig.save();

        // Force-disable auto-night mode so White/Black/Gray apply cleanly regardless of system theme
        Theme.selectedAutoNightType = Theme.AUTO_NIGHT_TYPE_NONE;
        Theme.saveAutoNightThemeConfig();

        String assetName;
        String themeTitle;
        boolean isDark;
        if (preset == SentaConfig.THEME_WHITE) {
            assetName = "senta_white.attheme";
            themeTitle = "Aether White";
            isDark = false;
        } else if (preset == SentaConfig.THEME_GRAY) {
            assetName = "senta_gray.attheme";
            themeTitle = "Aether Gray";
            isDark = true;
        } else {
            assetName = "senta_black.attheme";
            themeTitle = "Aether Black";
            isDark = true;
        }

        try {
            Context ctx = ApplicationLoader.applicationContext;
            // Write to cache dir first so Theme.applyThemeFile never copies a file onto itself
            File tempFile = new File(ctx.getCacheDir(), assetName);
            try (InputStream in = ctx.getAssets().open(assetName);
                 FileOutputStream out = new FileOutputStream(tempFile)) {
                byte[] buf = new byte[16384];
                int len;
                while ((len = in.read(buf)) > 0) {
                    out.write(buf, 0, len);
                }
            }
            Theme.ThemeInfo applied = Theme.applyThemeFile(tempFile, themeTitle, null, false);
            if (applied != null) {
                // Apply explicitly as active day/main theme (auto-night is NONE)
                Theme.applyTheme(applied, true, false);
            }
            NotificationCenter.getGlobalInstance().postNotificationName(
                    NotificationCenter.didSetNewTheme,
                    false,
                    false);
            if (parentLayout != null) {
                parentLayout.rebuildAllFragmentViews(true, true);
            }
        } catch (Throwable e) {
            FileLog.e(e);
        }
    }
}
