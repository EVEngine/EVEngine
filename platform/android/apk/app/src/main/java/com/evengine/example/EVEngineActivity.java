package com.evengine.example;

import android.os.Bundle;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.IOException;

    /**
     * Unpacks packaged game assets into internal storage and launches
     * {@code eve run <gameDir>}. Assets are populated at APK build time by
     * {@code make sync/android-assets} (demo shell or example/). A complete
     * extraction replaces the previous tree, removing any stale assets.
     */
public class EVEngineActivity extends SDLActivity {
    private static final String TAG = "EVEngineActivity";
    private String gameDir;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        gameDir = new File(getFilesDir(), "game").getAbsolutePath();
        try {
            PackagedAssets.replaceDirectory(new File(gameDir),
                stage -> PackagedAssets.copyDirectory(getAssets(), "game", stage));
            Log.i(TAG, "Game assets ready at " + gameDir);
        } catch (IOException e) {
            throw new IllegalStateException("Failed to unpack game assets", e);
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
        if (gameDir == null) {
            gameDir = new File(getFilesDir(), "game").getAbsolutePath();
        }
        return new String[] {
            "run",
            gameDir
        };
    }

}
