/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.Toast;

import androidx.annotation.NonNull;
import androidx.recyclerview.widget.LinearLayoutManager;
import androidx.recyclerview.widget.RecyclerView;

import org.telegram.ui.ActionBar.ActionBar;
import org.telegram.ui.ActionBar.AlertDialog;
import org.telegram.ui.ActionBar.BaseFragment;
import org.telegram.ui.ActionBar.Theme;
import org.telegram.ui.Cells.HeaderCell;
import org.telegram.ui.Cells.ShadowSectionCell;
import org.telegram.ui.Cells.TextCheckCell;
import org.telegram.ui.Cells.TextSettingsCell;
import org.telegram.ui.Components.LayoutHelper;
import org.telegram.ui.Components.RecyclerListView;

public class SentaSettingsActivity extends BaseFragment {

    private static final int TYPE_HEADER = 0;
    private static final int TYPE_TEXT = 1;
    private static final int TYPE_CHECK = 2;
    private static final int TYPE_SHADOW = 3;

    private RecyclerListView listView;
    private ListAdapter adapter;

    private int rowCount;
    private int themesHeaderRow;
    private int blackThemeRow;
    private int grayThemeRow;
    private int whiteThemeRow;
    private int changelogRow;
    private int themesDividerRow;

    private int visualsHeaderRow;
    private int enabledRow;
    private int chatParticlesRow;
    private int dialogsParticlesRow;
    private int uiGlowRow;
    private int particleCountRow;
    private int glowIntensityRow;
    private int visualsDividerRow;

    private int effectsHeaderRow;
    private int gyroParallaxRow;
    private int scrollWarpRow;
    private int constellationRow;
    private int shootingStarsRow;
    private int messagePulseRow;
    private int audioVisualizerRow;
    private int effectsDividerRow;

    private int qolHeaderRow;
    private int antiDeleteRow;
    private int showSecondsRow;
    private int showPeerIdsRow;
    private int hideTypingRow;
    private int hideStoriesRow;
    private int qolDividerRow;

    private int presetHeaderRow;
    private int exportPresetRow;
    private int importPresetRow;
    private int resetRow;

    @Override
    public boolean onFragmentCreate() {
        super.onFragmentCreate();
        SentaConfig.ensureLoaded();
        updateRows();
        return true;
    }

    private void updateRows() {
        rowCount = 0;
        themesHeaderRow = rowCount++;
        blackThemeRow = rowCount++;
        grayThemeRow = rowCount++;
        whiteThemeRow = rowCount++;
        changelogRow = rowCount++;
        themesDividerRow = rowCount++;

        visualsHeaderRow = rowCount++;
        enabledRow = rowCount++;
        chatParticlesRow = rowCount++;
        dialogsParticlesRow = rowCount++;
        uiGlowRow = rowCount++;
        particleCountRow = rowCount++;
        glowIntensityRow = rowCount++;
        visualsDividerRow = rowCount++;

        effectsHeaderRow = rowCount++;
        gyroParallaxRow = rowCount++;
        scrollWarpRow = rowCount++;
        constellationRow = rowCount++;
        shootingStarsRow = rowCount++;
        messagePulseRow = rowCount++;
        audioVisualizerRow = rowCount++;
        effectsDividerRow = rowCount++;

        qolHeaderRow = rowCount++;
        antiDeleteRow = rowCount++;
        showSecondsRow = rowCount++;
        showPeerIdsRow = rowCount++;
        hideTypingRow = rowCount++;
        hideStoriesRow = rowCount++;
        qolDividerRow = rowCount++;

        presetHeaderRow = rowCount++;
        exportPresetRow = rowCount++;
        importPresetRow = rowCount++;
        resetRow = rowCount++;
    }

    private void applyThemePreset(int preset) {
        SentaThemeHelper.applyPreset(preset, getParentLayout());
        if (adapter != null) {
            adapter.notifyDataSetChanged();
        }
    }

