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

#include "lasthalf/lasthalf.h"
#include "lasthalf/detection.h"

#include "base/plugins.h"
#include "common/translation.h"
#include "engines/advancedDetector.h"

namespace Lasthalf {

//AI Extra GUI options, rendered by the generic ExtraGuiOptionsWidget via
//AI MetaEngine::buildEngineOptionsWidget (no custom dialog needed; the
//AI base-class getExtraGuiOptions filters this list by each target's
//AI guioptions flag, so they only show for targets whose detection entry
//AI carries the respective GAMEOPTION_* flag — game 2 so far). The
//AI "original behaviour" toggle backs LH2State::originalBehaviour:
//AI checked (DEFAULT, per user request) = replicate the original
//AI interpreters including known bugs and quirks the engine otherwise
//AI fixes or works around; unchecked = the engine's fixed/convenience
//AI behavior. The "alternate dealer" toggle backs
//AI LH2State::alternateDealer: checked = draw the blackjack dealer from
//AI the unused female-dealer graphics DEALER.PIX (cropped in engine
//AI code); unchecked (DEFAULT) = the original hooded figure.
static const ADExtraGuiOptionsMap optionsList[] = {
	{
		GAMEOPTION_ORIGINAL_BEHAVIOUR,
		{
			_s("Original behaviour (keep original bugs)"),
			_s("Replicate the original game exactly, including known bugs that were left in the game. Disabling this option fixes some of these bugs."),
			"original_behaviour",
			true,
			0,
			0
		}
	},
	{
		GAMEOPTION_ALTERNATE_DEALER,
		{
			_s("Alternate dealer (unused sprite)"),
			_s("Replace the blackjack dealer with an alternate character that was left unused in the original data files."),
			"alternate_dealer",
			false,
			0,
			0
		}
	},
	AD_EXTRA_GUI_OPTIONS_TERMINATOR
};

class LasthalfMetaEngine : public AdvancedMetaEngine<LasthalfGameDescription> {
public:
	const char *getName() const override {
		return "lasthalf";
	}

	//AI Hand the options list to the generic options dialog (see the
	//AI optionsList comment above).
	const ADExtraGuiOptionsMap *getAdvancedExtraGuiOptions() const override {
		return optionsList;
	}

	Common::Error createInstance(OSystem *syst, Engine **engine, const LasthalfGameDescription *gd) const override;

	bool hasFeature(MetaEngineFeature f) const override;
};

Common::Error LasthalfMetaEngine::createInstance(OSystem *syst, Engine **engine, const LasthalfGameDescription *gd) const {
	*engine = new LasthalfEngine(syst, gd);
	return Common::kNoError;
}

bool LasthalfMetaEngine::hasFeature(MetaEngineFeature f) const {
	return
		(f == kSupportsListSaves) ||
		(f == kSupportsLoadingDuringStartup) ||
		(f == kSupportsDeleteSave) ||
		(f == kSimpleSavesNames) ||
		(f == kSavesUseExtendedFormat) ||
		(f == kSavesSupportMetaInfo) ||
		(f == kSavesSupportThumbnail) ||
		(f == kSavesSupportCreationDate) ||
		(f == kSavesSupportPlayTime);
}

} // End of namespace Lasthalf

#if PLUGIN_ENABLED_DYNAMIC(LASTHALF)
	REGISTER_PLUGIN_DYNAMIC(LASTHALF, PLUGIN_TYPE_ENGINE, Lasthalf::LasthalfMetaEngine);
#else
	REGISTER_PLUGIN_STATIC(LASTHALF, PLUGIN_TYPE_ENGINE, Lasthalf::LasthalfMetaEngine);
#endif
