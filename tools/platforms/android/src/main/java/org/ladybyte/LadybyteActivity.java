package org.ladybyte;

import android.Manifest;
import android.content.Context;
import android.content.pm.PackageManager;
import android.net.ConnectivityManager;
import android.content.Intent;
import android.content.res.Configuration;
import android.database.Cursor;
import android.database.ContentObserver;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.view.Display;
import android.hardware.display.DisplayManager;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import android.webkit.MimeTypeMap;
import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.nio.charset.StandardCharsets;
import android.graphics.Insets;
import android.os.Build;
import android.view.DisplayCutout;
import android.view.View;
import android.view.ViewGroup;
import android.view.Gravity;
import android.view.KeyEvent;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ImageView;
import android.widget.TextView;
import android.widget.ProgressBar;
import android.view.WindowInsets;
import android.view.Surface;
import android.view.SurfaceHolder;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/** SDL 3.2 reports safe areas on API 30+. Extend its surface for API 28/29
 * without patching the SDL checkout, changing the JNI ABI, or replacing its host. */
public class LadybyteActivity extends SDLActivity {
    private static final int FILE_REQUEST = 0x4c46;
    private int pendingFiles = 0;
    private Runnable unregisterBack;
    private final PresentationSnapshot presentation = new PresentationSnapshot();
    private final InversionSnapshot inversion = new InversionSnapshot();
    private ContentObserver inversionObserver;
    private DisplayManager inversionDisplayManager;
    private DisplayManager.DisplayListener inversionDisplayListener;
    // Mutated only on Android's UI thread. The JNI getter reads the
    // volatile generation/mode snapshot and never touches a View.
    private SafeSurface presentationSurface;
    private boolean presentationStarted;

    public final long getLadybytePresentationSnapshot() {
        return presentation.read();
    }

    public final long getLadybyteInversionSnapshot() {
        return inversion.read();
    }

    /** Read only the app's existing permission and public Data Saver status.
     * No View calls, permission requests, network requests or setting changes
     * on the SDL thread. A background-only UID ban is intentionally ambiguous. */
    public final long getLadybyteReducedDataSnapshot() {
        long before = presentation.read();
        if ((before & 3L) == 0) return 0;
        try {
            if (checkSelfPermission(Manifest.permission.ACCESS_NETWORK_STATE) !=
                    PackageManager.PERMISSION_GRANTED) return 0;
            PackageManager packages = getPackageManager();
            if (packages == null || packages.hasSystemFeature(PackageManager.FEATURE_LEANBACK) ||
                    packages.hasSystemFeature(PackageManager.FEATURE_TELEVISION) ||
                    (getResources().getConfiguration().uiMode & Configuration.UI_MODE_TYPE_MASK) ==
                    Configuration.UI_MODE_TYPE_TELEVISION) return 0;
            ConnectivityManager manager = getSystemService(ConnectivityManager.class);
            if (manager == null) return 0;
            int status = manager.getRestrictBackgroundStatus();
            if (before != presentation.read() ||
                    checkSelfPermission(Manifest.permission.ACCESS_NETWORK_STATE) !=
                    PackageManager.PERMISSION_GRANTED) return 0;
            int code;
            switch (status) {
                case ConnectivityManager.RESTRICT_BACKGROUND_STATUS_DISABLED: code = 1; break;
                case ConnectivityManager.RESTRICT_BACKGROUND_STATUS_WHITELISTED: code = 2; break;
                // ENABLED also includes an individual UID-only background ban.
                default: return 0;
            }
            return (before & ~3L) | code;
        } catch (RuntimeException unavailable) { return 0; }
    }

    private void startInversionObservation() {
        if (inversionObserver != null || mBrokenLibraries) return;
        ContentObserver observer = new ContentObserver(new Handler(Looper.getMainLooper())) {
            @Override public void onChange(boolean selfChange) {
                if (inversionObserver == this) refreshPresentation();
            }
        };
        try {
            getContentResolver().registerContentObserver(Settings.Secure.getUriFor(
                    Settings.Secure.ACCESSIBILITY_DISPLAY_INVERSION_ENABLED), false, observer);
            inversionObserver = observer;
            DisplayManager manager = getSystemService(DisplayManager.class);
            if (manager == null) { stopInversionObservation(); return; }
            DisplayManager.DisplayListener listener = new DisplayManager.DisplayListener() {
                private void changed() {
                    if (inversionDisplayListener == this) refreshPresentation();
                }
                @Override public void onDisplayAdded(int id) { changed(); }
                @Override public void onDisplayRemoved(int id) { changed(); }
                @Override public void onDisplayChanged(int id) { changed(); }
            };
            manager.registerDisplayListener(listener, new Handler(Looper.getMainLooper()));
            inversionDisplayManager = manager;
            inversionDisplayListener = listener;
        } catch (RuntimeException unavailable) {
            stopInversionObservation();
        }
    }

