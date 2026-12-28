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

#ifndef UNIVERSE_MUSIC_H
#define UNIVERSE_MUSIC_H

#include "audio/mixer.h"
#include "common/str.h"
#include "universe/resource.h"

namespace Universe {

class NoisePackerStream;

/** Plays the NoisePacker modules of the game. A module may hold several tunes */
class Music {
private:
	Audio::Mixer *_mixer;
	Audio::SoundHandle _handle;
	NoisePackerStream *_stream;	// Belongs to the mixer, and only exists while the handle is active
	int _tune;
	Common::String _fileName;

	void fadeTo(int volume, bool atOnce);

public:
	Music(Audio::Mixer *mixer) : _mixer(mixer), _stream(nullptr), _tune(-1) {}
	~Music() { stop(); }

	/** A tune starts silently and gets louder */
	bool play(const Executable &exe, int sceneNum, int tune);
	bool playFile(const Executable &exe, const Common::String &name, int tune);
	/** The tune goes on, but gets quieter until nothing can be heard */
	void fadeOut() { fadeTo(0, false); }
	/** Get louder again, or have the full volume at once */
	void fadeIn(bool atOnce = false);
	void stop();
	int current() const { return _tune; }
	const Common::String &fileName() const { return _fileName; }
};

} // End of namespace Universe

#endif
