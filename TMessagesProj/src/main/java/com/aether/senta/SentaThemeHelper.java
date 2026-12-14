/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.content.Context;
import android.graphics.Color;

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
        SentaConfig.resetCustomColors();

        Theme.selectedAutoNightType = Theme.AUTO_NIGHT_TYPE_NONE;
        Theme.saveAutoNightThemeConfig();

        String assetName;
        String themeTitle;
        if (preset == SentaConfig.THEME_WHITE) {
            assetName = "senta_white.attheme";
            themeTitle = "Aether White";
        } else if (preset == SentaConfig.THEME_GRAY) {
            assetName = "senta_gray.attheme";
            themeTitle = "Aether Gray";
        } else {
            assetName = "senta_black.attheme";
            themeTitle = "Aether Black";
        }

        try {
            Context ctx = ApplicationLoader.applicationContext;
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

    public static void applyCustomColors(INavigationLayout parentLayout) {
        SentaConfig.ensureLoaded();
        boolean changed = false;

        if (SentaConfig.customTextColor != null && !SentaConfig.customTextColor.isEmpty()) {
            int col = SentaConfig.parseColorOrDefault(SentaConfig.customTextColor, 0);
            if (col != 0) {
                Theme.setColor(Theme.key_windowBackgroundWhiteBlackText, col, false);
                Theme.setColor(Theme.key_actionBarDefaultTitle, col, false);
                Theme.setColor(Theme.key_chats_name, col, false);
                Theme.setColor(Theme.key_chat_messageTextIn, col, false);
                Theme.setColor(Theme.key_chat_messageTextOut, col, false);
                Theme.setColor(Theme.key_chat_messagePanelText, col, false);
                changed = true;
            }
        }

        if (SentaConfig.customBadgeColor != null && !SentaConfig.customBadgeColor.isEmpty()) {
            int col = SentaConfig.parseColorOrDefault(SentaConfig.customBadgeColor, 0);
            if (col != 0) {
                Theme.setColor(Theme.key_chats_unreadCounter, col, false);
                Theme.setColor(Theme.key_chats_unreadCounterMuted, col, false);
                double luma = (0.299 * Color.red(col) + 0.587 * Color.green(col) + 0.114 * Color.blue(col));
                int fg = luma > 160.0 ? 0xFF0E1014 : 0xFFFFFFFF;
                Theme.setColor(Theme.key_chats_unreadCounterText, fg, false);
                changed = true;
            }
        }

        if (changed) {
            NotificationCenter.getGlobalInstance().postNotificationName(
                    NotificationCenter.didSetNewTheme,
                    false,
                    false);
            if (parentLayout != null) {
                parentLayout.rebuildAllFragmentViews(true, true);
            }
        }
    }
}
