package org.ladybyte;

/** UI-thread writer, native-render-thread reader. No View/Activity calls on the
 * reader. The generation changes when presentation is cleared or restored, so
 * a surface replacement cannot masquerade as an unchanged observation. */
final class PresentationSnapshot {
    static final int UNKNOWN = 0;
    static final int STANDALONE = 1;
    static final int PICTURE_IN_PICTURE = 2;
    private static final long MODE_MASK = 3L;
    private volatile long value;

    void clear() {
        publish(UNKNOWN);
    }

    void observe(boolean started, boolean currentSurface, boolean ready,
                 boolean attached, boolean shown, boolean valid, boolean pip) {
        publish(started && currentSurface && ready && attached && shown && valid
                ? (pip ? PICTURE_IN_PICTURE : STANDALONE) : UNKNOWN);
    }

    private void publish(int mode) {
        long previous = value;
        if ((previous & MODE_MASK) != mode)
            value = ((previous & ~MODE_MASK) + MODE_MASK + 1L) | mode;
    }

    long read() { return value; }
}

/** Independent full-inversion snapshot; only a verified primary, live
 * presentation is eligible. Strict values: absent or malformed is unknown. */
final class InversionSnapshot {
    private volatile long value;
    void observe(boolean associated, String setting) {
        publish(!associated ? 0 : "0".equals(setting) ? 1 : "1".equals(setting) ? 2 : 0);
    }
    void clear() { publish(0); }
    private void publish(int mode) {
        long previous = value;
        if ((previous & 3L) != mode)
            value = ((previous & ~3L) + 4L) | mode;
    }
    long read() { return value; }
}
