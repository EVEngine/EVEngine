// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "role": "compile-contract",
  "default": "module-composition",
  "module": "common"
}
*/
// clang-format on

#include "webgpu/webplatform.h"
#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#endif

int main() {
#if defined(__EMSCRIPTEN__)
    // Exercise the real WASM bridge, substituting only the browser popup API.
    // clang-format off
    EM_ASM({
        globalThis.window = {open: function(url, target) {
            globalThis.receivedUrl = url;
            globalThis.receivedTarget = target;
            return {};
        }};
    });
    const std::string url = "https://example.invalid/?q='\\\n\";globalThis.injected=true;//";
    if (!eve::webgpu_platform::openURL(url)) return 1;
    if (!EM_ASM_INT({
            return globalThis.receivedUrl === UTF8ToString($0) &&
                   globalThis.receivedTarget === '_blank' && globalThis.injected === undefined;
        }, url.c_str())) return 2;
    EM_ASM({ window.open = function() { return null; }; });
    if (eve::webgpu_platform::openURL(url)) return 3;
    // clang-format on
#else
    if (eve::webgpu_platform::openURL("https://example.invalid")) return 4;
#endif
    return 0;
}
