/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Context;
import android.media.MediaScannerConnection;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.provider.MediaStore;
import android.text.TextUtils;

import org.telegram.messenger.AndroidUtilities;
import org.telegram.messenger.ApplicationLoader;
import org.telegram.messenger.FileLoader;
import org.telegram.messenger.FileLog;
import org.telegram.messenger.MessageObject;
import org.telegram.messenger.Utilities;
import org.telegram.messenger.secretmedia.EncryptedFileInputStream;
import org.telegram.tgnet.TLRPC;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Collections;
import java.util.Date;
import java.util.HashSet;
import java.util.Locale;
import java.util.Set;

public final class AetherDisappearingMediaHelper {
    private static final String SUBDIR = "Aether/Disappearing";
    private static final Set<String> SAVED_KEYS = Collections.synchronizedSet(new HashSet<>());

    private AetherDisappearingMediaHelper() {
    }

    public static boolean isEnabled() {
        SentaConfig.ensureLoaded();
        return SentaConfig.saveDisappearingMedia;
    }

    public static boolean shouldDisableFlagSecure() {
        SentaConfig.ensureLoaded();
        return SentaConfig.saveDisappearingMedia || SentaConfig.bypassNoForwards;
    }

    public static boolean isDisappearingMedia(MessageObject messageObject) {
        if (messageObject == null || messageObject.messageOwner == null) {
            return false;
        }
        if (messageObject.isSecretMedia()) {
            return true;
        }
        if (messageObject.messageOwner.ttl > 0) {
            return true;
        }
        return messageObject.messageOwner.media != null
                && messageObject.messageOwner.media.ttl_seconds > 0;
    }

    public static void saveIfNeeded(int currentAccount, MessageObject messageObject) {
        if (!isEnabled() || !isDisappearingMedia(messageObject)) {
            return;
        }
        final long dialogId = messageObject.getDialogId();
        final int msgId = messageObject.getId();
        final String key = currentAccount + ":" + dialogId + ":" + msgId;
        synchronized (SAVED_KEYS) {
            if (SAVED_KEYS.contains(key)) {
                return;
            }
            if (SAVED_KEYS.size() > 500) {
                SAVED_KEYS.clear();
            }
            SAVED_KEYS.add(key);
        }

        final SourceInfo info = resolveSource(currentAccount, messageObject);
        if (info == null || info.file == null) {
            SAVED_KEYS.remove(key);
            return;
        }

        Utilities.globalQueue.postRunnable(() -> {
            try {
                File target = info.file;
                if (!target.exists() || target.length() <= 0) {
                    File enc = new File(target.getAbsolutePath() + ".enc");
                    if (enc.exists() && enc.length() > 0) {
                        target = enc;
                    } else {
                        SAVED_KEYS.remove(key);
                        return;
                    }
                }
                boolean ok = copyToGallery(target, dialogId, msgId, info.isVideo, info.mimeType, info.extension);
                if (!ok) {
                    SAVED_KEYS.remove(key);
                }
            } catch (Throwable e) {
                SAVED_KEYS.remove(key);
                FileLog.e("AetherDisappearingMediaHelper: failed to save disappearing media", e);
            }
        });
    }

    private static final class SourceInfo {
        final File file;
        final boolean isVideo;
        final String mimeType;
        final String extension;

        SourceInfo(File file, boolean isVideo, String mimeType, String extension) {
            this.file = file;
            this.isVideo = isVideo;
            this.mimeType = mimeType;
            this.extension = extension;
        }
    }

    private static SourceInfo resolveSource(int currentAccount, MessageObject messageObject) {
        try {
            FileLoader loader = FileLoader.getInstance(currentAccount);
            TLRPC.Document document = messageObject.getDocument();
            if (document != null) {
                File file = null;
                if (!TextUtils.isEmpty(messageObject.messageOwner.attachPath)) {
                    File attach = new File(messageObject.messageOwner.attachPath);
                    if (attach.exists() && attach.length() > 0) {
                        file = attach;
                    }
                }
                if (file == null) {
                    if (messageObject.isLivePhoto()) {
                        file = loader.getPathToAttach(document, null, true);
                    } else {
                        file = loader.getPathToMessage(messageObject.messageOwner);
                        if (file == null || (!file.exists() && !new File(file.getAbsolutePath() + ".enc").exists())) {
                            file = loader.getPathToAttach(document, true);
                        }
                    }
                }
                file = preferEncryptedIfPresent(file);
                if (file == null) {
                    return null;
                }
                String mime = !TextUtils.isEmpty(document.mime_type) ? document.mime_type : "video/mp4";
                boolean isVideo = mime.startsWith("video/") || messageObject.isVideo() || messageObject.isLivePhoto();
                String ext = guessExtension(file.getName(), mime, isVideo);
                return new SourceInfo(file, isVideo, mime, ext);
            }

            if (messageObject.photoThumbs != null && !messageObject.photoThumbs.isEmpty()) {
                TLRPC.PhotoSize sizeFull = FileLoader.getClosestPhotoSizeWithSize(
                        messageObject.photoThumbs,
                        AndroidUtilities.getPhotoSize());
                File file = null;
                if (sizeFull != null) {
                    file = loader.getPathToAttach(sizeFull, true);
                }
                if (file == null || (!file.exists() && !new File(file.getAbsolutePath() + ".enc").exists())) {
                    file = loader.getPathToMessage(messageObject.messageOwner);
                }
                file = preferEncryptedIfPresent(file);
                if (file == null) {
                    return null;
                }
                String ext = guessExtension(file.getName(), "image/jpeg", false);
                String mime = "png".equals(ext) ? "image/png" : ("webp".equals(ext) ? "image/webp" : "image/jpeg");
                return new SourceInfo(file, false, mime, ext);
            }
        } catch (Throwable e) {
            FileLog.e(e);
        }
        return null;
    }

