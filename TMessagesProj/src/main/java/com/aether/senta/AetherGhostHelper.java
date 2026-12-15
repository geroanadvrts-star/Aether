/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import org.telegram.messenger.DialogObject;
import org.telegram.messenger.MessagesController;
import org.telegram.messenger.R;
import org.telegram.messenger.UserConfig;
import org.telegram.messenger.Utilities;
import org.telegram.tgnet.ConnectionsManager;
import org.telegram.tgnet.TLRPC;
import org.telegram.ui.ActionBar.ActionBarMenuItem;
import org.telegram.ui.ActionBar.BaseFragment;
import org.telegram.ui.Components.BulletinFactory;

import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.atomic.AtomicInteger;

public final class AetherGhostHelper {

    public static final int MENU_MARK_READ_ID = 779;

    private static final ConcurrentHashMap<String, AtomicInteger> forcedReadDialogs = new ConcurrentHashMap<>();

    private AetherGhostHelper() {
    }

    private static String dialogKey(int account, long dialogId) {
        return account + ":" + dialogId;
    }

    private static void beginForceRead(int account, long dialogId) {
        String key = dialogKey(account, dialogId);
        AtomicInteger counter = forcedReadDialogs.get(key);
        if (counter == null) {
            AtomicInteger created = new AtomicInteger(0);
            AtomicInteger existing = forcedReadDialogs.putIfAbsent(key, created);
            counter = existing != null ? existing : created;
        }
        counter.incrementAndGet();
    }

    private static void endForceRead(int account, long dialogId) {
        String key = dialogKey(account, dialogId);
        AtomicInteger counter = forcedReadDialogs.get(key);
        if (counter != null && counter.decrementAndGet() <= 0) {
            forcedReadDialogs.remove(key, counter);
        }
    }

    private static boolean isForceReadAllowed(int account, long dialogId) {
        AtomicInteger counter = forcedReadDialogs.get(dialogKey(account, dialogId));
        return counter != null && counter.get() > 0;
    }

    public static boolean shouldBlockRead(int account, long dialogId) {
        SentaConfig.ensureLoaded();
        return SentaConfig.ghostReadMessages && !isForceReadAllowed(account, dialogId);
    }

    public static boolean shouldBlockStoryRead() {
        SentaConfig.ensureLoaded();
        return SentaConfig.ghostReadStories;
    }

    public static void setupMarkReadMenuItem(ActionBarMenuItem headerItem, boolean eligible) {
        if (headerItem == null || !eligible) {
            return;
        }
        SentaConfig.ensureLoaded();
        String title = SentaChangelog.isRussian() ? "Отметить прочитанным" : "Mark as read";
        headerItem.lazilyAddSubItem(MENU_MARK_READ_ID, R.drawable.msg_markread, title);
        headerItem.setSubItemShown(MENU_MARK_READ_ID, SentaConfig.ghostReadMessages);
    }

    public static void updateMarkReadMenuVisibility(ActionBarMenuItem headerItem) {
        if (headerItem == null) {
            return;
        }
        SentaConfig.ensureLoaded();
        headerItem.setSubItemShown(MENU_MARK_READ_ID, SentaConfig.ghostReadMessages);
    }

    public static void forceMarkChatAsRead(BaseFragment fragment, long dialogId, long threadId, int chatTopMsgId, int chatMaxDate) {
        if (fragment == null || dialogId == 0) {
            return;
        }
        int account = fragment.getCurrentAccount();
        MessagesController mc = MessagesController.getInstance(account);
        if (mc == null) {
            return;
        }

        TLRPC.Dialog dialog = mc.dialogs_dict.get(dialogId);
        int maxPosId;
        int maxNegId;
        int maxDate;

        if (DialogObject.isEncryptedDialog(dialogId)) {
            int negCandidate = (chatTopMsgId < 0 && chatTopMsgId != Integer.MIN_VALUE) ? chatTopMsgId : 0;
            if (negCandidate == 0 && dialog != null) {
                negCandidate = dialog.top_message;
            }
            maxPosId = negCandidate;
            maxNegId = negCandidate;

            int d1 = chatMaxDate > 0 ? chatMaxDate : 0;
            int d2 = (dialog != null && dialog.last_message_date > 0) ? dialog.last_message_date : 0;
            maxDate = Math.max(d1, d2);
            if (maxDate <= 0) {
                maxDate = ConnectionsManager.getInstance(account).getCurrentTime();
            }
        } else {
            int c1 = (chatTopMsgId > 0 && chatTopMsgId != Integer.MAX_VALUE) ? chatTopMsgId : 0;
            int c2 = (threadId == 0 && dialog != null && dialog.top_message > 0 && dialog.top_message != Integer.MAX_VALUE) ? dialog.top_message : 0;
            Integer readMax = threadId == 0 ? mc.dialogs_read_inbox_max.get(dialogId) : null;
            int c3 = (readMax != null && readMax > 0 && readMax != Integer.MAX_VALUE) ? readMax : 0;
            maxPosId = Math.max(c1, Math.max(c2, c3));
            maxNegId = maxPosId;

            int d1 = chatMaxDate > 0 ? chatMaxDate : 0;
            int d2 = (dialog != null && dialog.last_message_date > 0) ? dialog.last_message_date : 0;
            maxDate = Math.max(d1, d2);

            if (maxPosId <= 0) {
                return;
            }
        }

        beginForceRead(account, dialogId);
        try {
            mc.markDialogAsRead(dialogId, maxPosId, maxNegId, maxDate, false, threadId, 0, true, 0);
            if (!DialogObject.isEncryptedDialog(dialogId) && dialogId != UserConfig.getInstance(account).getClientUserId()) {
                mc.markMentionsAsRead(dialogId, threadId);
                mc.markReactionsAsRead(dialogId, threadId);
            }
        } finally {
            Utilities.stageQueue.postRunnable(() -> endForceRead(account, dialogId));
        }

        if (BulletinFactory.canShowBulletin(fragment)) {
            String msg = SentaChangelog.isRussian() ? "Отмечено прочитанным" : "Marked as read";
            BulletinFactory.of(fragment).createSimpleBulletin(R.raw.contact_check, msg).show();
        }
    }
}
