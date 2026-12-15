/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.app.Activity;
import android.content.Context;
import android.text.TextUtils;

import org.telegram.messenger.AccountInstance;
import org.telegram.messenger.AndroidUtilities;
import org.telegram.messenger.ChatObject;
import org.telegram.messenger.LocaleController;
import org.telegram.messenger.MessagesController;
import org.telegram.messenger.R;
import org.telegram.messenger.UserConfig;
import org.telegram.messenger.UserObject;
import org.telegram.tgnet.ConnectionsManager;
import org.telegram.tgnet.TLRPC;
import org.telegram.ui.ActionBar.AlertDialog;
import org.telegram.ui.ActionBar.BaseFragment;
import org.telegram.ui.Cells.TextDetailCell;
import org.telegram.ui.Components.BulletinFactory;
import org.telegram.ui.Components.voip.VoIPHelper;

public final class AetherQolHelper {

    private AetherQolHelper() {
    }

    // ---- Call Confirmation (confirmCalls) ----

    public static void startCall(
            BaseFragment fragment,
            TLRPC.User user,
            boolean videoCall,
            boolean canVideoCall,
            Activity activity,
            TLRPC.UserFull userFull,
            AccountInstance accountInstance
    ) {
        SentaConfig.ensureLoaded();
        if (!SentaConfig.confirmCalls || activity == null || user == null) {
            VoIPHelper.startCall(user, videoCall, canVideoCall, activity, userFull, accountInstance);
            return;
        }
        boolean ru = SentaChangelog.isRussian();
        String name = UserObject.getUserName(user);
        String title = videoCall
                ? (ru ? "Видеозвонок?" : "Start video call?")
                : (ru ? "Позвонить?" : "Start voice call?");
        String message;
        if (ru) {
            message = videoCall
                    ? "Начать видеозвонок с " + name + "?"
                    : "Позвонить пользователю " + name + "?";
        } else {
            message = videoCall
                    ? "Do you want to start a video call with " + name + "?"
                    : "Do you want to call " + name + "?";
        }
        showCallConfirmDialog(fragment, activity, title, message, () ->
                VoIPHelper.startCall(user, videoCall, canVideoCall, activity, userFull, accountInstance)
        );
    }

    public static void startCall(
            TLRPC.Chat chat,
            TLRPC.InputPeer peer,
            String hash,
            boolean createCall,
            Activity activity,
            BaseFragment fragment,
            AccountInstance accountInstance
    ) {
        startCall(chat, peer, hash, createCall, null, activity, fragment, accountInstance);
    }

    public static void startCall(
            TLRPC.Chat chat,
            TLRPC.InputPeer peer,
            String hash,
            boolean createCall,
            Boolean checkJoiner,
            Activity activity,
            BaseFragment fragment,
            AccountInstance accountInstance
    ) {
        SentaConfig.ensureLoaded();
        if (!SentaConfig.confirmCalls || activity == null || chat == null) {
            VoIPHelper.startCall(chat, peer, hash, createCall, checkJoiner, activity, fragment, accountInstance);
            return;
        }
        boolean ru = SentaChangelog.isRussian();
        String chatName = TextUtils.isEmpty(chat.title) ? (ru ? "чат" : "chat") : chat.title;
        String title = ru ? "Голосовой чат?" : "Join voice chat?";
        String message = ru
                ? (createCall ? "Начать голосовой чат в «" + chatName + "»?" : "Подключиться к голосовому чату «" + chatName + "»?")
                : (createCall ? "Start a voice chat in \"" + chatName + "\"?" : "Join the voice chat in \"" + chatName + "\"?");
        showCallConfirmDialog(fragment, activity, title, message, () ->
                VoIPHelper.startCall(chat, peer, hash, createCall, checkJoiner, activity, fragment, accountInstance)
        );
    }

