# Bael Audio

Audio is independent of window creation and graphics driver selection. Haxe
applications can use `bael.audio.QueueDriver` on MintaVM or JavaScript; they do
not need Nipa. Native builds load `audio.bael` lazily through `bael.hdll`.
JavaScript builds use the browser's WebAudio API and require no native files.
The browser may suspend playback until the user interacts with the page.

```haxe
import bael.audio.QueueDriver;
import bael.audio.SampleFormat;

final audio = new QueueDriver();
final rate = audio.getSampleRate();
final pcm = haxe.io.Bytes.alloc(rate * 4); // one second of stereo 16-bit silence
final buffer = audio.createBuffer();
audio.setBufferData(buffer, pcm, pcm.length, I16, 2, rate);
final source = audio.createSource();
audio.queueBuffer(source, buffer, 0, true);
audio.playSource(source);

// In your application's update loop, check getProcessedBuffers(source).
if (audio.getProcessedBuffers(source) > 0) {
    audio.unqueueBuffer(source, buffer);
    audio.destroySource(source);
    audio.destroyBuffer(buffer);
    audio.dispose();
}
```

The example's unqueue and cleanup operations must run **after** playback has
completed (or after calling `stopSource`). Sources retain their queued PCM.
Upload before queueing, unqueue in FIFO order, and do not replace or dispose
queued buffers. Up to 64 buffers can be queued per source. Frame counts use
the original PCM rate and exclude the initial seek offset. They measure mixer
progress, not calibrated physical output latency. A drained playing source
starts newly queued buffers without playing again. Control methods are
intended for one application thread; native real-time mixing does not invoke
Haxe callbacks. Same-rate native PCM chunks use a continuous resampler. A later queued asset
with a different PCM sample rate is converted onto the active queue's rate;
for long differently rated streams, stop and start a fresh source at the asset
boundary to avoid independently resampling chunks. Pitch, volume, spatialization, and low-pass filtering are
available through the common API. Browser spatialization does not implement
velocity/Doppler; device capture is not part of this shared interface.

For direct native work, use `bael.audio.Miniaudio` and its Buffer, Sound, SoundGroup,
StreamDecoder and PcmSink types, plus `bael.audio.BufferedStream`. The native API
preserves the original hlminiaudio timing, scheduled playback, decode and
streaming implementation (WAV, MP3, Vorbis, Opus, FLAC, AIFF). The queue and native
sound API share the native mixer/device; initialize Miniaudio with a custom
configuration before creating the first queue if needed. BufferedStream uses a
dedicated sink. Use BufferedStream for application-supplied readers when real-time
latency matters: direct Sound.fromStream with a reader-backed decoder can call
Haxe from the mixer, while BufferedStream decodes on a worker. Dispatch
completion callbacks with `Miniaudio.update()`.
Direct Miniaudio/BufferedStream bindings are native-only; the common QueueDriver
is the browser playback path. No Emscripten audio module is required.


## PCM streams

On native targets, `bael.audio.PcmStreamSink` accepts interleaved Float32 PCM
from a decoder or procedural audio producer and mixes it through the same
engine as QueueDriver and Miniaudio.Sound. It does not open a second playback
device. The optional constructor argument sets the maximum buffered input
frames; the default is two seconds at the input sample rate.

```haxe
final sink = new bael.audio.PcmStreamSink();
sink.start(48000, 2);
final pcm = haxe.io.Bytes.alloc(480 * 2 * 4);
final accepted = sink.writeFloat32Interleaved(pcm, 480);
```

Retry only unaccepted frames. While paused, writes return zero and queued PCM
and its clock are retained. For seeking, call `flush()` to discard queued PCM
and reset the stream position. The sink reports input-rate frames mixed since
start or flush, not physical output latency. Underrun silence does not advance
that position. `stop()` releases the stream's engine lease. All control and
write methods belong to one application thread.

## DSP and headphone spatialization

