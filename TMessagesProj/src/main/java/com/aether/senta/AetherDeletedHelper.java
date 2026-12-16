/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.graphics.Typeface;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.TextUtils;
import android.text.style.ForegroundColorSpan;
import android.text.style.StyleSpan;
import android.view.View;

import org.telegram.messenger.MessageObject;
import org.telegram.ui.Cells.ChatMessageCell;
import org.telegram.ui.Components.RecyclerListView;

public final class AetherDeletedHelper {

    private AetherDeletedHelper() {
    }

    public static CharSequence formatDeletedTime(CharSequence timeString, boolean isDark) {
        String label = SentaChangelog.isRussian() ? "\uD83D\uDDD1 удалено · " : "\uD83D\uDDD1 deleted · ";
        SpannableStringBuilder sb = new SpannableStringBuilder(label);
        int color = isDark ? 0xFFFF5A5F : 0xFFD32F2F;
        sb.setSpan(new ForegroundColorSpan(color), 0, label.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        sb.setSpan(new StyleSpan(Typeface.BOLD), 0, label.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        if (!TextUtils.isEmpty(timeString)) {
            sb.append(timeString);
        }
        return sb;
    }

    public static void refreshVisibleDeletedCells(RecyclerListView chatListView, int currentAccount) {
        if (chatListView == null) {
            return;
        }
        SentaConfig.ensureLoaded();
        if (!SentaConfig.keepDeletedMessages) {
            return;
        }
        int count = chatListView.getChildCount();
        for (int i = 0; i < count; i++) {
            View child = chatListView.getChildAt(i);
            if (!(child instanceof ChatMessageCell)) {
                continue;
            }
            ChatMessageCell cell = (ChatMessageCell) child;
            MessageObject msg = cell.getMessageObject();
            if (msg == null) {
                continue;
            }
            if (SentaConfig.isMessageDeleted(currentAccount, msg.getDialogId(), msg.getId())) {
                cell.forceResetMessageObject();
            }
        }
    }
}