    private static void showCallConfirmDialog(
            BaseFragment fragment,
            Activity activity,
            String title,
            String message,
            Runnable onConfirm
    ) {
        Context context = fragment != null && fragment.getParentActivity() != null ? fragment.getParentActivity() : activity;
        AlertDialog.Builder builder = fragment != null
                ? new AlertDialog.Builder(context, fragment.getResourceProvider())
                : new AlertDialog.Builder(context);
        builder.setTitle(title);
        builder.setMessage(message);
        builder.setPositiveButton(LocaleController.getString(R.string.Call), (dialog, which) -> onConfirm.run());
        builder.setNegativeButton(LocaleController.getString(R.string.Cancel), null);
        AlertDialog dialog = builder.create();
        if (fragment != null) {
            fragment.showDialog(dialog);
        } else {
            dialog.show();
        }
    }

    // ---- Profile ID & DC (showUserId) ----

    public static boolean shouldShowPeerId() {
        SentaConfig.ensureLoaded();
        return SentaConfig.showUserId;
    }

    public static String getCopyablePeerId(int account, long userId, long chatId) {
        if (userId != 0) {
            return String.valueOf(userId);
        }
        if (chatId != 0) {
            TLRPC.Chat chat = MessagesController.getInstance(account).getChat(chatId);
            if (chat != null && ChatObject.isChannel(chat)) {
                return "-100" + chatId;
            }
            return String.valueOf(-chatId);
        }
        return "";
    }

    public static int resolveDcId(int account, long userId, long chatId, TLRPC.UserFull userInfo, TLRPC.ChatFull chatInfo) {
        if (userId != 0) {
            TLRPC.User user = MessagesController.getInstance(account).getUser(userId);
            if (user != null && user.photo != null && user.photo.dc_id > 0) {
                return user.photo.dc_id;
            }
            if (userInfo != null) {
                if (userInfo.profile_photo != null && userInfo.profile_photo.dc_id > 0) {
                    return userInfo.profile_photo.dc_id;
                }
                if (userInfo.fallback_photo != null && userInfo.fallback_photo.dc_id > 0) {
                    return userInfo.fallback_photo.dc_id;
                }
                if (userInfo.personal_photo != null && userInfo.personal_photo.dc_id > 0) {
                    return userInfo.personal_photo.dc_id;
                }
            }
            if (userId == UserConfig.getInstance(account).getClientUserId()) {
                int selfDc = ConnectionsManager.getInstance(account).getCurrentDatacenterId();
                if (selfDc > 0) {
                    return selfDc;
                }
            }
        } else if (chatId != 0) {
            TLRPC.Chat chat = MessagesController.getInstance(account).getChat(chatId);
            if (chat != null && chat.photo != null && chat.photo.dc_id > 0) {
                return chat.photo.dc_id;
            }
            if (chatInfo != null && chatInfo.chat_photo != null && chatInfo.chat_photo.dc_id > 0) {
                return chatInfo.chat_photo.dc_id;
            }
        }
        return 0;
    }

    public static void bindPeerIdCell(
            TextDetailCell cell,
            int account,
            long userId,
            long chatId,
            TLRPC.UserFull userInfo,
            TLRPC.ChatFull chatInfo,
            boolean divider
    ) {
        if (cell == null) {
            return;
        }
        String idStr = getCopyablePeerId(account, userId, chatId);
        int dc = resolveDcId(account, userId, chatId, userInfo, chatInfo);
        String display = dc > 0 ? (idStr + " (DC " + dc + ")") : idStr;
        cell.setTextAndValue(display, "ID", divider);
    }

    public static void copyPeerId(BaseFragment fragment, long userId, long chatId) {
        if (fragment == null) {
            return;
        }
        String idStr = getCopyablePeerId(fragment.getCurrentAccount(), userId, chatId);
        if (TextUtils.isEmpty(idStr)) {
            return;
        }
        AndroidUtilities.addToClipboard(idStr);
        if (BulletinFactory.canShowBulletin(fragment)) {
            String msg = SentaChangelog.isRussian()
                    ? "ID скопирован в буфер обмена"
                    : "ID copied to clipboard";
            BulletinFactory.of(fragment).createCopyBulletin(msg, fragment.getResourceProvider()).show();
        }
    }
}
