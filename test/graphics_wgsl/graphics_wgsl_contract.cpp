// clang-format off
/* eve-test-policy:
{"schema":"evengine.test-policy","version":1,"role":"probe","module":"graphics","default":"local-logic"}
*/
// clang-format on

#include "graphics/shaders/ContactShadowWgsl.h"
#include "graphics/shaders/GrassWgsl.h"
#include "graphics/shaders/PostProcessWgsl.h"
#include "graphics/shaders/ScreenEffectsWgsl.h"
#include "graphics/webgpu/wgsl_shaders.h"
#include "src/tint/lang/wgsl/reader/reader.h"
#include "src/tint/utils/diagnostic/formatter.h"

#include <array>
#include <iostream>
#include <string>

int main() {
    using namespace eve::graphics::shaders;
    using namespace eve::graphics::webgpu;
    struct Stage {
        const char* name;
        std::string source;
    };
    // Match the production factories' exact module assembly. Dawn creates vertex
    // and fragment shader modules independently, so they are parsed separately.
    const std::array stages{
        Stage{"default-textured.vert.wgsl", kTexturedVertWgsl},
        Stage{"default-mesh.vert.wgsl", kMesh3DVertWgsl},
        Stage{"default-mesh.frag.wgsl", kMesh3DFragWgsl},
        Stage{"exposure-apply.frag.wgsl", std::string(kPostCommon) + kExposureApply},
        Stage{"nfaa.frag.wgsl", std::string(kPostCommon) + kNfaa},
        Stage{"grass.vert.wgsl", kGrassVertWgsl},
        Stage{"grass.frag.wgsl", kGrassFragWgsl},
        Stage{"ssgi.frag.wgsl", std::string(kScreenEffectCommon) + kSsgi},
        Stage{"ssr.frag.wgsl", std::string(kScreenEffectCommon) + kSsr},
        Stage{"contact-shadow.frag.wgsl", std::string(kContactShadowCommon) + kContactShadow},
    };
    bool                        passed = true;
    const tint::diag::Formatter formatter;
    for (const Stage& stage : stages) {
        const tint::Source::File source(stage.name, stage.source);
        const auto               program = tint::wgsl::reader::Parse(&source);
        std::cout << (program.IsValid() ? "PASS " : "FAIL ") << stage.name << '\n';
        if (!program.Diagnostics().empty()) {
            std::cout << formatter.Format(program.Diagnostics()).Plain();
        }
        passed &= program.IsValid();
    }
    return passed ? 0 : 1;
}
