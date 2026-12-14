/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.RadialGradient;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.SystemClock;
import android.view.View;

import org.telegram.messenger.MediaController;
import org.telegram.messenger.NotificationCenter;
import org.telegram.messenger.UserConfig;
import org.telegram.ui.ActionBar.Theme;

import java.util.ArrayList;
import java.util.Iterator;
import java.util.Random;

public class SentaSceneView extends View implements SensorEventListener, NotificationCenter.NotificationCenterDelegate {

    private static final class Particle {
        float x, y;
        float vx, vy;
        float radiusDp;
        float alpha;
        float phase;
        float depth;
    }

    private static final class Meteor {
        float x, y;
        float vx, vy;
        float lengthDp;
        long startMs;
        long durationMs;
    }

    private static final class GalaxyStar {
        float radiusFrac;
        float baseAngle;
        float sizeDp;
        float alpha;
        int arm;
    }

    private static final class MatrixField {
        float x, y;
        float vx, vy;
        float radiusDp;
        long startMs;
        long lifeMs;
    }

    private final boolean overlayMode;
    private final float density;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint linePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint glowPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint watermarkPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final ArrayList<Particle> particles = new ArrayList<>();
    private final ArrayList<Meteor> meteors = new ArrayList<>();
    private final ArrayList<GalaxyStar> galaxyStars = new ArrayList<>();
    private final ArrayList<MatrixField> matrixFields = new ArrayList<>();
    private final Random random = new Random(0xAE74E1L);

    private SensorManager sensorManager;
    private float tiltX = 0f;
    private float tiltY = 0f;
    private float smoothTiltX = 0f;
    private float smoothTiltY = 0f;

    private float scrollVelocity = 0f;
    private long lastBreathMs = 0L;
    private long nextMeteorMs = 0L;
    private long nextFieldMs = 0L;

    private long startMs = SystemClock.uptimeMillis();
    private long lastFrameMs = 0L;
    private boolean running = false;

