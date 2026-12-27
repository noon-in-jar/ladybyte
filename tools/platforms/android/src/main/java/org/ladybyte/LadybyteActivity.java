package org.ladybyte;

import android.content.Context;
import android.graphics.Insets;
import android.os.Build;
import android.view.DisplayCutout;
import android.view.View;
import android.view.WindowInsets;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/** SDL 3.2 reports safe areas on API 30+. Extend its surface for API 28/29
 * without patching the SDL checkout, changing the JNI ABI, or replacing its host. */
public class LadybyteActivity extends SDLActivity {
    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new SafeSurface(context);
    }

    private static final class SafeSurface extends SDLSurface {
        SafeSurface(Context context) {
            super(context);
        }

        @Override
        public WindowInsets onApplyWindowInsets(View view, WindowInsets insets) {
            if (Build.VERSION.SDK_INT >= 30) {
                return super.onApplyWindowInsets(view, insets);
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
            return insets;
        }
    }
}
