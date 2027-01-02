# Audio-reactive animation

Mandelbulber can drive parameter values from the spectrum of an audio file, so a render "dances" to
music. The pipeline is **offline / frame-indexed**: the audio is decoded and FFT-analysed once, and each
rendered frame reads a precomputed band-energy value — there is no live audio playback synchronised to
the renderer.

| Concern | Component |
| --- | --- |
| Decode + analyse audio | [`cAudioTrack`](../../mandelbulber2/src/audio_track.h) |
| FFT bins per frame | [`cAudioFFTData`](../../mandelbulber2/src/audio_fft_data.h) |
| One track per animated parameter | [`cAudioTrackCollection`](../../mandelbulber2/src/audio_track_collection.h) |
| Apply value each frame | `cAnimationFrames::ApplyAudioAnimation` |
| Consumers of the curves | keyframe/flight rendering loops; CLI distance points export (`src/distance_points_export.cpp`, `-D`, calls `RefreshAllAudioTracks()` in keyframe mode) |
| Editor dialog | [`qt/audio_selector.*`](../../mandelbulber2/qt/audio_selector.cpp) |
| Waveform / curve / ruler widgets | [`qt/wave_form_view.*`](../../mandelbulber2/qt/wave_form_view.cpp), [`qt/anim_audio_view.*`](../../mandelbulber2/qt/anim_audio_view.cpp), [`qt/time_ruler.*`](../../mandelbulber2/qt/time_ruler.cpp) |
| Per-row opener button | [`qt/pushbutton_anim_sound.*`](../../mandelbulber2/qt/pushbutton_anim_sound.cpp) |

## Loading audio (decoding)

`cAudioTrack::LoadAudio()` ([`audio_track.cpp`](../../mandelbulber2/src/audio_track.cpp)) tries two
back-ends, in order:

1. **libSndFile** (only when the build defines `USE_SNDFILE`) — reads WAV/FLAC/OGG/AIFF/etc.,
   averaging channels to mono (`sf_readf_float`).
2. **Qt Multimedia `QAudioDecoder`** (unless `NO_QT_MULTIMEDIA_AUDIO`) — decodes to a requested mono
   16-bit format; the decoder may still deliver another rate/format, which `slotReadBuffer` adapts to.
   `AppendMonoSamples()` converts every Qt sample type (`uint8`/`int16`/`int32`/`float32`) to a mono
   `float` in `-1..1` and averages channels.

So the supported **formats are those of Qt Multimedia** (MP3, OGG, WAV, M4A/AAC, FLAC, … depending on
installed codecs) or **libsndfile** when compiled in. The filename is resolved through
`FilePathHelperSounds()` (searches the bundled sounds folder) and, if it is a URL, fetched/cached with
`cResourceHttpProvider`. On a NetRender client the file is pulled with `GetFileFromNetRender`.

There is **no OpenAL or SDL** dependency. For **preview playback**, `cAudioSelector` uses Qt
Multimedia — a `QAudioSink` (Qt 6) / `QAudioOutput` (Qt 5) fed from a `QBuffer` over the decoded raw
float samples, guarded by `NO_AUDIO_OUTPUT`; playback position is tracked by a 200 ms `QTimer`
(Qt 6) or the `notify()` signal (Qt 5).

### MIDI files

`LoadAudio()` first looks for the `MThd` signature. For a standard MIDI file, `ReadMidiNotes()`
([`midi_file.cpp`](../../mandelbulber2/src/midi_file.cpp)) reads the notes of all tracks with their
times (tempo changes and SMPTE time codes included), and `SynthesizeMidiNotes()` makes simple sound
for playback, wave form and spectrum. `calculateAnimation()` then depends on `midimode`:

- `0` synthesized sound: frequency band like for any other audio file
- `1` linear (default): number of the highest playing note / 127
- `2` exponential: frequency of the highest playing note relative to the highest MIDI note

`midichannel` selects one channel; `0` means all except percussion (channel 10). The synthesized
sound always contains all channels. The value is 0 when no note is played. Only the first 30 minutes
are used.

Notes and frames meet at exact boundaries (`MidiFramePosition()` removes rounding errors). A damaged
file keeps the notes before the damage, files of format 2 are refused; `getMidiProblem()` gives the
text for the user.

## FFT analysis and band extraction

`cAudioFFTData` is a fixed `fftSize = 2048` array of magnitudes for one animation frame.
`cAudioTrack::setFramesPerSecond(fps)` maps audio to frames:

```
numberOfFrames = int(length * fps / sampleRate);   // fps = keyframe_frames_per_second
```

`calculateFFT()` (OpenMP parallel over frames) takes an `overSample` number of windows per frame,
applies a **Hann window**, runs `gsl_fft_complex_radix2_forward`, and accumulates
`|re| + ...` magnitudes into `fftAudio[frame]`. It also records `maxFft` and a per-bin `maxFftArray`
(normalisation reference).

`getBand(frame, midFreq, bandwidth, pitchMode)` integrates bins between `freq2FftPos(midFreq ±
bandwidth/2)`:

