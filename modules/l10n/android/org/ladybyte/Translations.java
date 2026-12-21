package org.ladybyte;

import android.content.Context;
import android.content.res.Configuration;
import android.content.res.Resources;
import java.nio.charset.StandardCharsets;
import java.util.Locale;

public final class Translations {
    private final Context app;

    public Translations(Context context) {
        app = context.getApplicationContext();
    }

    // Call after loading the native library. Pass null to disconnect.
    public static native void connect(Translations provider);

    private byte[] lookup(String tag, String key) {
        Configuration config = new Configuration(app.getResources().getConfiguration());
        config.setLocale(Locale.forLanguageTag(tag));
        Resources resources = app.createConfigurationContext(config).getResources();
        int id = resources.getIdentifier(key, "string", app.getPackageName());
        return id == 0 ? null : resources.getString(id).getBytes(StandardCharsets.UTF_8);
    }
}
