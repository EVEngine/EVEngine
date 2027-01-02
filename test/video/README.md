# Native video/audio contract

This focused build links actual FFmpeg decoding, common Result and SDL audio
without the engine's window, image, graphics, filesystem or rendering groups.
It is an L2 link/runtime proof of the media boundary, not a whole-engine trim claim.
The same core cases join the normal `core` domain when video is enabled.

Install FFmpeg 6+ development libraries and SDL2. On Windows use a matching
FFmpeg prefix and the engine's shared SDL dependency prefix:

```sh
cmake -S test/video -B build/video-contract -DEVENGINE_FFMPEG_ROOT=<ffmpeg-prefix> -DVIDEO_SDL_PREFIX=<sdl-prefix>
cmake --build build/video-contract --config Debug
ctest --test-dir build/video-contract -C Debug --output-on-failure
```

Linux system installations normally need no prefix. `video.contract` runs with
SDL's dummy driver but exercises the real PCM callback and sample clock.
`video.device_failure` uses an invalid driver in a separate process and requires
a structured failure with intact CPU state. No soft skip or mocked codec is used.
Repeat in another directory with `-DVIDEO_CONTRACT_LINKAGE=SHARED` for DLL API tests.

On Windows, add `-DVIDEO_HOST_BUILD=<built-SHARED-engine>` and
`-DVIDEO_HOST_PREFIX=<matching-Debug-dependency-prefix>` to include the real
Squirrel/Image composition contract. The engine must contain video and image.
All functional assertions are REQUIRE so failures cannot become warning-only passes.