- **Energy mode** (default): mean bin value normalised by the per-bin max → roughly `0..1`.
- **Pitch mode**: intensity-weighted centroid position in the band (a `0..1` "which pitch dominates"
  measure), weights are `data^5`.

`calculateAnimation(midFreq, bandwidth, pitchMode)` produces the per-frame curve `animation[]`,
averaging adjacent frames. Post-filters reshape it: `decayFilter(strength)` (fast attack / slow decay),
`smoothFilter(strength)` (one-pole low-pass), `binaryFilter(thresh, length)` (gate on/off with a
minimum hold). `getAnimation(frame)` returns the value (clamped to the last frame past the end).

### Synchronization with the music

Two optional steps make the curve follow the music instead of only the level of one band. The settings
are read by `cAudioTrackCollection::ReadSyncSettings()` into `sAudioSyncSettings`, so the dialog and the
render path always do the same. `cAudioTrack::applySyncSource()` runs before the post-filters and
`cAudioTrack::applySyncMotion()` after them; the calculations are free functions in
[`audio_sync.cpp`](../../mandelbulber2/src/audio_sync.cpp).

**Beats** (`beatmode`) replace the curve of the frequency band. `beatsource` selects the beats of the
music or a constant tempo (`beatbpm`, `beatoffset`; *Detect tempo* fills them with
`FitConstantTempo()`). `beatlevel` counts in half or double tempo, `beatbars` keeps only the first beats
of the bars, `beatdivider` every n-th beat. `beatshape` is an impulse at the beat or a smooth swing
between the beats. `BeatCurve()` uses the exact times, not the nearest frame, so beats between two
frames don't jitter.

`DetectBeats()` ([`beat_detection.cpp`](../../mandelbulber2/src/beat_detection.cpp)) analyzes the whole
track once per loaded file (`cAudioTrack::getBeats()`), always with the same result for the same audio:

1. Onset strength 100 times per second: increase of the logarithmic power in 24 bands, each related to
   its own level in the seconds around it, with a short window for the time and a long one for soft notes.
2. Tempo over the time: autocorrelation in windows of 8 s between 40 and 240 BPM, preferring tempi near
   120 BPM. The path with the best sum is taken, in which changes of the tempo have a price.
3. Chain of beats by dynamic programming (Ellis 2007) with the local period, separately for the parts
   between long silences.
4. Bars of 3 or 4 beats from the bass, changes of the harmony and accents.

`confidence` is low for music without a clear beat; below 0.3 no beats are returned. The usual limits of
such an analysis: half or double of the felt tempo can be found (therefore `beatlevel`), and bars other
than 3 or 4 beats aren't recognized.

**Motion** (`motion`):

- `motionrelative` divides the level by the average of about 8 s around and scales it to the 95th
  percentile of the track, so quiet and loud parts give the same motion. Not used with beats.
- `motionattack` / `motionrelease` are times in seconds, so the look doesn't depend on the frame rate.
  The whole track is known: the attack rises *before* the peak and the peak isn't delayed.
- `motionaccumulate` adds up the value over the time. The sound then controls the speed of a parameter
  instead of its position, which gives calm movement for rotations and camera paths. The value can be
  higher than 1 and stays after the end of the track (`ApplyAudioAnimationOneComponent`).

## How a parameter gets modulated

Every animated parameter owns one `cAudioTrack` (vectors/RGB split into per-component tracks `_x/_y/_z/_w`
or `_R/_G/_B`), keyed by `container_param` (e.g. `main_fov`). During keyframe evaluation
(`InterpolateSingleParameter` → `ApplyAudioAnimation` → `ApplyAudioAnimationOneComponent`,
[`animation_frames.cpp`](../../mandelbulber2/src/animation_frames.cpp)), for each scalar component:

```cpp
animSound = track->getAnimation(frame - soundDelay);      // 0..~1 band energy
// normal:
value = value * (1 + multFactor * animSound) + additionFactor * animSound;
// "negative" flag inverts to:
value = value / (1 + multFactor * animSound) - additionFactor * animSound;
```

Only `int`, `double`, `CVector3`, `CVector4`, `sRGB` components are modulated; booleans/strings are
skipped. `soundDelay` lets you offset audio vs. video frames.

### Per-track parameters (stored in the main container)

`cAudioTrackCollection::AddParameters()` registers, for each track, parameters named with a **prefix**:

```
<prefix>_<setting>_<fullParameterName>
```

The prefix is `animsound` for the keyframe system (`cKeyframes::setAudioParameterPrefix()`) and
`flightanimsound` for flights (`cAnimationFrames::setAudioParameterPrefix()`). When a pre-2.35 file
is imported, the `<fullParameterName>` part of buffered `animsound_*` lines is rewritten to the
post-migration track names (`cSettings::rewriteAnimSoundLine()`, fan-out duplicates the line; keys
of dropped tracks are discarded with a log entry). Settings:

