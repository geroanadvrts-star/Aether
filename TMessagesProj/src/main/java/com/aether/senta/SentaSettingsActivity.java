/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.NonNull;
import androidx.recyclerview.widget.LinearLayoutManager;
import androidx.recyclerview.widget.RecyclerView;

import org.telegram.messenger.AndroidUtilities;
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
    private static final int TYPE_SLIDER = 4;
    private static final int TYPE_COLOR = 5;

    private interface ColorCallback {
        void onColorSelected(String hexOrEmpty);
    }

    private interface IntCallback {
        void onValueChanged(int value);
    }

    private static final class SliderRowView extends LinearLayout {
        final TextView titleView;
        final TextView valueView;
        final SeekBar seekBar;
        private int minVal;
        private String suffix = "";
        private IntCallback callback;
        private boolean binding;

        SliderRowView(Context context) {
            super(context);
            setOrientation(VERTICAL);
            int padH = AndroidUtilities.dp(20);
            int padV = AndroidUtilities.dp(10);
            setPadding(padH, padV, padH, padV);
            setBackgroundColor(Theme.getColor(Theme.key_windowBackgroundWhite));

            LinearLayout header = new LinearLayout(context);
            header.setOrientation(HORIZONTAL);
            titleView = new TextView(context);
            titleView.setTextSize(15);
            titleView.setTextColor(Theme.getColor(Theme.key_windowBackgroundWhiteBlackText));
            header.addView(titleView, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

            valueView = new TextView(context);
            valueView.setTextSize(14);
            valueView.setTextColor(Theme.getColor(Theme.key_windowBackgroundWhiteValueText));
            header.addView(valueView, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT));
            addView(header, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

            seekBar = new SeekBar(context);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            lp.topMargin = AndroidUtilities.dp(6);
            addView(seekBar, lp);

            seekBar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                @Override
                public void onProgressChanged(SeekBar sb, int progress, boolean fromUser) {
                    int val = minVal + progress;
                    valueView.setText(val + suffix);
                    if (fromUser && !binding && callback != null) {
                        callback.onValueChanged(val);
                    }
                }
                @Override public void onStartTrackingTouch(SeekBar sb) {}
                @Override public void onStopTrackingTouch(SeekBar sb) {}
            });
        }

        void bind(String title, int min, int max, int current, String suf, IntCallback cb) {
            binding = true;
            minVal = min;
            suffix = suf;
            callback = cb;
            titleView.setText(title);
            titleView.setTextColor(Theme.getColor(Theme.key_windowBackgroundWhiteBlackText));
            valueView.setTextColor(Theme.getColor(Theme.key_windowBackgroundWhiteValueText));
            setBackgroundColor(Theme.getColor(Theme.key_windowBackgroundWhite));
            seekBar.setMax(Math.max(1, max - min));
            seekBar.setProgress(Math.max(0, Math.min(max - min, current - min)));
            valueView.setText(current + suf);
            binding = false;
        }
    }

    private static final class ColorRowView extends LinearLayout {
        final TextView titleView;
        final TextView hexView;
        final View swatch;

        ColorRowView(Context context) {
            super(context);
            setOrientation(HORIZONTAL);
            setGravity(Gravity.CENTER_VERTICAL);
            int padH = AndroidUtilities.dp(20);
            int padV = AndroidUtilities.dp(13);
            setPadding(padH, padV, padH, padV);
            setBackgroundColor(Theme.getColor(Theme.key_windowBackgroundWhite));

            titleView = new TextView(context);
            titleView.setTextSize(16);
            addView(titleView, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

            hexView = new TextView(context);
            hexView.setTextSize(14);
            LinearLayout.LayoutParams hlp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            hlp.rightMargin = AndroidUtilities.dp(12);
            addView(hexView, hlp);

            swatch = new View(context);
            int sz = AndroidUtilities.dp(24);
            addView(swatch, new LinearLayout.LayoutParams(sz, sz));
        }

        void bind(String title, String hex, int fallbackColor) {
            setBackgroundColor(Theme.getColor(Theme.key_windowBackgroundWhite));
            titleView.setText(title);
            titleView.setTextColor(Theme.getColor(Theme.key_windowBackgroundWhiteBlackText));
            hexView.setTextColor(Theme.getColor(Theme.key_windowBackgroundWhiteGrayText));
            boolean isAuto = (hex == null || hex.trim().isEmpty());
            hexView.setText(isAuto ? "Auto" : hex);
            int col = SentaConfig.parseColorOrDefault(hex, fallbackColor);
            GradientDrawable bg = new GradientDrawable();
            bg.setShape(GradientDrawable.OVAL);
            bg.setColor(col);
            bg.setStroke(AndroidUtilities.dp(1.5f), Theme.isCurrentThemeDark() ? 0x66FFFFFF : 0x44000000);
            swatch.setBackground(bg);
        }
    }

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
    private int particleSpeedRow;
    private int particleSizeRow;
    private int glowIntensityRow;
    private int effectIntensityRow;
    private int visualsDividerRow;

    private int effectsHeaderRow;
    private int galaxyVortexRow;
    private int matrixFieldsRow;
    private int stardustBreathRow;
    private int shootingStarsRow;
    private int gyroParallaxRow;
    private int scrollWarpRow;
    private int constellationRow;
    private int audioVisualizerRow;
    private int effectsDividerRow;

    private int colorsHeaderRow;
    private int glowColorRow;
    private int specColorRow;
    private int visualizerColorRow;
    private int textColorRow;
    private int badgeColorRow;
    private int colorsDividerRow;

    private int privacyHeaderRow;
    private int antiDeleteRow;
    private int saveEditHistoryRow;
    private int saveDisappearingMediaRow;
    private int hideTypingRow;
    private int ghostReadMessagesRow;
    private int ghostReadStoriesRow;
    private int privacyDividerRow;

    private int dpiHeaderRow;
    private int enableDpiBypassRow;
    private int dpiPresetRow;
    private int dpiCustomArgsRow;
    private int dpiDividerRow;

    private int chatsHeaderRow;
    private int bypassNoForwardsRow;
    private int confirmCallsRow;
    private int showPeerIdsRow;
    private int showSecondsRow;
    private int hideStoriesRow;
    private int chatsDividerRow;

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
        particleSpeedRow = rowCount++;
        particleSizeRow = rowCount++;
        glowIntensityRow = rowCount++;
        effectIntensityRow = rowCount++;
        visualsDividerRow = rowCount++;

        effectsHeaderRow = rowCount++;
        galaxyVortexRow = rowCount++;
        matrixFieldsRow = rowCount++;
        stardustBreathRow = rowCount++;
        shootingStarsRow = rowCount++;
        gyroParallaxRow = rowCount++;
        scrollWarpRow = rowCount++;
        constellationRow = rowCount++;
        audioVisualizerRow = rowCount++;
        effectsDividerRow = rowCount++;

        colorsHeaderRow = rowCount++;
        glowColorRow = rowCount++;
        specColorRow = rowCount++;
        visualizerColorRow = rowCount++;
        textColorRow = rowCount++;
        badgeColorRow = rowCount++;
        colorsDividerRow = rowCount++;

        privacyHeaderRow = rowCount++;
        antiDeleteRow = rowCount++;
        saveEditHistoryRow = rowCount++;
        saveDisappearingMediaRow = rowCount++;
        hideTypingRow = rowCount++;
        ghostReadMessagesRow = rowCount++;
        ghostReadStoriesRow = rowCount++;
        privacyDividerRow = rowCount++;

        dpiHeaderRow = rowCount++;
        enableDpiBypassRow = rowCount++;
        dpiPresetRow = rowCount++;
        if (SentaConfig.dpiBypassPreset == LocalDpiProxyManager.PRESET_CUSTOM) {
            dpiCustomArgsRow = rowCount++;
        } else {
            dpiCustomArgsRow = -1;
        }
        dpiDividerRow = rowCount++;

        chatsHeaderRow = rowCount++;
        bypassNoForwardsRow = rowCount++;
        confirmCallsRow = rowCount++;
        showPeerIdsRow = rowCount++;
        showSecondsRow = rowCount++;
        hideStoriesRow = rowCount++;
        chatsDividerRow = rowCount++;

        presetHeaderRow = rowCount++;
        exportPresetRow = rowCount++;
        importPresetRow = rowCount++;
        resetRow = rowCount++;
    }

    private void showColorPickerDialog(Context context, String title, String currentHex, int defaultCol, ColorCallback cb) {
        boolean ru = SentaChangelog.isRussian();
        int initial = SentaConfig.parseColorOrDefault(currentHex, defaultCol);
        float[] hsv = new float[3];
        Color.colorToHSV(initial, hsv);

        LinearLayout root = new LinearLayout(context);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = AndroidUtilities.dp(20);
        root.setPadding(pad, AndroidUtilities.dp(12), pad, AndroidUtilities.dp(8));

        View preview = new View(context);
        GradientDrawable previewBg = new GradientDrawable();
        previewBg.setCornerRadius(AndroidUtilities.dp(12));
        previewBg.setColor(initial);
        preview.setBackground(previewBg);
        root.addView(preview, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, AndroidUtilities.dp(56)));

        TextView hexLabel = new TextView(context);
        hexLabel.setGravity(Gravity.CENTER);
        hexLabel.setTextSize(15);
        hexLabel.setTextColor(Theme.getColor(Theme.key_windowBackgroundWhiteBlackText));
        hexLabel.setText(SentaConfig.toHexRgb(initial));
        LinearLayout.LayoutParams hlp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        hlp.topMargin = AndroidUtilities.dp(8);
        hlp.bottomMargin = AndroidUtilities.dp(8);
        root.addView(hexLabel, hlp);

        final int[] chosen = new int[]{initial};
        SeekBar hueBar = new SeekBar(context);
        hueBar.setMax(360);
        hueBar.setProgress((int) hsv[0]);
        SeekBar satBar = new SeekBar(context);
        satBar.setMax(100);
        satBar.setProgress((int) (hsv[1] * 100f));
        SeekBar valBar = new SeekBar(context);
        valBar.setMax(100);
        valBar.setProgress((int) (hsv[2] * 100f));

        Runnable updatePreview = () -> {
            float[] cur = new float[]{hueBar.getProgress(), satBar.getProgress() / 100f, valBar.getProgress() / 100f};
            chosen[0] = Color.HSVToColor(cur);
            previewBg.setColor(chosen[0]);
            preview.invalidate();
            hexLabel.setText(SentaConfig.toHexRgb(chosen[0]));
        };

        SeekBar.OnSeekBarChangeListener listener = new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar sb, int p, boolean u) { updatePreview.run(); }
            @Override public void onStartTrackingTouch(SeekBar sb) {}
            @Override public void onStopTrackingTouch(SeekBar sb) {}
        };
        hueBar.setOnSeekBarChangeListener(listener);
        satBar.setOnSeekBarChangeListener(listener);
        valBar.setOnSeekBarChangeListener(listener);

        String[] labels = ru ? new String[]{"Оттенок (Hue)", "Насыщенность", "Яркость"} : new String[]{"Hue", "Saturation", "Brightness"};
        SeekBar[] bars = new SeekBar[]{hueBar, satBar, valBar};
        for (int i = 0; i < 3; i++) {
            TextView tv = new TextView(context);
            tv.setText(labels[i]);
            tv.setTextSize(13);
            tv.setTextColor(Theme.getColor(Theme.key_windowBackgroundWhiteGrayText));
            root.addView(tv);
            root.addView(bars[i]);
        }

        new AlertDialog.Builder(context)
                .setTitle(title)
                .setView(root)
                .setPositiveButton(ru ? "Применить" : "Apply", (d, w) -> cb.onColorSelected(SentaConfig.toHexRgb(chosen[0])))
                .setNeutralButton(ru ? "Авто (сброс)" : "Auto (reset)", (d, w) -> cb.onColorSelected(""))
                .setNegativeButton(ru ? "Отмена" : "Cancel", null)
                .show();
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
                SentaThemeHelper.applyPreset(SentaConfig.THEME_BLACK, getParentLayout());
                adapter.notifyDataSetChanged();
            } else if (position == grayThemeRow) {
                SentaThemeHelper.applyPreset(SentaConfig.THEME_GRAY, getParentLayout());
                adapter.notifyDataSetChanged();
            } else if (position == whiteThemeRow) {
                SentaThemeHelper.applyPreset(SentaConfig.THEME_WHITE, getParentLayout());
                adapter.notifyDataSetChanged();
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
            } else if (position == galaxyVortexRow) {
                SentaConfig.galaxyVortex = !SentaConfig.galaxyVortex;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.galaxyVortex);
            } else if (position == matrixFieldsRow) {
                SentaConfig.matrixFields = !SentaConfig.matrixFields;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.matrixFields);
            } else if (position == stardustBreathRow) {
                SentaConfig.stardustBreath = !SentaConfig.stardustBreath;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.stardustBreath);
            } else if (position == shootingStarsRow) {
                SentaConfig.shootingStars = !SentaConfig.shootingStars;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.shootingStars);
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
            } else if (position == audioVisualizerRow) {
                SentaConfig.audioVisualizer = !SentaConfig.audioVisualizer;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.audioVisualizer);
            } else if (position == glowColorRow) {
                showColorPickerDialog(context, ru ? "Цвет свечения (Glow)" : "Glow Color", SentaConfig.glowColor, 0xFF60A5FA, hex -> {
                    SentaConfig.glowColor = hex;
                    SentaConfig.save();
                    adapter.notifyItemChanged(glowColorRow);
                });
            } else if (position == specColorRow) {
                showColorPickerDialog(context, ru ? "Цвет частиц и бликов (Spec)" : "Spec & Particles Color", SentaConfig.specColor, 0xFFE1ECFF, hex -> {
                    SentaConfig.specColor = hex;
                    SentaConfig.save();
                    adapter.notifyItemChanged(specColorRow);
                });
            } else if (position == visualizerColorRow) {
                showColorPickerDialog(context, ru ? "Цвет галактики и визуализатора" : "Galaxy & Visualizer Color", SentaConfig.visualizerColor, 0xFF93C5FD, hex -> {
                    SentaConfig.visualizerColor = hex;
                    SentaConfig.save();
                    adapter.notifyItemChanged(visualizerColorRow);
                });
            } else if (position == textColorRow) {
                showColorPickerDialog(context, ru ? "Цвет текста" : "Custom Text Color", SentaConfig.customTextColor, Theme.getColor(Theme.key_windowBackgroundWhiteBlackText), hex -> {
                    SentaConfig.customTextColor = hex;
                    SentaConfig.save();
                    SentaThemeHelper.applyCustomColors(getParentLayout());
                    adapter.notifyItemChanged(textColorRow);
                });
            } else if (position == badgeColorRow) {
                showColorPickerDialog(context, ru ? "Цвет уведомлений (бейдж)" : "Notification Badge Color", SentaConfig.customBadgeColor, Theme.getColor(Theme.key_chats_unreadCounter), hex -> {
                    SentaConfig.customBadgeColor = hex;
                    SentaConfig.save();
                    SentaThemeHelper.applyCustomColors(getParentLayout());
                    adapter.notifyItemChanged(badgeColorRow);
                });
            } else if (position == antiDeleteRow) {
                SentaConfig.keepDeletedMessages = !SentaConfig.keepDeletedMessages;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.keepDeletedMessages);
            } else if (position == saveEditHistoryRow) {
                SentaConfig.saveEditHistory = !SentaConfig.saveEditHistory;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.saveEditHistory);
            } else if (position == saveDisappearingMediaRow) {
                SentaConfig.saveDisappearingMedia = !SentaConfig.saveDisappearingMedia;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.saveDisappearingMedia);
            } else if (position == showSecondsRow) {
                SentaConfig.showSecondsInTime = !SentaConfig.showSecondsInTime;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.showSecondsInTime);
            } else if (position == showPeerIdsRow) {
                SentaConfig.showUserId = !SentaConfig.showUserId;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.showUserId);
            } else if (position == hideTypingRow) {
                SentaConfig.hideTypingStatus = !SentaConfig.hideTypingStatus;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.hideTypingStatus);
            } else if (position == ghostReadMessagesRow) {
                SentaConfig.ghostReadMessages = !SentaConfig.ghostReadMessages;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.ghostReadMessages);
            } else if (position == ghostReadStoriesRow) {
                SentaConfig.ghostReadStories = !SentaConfig.ghostReadStories;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.ghostReadStories);
            } else if (position == bypassNoForwardsRow) {
                SentaConfig.bypassNoForwards = !SentaConfig.bypassNoForwards;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.bypassNoForwards);
            } else if (position == confirmCallsRow) {
                SentaConfig.confirmCalls = !SentaConfig.confirmCalls;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.confirmCalls);
            } else if (position == hideStoriesRow) {
                SentaConfig.hideStories = !SentaConfig.hideStories;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.hideStories);
            } else if (position == enableDpiBypassRow) {
                SentaConfig.enableDpiBypass = !SentaConfig.enableDpiBypass;
                SentaConfig.save();
                ((TextCheckCell) view).setChecked(SentaConfig.enableDpiBypass);
                if (SentaConfig.enableDpiBypass) {
                    LocalDpiProxyManager.getInstance().start();
                } else {
                    LocalDpiProxyManager.getInstance().stop();
                }
            } else if (position == dpiPresetRow) {
                String[] titles = LocalDpiProxyManager.getPresetTitles(ru);
                new AlertDialog.Builder(context)
                        .setTitle(ru ? "Стратегия обхода" : "DPI Bypass Strategy")
                        .setItems(titles, (d, which) -> {
                            SentaConfig.dpiBypassPreset = which;
                            SentaConfig.save();
                            updateRows();
                            adapter.notifyDataSetChanged();
                            if (SentaConfig.enableDpiBypass) {
                                LocalDpiProxyManager.getInstance().restart();
                            }
                        })
                        .setNegativeButton(ru ? "Отмена" : "Cancel", null)
                        .show();
            } else if (position == dpiCustomArgsRow) {
                EditText input = new EditText(context);
                input.setText(SentaConfig.dpiBypassCustomArgs == null ? SentaConfig.DEFAULT_DPI_BYPASS_ARGS : SentaConfig.dpiBypassCustomArgs);
                input.setHint(SentaConfig.DEFAULT_DPI_BYPASS_ARGS);
                new AlertDialog.Builder(context)
                        .setTitle(ru ? "Свои параметры ciadpi" : "Custom ciadpi Arguments")
                        .setView(input)
                        .setPositiveButton(ru ? "Сохранить" : "Save", (d, w) -> {
                            String val = input.getText().toString().trim();
                            SentaConfig.dpiBypassCustomArgs = val.isEmpty() ? SentaConfig.DEFAULT_DPI_BYPASS_ARGS : val;
                            SentaConfig.save();
                            if (dpiCustomArgsRow >= 0) {
                                adapter.notifyItemChanged(dpiCustomArgsRow);
                            }
                            if (SentaConfig.enableDpiBypass && SentaConfig.dpiBypassPreset == LocalDpiProxyManager.PRESET_CUSTOM) {
                                LocalDpiProxyManager.getInstance().restart();
                            }
                        })
                        .setNeutralButton(ru ? "По умолчанию" : "Default", (d, w) -> {
                            SentaConfig.dpiBypassCustomArgs = SentaConfig.DEFAULT_DPI_BYPASS_ARGS;
                            SentaConfig.save();
                            if (dpiCustomArgsRow >= 0) {
                                adapter.notifyItemChanged(dpiCustomArgsRow);
                            }
                            if (SentaConfig.enableDpiBypass && SentaConfig.dpiBypassPreset == LocalDpiProxyManager.PRESET_CUSTOM) {
                                LocalDpiProxyManager.getInstance().restart();
                            }
                        })
                        .setNegativeButton(ru ? "Отмена" : "Cancel", null)
                        .show();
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
                            if (ok) {
                                SentaThemeHelper.applyCustomColors(getParentLayout());
                                if (SentaConfig.enableDpiBypass) {
                                    LocalDpiProxyManager.getInstance().restart();
                                } else {
                                    LocalDpiProxyManager.getInstance().stop();
                                }
                            }
                            Toast.makeText(context, ok
                                    ? (ru ? "Пресет применён" : "Preset imported")
                                    : (ru ? "Некорректный JSON" : "Invalid JSON"), Toast.LENGTH_SHORT).show();
                            updateRows();
                            adapter.notifyDataSetChanged();
                        })
                        .setNegativeButton(ru ? "Отмена" : "Cancel", null)
                        .show();
            } else if (position == resetRow) {
                SentaConfig.resetDefaults();
                LocalDpiProxyManager.getInstance().restart();
                updateRows();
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
            return type == TYPE_TEXT || type == TYPE_CHECK || type == TYPE_COLOR;
        }

        @Override
        public int getItemViewType(int position) {
            if (position == themesHeaderRow || position == visualsHeaderRow || position == effectsHeaderRow
                    || position == colorsHeaderRow || position == privacyHeaderRow || position == dpiHeaderRow
                    || position == chatsHeaderRow || position == presetHeaderRow) {
                return TYPE_HEADER;
            }
            if (position == themesDividerRow || position == visualsDividerRow || position == effectsDividerRow
                    || position == colorsDividerRow || position == privacyDividerRow || position == dpiDividerRow
                    || position == chatsDividerRow) {
                return TYPE_SHADOW;
            }
            if (position == particleCountRow || position == particleSpeedRow || position == particleSizeRow
                    || position == glowIntensityRow || position == effectIntensityRow) {
                return TYPE_SLIDER;
            }
            if (position == glowColorRow || position == specColorRow || position == visualizerColorRow
                    || position == textColorRow || position == badgeColorRow) {
                return TYPE_COLOR;
            }
            if (position == enabledRow || position == chatParticlesRow || position == dialogsParticlesRow
                    || position == uiGlowRow || position == galaxyVortexRow || position == matrixFieldsRow
                    || position == stardustBreathRow || position == shootingStarsRow || position == gyroParallaxRow
                    || position == scrollWarpRow || position == constellationRow || position == audioVisualizerRow
                    || position == antiDeleteRow || position == saveEditHistoryRow || position == saveDisappearingMediaRow || position == hideTypingRow
                    || position == ghostReadMessagesRow || position == ghostReadStoriesRow || position == enableDpiBypassRow
                    || position == bypassNoForwardsRow || position == confirmCallsRow || position == showPeerIdsRow
                    || position == showSecondsRow || position == hideStoriesRow) {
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
                case TYPE_SLIDER:
                    view = new SliderRowView(mContext);
                    break;
                case TYPE_COLOR:
                    view = new ColorRowView(mContext);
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
                else if (position == visualsHeaderRow) cell.setText(ru ? "Визуал и слайдеры .senta" : ".senta Visuals & Sliders");
                else if (position == effectsHeaderRow) cell.setText(ru ? "Космические эффекты" : "Cosmic Effects");
                else if (position == colorsHeaderRow) cell.setText(ru ? "Кастомизация цветов" : "Color Customization");
                else if (position == privacyHeaderRow) cell.setText(ru ? "Приватность (Призрак)" : "Privacy (Ghost)");
                else if (position == dpiHeaderRow) cell.setText(ru ? "Обход блокировок (Без VPN)" : "DPI Bypass (No VPN)");
                else if (position == chatsHeaderRow) cell.setText(ru ? "Чаты и интерфейс" : "Chats & Interface");
                else if (position == presetHeaderRow) cell.setText(ru ? "Пресеты" : "Presets");
            } else if (type == TYPE_SLIDER) {
                SliderRowView cell = (SliderRowView) holder.itemView;
                if (position == particleCountRow) {
                    cell.bind(ru ? "Количество частиц" : "Particle count", 10, 180, SentaConfig.particleCount, "", v -> {
                        SentaConfig.particleCount = v; SentaConfig.save();
                    });
                } else if (position == particleSpeedRow) {
                    cell.bind(ru ? "Скорость частиц" : "Particle speed", 10, 150, SentaConfig.particleSpeed, "", v -> {
                        SentaConfig.particleSpeed = v; SentaConfig.save();
                    });
                } else if (position == particleSizeRow) {
                    cell.bind(ru ? "Размер частиц" : "Particle size", 50, 200, SentaConfig.particleSize, "%", v -> {
                        SentaConfig.particleSize = v; SentaConfig.save();
                    });
                } else if (position == glowIntensityRow) {
                    cell.bind(ru ? "Яркость свечения" : "Background glow", 0, 100, SentaConfig.bgGlowIntensity, "%", v -> {
                        SentaConfig.bgGlowIntensity = v; SentaConfig.save();
                    });
                } else if (position == effectIntensityRow) {
                    cell.bind(ru ? "Интенсивность эффектов" : "Effect intensity", 0, 100, SentaConfig.effectIntensity, "%", v -> {
                        SentaConfig.effectIntensity = v; SentaConfig.save();
                    });
                }
            } else if (type == TYPE_COLOR) {
                ColorRowView cell = (ColorRowView) holder.itemView;
                if (position == glowColorRow) cell.bind(ru ? "Цвет свечения (Glow)" : "Glow color", SentaConfig.glowColor, 0xFF60A5FA);
                else if (position == specColorRow) cell.bind(ru ? "Цвет частиц и бликов (Spec)" : "Spec & particles color", SentaConfig.specColor, 0xFFE1ECFF);
                else if (position == visualizerColorRow) cell.bind(ru ? "Цвет галактики и эквалайзера" : "Galaxy & visualizer color", SentaConfig.visualizerColor, 0xFF93C5FD);
                else if (position == textColorRow) cell.bind(ru ? "Цвет текста" : "Text color", SentaConfig.customTextColor, Theme.getColor(Theme.key_windowBackgroundWhiteBlackText));
                else if (position == badgeColorRow) cell.bind(ru ? "Цвет уведомлений (бейдж)" : "Notification badge color", SentaConfig.customBadgeColor, Theme.getColor(Theme.key_chats_unreadCounter));
            } else if (type == TYPE_TEXT) {
                TextSettingsCell cell = (TextSettingsCell) holder.itemView;
                if (position == blackThemeRow) cell.setText("Apply .senta Black Theme", true);
                else if (position == grayThemeRow) cell.setText("Apply .senta Gray Theme", true);
                else if (position == whiteThemeRow) cell.setText("Apply .senta White Theme", true);
                else if (position == changelogRow) cell.setText(ru ? "Журнал обновлений Aether" : "Aether Update Logs", false);
                else if (position == dpiPresetRow) cell.setTextAndValue(ru ? "Стратегия обхода" : "Bypass strategy", LocalDpiProxyManager.getPresetTitle(SentaConfig.dpiBypassPreset, ru), dpiCustomArgsRow != -1);
                else if (position == dpiCustomArgsRow) cell.setTextAndValue(ru ? "Свои параметры ciadpi" : "Custom ciadpi args", SentaConfig.dpiBypassCustomArgs == null ? SentaConfig.DEFAULT_DPI_BYPASS_ARGS : SentaConfig.dpiBypassCustomArgs, false);
                else if (position == exportPresetRow) cell.setText(ru ? "Экспорт пресета (JSON)" : "Export Preset (JSON)", true);
                else if (position == importPresetRow) cell.setText(ru ? "Импорт пресета (JSON)" : "Import Preset (JSON)", true);
                else if (position == resetRow) cell.setText(ru ? "Сбросить настройки .senta" : "Reset .senta Settings", false);
            } else if (type == TYPE_CHECK) {
                TextCheckCell cell = (TextCheckCell) holder.itemView;
                if (position == enabledRow) cell.setTextAndCheck(ru ? "Включить визуал .senta" : "Enable .senta visuals", SentaConfig.enabled, true);
                else if (position == chatParticlesRow) cell.setTextAndCheck(ru ? "Космический фон в чатах" : "Cosmic background in chats", SentaConfig.showParticlesInChat, true);
                else if (position == dialogsParticlesRow) cell.setTextAndCheck(ru ? "Эффекты на вкладках (чаты, новости, профиль)" : "Effects across tabs (chats, news, profile)", SentaConfig.showParticlesInDialogs, true);
                else if (position == uiGlowRow) cell.setTextAndCheck(ru ? "Блик и свечение интерфейса" : "Animated UI glow & sheen", SentaConfig.uiGlowEnabled, true);
                else if (position == galaxyVortexRow) cell.setTextAndCheck(ru ? "Галактический вихрь (3D спираль)" : "Galaxy Vortex (3D spiral)", SentaConfig.galaxyVortex, true);
                else if (position == matrixFieldsRow) cell.setTextAndCheck(ru ? "Дрейфующая матрица (круги из точек)" : "Drifting Matrix Fields", SentaConfig.matrixFields, true);
                else if (position == stardustBreathRow) cell.setTextAndCheck(ru ? "Дыхание звёздной пыли (сообщения)" : "Stardust Breath (messages)", SentaConfig.stardustBreath, true);
                else if (position == shootingStarsRow) cell.setTextAndCheck(ru ? "Падающие звёзды (метеоры)" : "Shooting Stars", SentaConfig.shootingStars, true);
                else if (position == gyroParallaxRow) cell.setTextAndCheck(ru ? "3D-параллакс от гироскопа" : "Gyroscope 3D Parallax", SentaConfig.gyroParallax, true);
                else if (position == scrollWarpRow) cell.setTextAndCheck(ru ? "Инерция звёзд при скролле" : "Scroll Momentum Warp", SentaConfig.scrollWarp, true);
                else if (position == constellationRow) cell.setTextAndCheck(ru ? "Сетка созвездий" : "Constellation Web", SentaConfig.constellationEnabled, true);
                else if (position == audioVisualizerRow) cell.setTextAndCheck(ru ? "Аудиовизуализатор в чате" : "Audio Visualizer in chats", SentaConfig.audioVisualizer, false);
                else if (position == antiDeleteRow) cell.setTextAndCheck(ru ? "Просмотр удалённых сообщений" : "Anti-Delete (keep deleted messages)", SentaConfig.keepDeletedMessages, true);
                else if (position == saveEditHistoryRow) cell.setTextAndCheck(ru ? "История редактирования сообщений" : "Save message edit history", SentaConfig.saveEditHistory, true);
                else if (position == saveDisappearingMediaRow) cell.setTextAndCheck(ru ? "Сохранять исчезающие фото/видео" : "Save disappearing photos & videos", SentaConfig.saveDisappearingMedia, true);
                else if (position == hideTypingRow) cell.setTextAndCheck(ru ? "Скрытие статуса «печатает»" : "Hide \"typing...\" status", SentaConfig.hideTypingStatus, true);
                else if (position == ghostReadMessagesRow) cell.setTextAndCheck(ru ? "Чтение без галочек" : "Ghost read (no read receipts)", SentaConfig.ghostReadMessages, true);
                else if (position == ghostReadStoriesRow) cell.setTextAndCheck(ru ? "Анонимный просмотр историй" : "Anonymous story viewing", SentaConfig.ghostReadStories, false);
                else if (position == enableDpiBypassRow) cell.setTextAndCheck(ru ? "Встроенный обход DPI" : "Built-in DPI bypass", SentaConfig.enableDpiBypass, true);
                else if (position == bypassNoForwardsRow) cell.setTextAndCheck(ru ? "Снятие запрета копирования и пересылки" : "Bypass noforwards & screenshots", SentaConfig.bypassNoForwards, true);
                else if (position == confirmCallsRow) cell.setTextAndCheck(ru ? "Подтверждение перед звонком" : "Confirm before calling", SentaConfig.confirmCalls, true);
                else if (position == showPeerIdsRow) cell.setTextAndCheck(ru ? "Показывать ID и DC в профиле" : "Show User/Chat ID & DC", SentaConfig.showUserId, true);
                else if (position == showSecondsRow) cell.setTextAndCheck(ru ? "Секунды во времени (HH:MM:SS)" : "Show seconds in timestamps", SentaConfig.showSecondsInTime, true);
                else if (position == hideStoriesRow) cell.setTextAndCheck(ru ? "Скрыть панель историй" : "Hide Stories bar", SentaConfig.hideStories, false);
            }
        }
    }
}
