package org.ladybyte;

/** Host-JVM lifecycle contract; run against the exact generated helper.
 * Actual Surface/Activity callbacks require Android device verification. */
public final class PresentationSnapshotTest {
    private static void check(boolean value) {
        if (!value) throw new AssertionError("Android presentation snapshot");
    }
    private static void mode(PresentationSnapshot snapshot, int code) {
        check((snapshot.read() & 3L) == code);
    }

    public static void main(String[] args) throws InterruptedException {
        InversionSnapshot inversion = new InversionSnapshot();
        check((inversion.read() & 3L) == 0);
        inversion.observe(true,"0"); check((inversion.read() & 3L) == 1);
        long off = inversion.read();
        inversion.observe(true,"0"); check(inversion.read() == off);
        inversion.observe(true,"1"); check((inversion.read() & 3L) == 2);
        long on = inversion.read();
        for (String invalid : new String[]{null,"","2","true"," 1","01"}) {
            inversion.observe(true,invalid); check((inversion.read() & 3L) == 0);
            inversion.observe(true,"1"); check((inversion.read() & 3L) == 2 && inversion.read() != on);
            on = inversion.read();
        }
        inversion.observe(false,"1"); check((inversion.read() & 3L) == 0);
        inversion.observe(true,"1"); check(inversion.read() != on);
        inversion.clear(); check((inversion.read() & 3L) == 0);
        PresentationSnapshot snapshot = new PresentationSnapshot();
        mode(snapshot, PresentationSnapshot.UNKNOWN);
        snapshot.observe(true,true,true,true,true,true,false);
        mode(snapshot, PresentationSnapshot.STANDALONE);
        long standalone = snapshot.read();
        snapshot.observe(true,true,true,true,true,true,false);
        check(snapshot.read() == standalone);
        // Every missing live fact clears even if all other facts remain.
        for(int unavailable=0;unavailable<6;++unavailable) {
            boolean[] facts = {true,true,true,true,true,true};
            facts[unavailable] = false;
            snapshot.observe(facts[0],facts[1],facts[2],facts[3],facts[4],facts[5],false);
            mode(snapshot, PresentationSnapshot.UNKNOWN);
            long lost = snapshot.read();
            snapshot.observe(true,true,true,true,true,true,false);
            mode(snapshot, PresentationSnapshot.STANDALONE);
            check(snapshot.read() != lost && snapshot.read() != standalone);
            standalone = snapshot.read();
        }
        snapshot.observe(true,true,true,true,true,true,true);
        mode(snapshot, PresentationSnapshot.PICTURE_IN_PICTURE);
        long pip = snapshot.read();
        snapshot.clear();
        mode(snapshot, PresentationSnapshot.UNKNOWN);
        snapshot.observe(true,true,true,true,true,true,true);
        check(snapshot.read() != pip);
        snapshot.observe(true,true,true,true,true,true,false);
        mode(snapshot, PresentationSnapshot.STANDALONE);
        // The native-reader equivalent observes the exact immutable
        // scalar without invoking any Android UI APIs.
        long expected = snapshot.read();
        Thread reader = new Thread(() -> check(snapshot.read() == expected));
        // Propagate any failed read back to the test process.
        final Throwable[] error = {null};
        reader.setUncaughtExceptionHandler((thread, failure) -> error[0] = failure);
        reader.start();
        reader.join();
        check(error[0] == null);
        snapshot.clear();
        mode(snapshot, PresentationSnapshot.UNKNOWN);
        mode(new PresentationSnapshot(), PresentationSnapshot.UNKNOWN);
    }
}
