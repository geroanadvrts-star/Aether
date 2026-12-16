/*
 * This file is part of Aether, a Telegram Android fork.
 * Local SOCKS5 -> Telegram WebSocket (wss://kws{1..5}.web.telegram.org/apiws) bridge
 * with automatic ByeDPI TLS fallback for strict ISP DPI (e.g. Rostelecom TSPU).
 */
package com.aether.senta;

import android.util.Base64;

import org.telegram.messenger.FileLog;

import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.EOFException;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicBoolean;

import javax.net.ssl.SSLSocket;
import javax.net.ssl.SSLSocketFactory;

public final class AetherTgWsProxy {

    public static final int MODE_WS_AUTO = 0;      // Direct WSS first, auto-fallback to WSS over ByeDPI TLS
    public static final int MODE_WS_BYEDPI = 1;    // Force WSS over local ByeDPI TLS (--tlsrec 1+s)

    private static final int CONNECT_TIMEOUT_MS = 3500;
    private static final int WS_READ_BUF = 32 * 1024;
    private static final SecureRandom RANDOM = new SecureRandom();

    private final AtomicBoolean running = new AtomicBoolean(false);
    private final ExecutorService workers = Executors.newCachedThreadPool(r -> {
        Thread t = new Thread(r, "aether-tgws-io");
        t.setDaemon(true);
        return t;
    });

    private volatile ServerSocket serverSocket;
    private volatile Thread acceptThread;
    private volatile int listenPort = 0;
    private volatile int mode = MODE_WS_AUTO;
    private volatile int upstreamByedpiPort = 0;
    private volatile boolean preferByedpiTls = false;

    public boolean start(int port, int wsMode, int byedpiPort) {
        stop();
        this.mode = wsMode;
        this.upstreamByedpiPort = byedpiPort;
        this.preferByedpiTls = (wsMode == MODE_WS_BYEDPI);
        try {
            ServerSocket ss = new ServerSocket();
            ss.setReuseAddress(true);
            ss.bind(new InetSocketAddress(LocalDpiProxyManager.LOCAL_HOST, port), 128);
            this.serverSocket = ss;
            this.listenPort = ss.getLocalPort();
            this.running.set(true);

            Thread t = new Thread(() -> acceptLoop(ss), "aether-tgws-accept");
            t.setDaemon(true);
            this.acceptThread = t;
            t.start();
            return true;
        } catch (Throwable e) {
            FileLog.e("AetherTgWsProxy failed to bind on port " + port, e);
            stop();
            return false;
        }
    }

    public void stop() {
        running.set(false);
        listenPort = 0;
        ServerSocket ss = serverSocket;
        serverSocket = null;
        if (ss != null) {
            try {
                ss.close();
            } catch (Throwable ignored) {
            }
        }
        Thread t = acceptThread;
        acceptThread = null;
        if (t != null && t.isAlive()) {
            t.interrupt();
        }
    }

    public boolean isRunning() {
        return running.get() && listenPort > 0 && serverSocket != null && !serverSocket.isClosed();
    }

    public int getPort() {
        return listenPort;
    }

    private void acceptLoop(ServerSocket ss) {
        while (running.get() && !ss.isClosed()) {
            try {
                Socket client = ss.accept();
                client.setTcpNoDelay(true);
                workers.execute(() -> handleClient(client));
            } catch (Throwable e) {
                if (running.get()) {
                    FileLog.e("AetherTgWsProxy accept error", e);
                }
                break;
            }
        }
    }