    private static File preferEncryptedIfPresent(File file) {
        if (file == null) {
            return null;
        }
        if (file.exists() && file.length() > 0) {
            return file;
        }
        File enc = new File(file.getAbsolutePath() + ".enc");
        if (enc.exists() && enc.length() > 0) {
            return enc;
        }
        return file;
    }

    private static String guessExtension(String fileName, String mime, boolean isVideo) {
        if (fileName != null) {
            String clean = fileName.endsWith(".enc")
                    ? fileName.substring(0, fileName.length() - 4)
                    : fileName;
            int dot = clean.lastIndexOf('.');
            if (dot > 0 && dot < clean.length() - 1) {
                String ext = clean.substring(dot + 1).toLowerCase(Locale.US);
                if (ext.length() <= 5 && ext.matches("[a-z0-9]+")) {
                    return ext;
                }
            }
        }
        if (mime != null) {
            if (mime.contains("mp4")) return "mp4";
            if (mime.contains("webm")) return "webm";
            if (mime.contains("gif")) return "gif";
            if (mime.contains("png")) return "png";
            if (mime.contains("webp")) return "webp";
        }
        return isVideo ? "mp4" : "jpg";
    }

    private static InputStream openDecryptedStream(File source) throws Exception {
        if (source.getName().endsWith(".enc")) {
            File keyFile = new File(FileLoader.getInternalCacheDir(), source.getName() + ".key");
            if (keyFile.exists()) {
                return new EncryptedFileInputStream(source, keyFile);
            }
        }
        return new FileInputStream(source);
    }

    private static boolean copyToGallery(
            File source,
            long dialogId,
            int msgId,
            boolean isVideo,
            String mimeType,
            String extension) throws Exception {
        Context context = ApplicationLoader.applicationContext;
        if (context == null) {
            return false;
        }
        String stamp = new SimpleDateFormat("yyyyMMdd_HHmmss", Locale.US).format(new Date());
        String displayName = "aether_ttl_" + Math.abs(dialogId) + "_" + msgId + "_" + stamp + "." + extension;

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            return copyViaMediaStore(context, source, displayName, isVideo, mimeType);
        }
        return copyViaLegacyDir(context, source, displayName, mimeType);
    }

    private static boolean copyViaMediaStore(
            Context context,
            File source,
            String displayName,
            boolean isVideo,
            String mimeType) throws Exception {
        ContentResolver resolver = context.getContentResolver();
        Uri collection = isVideo
                ? MediaStore.Video.Media.EXTERNAL_CONTENT_URI
                : MediaStore.Images.Media.EXTERNAL_CONTENT_URI;
        String relPath = Environment.DIRECTORY_PICTURES + "/" + SUBDIR;

        Uri itemUri = null;
        try {
            itemUri = insertPendingMediaStoreRow(resolver, collection, displayName, mimeType, relPath);
        } catch (IllegalArgumentException e) {
            if (isVideo) {
                // Some Android 10+ MediaProvider builds restrict Video collection to Movies/DCIM
                String fallbackRel = Environment.DIRECTORY_MOVIES + "/" + SUBDIR;
                itemUri = insertPendingMediaStoreRow(resolver, collection, displayName, mimeType, fallbackRel);
            } else {
                throw e;
            }
        }

        if (itemUri == null) {
            return false;
        }

        try (InputStream in = openDecryptedStream(source);
             OutputStream out = resolver.openOutputStream(itemUri)) {
            if (out == null) {
                resolver.delete(itemUri, null, null);
                return false;
            }
            copyStream(in, out);
        } catch (Throwable e) {
            try {
                resolver.delete(itemUri, null, null);
            } catch (Throwable ignored) {
            }
            throw e;
        }

        ContentValues done = new ContentValues();
        done.put(MediaStore.MediaColumns.IS_PENDING, 0);
        resolver.update(itemUri, done, null, null);
        return true;
    }

    private static Uri insertPendingMediaStoreRow(
            ContentResolver resolver,
            Uri collection,
            String displayName,
            String mimeType,
            String relativePath) {
        ContentValues values = new ContentValues();
        values.put(MediaStore.MediaColumns.DISPLAY_NAME, displayName);
        values.put(MediaStore.MediaColumns.MIME_TYPE, mimeType);
        values.put(MediaStore.MediaColumns.RELATIVE_PATH, relativePath);
        values.put(MediaStore.MediaColumns.IS_PENDING, 1);
        return resolver.insert(collection, values);
    }

    private static boolean copyViaLegacyDir(
            Context context,
            File source,
            String displayName,
            String mimeType) throws Exception {
        File dir = new File(
                Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_PICTURES),
                SUBDIR);
        if (!dir.exists() && !dir.mkdirs()) {
            File fallbackRoot = context.getExternalFilesDir(Environment.DIRECTORY_PICTURES);
            if (fallbackRoot == null) {
                return false;
            }
            dir = new File(fallbackRoot, SUBDIR);
            if (!dir.exists() && !dir.mkdirs()) {
                return false;
            }
        }
        File dest = new File(dir, displayName);
        try (InputStream in = openDecryptedStream(source);
             OutputStream out = new FileOutputStream(dest)) {
            copyStream(in, out);
        }
        try {
            MediaScannerConnection.scanFile(
                    context,
                    new String[]{dest.getAbsolutePath()},
                    new String[]{mimeType},
                    null);
        } catch (Throwable ignored) {
        }
        return true;
    }

    private static void copyStream(InputStream in, OutputStream out) throws IOException {
        byte[] buf = new byte[16 * 1024];
        int read;
        while ((read = in.read(buf)) != -1) {
            out.write(buf, 0, read);
        }
        out.flush();
    }
}
