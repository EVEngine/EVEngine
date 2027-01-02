package com.evengine.example;

import android.content.res.AssetManager;
import android.util.Log;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;

/** Shared APK extraction; callers launch native code only after all copies succeed. */
final class PackagedAssets {
    private PackagedAssets() {}

    @FunctionalInterface
    interface Populate {
        void copyTo(File directory) throws IOException;
    }

    static void replaceDirectory(File destination, Populate populate) throws IOException {
        File staging = File.createTempFile(".packaged-assets-", ".stage", destination.getParentFile());
        if (!staging.delete() || !staging.mkdir()) throw new IOException("Cannot stage " + destination);
        File candidate = new File(staging, "candidate");
        File previous = new File(staging, "previous");
        boolean retainBackup = false;
        try {
            if (!candidate.mkdir()) throw new IOException("Cannot create " + candidate);
            populate.copyTo(candidate);
            if (destination.exists()) {
                if (!destination.renameTo(previous)) throw new IOException("Cannot stage previous " + destination);
                retainBackup = true;
            }
            if (!candidate.renameTo(destination)) {
                if (retainBackup && previous.renameTo(destination)) retainBackup = false;
                String backup = retainBackup ? "; previous assets are at " + previous : "";
                throw new IOException("Cannot publish " + destination + backup);
            }
            retainBackup = false;
        } finally {
            if (!retainBackup) {
                try {
                    deleteTree(staging);
                } catch (IOException cleanup) {
                    Log.w("PackagedAssets", "Cannot clean staging directory " + staging, cleanup);
                }
            }
        }
    }

    static void copyDirectory(AssetManager assets, String source, File destination) throws IOException {
        String[] children = assets.list(source);
        if (children == null || children.length == 0) throw new IOException("Empty or missing asset directory " + source);
        copyDirectory(assets, source, destination, children, new byte[16 * 1024]);
    }

    private static void copyDirectory(AssetManager assets, String source, File destination,
                                      String[] children, byte[] buffer) throws IOException {
        if (!destination.isDirectory() && !destination.mkdirs()) {
            throw new IOException("Cannot create " + destination);
        }
        for (String child : children) {
            String path = source + "/" + child;
            File target = new File(destination, child);
            String[] entries = assets.list(path);
            if (entries != null && entries.length > 0) {
                copyDirectory(assets, path, target, entries, buffer);
            } else {
                try (InputStream input = assets.open(path);
                     FileOutputStream output = new FileOutputStream(target)) {
                    int count;
                    while ((count = input.read(buffer)) != -1) output.write(buffer, 0, count);
                }
            }
        }
    }

    private static void deleteTree(File file) throws IOException {
        if (!file.exists()) return;
        if (file.isDirectory()) {
            File[] children = file.listFiles();
            if (children == null) throw new IOException("Cannot list " + file);
            for (File child : children) deleteTree(child);
        }
        if (!file.delete()) throw new IOException("Cannot delete " + file);
    }
}