Each source has one instance of each effect type. The portable source chain is
spatialization (optional HRTF), low-pass,
high-pass, three-band equalizer, feedback delay, algorithmic reverb, then output.
The native engine and WebAudio use equivalent public parameters but different
implementations; they are not intended to produce sample-identical output.

```haxe
audio.setSourceHighPass(source, true, 80., .707);
audio.setSourceEqualizer(source, true, 3., -2., 1., 200., 1000., 6000., .707);
audio.setSourceDelay(source, true, .25, .35, .3);
audio.setSourceReverb(source, true, .35, 1.5, .5, .02, .7);
```

- High-pass takes Hz and linear Q (0.1 to 18). EQ uses low/high shelves and a
  peaking mid band, with gains from -24 to +24 dB and frequencies in Hz.
- Delay takes seconds (0.001 to 2), feedback (0 to 0.95), and wet mix (0 to 1).
  In browsers, very short positive-feedback delays are limited by the WebAudio
  render quantum.
- Reverb takes wet mix (0 to 1), decay (0.1 to 20 seconds), damping (0 to 1),
  pre-delay (0 to 0.3 seconds), and normalized room size (0 to 1).
  Keep a source running after its input queue drains to hear feedback/reverb
  tails. Stop or disable an effect to reset its history. Disabled effects
  bypass the DSP; native queue mixing does not call Haxe.

HRTF is an opt-in headphone mode. Check support on your driver, request
binaural rendering **before** play, and enable source spatialization:

```haxe
if (audio.hasHrtf())
    audio.setSourceHrtf(source, true);
audio.setSourceSpatialization(source, true,
    1., 0., -2., 0., 0., -1., 1., 1., 100.);
```

WebAudio uses its built-in HRTF panner. Native Bael can use the official
[Steam Audio 4.8.1 SDK](https://github.com/ValveSoftware/steam-audio/releases/tag/v4.8.1)
and its [binaural effect](https://valvesoftware.github.io/steam-audio/doc/capi/binaural-effect.html).
It is disabled by default and requires a stereo mixer plus the matching
Steam Audio runtime. Enable during a native audio build:

```sh
python tools/build.py --modules audio --test audio --no-open -- -DBAEL_BUILD_STEAMAUDIO=ON
```

Pass `-DBAEL_STEAMAUDIO_ROOT=/path/to/extracted/steamaudio` to use an existing
matching SDK. Otherwise CMake fetches the pinned official SDK archive.
The optional desktop binaries target Windows x64, Linux x64 and macOS
(the SDK's universal binary); configure with `BAEL_BUILD_STEAMAUDIO=OFF` for
other targets or to disable the option again in a reused build directory.
Distribute its runtime and notices from the same package with `audio.bael`.
No Steam Audio dependency is needed for ordinary panning or audio playback.
The HRTF path performs fixed-block convolution, which adds latency only for
sources that opt in; use conventional panning for latency-critical sounds.
Native HRTF changes require a stopped source; an unavailable backend or an
unsupported transition returns false, and ordinary spatialization remains
available. This is direct binaural spatialization, not a geometry/acoustic
simulation, occlusion or reflection engine.

DSP/HRTF methods are on QueueDriver. The native direct Miniaudio.Sound,
SoundGroup, PcmSink and BufferedStream interfaces retain their existing
timing and playback contracts; those direct handles do not yet expose the
new source DSP chain.

Native standalone tests:

```sh
python tools/build.py --modules audio --test audio --no-open
```

Browser smoke test from the Bael repository root:

```sh
haxe -lib bael -cp modules/audio/tests -main WebQueueTest -js modules/audio/tests/web-queue-test.js
haxe -lib bael -cp modules/audio/tests -main WebDspTest -js modules/audio/tests/web-dsp-test.js
```

Open `modules/audio/tests/web-queue-test.html` and `web-dsp-test.html` in a browser with audio enabled.
The test generates its own PCM and reports PASS or FAIL. Use a user gesture
if the browser blocks audio playback.

Native components adapted from [hlminiaudio](https://github.com/dtwotwo/hlminiaudio)
under its MIT license; dependency licenses are packaged with the native module.