    private void handleClient(Socket client) {
        try {
            InputStream cin = client.getInputStream();
            OutputStream cout = client.getOutputStream();

            // 1. SOCKS5 greeting
            int ver = cin.read();
            if (ver != 0x05) {
                return;
            }
            int nMethods = cin.read();
            if (nMethods <= 0) {
                return;
            }
            byte[] methods = new byte[nMethods];
            readFully(cin, methods, 0, nMethods);
            boolean supportsNoAuth = false;
            for (byte m : methods) {
                if (m == 0x00) {
                    supportsNoAuth = true;
                    break;
                }
            }
            if (!supportsNoAuth) {
                cout.write(new byte[]{0x05, (byte) 0xFF});
                cout.flush();
                return;
            }
            cout.write(new byte[]{0x05, 0x00});
            cout.flush();

            // 2. SOCKS5 CONNECT request
            byte[] reqHead = new byte[4];
            readFully(cin, reqHead, 0, 4);
            if (reqHead[0] != 0x05 || reqHead[1] != 0x01) {
                sendSocks5Reply(cout, 0x07);
                return;
            }
            int atyp = reqHead[3] & 0xFF;
            String dstHost;
            byte[] rawIp = null;
            if (atyp == 0x01) {
                rawIp = new byte[4];
                readFully(cin, rawIp, 0, 4);
                dstHost = (rawIp[0] & 0xFF) + "." + (rawIp[1] & 0xFF) + "." + (rawIp[2] & 0xFF) + "." + (rawIp[3] & 0xFF);
            } else if (atyp == 0x04) {
                rawIp = new byte[16];
                readFully(cin, rawIp, 0, 16);
                dstHost = InetAddress.getByAddress(rawIp).getHostAddress();
            } else if (atyp == 0x03) {
                int domLen = cin.read();
                if (domLen <= 0) {
                    sendSocks5Reply(cout, 0x01);
                    return;
                }
                byte[] dom = new byte[domLen];
                readFully(cin, dom, 0, domLen);
                dstHost = new String(dom, StandardCharsets.UTF_8);
            } else {
                sendSocks5Reply(cout, 0x08);
                return;
            }
            byte[] portBytes = new byte[2];
            readFully(cin, portBytes, 0, 2);
            int dstPort = ((portBytes[0] & 0xFF) << 8) | (portBytes[1] & 0xFF);

            int dc = resolveTelegramDc(rawIp, dstHost);
            if (dc > 0) {
                Socket wsSocket = openTelegramWebSocket(dc);
                if (wsSocket != null) {
                    try {
                        sendSocks5Reply(cout, 0x00);
                        bridgeSocksToWebSocket(client, cin, cout, wsSocket);
                        return;
                    } finally {
                        closeQuietly(wsSocket);
                    }
                }
            }

            // Fallback: forward raw TCP through local ByeDPI (or direct)
            Socket upstream = openRawFallbackSocket(dstHost, dstPort);
            if (upstream == null) {
                sendSocks5Reply(cout, 0x05);
                return;
            }
            try {
                sendSocks5Reply(cout, 0x00);
                bridgeRawTcp(client, cin, cout, upstream);
            } finally {
                closeQuietly(upstream);
            }
        } catch (Throwable ignored) {
        } finally {
            closeQuietly(client);
        }
    }

    private Socket openTelegramWebSocket(int dc) {
        String host = "kws" + dc + ".web.telegram.org";
        boolean tryByedpiFirst = (mode == MODE_WS_BYEDPI) || preferByedpiTls;

        if (tryByedpiFirst && upstreamByedpiPort > 0) {
            Socket s = connectWss(host, true);
            if (s != null) {
                return s;
            }
            // Fallback to direct WSS if ByeDPI tunnel failed
            s = connectWss(host, false);
            if (s != null) {
                if (mode == MODE_WS_AUTO) {
                    preferByedpiTls = false;
                }
                return s;
            }
            return null;
        }

        // Direct WSS first
        Socket s = connectWss(host, false);
        if (s != null) {
            return s;
        }
        // Auto-fallback to WSS over local ByeDPI TLS (handles SNI blocking on web.telegram.org!)
        if (upstreamByedpiPort > 0) {
            s = connectWss(host, true);
            if (s != null) {
                if (mode == MODE_WS_AUTO) {
                    preferByedpiTls = true;
                }
                return s;
            }
        }
        return null;
    }

