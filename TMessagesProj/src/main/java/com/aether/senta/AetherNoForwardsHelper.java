/*
 * This file is part of Aether, a Telegram Android fork.
 */
package com.aether.senta;

import org.telegram.messenger.MessageObject;
import org.telegram.tgnet.TLRPC;

public final class AetherNoForwardsHelper {

    private AetherNoForwardsHelper() {
    }

    public static boolean isBypassEnabled() {
        SentaConfig.ensureLoaded();
        return SentaConfig.bypassNoForwards;
    }

    public static boolean isMessageNoForwards(TLRPC.Message message) {
        return message != null && message.noforwards && !isBypassEnabled();
    }

    public static boolean isMessageNoForwards(MessageObject messageObject) {
        return messageObject != null && isMessageNoForwards(messageObject.messageOwner);
    }
}
