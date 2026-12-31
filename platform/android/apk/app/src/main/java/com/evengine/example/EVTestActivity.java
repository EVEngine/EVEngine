package com.evengine.example;

import android.os.Bundle;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.IOException;

/**
 * Android host for the unit_test suite.
 *
 * Unpacks the APK's {@code assets/test} + {@code assets/examples} into internal
 * storage ({@code <files>/evengine_test}) and launches the zeroerr runner built
 * into {@code libmain.so}. SDL_main chdirs to that tree, so the compile-time
 * {@code EVENGINE_SOURCE_DIR="."} / {@code EVENGINE_TEST_BINARY_DIR="."} paths
 * resolve on-device. A test filter can be passed as the
 * {@code evengine.test.filter} intent extra, e.g.
 * {@code make run/android-test-debug FILTER=math.*}.
 */
public class EVTestActivity extends SDLActivity {
    private static final String TAG = "EVTestActivity";
    private String testDir;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        testDir = new File(getFilesDir(), "evengine_test").getAbsolutePath();
        try {
            PackagedAssets.replaceDirectory(new File(testDir), stage -> {
                PackagedAssets.copyDirectory(getAssets(), "test", stage);
                PackagedAssets.copyDirectory(getAssets(), "examples", new File(stage, "examples"));
            });
            Log.i(TAG, "Test assets ready at " + testDir);
        } catch (IOException e) {
            throw new IllegalStateException("Failed to unpack test assets", e);
        }
        super.onCreate(savedInstanceState);
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2",
            "c++_shared",
            "main"
        };
    }

    @Override
    protected String[] getArguments() {
        if (getIntent() != null) {
            String filter = getIntent().getStringExtra("evengine.test.filter");
            if (filter != null && !filter.isEmpty()) {
                return new String[] { "--testcase=" + filter };
            }
        }
        return new String[0];
    }

}
