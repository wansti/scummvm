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
#include "engines/advancedDetector.h"

#include "lasthalf/detection.h"
#include "lasthalf/lasthalf.h"

namespace Lasthalf {

static const PlainGameDescriptor lasthalfGames[] = {
	{"lasthalf1", "The Last Half of Darkness"},
	{"lasthalf1ega", "The Last Half of Darkness"},
	//AI Game 2: official roman-numeral naming confirmed by ENDP2.EXE's
	//AI "The Last Half of Darkness III ... Coming Soon!" string; MANUAL.DOC
	//AI describes the series as Part 1/2/3.
	{"lasthalf2", "The Last Half of Darkness II"},
	{nullptr, nullptr}
};

// Engine currently supports the EGA and "VGA" version
// (which still renders in EGA despite the name. The "true"
// VGA version is currently unsupported.
// The only difference between the versions is the title screen
// and the fact that the game screen borders are missing, two rooms
// deviate slightly.
static const LasthalfGameDescription gameDescriptions[] = {
	// VGA ("EGA+") release
	{
		{
			"lasthalf1",
			"VGA",
			AD_ENTRY3s("title.pix", "ea313bf45ed5831aee452bdbc8124553", 18630,
			           "room000.pix", "c9bc6e3bc7ab1a0eae7c05e11203f160", 30007,
			           "room002.pix", "e5b86048d74042179cf1312efb66daa5", 30007),
			Common::EN_ANY,
			Common::kPlatformDOS,
			ADGF_NO_FLAGS,
			GUIO0()
		},
		kGameTypeLasthalf
	},
	// EGA release
	{
		{
			"lasthalf1ega",
			"EGA",
			AD_ENTRY3s("title.pix", "7885a6b336863c6267b96bfae8305009", 14846,
			           "room000.pix", "15ea0bd289a8405c15d73bc215f11ef6", 25644,
			           "room002.pix", "e4dabfa8566fa91312ec7263d507177a", 25208),
			Common::EN_ANY,
			Common::kPlatformDOS,
			ADGF_NO_FLAGS,
			GUIO0()
		},
		kGameTypeLasthalf
	},
	//AI Game 2 ("The Last Half of Darkness II"). MD5s are whole-file
	//AI (_md5Bytes = 0), computed from the lasthalf2 data dir. Note: TITLE.PIX
	//AI is byte-identical to game 1 EGA's title.pix (shared logo) — harmless
	//AI here because detection ANDs all three files and game 1 dirs lack
	//AI ROM000.PIX/ROM002.PIX (different filenames from room000.pix).
	//AI Filename matching in the detector is case-insensitive (FileMap uses
	//AI Path::IgnoreCase_Hash), so the uppercase DOS names match any case.
	{
		{
			"lasthalf2",
			"",
			AD_ENTRY3s("TITLE.PIX", "7885a6b336863c6267b96bfae8305009", 14846,
			           "ROM000.PIX", "93366c679f319d8aa0b01757b3f742f4", 25788,
			           "ROM002.PIX", "b8b9c35fa6f403c8fd7a93442cc557d3", 24626),
			Common::EN_ANY,
			Common::kPlatformDOS,
			ADGF_NO_FLAGS,
			//AI Game 2 only: carries the "original behaviour" and
			//AI "alternate dealer" game-option flags
			//AI (LH2State::originalBehaviour / alternateDealer; game 1
			//AI has no such variables yet, its entries stay GUIO0()).
			GUIO2(GAMEOPTION_ORIGINAL_BEHAVIOUR, GAMEOPTION_ALTERNATE_DEALER)
		},
		kGameTypeLasthalf2
	},
	{ AD_TABLE_END_MARKER, kGameTypeLasthalf }
};

class LasthalfMetaEngineDetection : public AdvancedMetaEngineDetection<LasthalfGameDescription> {
public:
	LasthalfMetaEngineDetection() : AdvancedMetaEngineDetection(gameDescriptions, lasthalfGames) {
		// Hash whole files instead of the default first 5000 bytes
		_md5Bytes = 0;
	}

	const char *getName() const override {
		return "lasthalf";
	}

	const char *getEngineName() const override {
		return "Last Half of Darkness";
	}

	const char *getOriginalCopyright() const override {
		//AI Generalized to cover both games: game 1's title screen says
		//AI "Copyrighted 1990", game 2's says "(C) Copyrighted 1992"
		//AI (DS:0x1d32, title screen line 2).
		return "The Last Half of Darkness (C) 1990-1992 SoftLab Software Laboratories";
	}
};

} // End of namespace Lasthalf

REGISTER_PLUGIN_STATIC(LASTHALF_DETECTION, PLUGIN_TYPE_ENGINE_DETECTION, Lasthalf::LasthalfMetaEngineDetection);
