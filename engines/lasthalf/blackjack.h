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

#ifndef LASTHALF_BLACKJACK_H
#define LASTHALF_BLACKJACK_H

#include "common/str.h"

#include "lasthalf/lh2state.h"

namespace Lasthalf {

class GraphicsManager;

//AI BlackjackGame — reimplementation of BJ.EXE, the blackjack minigame
//AI of "The Last Half of Darkness II" (chained from room 52; LASTHALF
//AI chain sites lm 0x90e6/0x914e set retcode DS:0x1954 := 1.0 and CHAIN
//AI to 'BJ.EXE'). Wired in since the blackjack wire-in: Room2_52::go
//AI sets CommandResult::startBlackjack, the engine switches to
//AI kScreenBlackjack and routes input/render through this class, owned
//AI as a member of the engine's persistent _lh2Logic (LH2Logic).
//AI
//AI Source: recursive-descent disassembly of BJ.EXE (game code lm
//AI 0x40-0x3569, lm = file offset - 0x200) annotated against a live
//AI 64KB DGROUP dump. All lm/DS references in the comments below come
//AI from that annotated listing; DS addresses are BJ's DGROUP, which
//AI shares its COMMON block (DS:0x1896-0x18fa: room, ring, book,
//AI money, bjVisited, turnCounter) with LASTHALF across the chain — same
//AI offsets in both programs (verified against LASTHALF's death-restart
//AI reset list lm 0xdc00-0xdc70 and live DS dumps).
//AI
//AI Design rule (same as LH1Logic/LH2Logic, extended with the wire-in
//AI per user request): member functions are pure apart from the
//AI class-wide LH2State reference and the GraphicsManager pointer —
//AI the class computes game state and messages AND renders itself via
//AI render() (skeleton first pass; pixel-fidelity TODOs marked). The
//AI shared DGROUP vars (money DS:0x18de, ring DS:0x18d6, bjVisited
//AI DS:0x18da, book DS:0x18aa, RND seed) are synced with _gs at the
//AI session boundaries: enterSession loads them, chainBack stores them
//AI back — mirroring the original's CHAIN semantics. Saving during the
//AI minigame is blocked engine-side (mid-session progress would be lost).
//AI
//AI Decoded vs open: entry/exit chain-backs, money model, bet
//AI validation, card draw (RND + per-rank counters), ace handling,
//AI dealer rule (stand on 17), showdown payouts, insurance amounts,
//AI split/double bet arithmetic are decoded from the disassembly.
//AI Still open (marked //AI TODO at the respective spots): exact
//AI split flow order, suit selection per drawn card, deal-blackjack
//AI bonus payout, post-hand loop details, quit flow details. The
//AI card slot->screen position mapping and the slide animation are
//AI now decoded and implemented (see queuePres/render).
class BlackjackGame {
public:
	//AI The class-wide reference to the game-2 state (see the class
	//AI comment). Used for the shared-DGROUP sync at the session
	//AI boundaries: enterSession loads money/ring/bjVisited/book/RND
	//AI seed from _gs, chainBack stores them back (the original's
	//AI CHAIN shares the DGROUP COMMON block both ways).
	explicit BlackjackGame(LH2State &gs) : _gs(gs), _rndSeed(gs.rndSeed) {}

	//AI Graphics pointer for self-rendering (wire-in, user-approved
	//AI deviation from the pure-logic rule). Set by the engine after
	//AI constructing the GraphicsManager; render() is a no-op without
	//AI it. Not owned.
	void setGraphics(GraphicsManager *g) { _graphics = g; }

	//AI Minigame phases, mirroring the original's state-machine
	//AI islands (deal loop head lm 0x885, player-action loop head
	//AI lm 0x1fa6, prompt input lm 0x2208).
	enum Phase {
		kPhaseInactive,    //AI not in the minigame (chained back)
		kPhaseBet,         //AI bet prompt (lm 0x72e-0x810)
		kPhaseInsurance,   //AI "INSURANCE? [Y/N]" (lm 0x1eb1)
		kPhasePlayer,      //AI " [H]it, [S]tand orS[P]lit?" (lm 0x2004)
		kPhasePlayerSplit, //AI second hand after a split
		kPhaseDealer,      //AI dealer draws (lm 0x24b8-0x2544)
		kPhaseSettle,      //AI showdown messages displayed
		kPhaseQuitQuery    //AI "ARE YOU SURE?" (lm 0x3437)
	};

