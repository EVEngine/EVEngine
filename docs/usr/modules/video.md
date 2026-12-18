# Video and audio playback

The native `video` module decodes MP4/H.264/AAC, WebM/VP9/Opus and MPEG video
through FFmpeg libraries. Audio tracks play through an independently owned SDL
device, synchronized to the displayed video. The supported codec set follows the
linked FFmpeg build. Runtime playback never launches a codec executable.

Enable the module explicitly with `-DEVENGINE_MODULE_VIDEO=ON`. It requires
FFmpeg 6 or newer development libraries (avformat, avcodec, avutil, swscale,
swresample) and the engine's SDL2. On Linux install the corresponding `lib*-dev`
packages and `pkg-config`; on macOS use an FFmpeg development installation. On
Windows set `-DEVENGINE_FFMPEG_ROOT=<prefix>` containing `include`, `lib` import
libraries matching the target architecture, and `bin` shared libraries.
Windows FFmpeg DLLs are staged into the build root and installed with the SDK.
Silent clips do not open an audio device; a clip with audio fails explicitly if
its audio device cannot be opened. There is no automatic silent downgrade.

Use `config.modules = ["video"]`, then open during initialization:

```squirrel
local result = video.openFile(fs, "movie.mp4");
if (!result.ok) throw result.status.summary;
local player = result.value;
player.play();
```

`openFile` reads VFS data, prepares decoding, and attaches audio when a track
exists. The returned Result owns an independent player. The Image binding is
activated during composition. A player can outlive the VFS/factory; no foreign
pointer is retained. Squirrel garbage collection closes the audio callback and
releases all decoder, PCM, and pixel resources. Use every public operation and
destruction on the owner thread. No application or script callbacks are invoked.

| Method | Behavior |
| --- | --- |
| `play()` / `pause()` / `stop()` | Start/resume, pause both streams, or stop and queue rewind |
| `seek(seconds)` | Result; latest finite nonnegative request wins; pauses audio until prepared |
| `update(dt)` | Result containing `changed`, `unchanged`, or `ended` |
| `setLooping(enabled)` / `isLooping()` | Loop both streams; audio wraps in its device callback |
| `getState()` | `stopped`, `playing`, `paused`, or `ended` |
| `getPosition()` / `getDuration()` / `getFrameRate()` | Presentation time, common timeline length, nominal rate |
| `hasAudio()` / `isAudioEnabled()` | Track presence and successful device attachment |
| `getAudioPosition()` | Audio sample cursor in clip seconds; zero without output |
| `setVolume(gain)` / `getVolume()` | Checked finite [0,1] gain; zero mutes while preserving synchronization |
| `getRevision()` | Frame publication counter, to avoid redundant uploads |
| `newFrameImage()` | Result containing an independently owned RGBA8 frame copy |
| `copyFrameTo(image)` | Result; copy into an existing same-size RGBA8 ImageData |

Call `update(dt)` each frame. For audio-enabled clips the output sample cursor
is the master clock; dt cannot run the video ahead of the sound. Decoded video
timestamps schedule frames, including variable-rate clips. Without output, C++
CPU playback uses injected dt. The C++ API separates `VideoPlayer::open` from
`enableAudio`, allowing deterministic decode tests without a device. Script
factories always attach a present audio track.

New players are stopped on the first frame. Pause immediately stops audio; its
last sample position is published to video on the next update. Stop/replay and
seek prepare on update. Seeking uses a preceding indexed keyframe, or scans from
the start when the container has no usable index. A separate decoder prepares
the seek before publication; failure retains previous pixels/decoder. Seeking
past the end clamps near the last frame. Paused clips still prepare seeks.
Invalid dt/seek/volume input preserves the previous request/state. Argument type
errors, including null object arguments, throw at the script binding boundary.

Reuse one ImageData and one graphics-owned texture. When revision changes, call
`copyFrameTo`, then `gfx.updateTextureFromImageData(texture, image)` (the graphics
script method throws on failure and returns no Result). Never open media inside
render. Image/player and texture lifetimes are independent.

Limits: local complete encoded data up to 256 MiB, decoded audio up to 256 MiB
of 48 kHz stereo signed-16 PCM, dimensions up to 4096x4096, and timeline up to
24 hours. Audio is prepared fully at open; video remains incremental. Opening
long clips can be expensive. Audio/video timing is bounded by device callback
latency plus one video-frame interval, not sample-exact physical speaker timing.
Hardware decoding, network/live streaming, subtitles, HDR tone mapping and
container rotation transforms are not implemented. Embedded PCM bytes are not
exposed to script. C++ `frame()` and `audio()` borrow player-owned storage.

See [the runnable MP4/audio example](../../../examples/video-playback/README.md)
and [architecture/validation](../../dev/video-playback.md).