| Setting suffix | Type | Default | Meaning |
| --- | --- | --- | --- |
| `enable` | bool | false | audio animation on for this track |
| `soundfile` | string | "" | path/URL to the audio file |
| `midfreq` | double | 1000 | band centre (Hz) |
| `bandwidth` | double | 200 | band width (Hz) |
| `pitchmode` | bool | false | centroid vs. energy |
| `midimode` / `midichannel` | int | 1/0 | how a MIDI file is used, see *MIDI files* |
| `multfactor` | double | 1.0 | multiplicative gain |
| `additionfactor` | double | 1.0 | additive gain |
| `negative` | bool | false | invert the response |
| `decayfilter` / `decaystrength` | bool/double | false/5 | decay envelope |
| `smoothfilter` / `smoothstrength` | bool/double | false/5 | smoothing |
| `binaryfilter` / `binarythresh` / `binarylength` | bool/double/int | false/0.5/1 | gate |
| `beatmode` / `beatsource` / `beatlevel` | bool/int/int | false/0/1 | beats: of the music or constant tempo; half, found or double tempo |
| `beatbars` / `beatdivider` / `beatshape` | bool/int/int | false/1/0 | only first beats of bars; every n-th beat; impulse or swing |
| `beatbpm` / `beatoffset` | double/double | 120/0 | constant tempo: BPM, first beat in seconds |
| `motion` / `motionrelative` / `motionaccumulate` | bool/bool/bool | false/true/false | relative level; sum over the time |
| `motionattack` / `motionrelease` | double/double | 0.04/0.25 | seconds |
| `sounddelay` | int | 0 | frame offset |

Because these are ordinary `paramStandard` parameters they are saved in the `[main_parameters]`
section of the `.fract` file (the waveform/FFT data itself is not saved — it is recomputed from the
referenced file at load time via `LoadAllAudioFiles`). The `cAudioTrackCollection` copy-assignment is
deliberately a **no-op** (`audioTracks.clear()`) so heavy audio buffers are never copied into undo
snapshots.

## UI

- **`cPushButtonAnimSound`** is the small button in the leftmost column of each keyframe-table row
  (`animSoundColumn`). It stores the parameter name, reflects whether audio is enabled, and opens the
  audio selector; on close it emits `signalAudioSelectorClosed`, which refreshes the table/path.
- **`cAudioSelector`** (`qt/audio_selector.ui` + `.cpp`) is the dialog: file picker, the spin/check
  controls above (wired to `animsound_*` params, `FullParameterName()` =
  `"animsound_"+name+"_"+parameter`), filter checkboxes, playback start/stop, and three visual widgets.
  Changing midfreq/bandwidth/pitchmode/filters calls `audio->calculateAnimation(...)` then applies the
  selected filters live (`slotFreqChanged`).
- **`cWaveFormView`** draws the raw time-domain waveform (min/max per pixel column) from
  `getRawAudio()`; it shows progress/failure during decode.
- **`cAnimAudioView`** draws the extracted animation curve (`getAnimation`) so you can see the modulating
  signal, with a playback-position cursor.
- **`cTimeRuler`** (`qt/time_ruler.cpp`) renders a seconds/minutes ruler above the curve, marking keyframe
  positions from `keyframes->getFramesIndexesTable()`; dragging a marker calls `ModifyKeyframePosition`,
  which sets a key's `numberOfSubFrames` (the gap to the previous key) — this is how you align keyframes
  to beats. It uses `keyframe_frames_per_second` and the track's `soundDelay`.

## Sounds data folder

`deploy/share/mandelbulber2/sounds/` ships **example music tracks** for the feature (currently two
`.ogg` files: a Musopen "Für Elise" and "In the Hall of the Mountain King"). They are demo audio sources
for audio-reactive animations — they are **not** UI click/interaction sounds and are not used for
navigation feedback. `FilePathHelperSounds()` resolves a bare filename against this folder.

## Limitations

- Analysis is **precomputed per frame count**: the curve length depends on `keyframe_frames_per_second`;
  changing it forces an FFT recompute (`fftCalculated = false`).
- Audio is **down-mixed to mono**; stereo width is not preserved for analysis.
- The renderer never plays sound — a render produces a silent image sequence; audio sync is purely by
  matching `keyframe_frames_per_second` to the final video's frame rate.
- If a track is enabled but its file can't be loaded, `LoadAllAudioFiles(..., reportMissingFiles=true)`
  warns and the animation runs with no audio effect for that track.
- Only numeric/vector/RGB parameters can be audio-modulated (not booleans or strings).
- Requires the optional Qt Multimedia audio backend (or libsndfile at build time); headless/CLI builds
  without it cannot decode files (the code logs "no audio decoder available").

## See also

- [01-keyframes.md](01-keyframes.md) — the interpolation that audio modulation is layered onto
- [02-flights.md](02-flights.md) — `flightanimsound_*` for recorded flights
- [04-automation.md](04-automation.md) — batch/audio-reactive rendering from CLI
- [02-parameters-and-files/01-parameter-system.md](../02-parameters-and-files/01-parameter-system.md)
- [06-visual-effects/06-postprocessing.md](../06-visual-effects/06-postprocessing.md)
- [09-interface/03-dialogs.md](../09-interface/03-dialogs.md)
