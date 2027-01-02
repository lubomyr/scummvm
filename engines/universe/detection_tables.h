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

namespace Universe {

const PlainGameDescriptor universeGames[] = {
	{ "universe", "Universe" },
	{ 0, 0 }
};

// The files contain the texts in all languages
#define UNIVERSE_AMIGA(language) \
	{ \
		"universe", \
		nullptr, \
		AD_ENTRY2s("CODE.PRG", "922202f16364de163dd76c8ec915517d", 36411, \
		           "PART1.DAT", "9b5258b686fc4171b4da3afec82a000d", 261671), \
		language, \
		Common::kPlatformAmiga, \
		ADGF_UNSTABLE, \
		GUIO1(GUIO_NONE) \
	}

#define UNIVERSE_CD32(language) \
	{ \
		"universe", \
		"CD32", \
		AD_ENTRY2s("CODE.PRG", "e61b09ff0b50e82b2954ec1b3e5111fe", 37841, \
		           "PART1.DAT", "8ef11d32883fd4d4f8d5c351afe2fc17", 261659), \
		language, \
		Common::kPlatformAmiga, \
		ADGF_UNSTABLE | ADGF_CD, \
		GUIO1(GUIO_NONE) \
	}

#define UNIVERSE_DOS(language) \
	{ \
		"universe", \
		nullptr, \
		AD_ENTRY2s("UNIVERSE.EPF", "375e5f8cac08bd4049ff62213b08375a", 6116457, \
		           "UNIVERSE.EXE", "e21fbe745f407b44a9e184f3c180a53d", 94488), \
		language, \
		Common::kPlatformDOS, \
		ADGF_UNSTABLE, \
		GUIO1(GUIO_NONE) \
	}

const ADGameDescription gameDescriptions[] = {
	UNIVERSE_AMIGA(Common::EN_ANY),
	UNIVERSE_AMIGA(Common::FR_FRA),
	UNIVERSE_AMIGA(Common::DE_DEU),
	UNIVERSE_AMIGA(Common::IT_ITA),
	UNIVERSE_CD32(Common::EN_ANY),
	UNIVERSE_CD32(Common::FR_FRA),
	UNIVERSE_CD32(Common::DE_DEU),
	UNIVERSE_CD32(Common::IT_ITA),
	UNIVERSE_DOS(Common::EN_ANY),
	UNIVERSE_DOS(Common::FR_FRA),
	UNIVERSE_DOS(Common::DE_DEU),
	UNIVERSE_DOS(Common::IT_ITA),

	AD_TABLE_END_MARKER
};

#undef UNIVERSE_AMIGA
#undef UNIVERSE_CD32
#undef UNIVERSE_DOS

} // End of namespace Universe
