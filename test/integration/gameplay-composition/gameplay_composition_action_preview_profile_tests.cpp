// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "module": "action_editor",
  "modules": [
    "action",
    "action_editor",
    "animation"
  ],
  "origins": [
    "action_preview_profile.cpp"
  ]
}
*/
// clang-format on

#include "action/editor/ActionPreviewProfile.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <filesystem>
#include <fstream>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace {
eve::editor::ActionPreviewProfile previewProfile() {
    eve::editor::ActionPreviewProfile profile;
    profile.actionAsset          = eve::editor::AssetGuid("asset-preview-test");
    profile.previewModelUri      = "asset://models/hero";
    profile.baseMotionUri        = "asset://animations/idle";
    profile.animationProfileUri  = "asset://animation-profiles/humanoid";
    profile.boneMaskUri          = "asset://animation-masks/upper-body";
    profile.showSkeleton         = true;
    profile.showJointNames       = true;
    profile.shading              = eve::editor::ActionPreviewShading::Unlit;
    return profile;
}

}  // namespace

TEST_CASE("actionPreviewProfile.sidecarStoreRoundTripsAndRejectsIdentityMismatch") {
    const auto root = std::filesystem::temp_directory_path() / "eve-action-preview-profile-test";
    std::error_code error;
    std::filesystem::remove_all(root, error);
    eve::editor::ActionPreviewProfileStore store(root);
    auto profile = previewProfile();
    REQUIRE(store.save(profile).ok());
    auto loaded = store.load(profile.actionAsset);
    REQUIRE(loaded.ok());
    CHECK(loaded.value() == profile);

    profile.previewModelUri = "asset://models/replacement";
    REQUIRE(store.save(profile).ok());
    auto overwritten = store.load(profile.actionAsset);
    REQUIRE(overwritten.ok());
    REQUIRE(overwritten.value() == profile);

#if defined(_WIN32)
    // Hold the staging file without delete sharing so its rename fails after
    // the writer successfully opens and closes it.
    auto staging = store.pathFor(profile.actionAsset);
    staging += ".tmp";
    std::ofstream(staging, std::ios::binary).close();
    const HANDLE locked = CreateFileW(staging.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(locked != INVALID_HANDLE_VALUE);
    auto rejected            = profile;
    rejected.previewModelUri = "asset://models/unpublished";
    auto       result        = store.save(rejected);
    const auto closed        = CloseHandle(locked);
    REQUIRE(closed != 0);
    REQUIRE(!result.ok());
    const auto* diagnostic = result.status().primaryDiagnostic();
    REQUIRE(diagnostic != nullptr);
    REQUIRE_EQ(diagnostic->message(), "could not atomically replace action preview sidecar");
    auto preserved = store.load(profile.actionAsset);
    REQUIRE(preserved.ok());
    REQUIRE(preserved.value() == profile);
#endif

    auto missing = store.load(eve::editor::AssetGuid("missing-action"));
    CHECK(!missing.ok());
    std::filesystem::remove_all(root, error);
}