    private Socket connectWss(String host, boolean viaByedpi) {
        Socket base = null;
        SSLSocket ssl = null;
        try {
            if (viaByedpi && upstreamByedpiPort > 0) {
                base = connectViaLocalSocks5(LocalDpiProxyManager.LOCAL_HOST, upstreamByedpiPort, host, 443);
            } else {
                base = new Socket();
                base.setTcpNoDelay(true);
                base.connect(new InetSocketAddress(host, 443), CONNECT_TIMEOUT_MS);
            }
            base.setSoTimeout(CONNECT_TIMEOUT_MS);

            SSLSocketFactory factory = (SSLSocketFactory) SSLSocketFactory.getDefault();
            ssl = (SSLSocket) factory.createSocket(base, host, 443, true);
            ssl.setTcpNoDelay(true);
            ssl.setSoTimeout(CONNECT_TIMEOUT_MS);
            ssl.startHandshake();

            byte[] nonce = new byte[16];
            RANDOM.nextBytes(nonce);
            String wsKey = Base64.encodeToString(nonce, Base64.NO_WRAP);

            String upgradeReq =
                    "GET /apiws HTTP/1.1\r\n" +
                    "Host: " + host + "\r\n" +
                    "Upgrade: websocket\r\n" +
                    "Connection: Upgrade\r\n" +
                    "Sec-WebSocket-Key: " + wsKey + "\r\n" +
                    "Sec-WebSocket-Version: 13\r\n" +
                    "Sec-WebSocket-Protocol: binary\r\n" +
                    "Origin: https://web.telegram.org\r\n" +
                    "User-Agent: Mozilla/5.0 (Linux; Android 14) AppleWebKit/537.36 Chrome/126.0.0.0 Mobile Safari/537.36\r\n\r\n";

            OutputStream out = ssl.getOutputStream();
            out.write(upgradeReq.getBytes(StandardCharsets.US_ASCII));
            out.flush();

            String responseHeader = readHttpHeader(ssl.getInputStream());
            if (responseHeader == null || !responseHeader.contains(" 101 ")) {
                closeQuietly(ssl);
                return null;
            }

            ssl.setSoTimeout(0);
            return ssl;
        } catch (Throwable e) {
            closeQuietly(ssl);
            closeQuietly(base);
            return null;
        }
    }

    private static Socket connectViaLocalSocks5(String proxyHost, int proxyPort, String dstHost, int dstPort) throws IOException {
        Socket s = new Socket();
        s.setTcpNoDelay(true);
        s.connect(new InetSocketAddress(proxyHost, proxyPort), CONNECT_TIMEOUT_MS);
        s.setSoTimeout(CONNECT_TIMEOUT_MS);
        InputStream in = s.getInputStream();
        OutputStream out = s.getOutputStream();

        out.write(new byte[]{0x05, 0x01, 0x00});
        out.flush();
        byte[] authResp = new byte[2];
        readFully(in, authResp, 0, 2);
        if (authResp[0] != 0x05 || authResp[1] != 0x00) {
            s.close();
            throw new IOException("ByeDPI SOCKS5 auth failed");
        }

        byte[] hostBytes = dstHost.getBytes(StandardCharsets.UTF_8);
        ByteArrayOutputStream req = new ByteArrayOutputStream(7 + hostBytes.length);
        req.write(0x05);
        req.write(0x01);
        req.write(0x00);
        req.write(0x03);
        req.write(hostBytes.length & 0xFF);
        req.write(hostBytes);
        req.write((dstPort >> 8) & 0xFF);
        req.write(dstPort & 0xFF);
        out.write(req.toByteArray());
        out.flush();

        byte[] rep = new byte[4];
        readFully(in, rep, 0, 4);
        if (rep[0] != 0x05 || rep[1] != 0x00) {
            s.close();
            throw new IOException("ByeDPI SOCKS5 connect failed: " + rep[1]);
        }
        int atyp = rep[3] & 0xFF;
        int skipLen;
        if (atyp == 0x01) {
            skipLen = 4 + 2;
        } else if (atyp == 0x04) {
            skipLen = 16 + 2;
        } else if (atyp == 0x03) {
            int l = in.read();
            if (l < 0) throw new EOFException();
            skipLen = l + 2;
        } else {
            throw new IOException("Unknown SOCKS5 atyp: " + atyp);
        }
        byte[] discard = new byte[skipLen];
        readFully(in, discard, 0, skipLen);
        return s;
    }

    private Socket openRawFallbackSocket(String dstHost, int dstPort) {
        if (upstreamByedpiPort > 0) {
            try {
                Socket s = connectViaLocalSocks5(LocalDpiProxyManager.LOCAL_HOST, upstreamByedpiPort, dstHost, dstPort);
                s.setSoTimeout(0);
                return s;
            } catch (Throwable ignored) {
            }
        }
        try {
            Socket s = new Socket();
            s.setTcpNoDelay(true);
            s.connect(new InetSocketAddress(dstHost, dstPort), CONNECT_TIMEOUT_MS);
            return s;
        } catch (Throwable ignored) {
            return null;
        }
    }

