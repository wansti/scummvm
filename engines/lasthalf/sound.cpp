/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "lasthalf/sound.h"

#include "common/array.h"
#include "common/file.h"
#include "common/memstream.h"
#include "common/path.h"
#include "common/system.h"
#include "common/util.h"

#include "audio/decoders/raw.h"
#include "audio/mixer.h"

#ifdef USE_VORBIS
#include "audio/audiostream.h"
#include "audio/decoders/vorbis.h"
#endif

namespace Lasthalf {

struct VoicePart {
	uint32 startMs;
	uint32 durationMs;
};
static const VoicePart kVoiceParts[] = {
	{ 0,     25000 },  // Sound::kVoiceWelcome:     0.000s, 25.000s long
	{ 25000,  5000 },  // Sound::kVoiceGoodEvening: 25.000s,  5.000s long
	{ 30000,  6000 },  // Sound::kVoiceOnlyFools:   30.000s,  6.000s long
	{ 36000,  6000 },  // Sound::kVoiceNoEscape:    36.000s,  6.000s long
	{ 42000,  5000 },  // Sound::kVoiceScream:      42.000s,  5.000s long
	{ 47000,  9008 }   // Sound::kVoiceDeath:       47.000s,  9.008s long (to end of file)
};


Sound::~Sound() {
	stop();
#ifdef USE_VORBIS
	delete[] _soundData;
#endif
}

void Sound::init() {
#ifdef USE_VORBIS
	delete[] _soundData;
	_soundData = nullptr;
	_soundSize = 0;
	_handleActive = false;

	Common::File file;
	if (!file.open(Common::Path("lh1sounds.ogg", '/')))
		return;
	_soundSize = file.size();
	if (_soundSize == 0)
		return;
	_soundData = new byte[_soundSize];
	if (file.read(_soundData, _soundSize) != _soundSize) {
		warning("Sound::init: cannot read lh1sounds.ogg");
		delete[] _soundData;
		_soundData = nullptr;
		_soundSize = 0;
	}
#endif
}

void Sound::playLH1Sound(VoiceLine line) {
#ifdef USE_VORBIS
	if (_soundData && line >= 0 && line < ARRAYSIZE(kVoiceParts)) {
		const VoicePart &p = kVoiceParts[line];

		// Stream from the in-memory copy. The MemoryReadStream does not own
		// the buffer (DisposeAfterUse::NO default), so the data stays valid
		// for the whole session. Ownership chain: MemoryReadStream -> Vorbis
		// stream -> limiting wrapper, all DisposeAfterUse::YES; playStream's
		// default autofreeStream frees the whole chain when playback ends.
		Common::MemoryReadStream *mem = new Common::MemoryReadStream(_soundData, _soundSize);
		Audio::SeekableAudioStream *stream = Audio::makeVorbisStream(mem, DisposeAfterUse::YES);
		if (!stream) {
			warning("Sound::playLH1Sound: cannot decode lh1sounds.ogg");
			return;  // makeVorbisStream already deleted mem
		}
		if (!stream->seek(Audio::Timestamp(p.startMs, 1000))) {
			warning("Sound::playLH1Sound: cannot seek to voice part %d", (int)line);
			delete stream;  // the stream chain owns mem
			return;
		}
		Audio::AudioStream *limited = makeLimitingAudioStream(stream, Audio::Timestamp(p.durationMs, 1000), DisposeAfterUse::YES);
		g_system->getMixer()->playStream(Audio::Mixer::kSFXSoundType, &_currentHandle, limited);
		_handleActive = true;
		return;
	}
#endif
	//AI Ogg-absent fallback (user request): when lh1sounds.ogg is not
	//AI present (or the build has no vorbis support, so it cannot load),
	//AI the PC-speaker melodies are reproduced with the QB PLAY
	//AI interpreter on the music handle instead of the recording. The
	//AI melodies (Tune enum in sound.h) are byte-verified against both
	//AI game EXEs and identical in both games: title melody G1 DS:0x1eaa /
	//AI G2 DS:0x1dd8, death tune G1 DS:0x3602 / G2 DS:0x401e.
	//AI kVoiceNoEscape (room 28, where the original plays a voice line
	//AI instead of the melody) also falls back to the death tune (user
	//AI request). The ogg parts also contain spoken voice (laugh/welcome,
	//AI play-again question, the room-28 line) which has no fallback; the
	//AI remaining lines are voice-only and stay silent.
	if (line == kVoiceWelcome)
		playTune(kTuneTitle);
	else if (line == kVoiceDeath || line == kVoiceNoEscape)
		playTune(kTuneDeath);
}

void Sound::stop() {
	stopVoice();
	stopMusic();
}

//AI Interrupts only the voice handle (say/playLH1Sound), leaving any
//AI melody on the music handle playing.
void Sound::stopVoice() {
	if (_handleActive) {
		g_system->getMixer()->stopHandle(_currentHandle);
		_handleActive = false;
	}
}

//AI Interrupts only the music handle (playTune).
void Sound::stopMusic() {
	if (_musicActive) {
		g_system->getMixer()->stopHandle(_musicHandle);
		_musicActive = false;
	}
}

//AI --- Game-2 V2 voice playback (Covox SAY 3.33) ---
//AI Format reverse-engineered from SAY.EXE. A V2 file has a 16-byte header
//AI (8-byte magic FF 55 FF AA FF 55 FF AA, type byte 0x83, rate byte,
//AI 6 reserved bytes) followed by 3-byte groups encoding 8 ADPCM codes
//AI each (2.67 bits/sample). FF AA AA ends the stream; FF 55 55 + 16-bit
//AI count emits a silence run of (count + 0x1b) samples of 0x80 and resets
//AI the decoder state.

//AI ADPCM step table: 49 16-bit words from SAY.EXE (DS:0x9ae). The player
//AI clamps the table index (a byte offset, always even) to 0x60.
static const uint16 kV2StepTable[49] = {
	256,  279,  304,  332,  362,  395,  431,  470,  512,  558,
	609,  664,  724,  790,  861,  939,  1024, 1117, 1218, 1328,
	1448, 1579, 1722, 1878, 2048, 2233, 2435, 2656, 2896, 3158,
	3444, 3756, 4096, 4467, 4871, 5312, 5793, 6317, 6889, 7512,
	8192, 8933, 9742, 10624, 11585, 12634, 13777, 15024, 16384
};

//AI Decodes a V2 file to unsigned 8-bit mono PCM. Returns false when the
//AI header is bad or the type is unsupported. On success *pcmOut holds a
//AI malloc'd buffer (makeRawStream frees it with free()), *pcmSizeOut its
//AI length in bytes and *rateOut the sample rate in Hz.
static bool decodeV2(const byte *data, uint32 size, byte **pcmOut, uint32 *pcmSizeOut, uint32 *rateOut) {
	static const byte kV2Magic[8] = { 0xff, 0x55, 0xff, 0xaa, 0xff, 0x55, 0xff, 0xaa };
	if (size < 19 || memcmp(data, kV2Magic, 8) != 0)
		return false;
	if (data[8] != 0x83) {
		warning("decodeV2: unsupported V2 type 0x%02x", data[8]);
		return false;
	}
	uint32 rateCode = data[9] ? data[9] : 0x84;
	//AI SAY.EXE programs PIT channel 2 with period (256 - rateCode) clocks
	//AI at 1193180 Hz, so the sample rate is 1193180 / (256 - rateCode)
	//AI (rate byte 132 -> ~9622 Hz).
	*rateOut = 1193180 / (256 - rateCode);

	Common::Array<byte> pcm;
	uint32 pos = 16;
	int32 acc = 0x8000;
	int index = 0;  //AI byte offset into kV2StepTable (always even)
	while (pos + 3 <= size) {
		byte b0 = data[pos], b1 = data[pos + 1], b2 = data[pos + 2];
		pos += 3;
		if (b0 == 0xff) {
			uint16 marker = (uint16)(b1 | (b2 << 8));
			if (marker == 0xaaaa)
				break;  //AI end marker
			if (marker == 0x5555) {
				//AI silence run: 16-bit count + 0x1b samples of 0x80
				if (pos + 2 > size)
					break;
				uint32 count = (uint32)(data[pos] | (data[pos + 1] << 8)) + 0x1b;
				pos += 2;
				acc = 0x8000;
				index = 0;
				for (uint32 i = 0; i < count; i++)
					pcm.push_back(0x80);
				continue;
			}
			//AI any other 0xff group is normal data
		}
		for (int k = 0; k < 8; k++) {
			int shift = 7 - k;
			int code = (((b0 >> shift) & 1) << 2) | (((b1 >> shift) & 1) << 1) | ((b2 >> shift) & 1);
			int c2 = code & 3;
			int32 step = kV2StepTable[index >> 1];
			int32 delta = (step >> 1) + c2 * step;
			if (code < 4) {
				acc += delta;
				if (acc > 0xffff)
					acc = 0xffff;
			} else {
				acc -= delta;
				if (acc < 0)
					acc = 0;
			}
			switch (c2) {
			case 3:  index = MIN(index + 16, 0x60); break;
			case 2:  index = MIN(index + 4, 0x60); break;
			case 1:  index = MAX(index - 2, 0); break;
			default: index = MAX(index - 4, 0); break;
			}
			int sample = (acc >> 8) + ((acc & 0xff) >= 0x80 ? 1 : 0);
			pcm.push_back((byte)MIN(sample, 0xff));
		}
	}
	if (pcm.empty())
		return false;
	*pcmSizeOut = pcm.size();
	*pcmOut = (byte *)malloc(*pcmSizeOut);
	if (!*pcmOut)
		return false;
	memcpy(*pcmOut, &pcm[0], *pcmSizeOut);
	return true;
}

//AI Plays a game-2 V2 voice file. Shares the voice handle with
//AI playLH1Sound so stop() interrupts whichever voice is playing; say()
//AI stops any currently playing voice first (the original runs SAY.EXE
//AI as a child process, so its voice lines never overlap either). A
//AI melody on the music handle keeps playing.
void Sound::say(const Common::String &filename) {
	Common::File file;
	//AI Game-2 data files are uppercase on disk; try the name as given,
	//AI then uppercase, then lowercase (mirrors PixImage::loadFromFile).
	if (!file.open(Common::Path(filename, '/'))) {
		Common::String upper(filename);
		upper.toUppercase();
		if (!file.open(Common::Path(upper, '/'))) {
			Common::String lower(filename);
			lower.toLowercase();
			if (!file.open(Common::Path(lower, '/'))) {
				warning("Sound::say: cannot open %s", filename.c_str());
				return;
			}
		}
	}
	uint32 size = file.size();
	byte *data = (byte *)malloc(size);
	if (!data || file.read(data, size) != size) {
		warning("Sound::say: cannot read %s", filename.c_str());
		free(data);
		return;
	}
	file.close();

	byte *pcm = nullptr;
	uint32 pcmSize = 0, rate = 0;
	bool ok = decodeV2(data, size, &pcm, &pcmSize, &rate);
	free(data);
	if (!ok) {
		warning("Sound::say: %s is not a supported V2 file", filename.c_str());
		return;
	}

	stopVoice();
	//AI Ownership chain: malloc'd PCM buffer -> MemoryReadStream
	//AI (DisposeAfterUse::YES, frees with free()) -> raw stream -> mixer
	//AI autofree, so the buffer lives exactly as long as playback.
	Audio::SeekableAudioStream *stream = Audio::makeRawStream(pcm, pcmSize, (int)rate, Audio::FLAG_UNSIGNED, DisposeAfterUse::YES);
	g_system->getMixer()->playStream(Audio::Mixer::kSFXSoundType, &_currentHandle, stream);
	_handleActive = true;
}

//AI --- PC-speaker melodies (QB PLAY) ---
//AI PIT input clock. The runtime computes the channel 2 divisor with
//AI integer division floor(kPitClock / freq) (BRUN20.EXE file offset
//AI 0x90fb: DX:AX = 0x1234DC, div cx).
static const double kPitClock = 1193180.0;

//AI Square wave amplitude for the unsigned 8-bit PCM (centered at 0x80).
static const byte kAmp = 64;

struct TuneEvent {
	uint32 divisor;	//AI PIT channel 2 divisor; 0 = rest
	uint16 soundMs;	//AI audible part of the slot
	uint16 gapMs;		//AI silence after the sound (articulation)
};

//AI Event tables dumped from the old notation parser's output, so the
//AI rendered PCM is byte-identical to the parsed version. The parser's
//AI empirical calibration is baked into these numbers: runtime octave N
//AI sounds at equal-temperament octave N + 2 (A = 110 Hz at O0), MN
//AI articulation (a note sounds 7/8 of its slot, then 1/8 silence),
//AI default tempo T120, and the ~3% slot stretch (600/582.6) measured
//AI from the lh1sounds.ogg recording. divisor 0 = rest (silence for the
//AI whole slot). The per-event comments show the notation tokens.

//AI Title melody: "MB O0 AA FF L1 A L2 F AG L2 F L2 AF L1 A"
//AI (G1 DS:0x1eaa / G2 DS:0x1dd8, identical in both games).
static const TuneEvent kTitleEvents[] = {
	{ 10847, 450, 65 },	//AI A  L4 (O0)
	{ 10847, 450, 65 },	//AI A  L4
	{ 13666, 450, 65 },	//AI F  L4
	{ 13666, 450, 65 },	//AI F  L4
	{ 10847, 1802, 258 },	//AI A  L1
	{ 13666, 901, 129 },	//AI F  L2
	{ 10847, 901, 129 },	//AI A  L2
	{ 12175, 901, 129 },	//AI G  L2
	{ 13666, 901, 129 },	//AI F  L2
	{ 10847, 901, 129 },	//AI A  L2
	{ 13666, 901, 129 },	//AI F  L2
	{ 10847, 1802, 258 },	//AI A  L1
};

//AI Death tune: "L4 O0 G P16 G P16 L8 G P32 L2 G L2 A+ P64 A P64 L4 G P32 G P32 L2 G- L1 G"
//AI (G1 DS:0x3602 / G2 DS:0x401e, identical in both games).
static const TuneEvent kDeathEvents[] = {
	{ 12175, 450, 65 },	//AI G  L4 (O0)
	{ 0, 129, 0 },		//AI P16 rest
	{ 12175, 450, 65 },	//AI G  L4
	{ 0, 129, 0 },		//AI P16 rest
	{ 12175, 224, 33 },	//AI G  L8
	{ 0, 64, 0 },		//AI P32 rest
	{ 12175, 901, 129 },	//AI G  L2
	{ 10238, 901, 129 },	//AI A+ L2 (A sharp)
	{ 0, 32, 0 },		//AI P64 rest
	{ 10847, 901, 129 },	//AI A  L2
	{ 0, 32, 0 },		//AI P64 rest
	{ 12175, 450, 65 },	//AI G  L4
	{ 0, 64, 0 },		//AI P32 rest
	{ 12175, 450, 65 },	//AI G  L4
	{ 0, 64, 0 },		//AI P32 rest
	{ 12899, 901, 129 },	//AI G- L2 (G flat = F sharp)
	{ 12175, 1802, 258 },	//AI G  L1
};

static const TuneEvent *tuneEvents(Sound::Tune tune, uint32 &count) {
	switch (tune) {
	case Sound::kTuneTitle:
		count = ARRAYSIZE(kTitleEvents);
		return kTitleEvents;
	case Sound::kTuneDeath:
		count = ARRAYSIZE(kDeathEvents);
		return kDeathEvents;
	default:
		count = 0;
		return nullptr;
	}
}

//AI Total length of a tune in ms.
static uint32 tuneTotalMs(Sound::Tune tune) {
	uint32 count;
	const TuneEvent *events = tuneEvents(tune, count);
	uint32 total = 0;
	for (uint32 i = 0; i < count; i++)
		total += events[i].soundMs + events[i].gapMs;
	return total;
}

//AI Bytes needed to render the tune at the given sample rate.
static uint32 tuneRenderSize(Sound::Tune tune, uint32 rate) {
	return (uint32)(((uint64)tuneTotalMs(tune) * rate + 999) / 1000);
}

//AI Renders the tune as unsigned 8-bit mono PCM (0x80 = silence) into buf,
//AI which must hold at least tuneRenderSize(tune, rate) bytes. Square wave
//AI at each event's PIT divisor, 0x80 center, amplitude kAmp - what the
//AI original BRUN20.EXE runtime produces on the PC speaker.
static void tuneRender(Sound::Tune tune, byte *buf, uint32 rate) {
	uint32 count;
	const TuneEvent *events = tuneEvents(tune, count);
	uint32 pos = 0;
	uint32 cumMs = 0;
	for (uint32 i = 0; i < count; i++) {
		const TuneEvent &e = events[i];
		//AI sample boundaries from cumulative ms, so rounding never drifts
		uint32 soundEndMs = cumMs + e.soundMs;
		uint32 gapEndMs = soundEndMs + e.gapMs;
		uint32 s1 = (uint32)(((uint64)soundEndMs * rate + 500) / 1000);
		uint32 s2 = (uint32)(((uint64)gapEndMs * rate + 500) / 1000);
		if (e.divisor == 0) {
			while (pos < s2)
				buf[pos++] = 0x80;
		} else {
			double freq = kPitClock / e.divisor;
			double inc = freq / rate;
			double phase = 0.0;
			while (pos < s1) {
				buf[pos++] = (phase < 0.5) ? (byte)(0x80 + kAmp) : (byte)(0x80 - kAmp);
				phase += inc;
				if (phase >= 1.0)
					phase -= 1.0;
			}
			while (pos < s2)
				buf[pos++] = 0x80;
		}
		cumMs = gapEndMs;
	}
}

//AI Plays one of the fixed PC-speaker melodies (Tune enum in sound.h) on
//AI the dedicated music handle, so it can overlap with voice playback
//AI like the original. The event tables above are pre-rendered from the
//AI QB PLAY notations byte-verified against both game EXEs; the PCM
//AI buffer ownership chain is the same as in say() (malloc -> raw stream
//AI -> mixer autofree).
void Sound::playTune(Tune tune) {
	const uint32 rate = 22050;
	uint32 size = tuneRenderSize(tune, rate);
	if (size == 0)
		return;
	byte *pcm = (byte *)malloc(size);
	if (!pcm)
		return;
	tuneRender(tune, pcm, rate);

	stopMusic();
	Audio::SeekableAudioStream *stream = Audio::makeRawStream(pcm, size, (int)rate, Audio::FLAG_UNSIGNED, DisposeAfterUse::YES);
	g_system->getMixer()->playStream(Audio::Mixer::kSFXSoundType, &_musicHandle, stream);
	_musicActive = true;
}

//AI Raw PC-speaker tone (QB SOUND statement, BRUN20.EXE RT3E_94/95 -
//AI handlers disassembled: fn94 stores bx=frequency to DS:0x1100 and
//AI copies the 4-byte float duration from [dx] to DS:0x1102, fn95 reads
//AI them back, starts the speaker and busy-waits the tick count). The
//AI original programs PIT channel 2 with divisor floor(1193180/freq)
//AI and gates the speaker for the duration in 18.2 Hz clock ticks.
//AI Rendered with the same square-wave convention as tuneRender above:
//AI unsigned 8-bit mono at 22050 Hz, 0x80 center, amplitude kAmp, phase
//AI accumulator at the divisor frequency. Music handle like
//AI playTune, so the tone overlaps voice playback.
void Sound::playTone(uint32 freqHz, uint32 ticks) {
	if (freqHz == 0 || ticks == 0)
		return;
	const uint32 divisor = (uint32)(kPitClock / freqHz);
	if (divisor == 0)
		return;
	const double freq = kPitClock / divisor;
	const uint32 rate = 22050;
	//AI duration in ms: ticks of the 18.2 Hz system timer (65536/1193180 s)
	const uint32 ms = (uint32)(ticks * 65536.0 * 1000.0 / kPitClock + 0.5);
	const uint32 size = (uint32)(((uint64)ms * rate + 500) / 1000);
	if (size == 0)
		return;
	byte *pcm = (byte *)malloc(size);
	if (!pcm)
		return;
	const double inc = freq / rate;
	double phase = 0.0;
	for (uint32 i = 0; i < size; i++) {
		pcm[i] = (phase < 0.5) ? (byte)(0x80 + kAmp) : (byte)(0x80 - kAmp);
		phase += inc;
		if (phase >= 1.0)
			phase -= 1.0;
	}

	stopMusic();
	Audio::SeekableAudioStream *stream = Audio::makeRawStream(pcm, size, (int)rate, Audio::FLAG_UNSIGNED, DisposeAfterUse::YES);
	g_system->getMixer()->playStream(Audio::Mixer::kSFXSoundType, &_musicHandle, stream);
	_musicActive = true;
}

} // End of namespace Lasthalf