	//AI Hand/session outcomes, returned via lastResult().
	enum Result {
		kResultNone,
		kResultBetRejected,     //AI bet < 1 or bet > money: re-prompt
		kResultPlayerBlackjack, //AI 21 on the deal
		kResultPlayerBust,
		kResultDealerBust,
		kResultPlayerWins,
		kResultDealerWins,
		kResultPush,
		kResultCharlie,         //AI 5-card charlie (lm 0x213e)
		kResultInsuranceWin,
		kResultInsuranceLose,
		kResultSessionWon,      //AI money > 59 at entry: ring := 1, chain back (lm 0x4cb)
		kResultNoMoney,         //AI money == 0 at entry: chain back (lm 0x5d1)
		kResultHouseBroke,      //AI ring == 2 at entry: chain back (lm 0x68a)
		kResultOutOfMoney,      //AI money < 1 after showdown: chain back (lm 0x2b2c)
		kResultQuit             //AI quit confirmed: chain back (lm 0x353f)
	};

	//AI A drawn card. rank is the raw draw (2..14, 14 = ace);
	//AI value is the blackjack value after the original's ace
	//AI handling (2-10 face, J/Q/K = 10, ace = 11 or 1).
	//AI slot is the table slot the original deals the card to:
	//AI player slots {1,3,5,6,7,8}, dealer slots {0,2} (value
	//AI accumulation guards lm 0x16ab/0x1715); 100 (DS:0x1FD0)
	//AI marks the dealer hole card at reveal time (lm 0x2441-0x2458).
	struct Card {
		int rank;
		int value;
		int slot;
		bool faceUp;
		char suit; //AI 'C' or 'S' — only two suit descriptors exist
		//AI (DS:0x1D36/0x1D58); the per-draw suit selection rule is
		//AI not yet decoded (//AI TODO in drawCard).
		//AI Slide animation (user-approved design): x/y are the
		//AI decoded final landing position — deal origin
		//AI DS:0x1C6E/0x1C72 = (65,110) plus steps*delta
		//AI (lm 0x92b/0x999-0xf15) — set by queuePres; pres is the
		//AI presentation state: 0 = queued (not yet visible),
		//AI 1 = sliding (render draws the CARD.PIX diamond at the
		//AI animated position), 2 = landed (drawn at x/y).
		int x, y;
		int pres;
	};

