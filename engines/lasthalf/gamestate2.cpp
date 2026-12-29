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

#include "lasthalf/gamestate2.h"

#include "common/util.h"
#include "common/serializer.h"

namespace Lasthalf {

//AI Pointer-to-member table over all game-2 variables, used by reset() and
//AI saveLoad() - same mechanism as game 1's gamestate.cpp. Entries for the
//AI fields hoisted to the GameState base (currentRoom/cursorX/cursorY)
//AI downcast the member pointer explicitly.
static int32 GameState2::*const kGame2VarPtrs[] = {
	static_cast<int32 GameState2::*>(&GameState::currentRoom),	//AI hoisted to the GameState base
	static_cast<int32 GameState2::*>(&GameState::cursorX),	//AI hoisted to the GameState base
	static_cast<int32 GameState2::*>(&GameState::cursorY),	//AI hoisted to the GameState base
	&GameState2::backgroundGroup,
	&GameState2::door90,
	&GameState2::door90b,
	&GameState2::door92Left,
	&GameState2::door92Right,
	&GameState2::door94Fridge,
	&GameState2::beggarDoor,
	&GameState2::girlState,
	&GameState2::girlPresent,
	&GameState2::room3Wall,
	&GameState2::ring,
	&GameState2::dogHead,
	&GameState2::dogEventStage,
	&GameState2::axeFellow,
	&GameState2::book,
	&GameState2::keyColor,
	&GameState2::boltCutters,
	&GameState2::torch,
	&GameState2::stake,
	&GameState2::flute,
	&GameState2::rum,
	&GameState2::coconut,
	&GameState2::map,
	&GameState2::v1954,
	&GameState2::coffin,
	&GameState2::sacrificeStand,
	&GameState2::room0Effect,
	&GameState2::passageFlag,
	&GameState2::group6Flag,
	&GameState2::room54DescSkip,
	&GameState2::trapEvent,
};

void GameState2::reset() {
	for (int i = 0; i < ARRAYSIZE(kGame2VarPtrs); i++)
		this->*kGame2VarPtrs[i] = 0;
}

//AI Savegame serialization
void GameState2::saveLoad(Common::Serializer &ser) {
	for (int i = 0; i < ARRAYSIZE(kGame2VarPtrs); i++)
		ser.syncAsSint32LE(this->*kGame2VarPtrs[i]);
}

} // End of namespace Lasthalf
