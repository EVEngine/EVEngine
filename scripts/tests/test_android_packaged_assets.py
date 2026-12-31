"""Run the Android extraction owner on a host JVM with an isolated asset port."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
OWNER = ROOT / "platform/android/apk/app/src/main/java/com/evengine/example/PackagedAssets.java"


def jdk_tool(name):
    home = os.environ.get("JAVA_HOME")
    if home:
        path = Path(home) / "bin" / (name + (".exe" if os.name == "nt" else ""))
        if path.is_file():
            return str(path)
    return shutil.which(name)


JAVAC, JAVA = jdk_tool("javac"), jdk_tool("java")
FIXTURES = {
    "android/content/res/AssetManager.java": """package android.content.res;
import java.io.*;
import java.nio.file.*;
import java.util.stream.Stream;
public class AssetManager {
    private final Path root;
    public AssetManager(Path root) { this.root = root; }
    public String[] list(String name) throws IOException {
        Path path = root.resolve(name);
        if (!Files.isDirectory(path)) return new String[0];
        try (Stream<Path> children = Files.list(path)) {
            return children.map(child -> child.getFileName().toString()).toArray(String[]::new);
        }
    }
    public InputStream open(String name) throws IOException { return Files.newInputStream(root.resolve(name)); }
}
""",
    "android/util/Log.java": """package android.util;
public class Log { public static int w(String tag, String text, Throwable error) { return 0; } }
""",
    "com/evengine/example/PackagedAssetsProbe.java": """package com.evengine.example;
import android.content.res.AssetManager;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.stream.Stream;
public class PackagedAssetsProbe {
    private static String read(Path file) throws IOException {
        return new String(Files.readAllBytes(file), StandardCharsets.UTF_8);
    }
    public static void main(String[] args) throws Exception {
        Path root = Paths.get(args[0]);
        Path destination = Files.createDirectory(root.resolve("live"));
        Path previous = destination.resolve("old.txt");
        Files.write(previous, "old".getBytes(StandardCharsets.UTF_8));
        Path asset = Files.createDirectories(root.resolve("assets/game/sub"));
        Files.write(asset.resolve("new.txt"), "new".getBytes(StandardCharsets.UTF_8));
        AssetManager manager = new AssetManager(root.resolve("assets"));
        try {
            PackagedAssets.replaceDirectory(destination.toFile(), candidate -> {
                PackagedAssets.copyDirectory(manager, "game", candidate);
                PackagedAssets.copyDirectory(manager, "missing-second-tree", candidate);
            });
            throw new AssertionError("staged extraction failure did not reject");
        } catch (IOException error) {
            if (!error.getMessage().contains("missing-second-tree")) throw error;
        }
        if (!read(previous).equals("old") || Files.exists(destination.resolve("sub")))
            throw new AssertionError("failed extraction replaced live tree");
        PackagedAssets.replaceDirectory(destination.toFile(), candidate ->
            PackagedAssets.copyDirectory(manager, "game", candidate));
        if (Files.exists(previous) || !read(destination.resolve("sub/new.txt")).equals("new"))
            throw new AssertionError("successful extraction did not replace the whole tree");
        try (Stream<Path> entries = Files.list(root)) {
            if (entries.anyMatch(path -> path.getFileName().toString().startsWith(".packaged-assets-")))
                throw new AssertionError("extraction left a staging directory");
        }
    }
}
""",
}


@unittest.skipUnless(JAVAC and JAVA, "requires a host JDK for the Android asset port fixture")
class AndroidPackagedAssetsTests(unittest.TestCase):
    def test_failed_extraction_preserves_previous_assets(self):
        with tempfile.TemporaryDirectory() as temp:
            scratch = Path(temp)
            sources = [str(OWNER)]
            for relative, source in FIXTURES.items():
                path = scratch / relative
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(source, encoding="utf-8")
                sources.append(str(path))
            output = str(scratch / "classes")
            for command in ([JAVAC, "-encoding", "UTF-8", "-d", output, *sources],
                            [JAVA, "-cp", output, "com.evengine.example.PackagedAssetsProbe", temp]):
                result = subprocess.run(command, capture_output=True, encoding="utf-8", check=False, timeout=20)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
