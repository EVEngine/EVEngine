// eve-test-policy: {"schema":"evengine.test-policy","version":1,"module":"video","default":"module-composition"}

#include "common/SquirrelOwnership.h"
#include "image/Image.h"
#include "video/Video.h"
#include "video/VideoPlayer.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <simplesquirrel/simplesquirrel.hpp>

TEST_CASE("video.script.float_transport_and_owned_frame") {
    ssq::VM vm(2048, ssq::Libs::ALL);
    auto    eveTable = vm.addTable("eve");
    eve::image::Image::expose(eveTable);
    eve::video::Video::expose(eveTable);
    std::ifstream file(
        std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() / "fixtures/video/test-pattern.mpg",
        std::ios::binary);
    auto opened =
        eve::video::VideoPlayer::open({std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()});
    REQUIRE(opened.ok());
    auto owned =
        eve::script::makeOwnedSquirrelInstance<eve::video::VideoPlayer>(vm.getHandle(), std::move(opened).takeValue());
    REQUIRE(owned.ok());
    eveTable.set("testPlayer", std::move(owned).takeValue());
    vm.run(vm.compileSource(R"(
        local p = eve.testPlayer;
        assert(typeof p.getDuration() == "float" && p.getDuration() == 2.0);
        assert(typeof p.getFrameRate() == "float" && p.getFrameRate() == 25.0);
        assert(p.getPosition() == 0.0 && p.getState() == "stopped");
        assert(!p.hasAudio() && !p.isAudioEnabled());
        assert(p.setVolume(0.25).ok && p.getVolume() == 0.25);
        assert(!p.setVolume(-1.0).ok && p.getVolume() == 0.25);
        local snapshot = p.newFrameImage();
        assert(snapshot.ok && snapshot.value.getWidth() == 64 && snapshot.value.getHeight() == 48);
        p.play();
        assert(p.update(0.3).ok && p.getPosition() > 0.29);
        p.pause();
        assert(p.update(1.0).ok && p.getPosition() < 0.31);
        assert(!p.seek(-1.0).ok);
        assert(p.seek(0.5).ok && p.update(0.0).ok);
        assert(p.copyFrameTo(snapshot.value).ok);
        local wrongSize = eve.Image().newEmptyImageData(1, 1, "RGBA8");
        assert(!p.copyFrameTo(wrongSize).ok);
        local rejected = false;
        try { p.copyFrameTo(null); } catch (e) { rejected = true; }
        assert(rejected);
        rejected = false;
        try { eve.Video().openFile(null, "missing.mpg"); } catch (e) { rejected = true; }
        assert(rejected);
        p.stop();
        assert(p.update(0.0).ok && p.getPosition() == 0.0);
        p.play();
        assert(p.update(10.0).value == "ended" && p.getState() == "ended");
        p = null;
        eve.testPlayer = null;
        collectgarbage();
        assert(snapshot.value.getWidth() == 64);
    )"));
}