	//AI ----- session lifecycle (mirrors BJ.EXE entry lm 0x40-0x72e) -----
	//AI houseCode is the chain string DS:0x1980 ("2".."5"): selects the
	//AI house bankroll 10000/20000/30000/40000 (lm 0x51-0xcf).
	void enterSession(int houseCode);
	//AI Bet prompt (lm 0x72e-0x810). Validates and starts the deal.
	void submitBet(int dollars);
	//AI Insurance query answer (lm 0x1eb1-0x1ec6; 'Y'/'y' accept).
	void answerInsurance(bool yes);
	//AI Player prompt action (lm 0x2004-0x2208): 'H' hit, 'S' stand,
	//AI 'P' split, 'D' double, 'Q' quit (case-insensitive). Confirmed
	//AI from the input compares at lm 0x2211-0x2260: 'H'/'h'
	//AI (DS:0x1F9C/0x1FA2), 'S'/'s' (DS:0x1D58/0x1FA8 — uppercase 'S'
	//AI reuses the deduplicated suit descriptor DS:0x1D58, QB string
	//AI constant dedup), 'P'/'p', 'D'/'d', 'q' (DS:0x1F9C-0x1FC6) —
	//AI 'D' and 'q' are accepted although no prompt text mentions
	//AI them in all variants. The original shows three prompt
	//AI variants (see updatePrompt): "...orS[P]lit?" on a pair,
	//AI "...or[D]ouble?" on 10/11 with cover, else " [H]it or [S]tand?".
	void playerAction(char action);
	//AI Quit query answer (lm 0x3437-0x353f).
	void confirmQuit(bool yes);
	//AI Quit request from any active phase (engine ESC convenience —
	//AI the original only offers the hidden 'Q' key at the player
	//AI prompt, lm 0x2211-0x2260). Remembers the current phase so
	//AI confirmQuit(false) returns to it. Documented deviation.
	void requestQuit();
	//AI Abandon the session without a chain-back (savegame load while
	//AI on the blackjack screen): back to inactive, message cleared.
	//AI The next enterSession re-initializes everything.
	void reset() {
		_phase = kPhaseInactive;
		_lastResult = kResultNone;
		_message.clear();
		//AI Drop any in-flight slide animation and deferred outcome
		//AI (savegame load while cards are sliding).
		_presCount = _presHead = _presStep = 0;
		_presActive = false;
		_presTickSet = false;
		_defActive = false;
		_defSetMsg = _defPrompt = _defReveal = false;
		_defInsurance = _defSettle = _defSettleSplit = false;
		_defPostHand = false;
		_defPhase = kPhaseInactive;
		_defMsg.clear();
	}

	//AI ----- presentation (wire-in) -----
	//AI Renders the table: title, HOOD.PIX backdrop (+ the DEAL1.PIX
	//AI dealer-frame patch), both hands as card sprites, the money
	//AI stack, the message area, the bet prompt with the typed echo
	//AI and a status line. Card positions are the DECODED landing
	//AI spots (deal origin (65,110) + steps*delta, lm 0x92b/0x999-
	//AI 0xf15); a card mid-slide is drawn as the CARD.PIX diamond at
	//AI its animated position. betCode is the engine's typed bet echo
	//AI (empty when not entering a bet).
	void render(GraphicsManager &g, const Common::String &betCode);

	//AI ----- slide animation (user-approved design) -----
	//AI Step interval in ms — configurable constant (user request A).
	//AI The original has NO delay in the slide loop (lm 0x93d-0xeb2:
	//AI only blits + dispatch math), so its speed is pure CPU
	//AI execution speed; 15 ms/step approximates the dosbox
	//AI original (~66 steps/s).
	static const uint32 kBjAnimStepMs = 15;
	//AI Advance the slide animation to wall-clock time `now`; returns
	//AI true when the presentation changed (redraw needed). Called
	//AI every main-loop frame while on the blackjack screen.
	bool advanceAnim(uint32 now);
	//AI True while the presentation queue is draining: all keyboard
	//AI input is blocked then (user request B; the original reads no
	//AI input during draw passes, lm 0x885-0x1a43), mouse movement
	//AI stays live via the engine's handleMouseMove.
	bool animating() const { return _presActive; }

