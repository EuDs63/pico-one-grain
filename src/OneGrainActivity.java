package com.euds.orbitsilica;

import android.app.NativeActivity;
import android.content.pm.PackageManager;
import android.view.WindowManager;
import java.util.ArrayList;

public final class OneGrainActivity extends NativeActivity {
    private static final String HAND = "com.picovr.permission.HAND_TRACKING";
    private boolean granted(String permission) {
        return checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED;
    }
    public int permissions() {
        return granted(HAND) ? 1 : 0;
    }
    public void askForTracking(final int wanted) {
        runOnUiThread(() -> {
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            ArrayList<String> missing = new ArrayList<>();
            if ((wanted & 1) != 0 && !granted(HAND)) missing.add(HAND);
            if (!missing.isEmpty() && !isFinishing()) requestPermissions(missing.toArray(new String[0]), 71);
        });
    }
}
