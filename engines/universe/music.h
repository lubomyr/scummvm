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
#include "common/serializer.h"
#include "common/str.h"
#include "universe/resource.h"

namespace Universe {

class FadingStream;

/** Plays the NoisePacker modules of the game, which may hold several tunes, or the tracks of the CD32 version instead */
class Music {
private:
	Audio::Mixer *_mixer;
	Audio::SoundHandle _handle;
	FadingStream *_stream;	// Belongs to the mixer, and only exists while the handle is active
	bool _fromCD;
	int _tune;		// Of the floppy version
	int _cdTune;	// Of the CD32 version
	Common::String _fileName;

	void fadeTo(int volume, bool atOnce);
	bool start(const Executable &exe, int sceneNum, int tune, int cdTune);
	bool startTrack(int cdTune, uint loops);
	void startStream(Audio::AudioStream *stream, Audio::AudioStream *next);
	bool playFile(const Executable &exe, const Common::String &name, int tune);

public:
	Music(Audio::Mixer *mixer) : _mixer(mixer), _stream(nullptr), _fromCD(false), _tune(-1), _cdTune(-1) {}
	~Music() { stop(); }

	/** A tune starts silently and gets louder */
	bool play(const Executable &exe, int sceneNum, int tune);
	/** The tune of a scene, or another one that was chosen for it if not 0 */
	bool playScene(const Executable &exe, int sceneNum, int tune);
	bool playStory(const Executable &exe, bool book);
	/** The tune goes on, but gets quieter until nothing can be heard */
	void fadeOut() { fadeTo(0, false); }
	/** Get louder again, or have the full volume at once */
	void fadeIn(bool atOnce = false);
	void stop();
	/** Play the tracks of the CD32 version, which have to be in the extra path or next to the files of the game */
	void setFromCD(bool fromCD) { _fromCD = fromCD; }
	bool isFromCD() const { return _fromCD; }
	int current() const { return _tune; }
	void sync(Common::Serializer &s, const Executable &exe, int sceneNum);
};

} // End of namespace Universe

#endif
