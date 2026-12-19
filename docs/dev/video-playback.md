# Native media boundary and validation

`video` uses FFmpeg libraries for container parsing, native video/audio decode,
RGBA conversion and 48 kHz stereo PCM resampling. SDL owns output. There is one
decoder implementation, no codec subprocess or reduced-format runtime downgrade.
The native module is opt-in (`EVENGINE_MODULE_VIDEO=ON`) and configure fails
clearly when its FFmpeg development dependency is missing.

`VideoPlayer` uniquely owns encoded bytes, a video decoder, current/following
video frames, immutable decoded PCM and an optional output device. It retains no
VFS, ImageData or Graphics pointer. The SDL callback borrows its own stable Impl;
close joins that callback before freeing Impl or shared immutable PCM. Controls
use SDL's device lock and never call script or unknown application callbacks.
Destruction is valid while playing, paused, seeking or after the VFS/factory dies.

R-FACE-1/2: six faces and hot files are in the module-owned catalogue. No ECS,
Link, persistent format or provider family is introduced. R-MECH-1/2: one known
caller updates one player frequently through direct calls; the output callback
has one owner and publishes a sample cursor. Image's canonical lazy binding is
activated only at composition. R-COST-1/2: admission returns an opaque owning
player and prepares whole audio; optional audio device initialization is a
separate checked step. Seek only records desired state, and update prepares a
separate decoder before commit. Every fallible public operation uses Result.

Without output the caller injects dt. With output, the device sample cursor is
the authoritative presentation clock; published video position is its frame-time
projection. Frame timestamps preserve variable-rate video. PTS and decoder delay
align PCM on the common timeline, preserving leading/trailing silence. Tiny
resampling roundoff cannot introduce per-packet sample gaps. Audio looping occurs
inside the callback, and a cycle counter lets video catch up after delayed updates.
Gain zero preserves the clock. There is no wall-clock lookup in simulation code.
Replay timing is deterministic only in CPU/dt mode, not across physical devices.

Validation includes MPEG B frames, MP4/H.264/AAC, WebM/VP9/Opus, variable frame rate,
silent MP4, delayed audio, reference PCM comparison, device-clock synchronization,
pause/resume/stop/seek/loop, volume validation, active-callback destruction and
explicit device-unavailable failure. Tests and build commands are in `test/video`.
The audible example uses real native decode and a live SDL device; hardware-free
contract tests use SDL's actual dummy output callback, not a mocked audio clock.

On the PR worktree based on current dev, Windows MSVC x64 static and DLL contracts
passed all 12 media cases / 138 hard assertions and the explicit device-failure
process. Production script bindings and their regression source also passed
strict compilation against dev headers. `make check CI_BASE=origin/dev` passed.
Before porting to current dev, the implementation also passed the real engine's
Squirrel test and a 30-second H.264/AAC smoke using a normal SDL output device;
`build/video-av-final.png` in the originating checkout is the inspected engine
MCP capture. Complete current-dev engine runtime and Linux checks remain CI work;
the focused static/DLL tests do not claim those broader lanes passed.

The local development package used for Windows x64 validation is FFmpeg-Builds
`ffmpeg-n8.1.4-win64-lgpl-shared-8.1.zip` from release
`autobuild-2026-12-02-15-56`, SHA-256
`0bb240b7edbdc115c647ae84164180412c0efa47fadffd2ba4ab70119f7d8bbd`.
Its matching headers/import libraries and shared DLLs are in the untracked build
tool directory. The original package's LICENSE.txt is installed alongside SDK
license files. Supply a matching architecture/toolchain development prefix on
other hosts; do not reuse this x64 package in an ARM64 native binary.

Limits are explicit: complete encoded input and predecoded PCM are each capped
at 256 MiB, dimensions at 4096x4096 and duration at 24 hours. Video is incremental,
audio admission is not streaming. Hardware decode, network input, subtitles,
container rotation and HDR tone mapping are outside this implementation.
No architecture-rule exception was taken. Full engine OBJECT linking and
non-Windows runtime remain separate CI lanes; focused static/SHARED tests do not
claim those entire platform builds passed.
