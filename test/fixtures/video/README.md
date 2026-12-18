# Independent video/audio fixtures

All files are synthetic, generated with FFmpeg 9.0.2 (imageio-ffmpeg 0.8.2).
No third-party footage or music is included. Normal tests use these committed
files; an FFmpeg executable is not needed at test or playback time.

```sh
ffmpeg -f lavfi -i testsrc2=size=64x48:rate=25:duration=2 -an -c:v mpeg1video -bf 2 -g 12 -q:v 2 -f mpeg test-pattern.mpg
ffmpeg -f lavfi -i testsrc2=size=96x64:rate=25:duration=2 -f lavfi -i sine=frequency=440:sample_rate=44100:duration=2 -c:v libx264 -bf 2 -g 12 -pix_fmt yuv420p -c:a aac -b:a 96k -movflags +faststart h264-aac.mp4
ffmpeg -f lavfi -i testsrc2=size=96x64:rate=25:duration=2 -c:v libx264 -pix_fmt yuv420p -an h264-silent.mp4
ffmpeg -f lavfi -i testsrc2=size=96x64:rate=25:duration=1 -f lavfi -i sine=frequency=880:sample_rate=48000:duration=1 -c:v libvpx-vp9 -c:a libopus vp9-opus.webm
ffmpeg -f lavfi -i testsrc2=size=96x64:rate=25:duration=2 -itsoffset 0.25 -f lavfi -i sine=frequency=440:sample_rate=44100:duration=1.5 -c:v libx264 -pix_fmt yuv420p -c:a aac -movflags +faststart h264-aac-delayed.mp4
ffmpeg -f lavfi -i testsrc2=size=96x64:rate=10:duration=1 -f lavfi -i testsrc2=size=96x64:rate=25:duration=1 -filter_complex '[0:v][1:v]concat=n=2:v=1:a=0[v]' -map '[v]' -c:v libx264 -enc_time_base 1/1000 -fps_mode vfr -an h264-vfr.mp4
ffmpeg -i h264-aac.mp4 -vn -ar 48000 -ac 2 -t 1 -f s16le aac-reference.s16le
```

The independent reference is one second of little-endian stereo signed-16 PCM,
used for a normalized sample-error check. This detects drift/overlap at resample
boundaries, beyond merely checking that audio is nonzero. B frames, variable
frame rate, leading/trailing silence, silent media and missing timestamps cover
timeline behavior. The example's MP4 is the same `h264-aac.mp4` file.
