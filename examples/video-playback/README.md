# MP4 video with sound

Plays a bundled synthetic H.264/AAC MP4 through native FFmpeg decoding, SDL
audio, and the existing graphics texture update API. A 440 Hz tone accompanies
the moving test pattern. Initial volume is 25%.

Build with `-DEVENGINE_MODULE_VIDEO=ON` and FFmpeg development libraries. Windows
also needs `-DEVENGINE_FFMPEG_ROOT=<prefix>`; see the [video API](../../docs/usr/modules/video.md).
Then run:

```sh
make run/win32-debug GAME=examples/video-playback
```

- Space pauses/resumes picture and sound.
- R seeks both streams back to the start.
- M toggles mute while the audio clock continues running.

The clip loops continuously. Replace `assets/h264-aac.mp4` with your own local
video to test it. The included file uses FFmpeg testsrc2 and sine generators;
there is no external footage or music. Playback uses libraries, not ffmpeg.exe.