    private void stopInversionObservation() {
        ContentObserver old = inversionObserver;
        inversionObserver = null;
        inversion.clear();
        DisplayManager manager = inversionDisplayManager;
        DisplayManager.DisplayListener listener = inversionDisplayListener;
        inversionDisplayManager = null;
        inversionDisplayListener = null;
        if (manager != null && listener != null) {
            try { manager.unregisterDisplayListener(listener); }
            catch (RuntimeException unavailable) { /* no retained state */ }
        }
        if (old != null) {
            try { getContentResolver().unregisterContentObserver(old); }
            catch (RuntimeException unavailable) { /* no retained state */ }
        }
    }

    private void refreshPresentation() {
        SafeSurface surface = presentationSurface;
        if (!presentationStarted || isFinishing() || isDestroyed() ||
                mBrokenLibraries || surface == null || mSurface != surface) {
            inversion.clear();
            presentation.clear();
            return;
        }
        View decor = getWindow() != null ? getWindow().peekDecorView() : null;
        boolean attached = decor != null && decor.isAttachedToWindow() &&
                surface.isAttachedToWindow() && surface.getRootView() == decor &&
                surface.getWindowToken() != null &&
                surface.getWindowToken().equals(decor.getWindowToken());
        boolean shown = attached && decor.isShown() && surface.isShown() &&
                surface.getWindowVisibility() == View.VISIBLE && surface.aggregatedVisible;
        Surface nativeSurface = surface.getHolder().getSurface();
        presentation.observe(true, true, surface.surfaceCreated && surface.mIsSurfaceReady,
                attached, shown, nativeSurface != null && nativeSurface.isValid(),
                isInPictureInPictureMode());
        // The global preference is documented for the device display.
        // Never infer that a secondary/virtual display has applied it.
        Display display = surface.getDisplay();
        boolean eligible = (presentation.read() & 3L) != 0 && inversionObserver != null &&
                inversionDisplayListener != null && display != null && display.isValid() && display.getDisplayId() == Display.DEFAULT_DISPLAY;
        String setting = null;
        if (eligible) {
            try {
                setting = Settings.Secure.getString(getContentResolver(),
                        Settings.Secure.ACCESSIBILITY_DISPLAY_INVERSION_ENABLED);
            } catch (RuntimeException unavailable) { /* unknown */ }
        }
        inversion.observe(eligible, setting);
    }

    @Override protected void onStart() {
        super.onStart();
        presentationStarted = true;
        startInversionObservation();
        refreshPresentation();
    }

    @Override protected void onResume() {
        super.onResume();
        refreshPresentation();
    }

    @Override protected void onPause() {
        super.onPause();
        // A paused Activity can remain visible in multi-window or PiP.
        refreshPresentation();
    }

    @Override protected void onStop() {
        presentationStarted = false;
        stopInversionObservation();
        presentation.clear();
        super.onStop();
    }

    @Override public void onConfigurationChanged(Configuration configuration) {
        super.onConfigurationChanged(configuration);
        refreshPresentation();
    }

