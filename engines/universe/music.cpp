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

#include "audio/audiostream.h"
#include "audio/mods/protracker.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/mutex.h"
#include "common/ptr.h"
#include "common/textconsole.h"
#include "universe/music.h"

namespace Universe {

/** Reads a NoisePacker 2 module into the ProTracker structures */
class NoisePackerModule : public Modules::Module {
public:
	NoisePackerModule() {
		memset(sample, 0, sizeof(sample));
		memset(songpos, 0, sizeof(songpos));
		pattern = nullptr;
		songlen = 0;
	}

	bool loadTune(const ByteArray &data, int start, int loop);
};

bool NoisePackerModule::loadTune(const ByteArray &data, int start, int loop) {
	if (data.size() < 8)
		return false;
	const uint sampleCount = READ_BE_UINT16(&data[0]) >> 4;
	const uint orderSize = READ_BE_UINT16(&data[2]), tracksSize = READ_BE_UINT16(&data[4]), noteSize = READ_BE_UINT16(&data[6]);
	const uint orderPos = 8 + sampleCount * 16 + 4;
	const uint tracksPos = orderPos + orderSize, notePos = tracksPos + tracksSize;
	uint samplePos = notePos + noteSize;
	const int positions = orderSize / 2;
	if (sampleCount > NUM_SAMPLES || samplePos > data.size() || sampleCount == 0)
		return false;

	// Scene 39 asks for a position its module does not have
	if (start >= positions)
		start = loop = 0;

	for (uint i = 0; i < sampleCount; ++i) {
		const byte *src = &data[8 + i * 16];
		sample[i].len = READ_BE_UINT16(src + 4) * 2;
		sample[i].finetune = src[6] & 15;
		sample[i].vol = src[7];
		sample[i].replen = READ_BE_UINT16(src + 12) * 2;
		sample[i].repeat = READ_BE_UINT16(src + 14) * 2;
		if (samplePos + sample[i].len > data.size())
			return false;
		if (sample[i].len) {
			sample[i].data = new int8[sample[i].len];
			memcpy(sample[i].data, &data[samplePos], sample[i].len);
			samplePos += sample[i].len;
		}
	}

	// A tune lasts until the first pattern with a jump. The jump leads to the
	// position from the table of the game, not to the one in the module
	pattern = new Modules::pattern_t[128];
	memset(pattern, 0, sizeof(Modules::pattern_t) * 128);
	bool finished = false;
	for (int pos = start; pos < positions && songlen < 128 && !finished; ++pos, ++songlen) {
		songpos[songlen] = songlen;
		const uint patternNum = READ_BE_UINT16(&data[orderPos + pos * 2]) / 8;
		if ((patternNum + 1) * 8 > tracksSize)
			return false;

		for (int track = 0; track < 4; ++track) {
			const uint trackPos = notePos + READ_BE_UINT16(&data[tracksPos + patternNum * 8 + track * 2]);
			if (trackPos + 64 * 3 > notePos + noteSize)
				return false;
			for (int row = 0; row < 64; ++row) {
				const byte *src = &data[trackPos + row * 3];
				// Tracks are stored from the last channel to the first
				Modules::note_t &note = pattern[songlen][row][3 - track];
				byte effect = src[1] & 15, param = src[2];

				note.sample = ((src[0] & 1) << 4) | (src[1] >> 4);
				if (src[0] >> 1) {
					note.period = noteToPeriod((src[0] >> 1) + 11);
					note.note = periodToNote(note.period);
				}

				if (effect == 7)
					effect = 10;
				if (effect == 8 || effect == 14) {
					effect = param = 0;
				} else if (effect == 5 || effect == 6 || effect == 10) {
					// Volume slides are a signed number instead of two digits
					param = param >= 128 ? (256 - param) & 15 : MIN<byte>(param, 15) << 4;
				} else if (effect == 11) {
					param = CLIP(loop - start, 0, 127);
					finished = true;
				}
				note.effect = (effect << 8) | param;
			}
		}
	}
	return songlen > 0;
}

class NoisePackerStream : public Modules::ProtrackerStream {
public:
	NoisePackerStream(NoisePackerModule *module, int rate) : ProtrackerStream(rate, true) {
		_module = module;
		startPaula();
	}
};

/** Starts silently and changes its volume slowly. Another stream may follow the first one */
class FadingStream : public Audio::AudioStream {
private:
	Common::ScopedPtr<Audio::AudioStream> _stream, _next;
	const int _stepSize;	// Samples until the volume changes again
	int _stepLeft;
	int _volume, _targetVolume;

public:
	enum { kFullVolume = 64, kVolumeStep = 2, kStepsPerSecond = 50 };

