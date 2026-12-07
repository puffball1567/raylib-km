//go:build raylib_memory

package ffi

import (
	"encoding/binary"
	"errors"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// raylib calls are only accepted on the main goroutine, which package
// initialization locks to the main thread. Test functions run on other
// goroutines, so every check that must succeed runs from TestMain before
// m.Run. Test functions verify that calls from other threads are rejected.

var (
	red  = Color{R: 230, G: 41, B: 55, A: 255}
	blue = Color{R: 0, G: 121, B: 241, A: 255}
)

type checker struct {
	failures []string
}

func (c *checker) fail(format string, args ...any) {
	c.failures = append(c.failures, fmt.Sprintf(format, args...))
}

func (c *checker) ok(name string, err error) {
	if err != nil {
		c.fail("%s: unexpected error: %v", name, err)
	}
}

func (c *checker) status(name string, err error, code int32) {
	if !HasStatus(err, code) {
		c.fail("%s: got %v, want status %d", name, err, code)
	}
}

func (c *checker) is(name string, err, target error) {
	if !errors.Is(err, target) {
		c.fail("%s: got %v, want %v", name, err, target)
	}
}

// testWAV returns a WAV file of 100 frames of 16-bit mono samples at
// 22050 Hz. Sample i is i*100.
func testWAV() []byte {
	return wavData(100)
}

// wavData returns a WAV file of the given number of frames of 16-bit mono
// samples at 22050 Hz. Sample i is i*100, wrapping at 16 bits.
func wavData(frames int) []byte {
	data := make([]byte, 0, 44+frames*2)
	le32 := func(v uint32) { data = append(data, byte(v), byte(v>>8), byte(v>>16), byte(v>>24)) }
	le16 := func(v uint16) { data = append(data, byte(v), byte(v>>8)) }
	data = append(data, "RIFF"...)
	le32(uint32(36 + frames*2))
	data = append(data, "WAVEfmt "...)
	le32(16)
	le16(1)         // PCM
	le16(1)         // channels
	le32(22050)     // sample rate
	le32(22050 * 2) // bytes per second
	le16(2)         // block alignment
	le16(16)        // bits per sample
	data = append(data, "data"...)
	le32(uint32(frames * 2))
	for i := 0; i < frames; i++ {
		le16(uint16(int16(i * 100)))
	}
	return data
}

// waveChecks verifies the wave handle functions, which need no window.
func waveChecks(c *checker) {
	wave, err := LoadWaveFromMemory(".wav", testWAV())
	c.ok("LoadWaveFromMemory", err)
	frames, err := GetWaveFrameCount(wave)
	c.ok("GetWaveFrameCount", err)
	sampleSize, _ := GetWaveSampleSize(wave)
	channels, _ := GetWaveChannels(wave)
	if frames != 100 || sampleSize != 16 || channels != 1 {
		c.fail("loaded wave: got %d frames, %d bits, %d channels", frames, sampleSize, channels)
	}
	_, err = LoadWaveFromMemory(".wav", []byte("not a wave"))
	c.status("LoadWaveFromMemory invalid data", err, StatusLoadFailed)
	path := filepath.Join(os.TempDir(), fmt.Sprintf("raylib-km-wave-%d", os.Getpid()))
	if err := os.WriteFile(path, testWAV(), 0o600); err == nil {
		// raylib 6.2 compares a missing extension as a NULL pointer.
		_, err = LoadWave(path)
		c.status("LoadWave without an extension", err, StatusInvalidArgument)
		os.Remove(path)
	}

	// Format targets that raylib would convert into an undersized buffer, or
	// that miniaudio does not support.
	for _, format := range [][3]int32{{22050, 24, 1}, {22050, 0, 1}, {22050, 16, 0}, {22050, 16, 255}, {0, 16, 1}, {-1, 16, 1}, {384001, 16, 1}} {
		c.status(fmt.Sprintf("WaveFormat %v", format), WaveFormat(wave, format[0], format[1], format[2]), StatusInvalidArgument)
	}
	c.ok("WaveFormat", WaveFormat(wave, 11025, 32, 2))
	frames, _ = GetWaveFrameCount(wave)
	sampleSize, _ = GetWaveSampleSize(wave)
	channels, _ = GetWaveChannels(wave)
	if frames != 50 || sampleSize != 32 || channels != 2 {
		c.fail("formatted wave: got %d frames, %d bits, %d channels", frames, sampleSize, channels)
	}
	samples, err := LoadWaveSamples(wave)
	c.ok("LoadWaveSamples", err)
	if len(samples) != 100 {
		c.fail("LoadWaveSamples: got %d samples, want 100", len(samples))
	}

	// raylib ignores crop ranges outside the wave.
	c.ok("WaveCrop out of range", WaveCrop(wave, 10, 51))
	c.ok("WaveCrop", WaveCrop(wave, 10, 20))
	if frames, _ = GetWaveFrameCount(wave); frames != 10 {
		c.fail("cropped wave: got %d frames, want 10", frames)
	}

	copied, err := WaveCopy(wave)
	c.ok("WaveCopy", err)
	if copiedFrames, _ := GetWaveFrameCount(copied); copied == wave || copiedFrames != 10 {
		c.fail("WaveCopy: got handle %#x with %d frames", copied, copiedFrames)
	}
	c.ok("UnloadWave copy", UnloadWave(copied))
	c.status("WaveCrop after unload", WaveCrop(copied, 0, 1), StatusInvalidResource)
	c.ok("UnloadWave", UnloadWave(wave))
	c.status("UnloadWave twice", UnloadWave(wave), StatusInvalidResource)
	_, err = LoadWaveSamples(wave)
	c.status("LoadWaveSamples after unload", err, StatusInvalidResource)
}

// testSound returns a sound of two seconds. It needs the audio device.
func testSound() (uint64, error) {
	wave, err := LoadWaveFromMemory(".wav", wavData(44100))
	if err != nil {
		return 0, err
	}
	defer UnloadWave(wave)
	return LoadSoundFromWave(wave)
}

// testMusic returns a music stream that plays two seconds from a temporary
// file. It needs the audio device.
func testMusic() (uint64, error) {
	path := filepath.Join(os.TempDir(), fmt.Sprintf("raylib-km-music-%d.wav", os.Getpid()))
	if err := os.WriteFile(path, wavData(44100), 0o600); err != nil {
		return 0, err
	}
	defer os.Remove(path)
	return LoadMusicStream(path)
}

// audioChecks verifies the audio device state and the sound and music
// handles. The memory build plays audio through miniaudio's null backend.
func audioChecks(c *checker) {
	_, err := testSound()
	c.status("LoadSoundFromWave before InitAudioDevice", err, StatusNoAudioDevice)
	_, err = LoadSoundAlias(1)
	c.status("LoadSoundAlias before InitAudioDevice", err, StatusNoAudioDevice)
	c.status("CloseAudioDevice before InitAudioDevice", CloseAudioDevice(), StatusNoAudioDevice)
	c.ok("InitAudioDevice", InitAudioDevice())
	c.status("InitAudioDevice twice", InitAudioDevice(), StatusAudioAlreadyOpen)
	// Effects are measured before anything else plays.
	audioEffectChecks(c)

	sound, err := testSound()
	c.ok("LoadSoundFromWave", err)
	if frames, err := GetSoundFrameCount(sound); err != nil || frames == 0 {
		c.fail("GetSoundFrameCount: got %d, %v", frames, err)
	}
	_, err = LoadSound("raylib-km-sound")
	c.status("LoadSound without an extension", err, StatusInvalidArgument)
	c.ok("PlaySound", PlaySound(sound))
	if playing, err := IsSoundPlaying(sound); err != nil || !playing {
		c.fail("IsSoundPlaying after PlaySound: got %v, %v", playing, err)
	}
	c.ok("StopSound", StopSound(sound))
	if playing, err := IsSoundPlaying(sound); err != nil || playing {
		c.fail("IsSoundPlaying after StopSound: got %v, %v", playing, err)
	}
	for _, pitch := range []float32{1e-30, 0.0009, 1001} {
		c.status(fmt.Sprintf("SetSoundPitch %g", pitch), SetSoundPitch(sound, pitch), StatusInvalidArgument)
	}
	for _, pitch := range []float32{0, -1, 0.5, 2} {
		c.ok(fmt.Sprintf("SetSoundPitch %g", pitch), SetSoundPitch(sound, pitch))
	}

	music, err := testMusic()
	c.ok("LoadMusicStream", err)
	length, err := GetMusicTimeLength(music)
	c.ok("GetMusicTimeLength", err)
	if want := float32(2); length < want*0.99 || length > want*1.01 {
		c.fail("GetMusicTimeLength: got %g, want %g", length, want)
	}
	if looping, err := GetMusicLooping(music); err != nil || !looping {
		c.fail("GetMusicLooping: got %v, %v", looping, err)
	}
	for _, position := range []float32{-0.001, length * 2, 1e30} {
		c.status(fmt.Sprintf("SeekMusicStream %g", position), SeekMusicStream(music, position), StatusInvalidArgument)
	}
	c.ok("SeekMusicStream", SeekMusicStream(music, length/2))
	c.ok("PlayMusicStream", PlayMusicStream(music))
	c.ok("UpdateMusicStream", UpdateMusicStream(music))
	if playing, err := IsMusicStreamPlaying(music); err != nil || !playing {
		c.fail("IsMusicStreamPlaying after PlayMusicStream: got %v, %v", playing, err)
	}

	// Stream and sound data must match the stored format and length.
	stream, err := LoadAudioStream(22050, 16, 2)
	c.ok("LoadAudioStream", err)
	c.ok("UpdateAudioStreamInt16", UpdateAudioStreamInt16(stream, []int16{1, 2}))
	c.status("UpdateAudioStreamInt16 partial frame", UpdateAudioStreamInt16(stream, []int16{1}), StatusInvalidArgument)
	c.status("UpdateAudioStreamFloat wrong sample size", UpdateAudioStreamFloat(stream, []float32{0, 0}), StatusInvalidArgument)
	c.status("UpdateAudioStreamUint8 wrong sample size", UpdateAudioStreamUint8(stream, []byte{0, 0}), StatusInvalidArgument)
	c.status("UpdateAudioStreamInt16 unknown handle", UpdateAudioStreamInt16(stream+1, []int16{1, 2}), StatusInvalidResource)
	for _, format := range [][3]uint32{{22050, 24, 1}, {22050, 16, 0}, {22050, 16, 255}, {0, 16, 1}, {384001, 16, 1}} {
		_, err = LoadAudioStream(format[0], format[1], format[2])
		c.status(fmt.Sprintf("LoadAudioStream %v", format), err, StatusInvalidArgument)
	}
	soundFrames, _ := GetSoundFrameCount(sound)
	c.ok("UpdateSound", UpdateSound(sound, make([]float32, 2*soundFrames)))
	c.status("UpdateSound too long", UpdateSound(sound, make([]float32, 2*soundFrames+2)), StatusInvalidArgument)
	c.status("UpdateSound partial frame", UpdateSound(sound, make([]float32, 1)), StatusInvalidArgument)

	memoryMusic := musicFromMemoryChecks(c)
	// A sound with two aliases left for CloseAudioDevice.
	for i := 0; i < 2; i++ {
		_, err = LoadSoundAlias(sound)
		c.ok("LoadSoundAlias left", err)
	}
	// The capture, master effects and stream effects left for
	// CloseAudioDevice.
	c.ok("StartAudioCapture left", StartAudioCapture(16))
	c.ok("SetMasterEffects left", SetMasterEffects([]float32{1000, 0, 0.1, 0.5, 0.5}))
	c.ok("SetMusicEffects left", SetMusicEffects(memoryMusic, []float32{0, 0, 0.1, 0.5, 0.5}))

	// Closing the device unloads the remaining sounds, music and streams.
	c.ok("CloseAudioDevice with loaded sound and music", CloseAudioDevice())
	_, err = IsSoundPlaying(sound)
	c.status("IsSoundPlaying after CloseAudioDevice", err, StatusNoAudioDevice)
	c.ok("InitAudioDevice again", InitAudioDevice())
	_, err = IsSoundPlaying(sound)
	c.status("sound from the previous device", err, StatusInvalidResource)
	c.status("music from the previous device", UnloadMusicStream(music), StatusInvalidResource)
	c.status("music from memory from the previous device", UnloadMusicStream(memoryMusic), StatusInvalidResource)
	_, err = ReadAudioCapture()
	c.status("ReadAudioCapture after CloseAudioDevice", err, StatusInvalidArgument)
	c.status("stream from the previous device", UnloadAudioStream(stream), StatusInvalidResource)
	sound, err = testSound()
	c.ok("LoadSoundFromWave on the new device", err)
	c.ok("UnloadSound", UnloadSound(sound))
	c.status("UnloadSound twice", UnloadSound(sound), StatusInvalidResource)
	c.ok("CloseAudioDevice", CloseAudioDevice())
}

// constantWAV returns a WAV file of the given number of frames of 16-bit
// mono samples at 22050 Hz, all of the given value.
func constantWAV(frames int, value int16) []byte {
	data := wavData(frames)
	for i := 0; i < frames; i++ {
		binary.LittleEndian.PutUint16(data[44+2*i:], uint16(value))
	}
	return data
}

// captureMean waits for the audio thread to play the given time and returns
// the mean of the left channel over the captured frames. update is called
// while waiting, for music streams.
func captureMean(c *checker, wait time.Duration, update func()) float64 {
	deadline := time.Now().Add(wait)
	for time.Now().Before(deadline) {
		if update != nil {
			update()
		}
		time.Sleep(5 * time.Millisecond)
	}
	samples, err := ReadAudioCapture()
	c.ok("ReadAudioCapture", err)
	if len(samples) < 2 {
		c.fail("ReadAudioCapture: got %d samples", len(samples))
		return math.NaN()
	}
	sum := 0.0
	for i := 0; i < len(samples); i += 2 {
		sum += float64(samples[i])
	}
	return sum / float64(len(samples)/2)
}

// audioEffectChecks covers the effects and the capture that rkm_audio.c runs
// on the audio thread. A constant signal makes the results independent of the
// timing: a high-pass filter removes it, and a delay adds its delayed copy.
func audioEffectChecks(c *checker) {
	_, err := ReadAudioCapture()
	c.status("ReadAudioCapture before StartAudioCapture", err, StatusInvalidArgument)
	for _, frames := range []int32{0, -1, 65537} {
		c.status(fmt.Sprintf("StartAudioCapture %d", frames), StartAudioCapture(frames), StatusInvalidArgument)
	}
	// 2048 frames are about 43 ms at 48000 Hz, shorter than each wait.
	c.ok("StartAudioCapture", StartAudioCapture(2048))

	wave, err := LoadWaveFromMemory(".wav", constantWAV(22050*3, 16384))
	c.ok("LoadWaveFromMemory", err)
	sound, err := LoadSoundFromWave(wave)
	c.ok("LoadSoundFromWave", err)
	c.ok("UnloadWave", UnloadWave(wave))
	c.ok("PlaySound constant", PlaySound(sound))
	plain := captureMean(c, 200*time.Millisecond, nil)
	if plain < 0.3 || plain > 0.7 {
		c.fail("captured constant signal: mean %g, want about 0.5", plain)
	}

	off := []float32{0, 0, 0, 0, 0}
	// A low-pass filter keeps a constant signal.
	c.ok("SetMasterEffects low-pass", SetMasterEffects([]float32{200, 0, 0, 0, 0}))
	if mean := captureMean(c, 200*time.Millisecond, nil); math.Abs(mean-plain) > 0.05 {
		c.fail("master low-pass: mean %g, want %g", mean, plain)
	}
	c.ok("SetMasterEffects high-pass", SetMasterEffects([]float32{0, 100, 0, 0, 0}))
	if mean := captureMean(c, 200*time.Millisecond, nil); math.Abs(mean) > 0.05 {
		c.fail("master high-pass: mean %g, want about 0", mean)
	}
	// With feedback f and mix 1, the delayed copy of a constant x settles at
	// x/(1-f), so the output settles at x + x/(1-f).
	c.ok("SetMasterEffects delay", SetMasterEffects([]float32{0, 0, 0.05, 0.5, 1}))
	if mean := captureMean(c, 400*time.Millisecond, nil); math.Abs(mean-3*plain) > 0.1*plain {
		c.fail("master delay: mean %g, want %g", mean, 3*plain)
	}
	c.ok("SetMasterEffects off", SetMasterEffects(off))
	c.ok("ClearMasterEffects", ClearMasterEffects())
	if mean := captureMean(c, 200*time.Millisecond, nil); math.Abs(mean-plain) > 0.05 {
		c.fail("after ClearMasterEffects: mean %g, want %g", mean, plain)
	}
	c.ok("StopSound", StopSound(sound))

	// Aliases share the sample data with their source. Unloading the source
	// first leaves the data to the aliases; AddressSanitizer reports a use
	// after free or a leak if the shim unloads a sound of a group with the
	// wrong raylib function.
	alias, err := LoadSoundAlias(sound)
	c.ok("LoadSoundAlias", err)
	sourceFrames, _ := GetSoundFrameCount(sound)
	if frames, err := GetSoundFrameCount(alias); err != nil || frames == 0 || frames != sourceFrames {
		c.fail("GetSoundFrameCount of an alias: got %d, %v, want %d", frames, err, sourceFrames)
	}
	c.ok("UnloadSound source of an alias", UnloadSound(sound))
	_, err = LoadSoundAlias(sound)
	c.status("LoadSoundAlias of an unloaded sound", err, StatusInvalidResource)
	c.ok("PlaySound alias", PlaySound(alias))
	if mean := captureMean(c, 200*time.Millisecond, nil); math.Abs(mean-plain) > 0.05 {
		c.fail("alias after its source is unloaded: mean %g, want %g", mean, plain)
	}
	second, err := LoadSoundAlias(alias)
	c.ok("LoadSoundAlias of an alias", err)
	c.ok("StopSound alias", StopSound(alias))
	c.ok("UnloadSound first alias", UnloadSound(alias))
	c.ok("PlaySound second alias", PlaySound(second))
	if mean := captureMean(c, 200*time.Millisecond, nil); math.Abs(mean-plain) > 0.05 {
		c.fail("alias of an alias: mean %g, want %g", mean, plain)
	}
	c.ok("StopSound second alias", StopSound(second))
	c.ok("UnloadSound last alias", UnloadSound(second))
	c.status("UnloadSound last alias twice", UnloadSound(second), StatusInvalidResource)

	// Effects of a music stream.
	music, err := LoadMusicStreamFromMemory(".wav", constantWAV(22050*3, 16384))
	c.ok("LoadMusicStreamFromMemory", err)
	c.ok("PlayMusicStream", PlayMusicStream(music))
	update := func() { UpdateMusicStream(music) }
	if mean := captureMean(c, 200*time.Millisecond, update); math.Abs(mean-plain) > 0.05 {
		c.fail("music without effects: mean %g, want %g", mean, plain)
	}
	c.ok("SetMusicEffects high-pass", SetMusicEffects(music, []float32{0, 100, 0, 0, 0}))
	if mean := captureMean(c, 200*time.Millisecond, update); math.Abs(mean) > 0.05 {
		c.fail("music high-pass: mean %g, want about 0", mean)
	}
	c.ok("SetMusicEffects low-pass", SetMusicEffects(music, []float32{200, 0, 0, 0, 0}))
	if mean := captureMean(c, 200*time.Millisecond, update); math.Abs(mean-plain) > 0.05 {
		c.fail("music low-pass keeps a constant signal: mean %g, want %g", mean, plain)
	}
	c.ok("ClearMusicEffects", ClearMusicEffects(music))
	c.ok("ClearMusicEffects without effects", ClearMusicEffects(music))

	// Invalid parameters.
	nan := float32(math.NaN())
	for _, values := range [][]float32{
		{5, 0, 0, 0, 0}, {0, 5, 0, 0, 0}, {30000, 0, 0, 0, 0}, {nan, 0, 0, 0, 0}, {-1, 0, 0, 0, 0},
		{0, 0, 1.01, 0, 0}, {0, 0, 0.1, 0.96, 0}, {0, 0, 0.1, 0, 1.01}, {0, 0, float32(math.Inf(1)), 0, 0},
		{0, 0, 0, 0}, {0, 0, 0, 0, 0, 0},
	} {
		c.status(fmt.Sprintf("SetMusicEffects %v", values), SetMusicEffects(music, values), StatusInvalidArgument)
		c.status(fmt.Sprintf("SetMasterEffects %v", values), SetMasterEffects(values), StatusInvalidArgument)
	}

	// Up to 16 music streams have effects at a time. Unloading a stream
	// frees its slot.
	streams := []uint64{music}
	for i := 1; i < 16; i++ {
		other, err := LoadMusicStreamFromMemory(".wav", wavData(100))
		c.ok("LoadMusicStreamFromMemory", err)
		streams = append(streams, other)
	}
	for _, stream := range streams {
		c.ok("SetMusicEffects slot", SetMusicEffects(stream, off))
	}
	extra, err := LoadMusicStreamFromMemory(".wav", wavData(100))
	c.ok("LoadMusicStreamFromMemory", err)
	c.status("SetMusicEffects 17th stream", SetMusicEffects(extra, off), StatusInvalidArgument)
	c.ok("UnloadMusicStream with effects", UnloadMusicStream(streams[1]))
	c.ok("SetMusicEffects after a slot is freed", SetMusicEffects(extra, off))
	c.status("SetMusicEffects unloaded stream", SetMusicEffects(streams[1], off), StatusInvalidResource)
	c.status("ClearMusicEffects unloaded stream", ClearMusicEffects(streams[1]), StatusInvalidResource)
	for _, stream := range append(streams, extra) {
		UnloadMusicStream(stream)
	}
	c.ok("StopAudioCapture", StopAudioCapture())
	c.ok("StopAudioCapture again", StopAudioCapture())
	_, err = ReadAudioCapture()
	c.status("ReadAudioCapture after StopAudioCapture", err, StatusInvalidArgument)
}

// musicFromMemoryChecks covers LoadMusicStreamFromMemory, whose stream reads
// the file data while it plays. It returns a stream left for
// CloseAudioDevice.
func musicFromMemoryChecks(c *checker) uint64 {
	data := wavData(44100)
	music, err := LoadMusicStreamFromMemory(".wav", data)
	c.ok("LoadMusicStreamFromMemory", err)
	// The stream does not depend on the caller's slice.
	for i := range data {
		data[i] = 0
	}
	length, err := GetMusicTimeLength(music)
	c.ok("GetMusicTimeLength from memory", err)
	if length < 1.98 || length > 2.02 {
		c.fail("GetMusicTimeLength from memory: got %g, want 2", length)
	}
	c.ok("PlayMusicStream from memory", PlayMusicStream(music))
	for i := 0; i < 4; i++ {
		c.ok("UpdateMusicStream from memory", UpdateMusicStream(music))
	}
	c.ok("SeekMusicStream from memory", SeekMusicStream(music, 1))
	c.ok("UpdateMusicStream after seeking", UpdateMusicStream(music))
	c.ok("UnloadMusicStream from memory", UnloadMusicStream(music))
	c.status("UnloadMusicStream from memory twice", UnloadMusicStream(music), StatusInvalidResource)

	_, err = LoadMusicStreamFromMemory(".wav", nil)
	c.status("LoadMusicStreamFromMemory empty", err, StatusInvalidArgument)
	_, err = LoadMusicStreamFromMemory(".wav", []byte("not a wave"))
	c.status("LoadMusicStreamFromMemory invalid data", err, StatusLoadFailed)
	_, err = LoadMusicStreamFromMemory(".xyz", wavData(100))
	c.status("LoadMusicStreamFromMemory unknown type", err, StatusLoadFailed)
	_, err = LoadMusicStreamFromMemory(strings.Repeat("a", 5000), wavData(100))
	c.status("LoadMusicStreamFromMemory long type", err, StatusInvalidArgument)

	left, err := LoadMusicStreamFromMemory(".wav", wavData(44100))
	c.ok("LoadMusicStreamFromMemory left", err)
	c.ok("PlayMusicStream left", PlayMusicStream(left))
	c.ok("UpdateMusicStream left", UpdateMusicStream(left))
	return left
}

// testTTF returns a TrueType font with 1024 units per em, an ascent of 768
// and a descent of 256. ' ' is an empty glyph; 'A' and '?' share a filled
// square that advances 1024 units. tests/api/fonts.km builds the same font.
func testTTF() []byte {
	be := func(data []byte, value, size int) []byte {
		for i := size - 1; i >= 0; i-- {
			data = append(data, byte(value>>(8*i)))
		}
		return data
	}
	words := func(values ...int) []byte {
		var data []byte
		for _, v := range values {
			data = be(data, v, 2)
		}
		return data
	}
	head := be(be(be(be(nil, 0x00010000, 4), 0x00010000, 4), 0, 4), 0x5F0F3CF5, 4)
	head = append(head, words(0, 1024)...)
	head = append(head, make([]byte, 16)...)
	head = append(head, words(0, 0, 1024, 768, 0, 8, 2, 0, 0)...)
	hhea := be(nil, 0x00010000, 4)
	hhea = append(hhea, words(768, -256, 0, 1024, 0, 0, 896, 1, 0, 0, 0, 0, 0, 0, 0, 3)...)
	maxp := append(be(nil, 0x00005000, 4), words(3)...)
	hmtx := words(512, 0, 1024, 128, 512, 0)
	glyf := words(1, 128, 0, 896, 640, 3, 0)
	glyf = append(glyf, 1, 1, 1, 1)
	glyf = append(glyf, words(128, 0, 768, 0, 0, 640, 0, -640)...)
	loca := words(0, 0, len(glyf)/2, len(glyf)/2)
	cmap := append(words(0, 1, 3, 1), be(nil, 12, 4)...)
	cmap = append(cmap, words(4, 48, 0, 8, 8, 2, 0, 32, 63, 65, 0xFFFF, 0, 32, 63, 65, 0xFFFF, 2-32, 1-63, 1-65, 1, 0, 0, 0, 0)...)

	tags := []string{"cmap", "glyf", "head", "hhea", "hmtx", "loca", "maxp"}
	tables := [][]byte{cmap, glyf, head, hhea, hmtx, loca, maxp}
	font := be(nil, 0x00010000, 4)
	font = append(font, words(len(tables), 64, 2, 16*len(tables)-64)...)
	offset := 12 + 16*len(tables)
	for i, table := range tables {
		font = append(font, tags[i]...)
		font = be(be(be(font, 0, 4), offset, 4), len(table), 4)
		offset += (len(table) + 3) / 4 * 4
	}
	for _, table := range tables {
		font = append(font, table...)
		for len(font)%4 != 0 {
			font = append(font, 0)
		}
	}
	return font
}

// testShader returns raylib's default shader. The software renderer has no
// shaders, so the memory build reports a failed load.
func testShader() (uint64, error) {
	return LoadShaderFromMemory("", "")
}

// testModel returns a model of a unit cube.
func testModel() (uint64, error) {
	mesh, err := GenMeshCube(1, 1, 1)
	if err != nil {
		return 0, err
	}
	return LoadModelFromMesh(mesh)
}

// testIQM returns an IQM model of one triangle bound to one bone, with one
// two-frame animation named "anim" that moves the bone 2 units along x.
func testIQM() []byte {
	le := binary.LittleEndian
	u32 := func(data []byte, values ...uint32) []byte {
		for _, value := range values {
			data = le.AppendUint32(data, value)
		}
		return data
	}
	f32 := func(data []byte, values ...float32) []byte {
		for _, value := range values {
			data = le.AppendUint32(data, math.Float32bits(value))
		}
		return data
	}
	const (
		ofsText     = 124
		ofsMeshes   = ofsText + 64
		ofsArrays   = ofsMeshes + 24
		ofsPosition = ofsArrays + 3*20
		ofsIndexes  = ofsPosition + 36
		ofsWeights  = ofsIndexes + 12
		ofsTriangle = ofsWeights + 12
		ofsJoints   = ofsTriangle + 12
		ofsPoses    = ofsJoints + 48
		ofsAnims    = ofsPoses + 88
		ofsFrames   = ofsAnims + 20
		size        = ofsFrames + 4
	)
	data := append([]byte("INTERQUAKEMODEL"), 0)
	data = u32(data, 2, size, 0)
	data = u32(data, 64, ofsText, 1, ofsMeshes, 3, 3, ofsArrays, 1, ofsTriangle, 0)
	data = u32(data, 1, ofsJoints, 1, ofsPoses, 1, ofsAnims, 2, 1, ofsFrames, 0, 0, 0, 0, 0)
	// Text: the empty name at 0 and the animation name at 1. raylib copies
	// 32 bytes from each name offset.
	text := make([]byte, 64)
	copy(text[1:], "anim")
	data = append(data, text...)
	data = u32(data, 0, 0, 0, 3, 0, 1)
	// Vertex arrays: positions (float), blend indexes and weights (ubyte).
	data = u32(data, 0, 0, 7, 3, ofsPosition, 4, 0, 1, 4, ofsIndexes, 5, 0, 1, 4, ofsWeights)
	data = f32(data, -2, -2, 0, 0, 2, 0, 2, -2, 0)
	data = append(data, make([]byte, 12)...)
	data = append(data, 255, 0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0)
	data = u32(data, 0, 1, 2)
	// Joint: no parent, identity bind pose.
	data = u32(data, 0, 0xffffffff)
	data = f32(data, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1)
	// Pose: translation x animated (mask 1), offset 0 and scale 1.
	data = u32(data, 0xffffffff, 1)
	data = f32(data, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1)
	data = f32(data, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0)
	data = u32(data, 1, 0, 2)
	data = f32(data, 30)
	data = u32(data, 0)
	data = le.AppendUint16(data, 0)
	data = le.AppendUint16(data, 2)
	return data
}

// testModelAnimation loads the animation of testIQM.
func testModelAnimation() (uint64, error) {
	path := filepath.Join(os.TempDir(), fmt.Sprintf("raylib-km-anim-%d.iqm", os.Getpid()))
	if err := os.WriteFile(path, testIQM(), 0o600); err != nil {
		return 0, err
	}
	defer os.Remove(path)
	animations, err := LoadModelAnimations(path)
	if err != nil {
		return 0, err
	}
	for _, animation := range animations[1:] {
		UnloadModelAnimations(animation)
	}
	return animations[0], nil
}

// animationChecks loads the skinned model and animation of testIQM, poses
// the model, and checks the arguments the animation functions reject.
func animationChecks(c *checker) {
	directory, err := os.MkdirTemp("", "raylib-km-iqm-")
	c.ok("MkdirTemp", err)
	if err != nil {
		return
	}
	defer os.RemoveAll(directory)
	path := filepath.Join(directory, "triangle.iqm")
	if err := os.WriteFile(path, testIQM(), 0o600); err != nil {
		c.fail("write IQM file: %v", err)
		return
	}
	model, err := LoadModel(path)
	c.ok("LoadModel IQM", err)
	animations, err := LoadModelAnimations(path)
	c.ok("LoadModelAnimations", err)
	if err != nil || len(animations) != 1 {
		c.fail("LoadModelAnimations: got %d animations, want 1", len(animations))
		return
	}
	anim := animations[0]
	if name, err := GetModelAnimationName(anim); err != nil || name != "anim" {
		c.fail("GetModelAnimationName: got %q, %v", name, err)
	}
	if valid, err := IsModelAnimationValid(model, anim); err != nil || !valid {
		c.fail("IsModelAnimationValid: got %v, %v", valid, err)
	}
	for _, frame := range []float32{0, 0.5, 1, 2, 7.25, 1e6} {
		c.ok(fmt.Sprintf("UpdateModelAnimation frame %v", frame), UpdateModelAnimation(model, anim, frame))
	}
	c.ok("UpdateModelAnimationEx", UpdateModelAnimationEx(model, anim, 0, anim, 1, 0.5))
	for _, frame := range []float32{-1, -0.5, float32(math.NaN()), float32(math.Inf(1)), 1e30} {
		c.status(fmt.Sprintf("UpdateModelAnimation frame %v", frame), UpdateModelAnimation(model, anim, frame), StatusInvalidArgument)
		c.status(fmt.Sprintf("UpdateModelAnimationEx frame %v", frame), UpdateModelAnimationEx(model, anim, frame, anim, 0, 0), StatusInvalidArgument)
	}
	for _, blend := range []float32{-0.1, 1.1, float32(math.NaN())} {
		c.status(fmt.Sprintf("UpdateModelAnimationEx blend %v", blend), UpdateModelAnimationEx(model, anim, 0, anim, 0, blend), StatusInvalidArgument)
	}

	// A model without a skeleton has no bones for the animation.
	plain, err := testModel()
	c.ok("testModel", err)
	if valid, err := IsModelAnimationValid(plain, anim); err != nil || valid {
		c.fail("IsModelAnimationValid without a skeleton: got %v, %v", valid, err)
	}
	c.status("UpdateModelAnimation without a skeleton", UpdateModelAnimation(plain, anim, 0), StatusInvalidArgument)
	c.status("UpdateModelAnimationEx without a skeleton", UpdateModelAnimationEx(plain, anim, 0, anim, 0, 0), StatusInvalidArgument)
	c.ok("UnloadModel plain", UnloadModel(plain))

	c.ok("UnloadModelAnimations", UnloadModelAnimations(anim))
	c.status("UnloadModelAnimations twice", UnloadModelAnimations(anim), StatusInvalidResource)
	c.status("UpdateModelAnimation unloaded", UpdateModelAnimation(model, anim, 0), StatusInvalidResource)
	_, err = GetModelAnimationName(anim)
	c.status("GetModelAnimationName unloaded", err, StatusInvalidResource)
	c.ok("UnloadModel IQM", UnloadModel(model))

	_, err = LoadModelAnimations(filepath.Join(directory, "missing.iqm"))
	c.status("LoadModelAnimations missing file", err, StatusLoadFailed)
	_, err = LoadModelAnimations(filepath.Join(directory, "triangle.obj"))
	c.status("LoadModelAnimations unsupported extension", err, StatusLoadFailed)
}

// shaderChecks verifies the shader functions with the software renderer,
// which cannot load shaders: loads fail, and the other functions reject
// handles that were never issued.
func shaderChecks(c *checker) {
	_, err := testShader()
	c.status("LoadShaderFromMemory default", err, StatusLoadFailed)
	_, err = LoadShaderFromMemory("#version 330\nvoid main() {}\n", "")
	c.status("LoadShaderFromMemory vertex shader", err, StatusLoadFailed)
	_, err = LoadShader("", "raylib-km-missing.fs")
	c.status("LoadShader missing file", err, StatusLoadFailed)
	_, err = GetShaderLocation(1, "u")
	c.status("GetShaderLocation unknown handle", err, StatusInvalidResource)
	c.status("SetShaderValueFloat unknown handle", SetShaderValueFloat(1, 0, []float32{1}, 0, 1), StatusInvalidResource)
	c.status("BeginShaderMode unknown handle", BeginShaderMode(1), StatusInvalidResource)
	c.status("UnloadShader unknown handle", UnloadShader(1), StatusInvalidResource)
	c.ok("EndShaderMode", EndShaderMode())
}

// fileHookChecks covers the file access hooks of rkm_files.c. The callbacks
// run inside a binding call, so they must not call the binding themselves.
func fileHookChecks(c *checker) {
	directory, err := os.MkdirTemp("", "raylib-km-hooks-")
	if err != nil {
		c.fail("MkdirTemp: %v", err)
		return
	}
	defer os.RemoveAll(directory)
	onDisk := filepath.Join(directory, "disk.txt")
	if err := os.WriteFile(onDisk, []byte("from disk"), 0o600); err != nil {
		c.fail("WriteFile: %v", err)
	}
	image, err := GenImageColor(3, 2, Color{R: 1, G: 2, B: 3, A: 255})
	c.ok("GenImageColor", err)
	png, err := ExportImageToMemory(image, ".png")
	c.ok("ExportImageToMemory", err)
	c.ok("UnloadImage", UnloadImage(image))

	var requested []string
	loader, err := RegisterFileDataLoaderHook(func(fileName string) []byte {
		requested = append(requested, fileName)
		switch fileName {
		case "pack/image.png":
			return png
		case "pack/panic":
			panic("loader failure")
		}
		return nil
	})
	c.ok("RegisterFileDataLoaderHook", err)
	_, err = RegisterFileDataLoaderHook(func(string) []byte { return nil })
	c.status("RegisterFileDataLoaderHook twice", err, StatusInvalidArgument)
	if data, err := LoadFileData("pack/image.png"); err != nil || string(data) != string(png) {
		c.fail("LoadFileData from the hook: got %d bytes, %v", len(data), err)
	}
	if image, err := LoadImage("pack/image.png"); err != nil {
		c.fail("LoadImage from the hook: %v", err)
	} else {
		if width, _ := GetImageWidth(image); width != 3 {
			c.fail("LoadImage from the hook: width %d", width)
		}
		c.ok("UnloadImage", UnloadImage(image))
	}
	if data, err := LoadFileData(onDisk); err != nil || string(data) != "from disk" {
		c.fail("LoadFileData falls back to the file system: got %q, %v", data, err)
	}
	_, err = LoadFileData("pack/missing.png")
	c.status("LoadFileData of a file neither the hook nor the disk has", err, StatusLoadFailed)
	if len(requested) < 4 || requested[0] != "pack/image.png" {
		c.fail("loader requests: %q", requested)
	}
	_, err = LoadFileData("pack/panic")
	c.status("LoadFileData after a panic in the hook", err, StatusLoadFailed)
	var panicked *CallbackPanicError
	if !errors.As(loader.CallbackError(), &panicked) {
		c.fail("CallbackError after a panic: %v", loader.CallbackError())
	}
	c.ok("FileDataLoaderHook Close", loader.Close())
	_, err = LoadFileData("pack/image.png")
	c.status("LoadFileData after the hook is closed", err, StatusLoadFailed)

	saved := map[string]string{}
	dataSaver, err := RegisterFileDataSaverHook(func(fileName string, data []byte) bool {
		saved[fileName] = string(data)
		return fileName != "pack/refused"
	})
	c.ok("RegisterFileDataSaverHook", err)
	if ok, err := SaveFileData(filepath.Join(directory, "saved.bin"), []byte{1, 2, 3}); err != nil || !ok {
		c.fail("SaveFileData through the hook: got %v, %v", ok, err)
	}
	if saved[filepath.Join(directory, "saved.bin")] != "\x01\x02\x03" {
		c.fail("SaveFileData hook data: %q", saved)
	}
	if _, err := os.Stat(filepath.Join(directory, "saved.bin")); err == nil {
		c.fail("SaveFileData wrote the file although the hook handled it")
	}
	if ok, err := SaveFileData("pack/refused", []byte{1}); err != nil || ok {
		c.fail("SaveFileData refused by the hook: got %v, %v", ok, err)
	}
	c.ok("FileDataSaverHook Close", dataSaver.Close())

	textLoader, err := RegisterFileTextLoaderHook(func(fileName string) string {
		if fileName == "pack/notes.txt" {
			return "from the hook"
		}
		return ""
	})
	c.ok("RegisterFileTextLoaderHook", err)
	if text, err := LoadFileText("pack/notes.txt"); err != nil || text != "from the hook" {
		c.fail("LoadFileText from the hook: got %q, %v", text, err)
	}
	if text, err := LoadFileText(onDisk); err != nil || text != "from disk" {
		c.fail("LoadFileText falls back to the file system: got %q, %v", text, err)
	}
	c.ok("FileTextLoaderHook Close", textLoader.Close())

	textSaver, err := RegisterFileTextSaverHook(func(fileName string, text string) bool {
		saved[fileName] = text
		return true
	})
	c.ok("RegisterFileTextSaverHook", err)
	if ok, err := SaveFileText("pack/out.txt", "saved text"); err != nil || !ok || saved["pack/out.txt"] != "saved text" {
		c.fail("SaveFileText through the hook: got %v, %v, %q", ok, err, saved)
	}
	c.ok("FileTextSaverHook Close", textSaver.Close())
	if ok, err := SaveFileText(filepath.Join(directory, "after.txt"), "disk"); err != nil || !ok {
		c.fail("SaveFileText after the hook is closed: got %v, %v", ok, err)
	}
	if data, err := os.ReadFile(filepath.Join(directory, "after.txt")); err != nil || string(data) != "disk" {
		c.fail("SaveFileText writes the file after the hook is closed: got %q, %v", data, err)
	}
}

// fontImage returns an image font: glyphs of the given widths and height on
// lines, filled with white and separated by one magenta pixel.
func fontImage(c *checker, glyphHeight int32, lines ...[]int32) uint64 {
	magenta := Color{R: 255, G: 0, B: 255, A: 255}
	white := Color{R: 255, G: 255, B: 255, A: 255}
	width := int32(1)
	for _, line := range lines {
		lineWidth := int32(1)
		for _, glyph := range line {
			lineWidth += glyph + 1
		}
		width = max(width, lineWidth)
	}
	height := 1 + int32(len(lines))*(glyphHeight+1)
	image, err := GenImageColor(width, height, magenta)
	c.ok("GenImageColor font image", err)
	for row, line := range lines {
		x := int32(1)
		for _, glyph := range line {
			c.ok("ImageDrawRectangle glyph", ImageDrawRectangle(image, x, 1+int32(row)*(glyphHeight+1), glyph, glyphHeight, white))
			x += glyph + 1
		}
	}
	return image
}

// imageFontChecks covers the glyph layouts of image fonts that raylib does
// not handle. AddressSanitizer reports the ones that make raylib read or
// write outside the image or its arrays if the shim lets one through.
func imageFontChecks(c *checker) {
	magenta := Color{R: 255, G: 0, B: 255, A: 255}
	white := Color{R: 255, G: 255, B: 255, A: 255}
	load := func(name string, image uint64, firstChar int32, want int32) {
		font, err := LoadFontFromImage(image, magenta, firstChar)
		if want != 0 {
			c.status(name, err, want)
			return
		}
		c.ok(name, err)
		if count, err := GetFontGlyphCount(font); err != nil || count == 0 {
			c.fail("%s: glyph count %d, %v", name, count, err)
		}
		c.ok(name+" UnloadFont", UnloadFont(font))
	}

	image := fontImage(c, 5, []int32{3, 2}, []int32{4})
	font, err := LoadFontFromImage(image, magenta, 65)
	c.ok("LoadFontFromImage", err)
	if count, err := GetFontGlyphCount(font); err != nil || count != 3 {
		c.fail("LoadFontFromImage glyph count: got %d, %v", count, err)
	}
	if size, err := GetFontBaseSize(font); err != nil || size != 5 {
		c.fail("LoadFontFromImage base size: got %d, %v", size, err)
	}
	c.ok("UnloadFont image font", UnloadFont(font))
	load("LoadFontFromImage negative first character", image, -1, StatusInvalidArgument)
	load("LoadFontFromImage characters past 0x10FFFF", image, 0x10FFFE, StatusLoadFailed)
	load("LoadFontFromImage characters up to 0x10FFFF", image, 0x10FFFD, 0)

	path := filepath.Join(os.TempDir(), fmt.Sprintf("raylib-km-font-%d.png", os.Getpid()))
	if exported, err := ExportImage(image, path); err != nil || !exported {
		c.fail("ExportImage font: got %v, %v", exported, err)
	}
	if font, err := LoadFont(path); err != nil {
		c.fail("LoadFont image font: %v", err)
	} else {
		if count, _ := GetFontGlyphCount(font); count != 3 {
			c.fail("LoadFont image font glyph count: got %d", count)
		}
		c.ok("UnloadFont file image font", UnloadFont(font))
	}
	c.ok("UnloadImage font image", UnloadImage(image))

	// Only the key color: raylib reads one pixel past the image.
	image, _ = GenImageColor(4, 4, magenta)
	load("LoadFontFromImage key color only", image, 32, StatusLoadFailed)
	if exported, err := ExportImage(image, path); err != nil || !exported {
		c.fail("ExportImage key color only: got %v, %v", exported, err)
	}
	_, err = LoadFont(path)
	c.status("LoadFont image of the key color only", err, StatusLoadFailed)
	os.Remove(path)
	// A key-colored row followed by a row that starts with a glyph: raylib
	// finds no glyphs and reads the first one.
	c.ok("ImageDrawPixel", ImageDrawPixel(image, 0, 1, white))
	load("LoadFontFromImage glyph at the start of a row", image, 32, StatusLoadFailed)
	c.ok("UnloadImage", UnloadImage(image))
	// No spacing before the first glyph: raylib returns the default font.
	image, _ = GenImageColor(4, 4, white)
	load("LoadFontFromImage without spacing", image, 32, StatusLoadFailed)
	c.ok("UnloadImage", UnloadImage(image))

	// raylib's arrays hold 256 glyphs.
	widths := make([]int32, 256)
	for i := range widths {
		widths[i] = 1
	}
	image = fontImage(c, 2, widths)
	load("LoadFontFromImage 256 glyphs", image, 32, 0)
	c.ok("UnloadImage", UnloadImage(image))
	image = fontImage(c, 2, append(widths, 1))
	load("LoadFontFromImage 257 glyphs", image, 32, StatusLoadFailed)
	c.ok("UnloadImage", UnloadImage(image))
	image = fontImage(c, 2, widths[:128], widths[:128], []int32{1})
	load("LoadFontFromImage 257 glyphs on lines", image, 32, StatusLoadFailed)
	c.ok("UnloadImage", UnloadImage(image))

	// A second line shorter than the glyph height that the first line gives:
	// raylib's glyph rectangles reach below the font texture.
	image, _ = GenImageColor(5, 9, magenta)
	c.ok("ImageDrawRectangle", ImageDrawRectangle(image, 1, 1, 3, 5, white))
	c.ok("ImageDrawRectangle", ImageDrawRectangle(image, 1, 7, 3, 2, white))
	load("LoadFontFromImage line below the image", image, 32, StatusLoadFailed)
	c.ok("UnloadImage", UnloadImage(image))
}

// fontChecks verifies the font handles and the argument checks of the font
// functions. It returns a loaded font for checking that CloseWindow unloads
// it.
func fontChecks(c *checker) uint64 {
	font, err := LoadFontFromMemory(".ttf", testTTF(), 20, nil)
	c.ok("LoadFontFromMemory", err)
	if count, err := GetFontGlyphCount(font); err != nil || count != 3 {
		c.fail("GetFontGlyphCount: got %d, %v", count, err)
	}
	if size, err := MeasureTextEx(font, "AA", 20, 2); err != nil || size.X != 42 || size.Y != 20 {
		c.fail("MeasureTextEx: got %+v, %v", size, err)
	}
	_, err = LoadFontFromMemory(".ttf", make([]byte, 64), 20, nil)
	c.status("LoadFontFromMemory invalid data", err, StatusLoadFailed)
	for _, size := range []int32{0, -1, 1025} {
		_, err = LoadFontFromMemory(".ttf", testTTF(), size, nil)
		c.status(fmt.Sprintf("LoadFontFromMemory size %d", size), err, StatusInvalidArgument)
	}
	_, err = LoadFontFromMemory(".ttf", testTTF(), 32, make([]int32, 65537))
	c.status("LoadFontFromMemory too many codepoints", err, StatusInvalidArgument)
	_, err = LoadFontFromMemory(".ttf", testTTF(), 1024, make([]int32, 200))
	c.status("LoadFontFromMemory atlas too large", err, StatusInvalidArgument)
	for _, name := range []string{"raylib-km-missing.png", "raylib-km-missing", "raylib-km-missing.ttf"} {
		_, err = LoadFont(name)
		c.status("LoadFont missing file "+name, err, StatusLoadFailed)
	}
	imageFontChecks(c)

	// Images that ImageTextEx would resize to nothing, or create empty.
	for _, text := range []string{"", "\n"} {
		_, err = ImageTextEx(font, text, 20, 0, red)
		c.status(fmt.Sprintf("ImageTextEx %q", text), err, StatusInvalidArgument)
	}
	_, err = ImageTextEx(font, "AA", 0.5, 0, red)
	c.status("ImageTextEx resized to nothing", err, StatusInvalidArgument)
	_, err = ImageTextEx(font, "AA", 20, -100, red)
	c.status("ImageTextEx negative width", err, StatusInvalidArgument)
	image, err := ImageTextEx(font, "AA", 40, 0, red)
	c.ok("ImageTextEx", err)
	if width, _ := GetImageWidth(image); width != 80 {
		c.fail("ImageTextEx width: got %d, want 80", width)
	}
	c.ok("UnloadImage text", UnloadImage(image))

	// The default font is owned by raylib: closing its handle leaves it loaded.
	defaultFont, err := GetFontDefault()
	c.ok("GetFontDefault", err)
	c.ok("UnloadFont default", UnloadFont(defaultFont))
	c.status("UnloadFont default twice", UnloadFont(defaultFont), StatusInvalidResource)
	defaultFont, _ = GetFontDefault()
	if size, err := GetFontBaseSize(defaultFont); err != nil || size != 10 {
		c.fail("default font after UnloadFont: got %d, %v", size, err)
	}

	other, err := LoadFontFromMemory(".ttf", testTTF(), 16, []int32{65})
	c.ok("LoadFontFromMemory codepoints", err)
	c.ok("UnloadFont", UnloadFont(other))
	c.status("UnloadFont twice", UnloadFont(other), StatusInvalidResource)
	_, err = GetGlyphIndex(other, 65)
	c.status("GetGlyphIndex after unload", err, StatusInvalidResource)
	return font
}

// glyphChecks covers GetGlyphInfo, LoadFontData and GenImageFontAtlas, which
// return glyph images as handles and read the images of the glyphs passed in.
func glyphChecks(c *checker, font uint64) {
	// At 20 pixels the square of 'A' covers 16x13 pixels, drawn 2 pixels right
	// of and below the glyph origin; the space is an empty 10x20 image.
	glyph, err := GetGlyphInfo(font, 65)
	c.ok("GetGlyphInfo", err)
	if len(glyph) != 5 || glyph[1] != 65 || int32(glyph[2]) != 2 || int32(glyph[3]) != 2 || int32(glyph[4]) != 20 {
		c.fail("GetGlyphInfo: got %v", glyph)
	} else {
		if width, _ := GetImageWidth(glyph[0]); width != 16 {
			c.fail("GetGlyphInfo image width: got %d", width)
		}
		c.ok("UnloadImage glyph copy", UnloadImage(glyph[0]))
	}
	if size, err := MeasureTextEx(font, "A", 20, 0); err != nil || size.X != 20 {
		c.fail("font after closing a glyph copy: got %+v, %v", size, err)
	}
	if fallback, err := GetGlyphInfo(font, 90); err != nil || len(fallback) != 5 || fallback[1] != 63 {
		c.fail("GetGlyphInfo fallback: got %v, %v", fallback, err)
	} else {
		c.ok("UnloadImage fallback glyph", UnloadImage(fallback[0]))
	}
	_, err = GetGlyphInfo(0, 65)
	c.status("GetGlyphInfo unknown font", err, StatusInvalidResource)

	glyphs, err := LoadFontData(testTTF(), 20, nil, 0)
	c.ok("LoadFontData", err)
	if len(glyphs) != 15 || glyphs[1] != 32 || glyphs[6] != 63 || glyphs[11] != 65 || glyphs[4] != 10 {
		c.fail("LoadFontData: got %v", glyphs)
		return
	}
	for _, args := range []struct {
		name       string
		data       []byte
		size       int32
		codepoints []int32
		fontType   int32
		status     int32
	}{
		{"size 0", testTTF(), 0, nil, 0, StatusInvalidArgument},
		{"negative codepoint", testTTF(), 20, []int32{-1}, 0, StatusInvalidArgument},
		{"codepoint past Unicode", testTTF(), 20, []int32{0x110000}, 0, StatusInvalidArgument},
		{"type -1", testTTF(), 20, nil, -1, StatusInvalidArgument},
		{"type 3", testTTF(), 20, nil, 3, StatusInvalidArgument},
		{"too many codepoints", testTTF(), 32, make([]int32, 65537), 0, StatusInvalidArgument},
		{"empty data", nil, 20, nil, 0, StatusLoadFailed},
		{"not a font", make([]byte, 64), 20, nil, 0, StatusLoadFailed},
		{"no glyph found", testTTF(), 20, []int32{66}, 0, StatusLoadFailed},
	} {
		_, err = LoadFontData(args.data, args.size, args.codepoints, args.fontType)
		c.status("LoadFontData "+args.name, err, args.status)
	}
	_, err = LoadFontFromMemory(".ttf", testTTF(), 20, []int32{-1})
	c.status("LoadFontFromMemory negative codepoint", err, StatusInvalidArgument)
	for _, fontType := range []int32{1, 2} {
		other, err := LoadFontData(testTTF(), 20, []int32{65, 32}, fontType)
		c.ok(fmt.Sprintf("LoadFontData type %d", fontType), err)
		for i := 0; i < len(other); i += 5 {
			if other[i] != 0 {
				c.ok("UnloadImage glyph", UnloadImage(other[i]))
			}
		}
	}

	images := []uint64{glyphs[0], glyphs[5], glyphs[10]}
	values := []int32{32, 63, 65}
	atlas, err := GenImageFontAtlas(images, values, 20, 4, 0)
	c.ok("GenImageFontAtlas", err)
	want := []uint64{4, 4, 10, 20, 22, 4, 16, 13, 4, 32, 16, 13}
	if len(atlas) != 13 || fmt.Sprint(atlas[1:]) != fmt.Sprint(want) {
		c.fail("GenImageFontAtlas rectangles: got %v, want %v", atlas, want)
	} else {
		if width, _ := GetImageWidth(atlas[0]); width != 64 {
			c.fail("GenImageFontAtlas width: got %d", width)
		}
		c.ok("UnloadImage atlas", UnloadImage(atlas[0]))
	}
	packed, err := GenImageFontAtlas(images, values, 20, 1, 1)
	c.ok("GenImageFontAtlas skyline", err)
	if len(packed) == 13 {
		c.ok("UnloadImage skyline atlas", UnloadImage(packed[0]))
	}
	if empty, err := GenImageFontAtlas([]uint64{0, glyphs[10]}, []int32{66, 65}, 20, 0, 0); err != nil || len(empty) != 9 || empty[3] != 0 {
		c.fail("GenImageFontAtlas with a glyph without pixels: got %v, %v", empty, err)
	} else {
		c.ok("UnloadImage atlas with an empty glyph", UnloadImage(empty[0]))
	}
	colored, err := GenImageColor(4, 4, red)
	c.ok("GenImageColor", err)
	many := make([]uint64, 50)
	for i := range many {
		many[i] = glyphs[10]
	}
	for _, args := range []struct {
		name    string
		images  []uint64
		values  []int32
		size    int32
		padding int32
		method  int32
		status  int32
	}{
		{"no glyphs", nil, nil, 20, 0, 0, StatusInvalidArgument},
		{"length mismatch", images, values[:2], 20, 0, 0, StatusInvalidArgument},
		{"size 0", images, values, 0, 0, 0, StatusInvalidArgument},
		{"size 1025", images, values, 1025, 0, 0, StatusInvalidArgument},
		{"negative padding", images, values, 20, -1, 0, StatusInvalidArgument},
		{"pack method 2", images, values, 20, 0, 2, StatusInvalidArgument},
		{"only empty glyphs", []uint64{0}, []int32{32}, 20, 0, 0, StatusInvalidArgument},
		{"color image", []uint64{colored}, []int32{65}, 20, 0, 0, StatusInvalidArgument},
		{"unknown image", []uint64{1 << 40}, []int32{65}, 20, 0, 0, StatusInvalidResource},
		{"atlas too large", many, make([]int32, 50), 1024, 1024, 0, StatusInvalidArgument},
	} {
		_, err = GenImageFontAtlas(args.images, args.values, args.size, args.padding, args.method)
		c.status("GenImageFontAtlas "+args.name, err, args.status)
	}
	c.ok("UnloadImage color", UnloadImage(colored))
	for _, image := range images {
		c.ok("UnloadImage glyph", UnloadImage(image))
	}
	_, err = GenImageFontAtlas(images, values, 20, 0, 0)
	c.status("GenImageFontAtlas closed image", err, StatusInvalidResource)
}

// textureUpdateChecks covers UpdateTexture and UpdateTextureRec, which read
// the pixels of the updated area without knowing the length of the data.
func textureUpdateChecks(c *checker) {
	image, err := GenImageColor(4, 4, red)
	c.ok("GenImageColor", err)
	texture, err := LoadTextureFromImage(image)
	c.ok("LoadTextureFromImage", err)
	c.ok("UnloadImage", UnloadImage(image))
	c.ok("UpdateTexture", UpdateTexture(texture, make([]byte, 64)))
	c.status("UpdateTexture short", UpdateTexture(texture, make([]byte, 63)), StatusInvalidArgument)
	c.status("UpdateTexture nil", UpdateTexture(texture, nil), StatusInvalidArgument)
	c.ok("UpdateTextureRec corner", UpdateTextureRec(texture, Rectangle{X: 3, Y: 3, Width: 1, Height: 1}, make([]byte, 4)))
	nan := float32(math.NaN())
	inf := float32(math.Inf(1))
	for _, rec := range []Rectangle{
		{X: 3, Y: 3, Width: 2, Height: 1},
		{X: 0, Y: 4, Width: 1, Height: 1},
		{X: -1, Y: 0, Width: 1, Height: 1},
		{X: 0, Y: 0, Width: 1.5, Height: 1},
		{X: nan, Y: 0, Width: 1, Height: 1},
		{X: 0, Y: 0, Width: inf, Height: 1},
		{X: 1e30, Y: 0, Width: 1, Height: 1},
		{X: 0, Y: 0, Width: 1e30, Height: 1e30},
		{X: 2147483647, Y: 0, Width: 2147483647, Height: 1},
	} {
		// Pass the bytes of the rectangle's area where it is small, so that
		// only the rectangle itself can be the reason for rejecting it.
		size := 4
		if area := float64(rec.Width) * float64(rec.Height); area >= 1 && area <= 16 {
			size = int(area) * 4
		}
		c.status(fmt.Sprintf("UpdateTextureRec %+v", rec), UpdateTextureRec(texture, rec, make([]byte, size)), StatusInvalidArgument)
	}
	forged := texture
	forged.Width = 1 << 20
	c.status("UpdateTexture forged size", UpdateTexture(forged, make([]byte, 4<<20)), StatusInvalidResource)

	// GenTextureMipmaps replaces the registered value with the updated one.
	mipmapped, err := GenTextureMipmaps(texture)
	c.ok("GenTextureMipmaps", err)
	if mipmapped.Id != texture.Id || mipmapped.Mipmaps < 1 {
		c.fail("GenTextureMipmaps: got %+v from %+v", mipmapped, texture)
	}
	_, err = GenTextureMipmaps(forged)
	c.status("GenTextureMipmaps forged", err, StatusInvalidResource)
	target, err := LoadRenderTexture(4, 4)
	c.ok("LoadRenderTexture", err)
	_, err = GenTextureMipmaps(target.Texture)
	c.status("GenTextureMipmaps render texture", err, StatusInvalidResource)
	c.ok("UnloadRenderTexture", UnloadRenderTexture(target))
	shapes, err := GetShapesTexture()
	c.ok("GetShapesTexture", err)
	_, err = GenTextureMipmaps(shapes)
	c.status("GenTextureMipmaps shapes texture", err, StatusInvalidResource)

	c.ok("UnloadTexture", UnloadTexture(mipmapped))
	c.status("UpdateTexture unloaded", UpdateTexture(mipmapped, make([]byte, 64)), StatusInvalidResource)
	_, err = GenTextureMipmaps(mipmapped)
	c.status("GenTextureMipmaps unloaded", err, StatusInvalidResource)
}

// pixelColorChecks covers GetPixelColor and SetPixelColor, which read and
// write one pixel through a void pointer in the size of its format.
func pixelColorChecks(c *checker) {
	// Bytes per pixel of the uncompressed formats 1 to 13.
	sizes := []int{1, 2, 2, 3, 2, 2, 4, 4, 12, 16, 2, 6, 8}
	for i, size := range sizes {
		format := int32(i + 1)
		_, err := GetPixelColor(make([]byte, size), format)
		c.ok(fmt.Sprintf("GetPixelColor format %d", format), err)
		_, err = GetPixelColor(make([]byte, size-1), format)
		c.status(fmt.Sprintf("GetPixelColor format %d short", format), err, StatusInvalidArgument)
		_, err = GetPixelColor(make([]byte, size+1), format)
		c.status(fmt.Sprintf("GetPixelColor format %d long", format), err, StatusInvalidArgument)
		encoded, err := SetPixelColor(Color{R: 255, A: 255}, format)
		if format <= 7 {
			c.ok(fmt.Sprintf("SetPixelColor format %d", format), err)
			if len(encoded) != size {
				c.fail("SetPixelColor format %d: got %d bytes, want %d", format, len(encoded), size)
			}
		} else {
			c.status(fmt.Sprintf("SetPixelColor format %d", format), err, StatusInvalidArgument)
		}
	}
	for _, format := range []int32{0, 14, 24, -1, 1 << 30} {
		_, err := GetPixelColor(make([]byte, 16), format)
		c.status(fmt.Sprintf("GetPixelColor format %d", format), err, StatusInvalidArgument)
		_, err = SetPixelColor(Color{}, format)
		c.status(fmt.Sprintf("SetPixelColor format %d", format), err, StatusInvalidArgument)
	}
	// Float components outside 0 to 1 would make raylib convert an out-of-range
	// value to unsigned char.
	for _, value := range []float32{float32(math.NaN()), float32(math.Inf(1)), -1, 1.001, 1e30} {
		data := make([]byte, 4)
		binary.LittleEndian.PutUint32(data, math.Float32bits(value))
		_, err := GetPixelColor(data, 8)
		c.status(fmt.Sprintf("GetPixelColor R32 %v", value), err, StatusInvalidArgument)
	}
	for _, bits := range []uint16{0x3c01, 0x7c00, 0x7e00, 0xbc00} {
		data := make([]byte, 2)
		binary.LittleEndian.PutUint16(data, bits)
		_, err := GetPixelColor(data, 11)
		c.status(fmt.Sprintf("GetPixelColor R16 %#x", bits), err, StatusInvalidArgument)
	}
	data := make([]byte, 4)
	binary.LittleEndian.PutUint32(data, math.Float32bits(0.5))
	if color, err := GetPixelColor(data, 8); err != nil || color.R != 127 {
		c.fail("GetPixelColor R32 0.5: got %+v, %v", color, err)
	}
}

// materialChecks loads materials from an MTL file. It returns one material
// for checking that CloseWindow unloads it.
func materialChecks(c *checker) uint64 {
	directory, err := os.MkdirTemp("", "raylib-km-mtl-")
	c.ok("MkdirTemp", err)
	if err != nil {
		return 0
	}
	defer os.RemoveAll(directory)
	path := filepath.Join(directory, "colors.mtl")
	text := "newmtl a\nKd 1 0 0\nnewmtl b\nKd 0 1 0\nnewmtl c\nKd 0 0 1\n"
	if err := os.WriteFile(path, []byte(text), 0o600); err != nil {
		c.fail("write MTL file: %v", err)
		return 0
	}
	materials, err := LoadMaterials(path)
	c.ok("LoadMaterials", err)
	if len(materials) != 3 {
		c.fail("LoadMaterials: got %d materials, want 3", len(materials))
		return 0
	}
	c.ok("UnloadMaterial first", UnloadMaterial(materials[0]))
	c.ok("UnloadMaterial second", UnloadMaterial(materials[1]))
	c.status("UnloadMaterial twice", UnloadMaterial(materials[0]), StatusInvalidResource)
	empty := filepath.Join(directory, "empty.mtl")
	if err := os.WriteFile(empty, []byte("# none\n"), 0o600); err == nil {
		_, err = LoadMaterials(empty)
		c.status("LoadMaterials without materials", err, StatusLoadFailed)
	}
	_, err = LoadMaterials(strings.Repeat("a", 5000) + ".mtl")
	c.status("LoadMaterials long path", err, StatusInvalidArgument)
	return materials[2]
}

// materialTextureChecks covers SetMaterialTexture and SetModelMaterialTexture,
// whose maps show a texture of the binding without taking it over.
func materialTextureChecks(c *checker) (material, model uint64) {
	newTexture := func() Texture {
		image, err := GenImageColor(4, 4, red)
		c.ok("GenImageColor", err)
		texture, err := LoadTextureFromImage(image)
		c.ok("LoadTextureFromImage", err)
		c.ok("UnloadImage", UnloadImage(image))
		return texture
	}
	texture := newTexture()
	material, err := LoadMaterialDefault()
	c.ok("LoadMaterialDefault", err)
	c.ok("SetMaterialTexture", SetMaterialTexture(material, 0, texture))
	c.status("UnloadTexture shown by a material", UnloadTexture(texture), StatusInvalidArgument)
	c.ok("UnloadMaterial with a texture", UnloadMaterial(material))
	// The texture stays with its owner after the material is unloaded.
	c.ok("UpdateTexture after the material", UpdateTexture(texture, make([]byte, 64)))

	// Replacing the texture of a map or setting the default texture releases
	// the earlier texture. The same texture may be shown by several maps.
	first, err := LoadMaterialDefault()
	c.ok("LoadMaterialDefault", err)
	second, err := LoadMaterialDefault()
	c.ok("LoadMaterialDefault", err)
	other := newTexture()
	c.ok("SetMaterialTexture first", SetMaterialTexture(first, 0, texture))
	c.ok("SetMaterialTexture second", SetMaterialTexture(second, 2, texture))
	c.ok("SetMaterialTexture replace", SetMaterialTexture(first, 0, other))
	c.status("UnloadTexture shown by another material", UnloadTexture(texture), StatusInvalidArgument)
	c.ok("UnloadMaterial second", UnloadMaterial(second))
	c.ok("UnloadTexture replaced", UnloadTexture(texture))
	shapes, err := GetShapesTexture()
	c.ok("GetShapesTexture", err)
	c.ok("SetMaterialTexture default texture", SetMaterialTexture(first, 0, shapes))
	c.ok("UnloadTexture after the default texture", UnloadTexture(other))

	// Invalid arguments.
	kept := newTexture()
	c.status("SetMaterialTexture negative map", SetMaterialTexture(first, -1, kept), StatusInvalidArgument)
	c.status("SetMaterialTexture map past BRDF", SetMaterialTexture(first, 11, kept), StatusInvalidArgument)
	c.status("SetMaterialTexture unloaded texture", SetMaterialTexture(first, 0, texture), StatusInvalidResource)
	forged := kept
	forged.Width = 1 << 20
	c.status("SetMaterialTexture forged texture", SetMaterialTexture(first, 0, forged), StatusInvalidResource)
	c.status("SetMaterialTexture unloaded material", SetMaterialTexture(second, 0, kept), StatusInvalidResource)

	// The color texture of a render texture keeps the render texture alive.
	target, err := LoadRenderTexture(4, 4)
	c.ok("LoadRenderTexture", err)
	c.ok("SetMaterialTexture render texture", SetMaterialTexture(first, 0, target.Texture))
	c.status("UnloadRenderTexture shown by a material", UnloadRenderTexture(target), StatusInvalidArgument)
	c.ok("UnloadMaterial first", UnloadMaterial(first))
	c.ok("UnloadRenderTexture", UnloadRenderTexture(target))

	// Models.
	shown, err := testModel()
	c.ok("LoadModelFromMesh", err)
	modelTexture := newTexture()
	c.ok("SetModelMaterialTexture", SetModelMaterialTexture(shown, 0, 0, modelTexture))
	c.status("SetModelMaterialTexture material past the end", SetModelMaterialTexture(shown, 1, 0, kept), StatusInvalidArgument)
	c.status("SetModelMaterialTexture negative material", SetModelMaterialTexture(shown, -1, 0, kept), StatusInvalidArgument)
	c.status("SetModelMaterialTexture map past BRDF", SetModelMaterialTexture(shown, 0, 11, kept), StatusInvalidArgument)
	c.status("UnloadTexture shown by a model", UnloadTexture(modelTexture), StatusInvalidArgument)
	c.ok("UnloadModel with a texture", UnloadModel(shown))
	c.ok("UpdateTexture after the model", UpdateTexture(modelTexture, make([]byte, 64)))
	c.ok("UnloadTexture after the model", UnloadTexture(modelTexture))
	c.status("SetModelMaterialTexture unloaded model", SetModelMaterialTexture(shown, 0, 0, kept), StatusInvalidResource)

	// A texture that a material loaded from an MTL file belongs to the
	// material; the shim unloads it when a map replaces it.
	directory, err := os.MkdirTemp("", "raylib-km-mtl-texture-")
	c.ok("MkdirTemp", err)
	if err == nil {
		defer os.RemoveAll(directory)
		image, err := GenImageColor(2, 2, red)
		c.ok("GenImageColor", err)
		png := filepath.Join(directory, "red.png")
		exported, err := ExportImage(image, png)
		c.ok("ExportImage", err)
		c.ok("UnloadImage", UnloadImage(image))
		mtl := filepath.Join(directory, "textured.mtl")
		if !exported || os.WriteFile(mtl, []byte("newmtl a\nmap_Kd "+png+"\n"), 0o600) != nil {
			c.fail("write MTL file with a texture")
		} else {
			materials, err := LoadMaterials(mtl)
			c.ok("LoadMaterials with a texture", err)
			if len(materials) == 1 {
				c.ok("SetMaterialTexture over a loaded texture", SetMaterialTexture(materials[0], 0, kept))
				c.ok("UnloadMaterial over a loaded texture", UnloadMaterial(materials[0]))
			}
		}
	}

	// A material and a model left for CloseWindow, each showing a texture.
	material, err = LoadMaterialDefault()
	c.ok("LoadMaterialDefault", err)
	c.ok("SetMaterialTexture left", SetMaterialTexture(material, 0, kept))
	model, err = testModel()
	c.ok("LoadModelFromMesh", err)
	c.ok("SetModelMaterialTexture left", SetModelMaterialTexture(model, 0, 1, kept))
	return material, model
}

// meshBufferChecks covers UpdateMeshBuffer, which writes into a mesh's GPU
// vertex buffer at an offset.
func meshBufferChecks(c *checker) {
	// A cube has 24 vertices: 288 bytes of positions, 192 of texture
	// coordinates and 36 triangles of 16-bit indices. It has no colors.
	mesh, err := GenMeshCube(1, 1, 1)
	c.ok("GenMeshCube", err)
	c.ok("UpdateMeshBuffer positions", UpdateMeshBuffer(mesh, 0, make([]byte, 288), 0))
	c.ok("UpdateMeshBuffer texcoords end", UpdateMeshBuffer(mesh, 1, make([]byte, 8), 184))
	c.ok("UpdateMeshBuffer indices", UpdateMeshBuffer(mesh, 6, make([]byte, 72), 0))
	for _, call := range []struct {
		name   string
		index  int32
		size   int
		offset int32
	}{
		{"too long", 0, 289, 0},
		{"past the end", 0, 288, 4},
		{"texcoords past the end", 1, 8, 188},
		{"indices too long", 6, 74, 0},
		{"negative offset", 0, 4, -1},
		{"empty", 0, 0, 0},
		{"missing colors", 3, 4, 0},
		{"bone buffer without GPU skinning", 7, 4, 0},
		{"negative index", -1, 4, 0},
		{"large index", 1 << 20, 4, 0},
		{"offset overflow", 0, 8, math.MaxInt32},
	} {
		c.status("UpdateMeshBuffer "+call.name, UpdateMeshBuffer(mesh, call.index, make([]byte, call.size), call.offset), StatusInvalidArgument)
	}
	c.ok("UnloadMesh", UnloadMesh(mesh))
	c.status("UpdateMeshBuffer unloaded", UpdateMeshBuffer(mesh, 0, make([]byte, 4), 0), StatusInvalidResource)
}

// meshUploadChecks covers UploadMesh, which builds a mesh from vertex arrays
// whose lengths the shim checks against the vertex count.
func meshUploadChecks(c *checker) {
	identity := Matrix{M0: 1, M5: 1, M10: 1, M15: 1}
	triangle := []float32{-1, -1, 0, 1, -1, 0, 0, 1, 0}
	plain, err := UploadMesh(triangle, nil, nil, nil, nil, nil, nil, false)
	c.ok("UploadMesh positions only", err)
	if count, err := GetMeshTriangleCount(plain); err != nil || count != 1 {
		c.fail("UploadMesh positions only: %d triangles, %v", count, err)
	}
	box, err := GetMeshBoundingBox(plain)
	c.ok("GetMeshBoundingBox", err)
	if box.Min.X != -1 || box.Max.Y != 1 {
		c.fail("GetMeshBoundingBox of an uploaded mesh: %+v", box)
	}

	// A square of two indexed triangles with every attribute.
	square := []float32{-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0}
	uv := []float32{0, 0, 1, 0, 1, 1, 0, 1}
	normals := []float32{0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}
	tangents := make([]float32, 16)
	colors := make([]byte, 16)
	indices := []uint16{0, 1, 2, 0, 2, 3}
	full, err := UploadMesh(square, uv, uv, normals, tangents, colors, indices, true)
	c.ok("UploadMesh every attribute", err)
	if count, err := GetMeshTriangleCount(full); err != nil || count != 2 {
		c.fail("UploadMesh indexed: %d triangles, %v", count, err)
	}
	hit, err := GetRayCollisionMesh(Ray{Position: Vector3{X: 0.5, Y: 0.5, Z: 5}, Direction: Vector3{Z: -1}}, full, identity)
	c.ok("GetRayCollisionMesh uploaded", err)
	if !hit.Hit || hit.Distance != 5 {
		c.fail("GetRayCollisionMesh uploaded: %+v", hit)
	}
	c.ok("UpdateMeshBuffer uploaded colors", UpdateMeshBuffer(full, 3, make([]byte, 16), 0))
	c.status("UpdateMeshBuffer uploaded colors past the end", UpdateMeshBuffer(full, 3, make([]byte, 17), 0), StatusInvalidArgument)

	// Drawing and the other mesh functions with and without the optional
	// arrays.
	material, err := LoadMaterialDefault()
	c.ok("LoadMaterialDefault", err)
	c.ok("BeginDrawing", BeginDrawing())
	c.ok("DrawMesh positions only", DrawMesh(plain, material, identity))
	c.ok("DrawMesh every attribute", DrawMesh(full, material, identity))
	c.ok("EndDrawing", EndDrawing())
	c.ok("UnloadMaterial", UnloadMaterial(material))
	c.ok("GenMeshTangents positions only", GenMeshTangents(plain))
	c.ok("GenMeshTangents indexed", GenMeshTangents(full))
	path := filepath.Join(os.TempDir(), fmt.Sprintf("raylib-km-upload-%d.obj", os.Getpid()))
	defer os.Remove(path)
	_, err = ExportMesh(plain, path)
	c.status("ExportMesh without texture coordinates", err, StatusInvalidArgument)
	exported, err := ExportMesh(full, path)
	c.ok("ExportMesh uploaded", err)
	if !exported {
		c.fail("ExportMesh uploaded: not written")
	}
	c.ok("UnloadMesh positions only", UnloadMesh(plain))
	c.ok("UnloadMesh every attribute", UnloadMesh(full))

	nan := float32(math.NaN())
	for _, call := range []struct {
		name                                 string
		vertices, uv, uv2, normals, tangents []float32
		colors                               []byte
		indices                              []uint16
	}{
		{name: "empty"},
		{name: "partial vertex", vertices: triangle[:8]},
		{name: "vertices without indices not in triangles", vertices: square},
		{name: "NaN coordinate", vertices: []float32{nan, 0, 0, 1, 0, 0, 0, 1, 0}},
		{name: "infinite coordinate", vertices: []float32{float32(math.Inf(1)), 0, 0, 1, 0, 0, 0, 1, 0}},
		{name: "large coordinate", vertices: []float32{1e6, 0, 0, 1, 0, 0, 0, 1, 0}},
		{name: "short texcoords", vertices: triangle, uv: uv[:4]},
		{name: "long texcoords2", vertices: triangle, uv2: make([]float32, 8)},
		{name: "short normals", vertices: triangle, normals: normals[:6]},
		{name: "NaN normal", vertices: triangle, normals: []float32{nan, 0, 1, 0, 0, 1, 0, 0, 1}},
		{name: "short tangents", vertices: triangle, tangents: make([]float32, 8)},
		{name: "short colors", vertices: triangle, colors: make([]byte, 11)},
		{name: "partial triangle of indices", vertices: square, indices: indices[:4]},
		{name: "index past the vertices", vertices: square, indices: []uint16{0, 1, 4}},
	} {
		_, err := UploadMesh(call.vertices, call.uv, call.uv2, call.normals, call.tangents, call.colors, call.indices, false)
		c.status("UploadMesh "+call.name, err, StatusInvalidArgument)
	}
}

// automationChecks covers the automation event list, whose loading the shim
// implements, and the recording target that raylib keeps a pointer to.
func automationChecks(c *checker) {
	c.status("StartAutomationEventRecording without a list", StartAutomationEventRecording(), StatusInvalidArgument)
	directory, err := os.MkdirTemp("", "raylib-km-events-")
	c.ok("MkdirTemp", err)
	if err != nil {
		return
	}
	defer os.RemoveAll(directory)
	path := filepath.Join(directory, "events.txt")
	load := func(text string) (uint64, error) {
		if err := os.WriteFile(path, []byte(text), 0o600); err != nil {
			return 0, err
		}
		return LoadAutomationEventList(path)
	}
	for _, text := range []string{
		"", "c 5\n", "e 1 2 3 4 5 6", "e 1 2 3 4 5 6 // " + strings.Repeat("d", 5000) + "\n",
		"e\t1 2 3 4 5 6\r\n", "eX 1 2\n", strings.Repeat("e 0 1 1 0 0 0\n", 16384),
		"e 2147483647 23 -2147483648 2147483647 0 0\n",
	} {
		list, err := load(text)
		c.ok(fmt.Sprintf("LoadAutomationEventList %.20q", text), err)
		if err == nil {
			c.ok("UnloadAutomationEventList", UnloadAutomationEventList(list))
		}
	}
	for _, text := range []string{
		"e 1 24 0 0 0 0\n", "e -1 2 0 0 0 0\n", "e 1 2 0 0 0\n", "e 1 2 0 0 0 2147483648\n",
		"e 2147483648 2 0 0 0 0\n", "e 1 2 0 0 0 x\n", strings.Repeat("e 0 1 1 0 0 0\n", 16385),
	} {
		_, err := load(text)
		c.status(fmt.Sprintf("LoadAutomationEventList %.20q", text), err, StatusLoadFailed)
	}
	_, err = LoadAutomationEventList(filepath.Join(directory, "missing.txt"))
	c.status("LoadAutomationEventList missing file", err, StatusLoadFailed)

	// Lists stored after the recording target move the handle table; the
	// recorded count still reaches the target.
	target, err := LoadAutomationEventList("")
	c.ok("LoadAutomationEventList empty", err)
	c.ok("SetAutomationEventList", SetAutomationEventList(target))
	var others []uint64
	for i := 0; i < 40; i++ {
		other, err := LoadAutomationEventList("")
		c.ok("LoadAutomationEventList other", err)
		others = append(others, other)
	}
	c.ok("PlayAutomationEvent key down", PlayAutomationEvent(0, 2, 65, 0, 0, 0))
	c.ok("StartAutomationEventRecording", StartAutomationEventRecording())
	c.ok("BeginDrawing", BeginDrawing())
	c.ok("EndDrawing", EndDrawing())
	c.ok("StopAutomationEventRecording", StopAutomationEventRecording())
	c.ok("PlayAutomationEvent key up", PlayAutomationEvent(0, 1, 65, 0, 0, 0))
	if count, err := GetAutomationEventListCount(target); err != nil || count == 0 {
		c.fail("recorded count: got %d, %v", count, err)
	}
	events, err := GetAutomationEvents(target)
	c.ok("GetAutomationEvents", err)
	exported, err := ExportAutomationEventList(target, filepath.Join(directory, "export.txt"))
	if err != nil || !exported {
		c.fail("ExportAutomationEventList: got %v, %v", exported, err)
	}
	if len(events)%6 != 0 || len(events) == 0 {
		c.fail("GetAutomationEvents: got %d values", len(events))
	}
	for _, other := range others {
		c.ok("UnloadAutomationEventList other", UnloadAutomationEventList(other))
	}

	// Unloading the target while recording stops the recording.
	c.ok("StartAutomationEventRecording again", StartAutomationEventRecording())
	c.ok("UnloadAutomationEventList target", UnloadAutomationEventList(target))
	c.ok("BeginDrawing after unload", BeginDrawing())
	c.ok("EndDrawing after unload", EndDrawing())
	c.status("StartAutomationEventRecording after unload", StartAutomationEventRecording(), StatusInvalidArgument)
	c.status("SetAutomationEventList unloaded", SetAutomationEventList(target), StatusInvalidResource)

	for _, event := range [][6]int32{
		{-1, 0, 0, 0, 0, 0}, {0, 24, 0, 0, 0, 0}, {0, -1, 0, 0, 0, 0}, {0, 2, 512, 0, 0, 0}, {0, 1, -1, 0, 0, 0},
		{0, 6, 8, 0, 0, 0}, {0, 16, 8, 0, 0, 0}, {0, 9, 4, 0, 0, 0}, {0, 12, 0, 32, 0, 0}, {0, 13, 0, 8, 0, 0},
		{0, 13, -1, 0, 0, 0},
	} {
		c.status(fmt.Sprintf("PlayAutomationEvent %v", event), PlayAutomationEvent(event[0], event[1], event[2], event[3], event[4], event[5]), StatusInvalidArgument)
	}
	c.ok("PlayAutomationEvent mouse position", PlayAutomationEvent(0, 7, -5, 100000, 0, 0))
	c.ok("PlayAutomationEvent gamepad axis", PlayAutomationEvent(0, 13, 3, 7, 16384, 0))
}

// vrChecks covers the VR stereo functions, whose structs cross the FFI as
// float arrays.
func vrChecks(c *checker) {
	device := []float32{0.133793, 0.0669, 0.041, 0.07, 0.07, 1, 0.22, 0.24, 0, 0.996, -0.004, 1.014, 0}
	config, err := LoadVrStereoConfig(2160, 1200, device)
	c.ok("LoadVrStereoConfig", err)
	if len(config) != 76 {
		c.fail("LoadVrStereoConfig: got %d values, want 76", len(config))
		return
	}
	c.ok("BeginVrStereoMode", BeginVrStereoMode(config))
	c.ok("EndVrStereoMode", EndVrStereoMode())
	c.ok("UnloadVrStereoConfig", UnloadVrStereoConfig(config))
	for _, length := range []int{0, 12, 14} {
		_, err = LoadVrStereoConfig(2160, 1200, make([]float32, length))
		c.status(fmt.Sprintf("LoadVrStereoConfig %d values", length), err, StatusInvalidArgument)
	}
	for _, resolution := range [][2]int32{{0, 1200}, {2160, 0}, {-1, 1200}} {
		_, err = LoadVrStereoConfig(resolution[0], resolution[1], device)
		c.status(fmt.Sprintf("LoadVrStereoConfig resolution %v", resolution), err, StatusInvalidArgument)
	}
	for index, value := range map[int]float32{0: 0, 1: -1, 2: float32(math.NaN()), 5: float32(math.Inf(1))} {
		bad := append([]float32(nil), device...)
		bad[index] = value
		_, err = LoadVrStereoConfig(2160, 1200, bad)
		c.status(fmt.Sprintf("LoadVrStereoConfig value %d = %v", index, value), err, StatusInvalidArgument)
	}
	for _, values := range [][]float32{nil, config[:75], append(append([]float32(nil), config...), 0)} {
		c.status(fmt.Sprintf("BeginVrStereoMode %d values", len(values)), BeginVrStereoMode(values), StatusInvalidArgument)
		c.status(fmt.Sprintf("UnloadVrStereoConfig %d values", len(values)), UnloadVrStereoConfig(values), StatusInvalidArgument)
	}
	bad := append([]float32(nil), config...)
	bad[3] = float32(math.NaN())
	c.status("BeginVrStereoMode NaN", BeginVrStereoMode(bad), StatusInvalidArgument)
}

func mainThreadChecks() []string {
	c := &checker{}

	// Before a window exists.
	ready, err := IsWindowReady()
	c.ok("IsWindowReady before init", err)
	if ready {
		c.fail("IsWindowReady before init: got true")
	}
	_, err = WindowShouldClose()
	c.status("WindowShouldClose before init", err, StatusNoWindow)
	c.status("BeginDrawing before init", BeginDrawing(), StatusNoWindow)
	c.status("CloseWindow before init", CloseWindow(), StatusNoWindow)
	_, err = LoadImageFromScreen()
	c.status("LoadImageFromScreen before init", err, StatusNoWindow)
	c.status("DrawText before init", DrawText("text", 0, 0, 10, red), StatusNoWindow)
	_, err = LoadFontFromMemory(".ttf", testTTF(), 20, nil)
	c.status("LoadFontFromMemory before init", err, StatusNoWindow)
	_, err = GetFontDefault()
	c.status("GetFontDefault before init", err, StatusNoWindow)
	_, err = LoadMaterials("missing.mtl")
	c.status("LoadMaterials before init", err, StatusNoWindow)

	// TextRemoveSpaces reads at most the first 1023 bytes of the text.
	// AddressSanitizer reports reads past the input, which earlier raylib
	// versions made for texts with spaces near the end.
	for _, text := range []string{
		"", " ", "     ", "a    ", "  a b  c  ", "\xe3\x81 \x80 \xff",
		strings.Repeat("a ", 1500), strings.Repeat("a", 1023) + " b", strings.Repeat("a", 2000),
	} {
		want := text
		if len(want) > 1023 {
			want = want[:1023]
		}
		want = strings.ReplaceAll(want, " ", "")
		got, err := TextRemoveSpaces(text)
		c.ok("TextRemoveSpaces", err)
		if got != want {
			c.fail("TextRemoveSpaces(%q): got %q, want %q", text, got, want)
		}
	}
	c.is("TextRemoveSpaces NUL", func() error { _, err := TextRemoveSpaces("a\x00b"); return err }(), ErrEmbeddedNUL)

	fileHookChecks(c)
	waveChecks(c)
	audioChecks(c)

	// String lists cross the FFI as strings each followed by a NUL byte.
	// raylib joins into a 1024-byte buffer and splits texts of at most 1023
	// bytes; the shim rejects lists and texts that do not fit.
	if got, err := TextJoin([]byte("a\x00b\x00"), "-"); err != nil || got != "a-b" {
		c.fail("TextJoin: got %q, %v", got, err)
	}
	_, err = TextJoin([]byte("a\x00b"), "-")
	c.status("TextJoin unterminated list", err, StatusInvalidArgument)
	_, err = TextJoin([]byte(strings.Repeat("a\x00", 400)), "--")
	c.status("TextJoin with delimiters past the buffer", err, StatusInvalidArgument)
	_, err = TextJoin([]byte(strings.Repeat("a", 1000)+"\x00"+strings.Repeat("b", 20)+"\x00"), "--")
	c.status("TextJoin without room for a delimiter after the last string", err, StatusInvalidArgument)
	if got, err := TextJoin([]byte(strings.Repeat("a", 1000)+"\x00"+strings.Repeat("b", 19)+"\x00"), "--"); err != nil || len(got) != 1021 {
		c.fail("TextJoin up to the buffer: got %d bytes, %v", len(got), err)
	}
	_, err = TextJoin([]byte("a\x00b\x00"), strings.Repeat("-", 1024))
	c.status("TextJoin long delimiter", err, StatusInvalidArgument)
	if got, err := TextJoin(nil, "-"); err != nil || got != "" {
		c.fail("TextJoin of an empty list: got %q, %v", got, err)
	}
	_, err = TextSplit(strings.Repeat("a", 1024), ',')
	c.status("TextSplit text of 1024 bytes", err, StatusInvalidArgument)
	if parts, err := TextSplit(strings.Repeat("a,", 511)+"a", ','); err != nil || len(parts) != 127*2+1 {
		c.fail("TextSplit 1023 bytes: got %d bytes, %v", len(parts), err)
	}
	if lines, err := LoadTextLines(""); err != nil || string(lines) != "\x00" {
		c.fail("LoadTextLines empty: got %q, %v", lines, err)
	}
	_, err = LoadDroppedFiles()
	c.status("LoadDroppedFiles before init", err, StatusNoWindow)

	// Case conversions of texts at the edges of raylib's 1024-byte buffer.
	// AddressSanitizer reports reads past an empty text or a trailing '_' and
	// a snake case buffer without a terminating NUL, which earlier raylib
	// versions made.
	caseInputs := []string{
		"", "_", "a", "a_", "_a", "__", "hello_world", "Hello_World", "x_1", "x__y", "\xe3\x81_b",
		"helloWorld", "HelloWorld", "ABC", strings.Repeat("a_", 800), strings.Repeat("aB", 600),
		strings.Repeat("a", 1022) + "B", strings.Repeat("a", 1021) + "B", strings.Repeat("a ", 800),
	}
	for _, text := range caseInputs {
		for _, conversion := range []struct {
			name string
			call func(string) (string, error)
		}{
			{"TextToPascal", TextToPascal},
			{"TextToCamel", TextToCamel},
			{"TextToSnake", TextToSnake},
		} {
			got, err := conversion.call(text)
			c.ok(conversion.name, err)
			if len(got) > 1023 {
				c.fail("%s(%.40q): got %d bytes", conversion.name, text, len(got))
			}
		}
	}
	for _, example := range []struct {
		name string
		call func(string) (string, error)
		text string
		want string
	}{
		{"TextToPascal", TextToPascal, "", ""},
		{"TextToPascal", TextToPascal, "a_", "A"},
		{"TextToPascal", TextToPascal, "x__y", "XY"},
		{"TextToPascal", TextToPascal, "a_.b", "A.b"},
		{"TextToCamel", TextToCamel, "_", "_"},
		{"TextToCamel", TextToCamel, "Hello_world_", "helloWorld"},
		{"TextToSnake", TextToSnake, "HTTPRequest", "http_request"},
		{"TextToSnake", TextToSnake, "hello World", "hello_world"},
		{"TextToSnake", TextToSnake, strings.Repeat("a", 1022) + "B", strings.Repeat("a", 1022) + "b"},
	} {
		if got, err := example.call(example.text); err != nil || got != example.want {
			c.fail("%s(%.40q): got %.40q, %v, want %.40q", example.name, example.text, got, err, example.want)
		}
	}
	// Text replacement with matches in long texts. raylib returns an empty text
	// when the result of TextReplaceBetween does not fit in its 1024-byte
	// buffer, and computes replacement lengths in int; the shim rejects both.
	long := strings.Repeat("a", 2000)
	_, err = TextReplaceBetween(long+"[b]", "[", "]", "x")
	c.status("TextReplaceBetween result longer than its buffer", err, StatusInvalidArgument)
	if got, err := TextReplaceBetween(strings.Repeat("a", 1019)+"[b]", "[", "]", "x"); err != nil || len(got) != 1022 {
		c.fail("TextReplaceBetween result of 1022 bytes: got %d bytes, %v", len(got), err)
	}
	_, err = TextReplaceBetween(strings.Repeat("a", 1020)+"[b]", "[", "]", "x")
	c.status("TextReplaceBetween result of 1023 bytes", err, StatusInvalidArgument)
	if got, err := TextReplaceBetween("["+long+"]", "[", "]", "x"); err != nil || got != "[x]" {
		c.fail("TextReplaceBetween replacing a long part: got %.20q, %v", got, err)
	}
	if got, err := TextReplaceBetween("a[b]c", "[", "]", "xyz"); err != nil || got != "a[xyz]c" {
		c.fail("TextReplaceBetween: got %q, %v", got, err)
	}
	if got, err := TextReplaceBetween("abc", "[", "]", "x"); err != nil || got != "" {
		c.fail("TextReplaceBetween without a match: got %q, %v", got, err)
	}
	if got, err := TextReplaceBetweenAlloc(long+"[b]", "[", "]", "x"); err != nil || got != long+"[x]" {
		c.fail("TextReplaceBetweenAlloc long: got %.20q, %v", got, err)
	}
	// 1024 matches replaced by 2048 bytes give a result of 2 MiB. Few long
	// replacements keep the check fast under AddressSanitizer, whose strstr
	// check reads the rest of the text on every call.
	many := strings.Repeat("a", 1024)
	_, err = TextReplace(many, "a", strings.Repeat("b", 2048))
	c.status("TextReplace result longer than the limit", err, StatusInvalidArgument)
	_, err = TextReplaceAlloc(many, "a", strings.Repeat("b", 2048))
	c.status("TextReplaceAlloc result longer than the limit", err, StatusInvalidArgument)
	if got, err := TextReplaceAlloc(strings.Repeat("ab", 1000), "b", "cc"); err != nil || got != strings.Repeat("acc", 1000) {
		c.fail("TextReplaceAlloc: got %.20q (%d bytes), %v", got, len(got), err)
	}
	if got, err := TextReplace("aXbX", "X", "yy"); err != nil || got != "ayybyy" {
		c.fail("TextReplace: got %q, %v", got, err)
	}
	if got, err := TextReplace(strings.Repeat("ab", 600), "b", "cc"); err != nil || got != "" {
		c.fail("TextReplace result longer than its buffer: got %.20q, %v", got, err)
	}

	if got, _ := TextToPascal("hello_world_2"); got != "HelloWorld2" {
		c.fail("TextToPascal example: got %q", got)
	}
	if got, _ := TextToCamel("Hello_world"); got != "helloWorld" {
		c.fail("TextToCamel example: got %q", got)
	}
	if got, _ := TextToSnake("HelloWorld"); got != "hello_world" {
		c.fail("TextToSnake example: got %q", got)
	}

	// Rejected window arguments.
	c.status("InitWindow negative width", InitWindow(-1, 48, "test"), StatusInvalidArgument)
	c.status("InitWindow negative height", InitWindow(64, -1, "test"), StatusInvalidArgument)
	c.is("InitWindow NUL title", InitWindow(64, 48, "te\x00st"), ErrEmbeddedNUL)

	// Window creation.
	c.ok("InitWindow", InitWindow(64, 48, "raylib-km test"))
	c.status("InitWindow twice", InitWindow(64, 48, "again"), StatusWindowAlreadyOpen)
	width, err := GetScreenWidth()
	c.ok("GetScreenWidth", err)
	height, err := GetScreenHeight()
	c.ok("GetScreenHeight", err)
	if width != 64 || height != 48 {
		c.fail("screen size: got %dx%d, want 64x48", width, height)
	}

	// Drawing and reading back the frame.
	c.ok("BeginDrawing", BeginDrawing())
	c.ok("ClearBackground", ClearBackground(red))
	c.ok("DrawRectangle", DrawRectangle(10, 10, 20, 20, blue))
	c.is("DrawText NUL", DrawText("a\x00b", 0, 0, 10, blue), ErrEmbeddedNUL)
	c.ok("EndDrawing", EndDrawing())
	measured, err := MeasureText("", 10)
	c.ok("MeasureText empty", err)
	if measured != 0 {
		c.fail("MeasureText empty: got %d, want 0", measured)
	}

	image, err := LoadImageFromScreen()
	c.ok("LoadImageFromScreen", err)
	imageWidth, err := GetImageWidth(image)
	c.ok("GetImageWidth", err)
	imageHeight, err := GetImageHeight(image)
	c.ok("GetImageHeight", err)
	if imageWidth != 64 || imageHeight != 48 {
		c.fail("image size: got %dx%d, want 64x48", imageWidth, imageHeight)
	}
	background, err := GetImageColor(image, 2, 2)
	c.ok("GetImageColor background", err)
	if background != red {
		c.fail("background pixel: got %+v, want %+v", background, red)
	}
	rectangle, err := GetImageColor(image, 20, 20)
	c.ok("GetImageColor rectangle", err)
	if rectangle != blue {
		c.fail("rectangle pixel: got %+v, want %+v", rectangle, blue)
	}
	for _, point := range [][2]int32{{-1, 0}, {0, -1}, {64, 0}, {0, 48}} {
		_, err = GetImageColor(image, point[0], point[1])
		c.status(fmt.Sprintf("GetImageColor out of bounds %v", point), err, StatusInvalidArgument)
	}

	// Export.
	directory, err := os.MkdirTemp("", "raylib-km-test-")
	c.ok("MkdirTemp", err)
	if err == nil {
		defer os.RemoveAll(directory)
		path := filepath.Join(directory, "frame.png")
		exported, err := ExportImage(image, path)
		c.ok("ExportImage", err)
		if !exported {
			c.fail("ExportImage: got false")
		}
		if info, err := os.Stat(path); err != nil || info.Size() == 0 {
			c.fail("ExportImage: no file written: %v", err)
		}
		c.is("ExportImage NUL path", func() error { _, err := ExportImage(image, "a\x00b.png"); return err }(), ErrEmbeddedNUL)
	}

	// Resource lifetime.
	c.ok("UnloadImage", UnloadImage(image))
	c.status("UnloadImage twice", UnloadImage(image), StatusInvalidResource)
	_, err = GetImageWidth(image)
	c.status("ImageWidth after unload", err, StatusInvalidResource)
	_, err = GetImageColor(image, 0, 0)
	c.status("GetImageColor after unload", err, StatusInvalidResource)
	_, err = ExportImage(image, filepath.Join(directory, "released.png"))
	c.status("ExportImage after unload", err, StatusInvalidResource)

	// The released slot is reused with a new generation; the old ID stays invalid.
	reused, err := LoadImageFromScreen()
	c.ok("LoadImageFromScreen reuse", err)
	if reused == image {
		c.fail("reused slot returned the released ID %#x", image)
	}
	if uint32(reused) != uint32(image) {
		c.fail("expected the released slot to be reused: old %#x, new %#x", image, reused)
	}
	_, err = GetImageWidth(image)
	c.status("stale ID after slot reuse", err, StatusInvalidResource)
	_, err = GetImageWidth(reused)
	c.ok("ImageWidth reused", err)

	// IDs that were never issued.
	for _, id := range []uint64{0, 1 << 32, reused + 1, reused ^ (1 << 32), ^uint64(0)} {
		_, err = GetImageWidth(id)
		c.status(fmt.Sprintf("ImageWidth unknown ID %#x", id), err, StatusInvalidResource)
		c.status(fmt.Sprintf("UnloadImage unknown ID %#x", id), UnloadImage(id), StatusInvalidResource)
	}
	c.ok("UnloadImage reused", UnloadImage(reused))

	font := fontChecks(c)
	glyphChecks(c, font)
	shaderChecks(c)
	textureUpdateChecks(c)
	pixelColorChecks(c)
	leftMaterial := materialChecks(c)
	texturedMaterial, texturedModel := materialTextureChecks(c)
	meshBufferChecks(c)
	meshUploadChecks(c)
	animationChecks(c)
	automationChecks(c)
	vrChecks(c)

	// Values left for CloseWindow to unload.
	mesh, err := GenMeshSphere(1, 8, 8)
	c.ok("GenMeshSphere", err)
	material, err := LoadMaterialDefault()
	c.ok("LoadMaterialDefault", err)
	model, err := testModel()
	c.ok("LoadModelFromMesh", err)
	consumed, err := GenMeshCube(1, 1, 1)
	c.ok("GenMeshCube", err)
	other, err := LoadModelFromMesh(consumed)
	c.ok("LoadModelFromMesh consumed", err)
	_, err = LoadModelFromMesh(consumed)
	c.status("LoadModelFromMesh with a consumed mesh", err, StatusInvalidResource)
	c.status("UnloadMesh consumed", UnloadMesh(consumed), StatusInvalidResource)
	c.ok("UnloadModel", UnloadModel(other))

	// Closing the window, which unloads the remaining fonts.
	c.ok("CloseWindow", CloseWindow())
	c.status("CloseWindow twice", CloseWindow(), StatusNoWindow)
	c.status("BeginDrawing after close", BeginDrawing(), StatusNoWindow)
	_, err = GetFontBaseSize(font)
	c.status("font after CloseWindow", err, StatusInvalidResource)
	c.ok("InitWindow again", InitWindow(64, 48, "raylib-km test"))
	_, err = GetFontBaseSize(font)
	c.status("font from the previous window", err, StatusInvalidResource)
	c.status("material from LoadMaterials after CloseWindow", UnloadMaterial(leftMaterial), StatusInvalidResource)
	c.status("material with a texture after CloseWindow", UnloadMaterial(texturedMaterial), StatusInvalidResource)
	c.status("model with a texture after CloseWindow", UnloadModel(texturedModel), StatusInvalidResource)
	_, err = GetMeshVertexCount(mesh)
	c.status("mesh from the previous window", err, StatusInvalidResource)
	c.status("material from the previous window", UnloadMaterial(material), StatusInvalidResource)
	c.status("model from the previous window", UnloadModel(model), StatusInvalidResource)
	c.ok("CloseWindow again", CloseWindow())

	return c.failures
}

// boundaryChecks runs the generated boundary-value calls inside a temporary
// working directory. A crash in raylib ends the test process. Calls may be
// rejected as invalid arguments or resources, and loads may fail; any other
// error means a shim check fired unexpectedly.
func boundaryChecks() []string {
	c := &checker{}
	directory, err := os.MkdirTemp("", "raylib-km-boundary-")
	if err != nil {
		return []string{err.Error()}
	}
	defer os.RemoveAll(directory)
	previous, err := os.Getwd()
	if err != nil {
		return []string{err.Error()}
	}
	if err := os.Chdir(directory); err != nil {
		return []string{err.Error()}
	}
	defer os.Chdir(previous)

	c.ok("InitWindow", InitWindow(64, 48, "raylib-km boundary test"))
	c.ok("InitAudioDevice", InitAudioDevice())
	generatedBoundaryCalls(func(name string, err error) {
		if err != nil && !HasStatus(err, StatusInvalidArgument) && !HasStatus(err, StatusInvalidResource) && !HasStatus(err, StatusLoadFailed) {
			c.fail("%s: unexpected error: %v", name, err)
		}
	})
	if ready, _ := IsWindowReady(); ready {
		c.ok("CloseWindow", CloseWindow())
	}
	if ready, _ := IsAudioDeviceReady(); ready {
		c.ok("CloseAudioDevice", CloseAudioDevice())
	}
	return c.failures
}

func TestMain(m *testing.M) {
	for _, stage := range []struct {
		name   string
		checks func() []string
	}{
		{"main thread", mainThreadChecks},
		{"boundary values", boundaryChecks},
	} {
		if failures := stage.checks(); len(failures) != 0 {
			for _, failure := range failures {
				fmt.Fprintf(os.Stderr, "FAIL (%s): %s\n", stage.name, failure)
			}
			os.Exit(1)
		}
	}
	os.Exit(m.Run())
}

func TestCallsFromOtherThreadsAreRejected(t *testing.T) {
	calls := map[string]error{}
	_, calls["IsWindowReady"] = IsWindowReady()
	calls["InitWindow"] = InitWindow(64, 48, "other thread")
	calls["InitAudioDevice"] = InitAudioDevice()
	calls["SetTargetFPS"] = SetTargetFPS(60)
	calls["BeginDrawing"] = BeginDrawing()
	calls["DrawText"] = DrawText("text", 0, 0, 10, red)
	_, calls["CheckCollisionRecs"] = CheckCollisionRecs(Rectangle{}, Rectangle{})
	_, calls["GetRandomValue"] = GetRandomValue(0, 10)
	_, calls["GetImageWidth"] = GetImageWidth(1)
	_, calls["TextRemoveSpaces"] = TextRemoveSpaces("a b")
	_, calls["TextToPascal"] = TextToPascal("a_b")
	_, calls["TextToSnake"] = TextToSnake("aB")
	calls["UnloadImage"] = UnloadImage(1)
	_, calls["LoadDirectoryFiles"] = LoadDirectoryFiles(".")
	_, calls["TextJoin"] = TextJoin([]byte("a\x00"), "-")
	_, calls["GetCodepoint"] = GetCodepoint("a")
	calls["SetShaderValueFloat"] = SetShaderValueFloat(1, 0, []float32{1}, 0, 1)
	calls["UpdateTexture"] = UpdateTexture(Texture{}, nil)
	_, calls["GetPixelColor"] = GetPixelColor([]byte{0}, 1)
	_, calls["LoadMaterials"] = LoadMaterials("missing.mtl")
	calls["UpdateMeshBuffer"] = UpdateMeshBuffer(1, 0, []byte{0}, 0)
	_, calls["LoadModelAnimations"] = LoadModelAnimations("missing.iqm")
	calls["UnloadModelAnimations"] = UnloadModelAnimations(1)
	_, calls["LoadAutomationEventList"] = LoadAutomationEventList("")
	calls["PlayAutomationEvent"] = PlayAutomationEvent(0, 0, 0, 0, 0, 0)
	calls["UnloadVrStereoConfig"] = UnloadVrStereoConfig(make([]float32, 76))
	_, calls["GetGlyphInfo"] = GetGlyphInfo(1, 65)
	_, calls["LoadFontData"] = LoadFontData(testTTF(), 20, nil, 0)
	_, calls["GenImageFontAtlas"] = GenImageFontAtlas([]uint64{1}, []int32{65}, 20, 0, 0)
	_, calls["UploadMesh"] = UploadMesh([]float32{0, 0, 0, 1, 0, 0, 0, 1, 0}, nil, nil, nil, nil, nil, nil, false)
	_, calls["LoadMusicStreamFromMemory"] = LoadMusicStreamFromMemory(".wav", []byte{1})
	_, calls["LoadSoundAlias"] = LoadSoundAlias(1)
	_, calls["RegisterFileDataLoaderHook"] = RegisterFileDataLoaderHook(func(string) []byte { return nil })
	_, calls["RegisterFileTextSaverHook"] = RegisterFileTextSaverHook(func(string, string) bool { return true })
	calls["SetMusicEffects"] = SetMusicEffects(1, []float32{0, 0, 0, 0, 0})
	calls["ClearMusicEffects"] = ClearMusicEffects(1)
	calls["SetMasterEffects"] = SetMasterEffects([]float32{0, 0, 0, 0, 0})
	calls["ClearMasterEffects"] = ClearMasterEffects()
	calls["StartAudioCapture"] = StartAudioCapture(16)
	calls["StopAudioCapture"] = StopAudioCapture()
	_, calls["ReadAudioCapture"] = ReadAudioCapture()
	calls["SetMaterialTexture"] = SetMaterialTexture(1, 0, Texture{Id: 2})
	calls["SetModelMaterialTexture"] = SetModelMaterialTexture(1, 0, 0, Texture{Id: 2})
	_, calls["CheckCollisionLines"] = CheckCollisionLines(Vector2{}, Vector2{}, Vector2{}, Vector2{})
	for name, err := range calls {
		if !HasStatus(err, StatusWrongThread) {
			t.Errorf("%s from another thread: got %v, want status %d", name, err, StatusWrongThread)
		}
	}
}

func TestDescribe(t *testing.T) {
	err := &StatusError{Function: "DrawText", Code: StatusWrongThread}
	if got, want := Describe(err), "DrawText: raylib must be called from the main goroutine"; got != want {
		t.Errorf("Describe: got %q, want %q", got, want)
	}
	other := errors.New("plain error")
	if got := Describe(other); got != "plain error" {
		t.Errorf("Describe plain error: got %q", got)
	}
}
