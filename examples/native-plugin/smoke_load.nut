// Quick plugin load smoke (no window — may still init SDL via modules).
// Prefer running under example/ with a one-off script if needed.

print("plugins smoke\n");
local plugins = eve.Plugins();
local path = "build/hello_plugin.dylib";
if (!plugins.load(path)) throw "cannot load native plugin: " + path;
local hi = eve.HelloPlugin();
print(hi.greet() + "\n");
print("OK\n");