	//AI ----- accessors for the presentation layer -----
	bool active() const { return _phase != kPhaseInactive; }
	Phase phase() const { return _phase; }
	Result lastResult() const { return _lastResult; }
	int playerMoney() const { return _playerMoney; }
	int houseBankroll() const { return _houseBankroll; }
	int bet() const { return _bet; }
	int insuranceBet() const { return _insuranceBet; }
	int playerValue() const { return _playerValue; }
	int dealerValue() const { return _dealerValue; }
	int splitValue() const { return _splitValue; }
	bool splitActive() const { return _splitActive; }
	bool dealerHoleRevealed() const { return _holeRevealed; }
	const Common::String &message() const { return _message; }
	int playerCardCount() const { return _playerCount; }
	int dealerCardCount() const { return _dealerCount; }
	int splitCardCount() const { return _splitCount; }
	const Card &playerCard(int i) const { return _playerCards[i]; }
	const Card &dealerCard(int i) const { return _dealerCards[i]; }
	const Card &splitCard(int i) const { return _splitCards[i]; }

private:
	//AI Draw one card through the original's shared draw block
	//AI (lm 0xf15-0x18b8): rank = INT(RND * 13) + 2 (lm 0xf15-0xf30,
	//AI RND = BASCOM 24-bit LCG, same constants as LH2State::drawRoll),
	//AI redrawn while the per-rank counter reaches 4 (13 redraw jumps
	//AI lm 0x0f58-0x1170 back to 0xf15; counters DS:0x1CBE+(rank-2)*4).
	int drawRank();
	//AI Card value: ace (14) := 11 (lm 0x1181-0x1187), J/Q/K (11-13)
	//AI := 10 (lm 0x11be-0x11c4), else face value.
	int rankValue(int rank) const;
	//AI Append a card to a hand, applying the original's two ace
	//AI mechanisms: (1) a drawn ace counts 1 when the hand value is
	//AI already > 10 (lm 0x120c-0x125e and 0x1582-0x15b1, gated there
	//AI by the fixed slot/handSel constants of each draw site);
	//AI (2) after accumulation, while value > 21 and an ace is still
	//AI counted as 11, demote one ace: value -= 10 (DS:0x1D2E = -10),
	//AI ace counter -= 1 (lm 0x17fa-0x1813 dealer / 0x1891-0x18aa
	//AI player; counters DS:0x1D1E/0x1D22, zeroed at hand reset
	//AI lm 0x2c9d-0x2cac). Ace counter increments confirmed at
	//AI lm 0x169d-0x16a8 (player: card value 11 and slot in
	//AI {1,3,5,6,7,8}) and lm 0x1622-0x162d (dealer: card value 11
	//AI and slot 0/2 or [0x1C8E] in {10,11,12,13} — the [0x1C8E]
	//AI terms remain unexplained, see class comment).
	void addCard(Card *hand, int &count, int slot, bool faceUp, int &handValue, int &aceCount);
	//AI Sets _message to the player-prompt variant the original would
	//AI show, decoded from the loop head lm 0x1fa6 and the guard block
	//AI lm 0x2025-0x2079 (re-synced after a disassembler desync on
	//AI 4-byte RT calls): pair at the first decision ->
	//AI " [H]it, [S]tand orS[P]lit?" (DS:0x1E14+0x1E2A); first
	//AI decision with playerValue 10 or 11 and money >= 2*bet ->
	//AI " [H]it, [S]tand or[D]ouble?" (DS:0x1E36+0x1E4C, the
	//AI [D]ouble? string was hidden in the desync region); otherwise
	//AI " [H]it or [S]tand?" (DS:0x1F7C). With append=true the
	//AI variant is appended to _message instead of replacing it.
	void updatePrompt(bool append = false);
	//AI Initial deal: player slot 1, dealer slot 2 (upcard), player
	//AI slot 3, dealer slot 4 (hole, face down). Dealer upcard ace
	//AI sets the insurance flag DS:0x1D0E := 1 (lm 0x11dc-0x120c).
	void dealInitial();
	//AI Dealer play (lm 0x24b8-0x2544): hits while dealerValue < 17
	//AI (stand threshold DS:0x19DA = 17), stands at >= 17; the
	//AI [0x1C8E] == 11/12/13 checks in between only route the draw
	//AI path and are not yet fully decoded. Draws queue slide
	//AI presentations; reveal/insurance/showdown are deferred to the
	//AI queue drain (original order: hole stays face down during the
	//AI dealer draws, lm 0x2547 reveals only when the dealer stands).
	void playDealer();
	//AI ----- slide animation internals -----
	//AI One queued card presentation.
	struct PresEntry {
		int hand;   //AI 0 = dealer, 1 = player, 2 = split
		int index;  //AI card index within the hand
		int steps;  //AI total slide steps (decoded per draw site)
		int dx, dy; //AI per-step delta: dealer (+11,+7), player
		//AI (+7,+7), split hand 2 (+4,+7) — lm 0xb45/0xbbd/0xaca
	};
	//AI Queue one card's slide: sets the card's final position
	//AI (origin (65,110) + steps*delta) and appends the queue entry.
	//AI Steps per draw site (decoded, see the .cpp call sites):
	//AI initial deal 15/15/13/13; main-hand hits and double
	//AI 15-2*idx; dealer hits [11,9,7,5] cycling (ctr reset quirk
	//AI lm 0x252d); split draws 13 with deltas (+7,+7)/(+4,+7);
	//AI split hits [11,8,7].
	void queuePres(int hand, int index, int steps, int dx, int dy);
	Card &cardAt(int hand, int index);
	//AI Apply the deferred outcome when the queue drains (user
	//AI request D: messages/phase/reveal/settle/chain-back apply
	//AI after the draw pass, like the original's post-draw checks
	//AI lm 0x1ad8 -> 0x2547 -> showdown -> post-hand).
	void applyDeferred();
	//AI Apply the deferred outcome immediately when no presentation
	//AI is pending (e.g. stand with the dealer already >= 17 queues
	//AI no cards).
	void deferApply() { if (!_presActive) applyDeferred(); }
	//AI Hole reveal (lm 0x2547): BLOAD "C"+hole label+".PIX" and
	//AI PSET at the recorded hole position — the engine flips the
	//AI card in place (same position, no movement).
	void revealHole();
	//AI Insurance settlement (lm 0x2611 -> 0x2c94), runs at drain
	//AI after the reveal, before the showdown.
	void resolveInsurance();
	//AI Draw one card according to its presentation state: pres 0
	//AI skipped (queued), pres 1 the CARD.PIX slide diamond at the
	//AI animated position (only for the queue head), pres 2 the
	//AI landed card at its decoded (x, y).
	void drawPresCard(GraphicsManager &g, const Card &c, int hand, int index) const;
	//AI Showdown (lm 0x2994-0x2acc), all payouts 1:1 on the bet:
	//AI player bust -> money -= bet; dealer > 21 -> money += bet;
	//AI equal -> push; dealer == 21 -> money -= bet; player == 21 ->
	//AI money += bet; player > dealer -> money += bet; else money -= bet.
	void settle();
	//AI Split settlement (lm 0x2681-0x2929): each hand pays on
	//AI bet * 0.5 (RT3F_143 with DS:0x2026 = 0.5) because the split
	//AI path doubles the bet variable upfront (fn 171 = x2, lm 0x2ebb-0x2ec4).
	void settleSplit();
	//AI Post-hand (lm 0x2b2c-0x2d5a): money < 1 -> "   YOU'RE OUT!"
	//AI chain-back; deck counter > 40 (DS:0x1AE2) -> "   NEW DECK!"
	//AI and counter reset (lm 0x2bd8-0x2be4); then re-entry at
	//AI lm 0x297 (post-hand jump lm 0x2d5a) re-runs the entry checks.
	void postHand();
	//AI Chain back to LASTHALF.EXE (all chain sites RT3E_14 with
	//AI bx = 'LASTHALF.EXE' descriptor): sets room DS:0x1896 := 52
	//AI (const DS:0x1B24) before every chain-back (lm 0x518, 0x638,
	//AI 0x6dc, 0x2b72, 0x34f0) and hands the RND seed back to _gs.
	//AI The engine performs the actual room switch on kResult*.
	void chainBack(Result result);
	void setMessage(const char *msg) { _message = msg; }

