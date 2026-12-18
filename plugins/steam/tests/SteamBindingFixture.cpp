#include "SteamTestBackend.h"

// This target verifies the production script bindings/slot logic without any
// Steam service or remote write. The release steam target uses SteamSdk.cpp.
namespace eve::steam {
std::unique_ptr<Backend> makeSdkBackend() {
    auto metrics             = std::make_shared<test::Metrics>();
    metrics->autoAcknowledge = true;
    return std::make_unique<test::Fake>(std::move(metrics));
}
}  // namespace eve::steam
