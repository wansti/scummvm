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

#ifndef LASTHALF_DETECTION_H
#define LASTHALF_DETECTION_H

#include "engines/advancedDetector.h"

namespace Lasthalf {

enum LasthalfGameFeatures {
	GF_NONE = 0
};

enum GameType {
	kGameTypeLasthalf = 0,
	//AI Game 2 ("The Last Half of Darkness II", Lasthalf2 dir, LASTHALF.EXE
	//AI compiled from PART2.BAS). Added with the game-2 detection entry so the
	//AI engine can branch on gd->gameType when game-2 wiring happens.
	kGameTypeLasthalf2 = 1
};

//AI Game-option flag for the "original behaviour" toggle
//AI (common/gui_options.h GUIO_GAMEOPTIONS1): when set, the engine
//AI replicates the original interpreters' behavior including known bugs
//AI and quirks; unset = the engine's fixed/convenience behavior. Enabled
//AI by default (metaengine.cpp optionsList defaultState, per user
//AI request). Backs LH2State::originalBehaviour (game 2 only so far,
//AI hence only the game-2 detection entry carries the flag).
#define GAMEOPTION_ORIGINAL_BEHAVIOUR GUIO_GAMEOPTIONS1

//AI Game-option flag for the "alternate dealer" toggle
//AI (common/gui_options.h GUIO_GAMEOPTIONS2): when set, the blackjack
//AI dealer is drawn from the unused female-dealer graphics DEALER.PIX
//AI (cropped in engine code to the dealer overlay rect) instead of the
//AI hooded figure. Default off (metaengine.cpp optionsList
//AI defaultState). Backs LH2State::alternateDealer (game 2 only,
//AI hence only the game-2 detection entry carries the flag).
#define GAMEOPTION_ALTERNATE_DEALER GUIO_GAMEOPTIONS2

struct LasthalfGameDescription {
	AD_GAME_DESCRIPTION_HELPERS(desc);

	ADGameDescription desc;
	GameType gameType;
};

} // End of namespace Lasthalf

#endif // LASTHALF_DETECTION_H
