package org.qtproject.qt.android;

import android.os.Bundle;
import android.util.Log;
import org.qtproject.qt.android.bindings.QtActivity;

/** Compatibility fix for Qt 6.8.3 restoring process-local startup state. */
public class QtRestoringActivity extends QtActivity {
    @Override
    protected void onRestoreInstanceState(Bundle savedInstanceState) {
        // Android may restore a task after its process was killed. Qt starts on
        // the first layout, after this callback: a saved Started=true would make
        // QtNative.startApplication() return without starting the native UI.
        // Preserve the current process state, including an already-started Qt.
        Bundle restoredState = new Bundle(savedInstanceState);
        boolean started = QtNative.getStateDetails().isStarted;
        Log.d("QtRestoringActivity", "Restore Qt runtime started=" + started
                + ", saved=" + savedInstanceState.getBoolean("Started"));
        restoredState.putBoolean("Started", started);
        super.onRestoreInstanceState(restoredState);
    }
}