	LH2State &_gs;
	//AI Graphics pointer for render() (setGraphics, not owned).
	GraphicsManager *_graphics = nullptr;

	Phase _phase = kPhaseInactive;
	Result _lastResult = kResultNone;
	Common::String _message;
	//AI Phase to return to when the quit query is answered 'N'
	//AI (requestQuit/playerAction('Q') remember it; original quit is
	//AI only reachable from the player prompt, lm 0x3437).
	Phase _quitReturnPhase = kPhaseInactive;

	//AI Money model (DS slots in the shared COMMON block, synced with
	//AI _gs at the session boundaries — see the class comment):
	int32 _playerMoney = 0;    //AI DS:0x18DE; loaded from _gs.money at
	//AI enterSession, stored back at chainBack; first visit sets 30
	//AI (lm 0x13b-0x177)
	int32 _houseBankroll = 0;  //AI DS:0x19A6 (BJ-private var); from the
	//AI chain string DS:0x1980, lm 0x51-0xcf. The chain string is EMPTY
	//AI at both LASTHALF chain sites (live DS verified, no writes exist),
	//AI so no compare matches and the bankroll stays untouched.
	int32 _ring = 0;           //AI DS:0x18D6 (shared); loaded from
	//AI _gs.ring at enterSession; BJ sets 1 on the session-win path
	//AI (lm 0x4d9), LASTHALF's chain-return promotes 1->2 (lm 0x59,
	//AI engine-side); ring == 2 at entry means "HOUSE IS BROKE!" (lm 0x68a).
	bool _firstVisit = false; //AI gate mirror: loaded from _gs.book == 6
	//AI (magic dollar page open) at enterSession — BJ's entry check
	//AI reads the shared book var DS:0x18AA (lm 0x13b-0x14a)
	bool _visited = false;    //AI DS:0x18DA mirror: loaded from
	//AI _gs.bjVisited at enterSession, set to 1 by the first-visit init

