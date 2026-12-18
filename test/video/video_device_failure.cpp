// eve-test-policy:
// {"schema":"evengine.test-policy","version":1,"role":"probe","module":"video","default":"module-composition"}

#include "video/VideoPlayer.h"

#include <filesystem>
#include <fstream>
#include <iterator>

int main() {
    std::ifstream file(std::filesystem::path(__FILE__).parent_path().parent_path() / "fixtures/video/h264-aac.mp4",
                       std::ios::binary);
    auto          opened =
        eve::video::VideoPlayer::open({std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()});
    if (!opened.ok()) return 1;
    auto       player   = std::move(opened).takeValue();
    const auto revision = player->revision();
    auto       enabled  = player->enableAudio();
    if (enabled.ok() || player->isAudioEnabled() || player->revision() != revision) return 2;
    if (enabled.status().code() != eve::StatusCode::Failed) return 3;
    player->play();
    return player->update(0.3).ok() && player->position() > 0.2 ? 0 : 4;
}