    public SentaSceneView(Context context, boolean overlayMode) {
        super(context);
        this.overlayMode = overlayMode;
        this.density = context.getResources().getDisplayMetrics().density;
        setWillNotDraw(false);
        setClickable(false);
        setFocusable(false);
        linePaint.setStyle(Paint.Style.STROKE);
        linePaint.setStrokeCap(Paint.Cap.ROUND);
        watermarkPaint.setTextAlign(Paint.Align.CENTER);
        watermarkPaint.setTypeface(Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL));
        initGalaxy();
    }

    private void initGalaxy() {
        galaxyStars.clear();
        int count = overlayMode ? 48 : 110;
        for (int i = 0; i < count; i++) {
            GalaxyStar gs = new GalaxyStar();
            gs.arm = i % 3;
            gs.radiusFrac = 0.06f + (float) Math.pow(random.nextFloat(), 0.78) * 0.94f;
            gs.baseAngle = (float) (gs.arm * (Math.PI * 2.0 / 3.0) + gs.radiusFrac * 4.4 + (random.nextFloat() - 0.5f) * 0.55f);
            gs.sizeDp = 0.9f + (1f - gs.radiusFrac * 0.5f) * 1.9f;
            gs.alpha = 0.25f + (1f - gs.radiusFrac * 0.45f) * 0.65f;
            galaxyStars.add(gs);
        }
    }

    public void onHostScrolled(int dy) {
        if (!SentaConfig.enabled || !SentaConfig.scrollWarp || dy == 0) {
            return;
        }
        float impulse = Math.max(-120f, Math.min(120f, dy / Math.max(1f, density)));
        scrollVelocity = Math.max(-180f, Math.min(180f, scrollVelocity * 0.65f - impulse * 1.4f));
    }

    public void triggerStardustBreath() {
        if (!SentaConfig.enabled || !SentaConfig.stardustBreath) {
            return;
        }
        lastBreathMs = SystemClock.uptimeMillis();
        postInvalidateOnAnimation();
    }

    private void ensureParticles(int w, int h) {
        if (w <= 0 || h <= 0) {
            return;
        }
        int target = overlayMode
                ? Math.max(16, SentaConfig.particleCount / 2)
                : SentaConfig.particleCount;
        while (particles.size() < target) {
            Particle p = new Particle();
            p.x = random.nextFloat() * w;
            p.y = random.nextFloat() * h;
            float angle = (float) (random.nextFloat() * Math.PI * 2.0);
            float spd = (10f + random.nextFloat() * 20f) * density;
            p.vx = (float) Math.cos(angle) * spd;
            p.vy = (float) Math.sin(angle) * spd;
            p.radiusDp = 1.15f + random.nextFloat() * 1.85f;
            p.alpha = 0.35f + random.nextFloat() * 0.55f;
            p.phase = random.nextFloat() * 6.28318f;
            p.depth = 0.35f + random.nextFloat() * 0.65f;
            particles.add(p);
        }
        while (particles.size() > target) {
            particles.remove(particles.size() - 1);
        }
    }

    private void maybeSpawnMatrixField(int w, int h, long now) {
        if (!SentaConfig.matrixFields) {
            matrixFields.clear();
            return;
        }
        int maxFields = overlayMode ? 2 : 3;
        if (matrixFields.isEmpty()) {
            // Spawn one immediately so the effect is visible right away
            MatrixField f = createMatrixField(w, h, now);
            matrixFields.add(f);
            nextFieldMs = now + 2200L + random.nextInt(2000);
            return;
        }
        if (now >= nextFieldMs && matrixFields.size() < maxFields) {
            matrixFields.add(createMatrixField(w, h, now));
            nextFieldMs = now + 2600L + random.nextInt(3200);
        }
    }

    private MatrixField createMatrixField(int w, int h, long now) {
        MatrixField f = new MatrixField();
        f.x = w * (0.12f + random.nextFloat() * 0.76f);
        f.y = h * (0.12f + random.nextFloat() * 0.76f);
        float angle = (float) (random.nextFloat() * Math.PI * 2.0);
        float speed = (16f + random.nextFloat() * 28f) * density;
        f.vx = (float) Math.cos(angle) * speed;
        f.vy = (float) Math.sin(angle) * speed;
        f.radiusDp = (overlayMode ? 95f : 120f) + random.nextFloat() * 75f;
        f.startMs = now;
        f.lifeMs = 6500L + random.nextInt(4500);
        return f;
    }

    private void maybeSpawnMeteor(int w, int h, long now) {
        if (!SentaConfig.shootingStars) {
            meteors.clear();
            return;
        }
        if (nextMeteorMs == 0L) {
            nextMeteorMs = now + 900L + random.nextInt(1400);
            return;
        }
        if (now >= nextMeteorMs && meteors.size() < 2) {
            Meteor m = new Meteor();
            m.x = w * (0.15f + random.nextFloat() * 0.85f);
            m.y = h * (0.04f + random.nextFloat() * 0.40f);
            float speed = (280f + random.nextFloat() * 160f) * density;
            float angle = (float) Math.toRadians(132.0 + random.nextFloat() * 16.0);
            m.vx = (float) Math.cos(angle) * speed;
            m.vy = (float) Math.sin(angle) * speed;
            m.lengthDp = 52f + random.nextFloat() * 38f;
            m.startMs = now;
            m.durationMs = 700L + random.nextInt(450);
            meteors.add(m);
            nextMeteorMs = now + (overlayMode ? 3000L : 2100L) + random.nextInt(2600);
        }
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        running = true;
        lastFrameMs = SystemClock.uptimeMillis();
        try {
            sensorManager = (SensorManager) getContext().getSystemService(Context.SENSOR_SERVICE);
            if (sensorManager != null) {
                Sensor s = sensorManager.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
                if (s != null) {
                    sensorManager.registerListener(this, s, SensorManager.SENSOR_DELAY_GAME);
                }
            }
        } catch (Throwable ignored) {
        }
        if (!overlayMode) {
            try {
                NotificationCenter nc = NotificationCenter.getInstance(UserConfig.selectedAccount);
                nc.addObserver(this, NotificationCenter.didReceiveNewMessages);
                nc.addObserver(this, NotificationCenter.messageReceivedByAck);
            } catch (Throwable ignored) {
            }
        }
        postInvalidateOnAnimation();
    }

    @Override
    protected void onDetachedFromWindow() {
        running = false;
        try {
            if (sensorManager != null) {
                sensorManager.unregisterListener(this);
            }
        } catch (Throwable ignored) {
        }
        if (!overlayMode) {
            try {
                NotificationCenter nc = NotificationCenter.getInstance(UserConfig.selectedAccount);
                nc.removeObserver(this, NotificationCenter.didReceiveNewMessages);
                nc.removeObserver(this, NotificationCenter.messageReceivedByAck);
            } catch (Throwable ignored) {
            }
        }
        super.onDetachedFromWindow();
    }

    @Override
    public void onSensorChanged(SensorEvent event) {
        if (event == null || event.values == null || event.values.length < 2) {
            return;
        }
        tiltX = Math.max(-1f, Math.min(1f, -event.values[0] / 5.5f));
        tiltY = Math.max(-1f, Math.min(1f, (event.values[1] - 4.5f) / 5.5f));
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {
    }

    @Override
    public void didReceivedNotification(int id, int account, Object... args) {
        if (id == NotificationCenter.didReceiveNewMessages || id == NotificationCenter.messageReceivedByAck) {
            triggerStardustBreath();
        }
    }

    @Override
    protected void onDraw(Canvas canvas) {
        SentaConfig.ensureLoaded();
        if (!SentaConfig.enabled) {
            return;
        }
        if (overlayMode && !SentaConfig.showParticlesInDialogs) {
            return;
        }
        if (!overlayMode && !SentaConfig.showParticlesInChat) {
            return;
        }

        int w = getWidth();
        int h = getHeight();
        if (w <= 0 || h <= 0) {
            return;
        }

        long now = SystemClock.uptimeMillis();
        float dt = lastFrameMs == 0L ? 0.016f : Math.min(0.05f, (now - lastFrameMs) / 1000f);
        lastFrameMs = now;
        float tSec = (now - startMs) / 1000f;
        float fxScale = SentaConfig.effectIntensity / 100f;

        if (SentaConfig.gyroParallax) {
            smoothTiltX += (tiltX - smoothTiltX) * Math.min(1f, dt * 6f);
            smoothTiltY += (tiltY - smoothTiltY) * Math.min(1f, dt * 6f);
        } else {
            smoothTiltX *= 0.85f;
            smoothTiltY *= 0.85f;
        }

        scrollVelocity *= (float) Math.pow(0.08, dt);
        if (Math.abs(scrollVelocity) < 0.2f) {
            scrollVelocity = 0f;
        }

        // Compute Stardust Breath intensity (smooth sine inhale/exhale over 1.2s)
        float breathBoost = 0f;
        if (SentaConfig.stardustBreath && !overlayMode && lastBreathMs > 0) {
            float age = (now - lastBreathMs) / 1200f;
            if (age < 1f) {
                breathBoost = (float) Math.sin(age * Math.PI) * Math.max(0.35f, fxScale);
            }
        }

        boolean dark = Theme.isCurrentThemeDark();
        int baseBg;
        if (!dark || SentaConfig.themePreset == SentaConfig.THEME_WHITE) {
            baseBg = Color.rgb(255, 255, 255);
            dark = false;
        } else if (SentaConfig.themePreset == SentaConfig.THEME_GRAY) {
            baseBg = Color.rgb(38, 42, 52);  // #262A34
        } else {
            baseBg = Color.rgb(0, 0, 0);     // #000000
        }

        if (!overlayMode) {
            canvas.drawColor(baseBg);
        }

        int defaultGlow = dark ? Color.rgb(96, 165, 250) : Color.rgb(59, 130, 246);
        int defaultSpec = dark ? Color.rgb(225, 236, 255) : Color.rgb(37, 99, 235);
        int defaultVis = dark ? Color.rgb(147, 197, 253) : Color.rgb(37, 99, 235);
        int glowCol = SentaConfig.parseColorOrDefault(SentaConfig.glowColor, defaultGlow);
        int specCol = SentaConfig.parseColorOrDefault(SentaConfig.specColor, defaultSpec);
        int visCol = SentaConfig.parseColorOrDefault(SentaConfig.visualizerColor, defaultVis);
        int gr = Color.red(glowCol), gg = Color.green(glowCol), gb = Color.blue(glowCol);
        int sr = Color.red(specCol), sg = Color.green(specCol), sb = Color.blue(specCol);
        int vr = Color.red(visCol), vg = Color.green(visCol), vb = Color.blue(visCol);

        float parallaxX = smoothTiltX * 26f * density;
        float parallaxY = smoothTiltY * 22f * density;

        // 1. Ambient Glow Orbs
        if (SentaConfig.bgGlowIntensity > 0) {
            float strength = (SentaConfig.bgGlowIntensity / 100f) * (overlayMode ? 0.30f : 1.0f);
            float baseAlpha = (dark ? 0.22f : 0.24f) * strength * (1f + breathBoost * 0.45f);
            float orbR = Math.max(w, h) * 0.56f;

            float cx1 = w * (0.28f + 0.18f * (float) Math.sin(tSec * 0.27)) + parallaxX * 0.8f;
            float cy1 = h * (0.24f + 0.15f * (float) Math.cos(tSec * 0.21)) + parallaxY * 0.8f;
            glowPaint.setShader(new RadialGradient(
                    cx1, cy1, orbR,
                    Color.argb(Math.min(255, (int) (baseAlpha * 255)), gr, gg, gb),
                    Color.argb(0, gr, gg, gb),
                    Shader.TileMode.CLAMP));
            canvas.drawCircle(cx1, cy1, orbR, glowPaint);

            float cx2 = w * (0.74f + 0.16f * (float) Math.cos(tSec * 0.23)) - parallaxX * 0.6f;
            float cy2 = h * (0.74f + 0.16f * (float) Math.sin(tSec * 0.19)) - parallaxY * 0.6f;
            glowPaint.setShader(new RadialGradient(
                    cx2, cy2, orbR * 0.92f,
                    Color.argb(Math.min(255, (int) (baseAlpha * 0.85f * 255)), gr, gg, gb),
                    Color.argb(0, gr, gg, gb),
                    Shader.TileMode.CLAMP));
            canvas.drawCircle(cx2, cy2, orbR * 0.92f, glowPaint);
            glowPaint.setShader(null);
        }

        // 2. Drifting Matrix Fields (chaotically spawning & drifting circular crosshair/dot grids)
        maybeSpawnMatrixField(w, h, now);
        if (!matrixFields.isEmpty() && fxScale > 0.01f) {
            float gridStep = 22f * density;
            linePaint.setStrokeWidth(1.1f * density);
            Iterator<MatrixField> it = matrixFields.iterator();
            while (it.hasNext()) {
                MatrixField f = it.next();
                float age = (now - f.startMs) / (float) f.lifeMs;
                if (age >= 1f) {
                    it.remove();
                    continue;
                }
                f.x += f.vx * dt;
                f.y += f.vy * dt;

                // Smooth fade in (0..22%) and fade out (72..100%)
                float lifeFade;
                if (age < 0.22f) {
                    lifeFade = age / 0.22f;
                } else if (age > 0.72f) {
                    lifeFade = (1f - age) / 0.28f;
                } else {
                    lifeFade = 1f;
                }

                float fcx = f.x + parallaxX * 0.45f;
                float fcy = f.y + parallaxY * 0.45f;
                float rad = f.radiusDp * density;
                float radSq = rad * rad;

                float startGx = (float) Math.floor((fcx - rad) / gridStep) * gridStep;
                float endGx = fcx + rad;
                float startGy = (float) Math.floor((fcy - rad) / gridStep) * gridStep;
                float endGy = fcy + rad;

                float baseFieldAlpha = lifeFade * fxScale * (overlayMode ? 125f : 235f);
                for (float gy = startGy; gy <= endGy; gy += gridStep) {
                    if (gy < -gridStep || gy > h + gridStep) continue;
                    for (float gx = startGx; gx <= endGx; gx += gridStep) {
                        if (gx < -gridStep || gx > w + gridStep) continue;
                        float dx = gx - fcx;
                        float dy = gy - fcy;
                        float d2 = dx * dx + dy * dy;
                        if (d2 >= radSq) continue;

                        float distFrac = (float) Math.sqrt(d2) / rad;
                        // Smooth radial falloff: crisp '+' in center, subtle dots near edge
                        float falloff = (1f - distFrac) * (1f - distFrac);
                        int a = Math.min(255, Math.max(0, (int) (falloff * baseFieldAlpha)));
                        if (a < 6) continue;

                        if (distFrac < 0.58f) {
                            float arm = (1.6f + (1f - distFrac) * 2.1f) * density;
                            linePaint.setColor(Color.argb(a, sr, sg, sb));
                            canvas.drawLine(gx - arm, gy, gx + arm, gy, linePaint);
                            canvas.drawLine(gx, gy - arm, gx, gy + arm, linePaint);
                        } else {
                            paint.setColor(Color.argb(a, sr, sg, sb));
                            canvas.drawCircle(gx, gy, (0.85f + (1f - distFrac) * 0.8f) * density, paint);
                        }
                    }
                }
            }
        }

        // 3. Galaxy Vortex (rotating 3-arm spiral galaxy + glowing core)
        if (SentaConfig.galaxyVortex && fxScale > 0.01f) {
            float gcx = w * 0.5f + parallaxX * 0.55f;
            float gcy = h * 0.48f + parallaxY * 0.55f;
            float maxR = Math.min(w, h) * 0.46f;
            float rot = tSec * 0.18f * (SentaConfig.particleSpeed / 50f);

            float coreR = maxR * 0.42f;
            int coreAlpha = (int) ((overlayMode ? 36f : 78f) * fxScale);
            glowPaint.setShader(new RadialGradient(
                    gcx, gcy, coreR,
                    Color.argb(Math.min(255, coreAlpha), vr, vg, vb),
                    Color.argb(0, gr, gg, gb),
                    Shader.TileMode.CLAMP));
            canvas.drawCircle(gcx, gcy, coreR, glowPaint);
            glowPaint.setShader(null);

            float tiltScaleY = 0.68f + 0.12f * smoothTiltY;
            for (int i = 0; i < galaxyStars.size(); i++) {
                GalaxyStar gs = galaxyStars.get(i);
                float a = gs.baseAngle + rot * (1.25f - gs.radiusFrac * 0.55f);
                float r = gs.radiusFrac * maxR;
                float gx = gcx + (float) Math.cos(a) * r;
                float gy = gcy + (float) Math.sin(a) * r * tiltScaleY;
                int starAlpha = Math.min(255, (int) (gs.alpha * fxScale * (overlayMode ? 95f : 195f)));
                paint.setColor(Color.argb(starAlpha, (gs.arm == 0 ? vr : sr), (gs.arm == 0 ? vg : sg), (gs.arm == 0 ? vb : sb)));
                canvas.drawCircle(gx, gy, gs.sizeDp * density, paint);
            }
        }

        // 4. Stardust Breath ambient edge glow (when sending/receiving a message)
        if (breathBoost > 0.01f && !overlayMode) {
            int edgeAlpha = Math.min(255, (int) (breathBoost * (dark ? 95f : 80f)));
            float edgeDepth = 72f * density;
            // Bottom edge
            glowPaint.setShader(new LinearGradient(0, h, 0, h - edgeDepth * 1.4f,
                    Color.argb(edgeAlpha, gr, gg, gb), Color.argb(0, gr, gg, gb), Shader.TileMode.CLAMP));
            canvas.drawRect(0, h - edgeDepth * 1.4f, w, h, glowPaint);
            // Top edge
            glowPaint.setShader(new LinearGradient(0, 0, 0, edgeDepth,
                    Color.argb(edgeAlpha / 2, gr, gg, gb), Color.argb(0, gr, gg, gb), Shader.TileMode.CLAMP));
            canvas.drawRect(0, 0, w, edgeDepth, glowPaint);
            // Left & right edges
            glowPaint.setShader(new LinearGradient(0, 0, edgeDepth * 0.75f, 0,
                    Color.argb(edgeAlpha / 2, gr, gg, gb), Color.argb(0, gr, gg, gb), Shader.TileMode.CLAMP));
            canvas.drawRect(0, 0, edgeDepth * 0.75f, h, glowPaint);
            glowPaint.setShader(new LinearGradient(w, 0, w - edgeDepth * 0.75f, 0,
                    Color.argb(edgeAlpha / 2, gr, gg, gb), Color.argb(0, gr, gg, gb), Shader.TileMode.CLAMP));
            canvas.drawRect(w - edgeDepth * 0.75f, 0, w, h, glowPaint);
            glowPaint.setShader(null);
        }

        // 5. Subtle diagonal specular sheen
        if (SentaConfig.uiGlowEnabled && !overlayMode) {
            float sweep = (float) ((Math.sin(tSec * 0.35) + 1.0) * 0.5);
            int sheenAlpha = dark ? 20 : 22;
            float sx = w * (sweep * 1.4f - 0.2f);
            glowPaint.setShader(new LinearGradient(
                    sx - w * 0.35f, 0, sx + w * 0.35f, h,
                    new int[]{Color.argb(0, sr, sg, sb), Color.argb(sheenAlpha, sr, sg, sb), Color.argb(0, sr, sg, sb)},
                    new float[]{0f, 0.5f, 1f},
                    Shader.TileMode.CLAMP));
            canvas.drawRect(0, 0, w, h, glowPaint);
            glowPaint.setShader(null);
        }

        // 6. Shooting Stars / Meteor Shower
        maybeSpawnMeteor(w, h, now);
        if (!meteors.isEmpty()) {
            Iterator<Meteor> it = meteors.iterator();
            while (it.hasNext()) {
                Meteor m = it.next();
                float age = (now - m.startMs) / (float) m.durationMs;
                if (age >= 1f) {
                    it.remove();
                    continue;
                }
                float sec = (now - m.startMs) / 1000f;
                float headX = m.x + m.vx * sec + parallaxX * 0.5f;
                float headY = m.y + m.vy * sec + parallaxY * 0.5f;
                float speedNorm = (float) Math.hypot(m.vx, m.vy);
                float ux = m.vx / Math.max(1f, speedNorm);
                float uy = m.vy / Math.max(1f, speedNorm);
                float tailLen = m.lengthDp * density;
                float tailX = headX - ux * tailLen;
                float tailY = headY - uy * tailLen;

                float fade = (age < 0.2f) ? (age / 0.2f) : (1f - (age - 0.2f) / 0.8f);
                int maxAlpha = (int) (fade * (overlayMode ? 135f : 230f) * Math.max(0.35f, fxScale));
                linePaint.setStrokeWidth(1.8f * density);
                linePaint.setShader(new LinearGradient(
                        headX, headY, tailX, tailY,
                        Color.argb(maxAlpha, sr, sg, sb),
                        Color.argb(0, gr, gg, gb),
                        Shader.TileMode.CLAMP));
                canvas.drawLine(headX, headY, tailX, tailY, linePaint);
                linePaint.setShader(null);

                paint.setColor(Color.argb(maxAlpha, 255, 255, 255));
                canvas.drawCircle(headX, headY, 2.0f * density, paint);
            }
        }

        // 7. Watermark + Audio Visualizer (chat only)
        if (!overlayMode) {
            watermarkPaint.setTextSize(34f * density);
            int wmCol = dark ? Color.argb(26, 236, 242, 255) : Color.argb(28, 30, 41, 59);
            watermarkPaint.setColor(wmCol);
            canvas.drawText(".senta", w * 0.5f + parallaxX * 0.45f, h * 0.48f + parallaxY * 0.45f, watermarkPaint);

            if (SentaConfig.audioVisualizer) {
                boolean playing = false;
                try {
                    MediaController mc = MediaController.getInstance();
                    playing = mc != null && mc.getPlayingMessageObject() != null && !mc.isMessagePaused();
                } catch (Throwable ignored) {
                }
                if (playing) {
                    int bars = 26;
                    float barW = 2.5f * density;
                    float gap = 5.5f * density;
                    float totalW = bars * barW + (bars - 1) * gap;
                    float startX = (w - totalW) * 0.5f;
                    float centerY = h * 0.54f + parallaxY * 0.3f;
                    paint.setColor(Color.argb(dark ? 120 : 130, vr, vg, vb));
                    for (int i = 0; i < bars; i++) {
                        float env = 1f - Math.abs((i / (float) (bars - 1)) * 2f - 1f) * 0.65f;
                        float v = (float) (0.35 + 0.35 * Math.sin(tSec * 7.2 + i * 0.62)
                                + 0.30 * Math.cos(tSec * 11.4 - i * 0.91));
                        float halfH = (4f + Math.max(0f, v) * 26f * env) * density;
                        float bx = startX + i * (barW + gap);
                        canvas.drawRoundRect(bx, centerY - halfH, bx + barW, centerY + halfH, barW * 0.5f, barW * 0.5f, paint);
                    }
                }
            }
        }

        // 8. Cosmic particles + Scroll Warp streaks + Constellation Web
        ensureParticles(w, h);
        float speedScale = SentaConfig.particleSpeed / 50f;
        float sizeScale = (SentaConfig.particleSize / 100f) * density;
        float margin = 14f * density;
        float warpDy = SentaConfig.scrollWarp ? (scrollVelocity * density * dt * 16f) : 0f;
        float streakLen = SentaConfig.scrollWarp ? Math.min(48f * density, Math.abs(scrollVelocity) * density * 0.38f) : 0f;

        for (int i = 0; i < particles.size(); i++) {
            Particle p = particles.get(i);
            p.x += p.vx * speedScale * dt;
            p.y += p.vy * speedScale * dt + warpDy * p.depth;
            if (p.x < -margin) p.x = w + margin;
            if (p.x > w + margin) p.x = -margin;
            if (p.y < -margin) p.y = h + margin;
            if (p.y > h + margin) p.y = -margin;
        }

        if (SentaConfig.constellationEnabled) {
            float maxDist = 92f * density;
            float maxDistSq = maxDist * maxDist;
            linePaint.setStrokeWidth(1.0f * density);
            int n = Math.min(particles.size(), overlayMode ? 32 : 65);
            for (int i = 0; i < n; i++) {
                Particle a = particles.get(i);
                float ax = a.x + parallaxX * a.depth;
                float ay = a.y + parallaxY * a.depth;
                for (int j = i + 1; j < n; j++) {
                    Particle b = particles.get(j);
                    float bx = b.x + parallaxX * b.depth;
                    float by = b.y + parallaxY * b.depth;
                    float dx = ax - bx;
                    float dy = ay - by;
                    float d2 = dx * dx + dy * dy;
                    if (d2 < maxDistSq) {
                        float frac = 1f - (float) Math.sqrt(d2) / maxDist;
                        linePaint.setColor(Color.argb((int) (frac * (overlayMode ? 48f : (dark ? 72f : 80f))), sr, sg, sb));
                        canvas.drawLine(ax, ay, bx, by, linePaint);
                    }
                }
            }
        }

        for (int i = 0; i < particles.size(); i++) {
            Particle p = particles.get(i);
            float px = p.x + parallaxX * p.depth;
            float py = p.y + parallaxY * p.depth;
            float twinkle = 0.65f + 0.35f * (float) Math.sin(tSec * 1.6f + p.phase);
            float breathMul = 1f + breathBoost * 0.75f;
            int a = Math.min(255, Math.max(0, (int) (p.alpha * twinkle * breathMul * (overlayMode ? 115f : 225f))));
            if (streakLen > 3f * density) {
                linePaint.setColor(Color.argb(a, sr, sg, sb));
                linePaint.setStrokeWidth(p.radiusDp * sizeScale * 1.15f);
                float dir = scrollVelocity >= 0 ? -1f : 1f;
                canvas.drawLine(px, py, px, py + dir * streakLen * p.depth, linePaint);
            } else {
                paint.setColor(Color.argb(a, sr, sg, sb));
                canvas.drawCircle(px, py, p.radiusDp * sizeScale * (1f + breathBoost * 0.28f), paint);
            }
        }

        if (running) {
            postInvalidateOnAnimation();
        }
    }
}
