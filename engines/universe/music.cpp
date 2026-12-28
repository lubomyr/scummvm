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
private:
	const int _stepSize;	// Samples until the volume changes again
	int _stepLeft;
	int _volume, _targetVolume;

public:
	enum { kFullVolume = 64, kVolumeStep = 2, kStepsPerSecond = 50, kChannels = 2 };

	NoisePackerStream(NoisePackerModule *module, int rate) : ProtrackerStream(rate, true),
			_stepSize(rate / kStepsPerSecond * kChannels), _stepLeft(_stepSize), _volume(0), _targetVolume(kFullVolume) {
		_module = module;
		startPaula();
	}

	void fadeTo(int volume, bool atOnce) {
		_targetVolume = volume;
		if (atOnce)
			_volume = volume;
	}

	int readBuffer(int16 *buffer, const int numSamples) override {
		const int result = ProtrackerStream::readBuffer(buffer, numSamples);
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

bool Music::play(const Executable &exe, int sceneNum, int tune) {
	const uint32 kFileNames = 0xf248, kSceneFiles = 0xf294;

	// Scenes without a file of their own go on with the last one
	const int16 file = exe.word(kSceneFiles + (sceneNum - 1) * 2);
	Common::String name = file >= 0 ? exe.string(exe.dword(kFileNames + file * 4) + 1) : _fileName;
	name.toUppercase();
	return playFile(exe, name, tune);
}

bool Music::playFile(const Executable &exe, const Common::String &name, int tune) {
	const uint32 kStartTable = 0xbd52, kLoopTable = 0xbd9e, kTableSize = 76;
	if (tune < 0 || tune >= (int)kTableSize || name.empty())
		return false;
	if (tune == _tune && name == _fileName && _mixer->isSoundHandleActive(_handle)) {
		fadeIn();
		return true;
	}
	stop();
	_fileName = name;

	// The tables hold offsets into a list of words; loops point one entry early
	const uint16 startEntry = exe.word((kStartTable + tune) & ~1), loopEntry = exe.word((kLoopTable + tune) & ~1);
	const int start = ((tune & 1) ? startEntry & 0xff : startEntry >> 8) / 2;
	const int loop = (((tune & 1) ? loopEntry & 0xff : loopEntry >> 8) + 2) / 2;

	NoisePackerModule *module = new NoisePackerModule();
	if (!module->loadTune(loadPackedFile(name), start, loop)) {
		warning("Could not load tune %d from %s", tune, name.c_str());
		delete module;
		return false;
	}
	_stream = new NoisePackerStream(module, _mixer->getOutputRate());
	_mixer->playStream(Audio::Mixer::kMusicSoundType, &_handle, _stream);
	_tune = tune;
	return true;
}

void Music::fadeTo(int volume, bool atOnce) {
	Common::StackLock lock(_mixer->mutex());
	if (_stream && _mixer->isSoundHandleActive(_handle))
		_stream->fadeTo(volume, atOnce);
}

void Music::fadeIn(bool atOnce) {
	fadeTo(NoisePackerStream::kFullVolume, atOnce);
}

void Music::stop() {
	_mixer->stopHandle(_handle);
	_stream = nullptr;
	_tune = -1;
}

} // End of namespace Universe
