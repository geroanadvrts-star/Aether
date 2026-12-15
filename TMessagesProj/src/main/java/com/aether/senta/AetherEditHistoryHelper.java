/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Typeface;
import android.text.TextUtils;
import android.util.TypedValue;
import android.view.View;
import android.view.ViewGroup;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import org.json.JSONArray;
import org.json.JSONObject;
import org.telegram.messenger.AndroidUtilities;
import org.telegram.messenger.ApplicationLoader;
import org.telegram.messenger.LocaleController;
import org.telegram.messenger.MessageObject;
import org.telegram.messenger.R;
import org.telegram.tgnet.TLRPC;
import org.telegram.ui.ActionBar.AlertDialog;
import org.telegram.ui.ActionBar.BaseFragment;
import org.telegram.ui.ActionBar.Theme;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;

public final class AetherEditHistoryHelper {

    public static final int OPTION_EDIT_HISTORY = 780;

    private static final String PREFS_NAME = "aether_edit_history_prefs";
    private static final String KEY_ORDER = "_aether_key_order";
    private static final int MAX_MESSAGES = 600;
    private static final int MAX_VERSIONS_PER_MESSAGE = 30;

    public static final class EditEntry {
        public final String text;
        public final int versionDate;
        public final int editDate;

        public EditEntry(String text, int versionDate, int editDate) {
            this.text = text == null ? "" : text;
            this.versionDate = versionDate;
            this.editDate = editDate;
        }
    }

    private static final Object LOCK = new Object();
    private static boolean loaded = false;
    private static final LinkedHashSet<String> orderedKeys = new LinkedHashSet<>();
    private static final HashMap<String, List<EditEntry>> cache = new HashMap<>();

    private AetherEditHistoryHelper() {
    }

    private static SharedPreferences prefs() {
        return ApplicationLoader.applicationContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
    }

    private static String msgKey(int account, long dialogId, int msgId) {
        return account + ":" + dialogId + ":" + msgId;
    }

    private static void ensureLoadedLocked() {
        if (loaded || ApplicationLoader.applicationContext == null) {
            return;
        }
        loaded = true;
        SharedPreferences p = prefs();
        String rawOrder = p.getString(KEY_ORDER, null);
        if (rawOrder != null && !rawOrder.isEmpty()) {
            try {
                JSONArray arr = new JSONArray(rawOrder);
                for (int i = 0; i < arr.length(); i++) {
                    String k = arr.optString(i, null);
                    if (k != null && !k.isEmpty() && p.contains(k)) {
                        orderedKeys.add(k);
                    }
                }
            } catch (Exception ignored) {
            }
        }
        Map<String, ?> all = p.getAll();
        if (all != null) {
            for (String k : all.keySet()) {
                if (!KEY_ORDER.equals(k)) {
                    orderedKeys.add(k);
                }
            }
        }
    }

    private static List<EditEntry> loadEntriesLocked(String key) {
        List<EditEntry> existing = cache.get(key);
        if (existing != null) {
            return existing;
        }
        if (ApplicationLoader.applicationContext == null) {
            return null;
        }
        String raw = prefs().getString(key, null);
        if (raw == null || raw.isEmpty()) {
            return null;
        }
        List<EditEntry> list = new ArrayList<>();
        try {
            JSONArray arr = new JSONArray(raw);
            for (int i = 0; i < arr.length(); i++) {
                JSONObject o = arr.optJSONObject(i);
                if (o != null) {
                    list.add(new EditEntry(
                            o.optString("t", ""),
                            o.optInt("d", 0),
                            o.optInt("e", 0)
                    ));
                }
            }
        } catch (Exception ignored) {
            return null;
        }
        if (list.isEmpty()) {
            return null;
        }
        cache.put(key, list);
        return list;
    }

