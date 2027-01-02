# Live2D backend plugin skeleton

Shows how to replace the built-in `NullLive2DBackend` with a real Cubism Core
runtime **without changing game scripts**.

## Contract

1. Implement `eve::avatar::ILive2DBackend`.
2. Export a factory `ILive2DBackend *createMyBackend()`.
3. In `eve_plugin_init`, call:

```cpp
eve::avatar::Avatar::registerLive2DBackend(&createMyBackend);
```

4. Load the plugin before creating avatars:

```squirrel
plugins <- eve.Plugins()
if (!plugins.load("./live2d_backend_plugin.so")) throw "Could not load the Live2D plugin"
av <- avatar.newLive2DAvatar()
print(av.getLive2DBackendName())  // your backend name
if (!av.loadLive2DModel("models/hiyori")) throw "Could not load the Live2D model"
```

## Cubism notes

- Live2D Cubism SDK is proprietary; ship it in your own plugin / app binary.
- Map Cubism parameters to `setParameter` / `getParameter`.
- Map Cubism expression / motion JSON ids to `setExpression` / `setMotion`.
- Optionally implement `collectDrawItems` to push textured quads into the 2D queue,
  or draw into a Canvas and expose a Texture to an Image avatar layer.

This example registers a **Demo** backend (in-memory parameters only) so the
registration path can be smoke-tested without Cubism.

## Build

Requires an installed EVEngine SDK (same as `examples/native-plugin`):

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DEVEngine_DIR=$PWD/../../dist/eve-sdk/linux-debug/cmake
cmake --build build
```

Use a SDK built from the same engine version as the host and match its build
configuration (`Debug` or `Release`). On Windows, mismatched CRT/STL configurations
can crash when strings cross the plugin boundary. From the repository root:

```powershell
cmake/with-msvc.cmd cmake.exe -S examples/live2d-backend-plugin -B build/live2d-plugin -G Ninja -DCMAKE_BUILD_TYPE=Debug -DEVEngine_DIR=$PWD/dist/eve-sdk/win32-debug/cmake
cmake/with-msvc.cmd cmake.exe --build build/live2d-plugin
```