    private void bridgeSocksToWebSocket(Socket client, InputStream cin, OutputStream cout, Socket ws) throws IOException {
        final InputStream wsin = new BufferedInputStream(ws.getInputStream(), WS_READ_BUF);
        final OutputStream wsout = ws.getOutputStream();
        final Object wsWriteLock = new Object();

        Thread wsToClient = new Thread(() -> {
            try {
                while (running.get() && !client.isClosed() && !ws.isClosed()) {
                    int b0 = wsin.read();
                    if (b0 < 0) break;
                    int b1 = wsin.read();
                    if (b1 < 0) break;

                    int opcode = b0 & 0x0F;
                    boolean masked = (b1 & 0x80) != 0;
                    long payloadLen = b1 & 0x7F;
                    if (payloadLen == 126) {
                        int hi = wsin.read();
                        int lo = wsin.read();
                        if (hi < 0 || lo < 0) break;
                        payloadLen = ((hi & 0xFF) << 8) | (lo & 0xFF);
                    } else if (payloadLen == 127) {
                        byte[] ext = new byte[8];
                        readFully(wsin, ext, 0, 8);
                        payloadLen = 0;
                        for (int i = 0; i < 8; i++) {
                            payloadLen = (payloadLen << 8) | (ext[i] & 0xFFL);
                        }
                    }
                    if (payloadLen < 0 || payloadLen > 16 * 1024 * 1024) {
                        break;
                    }

                    byte[] maskKey = null;
                    if (masked) {
                        maskKey = new byte[4];
                        readFully(wsin, maskKey, 0, 4);
                    }

                    byte[] payload = new byte[(int) payloadLen];
                    if (payloadLen > 0) {
                        readFully(wsin, payload, 0, (int) payloadLen);
                        if (maskKey != null) {
                            for (int i = 0; i < payload.length; i++) {
                                payload[i] ^= maskKey[i & 3];
                            }
                        }
                    }

                    if (opcode == 0x02 || opcode == 0x00 || opcode == 0x01) {
                        if (payload.length > 0) {
                            cout.write(payload);
                            cout.flush();
                        }
                    } else if (opcode == 0x09) {
                        // Ping -> reply with Pong
                        synchronized (wsWriteLock) {
                            writeWsFrame(wsout, 0x0A, payload, 0, payload.length);
                        }
                    } else if (opcode == 0x08) {
                        // Close frame
                        break;
                    }
                }
            } catch (Throwable ignored) {
            } finally {
                closeQuietly(client);
                closeQuietly(ws);
            }
        }, "aether-tgws-rx");
        wsToClient.setDaemon(true);
        wsToClient.start();

        try {
            byte[] buf = new byte[WS_READ_BUF];
            int n;
            while (running.get() && (n = cin.read(buf)) > 0) {
                synchronized (wsWriteLock) {
                    writeWsFrame(wsout, 0x02, buf, 0, n);
                }
            }
        } catch (Throwable ignored) {
        } finally {
            closeQuietly(ws);
            closeQuietly(client);
        }
    }

    private void bridgeRawTcp(Socket client, InputStream cin, OutputStream cout, Socket upstream) throws IOException {
        InputStream uin = upstream.getInputStream();
        OutputStream uout = upstream.getOutputStream();

        Thread rx = new Thread(() -> {
            try {
                byte[] buf = new byte[WS_READ_BUF];
                int n;
                while ((n = uin.read(buf)) > 0) {
                    cout.write(buf, 0, n);
                    cout.flush();
                }
            } catch (Throwable ignored) {
            } finally {
                closeQuietly(client);
                closeQuietly(upstream);
            }
        }, "aether-raw-rx");
        rx.setDaemon(true);
        rx.start();

        byte[] buf = new byte[WS_READ_BUF];
        int n;
        while ((n = cin.read(buf)) > 0) {
            uout.write(buf, 0, n);
            uout.flush();
        }
    }

