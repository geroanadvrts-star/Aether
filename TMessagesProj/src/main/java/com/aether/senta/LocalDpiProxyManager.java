/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.content.SharedPreferences;
import android.text.TextUtils;

import org.telegram.messenger.AndroidUtilities;
import org.telegram.messenger.FileLog;
import org.telegram.messenger.MessagesController;
import org.telegram.messenger.NotificationCenter;
import org.telegram.messenger.SharedConfig;
import org.telegram.tgnet.ConnectionsManager;
import org.telegram.utils.proxy.ProxySettings;

import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class LocalDpiProxyManager {

    public static final String LOCAL_HOST = "127.0.0.1";
    public static final int DEFAULT_PORT = 10808;
    public static final int PRESET_BASIC = 0;      // TG-WS Auto (WSS + auto ByeDPI TLS fallback)
    public static final int PRESET_MOBILE = 1;     // TG-WS + ByeDPI TLS (Rostelecom / Mobile)
    public static final int PRESET_WIRED = 2;      // ByeDPI TCP (Wired ISP)
    public static final int PRESET_AGGRESSIVE = 3; // ByeDPI TCP (Aggressive)
    public static final int PRESET_CUSTOM = 4;     // Custom ciadpi args

    private static final String TGWS_BYEDPI_TLS_ARGS =
            "-T 3 --tlsrec 1+s --oob 1 --auto=torst --tlsrec 1+s --disorder 1 --auto=torst --fake -1 --ttl 8 --tlsrec 1+s";

    private static final String[] PRESET_ARGS = new String[]{
            TGWS_BYEDPI_TLS_ARGS,
            TGWS_BYEDPI_TLS_ARGS,
            "-T 3 --disorder 1 --split 3 --tlsrec 1+s --auto=torst --oob 1 --tlsrec 1+s --auto=torst --fake -1 --ttl 8 --split 1",
            "-T 3 --fake -1 --ttl 8 --disorder 1 --auto=torst --oob 1 --disorder 3 --auto=torst --split 1 --split 3 --disorder 5"
    };

    private static volatile LocalDpiProxyManager instance;
    private static volatile boolean nativeLoaded = false;
    private static volatile boolean nativeLoadAttempted = false;

    private final ExecutorService controlExecutor = Executors.newSingleThreadExecutor(r -> {
        Thread t = new Thread(r, "aether-byedpi-ctl");
        t.setDaemon(true);
        return t;
    });

    private final AetherTgWsProxy tgWsProxy = new AetherTgWsProxy();
    private volatile Thread proxyThread;
    private volatile int activePort = 0;
    private volatile int byedpiInternalPort = 0;
    private volatile SharedConfig.ProxyInfo registeredProxy;

    private LocalDpiProxyManager() {
    }

    public static LocalDpiProxyManager getInstance() {
        LocalDpiProxyManager local = instance;
        if (local == null) {
            synchronized (LocalDpiProxyManager.class) {
                local = instance;
                if (local == null) {
                    local = instance = new LocalDpiProxyManager();
                }
            }
        }
        return local;
    }

    private static native int nativeStart(String[] args);

    private static native void nativeStop();

    private static native boolean nativeIsRunning();

    private static synchronized boolean ensureNativeLoaded() {
        if (nativeLoaded) {
            return true;
        }
        if (nativeLoadAttempted) {
            return false;
        }
        nativeLoadAttempted = true;
        try {
            System.loadLibrary("byedpi");
            nativeLoaded = true;
        } catch (Throwable e) {
            FileLog.e("Aether ByeDPI failed to load libbyedpi.so", e);
            nativeLoaded = false;
        }
        return nativeLoaded;
    }

    public static String[] getPresetTitles(boolean ru) {
        if (ru) {
            return new String[]{
                    "TG-WS Авто (Рекомендуется)",
                    "TG-WS + ByeDPI (Ростелеком / Мобильные)",
                    "ByeDPI · Проводной интернет",
                    "ByeDPI · Агрессивный",
                    "Свой пресет (ciadpi)"
            };
        }
        return new String[]{
                "TG-WS Auto (Recommended)",
                "TG-WS + ByeDPI (Rostelecom / Mobile)",
                "ByeDPI · Wired ISP",
                "ByeDPI · Aggressive",
                "Custom preset (ciadpi)"
        };
    }

    public static String getPresetTitle(int preset, boolean ru) {
        String[] titles = getPresetTitles(ru);
        int idx = Math.max(0, Math.min(titles.length - 1, preset));
        return titles[idx];
    }

    public static String getArgsForPreset(int preset, String customArgs) {
        if (preset >= 0 && preset < PRESET_ARGS.length) {
            return PRESET_ARGS[preset];
        }
        if (customArgs == null || customArgs.trim().isEmpty()) {
            return SentaConfig.DEFAULT_DPI_BYPASS_ARGS;
        }
        return customArgs.trim();
    }

    public boolean isRunning() {
        if (activePort <= 0) {
            return false;
        }
        return tgWsProxy.isRunning() || (nativeLoaded && nativeIsRunning());
    }

    public int getActivePort() {
        return activePort;
    }

    public void startIfEnabled() {
        SentaConfig.ensureLoaded();
        if (SentaConfig.enableDpiBypass) {
            start();
        }
    }

    public void start() {
        controlExecutor.execute(this::startInternal);
    }

    public void stop() {
        controlExecutor.execute(() -> stopInternal(true));
    }

    public void restart() {
        controlExecutor.execute(() -> {
            stopInternal(false);
            SentaConfig.ensureLoaded();
            if (SentaConfig.enableDpiBypass) {
                startInternal();
            } else {
                disableTelegramProxyIfLocal();
            }
        });
    }

    private void startInternal() {
        if (isRunning()) {
            activateTelegramProxy(activePort);
            return;
        }
        tgWsProxy.stop();
        stopNativeOnly();

        SentaConfig.ensureLoaded();
        int preset = SentaConfig.dpiBypassPreset;
        boolean useTgWs = (preset == PRESET_BASIC || preset == PRESET_MOBILE);

        if (useTgWs) {
            int clientPort = findAvailablePort(DEFAULT_PORT);
            if (clientPort <= 0) {
                FileLog.e("Aether TG-WS: no free local port available");
                return;
            }
            int internalPort = 0;
            if (ensureNativeLoaded()) {
                int candidate = findAvailablePort(clientPort + 1);
                if (candidate > 0) {
                    if (startNativeByedpi(candidate, TGWS_BYEDPI_TLS_ARGS)) {
                        internalPort = candidate;
                    }
                }
            }
            byedpiInternalPort = internalPort;
            int wsMode = (preset == PRESET_MOBILE)
                    ? AetherTgWsProxy.MODE_WS_BYEDPI
                    : AetherTgWsProxy.MODE_WS_AUTO;
            if (tgWsProxy.start(clientPort, wsMode, internalPort)) {
                activePort = clientPort;
                activateTelegramProxy(clientPort);
            } else {
                FileLog.e("Aether TG-WS: failed to start local bridge on 127.0.0.1:" + clientPort);
                stopNativeOnly();
                activePort = 0;
                byedpiInternalPort = 0;
            }
            return;
        }

        if (!ensureNativeLoaded()) {
            return;
        }
        int port = findAvailablePort(DEFAULT_PORT);
        if (port <= 0) {
            FileLog.e("Aether ByeDPI: no free local port available");
            return;
        }

        String rawArgs = getArgsForPreset(preset, SentaConfig.dpiBypassCustomArgs);
        if (startNativeByedpi(port, rawArgs)) {
            activePort = port;
            byedpiInternalPort = port;
            activateTelegramProxy(port);
        } else {
            FileLog.e("Aether ByeDPI: local proxy failed to bind on 127.0.0.1:" + port);
            stopNativeOnly();
            activePort = 0;
            byedpiInternalPort = 0;
        }
    }

    private boolean startNativeByedpi(int port, String rawArgs) {
        String[] argv = buildArgv(port, rawArgs);
        Thread worker = new Thread(() -> {
            try {
                int code = nativeStart(argv);
                if (code != 0) {
                    FileLog.e("Aether ByeDPI exited with code " + code);
                }
            } catch (Throwable t) {
                FileLog.e(t);
            }
        }, "aether-byedpi");
        worker.setDaemon(true);
        proxyThread = worker;
        worker.start();

        if (waitForSocketReady(port, worker, 1500)) {
            return true;
        }
        stopNativeOnly();
        return false;
    }

    private void stopInternal(boolean disableProxy) {
        tgWsProxy.stop();
        stopNativeOnly();
        if (disableProxy) {
            disableTelegramProxyIfLocal();
        }
        activePort = 0;
        byedpiInternalPort = 0;
    }

    private void stopNativeOnly() {
        if (nativeLoaded) {
            try {
                nativeStop();
            } catch (Throwable e) {
                FileLog.e(e);
            }
        }
        Thread worker = proxyThread;
        proxyThread = null;
        if (worker != null && worker.isAlive()) {
            try {
                worker.join(1500);
            } catch (InterruptedException ignored) {
                Thread.currentThread().interrupt();
            }
        }
    }

    private static int findAvailablePort(int preferredPort) {
        if (isPortFree(preferredPort)) {
            return preferredPort;
        }
        for (int p = preferredPort + 1; p <= preferredPort + 50; p++) {
            if (isPortFree(p)) {
                return p;
            }
        }
        try (ServerSocket ss = new ServerSocket(0, 1, InetAddress.getByName(LOCAL_HOST))) {
            ss.setReuseAddress(true);
            return ss.getLocalPort();
        } catch (Throwable e) {
            FileLog.e(e);
            return 0;
        }
    }

    private static boolean isPortFree(int port) {
        try (ServerSocket ss = new ServerSocket()) {
            ss.setReuseAddress(true);
            ss.bind(new InetSocketAddress(LOCAL_HOST, port));
            return true;
        } catch (Throwable ignored) {
            return false;
        }
    }

    private static boolean waitForSocketReady(int port, Thread worker, long timeoutMs) {
        long deadline = System.currentTimeMillis() + timeoutMs;
        while (System.currentTimeMillis() < deadline) {
            if (!worker.isAlive()) {
                return false;
            }
            if (nativeIsRunning()) {
                try (Socket probe = new Socket()) {
                    probe.connect(new InetSocketAddress(LOCAL_HOST, port), 150);
                    return true;
                } catch (Throwable ignored) {
                }
            }
            try {
                Thread.sleep(30);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                return false;
            }
        }
        return nativeIsRunning();
    }

    private static String[] buildArgv(int port, String rawArgs) {
        List<String> out = new ArrayList<>();
        out.add("ciadpi");
        out.add("-i");
        out.add(LOCAL_HOST);
        out.add("-p");
        out.add(String.valueOf(port));

        List<String> tokens = tokenizeArgs(rawArgs);
        for (int i = 0; i < tokens.size(); i++) {
            String tok = tokens.get(i);
            if ("-i".equals(tok) || "--ip".equals(tok) || "-p".equals(tok) || "--port".equals(tok)) {
                i++;
                continue;
            }
            if (tok.startsWith("--ip=") || tok.startsWith("--port=") || tok.startsWith("-i=") || tok.startsWith("-p=")) {
                continue;
            }
            out.add(tok);
        }
        return out.toArray(new String[0]);
    }

    private static List<String> tokenizeArgs(String raw) {
        List<String> tokens = new ArrayList<>();
        if (TextUtils.isEmpty(raw)) {
            return tokens;
        }
        StringBuilder cur = new StringBuilder();
        char quote = 0;
        for (int i = 0; i < raw.length(); i++) {
            char c = raw.charAt(i);
            if (quote != 0) {
                if (c == quote) {
                    quote = 0;
                } else {
                    cur.append(c);
                }
            } else if (c == '"' || c == '\'') {
                quote = c;
            } else if (Character.isWhitespace(c)) {
                if (cur.length() > 0) {
                    tokens.add(cur.toString());
                    cur.setLength(0);
                }
            } else {
                cur.append(c);
            }
        }
        if (cur.length() > 0) {
            tokens.add(cur.toString());
        }
        return tokens;
    }

    private void activateTelegramProxy(int port) {
        AndroidUtilities.runOnUIThread(() -> {
            try {
                SharedConfig.loadProxyList();
                ProxySettings settings = ProxySettings.builder()
                        .setAddress(LOCAL_HOST)
                        .setPort(port)
                        .setUser("")
                        .setPassword("")
                        .setSecret("")
                        .setType(ProxySettings.Type.SOCKS5)
                        .build();

                SharedConfig.ProxyInfo prev = registeredProxy;
                if (prev != null && !settings.equals(prev.settings) && LOCAL_HOST.equals(prev.settings.getAddress())) {
                    SharedConfig.proxyList.remove(prev);
                    SharedConfig.saveProxyList();
                }

                SharedConfig.ProxyInfo info = SharedConfig.addProxy(new SharedConfig.ProxyInfo(settings));
                registeredProxy = info;
                SharedConfig.currentProxy = info;

                SharedPreferences.Editor editor = MessagesController.getGlobalMainSettings().edit();
                info.settings.toSharedPreferences(editor);
                editor.putBoolean("proxy_enabled", true);
                editor.apply();

                ConnectionsManager.setProxySettings(true, info.settings);
                for (int a = 0; a < org.telegram.messenger.UserConfig.MAX_ACCOUNT_COUNT; a++) {
                    if (org.telegram.messenger.UserConfig.getInstance(a).isClientActivated()) {
                        ConnectionsManager.getInstance(a).checkConnection();
                    }
                }
                NotificationCenter.getGlobalInstance().postNotificationName(NotificationCenter.proxySettingsChanged);
            } catch (Throwable e) {
                FileLog.e("Aether ByeDPI failed to activate Telegram proxy", e);
            }
        });
    }

    private void disableTelegramProxyIfLocal() {
        final int portSnapshot = activePort;
        AndroidUtilities.runOnUIThread(() -> {
            try {
                SharedConfig.ProxyInfo cur = SharedConfig.currentProxy;
                boolean isLocal = cur != null
                        && LOCAL_HOST.equals(cur.settings.getAddress())
                        && (cur == registeredProxy || (portSnapshot > 0 && cur.settings.getPort() == portSnapshot) || cur.settings.getPort() == DEFAULT_PORT);
                if (!isLocal) {
                    return;
                }
                SharedPreferences.Editor editor = MessagesController.getGlobalMainSettings().edit();
                editor.putBoolean("proxy_enabled", false);
                editor.apply();

                ConnectionsManager.setProxySettings(false, null);
                NotificationCenter.getGlobalInstance().postNotificationName(NotificationCenter.proxySettingsChanged);
            } catch (Throwable e) {
                FileLog.e("Aether ByeDPI failed to disable Telegram proxy", e);
            }
        });
    }
}