	int _bet = 0;           //AI DS:0x1BF0
	int _insuranceBet = 0;  //AI DS:0x22EA := bet * 0.5 (lm 0x3243-0x3246)
	int _insuranceFlag = 0; //AI DS:0x1D0E; 1 = dealer upcard ace (lm 0x1203)

	int _playerValue = 0;   //AI DS:0x1D12
	int _dealerValue = 0;   //AI DS:0x1D1A
	int _splitValue = 0;    //AI DS:0x1D16
	int _playerAces = 0;    //AI DS:0x1D22 (aces still counted as 11)
	int _dealerAces = 0;    //AI DS:0x1D1E
	int _splitAces = 0;

	//AI Per-rank draw counters, max 4 per rank (a 5th draw of a rank
	//AI redraws, lm 0x0f58-0x1170); index = rank (2..14).
	int _rankCount[15] = {};
	int _deckCounter = 0;   //AI DS:0x1D32; > 40 after showdown -> new deck

	//AI BJ's RND stream. BASCOM RND is the same 24-bit LCG as
	//AI LH2State::drawRoll (seed = seed * 0x000343FD + 0x001A9EC3
	//AI mod 2^24, result = seed / 2^24, step-then-use). The seed lives
	//AI in the shared DGROUP across the CHAIN, so enterSession re-syncs
	//AI it from _gs.rndSeed (the constructor-time copy would be stale
	//AI at entry) and chainBack stores it back — wire-in fix for the
	//AI former TODO.
	uint32 _rndSeed;

	Card _playerCards[8];
	Card _dealerCards[8];
	Card _splitCards[8];
	int _playerCount = 0;
	int _dealerCount = 0;
	int _splitCount = 0;
	bool _splitActive = false;
	bool _holeRevealed = false;
	bool _doubled = false;
	bool _insuranceTaken = false;

	//AI ----- slide animation state (user-approved design) -----
	PresEntry _presQueue[16];
	int _presCount = 0;     //AI entries queued
	int _presHead = 0;      //AI entry currently sliding
	int _presStep = 0;      //AI step within the current entry
	uint32 _presTick = 0;   //AI next step due time
	bool _presTickSet = false;
	bool _presActive = false;
	//AI Deferred outcome, applied by applyDeferred() at queue drain.
	//AI Paths never combine _defPhase with _defSettle/_defPostHand.
	bool _defActive = false;
	bool _defSetMsg = false;
	Common::String _defMsg;
	bool _defPrompt = false;
	bool _defReveal = false;
	bool _defInsurance = false;
	bool _defSettle = false;
	bool _defSettleSplit = false;
	bool _defPostHand = false;
	Phase _defPhase = kPhaseInactive; //AI kPhaseInactive = unchanged
};

} // End of namespace Lasthalf

#endif