    @Override
    public View createView(Context context) {
        boolean ru = SentaChangelog.isRussian();
        actionBar.setBackButtonImage(org.telegram.messenger.R.drawable.ic_ab_back);
        actionBar.setAllowOverlayTitle(true);
        actionBar.setTitle("Aether · .senta Visuals");
        actionBar.setActionBarMenuOnItemClick(new ActionBar.ActionBarMenuOnItemClick() {
            @Override
            public void onItemClick(int id) {
                if (id == -1) {
                    finishFragment();
                }
            }
        });

        FrameLayout frameLayout = new FrameLayout(context);
        frameLayout.setBackgroundColor(Theme.getColor(Theme.key_windowBackgroundGray));
        fragmentView = frameLayout;

        listView = new RecyclerListView(context);
        listView.setLayoutManager(new LinearLayoutManager(context, LinearLayoutManager.VERTICAL, false));
        listView.setVerticalScrollBarEnabled(false);
        adapter = new ListAdapter(context);
        listView.setAdapter(adapter);
        frameLayout.addView(listView, LayoutHelper.createFrame(LayoutHelper.MATCH_PARENT, LayoutHelper.MATCH_PARENT));

        listView.setOnItemClickListener((view, position) -> {
            if (position == blackThemeRow) {
                applyThemePreset(SentaConfig.THEME_BLACK);
            } else if (position == grayThemeRow) {
                applyThemePreset(SentaConfig.THEME_GRAY);
            } else if (position == whiteThemeRow) {
                applyThemePreset(SentaConfig.THEME_WHITE);
            } else if (position == changelogRow) {
                new AlertDialog.Builder(context)
                        .setTitle(ru ? "Журнал обновлений Aether" : "Aether Update Logs")
                        .setMessage(SentaChangelog.buildFormattedText())
                        .setPositiveButton(ru ? "Закрыть" : "Close", null)
                        .show();
            } else if (position == enabledRow) {
                SentaConfig.enabled = !SentaConfig.enabled;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.enabled);
            } else if (position == chatParticlesRow) {
                SentaConfig.showParticlesInChat = !SentaConfig.showParticlesInChat;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.showParticlesInChat);
            } else if (position == dialogsParticlesRow) {
                SentaConfig.showParticlesInDialogs = !SentaConfig.showParticlesInDialogs;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.showParticlesInDialogs);
            } else if (position == uiGlowRow) {
                SentaConfig.uiGlowEnabled = !SentaConfig.uiGlowEnabled;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.uiGlowEnabled);
            } else if (position == gyroParallaxRow) {
                SentaConfig.gyroParallax = !SentaConfig.gyroParallax;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.gyroParallax);
            } else if (position == scrollWarpRow) {
                SentaConfig.scrollWarp = !SentaConfig.scrollWarp;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.scrollWarp);
            } else if (position == constellationRow) {
                SentaConfig.constellationEnabled = !SentaConfig.constellationEnabled;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.constellationEnabled);
            } else if (position == shootingStarsRow) {
                SentaConfig.shootingStars = !SentaConfig.shootingStars;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.shootingStars);
            } else if (position == messagePulseRow) {
                SentaConfig.messagePulse = !SentaConfig.messagePulse;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.messagePulse);
            } else if (position == audioVisualizerRow) {
                SentaConfig.audioVisualizer = !SentaConfig.audioVisualizer;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.audioVisualizer);
            } else if (position == particleCountRow) {
                int[] counts = new int[]{25, 45, 65, 95, 130};
                String[] labels = new String[]{"25", "45", "65", "95", "130"};
                new AlertDialog.Builder(context)
                        .setTitle(ru ? "Количество частиц" : "Particle Count")
                        .setItems(labels, (d, which) -> {
                            SentaConfig.particleCount = counts[which];
                            SentaConfig.save();
                            adapter.notifyItemChanged(particleCountRow);
                        })
                        .show();
            } else if (position == glowIntensityRow) {
                int[] vals = new int[]{0, 35, 65, 85, 100};
                String[] labels = new String[]{"0%", "35%", "65%", "85%", "100%"};
                new AlertDialog.Builder(context)
                        .setTitle(ru ? "Яркость свечения" : "Background Glow")
                        .setItems(labels, (d, which) -> {
                            SentaConfig.bgGlowIntensity = vals[which];
                            SentaConfig.save();
                            adapter.notifyItemChanged(glowIntensityRow);
                        })
                        .show();
            } else if (position == antiDeleteRow) {
                SentaConfig.keepDeletedMessages = !SentaConfig.keepDeletedMessages;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.keepDeletedMessages);
            } else if (position == showSecondsRow) {
                SentaConfig.showSecondsInTime = !SentaConfig.showSecondsInTime;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.showSecondsInTime);
            } else if (position == showPeerIdsRow) {
                SentaConfig.showPeerIds = !SentaConfig.showPeerIds;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.showPeerIds);
            } else if (position == hideTypingRow) {
                SentaConfig.hideTypingStatus = !SentaConfig.hideTypingStatus;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.hideTypingStatus);
            } else if (position == hideStoriesRow) {
                SentaConfig.hideStories = !SentaConfig.hideStories;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.hideStories);
            } else if (position == exportPresetRow) {
                ClipboardManager cm = (ClipboardManager) context.getSystemService(Context.CLIPBOARD_SERVICE);
                if (cm != null) {
                    cm.setPrimaryClip(ClipData.newPlainText("aether-senta-preset", SentaConfig.exportJson()));
                    Toast.makeText(context, ru ? "JSON-пресет скопирован в буфер" : "JSON preset copied to clipboard", Toast.LENGTH_SHORT).show();
                }
            } else if (position == importPresetRow) {
                EditText input = new EditText(context);
                input.setHint("{ \"enabled\": true, ... }");
                new AlertDialog.Builder(context)
                        .setTitle(ru ? "Импорт JSON-пресета" : "Import JSON Preset")
                        .setView(input)
                        .setPositiveButton(ru ? "Применить" : "Apply", (d, w) -> {
                            boolean ok = SentaConfig.importJson(input.getText().toString());
                            Toast.makeText(context, ok
                                    ? (ru ? "Пресет применён" : "Preset imported")
                                    : (ru ? "Некорректный JSON" : "Invalid JSON"), Toast.LENGTH_SHORT).show();
                            adapter.notifyDataSetChanged();
                        })
                        .setNegativeButton(ru ? "Отмена" : "Cancel", null)
                        .show();
            } else if (position == resetRow) {
                SentaConfig.resetDefaults();
                adapter.notifyDataSetChanged();
                Toast.makeText(context, ru ? "Настройки .senta сброшены" : ".senta settings reset", Toast.LENGTH_SHORT).show();
            }
        });

        return fragmentView;
    }

    private class ListAdapter extends RecyclerListView.SelectionAdapter {
        private final Context mContext;

        ListAdapter(Context context) {
            mContext = context;
        }

        @Override
        public int getItemCount() {
            return rowCount;
        }

        @Override
        public boolean isEnabled(RecyclerView.ViewHolder holder) {
            int type = holder.getItemViewType();
            return type == TYPE_TEXT || type == TYPE_CHECK;
        }

        @Override
        public int getItemViewType(int position) {
            if (position == themesHeaderRow || position == visualsHeaderRow || position == effectsHeaderRow
                    || position == qolHeaderRow || position == presetHeaderRow) {
                return TYPE_HEADER;
            }
            if (position == themesDividerRow || position == visualsDividerRow
                    || position == effectsDividerRow || position == qolDividerRow) {
                return TYPE_SHADOW;
            }
            if (position == enabledRow || position == chatParticlesRow || position == dialogsParticlesRow
                    || position == uiGlowRow || position == gyroParallaxRow || position == scrollWarpRow
                    || position == constellationRow || position == shootingStarsRow || position == messagePulseRow
                    || position == audioVisualizerRow || position == antiDeleteRow || position == showSecondsRow
                    || position == showPeerIdsRow || position == hideTypingRow || position == hideStoriesRow) {
                return TYPE_CHECK;
            }
            return TYPE_TEXT;
        }

        @NonNull
        @Override
        public RecyclerView.ViewHolder onCreateViewHolder(@NonNull ViewGroup parent, int viewType) {
            View view;
            switch (viewType) {
                case TYPE_HEADER:
                    view = new HeaderCell(mContext);
                    view.setBackgroundColor(Theme.getColor(Theme.key_windowBackgroundWhite));
                    break;
                case TYPE_CHECK:
                    view = new TextCheckCell(mContext);
                    view.setBackgroundColor(Theme.getColor(Theme.key_windowBackgroundWhite));
                    break;
                case TYPE_SHADOW:
                    view = new ShadowSectionCell(mContext);
                    break;
                default:
                    view = new TextSettingsCell(mContext);
                    view.setBackgroundColor(Theme.getColor(Theme.key_windowBackgroundWhite));
                    break;
            }
            view.setLayoutParams(new RecyclerView.LayoutParams(RecyclerView.LayoutParams.MATCH_PARENT, RecyclerView.LayoutParams.WRAP_CONTENT));
            return new RecyclerListView.Holder(view);
        }

        @Override
        public void onBindViewHolder(@NonNull RecyclerView.ViewHolder holder, int position) {
            boolean ru = SentaChangelog.isRussian();
            int type = holder.getItemViewType();
            if (type == TYPE_HEADER) {
                HeaderCell cell = (HeaderCell) holder.itemView;
                if (position == themesHeaderRow) cell.setText(ru ? "Темы и обновления" : "Themes & Updates");
                else if (position == visualsHeaderRow) cell.setText(ru ? "Визуал .senta" : ".senta Visuals");
                else if (position == effectsHeaderRow) cell.setText(ru ? "Эффекты" : "Visual Effects");
                else if (position == qolHeaderRow) cell.setText(ru ? "Функции клиента (QoL)" : "Client QoL Features");
                else if (position == presetHeaderRow) cell.setText(ru ? "Пресеты" : "Presets");
            } else if (type == TYPE_TEXT) {
                TextSettingsCell cell = (TextSettingsCell) holder.itemView;
                if (position == blackThemeRow) cell.setText("Apply .senta Black Theme", true);
                else if (position == grayThemeRow) cell.setText("Apply .senta Gray Theme", true);
                else if (position == whiteThemeRow) cell.setText("Apply .senta White Theme", true);
                else if (position == changelogRow) cell.setText(ru ? "Журнал обновлений Aether" : "Aether Update Logs", false);
                else if (position == particleCountRow) cell.setTextAndValue(ru ? "Количество частиц" : "Particle Count", String.valueOf(SentaConfig.particleCount), true);
                else if (position == glowIntensityRow) cell.setTextAndValue(ru ? "Яркость свечения" : "Background Glow", SentaConfig.bgGlowIntensity + "%", false);
                else if (position == exportPresetRow) cell.setText(ru ? "Экспорт пресета (JSON)" : "Export Preset (JSON)", true);
                else if (position == importPresetRow) cell.setText(ru ? "Импорт пресета (JSON)" : "Import Preset (JSON)", true);
                else if (position == resetRow) cell.setText(ru ? "Сбросить настройки .senta" : "Reset .senta Settings", false);
            } else if (type == TYPE_CHECK) {
                TextCheckCell cell = (TextCheckCell) holder.itemView;
                if (position == enabledRow) cell.setTextAndCheck(ru ? "Включить визуал .senta" : "Enable .senta visuals", SentaConfig.enabled, true);
                else if (position == chatParticlesRow) cell.setTextAndCheck(ru ? "Космический фон в чатах" : "Cosmic background in chats", SentaConfig.showParticlesInChat, true);
                else if (position == dialogsParticlesRow) cell.setTextAndCheck(ru ? "Звёзды в списке чатов" : "Subtle stars in chat list", SentaConfig.showParticlesInDialogs, true);
                else if (position == uiGlowRow) cell.setTextAndCheck(ru ? "Блик и свечение интерфейса" : "Animated UI glow & sheen", SentaConfig.uiGlowEnabled, true);
                else if (position == gyroParallaxRow) cell.setTextAndCheck(ru ? "3D-параллакс от гироскопа" : "Gyroscope 3D Parallax", SentaConfig.gyroParallax, true);
                else if (position == scrollWarpRow) cell.setTextAndCheck(ru ? "Инерция звёзд при скролле" : "Scroll Momentum Warp", SentaConfig.scrollWarp, true);
                else if (position == constellationRow) cell.setTextAndCheck(ru ? "Сетка созвездий" : "Constellation Web", SentaConfig.constellationEnabled, true);
                else if (position == shootingStarsRow) cell.setTextAndCheck(ru ? "Падающие звёзды (метеоры)" : "Shooting Stars", SentaConfig.shootingStars, true);
                else if (position == messagePulseRow) cell.setTextAndCheck(ru ? "Импульс при сообщениях" : "Message Send Pulse", SentaConfig.messagePulse, true);
                else if (position == audioVisualizerRow) cell.setTextAndCheck(ru ? "Аудиовизуализатор в чате" : "Audio Visualizer in chats", SentaConfig.audioVisualizer, false);
                else if (position == antiDeleteRow) cell.setTextAndCheck(ru ? "Anti-Delete (сохранять удалённые)" : "Anti-Delete (keep deleted messages)", SentaConfig.keepDeletedMessages, true);
                else if (position == showSecondsRow) cell.setTextAndCheck(ru ? "Секунды во времени (HH:MM:SS)" : "Show seconds in timestamps", SentaConfig.showSecondsInTime, true);
                else if (position == showPeerIdsRow) cell.setTextAndCheck(ru ? "Показывать ID и DC в профиле" : "Show User/Chat ID & DC", SentaConfig.showPeerIds, true);
                else if (position == hideTypingRow) cell.setTextAndCheck(ru ? "Скрывать статус «печатает...»" : "Hide \"typing...\" status", SentaConfig.hideTypingStatus, true);
                else if (position == hideStoriesRow) cell.setTextAndCheck(ru ? "Скрыть панель историй" : "Hide Stories bar", SentaConfig.hideStories, false);
            }
        }
    }
}