    public static void recordEdit(int account, TLRPC.Message oldMessage, TLRPC.Message newMessage) {
        SentaConfig.ensureLoaded();
        if (!SentaConfig.saveEditHistory || oldMessage == null || newMessage == null || newMessage.id <= 0) {
            return;
        }
        if (ApplicationLoader.applicationContext == null) {
            return;
        }
        String oldText = oldMessage.message == null ? "" : oldMessage.message;
        String newText = newMessage.message == null ? "" : newMessage.message;
        if (TextUtils.equals(oldText, newText)) {
            return;
        }

        long dialogId = MessageObject.getDialogId(newMessage);
        if (dialogId == 0) {
            dialogId = MessageObject.getDialogId(oldMessage);
        }
        if (dialogId == 0) {
            return;
        }

        int prevDate = oldMessage.edit_date > 0 ? oldMessage.edit_date : oldMessage.date;
        int editDate = newMessage.edit_date > 0 ? newMessage.edit_date : (int) (System.currentTimeMillis() / 1000L);
        String key = msgKey(account, dialogId, newMessage.id);

        synchronized (LOCK) {
            ensureLoadedLocked();
            List<EditEntry> list = loadEntriesLocked(key);
            if (list == null) {
                list = new ArrayList<>();
                cache.put(key, list);
            } else if (!list.isEmpty()) {
                EditEntry last = list.get(list.size() - 1);
                if (TextUtils.equals(last.text, oldText) && last.editDate == editDate) {
                    return;
                }
            }

            list.add(new EditEntry(oldText, prevDate, editDate));
            while (list.size() > MAX_VERSIONS_PER_MESSAGE) {
                list.remove(0);
            }

            orderedKeys.remove(key);
            orderedKeys.add(key);

            SharedPreferences.Editor editor = prefs().edit();
            while (orderedKeys.size() > MAX_MESSAGES) {
                String oldest = orderedKeys.iterator().next();
                orderedKeys.remove(oldest);
                cache.remove(oldest);
                editor.remove(oldest);
            }

            try {
                JSONArray arr = new JSONArray();
                for (EditEntry entry : list) {
                    JSONObject o = new JSONObject();
                    o.put("t", entry.text);
                    o.put("d", entry.versionDate);
                    o.put("e", entry.editDate);
                    arr.put(o);
                }
                editor.putString(key, arr.toString());

                JSONArray orderArr = new JSONArray();
                for (String k : orderedKeys) {
                    orderArr.put(k);
                }
                editor.putString(KEY_ORDER, orderArr.toString());
                editor.apply();
            } catch (Exception ignored) {
            }
        }
    }

    public static boolean hasHistory(int account, long dialogId, int msgId) {
        if (msgId <= 0 || dialogId == 0 || ApplicationLoader.applicationContext == null) {
            return false;
        }
        String key = msgKey(account, dialogId, msgId);
        synchronized (LOCK) {
            ensureLoadedLocked();
            return orderedKeys.contains(key);
        }
    }

    public static List<EditEntry> getHistory(int account, long dialogId, int msgId) {
        if (msgId <= 0 || dialogId == 0 || ApplicationLoader.applicationContext == null) {
            return null;
        }
        String key = msgKey(account, dialogId, msgId);
        synchronized (LOCK) {
            ensureLoadedLocked();
            List<EditEntry> list = loadEntriesLocked(key);
            return list == null ? null : new ArrayList<>(list);
        }
    }

    private static MessageObject resolveTargetMessage(int account, MessageObject message, MessageObject.GroupedMessages group) {
        if (message != null && hasHistory(account, message.getDialogId(), message.getId())) {
            return message;
        }
        if (group != null) {
            if (group.captionMessage != null && hasHistory(account, group.captionMessage.getDialogId(), group.captionMessage.getId())) {
                return group.captionMessage;
            }
            if (group.messages != null) {
                for (int i = 0; i < group.messages.size(); i++) {
                    MessageObject m = group.messages.get(i);
                    if (m != null && hasHistory(account, m.getDialogId(), m.getId())) {
                        return m;
                    }
                }
            }
        }
        return null;
    }

    public static void appendMenuItemIfNeeded(
            int account,
            MessageObject message,
            MessageObject.GroupedMessages group,
            ArrayList<Integer> icons,
            ArrayList<CharSequence> items,
            ArrayList<Integer> options
    ) {
        SentaConfig.ensureLoaded();
        if (!SentaConfig.saveEditHistory || icons == null || items == null || options == null) {
            return;
        }
        if (resolveTargetMessage(account, message, group) == null) {
            return;
        }
        items.add(SentaChangelog.isRussian() ? "История изменений" : "Edit History");
        options.add(OPTION_EDIT_HISTORY);
        icons.add(R.drawable.msg_log);
    }

