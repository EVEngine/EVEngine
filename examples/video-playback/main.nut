local player = null;
local frameImage = null;
local texture = null;
local revision = -1;
local previous = { Space = false, R = false, M = false };

function pressed(key) {
    local down = keyboard.isDown(key);
    local edge = down && !previous[key];
    previous[key] = down;
    return edge;
}

function checked(result) {
    if (!result.ok) {
        local message = "video-playback: " + result.code;
        if (result.diagnostics.len() > 0) message += ": " + result.diagnostics[0].message;
        throw message;
    }
    return result.value;
}

eve_init = function() {
    player = checked(video.openFile(fs, "assets/h264-aac.mp4"));
    if (!player.hasAudio() || !player.isAudioEnabled()) throw "video example requires an active audio track";
    checked(player.setVolume(0.25));
    frameImage = checked(player.newFrameImage());
    texture = gfx.newTexture(frameImage, false, false);
    revision = player.getRevision();
    player.setLooping(true);
    player.play();
    print("Video: H.264 + AAC, audio device active; Space pause, R rewind, M mute\n");
};

eve_update = function(dt) {
    if (pressed("Space")) {
        if (player.getState() == "playing") player.pause();
        else player.play();
    }
    if (pressed("R")) checked(player.seek(0.0));
    if (pressed("M")) checked(player.setVolume(player.getVolume() > 0.0 ? 0.0 : 0.25));
    checked(player.update(dt));
    if (player.getRevision() != revision) {
        checked(player.copyFrameTo(frameImage));
        gfx.updateTextureFromImageData(texture, frameImage);
        revision = player.getRevision();
    }
};

eve_render = function() {
    gfx.clear();
    if (texture != null) {
        local height = 640.0 * frameImage.getHeight() / frameImage.getWidth();
        gfx.drawTexturedRect(texture, 80.0, (600.0 - height) / 2.0, 640.0, height, 1.0, 1.0, 1.0, 1.0);
    }
};