    private static void writeWsFrame(OutputStream out, int opcode, byte[] data, int off, int len) throws IOException {
        byte[] mask = new byte[4];
        RANDOM.nextBytes(mask);

        int headerLen = 2 + (len >= 65536 ? 8 : (len >= 126 ? 2 : 0)) + 4;
        byte[] frame = new byte[headerLen + len];
        int p = 0;
        frame[p++] = (byte) (0x80 | (opcode & 0x0F));
        if (len < 126) {
            frame[p++] = (byte) (0x80 | len);
        } else if (len < 65536) {
            frame[p++] = (byte) (0x80 | 126);
            frame[p++] = (byte) ((len >> 8) & 0xFF);
            frame[p++] = (byte) (len & 0xFF);
        } else {
            frame[p++] = (byte) (0x80 | 127);
            long l = len;
            for (int i = 7; i >= 0; i--) {
                frame[p++] = (byte) ((l >>> (i * 8)) & 0xFF);
            }
        }
        frame[p++] = mask[0];
        frame[p++] = mask[1];
        frame[p++] = mask[2];
        frame[p++] = mask[3];
        for (int i = 0; i < len; i++) {
            frame[p++] = (byte) (data[off + i] ^ mask[i & 3]);
        }
        out.write(frame, 0, p);
        out.flush();
    }

    private static String readHttpHeader(InputStream in) throws IOException {
        ByteArrayOutputStream baos = new ByteArrayOutputStream(256);
        int state = 0;
        while (baos.size() < 8192) {
            int b = in.read();
            if (b < 0) return null;
            baos.write(b);
            if (state == 0 && b == '\r') state = 1;
            else if (state == 1 && b == '\n') state = 2;
            else if (state == 2 && b == '\r') state = 3;
            else if (state == 3 && b == '\n') break;
            else state = (b == '\r') ? 1 : 0;
        }
        return new String(baos.toByteArray(), StandardCharsets.US_ASCII);
    }

    private static void sendSocks5Reply(OutputStream out, int repCode) throws IOException {
        out.write(new byte[]{0x05, (byte) repCode, 0x00, 0x01, 0, 0, 0, 0, 0, 0});
        out.flush();
    }

    private static void readFully(InputStream in, byte[] buf, int off, int len) throws IOException {
        int got = 0;
        while (got < len) {
            int r = in.read(buf, off + got, len - got);
            if (r < 0) {
                throw new EOFException();
            }
            got += r;
        }
    }

    private static void closeQuietly(Socket s) {
        if (s != null) {
            try {
                s.close();
            } catch (Throwable ignored) {
            }
        }
    }

    /**
     * Maps official Telegram DC IPv4/IPv6 addresses to DC 1..5 for wss://kws{dc}.web.telegram.org/apiws.
     * Returns 0 if the destination is not a known Telegram DC.
     */
    static int resolveTelegramDc(byte[] rawIp, String host) {
        if (rawIp != null && rawIp.length == 4) {
            int a = rawIp[0] & 0xFF;
            int b = rawIp[1] & 0xFF;
            int c = rawIp[2] & 0xFF;
            int d = rawIp[3] & 0xFF;
            if (a == 149 && b == 154) {
                if (c == 175) {
                    return (d >= 90 && d <= 140) ? 3 : 1;
                }
                if (c == 167) {
                    if (d >= 80 && d <= 120) return 4;
                    if (d >= 200) return 4;
                    return 2;
                }
                if (c >= 164 && c <= 166) {
                    return 2;
                }
                if (c >= 168 && c <= 171) {
                    return (c == 171) ? 5 : 4;
                }
                if (c >= 172 && c <= 174) {
                    return 3;
                }
            } else if (a == 91 && b == 108) {
                if (c == 56) return 5;
                if (c == 4 || c == 5) return 4;
                if (c == 8 || c == 12 || c == 16 || c == 20) return 2;
                return 2;
            } else if (a == 95 && b == 161 && c == 76) {
                return 2;
            }
            return 0;
        }
        if (host != null) {
            String low = host.toLowerCase(Locale.US);
            if (low.startsWith("2001:b28:f23d:f001:")) return 1;
            if (low.startsWith("2001:67c:4e8:f002:")) return 2;
            if (low.startsWith("2001:b28:f23d:f003:")) return 3;
            if (low.startsWith("2001:67c:4e8:f004:")) return 4;
            if (low.startsWith("2001:b28:f23f:f005:")) return 5;
            if (low.startsWith("2001:b28:f23c:")) return 2;
        }
        return 0;
    }
}
