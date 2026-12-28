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

#include "base/plugins.h"
#include "common/config-manager.h"
#include "common/file.h"
#include "common/md5.h"
#include "common/str-array.h"
#include "common/translation.h"
#include "common/util.h"
#include "universe/detection.h"
#include "universe/detection_tables.h"

const DebugChannelDef UniverseMetaEngineDetection::debugFlagList[] = {
	{ Universe::kDebugScript, "Script", "Scene loading and routines that are not rewritten yet" },
	DEBUG_CHANNEL_END
};

UniverseMetaEngineDetection::UniverseMetaEngineDetection() : AdvancedMetaEngineDetection(
	Universe::gameDescriptions, Universe::universeGames) {
}

/** Every variant has all languages, so the player may still change it in the settings of the game */
DetectedGame UniverseMetaEngineDetection::toDetectedGame(const ADDetectedGame &adGame, ADDetectedGameExtraInfo *extraInfo) const {
	DetectedGame game = AdvancedMetaEngineDetection::toDetectedGame(adGame, extraInfo);
	for (const ADGameDescription *desc = Universe::gameDescriptions; desc->gameId; ++desc) {
		if (desc->language != adGame.desc->language)
			game.appendGUIOptions(Common::getGameGUIOptionsDescriptionLanguage(desc->language));
	}
	return game;
}

REGISTER_PLUGIN_STATIC(UNIVERSE_DETECTION, PLUGIN_TYPE_ENGINE_DETECTION, UniverseMetaEngineDetection);