    public static void showHistoryDialog(BaseFragment fragment, MessageObject selectedObject, MessageObject.GroupedMessages group) {
        if (fragment == null || fragment.getParentActivity() == null) {
            return;
        }
        int account = fragment.getCurrentAccount();
        MessageObject target = resolveTargetMessage(account, selectedObject, group);
        if (target == null) {
            return;
        }
        List<EditEntry> history = getHistory(account, target.getDialogId(), target.getId());
        if (history == null || history.isEmpty()) {
            return;
        }

        Context context = fragment.getParentActivity();
        Theme.ResourcesProvider rp = fragment.getResourceProvider();
        boolean ru = SentaChangelog.isRussian();

        int textColor = Theme.getColor(Theme.key_dialogTextBlack, rp);
        int metaColor = Theme.getColor(Theme.key_dialogTextGray3, rp);
        int dividerColor = Theme.getColor(Theme.key_divider, rp);

        ScrollView scrollView = new ScrollView(context);
        LinearLayout container = new LinearLayout(context);
        container.setOrientation(LinearLayout.VERTICAL);
        int padH = AndroidUtilities.dp(22);
        int padV = AndroidUtilities.dp(8);
        container.setPadding(padH, padV, padH, padV);
        scrollView.addView(container, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
        ));

        for (int i = 0; i < history.size(); i++) {
            EditEntry entry = history.get(i);
            String label;
            if (i == 0) {
                label = ru ? "Оригинал" : "Original";
            } else {
                label = (ru ? "Версия " : "Version ") + (i + 1);
            }
            String timeStr = entry.editDate > 0 ? LocaleController.formatDateTime(entry.editDate, true) : "";
            String header = timeStr.isEmpty()
                    ? label
                    : label + " · " + (ru ? "изменено " : "edited ") + timeStr;
            String body = entry.text.isEmpty() ? (ru ? "(без текста)" : "(empty text)") : entry.text;

            addVersionBlock(context, container, header, body, textColor, metaColor, dividerColor, true);
        }

        String currentText = (target.messageOwner != null && target.messageOwner.message != null) ? target.messageOwner.message : "";
        int currentEditDate = target.messageOwner != null ? target.messageOwner.edit_date : 0;
        String curTime = currentEditDate > 0 ? LocaleController.formatDateTime(currentEditDate, true) : "";
        String curHeader = curTime.isEmpty()
                ? (ru ? "Текущая версия" : "Current version")
                : (ru ? "Текущая версия · " : "Current version · ") + curTime;
        String curBody = currentText.isEmpty() ? (ru ? "(без текста)" : "(empty text)") : currentText;
        addVersionBlock(context, container, curHeader, curBody, textColor, metaColor, dividerColor, false);

        AlertDialog.Builder builder = new AlertDialog.Builder(context, rp);
        builder.setTitle(ru ? "История изменений" : "Edit History");
        builder.setView(scrollView);
        builder.setPositiveButton(ru ? "Закрыть" : "Close", null);
        fragment.showDialog(builder.create());
    }

    private static void addVersionBlock(
            Context context,
            LinearLayout container,
            String headerText,
            String bodyText,
            int textColor,
            int metaColor,
            int dividerColor,
            boolean withDivider
    ) {
        TextView headerView = new TextView(context);
        headerView.setText(headerText);
        headerView.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 12);
        headerView.setTypeface(Typeface.DEFAULT_BOLD);
        headerView.setTextColor(metaColor);
        LinearLayout.LayoutParams hlp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
        );
        hlp.topMargin = AndroidUtilities.dp(6);
        container.addView(headerView, hlp);

        TextView bodyView = new TextView(context);
        bodyView.setText(bodyText);
        bodyView.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 15);
        bodyView.setTextColor(textColor);
        bodyView.setTextIsSelectable(true);
        LinearLayout.LayoutParams blp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
        );
        blp.topMargin = AndroidUtilities.dp(3);
        blp.bottomMargin = AndroidUtilities.dp(8);
        container.addView(bodyView, blp);

        if (withDivider) {
            View divider = new View(context);
            divider.setBackgroundColor(dividerColor);
            LinearLayout.LayoutParams dlp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    Math.max(1, AndroidUtilities.dp(0.5f))
            );
            dlp.bottomMargin = AndroidUtilities.dp(4);
            container.addView(divider, dlp);
        }
    }
}