	FadingStream(Audio::AudioStream *stream, Audio::AudioStream *next) : _stream(stream), _next(next),
			_stepSize(stream->getRate() / kStepsPerSecond * (stream->isStereo() ? 2 : 1)), _stepLeft(_stepSize),
			_volume(0), _targetVolume(kFullVolume) {
	}

	void fadeTo(int volume, bool atOnce) {
		_targetVolume = volume;
		if (atOnce)
			_volume = volume;
	}

	bool isStereo() const override { return _stream->isStereo(); }
	int getRate() const override { return _stream->getRate(); }
	bool endOfData() const override { return _stream->endOfData() && !_next; }
	bool endOfStream() const override { return _stream->endOfStream() && !_next; }

	int readBuffer(int16 *buffer, const int numSamples) override {
		int result = MAX(_stream->readBuffer(buffer, numSamples), 0);
		if (result < numSamples && _next && _stream->endOfStream()) {
			_stream.reset(_next.release());
			result += MAX(_stream->readBuffer(buffer + result, numSamples - result), 0);
		}
		if (_volume == kFullVolume && _targetVolume == kFullVolume)
			return result;
		for (int i = 0; i < result; ++i) {
			buffer[i] = buffer[i] * _volume / kFullVolume;
			if (--_stepLeft <= 0) {
				_stepLeft = _stepSize;
				_volume += CLIP<int>(_targetVolume - _volume, -kVolumeStep, kVolumeStep);
			}
		}
		return result;
	}
};

// The CD32 version has fewer tunes with other numbers. These tables are from its program
static const int8 kCDTracks[] = {
	-1, -1, -1, 10, 3, 2, 4, 12, 5, 14, 5, 6, 3, 11, 16, 14,
	18, 13, 13, 19, 14, 8, 20, 17, 7, 9, 21, -1, -1, 22, 11, 23,
	15, 24, 24, 15, -1, 24, 8
};

static const int8 kCDSceneTunes[] = {
	5, 5, 6, 6, 15, 17, 6, 17, -1, 11, 12, 31, -1, 16, 25, 6,
	6, 6, 8, 9, 14, 19, 10, 10, 14, 10, 10, 21, 10, 10, 18, -1,
	21, 21, 21, 22, -1, -1, 29, 14, 15, 24, 6, 17, 7, 11, 12, 11,
	12, 12, 15, 25, -1, -1, -1, 16, 25, 23
};

enum {
	kGoOn = -1,			// The tune before this one is still played
	kLikeScene = -2,	// The one that belongs to the scene
	kCDTitle = 3,
	kCDWarning = 37,
	kCDAfterWarning = 16,
	kCDBook = 23
};

/** What the CD32 version plays when the floppy version starts a tune, or chooses it for a whole scene */
static const struct {
	int8 tune, started, forScene;
} kCDTunes[] = {
	{ 3, 17, 16 }, { 4, kGoOn, 17 }, { 6, 6, kGoOn }, { 8, kGoOn, 17 }, { 9, kGoOn, 17 },
	{ 11, 25, kGoOn }, { 15, 17, kGoOn }, { 17, 17, kGoOn }, { 24, 10, kGoOn }, { 25, kGoOn, 17 },
	{ 27, 35, 35 }, { 28, 36, kGoOn }, { 29, kCDWarning, kGoOn }, { 31, kCDWarning, kGoOn }, { 33, 18, kGoOn },
	{ 35, 12, kLikeScene }, { 36, kGoOn, 12 }, { 39, kGoOn, 22 }, { 45, kGoOn, kLikeScene }, { 46, kGoOn, 17 },
	{ 52, 34, kGoOn }, { 54, 13, 13 }, { 58, 7, kGoOn }, { 59, 26, kGoOn }, { 60, kGoOn, 16 },
	{ 62, 31, kGoOn }, { 63, 31, kGoOn }, { 71, kCDTitle, kGoOn }, { 74, 26, kGoOn }, { 75, kGoOn, 16 }
};

static int cdTuneOfScene(int sceneNum) {
	return sceneNum >= 1 && sceneNum <= ARRAYSIZE(kCDSceneTunes) ? kCDSceneTunes[sceneNum - 1] : (int)kGoOn;
}

static int cdTuneFor(int sceneNum, int tune, bool forScene) {
	enum { kArcway = 17, kArcwayTune = 8 };
	if (forScene && sceneNum == kArcway && tune == kArcwayTune)
		return 16;
	for (uint i = 0; i < ARRAYSIZE(kCDTunes); ++i) {
		if (kCDTunes[i].tune == tune) {
			const int result = forScene ? kCDTunes[i].forScene : kCDTunes[i].started;
			return result == kLikeScene ? cdTuneOfScene(sceneNum) : result;
		}
	}
	return kGoOn;
}

/** The original leaves the last seconds out. On its CD, the next track can already be heard there */
static Audio::AudioStream *openTrack(int cdTune, uint loops) {
	enum { kUnusedTime = 4000 };
	const int track = cdTune >= 0 && cdTune < ARRAYSIZE(kCDTracks) ? kCDTracks[cdTune] : -1;
	if (track < 0)
		return nullptr;
	Audio::SeekableAudioStream *stream = Audio::SeekableAudioStream::openStreamFile(Common::Path(Common::String::format("track%02d", track)));
	if (!stream)
		stream = Audio::SeekableAudioStream::openStreamFile(Common::Path(Common::String::format("track%d", track)));
	if (!stream) {
		warning("CD track %d is missing", track);
		return nullptr;
	}
	debug(1, "CD track %d", track);
	const int length = stream->getLength().msecs();
	return Audio::makeLoopingAudioStream(stream, Audio::Timestamp(0, 1000),
		Audio::Timestamp(length > 2 * kUnusedTime ? length - kUnusedTime : length, 1000), loops);
}

bool Music::playScene(const Executable &exe, int sceneNum, int tune) {
	const uint32 kSceneTunes = 0xf1d4;
	const int cdTune = tune ? cdTuneFor(sceneNum, tune, true) : cdTuneOfScene(sceneNum);
	if (!tune)
		tune = (int16)exe.word(kSceneTunes + (sceneNum - 1) * 2);
	return start(exe, sceneNum, tune, cdTune);
}

bool Music::play(const Executable &exe, int sceneNum, int tune) {
	return start(exe, sceneNum, tune, cdTuneFor(sceneNum, tune, false));
}

bool Music::playStory(const Executable &exe, bool book) {
	const int kTune = 71;
	const int cdTune = book ? kCDBook : kCDTitle;
	if (_fromCD && startTrack(cdTune, book ? 0 : 1)) {
		_tune = kTune;
		return true;
	}
	return playFile(exe, "TITLE.NP", kTune);
}

/** Both kinds of music are remembered, as the player may choose the other one before going on with a saved game */
bool Music::start(const Executable &exe, int sceneNum, int tune, int cdTune) {
	const uint32 kFileNames = 0xf248, kSceneFiles = 0xf294;
	if (_fromCD ? cdTune < 0 : tune < 0)
		fadeIn();

	// Scenes without a file of their own go on with the last one
	Common::String name = _fileName;
	if (tune >= 0) {
		const int16 file = exe.word(kSceneFiles + (sceneNum - 1) * 2);
		if (file >= 0)
			name = exe.fileName(exe.dword(kFileNames + file * 4));
	}
	if (!_fromCD) {
		const bool result = tune < 0 || playFile(exe, name, tune);
		if (cdTune >= 0)
			_cdTune = cdTune == kCDWarning ? (int)kCDAfterWarning : cdTune;
		return result;
	}

	const bool result = cdTune < 0 || startTrack(cdTune, 0);
	if (tune >= 0) {
		_tune = tune;
		_fileName = name;
	}
	return result;
}

bool Music::startTrack(int cdTune, uint loops) {
	if (cdTune == _cdTune && _mixer->isSoundHandleActive(_handle)) {
		fadeIn();
		return true;
	}
	if (kCDTracks[cdTune] < 0) {
		fadeIn();
		return true;
	}

	const bool warningTune = cdTune == kCDWarning;
	Audio::AudioStream *stream = openTrack(cdTune, warningTune ? 1 : loops);
	if (!stream)
		return false;
	Audio::AudioStream *next = warningTune ? openTrack(kCDAfterWarning, 0) : nullptr;
	if (next && (next->getRate() != stream->getRate() || next->isStereo() != stream->isStereo())) {
		delete next;
		next = nullptr;
	}
	const int tune = _tune;
	stop();
	_tune = tune;
	startStream(stream, next);
	_cdTune = warningTune ? (int)kCDAfterWarning : cdTune;
	return true;
}

void Music::startStream(Audio::AudioStream *stream, Audio::AudioStream *next) {
	_stream = new FadingStream(stream, next);
	_mixer->playStream(Audio::Mixer::kMusicSoundType, &_handle, _stream);
}

bool Music::playFile(const Executable &exe, const Common::String &name, int tune) {
	const uint32 kStartTable = 0xbd52, kLoopTable = 0xbd9e, kTableSize = 76;
	if (tune < 0 || tune >= (int)kTableSize || name.empty())
		return false;
	if (tune == _tune && name == _fileName && _mixer->isSoundHandleActive(_handle)) {
		fadeIn();
		return true;
	}
	const int cdTune = _cdTune;
	stop();
	_cdTune = cdTune;
	_fileName = name;

	// The tables hold offsets into a list of words; loops point one entry early
	const uint16 startEntry = exe.word((kStartTable + tune) & ~1), loopEntry = exe.word((kLoopTable + tune) & ~1);
	const int start = ((tune & 1) ? startEntry & 0xff : startEntry >> 8) / 2;
	const int loop = (((tune & 1) ? loopEntry & 0xff : loopEntry >> 8) + 2) / 2;

	const ByteArray data = loadPackedFile(name);
	// The DOS version has other music. That of the Amiga is only played if its files are there
	if (data.empty() && exe.isDOS())
		return false;
	NoisePackerModule *module = new NoisePackerModule();
	if (!module->loadTune(data, start, loop)) {
		warning("Could not load tune %d from %s", tune, name.c_str());
		delete module;
		return false;
	}
	startStream(new NoisePackerStream(module, _mixer->getOutputRate()), nullptr);
	_tune = tune;
	return true;
}

void Music::sync(Common::Serializer &s, const Executable &exe, int sceneNum) {
	int16 tune = _tune, cdTune = _cdTune;
	Common::String file = _fileName;
	s.syncAsSint16LE(tune);
	s.syncString(file);
	if (s.isLoading())
		cdTune = cdTuneOfScene(sceneNum);
	s.syncAsSint16LE(cdTune, 4);
	if (!s.isLoading() || s.err())
		return;

	stop();
	if (cdTune >= ARRAYSIZE(kCDTracks))
		cdTune = -1;
	if (!_fromCD) {
		if (tune >= 0)
			playFile(exe, file, tune);
	} else if (cdTune >= 0) {
		startTrack(cdTune, 0);
	}
	_tune = tune;
	_fileName = file;
	_cdTune = cdTune;
}

void Music::fadeTo(int volume, bool atOnce) {
	Common::StackLock lock(_mixer->mutex());
	if (_stream && _mixer->isSoundHandleActive(_handle))
		_stream->fadeTo(volume, atOnce);
}

void Music::fadeIn(bool atOnce) {
	fadeTo(FadingStream::kFullVolume, atOnce);
}

void Music::stop() {
	_mixer->stopHandle(_handle);
	_stream = nullptr;
	_tune = _cdTune = -1;
}

} // End of namespace Universe
