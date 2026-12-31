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

#include "lasthalf/blackjack.h"

#include "lasthalf/graphics.h"

namespace Lasthalf {

//AI Message strings, byte-exact from BJ.EXE's DGROUP (descriptor
//AI lengths verified against the live DS dump; trailing spaces are
//AI original). DS addresses cited per string.
static const char kMsgTitle[] = "Blackjack Table";              //AI DS:0x1A66
static const char kMsgYouHave[] = "You have ";                  //AI DS:0x1B9E
static const char kMsgDollarsLeft[] = " dollars left.     ";    //AI DS:0x1BAC (5 trailing spaces)
static const char kMsgEnterBet[] = "ENTER YOUR BET:                        "; //AI DS:0x1BC4 (24 trailing spaces)
static const char kMsgRepromptClear[] = "      ";               //AI DS:0x1BF4
static const char kMsgDontHave[] = "YOU DON'T HAVE";            //AI DS:0x1B3E/0x1BFE
static const char kMsgAnyMoney[] = "ANY MONEY!";                //AI DS:0x1B50
static const char kMsgEnough[] = "ENOUGH!";                     //AI DS:0x1C10
static const char kMsgHouseBroke[] = "HOUSE IS BROKE!";         //AI DS:0x1B76
static const char kMsgPlayerGets[] = " PLAYER GETS";            //AI DS:0x1D66/0x1DA6/0x215E
static const char kMsgBlackjack[] = " BLACKJACK!";             //AI DS:0x1D76/0x1DB6
static const char kMsgPlayerBustsDeal[] = " PLAYER BUSTS!";     //AI DS:0x1D90/0x1DCA
static const char kMsgInsuranceQuery[] = "INSURANCE? [Y/N]";    //AI DS:0x1DE0
static const char kMsgPrompt1[] = " [H]it, [S]tand or";         //AI DS:0x1E14 (and identical second descriptor DS:0x1E36)
static const char kMsgPrompt2[] = "S[P]lit?";                   //AI DS:0x1E2A (original typo: "orS[P]lit?")
static const char kMsgPromptDouble[] = "[D]ouble?";             //AI DS:0x1E4C — found in the re-synced desync region lm 0x207a-0x20cf
static const char kMsgPromptSplit[] = " [H]it or [S]tand?";     //AI DS:0x1F7C — plain variant, also used post-split
static const char kMsgCharlie[] = "5 CARD CHARLIE!";            //AI DS:0x1F5A
static const char kMsgYouWin[] = "  YOU WIN!";                  //AI DS:0x1F6E
static const char kMsgPlayerBusts[] = " PLAYER BUSTS";          //AI DS:0x210C (showdown variant, no '!')
static const char kMsgDealerBusts[] = " DEALER BUSTS";          //AI DS:0x211E
static const char kMsgPush[] = "     PUSH";                     //AI DS:0x2130
static const char kMsgDealerGets[] = " DEALER GETS";            //AI DS:0x213E
static const char kMsgDealerBlackjack[] = "  BLACKJACK";        //AI DS:0x214E/0x216E
static const char kMsgPlayerWins[] = " PLAYER WINS";            //AI DS:0x217E
static const char kMsgDealerWins[] = " DEALER WINS";            //AI DS:0x218E
static const char kMsgYoureOut[] = "   YOU'RE OUT!";            //AI DS:0x21A2
static const char kMsgNewDeck[] = "   NEW DECK!";               //AI DS:0x21C8
static const char kMsgPairsOnly[] = "PAIRS ONLY!";              //AI DS:0x21DC
static const char kMsgCantCover[] = "YOU CAN'T";                //AI DS:0x21F0
static const char kMsgCoverThat[] = "COVER THAT!";              //AI DS:0x21FE
static const char kMsgCantCover2[] = "YOU CAN'T COVER";         //AI DS:0x228A
static const char kMsgThat2[] = "    THAT!";                    //AI DS:0x229E
static const char kMsgSplitFirst1[] = "SPLIT ON FIRST";         //AI DS:0x223C
static const char kMsgSplitFirst2[] = "  DEAL ONLY!";           //AI DS:0x224E
static const char kMsgDouble1[] = "YOU CAN DOUBLE";             //AI DS:0x2262
static const char kMsgDouble2[] = "1ST DEAL ONLY!";             //AI DS:0x2274
static const char kMsgBetGoesUp[] = "BET GOES UP";              //AI DS:0x22B0
static const char kMsgTo[] = "TO ";                             //AI DS:0x22CA
static const char kMsgDrs[] = " DRS!";                          //AI DS:0x22C0 (original abbreviation)
static const char kMsgInsuranceBetIs[] = "INSURANCE BET IS";     //AI DS:0x22D6
static const char kMsgDollars[] = " DOLLAR(S).";                //AI DS:0x22EE/0x231C
static const char kMsgInsuranceBlackjack[] = "BLACKJACK!";       //AI DS:0x2302
static const char kMsgYouWinSpace[] = "YOU WIN ";               //AI DS:0x2310
static const char kMsgInsurance[] = "INSURANCE";                //AI DS:0x232E
static const char kMsgLossed[] = "LOSSED!";                     //AI DS:0x233C (original typo)
static const char kMsgAreYouSure[] = "ARE YOU SURE?";           //AI DS:0x234C
static const char kMsgRoom[] = "Room";                          //AI DS:0x1B28 (printed before chain-backs)
static const char kMsgSplit1Gets[] = " SPLIT 1 GETS";           //AI DS:0x2004
static const char kMsgSplit1Blackjack[] = "  BLACKJACK!";       //AI DS:0x2016/0x209C
static const char kMsgSplit1Loses[] = "SPLIT 1 LOSES!";         //AI DS:0x202A/0x20AC
static const char kMsgSplit1Wins[] = "SPLIT 1 WINS!";           //AI DS:0x2040/0x2064/0x20BE/0x20E2
static const char kMsgSplit1Busts[] = "SPLIT 1 BUSTS";          //AI DS:0x2052
static const char kMsgSplit1Busts2[] = "SPLIT 2 BUSTS!";        //AI DS:0x20D0
static const char kMsgSplit1Pushes[] = "SPLIT 1 PUSHES!";       //AI DS:0x2076/0x20F4
static const char kMsgSplit2Gets[] = " SPLIT 2 GETS";           //AI DS:0x208A

//AI Session/const values from DGROUP (MBF-decoded):
static const int kHouseBankroll2 = 10000; //AI DS:0x19B0, chain string "2"
static const int kHouseBankroll3 = 20000; //AI DS:0x19BA, chain string "3"
static const int kHouseBankroll4 = 30000; //AI DS:0x19C4, chain string "4"
static const int kHouseBankroll5 = 40000; //AI DS:0x19CE, chain string "5"
static const int kFirstVisitMoney = 30;   //AI DS:0x1A38, first-visit init lm 0x13b-0x177
static const int kWinThreshold = 59;      //AI DS:0x1B20, session win at money > 59 (lm 0x4cb)
static const int kRoomNumber = 52;        //AI DS:0x1B24, room set before every chain-back
static const int kDealerStand = 17;       //AI DS:0x19DA, dealer stands at >= 17 (lm 0x24b8-0x2544)
static const int kBlackjack = 21;         //AI DS:0x1D26
static const int kNewDeckAt = 40;         //AI DS:0x1AE2, deck counter threshold (lm 0x2bd8)
static const int kMaxRankCount = 4;       //AI per-rank counter limit, redraw jumps lm 0x0f58-0x1170
static const int kSlotDealerHole = 100;   //AI DS:0x1FD0, hole-card slot marker (lm 0x2452)

void BlackjackGame::enterSession(int houseCode) {
	//AI Entry sequence lm 0x40-0x72e. The turnCounter <= 0 gate
	//AI (lm 0x40-0x4b, immediate RT3E_1 exit) is an engine-side
	//AI concern and not modeled here.
	//AI Wire-in boundary sync: load the shared DGROUP COMMON vars from
	//AI _gs (the original's CHAIN passes them through; money DS:0x18de,
	//AI ring DS:0x18d6, visited DS:0x18da, the first-visit gate reading
	//AI the book var DS:0x18aa == 6 = magic dollar page open) and re-sync
	//AI the RND seed — the constructor-time copy is stale at entry.
	_playerMoney = _gs.money;
	_ring = _gs.ring;
	_visited = (_gs.bjVisited != 0);
	_firstVisit = (_gs.book == 6);
	_rndSeed = _gs.rndSeed;

	_lastResult = kResultNone;
	_holeRevealed = false;
	_splitActive = false;
	_doubled = false;
	_insuranceTaken = false;
	_insuranceFlag = 0;
	_insuranceBet = 0;
	_bet = 0;
	_playerCount = _dealerCount = _splitCount = 0;
	_playerValue = _dealerValue = _splitValue = 0;
	_playerAces = _dealerAces = _splitAces = 0;

	//AI House bankroll from the chain string DS:0x1980 (lm 0x51-0xcf).
	//AI No matching code leaves the bankroll unchanged (original
	//AI falls through all four compares).
	switch (houseCode) {
	case 2: _houseBankroll = kHouseBankroll2; break;
	case 3: _houseBankroll = kHouseBankroll3; break;
	case 4: _houseBankroll = kHouseBankroll4; break;
	case 5: _houseBankroll = kHouseBankroll5; break;
	default: break;
	}

	//AI First-visit init (lm 0x13b-0x177): only when the shared book
	//AI var DS:0x18aa == 6 (magic dollar page open) and the visited flag
	//AI DS:0x18da == 0; sets money to 30, visited := 1 and the book var
	//AI := 3 (lm 0x171-0x177) — the dollar page is cashed at the table
	//AI and the book drops to the pending draw of the normal open page
	//AI (original quirk, replicated; the engine's slot machine promotes
	//AI book 3->4 on the next inventory draw). Runs only on fresh entry,
	//AI not on the post-hand re-entry (which jumps to lm 0x297, after
	//AI this). The writes go through to _gs immediately like the
	//AI original's DGROUP writes.
	if (_firstVisit && !_visited) {
		_playerMoney = kFirstVisitMoney;
		_visited = true;
		_firstVisit = false;
		_gs.bjVisited = 1;
		_gs.book = 3;
	}

	//AI Entry checks in original order: session win (lm 0x4cb),
	//AI no money (lm 0x5d1), house broke (lm 0x68a).
	if (_playerMoney > kWinThreshold) {
		//AI lm 0x4d9: ring := 1; LASTHALF promotes 1->2 on
		//AI chain-return — that promotion is the actual reward.
		_ring = 1;
		setMessage(kMsgRoom);
		chainBack(kResultSessionWon);
		return;
	}
	if (_playerMoney == 0) {
		_message = kMsgDontHave;
		_message += ' ';
		_message += kMsgAnyMoney;
		chainBack(kResultNoMoney);
		return;
	}
	if (_ring == 2) {
		setMessage(kMsgHouseBroke);
		chainBack(kResultHouseBroke);
		return;
	}

	//AI Bet prompt (lm 0x72e): "You have " + money + " dollars left.     "
	//AI then "ENTER YOUR BET:                        " (lm 0x761).
	_phase = kPhaseBet;
	_message = kMsgYouHave;
	_message += Common::String::format("%d", _playerMoney);
	_message += kMsgDollarsLeft;
	_lastResult = kResultNone;
}

void BlackjackGame::submitBet(int dollars) {
	if (_phase != kPhaseBet)
		return;

	//AI lm 0x796: bet < 1 (const DS:0x19D2 = 1) -> re-prompt.
	if (dollars < 1) {
		_lastResult = kResultBetRejected;
		setMessage(kMsgRepromptClear);
		return;
	}
	//AI lm 0x7f8: bet > money -> "YOU DON'T HAVE" / "ENOUGH!",
	//AI delay, then back to the entry checks (jmp 0x5a0).
	if (dollars > _playerMoney) {
		_lastResult = kResultBetRejected;
		_message = kMsgDontHave;
		_message += ' ';
		_message += kMsgEnough;
		return;
	}

	_bet = dollars;
	_lastResult = kResultNone;
	dealInitial();
}

void BlackjackGame::dealInitial() {
	//AI Initial deal through the shared draw block, one card per
	//AI pass of the deal loop (head lm 0x885): player slot 1,
	//AI dealer slot 2 (upcard), player slot 3, dealer slot 4 (hole,
	//AI face down). Slot ownership per the value-accumulation
	//AI guards (lm 0x1715 player slots {1,3,5,6,7,8}, lm 0x177f
	//AI dealer slots {2,4}).
	_playerCount = _dealerCount = _splitCount = 0;
	_playerValue = _dealerValue = _splitValue = 0;
	_playerAces = _dealerAces = _splitAces = 0;
	_holeRevealed = false;
	_splitActive = false;
	_doubled = false;
	_insuranceFlag = 0;

	addCard(_playerCards, _playerCount, 1, true, _playerValue, _playerAces);
	addCard(_dealerCards, _dealerCount, 2, true, _dealerValue, _dealerAces);
	//AI lm 0x11dc-0x120c: dealer upcard ace (slot 2, card value 11)
	//AI sets the insurance flag DS:0x1D0E := 1.
	if (_dealerCards[0].value == 11)
		_insuranceFlag = 1;
	addCard(_playerCards, _playerCount, 3, true, _playerValue, _playerAces);
	addCard(_dealerCards, _dealerCount, 4, false, _dealerValue, _dealerAces);

	//AI Player 21 on the deal is checked before the insurance query
	//AI (code order: deal-blackjack section lm 0x1ba9 precedes the
	//AI insurance prompt lm 0x1eb1). //AI TODO: the deal-blackjack
	//AI payout at lm 0x1ba9 is not fully decoded; the showdown pays
	//AI 1:1 (lm 0x2a47) and no 3:2 constant exists in DGROUP, so
	//AI 1:1 is assumed here.
	if (_playerValue == kBlackjack) {
		_holeRevealed = true;
		if (_dealerValue == kBlackjack) {
			//AI 21 vs 21: the showdown's push check (dealer ==
			//AI player) precedes the blackjack checks (lm 0x2994-0x2acc).
			setMessage(kMsgPush);
			_lastResult = kResultPush;
		} else {
			_playerMoney += _bet;
			_message = kMsgPlayerGets;
			_message += kMsgBlackjack;
			_lastResult = kResultPlayerBlackjack;
		}
		_phase = kPhaseSettle;
		postHand();
		return;
	}

	if (_insuranceFlag == 1) {
		//AI lm 0x1e6f checks flag == 1, lm 0x1eb1 prints
		//AI "INSURANCE? [Y/N]" and lm 0x1ec6 reads the answer.
		_phase = kPhaseInsurance;
		setMessage(kMsgInsuranceQuery);
		return;
	}

	_phase = kPhasePlayer;
	updatePrompt();
}

void BlackjackGame::updatePrompt(bool append) {
	//AI Prompt variant selection, decoded from the player-action loop
	//AI head lm 0x1fa6 and the guard block lm 0x2025-0x2079 (the
	//AI latter was invisible to the disassembler until the 4-byte RT
	//AI call desync at lm 0x2060-0x206a was re-synced by hand):
	//AI - loop head lm 0x1fa6: if deal counter [0x1C7A]==4 (initial
	//AI   deal complete = first decision) and the card label strings
	//AI   [0x1CAE]==[0x1CB2] (pair — label equality is rank equality,
	//AI   labels are built per rank at lm 0x114e-0x11d9), print
	//AI   " [H]it, [S]tand or"+"S[P]lit?" (lm 0x1fcd-0x2022).
	//AI   //AI TODO: which two cards the label vars hold at that
	//AI   point is not fully traced; the class compares the player's
	//AI   two ranks, the semantically correct pair check.
	//AI - otherwise the guard at lm 0x2025: [0x1C7A]==4 and
	//AI   playerValue ([0x1D12]) == 10 or == 11, and the money cover
	//AI   chain lm 0x2053-0x206a (bet doubled via fn 171 = x2, then
	//AI   fn 0x71/0x7f/0xa5 — interpreted as push FAC, money+1,
	//AI   pop-compare, i.e. money+1 > 2*bet; inference, marked) —
	//AI   prints " [H]it, [S]tand or"+"[D]ouble?" (lm 0x207a-0x20cf)
	//AI   and jumps to the common input tail lm 0x21aa.
	//AI - else (jmp 0x20d2, only partially traced): the plain
	//AI   " [H]it or [S]tand?" variant (DS:0x1F7C, printed lm 0x21a1).
	//AI   //AI TODO: else-path assignment inferred.
	Common::String prompt;
	const bool firstDecision = (_playerCount == 2) && !_splitActive && !_doubled;
	if (_phase == kPhasePlayerSplit || !firstDecision) {
		prompt = kMsgPromptSplit;
	} else if (_playerCards[0].rank == _playerCards[1].rank) {
		prompt = kMsgPrompt1;
		prompt += kMsgPrompt2;
	} else if ((_playerValue == 10 || _playerValue == 11) && _playerMoney >= 2 * _bet) {
		prompt = kMsgPrompt1;
		prompt += kMsgPromptDouble;
	} else {
		prompt = kMsgPromptSplit;
	}
	if (append) {
		_message += ' ';
		_message += prompt;
	} else {
		_message = prompt;
	}
}

void BlackjackGame::answerInsurance(bool yes) {
	if (_phase != kPhaseInsurance)
		return;

	if (yes) {
		//AI lm 0x3243-0x3246: insurance bet := bet * 0.5 (RT3F_143
		//AI with DS:0x2026 = 0.5), stored at DS:0x22EA; printed as
		//AI "INSURANCE BET IS" + n + " DOLLAR(S)." (lm 0x3228/0x3255).
		//AI Since bet <= money was validated, bet/2 is always
		//AI coverable; the "YOU CAN'T COVER" checks (lm 0x2e2e /
		//AI 0x3114) belong to split/double (//AI TODO: exact
		//AI assignment of the two cover-check sites unverified).
		_insuranceBet = _bet / 2;
		_insuranceTaken = true;
		_message = kMsgInsuranceBetIs;
		_message += Common::String::format(" %d", _insuranceBet);
		_message += kMsgDollars;
	} else {
		_insuranceTaken = false;
		_message = "";
	}
	_phase = kPhasePlayer;
	//AI The original prints the prompt variant after the insurance
	//AI info line (common input tail lm 0x21aa -> input lm 0x2208).
	updatePrompt(_insuranceTaken);
}

void BlackjackGame::playerAction(char action) {
	if (_phase != kPhasePlayer && _phase != kPhasePlayerSplit)
		return;

	const bool firstDecision = (_phase == kPhasePlayer) && (_playerCount == 2) && !_splitActive && !_doubled;

	switch (action) {
	case 'H':
	case 'h': {
		//AI Hit: draw to the current hand at the next free player
		//AI slot (hits use slots 5..8 per the slot model).
		const int slot = 3 + _playerCount; //AI slots 5,6,7,8 for hits
		if (_phase == kPhasePlayerSplit) {
			addCard(_splitCards, _splitCount, slot, true, _splitValue, _splitAces);
			if (_splitValue > kBlackjack) {
				_message = kMsgSplit1Busts;
				_lastResult = kResultPlayerBust;
				_phase = kPhaseSettle;
				settleSplit();
				postHand();
				return;
			}
			//AI 5-card charlie check applies to the hand being played
			//AI (lm 0x213e-0x2156); charlie on the split hand is
			//AI not yet decoded (//AI TODO).
			if (_splitCount >= 5) {
				_splitValue += 0; //AI placeholder, see TODO above
			}
			updatePrompt();
			return;
		}
		addCard(_playerCards, _playerCount, slot, true, _playerValue, _playerAces);
		if (_playerValue > kBlackjack) {
			//AI Player busts immediately (lm 0x1d90 region prints
			//AI " PLAYER BUSTS!" during play; showdown variant at
			//AI lm 0x2994 settles money -= bet).
			_playerMoney -= _bet;
			_message = kMsgPlayerBustsDeal;
			_lastResult = kResultPlayerBust;
			_phase = kPhaseSettle;
			postHand();
			return;
		}
		if (_playerCount >= 5) {
			//AI 5-card charlie (lm 0x213e/0x2156): "5 CARD CHARLIE!"
			//AI + "  YOU WIN!", money += bet (lm 0x215c-0x2167).
			_playerMoney += _bet;
			_message = kMsgCharlie;
			_message += ' ';
			_message += kMsgYouWin;
			_lastResult = kResultCharlie;
			_phase = kPhaseSettle;
			postHand();
			return;
		}
		updatePrompt();
		return;
	}
	case 'S':
	case 's':
		//AI Stand: hand ends, dealer plays.
		if (_phase == kPhasePlayerSplit) {
			//AI Split hand stands -> settle both split hands.
			_phase = kPhaseSettle;
			settleSplit();
			postHand();
			return;
		}
		_phase = kPhaseDealer;
		playDealer();
		return;
	case 'P':
	case 'p': {
		//AI Split (lm 0x2db0-0x2fec): pairs only, first deal only.
		if (_phase != kPhasePlayer || _splitActive || _playerCount != 2) {
			_message = kMsgSplitFirst1;
			_message += ' ';
			_message += kMsgSplitFirst2;
			return;
		}
		if (_playerCards[0].rank != _playerCards[1].rank) {
			setMessage(kMsgPairsOnly);
			return;
		}
		//AI Cover check (lm 0x2e2e): the second hand needs another
		//AI bet's worth of money.
		if (_playerMoney < _bet) {
			_message = kMsgCantCover;
			_message += ' ';
			_message += kMsgCoverThat;
			return;
		}
		//AI Split path doubles the bet variable upfront (fn 171 =
		//AI x2, lm 0x2ebb-0x2ec4); each hand then settles on
		//AI bet * 0.5 (RT3F_143, DS:0x2026) — i.e. the original
		//AI per-hand bet. //AI TODO: exact split flow order (when
		//AI the second hand's first card is drawn, "PLAY HAND
		//AI WITH 'X'" lm 0x2e9a-0x2eb8 semantics) not fully decoded.
		_bet *= 2;
		_splitActive = true;
		//AI Move the second card to the split hand and draw a
		//AI replacement for each hand (standard split; original
		//AI draw order not yet verified).
		_splitCards[0] = _playerCards[1];
		_splitCount = 1;
		_playerCount = 1;
		_splitValue = _splitCards[0].value;
		_splitAces = (_splitCards[0].value == 11) ? 1 : 0;
		_playerValue = _playerCards[0].value;
		_playerAces = (_playerCards[0].value == 11) ? 1 : 0;
		addCard(_playerCards, _playerCount, 5, true, _playerValue, _playerAces);
		addCard(_splitCards, _splitCount, 6, true, _splitValue, _splitAces);
		_phase = kPhasePlayer;
		updatePrompt();
		return;
	}
	case 'D':
	case 'd': {
		//AI Double down (lm 0x307e-0x3213): first deal only
		//AI ("YOU CAN DOUBLE" / "1ST DEAL ONLY!"), requires covering
		//AI the additional bet ("YOU CAN'T COVER" / "    THAT!",
		//AI lm 0x3114/0x312c), then bet := bet * 2 (fn 171 = x2,
		//AI lm 0x31c9-0x31d2) with "BET GOES UP" + "TO " + n +
		//AI " DRS!" (lm 0x31ad-0x31c6), exactly one more card.
		//AI Note: the original only ADVERTISES "[D]ouble?" in the
		//AI prompt when playerValue is 10 or 11 with cover (guard
		//AI lm 0x2025-0x2079, see updatePrompt); whether the key
		//AI handler itself also rejects other values is unverified
		//AI (//AI TODO) — this class accepts D on any first decision
		//AI with cover.
		if (!firstDecision) {
			_message = kMsgDouble1;
			_message += ' ';
			_message += kMsgDouble2;
			return;
		}
		if (_playerMoney < _bet) {
			_message = kMsgCantCover2;
			_message += ' ';
			_message += kMsgThat2;
			return;
		}
		_bet *= 2;
		_doubled = true;
		_message = kMsgBetGoesUp;
		_message += ' ';
		_message += kMsgTo;
		_message += Common::String::format("%d", _bet);
		_message += kMsgDrs;
		addCard(_playerCards, _playerCount, 5, true, _playerValue, _playerAces);
		//AI After the double card the hand is settled immediately
		//AI (one card only); bust settles as a loss.
		_phase = kPhaseDealer;
		if (_playerValue > kBlackjack) {
			_playerMoney -= _bet;
			_message = kMsgPlayerBustsDeal;
			_lastResult = kResultPlayerBust;
			_phase = kPhaseSettle;
			postHand();
			return;
		}
		playDealer();
		return;
	}
	case 'Q':
	case 'q':
		//AI Quit key (descriptor DS:0x1FC6 exists although the
		//AI prompt text does not mention it): "ARE YOU SURE?"
		//AI (lm 0x3437) + input (lm 0x343d).
		_quitReturnPhase = _phase;
		_phase = kPhaseQuitQuery;
		setMessage(kMsgAreYouSure);
		return;
	default:
		//AI Unknown key: original re-prompts (input loop head
		//AI lm 0x1fa6).
		return;
	}
}

void BlackjackGame::confirmQuit(bool yes) {
	if (_phase != kPhaseQuitQuery)
		return;
	if (yes) {
		//AI Quit chain-back (lm 0x353f); room := 52 set before.
		setMessage(kMsgRoom);
		chainBack(kResultQuit);
		return;
	}
	//AI "N": back to the phase the quit was requested from (lm
	//AI 0x3563/0x3566 jump back to the input loop heads; the original
	//AI only reaches the query from the player prompt, the engine's
	//AI ESC convenience can request it from any phase).
	_phase = _quitReturnPhase;
	if (_phase == kPhasePlayer || _phase == kPhasePlayerSplit)
		updatePrompt();
	else if (_phase == kPhaseBet) {
		_message = kMsgYouHave;
		_message += Common::String::format("%d", _playerMoney);
		_message += kMsgDollarsLeft;
	} else if (_phase == kPhaseInsurance)
		setMessage(kMsgInsuranceQuery);
}

//AI Quit request from any active phase (engine ESC convenience —
//AI documented deviation; the original only offers the hidden 'Q' key
//AI at the player prompt). Remembers the current phase so a 'N'
//AI answer returns to it.
void BlackjackGame::requestQuit() {
	if (!active() || _phase == kPhaseQuitQuery)
		return;
	_quitReturnPhase = _phase;
	_phase = kPhaseQuitQuery;
	setMessage(kMsgAreYouSure);
}

void BlackjackGame::playDealer() {
	//AI Dealer play (lm 0x24b8-0x2544): reveal the hole card, then
	//AI hit while dealerValue < 17 (stand threshold DS:0x19DA = 17),
	//AI stand at >= 17. The [0x1C8E] == 11/12/13 checks between the
	//AI draw jumps only route the draw path (position/image select)
	//AI and are not yet fully decoded (//AI TODO).
	_holeRevealed = true;
	_dealerCards[1].faceUp = true;
	_dealerCards[1].slot = kSlotDealerHole; //AI reveal marker lm 0x2441-0x2458

	//AI Insurance resolution at hole reveal (standard flow; the
	//AI original's settlement code lm 0x3228-0x33bc sits after the
	//AI dealer loop in code order — exact timing //AI TODO):
	//AI dealer blackjack -> insurance wins, pays fn171(insBet)
	//AI (x2, i.e. 2:1, lm 0x3312-0x331c) with "BLACKJACK!" +
	//AI "YOU WIN " + n + "DOLLAR(S)."; otherwise insurance loses,
	//AI money -= insBet (lm 0x33b4-0x33bc) with "INSURANCE" +
	//AI "LOSSED!".
	if (_insuranceTaken) {
		if (_dealerValue == kBlackjack) {
			_playerMoney += 2 * _insuranceBet;
			_message = kMsgInsuranceBlackjack;
			_message += ' ';
			_message += kMsgYouWinSpace;
			_message += Common::String::format("%d", 2 * _insuranceBet);
			_message += kMsgDollars;
			_lastResult = kResultInsuranceWin;
		} else {
			_playerMoney -= _insuranceBet;
			_message = kMsgInsurance;
			_message += ' ';
			_message += kMsgLossed;
			_lastResult = kResultInsuranceLose;
		}
		_insuranceTaken = false;
	}

	//AI Dealer blackjack ends the hand immediately (showdown
	//AI dealer == 21 branch, lm 0x2a47 region).
	if (_dealerValue == kBlackjack) {
		settle();
		postHand();
		return;
	}

	while (_dealerValue < kDealerStand && _dealerCount < 8) {
		addCard(_dealerCards, _dealerCount, 5 + _dealerCount, true, _dealerValue, _dealerAces);
	}
	settle();
	postHand();
}

void BlackjackGame::settle() {
	//AI Showdown lm 0x2994-0x2acc, all payouts 1:1 on the bet,
	//AI checks in original order.
	_phase = kPhaseSettle;
	if (_playerValue > kBlackjack) {
		_playerMoney -= _bet;
		setMessage(kMsgPlayerBusts);
		_lastResult = kResultPlayerBust;
	} else if (_dealerValue > kBlackjack) {
		_playerMoney += _bet;
		setMessage(kMsgDealerBusts);
		_lastResult = kResultDealerBust;
	} else if (_dealerValue == _playerValue) {
		setMessage(kMsgPush);
		_lastResult = kResultPush;
	} else if (_dealerValue == kBlackjack) {
		_playerMoney -= _bet;
		_message = kMsgDealerGets;
		_message += kMsgDealerBlackjack;
		_lastResult = kResultDealerWins;
	} else if (_playerValue == kBlackjack) {
		_playerMoney += _bet;
		_message = kMsgPlayerGets;
		_message += kMsgDealerBlackjack;
		_lastResult = kResultPlayerWins;
	} else if (_playerValue > _dealerValue) {
		_playerMoney += _bet;
		setMessage(kMsgPlayerWins);
		_lastResult = kResultPlayerWins;
	} else {
		_playerMoney -= _bet;
		setMessage(kMsgDealerWins);
		_lastResult = kResultDealerWins;
	}
}

void BlackjackGame::settleSplit() {
	//AI Split settlement lm 0x2681-0x2929. The bet variable was
	//AI doubled at split time (fn 171 = x2, lm 0x2ec4), so each
	//AI hand settles on bet * 0.5 (RT3F_143 with DS:0x2026 = 0.5) —
	//AI the original per-hand bet. Wins: money += bet*0.5 (six
	//AI sites lm 0x26ab-0x2912); losses: money -= bet*0.5 (four
	//AI sites lm 0x26f7-0x28d0, RT3F_155 subtract pattern).
	//AI Messages: " SPLIT 1/2 GETS" + "  BLACKJACK!" / "SPLIT n
	//AI LOSES!" / "SPLIT n WINS!" / "SPLIT n BUSTS" / "SPLIT n
	//AI PUSHES!" (DS:0x2004-0x20F4).
	//AI //AI TODO: exact per-hand check order and the charlie rule
	//AI for split hands not yet decoded.
	const int handBet = _bet / 2;
	_phase = kPhaseSettle;

	//AI Hand 1 (the original first card).
	if (_playerValue > kBlackjack) {
		_playerMoney -= handBet;
		setMessage(kMsgSplit1Busts);
	} else if (_playerValue == kBlackjack) {
		_playerMoney += handBet;
		_message = kMsgSplit1Gets;
		_message += kMsgSplit1Blackjack;
	} else if (_dealerValue > kBlackjack || _playerValue > _dealerValue) {
		_playerMoney += handBet;
		setMessage(kMsgSplit1Wins);
	} else if (_playerValue == _dealerValue) {
		setMessage(kMsgSplit1Pushes);
	} else {
		_playerMoney -= handBet;
		setMessage(kMsgSplit1Loses);
	}

	//AI Hand 2 (the split-off card).
	if (_splitValue > kBlackjack) {
		_playerMoney -= handBet;
		setMessage(kMsgSplit1Busts2);
	} else if (_splitValue == kBlackjack) {
		_playerMoney += handBet;
		_message = kMsgSplit2Gets;
		_message += kMsgSplit1Blackjack;
	} else if (_dealerValue > kBlackjack || _splitValue > _dealerValue) {
		_playerMoney += handBet;
		_message = kMsgSplit1Wins;
		_message += " ";
		_message += "2";
	} else if (_splitValue == _dealerValue) {
		_message = kMsgSplit1Pushes;
		_message += " ";
		_message += "2";
	} else {
		_playerMoney -= handBet;
		_message = kMsgSplit1Loses;
		_message += " ";
		_message += "2";
	}
	_lastResult = kResultNone;
	_splitActive = false;
}

void BlackjackGame::postHand() {
	//AI Post-hand sequence (lm 0x2b2c-0x2d5a).
	if (_playerMoney < 1) {
		//AI lm 0x2b2c: money < 1 after showdown -> "   YOU'RE OUT!"
		//AI -> chain back (lm 0x2bc1).
		setMessage(kMsgYoureOut);
		chainBack(kResultOutOfMoney);
		return;
	}
	if (_deckCounter > kNewDeckAt) {
		//AI lm 0x2bd8: deck counter > 40 (DS:0x1AE2) ->
		//AI "   NEW DECK!" and reset of the deck counter
		//AI (DS:0x1D32) and all per-rank counters (lm 0x2bde-0x2be4
		//AI and following).
		setMessage(kMsgNewDeck);
		_deckCounter = 0;
		for (int i = 0; i < 15; ++i)
			_rankCount[i] = 0;
	}
	//AI Post-hand re-entry: lm 0x2d5a jumps back to lm 0x297,
	//AI re-running the entry checks (session win / no money /
	//AI house broke) and then the bet prompt. //AI TODO: the exact
	//AI re-entry target and whether the table is cleared between
	//AI hands not fully decoded.
	if (_playerMoney > kWinThreshold) {
		_ring = 1;
		setMessage(kMsgRoom);
		chainBack(kResultSessionWon);
		return;
	}
	if (_playerMoney == 0) {
		_message = kMsgDontHave;
		_message += ' ';
		_message += kMsgAnyMoney;
		chainBack(kResultNoMoney);
		return;
	}
	if (_ring == 2) {
		setMessage(kMsgHouseBroke);
		chainBack(kResultHouseBroke);
		return;
	}
	_phase = kPhaseBet;
	_message = kMsgYouHave;
	_message += Common::String::format("%d", _playerMoney);
	_message += kMsgDollarsLeft;
	_lastResult = kResultNone;
}

void BlackjackGame::chainBack(Result result) {
	//AI All chain-backs set room DS:0x1896 := 52 (const DS:0x1B24)
	//AI before CHAINing to 'LASTHALF.EXE' (lm 0x518, 0x638, 0x6dc,
	//AI 0x2b72, 0x34f0) and print "Room" (DS:0x1B28) on some paths.
	//AI The engine performs the actual room switch when it sees the
	//AI kResult* return; the room number is passed via the result.
	_lastResult = result;
	_phase = kPhaseInactive;
	//AI Wire-in boundary sync: hand the shared DGROUP vars back to _gs
	//AI (money DS:0x18de, ring DS:0x18d6, visited DS:0x18da) alongside
	//AI the RND seed — the original's CHAIN shares the COMMON block
	//AI both ways. The engine's chain-back handler then applies
	//AI LASTHALF's return path (ring promotion 1->2 lm 0x59, v1954
	//AI clear lm 0xad, turn hub lm 0xafc).
	_gs.money = _playerMoney;
	_gs.ring = _ring;
	_gs.bjVisited = _visited ? 1 : 0;
	_gs.rndSeed = _rndSeed;
}

int BlackjackGame::drawRank() {
	//AI Shared draw block lm 0xf15-0xf30: rank = INT(RND * 13) + 2
	//AI (multipliers DS:0x19D2 = 1 for RND(1), DS:0x1C9E = 13,
	//AI DS:0x1A98 = 2; INT via RT3D_3). RND is the BASCOM 24-bit
	//AI LCG, step-then-use, same constants as LH2State::drawRoll.
	for (;;) {
		_rndSeed = (_rndSeed * LH2State::kRndMultiplier + LH2State::kRndIncrement) & 0xFFFFFF;
		const int rank = (int)(((uint64)_rndSeed * 13) >> 24) + 2;
		//AI Per-rank counter check: a 5th card of the same rank
		//AI redraws (13 redraw jumps lm 0x0f58-0x1170 back to
		//AI 0xf15; counters at DS:0x1CBE + (rank-2)*4).
		if (_rankCount[rank] >= kMaxRankCount)
			continue;
		_rankCount[rank]++;
		_deckCounter++; //AI DS:0x1D32, incremented per draw (lm 0x18ad-0x18b8)
		return rank;
	}
}

int BlackjackGame::rankValue(int rank) const {
	//AI lm 0x1181-0x1187: ace (14) := 11; lm 0x11be-0x11c4:
	//AI J/Q/K (11-13) := 10; else face value.
	if (rank == 14)
		return 11;
	if (rank >= 11 && rank <= 13)
		return 10;
	return rank;
}

void BlackjackGame::addCard(Card *hand, int &count, int slot, bool faceUp, int &handValue, int &aceCount) {
	//AI One pass of the shared draw block (lm 0xf15-0x18b8) for a
	//AI single card: draw rank, convert to value, apply the drawn-ace
	//AI rule, accumulate, then the soft-ace demotion.
	const int rank = drawRank();
	int value = rankValue(rank);

	//AI Drawn-ace rule (lm 0x120c-0x125e): an ace drawn onto a hand
	//AI whose value is already > 10 counts as 1 instead of 11.
	//AI (In the original this is gated by the fixed slot/handSel
	//AI constants of each draw site; the functional rule is the
	//AI hand-value comparison.)
	if (value == 11 && handValue > 10)
		value = 1;

	Card &c = hand[count++];
	c.rank = rank;
	c.value = value;
	c.slot = slot;
	c.faceUp = faceUp;
	//AI Suit selection per draw is not yet decoded — only 'C'
	//AI (DS:0x1D36) and 'S' (DS:0x1D58) descriptors exist.
	//AI TODO: decode the suit rule; alternating by rank counter
	//AI is a placeholder, NOT verified against the original.
	c.suit = (_rankCount[rank] & 1) ? 'S' : 'C';

	//AI Value accumulation (lm 0x13b3-0x177c: handValue += cardValue,
	//AI gated there by slot ownership).
	handValue += value;
	if (value == 11)
		//AI Ace counter increments confirmed: player lm 0x169d-0x16a8
		//AI (card value 11 and slot in {1,3,5,6,7,8} -> [0x1D22]+=1),
		//AI dealer lm 0x1622-0x162d (card value 11 and slot 0/2 or
		//AI [0x1C8E] in {10,11,12,13} -> [0x1D1E]+=1; the [0x1C8E]
		//AI terms remain unexplained). Decrements at lm 0x17fa/0x1891,
		//AI zeroing at lm 0x2c9d-0x2cac.
		aceCount++;

	//AI Soft-ace demotion (lm 0x17fa-0x1813 dealer / 0x1891-0x18aa
	//AI player): while the hand busts and an ace is still counted
	//AI as 11, demote one ace: value -= 10 (DS:0x1D2E = -10),
	//AI ace counter -= 1 (DS:0x1D2A = -1).
	while (handValue > kBlackjack && aceCount > 0) {
		handValue -= 10;
		aceCount--;
	}
}

//AI ----- presentation (wire-in) -----

//AI Card face image file for a rank: C2..C10/CJ/CQ/CK/CA.PIX (user-
//AI verified in the original). BJ builds the filename at runtime as
//AI 'C' + rank label + '.PIX' (descriptors DS:0x1d36='C', DS:0x1d3c=
//AI '.PIX', label var DS:0x1cae; build+BLOAD at lm 0x18cc-0x18e6).
//AI The images carry the rank letter and pips; the suit is printed
//AI as text separately (label strings, lm 0x1906/0x1932).
static void bjCardFile(int rank, char *buf, size_t bufSize) {
	if (rank >= 2 && rank <= 10)
		snprintf(buf, bufSize, "C%d.PIX", rank);
	else {
		const char *letter = rank == 11 ? "J" : rank == 12 ? "Q" : rank == 13 ? "K" : "A";
		snprintf(buf, bufSize, "C%s.PIX", letter);
	}
}

//AI Draw one card at (x, y): face-down cards use CARD.PIX (28x21, the
//AI diagonal-striped back — buffer B's default content, re-BLOADed
//AI after every face-up draw at lm 0x196c-0x1978), face-up cards the
//AI C<rank>.PIX face image plus the suit character as text.
//AI TODO: exact card positions (slot->position dispatch
//AI lm 0x999-0xf15 writes x/y vars DS:0x188e/0x1892, blitted pointer-
//AI mode at lm 0x1944) and the suit label print position are not yet
//AI decoded — rows/corners below are APPROXIMATE, refine against a
//AI screenshot of the original.
static void bjDrawCard(GraphicsManager &g, const BlackjackGame::Card &c, int x, int y) {
	if (!c.faceUp) {
		g.drawSprite("CARD.PIX", x, y);
		return;
	}
	char file[16];
	bjCardFile(c.rank, file, sizeof(file));
	g.drawSprite(file, x, y);
	char suit[2] = { c.suit, 0 };
	g.drawText(x + 18, y + 2, suit, 0);	//AI approximate corner, TODO
}

void BlackjackGame::render(GraphicsManager &g, const Common::String &betCode) {
	//AI Overlay render (user-verified in the original: BJ.EXE draws
	//AI over the still-visible LASTHALF game screen — VRAM persists
	//AI across the CHAIN, BJ only blanks/draws inside its viewport).
	//AI The engine redraws the game screen first (updateDisplay), then
	//AI this blanks only the BJ viewport (1,20)-(288,250) and draws
	//AI inside it; the right-hand panels stay visible like the original.
	g.fillRect(1, 20, 288, 230, 0);

	//AI Title print (lm 0x1c7 prints 'Blackjack Table' DS:0x1a66 after
	//AI the viewport setup; exact LOCATE not decoded — approximate).
	g.drawText(8, 24, kMsgTitle, 15);

	//AI Dealer figure — blit position decoded from the entry sequence
	//AI (lm 0x1f3-0x206: pos (2,21), buffer 0x1852 PSET).
	g.drawSprite("HOOD.PIX", 2, 21);

	//AI Hand rows (APPROXIMATE — see the TODO above; the decoded card
	//AI origin is (65,110), DS:0x1C6E/0x1C72, hand assignment unknown).
	const int cardStep = 30;	//AI 28px card + 2px gap (approximate)
	int x = 150;
	for (int i = 0; i < _dealerCount; i++) {
		bjDrawCard(g, _dealerCards[i], x, 95);
		x += cardStep;
	}
	x = 65;
	for (int i = 0; i < _playerCount; i++) {
		bjDrawCard(g, _playerCards[i], x, 150);
		x += cardStep;
	}
	if (_splitActive) {
		x = 65;
		for (int i = 0; i < _splitCount; i++) {
			bjDrawCard(g, _splitCards[i], x, 200);
			x += cardStep;
		}
	}

	//AI Money stack + ring column next to the dealer (user-verified in
	//AI the original), decoded from lm 0x297-0x4f5 — re-run at each new
	//AI hand via jmp 0x297 from the hand-reset at lm 0x2d5a, so the
	//AI height varies live as money changes. Clip window VIEW SCREEN
	//AI (140,90)-(152,120) at lm 0x297-0x2bc bounds the column.
	//AI STACK.PIX bills (12x6) are bottom-aligned at x=140, bottom bill
	//AI at y=110, 5px pitch (1px overlap); RING.PIX (9x10) rides
	//AI directly on top (ring bottom edge = top bill top edge). Bill
	//AI count and ring height are bucketed by money [DS:0x18DE] via
	//AI compares against consts 30/40 (DS:0x1A38/0x1AE2), 39/50
	//AI (DS:0x1AE6/0x1AEA) and 49/60 (DS:0x1AFA/0x1AFE); for integer
	//AI money the ranges tile cleanly:
	//AI   money <= 30 -> 3 bills, ring y=90   (lm 0x2fd-0x33c/0x407)
	//AI   31..39      -> 2 bills, ring y=95   (lm 0x363-0x38c/0x441)
	//AI   40..49      -> 1 bill,  ring y=100  (lm 0x3b3-0x3c6/0x47b)
	//AI   50..59      -> 0 bills, ring y=105  (lm 0x4b5-0x4c8)
	//AI money > 59 wins the ring (ring := 1, kResultSessionWon at
	//AI entry/re-entry); the original also draws it at (400,30) there
	//AI (lm 0x4d9-0x4f5), but the engine chains back immediately and
	//AI (400,30) lies outside the BJ viewport blank, so that draw is
	//AI not replicated. Drawn after the card rows so the decoded
	//AI column stays visible over the approximate dealer card row
	//AI (card positions are still TODO).
	int bills = 0;
	int ringY = -1;
	if (_playerMoney <= kFirstVisitMoney) {
		bills = 3; ringY = 90;
	} else if (_playerMoney < 40) {
		bills = 2; ringY = 95;
	} else if (_playerMoney < 50) {
		bills = 1; ringY = 100;
	} else if (_playerMoney <= kWinThreshold) {
		bills = 0; ringY = 105;
	}
	for (int i = 0; i < bills; ++i)
		g.drawSprite("STACK.PIX", 140, 110 - 5 * i);
	if (ringY >= 0)
		g.drawSprite("RING.PIX", 140, ringY);

	//AI Message area (140,21)-(287,80) — confirmed via the VIEW SCREEN
	//AI triple at lm 0x1fcd-0x1fe0 (pair-prompt path).
	if (!_message.empty())
		g.drawTextWrap(140, 21, 147, _message, 15);

	//AI Bet prompt + typed echo (lm 0x761; kMsgEnterBet DS:0x1BC4
	//AI carries 24 trailing spaces for the original's field width,
	//AI trimmed here). Position approximate, TODO.
	if (_phase == kPhaseBet) {
		Common::String prompt = "ENTER YOUR BET: ";
		prompt += betCode;
		g.drawText(8, 214, prompt, 15);
	}

	//AI Status line (engine-side convenience, not in the original):
	//AI money/bet/hand values at a glance for testing the economy sync.
	Common::String dealerStr = _holeRevealed
		? Common::String::format("%d", _dealerValue) : Common::String("?");
	g.drawText(8, 232, Common::String::format("Money: %d  Bet: %d  P: %d  D: %s",
		_playerMoney, _bet, _playerValue, dealerStr.c_str()), 7);
}

} // End of namespace Lasthalf