    @Override public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        refreshPresentation();
    }

    @Override public void onPictureInPictureModeChanged(boolean inPip, Configuration configuration) {
        super.onPictureInPictureModeChanged(inPip, configuration);
        refreshPresentation();
    }

    @Override public void onMultiWindowModeChanged(boolean inMultiWindow, Configuration configuration) {
        super.onMultiWindowModeChanged(inMultiWindow, configuration);
        refreshPresentation();
    }

    private static native void selectedFiles(int request, int status, byte[][] names,
                                             byte[][] types, long[] sizes, int[] descriptors);

    @Override protected void onCreate(android.os.Bundle state) {
        // Android has already selected our optional starting theme. Return
        // to the normal host theme before SDL creates the content view.
        if (getResources().getIdentifier("LadybyteStartingTheme", "style", getPackageName()) != 0)
            setTheme(android.R.style.Theme_Material_NoActionBar);
        super.onCreate(state);
        if (Build.VERSION.SDK_INT >= 33 && !mBrokenLibraries)
            unregisterBack = BackApi33.register(this);
    }

    /** Legacy system Back (API 28–32) and committed predictive Back (33+).
     * SDL's surface already forwards hardware key events. A system gesture
     * has no key pair, so normalize it onto that same SDL event queue.
     * Android's IME retains its own higher-priority Back handling. */
    @Override public void onBackPressed() {
        if (isFinishing()) return;
        if (mBrokenLibraries || mSDLThread == null) {
            finish();
            return;
        }
        SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_BACK);
        SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_BACK);
    }

    // Isolate references to API 33 types so older Android releases can load
    // LadybyteActivity without resolving the newer classes.
    private static final class BackApi33 {
        static Runnable register(LadybyteActivity activity) {
            android.window.OnBackInvokedCallback callback = activity::onBackPressed;
            android.window.OnBackInvokedDispatcher dispatcher = activity.getOnBackInvokedDispatcher();
            dispatcher.registerOnBackInvokedCallback(
                android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, callback);
            return () -> dispatcher.unregisterOnBackInvokedCallback(callback);
        }
    }

    private FrameLayout startupOverlay;
    private ProgressBar startupProgress;
    private TextView startupMessage;
    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    /** The system launch theme hands off to an Android view, not an SDL widget. */
    public boolean startLadybyteSplash() {
        int bg = getResources().getIdentifier("ladybyte_splash_background", "color", getPackageName());
        if (bg == 0 || isFinishing() || mLayout == null) return false;
        runOnUiThread(() -> {
            if (isFinishing() || mLayout == null || startupOverlay != null) return;
            startupOverlay = new FrameLayout(this);
            startupOverlay.setBackgroundColor(getColor(bg));
            startupOverlay.setClickable(true);
            LinearLayout column = new LinearLayout(this);
            column.setOrientation(LinearLayout.VERTICAL);
            column.setGravity(Gravity.CENTER);
            column.setPadding(dp(16), dp(16), dp(16), dp(16));
            startupOverlay.addView(column, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.CENTER));
            int icon = getResources().getIdentifier("ladybyte_splash_image", "drawable", getPackageName());
            if (icon != 0) {
                ImageView image = new ImageView(this);
                image.setImageResource(icon);
                image.setScaleType(ImageView.ScaleType.FIT_CENTER);
                column.addView(image, new LinearLayout.LayoutParams(dp(160), dp(160)));
            }
            int progress = getResources().getIdentifier("ladybyte_splash_progress", "bool", getPackageName());
            if (progress != 0 && getResources().getBoolean(progress)) {
                startupProgress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
                startupProgress.setMax(10000);
                startupProgress.setIndeterminate(true);
                LinearLayout.LayoutParams bar = new LinearLayout.LayoutParams(dp(240), ViewGroup.LayoutParams.WRAP_CONTENT);
                bar.topMargin = dp(16);
                column.addView(startupProgress, bar);
            }
            startupMessage = new TextView(this);
            startupMessage.setText("Loading…");
            startupMessage.setGravity(Gravity.CENTER);
            int fg = getResources().getIdentifier("ladybyte_splash_foreground", "color", getPackageName());
            if (fg != 0) startupMessage.setTextColor(getColor(fg));
            column.addView(startupMessage);
            mLayout.addView(startupOverlay, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
            startupOverlay.bringToFront();
        });
        return true;
    }

    public void reportLadybyteSplash(double fraction, byte[] message) {
        runOnUiThread(() -> {
            if (startupProgress != null) {
                startupProgress.setIndeterminate(fraction < 0);
                if (fraction >= 0) startupProgress.setProgress((int)Math.round(fraction * 10000));
            }
            if (startupMessage != null && message.length != 0)
                startupMessage.setText(new String(message, StandardCharsets.UTF_8));
        });
    }

    public void finishLadybyteSplash() {
        runOnUiThread(() -> {
            if (startupOverlay != null && startupOverlay.getParent() instanceof ViewGroup)
                ((ViewGroup)startupOverlay.getParent()).removeView(startupOverlay);
            startupOverlay = null;
            startupProgress = null;
            startupMessage = null;
        });
    }

    /** Called from the SDL thread. Android owns the chooser, not the C++ widget. */
    public void chooseLadybyteFiles(int request, String accept, boolean multiple) {
        runOnUiThread(() -> {
            if (pendingFiles != 0 || isFinishing()) {
                selectedFiles(request, -1, null, null, null, null);
                return;
            }
            pendingFiles = request;
            try {
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, multiple);
                LinkedHashSet<String> mime = new LinkedHashSet<>();
                boolean broad = false;
                for (String token : accept.split(",")) {
                    token = token.trim();
                    if (token.isEmpty()) continue;
                    String type = token.startsWith(".")
                        ? MimeTypeMap.getSingleton().getMimeTypeFromExtension(token.substring(1).toLowerCase(java.util.Locale.ROOT))
                        : token.contains("/") ? token : null;
                    if (type == null) { broad = true; break; }
                    mime.add(type);
                }
                if (!broad && mime.size() == 1) intent.setType(mime.iterator().next());
                else {
                    intent.setType("*/*");
                    if (!broad && !mime.isEmpty()) intent.putExtra(Intent.EXTRA_MIME_TYPES, mime.toArray(new String[0]));
                }
                startActivityForResult(intent, FILE_REQUEST);
            } catch (RuntimeException error) {
                pendingFiles = 0;
                selectedFiles(request, -1, null, null, null, null);
            }
        });
    }

    @Override protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != FILE_REQUEST || pendingFiles == 0) return;
        int request = pendingFiles;
        pendingFiles = 0;
        if (resultCode != RESULT_OK || data == null) {
            selectedFiles(request, 0, null, null, null, null);
            return;
        }
        ArrayList<Uri> uris = new ArrayList<>();
        if (data.getClipData() != null)
            for (int i = 0; i < data.getClipData().getItemCount(); ++i)
                uris.add(data.getClipData().getItemAt(i).getUri());
        else if (data.getData() != null) uris.add(data.getData());
        if (uris.isEmpty()) {
            selectedFiles(request, 0, null, null, null, null);
            return;
        }
        byte[][] names = new byte[uris.size()][], types = new byte[uris.size()][];
        long[] sizes = new long[uris.size()];
        int[] fds = new int[uris.size()];
        java.util.Arrays.fill(fds,-1);
        boolean transferred = false;
        try {
            for (int i = 0; i < uris.size(); ++i) {
                Uri uri = uris.get(i);
                if (uri == null || !"content".equals(uri.getScheme()))
                    throw new java.io.IOException("Not a provider document");
                String name = null;
                long size = -1;
                try (Cursor metadata = getContentResolver().query(uri,
                        new String[]{OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE},
                        null, null, null)) {
                    if (metadata != null && metadata.moveToFirst()) {
                        int nameCol = metadata.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                        int sizeCol = metadata.getColumnIndex(OpenableColumns.SIZE);
                        if (nameCol >= 0) name = metadata.getString(nameCol);
                        if (sizeCol >= 0 && !metadata.isNull(sizeCol)) size = metadata.getLong(sizeCol);
                    }
                }
                if (name == null || name.isEmpty()) throw new java.io.IOException("Missing document name");
                String type = getContentResolver().getType(uri);
                names[i] = name.getBytes(StandardCharsets.UTF_8);
                types[i] = (type == null ? "" : type).getBytes(StandardCharsets.UTF_8);
                try (ParcelFileDescriptor file = getContentResolver().openFileDescriptor(uri,"r")) {
                    if (file == null) throw new java.io.IOException("Cannot open selected document");
                    if (size < 0) size = file.getStatSize();
                    sizes[i] = size;
                    fds[i] = file.detachFd();
                }
            }
            // Native code owns every descriptor once this call enters JNI.
            selectedFiles(request, 1, names, types, sizes, fds);
            transferred = true;
        } catch (Exception error) {
            selectedFiles(request, -1, null, null, null, null);
        } finally {
            if (!transferred)
                for (int fd : fds) if (fd >= 0)
                    try { ParcelFileDescriptor.adoptFd(fd).close(); } catch (java.io.IOException ignored) {}
        }
    }

    @Override protected void onDestroy() {
        presentationStarted = false;
        stopInversionObservation();
        presentation.clear();
        presentationSurface = null;
        if (unregisterBack != null) { unregisterBack.run(); unregisterBack = null; }
        finishLadybyteSplash();
        if (pendingFiles != 0) {
            int request = pendingFiles;
            pendingFiles = 0;
            selectedFiles(request,-1,null,null,null,null);
        }
        super.onDestroy();
    }

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        inversion.clear();
        presentation.clear();
        presentationSurface = new SafeSurface(context, this);
        return presentationSurface;
    }

    private static final class SafeSurface extends SDLSurface {
        private final LadybyteActivity activity;
        private boolean surfaceCreated;
        private boolean aggregatedVisible;

        SafeSurface(Context context, LadybyteActivity activity) {
            super(context);
            this.activity = activity;
        }

        private void refreshPresentation() {
            if (activity != null && activity.presentationSurface == this)
                activity.refreshPresentation();
        }

        private void clearPresentation() {
            if (activity != null && activity.presentationSurface == this) {
                activity.inversion.clear();
                activity.presentation.clear();
            }
        }

        @Override public void surfaceCreated(SurfaceHolder holder) {
            clearPresentation();
            super.surfaceCreated(holder);
            surfaceCreated = true;
            refreshPresentation();
        }

        @Override public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
            super.surfaceChanged(holder, format, width, height);
            refreshPresentation();
        }

        @Override public void surfaceDestroyed(SurfaceHolder holder) {
            // Clear before SDL releases its surface (the SDL window
            // property can still contain the former native pointer).
            surfaceCreated = false;
            clearPresentation();
            super.surfaceDestroyed(holder);
        }

        @Override protected void onAttachedToWindow() {
            super.onAttachedToWindow();
            refreshPresentation();
        }

        @Override protected void onDetachedFromWindow() {
            surfaceCreated = false;
            aggregatedVisible = false;
            clearPresentation();
            super.onDetachedFromWindow();
        }

        @Override public void onVisibilityAggregated(boolean visible) {
            aggregatedVisible = visible;
            if (!visible) clearPresentation();
            super.onVisibilityAggregated(visible);
            refreshPresentation();
        }

        @Override protected void onWindowVisibilityChanged(int visibility) {
            if (visibility != View.VISIBLE) clearPresentation();
            super.onWindowVisibilityChanged(visibility);
            refreshPresentation();
        }

        @Override
        public WindowInsets onApplyWindowInsets(View view, WindowInsets insets) {
            if (Build.VERSION.SDK_INT >= 30) {
                WindowInsets result = super.onApplyWindowInsets(view, insets);
                refreshPresentation();
                return result;
            }

            // Use dispatched surface insets, not absolute screen insets.
            // Limit system-window insets to stable system bars; the IME is
            // managed by Android's resize behavior rather than this safe area.
            int left = Math.min(insets.getSystemWindowInsetLeft(), insets.getStableInsetLeft());
            int top = Math.min(insets.getSystemWindowInsetTop(), insets.getStableInsetTop());
            int right = Math.min(insets.getSystemWindowInsetRight(), insets.getStableInsetRight());
            int bottom = Math.min(insets.getSystemWindowInsetBottom(), insets.getStableInsetBottom());

            DisplayCutout cutout = insets.getDisplayCutout();
            if (cutout != null) {
                left = Math.max(left, cutout.getSafeInsetLeft());
                top = Math.max(top, cutout.getSafeInsetTop());
                right = Math.max(right, cutout.getSafeInsetRight());
                bottom = Math.max(bottom, cutout.getSafeInsetBottom());
            }
            if (Build.VERSION.SDK_INT >= 29) {
                Insets gestures = insets.getSystemGestureInsets();
                Insets mandatory = insets.getMandatorySystemGestureInsets();
                Insets tappable = insets.getTappableElementInsets();
                left = Math.max(left, Math.max(gestures.left, Math.max(mandatory.left, tappable.left)));
                top = Math.max(top, Math.max(gestures.top, Math.max(mandatory.top, tappable.top)));
                right = Math.max(right, Math.max(gestures.right, Math.max(mandatory.right, tappable.right)));
                bottom = Math.max(bottom, Math.max(gestures.bottom, Math.max(mandatory.bottom, tappable.bottom)));
            }
            SDLActivity.onNativeInsetsChanged(left, right, top, bottom);
            refreshPresentation();
            return insets;
        }
    }
}
