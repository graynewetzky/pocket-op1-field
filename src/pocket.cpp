// Made for OS 1.7.3. POCKET, phase 8.0 (the HELP sheet: hold the HELP key on any page; final polish and cleanup). Phase 7.4 (pattern editing tools: COPY, PASTE, CLEAR and a single UNDO over a bar, a lane or the pattern, on the EDIT page: white click). Phase 7.1 (a probability for every step, on the STEP FX page: Shift + orange click). Phases 6.1-6.2 (humanization on the groove page: white the timing, orange the velocity, orange click
// FIXED or LIVE). Phase 6.0: a groove layer and its page (Shift + white click). Phase 5.2: the tan click toggles the selected step. Phase 5.1: a pattern for every tape, kept on the disk. Phase 4: synchronized tape recording. Phase 3: patterns of 1 to 4 bars. Phase 2.1: a mute and a solo for every lane. Phase 2: eight lanes, four shown at a time in two banks. Phase 1.3: the octave keys locked on the page, nothing else about the octave. Phase 1: a one-bar, 16-step drum step sequencer, a level 5 sequencer of its own
// (docs/level-5.md). It changes no place of the firmware and names no address of it. Design: examples/pocket/ARCHITECTURE.md.
//
// What the owner meets: `pocket` at the end of the drum's list of sequencers. Chosen and switched on, its page shows four
// lanes (KICK, SNARE, CL HAT, OP HAT, PERC 1, PERC 2, DRUM 7, DRUM 8) of 16 steps, four at a time: lanes 1 to 4, or 5 to 8, whichever holds
// the selected lane (the dark blue knob selects among all eight and the bank follows). All eight play whatever is shown. On the drum, while the page is on the screen:
//   * keys 0 to 15 (the 16 leftmost, black keys too) toggle the selected lane's steps and sound nothing; keys 16 to 23 do nothing;
//   * dark blue click: learn. The next key pressed becomes the selected lane's drum key (it sounds, as a preview); no step changes;
//   * Shift + white click (phase 6.0): the groove page, and back. There the dark blue knob picks the preset, the tan knob sets the
//     intensity (0 to 100 % in 5 % steps); white the timing humanization, orange the velocity humanization (0 to 100 % in 5 %
//     steps), orange click FIXED or LIVE (phases 6.1-6.2); keys play the drum; T2, T3, Shift + T2 as ever;
//   * Shift + orange click (phase 7.1): the STEP FX page, and back. There the dark blue knob selects the lane, the tan knob the step
//     (Shift + tan: the bar), the white knob the selected step's probability (0 to 100 % in 5 % steps, 100 % by default); the
//     orange knob is unused; keys play the drum; T2, T3, Shift + T2 as ever;
//   * white click (phase 7.4): the EDIT page, and back. There the dark blue knob picks the scope (BAR: the eight lanes of one stored
//     bar; LANE: one lane in all four stored bars; PATTERN: all 512 steps), the tan knob the target bar or lane, the white knob the
//     action (COPY, PASTE, CLEAR, UNDO) and an orange click runs it: COPY at once, the others after a second orange click that
//     confirms (any turn, or the white click, cancels). Whole steps are copied (on, velocity, microtiming, probability), nothing
//     of the lanes, groove, humanization or length. One clipboard and one undo (the last paste or clear), in memory only: a step
//     edit or another tape's pattern drops the undo, another tape's pattern drops the clipboard; keys play the drum; T2, T3 as ever;
//   * tan click (phase 5.2): the selected step of the selected lane in the edited bar on or off, as its step key does (silent);
//   * dark blue turn: lane; tan turn: step; white turn: the step's microtiming (-12 to +12 pulses); orange turn: its velocity
//     (1 to 127); Shift + white: the lane's swing (0 to 12 pulses on odd sixteenths); Shift + orange: the lane's offset (-24 to +24);
//   * T2 plays from the bar's start; T3 stops;
//   * the octave keys (plain or with Shift) do nothing on the page, and work as usual on every other page. The stock drum
//     engine applies the unit's octave to every note, POCKET's too (FEASIBILITY.md, "Phase 1.1"), and no documented call
//     reads or sets it: POCKET only keeps the keys from moving it while its page is up. Learned notes are never changed.
//   * Shift + dark blue click: mute the selected lane; Shift + tan click: solo it. Several lanes may be muted or soloed. A lane
//     plays when it is not muted and, if any lane is soloed, is soloed itself (mute wins over solo; a muted soloed lane is
//     silent). The states filter the schedule as it is built, so the pattern, the keys and every value are untouched, a lane
//     sharing a drum key with a silent one is not merged with it, and notes already sounding end at their own pulse.
//   * Shift + dark blue turn: the pattern's length, 1 to 4 bars; Shift + tan turn: the bar the step keys and knobs edit. A shorter
//     length hides the later bars without clearing them; a longer one brings them back. Drum keys, swing, offset, mute and solo
//     are the lane's, for every bar. The edited bar never follows the playhead; the grid shows the playhead only on the bar playing.
//   * Shift + T2: arm (or disarm) the next tape start. The next tape start (native REC + PLAY, or PLAY) seen as the clock
//     turning to the tape's (docs/level-5.md, `clock`) starts a tape session: the pattern plays from bar 1, pulse 0, with the
//     start compensation, whatever it was doing. The tape stopping (the clock leaving the tape's) ends the session and stops
//     POCKET. Arming is one-shot, so playing the recorded tape back later does not start POCKET again (no doubled drums). A
//     tape jump (the firmware's `jumped`) during a session starts the pattern again at bar 1. Mute and solo pick the lanes
//     recorded. In a session T2 is ignored and T3 ends POCKET's part (the tape goes on). T3 and `run` disarm. This is
//     VELOCITY's one-shot arming, proven there on hardware, reused.
// Off the page (or on the synth) keys play as usual.
//   * Phase 5.1: every tape has its own pattern: all 512 steps (hidden bars too), the eight lanes' keys, swing, offset, mute and
//     solo, the length, the selected lane and the edited bar, saved in the pack's folder (user/pf/pocket/) under an id the tape
//     keeps, about 2 seconds after the last change (at most 10 seconds into a run of changes), and restored whenever the tape is
//     loaded, before the page or the keys act. A new tape starts empty. Playback and tape arming are never saved: POCKET always
//     comes back stopped. "ID WAIT": saved, but the unit has not yet saved the tape with its id; "ID LOCK": the tape's id is in
//     doubt, and Shift + tan click twice gives the tape a copy of its own (the persistence section below; STATUS.md "Phase 5.1").
//
// Rules the code keeps:
//   * Only the frame function edits the pattern. `key` and the input function hand it requests (a queue, counters); `tick`
//     only reads the schedule the frame function built and published (one pointer, swapped inside op1f_mask).
//   * The schedule holds every active step of all four bars (hidden bars too) of every sounding lane with a drum key, at
//       t = step x 24 + (odd step ? swing : 0) + lane offset + step micro   (step 0 to 63, all bars in a row; -36 <= t < 1572),
//     sorted by t and tagged with the step's bar (phase 6.0's groove and phase 6.2's humanization move t and the velocity as it
//     is built, within the same -36 ... +48: groove_time, hit_time). It does not depend on the length, so a length change needs no rebuild.
//   * Tick plays bar b, pulse q (0 to 383). It plays the hits at t = b x 384 + q of bar b, of bar b - 1 (pushed late across the
//     bar line) and of bar b + 1 (pulled early) unless b is the last bar. Whether b is the last bar is decided at pulse
//     DECIDE (348), before any hit can be pulled early across its end, from the length the frame function asks for: a length
//     change takes effect at the next bar line (at the one after, if made in a bar's last 36 pulses). After the last bar
//     comes bar 1: bar 1's hits pulled before its start (EARLY) play in the last bar's tail, and the last bar's hits pushed past
//     its end (LATE) play in bar 1's head.
//   * Start: playback starts at bar 1, pulse 0; the EARLY hits are also played on pulse 0 (start compensation: late by their
//     offset, never lost), and LATE hits are skipped in the first bar (they belong to a bar before the start).
//   * Within one pulse the note-offs due come first, then the note-ons in lane order. Two hits of one drum key on one pulse are
//     one hit (the higher velocity; equal: the lower lane), merged as the pulse is played. A drum key still sounding from an
//     earlier pulse is ended just before it is struck again. Each hit lasts GATE pulses (counted in pulses played) unless struck again sooner.
//   * Who sounds a note is kept: owner[note] is none, live (a key played by hand) or play (the pattern). A note-off is only
//     sent for a note-on the base took, by the side that owns it. A hit on a note held live is skipped and counted.
//   * The position comes from the base's `count`: pulses missed (the count moved by 2 to GAP_MOST) are played late, in order;
//     a larger jump or a count that went back starts the pattern again at bar 1 (counted). Stop (T3) ends every note of the pattern at once.
//     `run` forgets everything; the base ends what is left sounding.
//   * Nothing logs, allocates, divides or blocks in key, tick, run or the input function. op1f_mask sections copy a few words.

#include "build_r6e_card.h"

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef signed char s8;

enum { LANES = 8, STEPS = 16, STEP_PULSES = 24, LOOP = 384, BARS_MOST = 4, ALL_STEPS = STEPS * BARS_MOST, DRUM = 1, KEYS = 24, SOURCES = 2 };   // LOOP: one bar's pulses
enum { MICRO_MOST = 12, OFFSET_MOST = 24, SWING_MOST = 12, VEL_DEFAULT = 100, GATE = 23, GAP_MOST = 24 };
enum { HITS = LANES * ALL_STEPS, EARLY_MOST = 2 * LANES, PULSE_MOST = 2 * LANES, LATE_MOST = 2 * LANES, VOICES = 16, QUEUE = 32 };
enum { EDGE = MICRO_MOST + OFFSET_MOST, DECIDE = LOOP - EDGE, SLOTS = LOOP * BARS_MOST + 2 * EDGE, LIST_MOST = PULSE_MOST + EARLY_MOST + LATE_MOST };   // t + EDGE: a slot
enum { OWN_NONE = 0, OWN_LIVE = 1, OWN_PLAY = 2 };
enum { HELD_NONE = 0, HELD_LIVE = 1, HELD_STEP = 2, HELD_LEARN = 3, HELD_QUIET = 4 };
enum { TR_STOP = 0, TR_PLAY = 1 };
enum { RQ_TOGGLE = 1, RQ_LEARN = 2 };
enum { KEY_HELP = 0, KEY_T1 = 6, KEY_T4 = 9, HELP_MOST = 5, KEY_OCT_DOWN = 36, KEY_OCT_UP = 37, KEY_T2 = 7, KEY_T3 = 8, CLICK_BLUE = 54, CLICK_TAN = 55, CLICK_WHITE = 56, CLICK_ORANGE = 57 };
enum { FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, TICK_LEVEL_5 = 32, KEY_LEVEL_5 = 32, ASK = 0, PERIOD_FRAMES = 256, LOG_MOST = 64, MSG_MS = 1500 };

static const char LOG_FILE[] = "op1f/pocket.cpp";               // the log shows "pocket"
static const char* const LANE_NAME[LANES] = { "KICK", "SNARE", "CL HAT", "OP HAT", "PERC 1", "PERC 2", "DRUM 7", "DRUM 8" };

extern "C" const Op1fCard op1f_card_pocket OP1F_NAMED("op1f_card_pocket");

// ---------------------------------------------------------------- the pattern (the frame function's alone)

struct Step { u8 on, vel; s8 micro; u8 cut; };   // cut: the probability is 100 - 5 x cut % (0: always plays; 20: never)
struct Lane { u8 note1, key1, swing, mute, solo; s8 offset; Step steps[ALL_STEPS]; };   // note1, key1: the learned note and key + 1; 0 none; steps: bar x 16 + step
static Lane lanes[LANES];

// ---------------------------------------------------------------- the schedule

struct Hit { u8 note, vel, bar, lane, step, prob; };              // bar: the bar of the step it comes from; step 0 to 15; prob: the probability in % (100: always)
struct Sched {
    u32 n, cycle;                                                // cycle: the pattern cycle whose humanization it holds (LIVE; 0 otherwise)
    u16 first[SLOTS + 1];                                        // hits at t: hits[first[t + EDGE]] to hits[first[t + EDGE + 1] - 1]
    Hit hits[HITS];
};
static Sched sched[2];
static Sched* volatile live_sched;                               // published: tick reads it inside op1f_mask only
static Sched* volatile next_sched;                               // LIVE: the next cycle's, built ahead by the frame function; tick takes it at the loop's end

static int raw_time(const Lane* l, u32 s) {                       // s: 0 to 63, the bars in a row
    return (int)(s * (u32)STEP_PULSES) + ((s & 1u) ? (int)l->swing : 0) + (int)l->offset + (int)l->steps[s].micro;
}

// Whether lane l sounds: not muted, and soloed if any lane is soloed (a muted lane never sounds, soloed or not).
static u32 lane_plays(const Lane* ls, u32 l) {
    u32 any = 0;
    for (u32 i = 0; i < (u32)LANES; ++i) if (ls[i].solo) any = 1;
    return (!ls[l].mute && (!any || ls[l].solo)) ? 1u : 0u;
}

static u32 bar_of(u32 s) { return s >> 4; }

// ---------------------------------------------------------------- the groove (phase 6.0)
// A layer applied as the schedule is built, never to the pattern: each hit's time and velocity are moved by its lane's role and its
// step's place in the bar, scaled by the intensity (0 to 100 %). The roles are the lane labels: KICK, SNARE, CL HAT (hats), OP HAT,
// PERC 1-2 (percussion) and DRUM 7-8 (generic: the preset's swing only). The places: beat 1 (step 1), beat 3 (step 9), the
// backbeats (5, 13), the eighth offbeats in two sets (3, 11 and 7, 15), the "e" sixteenths (2, 6, 10, 14) and the "a" sixteenths
// (4, 8, 12, 16). STRAIGHT or 0 % is no groove at all: the schedule is built exactly as before (raw_time, the stored velocity).
//   * swing: a preset has a swing in pulses at 100 % (scaled by the intensity). A lane's odd steps are delayed by the larger of the
//     lane's own swing and the preset's, never by both added up;
//   * timing: the step-varying part (swing + microtiming + groove) is held to -20 ... +27 pulses (less than two steps apart, so a
//     lane never puts more than two hits on one pulse, as before), then the lane offset is added and the whole held to -36 ... +48
//     pulses (the range manual timing already had: the scheduler's early and late windows are unchanged);
//   * velocity: stored velocity x (100 + (preset % - 100) x intensity) / 100, held to 1 ... 127.
// Nothing is added or removed: the schedule holds the same hits; mute and solo filter lanes as before.
enum { G_PRESETS = 7, G_ROLES = 6, G_PLACES = 7, G_INT_MOST = 100, G_INT_STEP = 5, G_V_LO = -20, G_V_HI = 27, G_D_HI = 48 };
enum { R_KICK = 0, R_SNARE = 1, R_HAT = 2, R_OHAT = 3, R_PERC = 4, R_GEN = 5 };
static const u8 LANE_ROLE[LANES] = { R_KICK, R_SNARE, R_HAT, R_OHAT, R_PERC, R_PERC, R_GEN, R_GEN };
static const u8 STEP_PLACE[STEPS] = { 0, 5, 3, 6, 2, 5, 4, 6, 1, 5, 3, 6, 2, 5, 4, 6 };   // 0 beat 1, 1 beat 3, 2 backbeat, 3 off A, 4 off B, 5 e, 6 a
static const char* const G_NAME[G_PRESETS] = { "STRAIGHT", "BASEMENT", "DETROIT", "QUEENS", "DUSTY", "DRUNK", "LIVE" };
static const u8 G_SWING[G_PRESETS] = { 0, 2, 4, 3, 5, 6, 1 };     // pulses at 100 %: 50, 54, 58, 56, 60, 62, 52 % (a sixteenth pair is 48 pulses)
struct GRule { s8 dt[G_PLACES]; u8 vel[G_PLACES]; };            // pulses at 100 % (+ later); velocity % at 100 %; places as STEP_PLACE
#define G_FLAT { { 0, 0, 0, 0, 0, 0, 0 }, { 100, 100, 100, 100, 100, 100, 100 } }
static const GRule G_RULE[G_PRESETS][G_ROLES] = {
    { G_FLAT, G_FLAT, G_FLAT, G_FLAT, G_FLAT, G_FLAT },                                                        // STRAIGHT
    { { { 0, 0, 1, 1, 1, 2, 2 }, { 112, 108, 100, 104, 104, 96, 96 } },                                       // BASEMENT: kick, firm
      { { 3, 3, 5, 3, 3, 4, 4 }, { 100, 100, 110, 82, 82, 76, 76 } },                                         //   snare, late backbeat
      { { 1, 1, 2, 3, 4, 4, 5 }, { 104, 100, 96, 90, 86, 76, 72 } },                                          //   hats, loose
      { { 1, 1, 2, 3, 3, 4, 4 }, { 100, 100, 96, 94, 92, 86, 86 } },
      { { 1, 1, 2, 2, 2, 3, 3 }, { 100, 100, 100, 96, 96, 90, 90 } }, G_FLAT },
    { { { 0, -2, 0, -3, 2, -5, 6 }, { 110, 104, 100, 100, 96, 92, 104 } },                                    // DETROIT: kick, displaced syncopations
      { { 6, 6, 8, 5, 7, 6, 4 }, { 100, 100, 112, 80, 84, 72, 78 } },                                         //   snare, late
      { { -2, -1, -2, 5, 2, 3, -1 }, { 100, 96, 92, 112, 80, 70, 96 } },                                      //   hats, uneven accents
      { { -1, -1, 0, 4, 2, 2, 0 }, { 100, 100, 96, 108, 90, 84, 94 } },
      { { 2, 1, 3, -2, 4, 3, -3 }, { 100, 96, 104, 92, 100, 86, 92 } }, G_FLAT },
    { { { 0, 0, 0, 0, 1, 1, 1 }, { 116, 112, 104, 108, 104, 98, 100 } },                                      // QUEENS: kick, tight and punchy
      { { 2, 2, 2, 2, 2, 2, 2 }, { 104, 104, 114, 86, 86, 80, 80 } },                                         //   snare, a small drag
      { { 0, 0, 1, 1, 1, 2, 2 }, { 108, 104, 100, 96, 96, 84, 84 } },
      { { 0, 0, 1, 1, 1, 2, 2 }, { 104, 104, 100, 100, 100, 92, 92 } },
      { { 0, 0, 1, 1, 1, 1, 1 }, { 104, 104, 104, 98, 98, 92, 92 } }, G_FLAT },
    { { { 2, 2, 3, 3, 3, 4, 4 }, { 100, 98, 94, 96, 96, 90, 90 } },                                           // DUSTY: everything laid back, softer
      { { 5, 5, 6, 5, 5, 5, 5 }, { 94, 94, 100, 80, 80, 74, 74 } },
      { { 3, 3, 4, 5, 6, 6, 7 }, { 92, 90, 88, 86, 82, 76, 72 } },
      { { 3, 3, 4, 4, 5, 5, 5 }, { 92, 92, 90, 90, 88, 84, 84 } },
      { { 3, 3, 4, 4, 4, 5, 5 }, { 94, 94, 92, 90, 90, 86, 86 } }, G_FLAT },
    { { { 0, -6, 3, -4, 7, -8, 8 }, { 118, 96, 104, 90, 112, 84, 108 } },                                     // DRUNK: push and pull, uneven
      { { 9, 6, 10, -3, 8, 5, -4 }, { 96, 104, 116, 72, 88, 64, 84 } },
      { { -4, 5, -3, 8, -2, 9, -6 }, { 116, 80, 104, 92, 72, 64, 100 } },
      { { -3, 4, -2, 6, -1, 7, -4 }, { 110, 86, 100, 96, 80, 74, 96 } },
      { { 4, -5, 6, -3, 5, -6, 7 }, { 100, 88, 110, 84, 104, 76, 96 } }, G_FLAT },
    { { { 0, 1, 1, 1, 0, 2, 1 }, { 110, 104, 100, 102, 100, 94, 96 } },                                       // LIVE: small, natural
      { { 1, 1, 2, 1, 2, 2, 1 }, { 96, 96, 110, 78, 80, 70, 72 } },
      { { 0, 0, 1, 2, 1, 2, 1 }, { 108, 104, 98, 94, 92, 82, 84 } },
      { { 0, 0, 1, 2, 1, 2, 1 }, { 104, 102, 98, 96, 94, 88, 88 } },
      { { 0, 1, 1, 1, 1, 2, 1 }, { 102, 100, 100, 96, 96, 90, 90 } }, G_FLAT },
};
#undef G_FLAT
struct Groove { u32 on, preset, inten, swing; };                  // on: a preset other than STRAIGHT at more than 0 %
static u32 g_scale(u32 mag, u32 pct) { return (mag * pct * 2621u + 131072u) >> 18; }   // mag x pct / 100, rounded (no division)
static int g_signed(int v, u32 pct) { return v < 0 ? -(int)g_scale((u32)-v, pct) : (int)g_scale((u32)v, pct); }
static int g_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static void groove_make(Groove* g, u32 preset, u32 inten) {
    g->preset = preset < (u32)G_PRESETS ? preset : 0u;
    g->inten = inten > (u32)G_INT_MOST ? (u32)G_INT_MOST : inten;
    g->on = (g->preset && g->inten) ? 1u : 0u;
    g->swing = g->on ? g_scale(G_SWING[g->preset], g->inten) : 0u;
}
// The groove's timing change of a step at the intensity (pulses; swing not included).
static int groove_dt(const Groove* g, u32 lane, u32 s) { return g_signed(G_RULE[g->preset][LANE_ROLE[lane]].dt[STEP_PLACE[s & 15u]], g->inten); }
// The velocity factor in % at the intensity (100: unchanged).
static u32 groove_pct(const Groove* g, u32 lane, u32 s) { return (u32)(100 + g_signed((int)G_RULE[g->preset][LANE_ROLE[lane]].vel[STEP_PLACE[s & 15u]] - 100, g->inten)); }
// The time of step s of lane `lane` with the groove alone (phase 6.0): raw_time when there is no groove.
static int groove_time(const Lane* l, u32 lane, u32 s, const Groove* g) {
    if (!g->on) return raw_time(l, s);
    u32 sw = (s & 1u) ? (l->swing > g->swing ? (u32)l->swing : g->swing) : 0u;
    int v = g_clamp((int)sw + (int)l->steps[s].micro + groove_dt(g, lane, s), G_V_LO, G_V_HI);
    return (int)(s * (u32)STEP_PULSES) + g_clamp(v + (int)l->offset, -EDGE, G_D_HI);
}
static u32 groove_vel(const Lane* l, u32 lane, u32 s, const Groove* g) {
    u32 vel = l->steps[s].vel;
    if (g->on) vel = g_scale(vel, groove_pct(g, lane, s));
    return vel < 1u ? 1u : vel > 127u ? 127u : vel;
}

// ---------------------------------------------------------------- humanization (phases 6.1-6.2)
// A second layer of the schedule build, over the manual timing and the groove, never in the pattern. Every hit gets a timing and a
// velocity draw of its own, from a hash of the tape's seed, the cycle, the lane and the step (0 to 63: bar and step), so a hit's
// variation never depends on another hit, on mute or solo, or on the page. Timing and velocity are separate draws. Each draw is
// triangular (the sum of two 16-bit halves), most often near 0:
//   * timing: up to +-6 pulses at 100 % (a quarter of a sixteenth), the limit scaled by the amount (in 1/256 pulse; each draw
//     rounded to whole pulses, so the spread grows smoothly: +-3 at 50 %, and at 10 % only the rare draw reaches 1 pulse),
//     added to the step-varying part before the groove's clamps (-20 ... +27, then -36 ... +48 with the offset: the envelope and
//     the scheduler's capacity are unchanged). In LIVE, a hit's time in cycles after the first stays on the side of each bar line
//     its cycle-0 (FIXED) time is on (held at the line), so a schedule swap at the loop's end never plays a hit twice or drops one;
//   * velocity: up to +-15 % of the hit's velocity after the groove at 100 % (+-19 at 127), held to 1 ... 127.
// FIXED: the draws of cycle 0, the same every pass. LIVE: the draws of the cycle being played; the frame function builds the next
// cycle's schedule ahead and tick takes it at the loop's end; a cycle comes back to 0 whenever POCKET is stopped.
// 0 % timing and 0 % velocity is no humanization at all: groove_time and groove_vel, exactly phase 6.0.
enum { H_T_MOST = 6, H_V_PCT = 15, H_MOST = 100, H_STEP = 5, H_FIXED = 0, H_LIVE = 1 };
struct Hum { u32 tq, tmax, vamt, seed, cycle; };                   // the timing limit in 1/256 pulse and in whole pulses; the velocity amount %; the draws' seed and cycle
static void hum_make(Hum* h, u32 htime, u32 hvel, u32 mode, u32 seed, u32 cycle) {
    h->tq = g_scale((u32)H_T_MOST * 256u, htime > (u32)H_MOST ? (u32)H_MOST : htime);
    h->tmax = (h->tq + 128u) >> 8;
    h->vamt = hvel > (u32)H_MOST ? (u32)H_MOST : hvel;
    h->seed = seed;
    h->cycle = mode == (u32)H_LIVE ? cycle : 0u;
}
static u32 mix32(u32 x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static u32 hum_hash(const Hum* h, u32 lane, u32 s, u32 kind) { return mix32(mix32(h->seed ^ mix32(h->cycle + 0x9e3779b9u)) ^ ((lane << 8) | (s << 1) | kind)); }
// A triangular draw out of 32 bits: (the sum of its two 16-bit halves, -1 ... +1) x mag (in 1/256), rounded to a whole number.
static int hum_tri(u32 x, u32 mag) {
    int d = (int)(x & 0xffffu) + (int)(x >> 16) - 65535;
    int r = (int)(((u32)(d < 0 ? -d : d) * mag + 8388608u) >> 24);
    return d < 0 ? -r : r;
}
static int hum_dt(const Hum* h, u32 lane, u32 s) { return h->tq ? hum_tri(hum_hash(h, lane, s, 0u), h->tq) : 0; }
static u32 hum_vmag(u32 vel, u32 amt) { return (vel * amt * (u32)H_V_PCT * 6711u) >> 18; }   // vel x amt % x 15 % in 1/256 (no division)
static int hum_dv(const Hum* h, u32 lane, u32 s, u32 vel) { u32 m = h->vamt ? hum_vmag(vel, h->vamt) : 0u; return m ? hum_tri(hum_hash(h, lane, s, 1u), m) : 0; }

// The time of step s of lane `lane` with the groove and a timing draw of `dt` pulses.
static int hum_time(const Lane* l, u32 lane, u32 s, const Groove* g, int dt) {
    u32 sw = (s & 1u) ? (g->on && g->swing > (u32)l->swing ? g->swing : (u32)l->swing) : 0u;
    int v = g_clamp((int)sw + (int)l->steps[s].micro + (g->on ? groove_dt(g, lane, s) : 0) + dt, G_V_LO, G_V_HI);
    return (int)(s * (u32)STEP_PULSES) + g_clamp(v + (int)l->offset, -EDGE, G_D_HI);
}
// The time of step s of lane `lane`, groove and humanization included. FIXED (and LIVE's cycle 0) is the reference: a later LIVE
// cycle's time is held on the reference's side of each bar line around the step (at the line), so every cycle's schedule agrees on
// which side of the loop's end a hit plays, whatever the length.
static int hit_time(const Lane* l, u32 lane, u32 s, const Groove* g, const Hum* h) {
    if (!h->tq) return groove_time(l, lane, s, g);
    int t = hum_time(l, lane, s, g, hum_dt(h, lane, s));
    if (!h->cycle) return t;
    Hum r = *h;
    r.cycle = 0;
    int t0 = hum_time(l, lane, s, g, hum_dt(&r, lane, s));
    int b0 = (int)(bar_of(s) * (u32)LOOP), b1 = b0 + LOOP;
    if (t0 >= b0) { if (t < b0) t = b0; } else if (t >= b0) t = b0 - 1;
    if (t0 < b1) { if (t >= b1) t = b1 - 1; } else if (t < b1) t = b1;
    return t;
}
static u32 hit_vel(const Lane* l, u32 lane, u32 s, const Groove* g, const Hum* h) {
    u32 vel = groove_vel(l, lane, s, g);
    if (!h->vamt) return vel;
    int v = (int)vel + hum_dv(h, lane, s, vel);
    return v < 1 ? 1u : v > 127 ? 127u : (u32)v;
}

// ---------------------------------------------------------------- probability (phase 7.1)
// A step with a probability below 100 % is in the schedule like any other; tick decides, as the hit comes due, whether it sounds.
// The decision is a draw from a hash of the tape's seed, the pass (the cycle: 0 at every start or restart, then one more at each
// loop end) the step belongs to (a hit pulled before its bar line or pushed past the loop's end is still its own pass's), and the
// step's lane, bar and step: it depends on nothing else (not on mute, solo, other steps'
// probabilities, humanization or the page), so a step's decisions repeat exactly after a restart and differ from pass to pass. The
// draw is a number 0 to 99 and the step sounds when it is below the probability: 100 % always sounds, 0 % never, and raising the
// probability only ever adds passes. Nothing here changes the step, and the pattern is never touched.
static u32 prob_draw(u32 seed, u32 cycle, u32 lane, u32 bar, u32 step) {
    u32 x = mix32(mix32(seed ^ 0x2545f491u) ^ mix32(cycle + 0x1b873593u));
    x = mix32(x ^ ((lane << 12) | (bar << 8) | step));
    return ((x >> 16) * 100u) >> 16;                           // 0 to 99, no division
}
static u32 prob_keep(const Hit* h, u32 seed, u32 cycle) {
    if (h->prob >= 100u) return 1u;                            // the default: as before, no draw
    if (!h->prob) return 0u;
    return prob_draw(seed, cycle, h->lane, h->bar, h->step) < (u32)h->prob ? 1u : 0u;
}
// Keeps the hits of list[0..n) that sound; returns how many (order kept).
static u32 prob_filter(Hit* list, u32 n, u32 seed, u32 cycle) {
    u32 k = 0;
    for (u32 i = 0; i < n; ++i) if (prob_keep(&list[i], seed, cycle)) list[k++] = list[i];
    return k;
}

// Builds the schedule of a pattern: a stable counting sort by slot in two passes over the steps (no merging here: tick merges
// a pulse's hits as it plays them). At most HITS + SLOTS steps of work; no division (the frame function).
static void build_schedule(Sched* out, const Lane* ls, const Groove* g, const Hum* h) {
    for (u32 p = 0; p <= (u32)SLOTS; ++p) out->first[p] = 0;
    for (u32 pass = 0; pass < 2u; ++pass) {
        if (pass == 1u) {                                        // counts into starts
            for (u32 p = 1; p <= (u32)SLOTS; ++p) out->first[p] = (u16)(out->first[p] + out->first[p - 1u]);
        }
        for (u32 l = 0; l < (u32)LANES; ++l) {                  // lane by lane, step by step: the order within a slot is the lanes'
            const Lane* ln = &ls[l];
            if (!ln->note1 || !lane_plays(ls, l)) continue;       // no drum key, muted or out-soloed: the lane plays nothing (and merges with nothing)
            for (u32 s = 0; s < (u32)ALL_STEPS; ++s) {
                if (!ln->steps[s].on) continue;
                u32 slot = (u32)(hit_time(ln, l, s, g, h) + EDGE);
                if (pass == 0u) { ++out->first[slot + 1u]; continue; }
                u32 vel = hit_vel(ln, l, s, g, h);
                Hit* h = &out->hits[out->first[slot]++];
                h->note = (u8)(ln->note1 - 1u);
                h->vel = (u8)vel;
                h->bar = (u8)bar_of(s);
                h->lane = (u8)l;
                h->step = (u8)(s & 15u);
                h->prob = (u8)(100u - 5u * ln->steps[s].cut);
            }
        }
    }
    for (u32 p = (u32)SLOTS; p > 0u; --p) out->first[p] = out->first[p - 1u];   // each start moved on by its count: back
    out->first[0] = 0;
    out->n = out->first[SLOTS];
    out->cycle = h->cycle;
}

// ---------------------------------------------------------------- shared words

static volatile u32 transport, restart;                         // the input function's (and run's; tick's at a tape start or stop)
static volatile u32 persist_ready;                               // the frame function's: key and input act only once the tape's pattern is restored
static volatile u32 tape_lock_pub, split_clicks;                 // the frame function's: why the page is locked (0: not locked); the input function's: Shift + tan clicks while locked
static volatile u32 tape_armed, tape_session, arm_toggles;      // armed for the next tape start; a tape session runs; Shift + T2 presses
static volatile u32 tape_starts, tape_stops, sessions, tape_jumps;   // tick's counters
static volatile u32 shown_where, shown_how;                     // `shown`'s
static volatile u32 sel_lane_pub;                               // the frame function's: the lane the step keys toggle
static volatile u32 learn_wait;                                 // lane + 1 waiting for a key; set by the input function, ended by `key` or the frame
static volatile u32 learn_held;                                 // `key`'s: the learned key's place + 1 while it is down
static volatile u32 click_mute, click_solo, click_step;          // the input function's: Shift + dark blue and Shift + tan clicks; plain tan clicks
static volatile u32 click_groove, turn_gpreset, turn_gint;       // the input function's: Shift + white clicks (the groove page); its turns (phase 6.0)
static volatile u32 groove_view, fx_view;                        // the frame function's: the groove page, the STEP FX page is up
static volatile u32 turn_prob, click_fx;                         // the input function's: the STEP FX page's white turns and Shift + orange clicks (phase 7.1)
static volatile u32 help_open, help_page;                       // the input function's (phase 8.0): the HELP key is held; the sheet's page (a knob turn moves it; never saved)
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static void help_set(u32 v) { u32 was = op1f_mask(); help_open = v; help_page = 0; op1f_unmask(was); }
static volatile u32 edit_view;                                   // the frame function's: the EDIT page is up (phase 7.4)
static volatile u32 turn_escope, turn_etarget, turn_eact, click_eexec, click_edit;   // the input function's: the EDIT page's dark blue, tan and white turns, its orange clicks, the white clicks that open and close it
static volatile u32 prob_seed, prob_off;                         // the frame function's: the tape's seed; tick's: hits a probability kept silent
static volatile u32 turn_htime, turn_hvel, click_hmode;          // the input function's: the groove page's white and orange turns, orange clicks (phases 6.1-6.2)
static volatile u32 hum_live_pub;                                // the frame function's: LIVE humanization is on (tick counts a missing next cycle)
static volatile u32 cycles_new, cycles_same;                     // tick's: LIVE cycles taken at the loop's end; loop ends with no next cycle ready
static volatile u32 turn_lane, turn_step, turn_micro, turn_vel, turn_swing, turn_offset, turn_len, turn_bar;   // the input function's: detents
static volatile u32 bars_want = 1, sel_bar_pub;                 // the frame function's: the length asked for (1 to 4), the bar the step keys edit
static volatile u32 loop_pos, play_bar, ticks_total;            // tick's: the pulse within the bar playing, and that bar
// counters (inside op1f_mask sections, read by the frame function)
static volatile u32 hits_played, refused, collisions, merged_live, merged_play, voice_full, gaps, resyncs, late_skipped, comp_played, q_lost, pulse_cut;

struct Req { u8 kind, lane, a, b; };
static Req queue[QUEUE];
static volatile u32 q_head, q_tail;                             // `key` writes the head, the frame function the tail

static volatile u32 oct_taken;                                  // the input function's: bit 0 key 36, bit 1 key 37, whose down it took

static void q_push(u32 kind, u32 lane, u32 a, u32 b) {          // inside op1f_mask
    if (q_head - q_tail >= (u32)QUEUE) { ++q_lost; return; }
    Req* r = &queue[q_head & ((u32)QUEUE - 1u)];
    r->kind = (u8)kind; r->lane = (u8)lane; r->a = (u8)a; r->b = (u8)b;
    ++q_head;
}

// ---------------------------------------------------------------- notes

struct Voice { u8 used, note; u32 end, serial; };                 // end: the pulse serial at which its note-off is due
static u8 owner[128];
static Voice voices[VOICES];
struct Held { u8 kind, note1, snd; };
static Held held[SOURCES][KEYS];

static struct { u32 have, expected, pos, bar, q, pass, prev, wrap_next, serial, seen_restart, clock_seen, cycle; } tk;   // tick's (run resets it); pos = bar x 384 + q; cycle: the pass since the start

// Ends every note the pattern sounds. From tick, the input function or run's caller.
static void release_voices() {
    u8 list[VOICES];
    u32 n = 0;
    u32 was = op1f_mask();
    for (u32 v = 0; v < (u32)VOICES; ++v)
        if (voices[v].used) {
            list[n++] = voices[v].note;
            voices[v].used = 0;
            if (owner[voices[v].note] == (u8)OWN_PLAY) owner[voices[v].note] = OWN_NONE;
        }
    op1f_unmask(was);
    for (u32 i = 0; i < n; ++i)
        if (!op1f_note_off(&op1f_card_pocket, list[i], 0)) { u32 w = op1f_mask(); ++refused; op1f_unmask(w); }
}

// One hit: the pattern strikes `note` at pulse p.
static void start_hit(u32 note, u32 vel) {
    u32 end = tk.serial + (u32)GATE;
    u32 retrig = 0, slot = VOICES;
    u32 was = op1f_mask();
    u32 o = owner[note];
    if (o == (u32)OWN_LIVE) { ++collisions; op1f_unmask(was); return; }   // held by hand: the hand wins
    if (o == (u32)OWN_PLAY) {
        u32 v = 0;
        while (v < (u32)VOICES && !(voices[v].used && voices[v].note == note)) ++v;
        if (v < (u32)VOICES && voices[v].serial == tk.serial) { ++merged_live; op1f_unmask(was); return; }   // struck already this pulse
        if (v < (u32)VOICES) voices[v].used = 0;
        owner[note] = OWN_NONE;
        retrig = 1;                                              // still sounding from an earlier pulse: ended first
    }
    for (u32 v = 0; v < (u32)VOICES; ++v) if (!voices[v].used) { slot = v; break; }
    if (slot == (u32)VOICES) { ++voice_full; op1f_unmask(was); if (retrig && !op1f_note_off(&op1f_card_pocket, note, 0)) { was = op1f_mask(); ++refused; op1f_unmask(was); } return; }
    owner[note] = OWN_PLAY;
    voices[slot].used = 1;
    voices[slot].note = (u8)note;
    voices[slot].end = end;
    voices[slot].serial = tk.serial;
    op1f_unmask(was);
    if (retrig && !op1f_note_off(&op1f_card_pocket, note, 0)) { was = op1f_mask(); ++refused; op1f_unmask(was); }
    if (op1f_note_on(&op1f_card_pocket, note, vel, 0)) {
        was = op1f_mask(); ++hits_played; op1f_unmask(was);
    } else {
        was = op1f_mask();
        ++refused;
        voices[slot].used = 0;
        if (owner[note] == (u8)OWN_PLAY) owner[note] = OWN_NONE;
        op1f_unmask(was);
    }
}

// Copies the hits of slot `slot` whose bar passes `want` (a bit per bar) into list[n...], at most `room` of them. In op1f_mask.
static u32 take_slot(const Sched* s, Hit* list, u32 n, u32 room, u32 slot, u32 want) {
    if (slot >= (u32)SLOTS) return n;
    u32 a = s->first[slot], b = s->first[slot + 1u];
    for (u32 i = a; i < b; ++i) {
        if (!((want >> s->hits[i].bar) & 1u)) continue;
        if (n >= room) { ++pulse_cut; break; }
        list[n++] = s->hits[i];
    }
    return n;
}

// One pulse: the ends due, then (at a start) the compensation, then the hits of the pulse, merged by drum key in lane order.
static void play_pulse(u32 comp) {
    u8 ends[VOICES];
    u32 n_end = 0;
    u32 was = op1f_mask();
    for (u32 v = 0; v < (u32)VOICES; ++v)
        if (voices[v].used && (int)(tk.serial - voices[v].end) >= 0) {
            ends[n_end++] = voices[v].note;
            voices[v].used = 0;
            if (owner[voices[v].note] == (u8)OWN_PLAY) owner[voices[v].note] = OWN_NONE;
        }
    op1f_unmask(was);
    for (u32 i = 0; i < n_end; ++i)
        if (!op1f_note_off(&op1f_card_pocket, ends[i], 0)) { was = op1f_mask(); ++refused; op1f_unmask(was); }

    Hit early[EARLY_MOST], list[LIST_MOST];
    u32 n_comp = 0, n = 0, b = tk.bar, q = tk.q, n_tail = 0, n_head = 0;   // n_tail, n_head: where the list's tail window and head window groups begin
    was = op1f_mask();
    u32 pseed = prob_seed, pcycle = tk.cycle;
    const Sched* s = live_sched;
    if (s) {
        if (comp) for (u32 slot = 0; slot < (u32)EDGE; ++slot) n_comp = take_slot(s, early, n_comp, EARLY_MOST, slot, 1u);   // bar 1's hits before its start
        u32 want = 1u << b;                                      // bar b's own hits, bar b - 1's pushed late into it,
        if (b) want |= 1u << (b - 1u);
        if (!tk.wrap_next && b + 1u < (u32)BARS_MOST) want |= 1u << (b + 1u);   // and the next bar's pulled early, unless the next is bar 1
        n = take_slot(s, list, n, LIST_MOST, b * (u32)LOOP + q + (u32)EDGE, want);
        n_tail = n;
        if (tk.wrap_next && q >= (u32)DECIDE) n = take_slot(s, list, n, LIST_MOST, q - (u32)DECIDE, 1u);   // bar 1's EARLY hits, in the last bar's tail
        n_head = n;
        if (b == 0u && q < (u32)EDGE) {                          // the last bar's LATE hits, in bar 1's head: not in the first bar after a start
            if (tk.pass) n = take_slot(s, list, n, LIST_MOST, (tk.prev + 1u) * (u32)LOOP + q + (u32)EDGE, 1u << tk.prev);
            else { u32 lb = bars_want - 1u; if (lb < (u32)BARS_MOST) { Hit skip[LATE_MOST]; late_skipped += take_slot(s, skip, 0, LATE_MOST, (lb + 1u) * (u32)LOOP + q + (u32)EDGE, 1u << lb); } }
        }
    }
    op1f_unmask(was);
    u32 silent = 0;                                              // steps whose probability decides: those drawn out never reach the merge below
    {   // each hit is decided in the pass its step belongs to: the tail window's hits are the next pass's, the head window's the last pass's
        u32 a = n_comp + n, k = 0;
        n_comp = prob_filter(early, n_comp, pseed, pcycle);
        for (u32 i = 0; i < n; ++i) {
            u32 cyc = i < n_tail ? pcycle : i < n_head ? pcycle + 1u : pcycle - 1u;
            if (prob_keep(&list[i], pseed, cyc)) list[k++] = list[i];
        }
        n = k; silent = a - n_comp - n;
    }
    // lane order (each lane holds one drum key, so after merging one hit a lane at most), then one hit a drum key: the louder
    for (u32 i = 1; i < n; ++i) { Hit x = list[i]; u32 j = i; while (j > 0u && list[j - 1u].lane > x.lane) { list[j] = list[j - 1u]; --j; } list[j] = x; }
    u32 kept = 0, merged = 0;
    for (u32 i = 0; i < n; ++i) {
        u32 j = 0;
        while (j < kept && list[j].note != list[i].note) ++j;
        if (j < kept) { ++merged; if (list[i].vel > list[j].vel) { list[j].vel = list[i].vel; list[j].lane = list[i].lane; } continue; }
        list[kept++] = list[i];
    }
    if (merged || n_comp || silent) { was = op1f_mask(); merged_play += merged; comp_played += n_comp; prob_off += silent; op1f_unmask(was); }
    for (u32 i = 0; i < n_comp; ++i) start_hit(early[i].note, early[i].vel);
    for (u32 i = 0; i < kept; ++i) start_hit(list[i].note, list[i].vel);
}

// ---------------------------------------------------------------- the sequencer's callbacks

extern "C" void pocket_tick(const Op1fTick* t) OP1F_NAMED("pocket_tick");
extern "C" void pocket_tick(const Op1fTick* t) {
    if (t->bytes < (u32)TICK_LEVEL_5 || t->host != (u32)DRUM) return;
    u32 was = op1f_mask();
    // the tape's start and stop, from the clock source (VELOCITY's rule): the tape's clock leads while the tape plays. The first
    // tick after `run` has nothing to compare with, so it is neither; a jump alone is not a start.
    u32 clock = t->clock, seen = tk.clock_seen;
    tk.clock_seen = clock + 1u;
    u32 tape_start = (seen != 0u && clock == (u32)OP1F_CLOCK_TAPE && seen - 1u != (u32)OP1F_CLOCK_TAPE) ? 1u : 0u;
    u32 tape_stop = (seen != 0u && clock != (u32)OP1F_CLOCK_TAPE && seen - 1u == (u32)OP1F_CLOCK_TAPE) ? 1u : 0u;
    if (tape_start) ++tape_starts;
    if (tape_stop) ++tape_stops;
    u32 session_began = 0;
    if (tape_start && tape_armed) {                              // the start armed for: one session, from bar 1, pulse 0
        tape_armed = 0;
        tape_session = 1;
        session_began = 1;
        transport = TR_PLAY;
        ++sessions;
    } else if (tape_stop && tape_session) {                      // the session ends with the tape: POCKET stops
        tape_session = 0;
        transport = TR_STOP;
    }
    u32 tape_jump = (tape_session && !session_began && t->jumped) ? 1u : 0u;   // the tape went back in a session: bar 1 again
    if (tape_jump) ++tape_jumps;
    u32 playing = transport == (u32)TR_PLAY ? 1u : 0u;
    u32 started = (restart != tk.seen_restart || session_began || tape_jump) ? 1u : 0u;
    tk.seen_restart = restart;
    u32 d = tk.have ? t->count - tk.expected + 1u : 1u;         // pulses to play: 1, unless the count skipped (or went back: huge)
    tk.have = 1;
    tk.expected = t->count + 1u;
    ++ticks_total;
    u32 restart_bar = 0;
    if (!playing) {
        tk.pos = tk.bar = tk.q = 0;
        tk.pass = 0;
        tk.cycle = 0;
        loop_pos = 0;
        play_bar = 0;
        op1f_unmask(was);
        release_voices();                                        // nothing sounds of a stopped pattern (normally nothing is left)
        return;
    }
    if (started) { restart_bar = 1; d = 1; }
    else if (d == 0u || d > (u32)GAP_MOST) { restart_bar = 1; d = 1; ++resyncs; }
    else if (d > 1u) gaps += d - 1u;
    if (restart_bar) { tk.pos = tk.bar = tk.q = 0; tk.pass = 0; tk.cycle = 0; tk.wrap_next = bars_want <= 1u ? 1u : 0u; }
    op1f_unmask(was);
    if (restart_bar) release_voices();                           // a new start: what the old one sounds ends first
    for (u32 k = 0; k < d; ++k) {
        if (tk.q == (u32)DECIDE) { u32 w = bars_want; tk.wrap_next = tk.bar + 1u >= w ? 1u : 0u; }   // is this the last bar: the length asked for now
        play_pulse((restart_bar && k == 0u) ? 1u : 0u);
        was = op1f_mask();
        loop_pos = tk.q;
        play_bar = tk.bar;
        ++tk.serial;
        if (tk.q + 1u >= (u32)LOOP) {                            // the bar line
            tk.q = 0;
            if (tk.wrap_next) {
                tk.prev = tk.bar; tk.bar = 0; tk.pass = 1; ++tk.cycle;
                Sched* nx = next_sched;                          // LIVE: the next cycle's schedule, from bar 1 on (a pointer swap)
                if (nx) { live_sched = nx; next_sched = 0; ++cycles_new; }
                else if (hum_live_pub) ++cycles_same;            // not ready: this cycle's variation once more
            }
            else ++tk.bar;
            tk.wrap_next = 0;
        } else ++tk.q;
        tk.pos = tk.bar * (u32)LOOP + tk.q;
        op1f_unmask(was);
    }
}

// A down or an up that the key's place still holds: ended (its note too, if it sounds).
static void end_held(u32 src, u32 place) {
    u32 was = op1f_mask();
    Held hd = held[src][place];
    held[src][place].kind = HELD_NONE;
    held[src][place].note1 = 0;
    held[src][place].snd = 0;
    if (learn_held == place + 1u && src == 0u) learn_held = 0;
    u32 note = hd.note1 ? hd.note1 - 1u : 0u;
    u32 off = (hd.snd && hd.note1 && owner[note] == (u8)OWN_LIVE) ? 1u : 0u;
    if (off) owner[note] = OWN_NONE;
    op1f_unmask(was);
    if (off && !op1f_note_off(&op1f_card_pocket, note, 0)) { was = op1f_mask(); ++refused; op1f_unmask(was); }
}

extern "C" int pocket_key(const Op1fKey* e) OP1F_NAMED("pocket_key");
extern "C" int pocket_key(const Op1fKey* e) {
    if (!persist_ready || e->bytes < (u32)KEY_LEVEL_5 || e->host != (u32)DRUM || e->note > 127u) return 0;   // not restored yet, or the synth: the instrument plays every key
    if (e->key < 0 || e->key >= (int)KEYS) return 0;            // out of the table: left to the instrument (no up comes)
    u32 src = e->from == (u32)OP1F_FROM_MIDI ? 1u : 0u, place = (u32)e->key;
    if (e->what == (u32)OP1F_UP) { end_held(src, place); return 1; }
    if (e->what != (u32)OP1F_DOWN || e->velocity == 0u || e->velocity > 127u) return 0;
    if (held[src][place].kind != (u8)HELD_NONE) end_held(src, place);   // a down whose up never came
    u32 note = e->note, snd = 0, kind;
    u32 was = op1f_mask();
    u32 page = (src == 0u && (shown_how & (u32)OP1F_SHOWN_UP) && shown_where == (u32)DRUM && !groove_view && !fx_view && !edit_view && !help_open) ? 1u : 0u;   // the groove, STEP FX and EDIT pages and the HELP sheet: keys play
    if (!page) kind = HELD_LIVE;                                 // off the page, or from MIDI: played as usual
    else if (learn_held) kind = HELD_QUIET;                      // a key pressed while the learned one is still down: nothing at all
    else if (learn_wait) {                                       // learning: this key becomes the lane's; no step changes
        kind = HELD_LEARN;
        q_push(RQ_LEARN, learn_wait - 1u, note, place);
        learn_wait = 0;
        learn_held = place + 1u;
    } else if (place < (u32)STEPS) {                             // a step key: toggled, silently
        kind = HELD_STEP;
        q_push(RQ_TOGGLE, sel_lane_pub, place, sel_bar_pub);
    } else kind = HELD_QUIET;                                    // keys 16 to 23 in step entry: nothing
    if (kind == (u32)HELD_LIVE || kind == (u32)HELD_LEARN) {
        if (owner[note] == (u8)OWN_NONE) { owner[note] = OWN_LIVE; snd = 1; }
        else ++collisions;                                       // the pattern sounds it now: the key is not sounded
    }
    held[src][place].kind = (u8)kind;
    held[src][place].note1 = (u8)(note + 1u);
    held[src][place].snd = (u8)snd;
    op1f_unmask(was);
    if (snd && !op1f_note_on(&op1f_card_pocket, note, e->velocity, 0)) {
        was = op1f_mask();
        ++refused;
        held[src][place].snd = 0;
        if (owner[note] == (u8)OWN_LIVE) owner[note] = OWN_NONE;
        op1f_unmask(was);
    }
    return 1;                                                    // every key in the table is the pack's: the instrument never plays it directly
}

static void zero(void* p, u32 bytes) {
    u8* b = (u8*)p;
    while (bytes--) *b++ = 0;
}

// Switched on, off, another sequencer chosen, or the instrument changed: stopped, and everything held forgotten. The base
// ends the notes left sounding.
extern "C" void pocket_run(unsigned host, unsigned how) OP1F_NAMED("pocket_run");
extern "C" void pocket_run(unsigned host, unsigned how) {
    (void)how;
    if (host != (u32)DRUM) return;
    u32 was = op1f_mask();
    zero(owner, sizeof owner);
    zero(voices, sizeof voices);
    zero(held, sizeof held);
    tk.have = 0;
    tk.pos = tk.bar = tk.q = 0;
    tk.pass = 0;
    tk.cycle = 0;
    tk.clock_seen = 0;
    transport = TR_STOP;
    tape_armed = 0;                                              // no arming or session outlives the instrument or the sequencer
    tape_session = 0;
    help_open = 0;                                               // nor the HELP sheet
    ++restart;
    learn_wait = 0;
    learn_held = 0;
    loop_pos = 0;
    play_bar = 0;
    op1f_unmask(was);
}

extern "C" void pocket_shown(unsigned where, unsigned how) OP1F_NAMED("pocket_shown");
extern "C" void pocket_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

// ---------------------------------------------------------------- the page's controls

extern "C" int pocket_input(const Op1fInput* e) OP1F_NAMED("pocket_input");
extern "C" int pocket_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2) return 0;
    if (e->what == (u32)OP1F_UP && e->key == (u32)KEY_HELP) { help_set(0); return 0; }   // HELP released: the sheet goes, whatever page is up
    if (!persist_ready) {                                        // nothing acts before the tape's pattern is restored; locked: Shift + tan click is the split
        if (tape_lock_pub && e->mine && shown_where == (u32)DRUM && e->what == (u32)OP1F_DOWN_SHIFT && e->key == (u32)CLICK_TAN) { ++split_clicks; return 1; }
        return 0;
    }
    if (e->key == (u32)KEY_OCT_DOWN || e->key == (u32)KEY_OCT_UP) {    // the octave keys: taken on the page, untouched elsewhere
        u32 bit = e->key == (u32)KEY_OCT_DOWN ? 1u : 2u;
        if (e->what == (u32)OP1F_UP) {                         // an up is taken only after a down that was
            if (!(oct_taken & bit)) return 0;
            oct_taken &= ~bit;
            return 1;
        }
        if (e->what != (u32)OP1F_DOWN && e->what != (u32)OP1F_DOWN_SHIFT) return 0;
        if (!e->mine || shown_where != (u32)DRUM) { oct_taken &= ~bit; return 0; }   // another page: the unit's octave keys work as usual
        oct_taken |= bit;
        return 1;
    }
    if (!e->mine || shown_where != (u32)DRUM) return 0;
    if (e->what == (u32)OP1F_DOWN && e->key == (u32)KEY_HELP) { if (!help_open) help_set(1); return 1; }   // HELP held: the sheet is painted over the page
    if (help_open) {                                             // nothing under the sheet may change: knob turns move its pages; knob clicks and T1 to T4 are taken and do nothing
        if (e->what == (u32)OP1F_TURN) { int v = (int)help_page + (e->turn >> 10); help_page = (u32)clampi(v, 0, (groove_view || fx_view || edit_view) ? 1 : (int)HELP_MOST - 1); return 1; }
        if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && ((e->key >= (u32)CLICK_BLUE && e->key <= (u32)CLICK_ORANGE) || (e->key >= (u32)KEY_T1 && e->key <= (u32)KEY_T4))) return 1;
        return 0;
    }
    if (fx_view) {                                               // the STEP FX page: lane, step (Shift: bar), probability; orange reserved; T2, T3, Shift + T2 as ever
        if (e->what == (u32)OP1F_TURN) {
            int steps = e->turn >> 10;
            if (e->key > 3u) return 0;
            if (e->key == 0u && !e->shift) turn_lane += (u32)steps;
            else if (e->key == 1u) { if (e->shift) turn_bar += (u32)steps; else turn_step += (u32)steps; }
            else if (e->key == 2u && !e->shift) turn_prob += (u32)steps;
            return 1;                                            // orange and the other shifted turns: nothing
        }
        if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key >= (u32)CLICK_BLUE && e->key <= (u32)CLICK_ORANGE) {
            if (e->what == (u32)OP1F_DOWN_SHIFT && e->key == (u32)CLICK_ORANGE) ++click_fx;   // back to the grid
            return 1;                                            // every other click: nothing here
        }
    }
    if (edit_view) {                                             // the EDIT page: dark blue the scope, tan the target, white the action, orange click runs it; white click: back; T2, T3, Shift + T2 as ever
        if (e->what == (u32)OP1F_TURN) {
            int steps = e->turn >> 10;
            if (e->key > 3u) return 0;
            if (!e->shift && e->key == 0u) turn_escope += (u32)steps;
            else if (!e->shift && e->key == 1u) turn_etarget += (u32)steps;
            else if (!e->shift && e->key == 2u) turn_eact += (u32)steps;
            return 1;                                            // orange and shifted turns: nothing
        }
        if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key >= (u32)CLICK_BLUE && e->key <= (u32)CLICK_ORANGE) {
            if (e->what == (u32)OP1F_DOWN && e->key == (u32)CLICK_ORANGE) ++click_eexec;         // run, or confirm
            else if (e->what == (u32)OP1F_DOWN && e->key == (u32)CLICK_WHITE) ++click_edit;      // back to the grid
            return 1;                                            // every other click: nothing here
        }
    }
    if (groove_view) {                                           // the groove page: dark blue the preset, tan the intensity; T2, T3, Shift + T2 as ever
        if (e->what == (u32)OP1F_TURN) {
            int steps = e->turn >> 10;
            if (e->key > 3u) return 0;
            if (!e->shift && e->key == 0u) turn_gpreset += (u32)steps;
            else if (!e->shift && e->key == 1u) turn_gint += (u32)steps;
            else if (!e->shift && e->key == 2u) turn_htime += (u32)steps;   // timing humanization
            else if (!e->shift && e->key == 3u) turn_hvel += (u32)steps;    // velocity humanization
            return 1;                                            // shifted turns: nothing
        }
        if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key >= (u32)CLICK_BLUE && e->key <= (u32)CLICK_ORANGE) {
            if (e->what == (u32)OP1F_DOWN_SHIFT && e->key == (u32)CLICK_WHITE) ++click_groove;   // back to the grid
            else if (e->what == (u32)OP1F_DOWN && e->key == (u32)CLICK_ORANGE) ++click_hmode;    // FIXED or LIVE
            return 1;                                            // every other click: nothing here
        }
    }
    if (e->what == (u32)OP1F_TURN) {
        int steps = e->turn >> 10;                               // 1024 a detent
        if (e->key == 0u) { if (e->shift) turn_len += (u32)steps; else turn_lane += (u32)steps; }
        else if (e->key == 1u) { if (e->shift) turn_bar += (u32)steps; else turn_step += (u32)steps; }
        else if (e->key == 2u) { if (e->shift) turn_swing += (u32)steps; else turn_micro += (u32)steps; }
        else if (e->key == 3u) { if (e->shift) turn_offset += (u32)steps; else turn_vel += (u32)steps; }
        else return 0;
        return 1;
    }
    if (e->what != (u32)OP1F_DOWN && e->what != (u32)OP1F_DOWN_SHIFT) return 0;
    if (e->what == (u32)OP1F_DOWN_SHIFT) {                       // Shift + a knob's click, or Shift + T2
        if (e->key == (u32)KEY_T2) {                             // arm the next tape start, or disarm; nothing during a session
            u32 was = op1f_mask();
            if (!tape_session) { tape_armed = tape_armed ? 0u : 1u; ++arm_toggles; }
            op1f_unmask(was);
            return 1;
        }
        if (e->key == (u32)CLICK_BLUE) ++click_mute;
        else if (e->key == (u32)CLICK_TAN) ++click_solo;
        else if (e->key == (u32)CLICK_WHITE) ++click_groove;    // the groove page (phase 6.0)
        else if (e->key == (u32)CLICK_ORANGE) ++click_fx;       // the STEP FX page (phase 7.1)
        else return 0;                                           // the others: not the pack's
        return 1;
    }
    if (e->key == (u32)CLICK_BLUE) {                             // learn, or leave it
        u32 was = op1f_mask();
        learn_wait = learn_wait ? 0u : sel_lane_pub + 1u;
        op1f_unmask(was);
        return 1;
    }
    if (e->key == (u32)CLICK_TAN) { ++click_step; return 1; }   // toggles the selected step (the frame function, after the turns)
    if (e->key == (u32)CLICK_WHITE) { ++click_edit; return 1; }   // the EDIT page (phase 7.4)
    if (e->key == (u32)CLICK_ORANGE) return 1;                   // unused: taken, so nothing else happens
    if (e->key == (u32)KEY_T2) {                                 // play from bar 1's start (again, while playing); not in a tape session
        u32 was = op1f_mask();
        if (tape_session) { op1f_unmask(was); return 1; }
        transport = TR_PLAY;
        ++restart;
        op1f_unmask(was);
        return 1;
    }
    if (e->key == (u32)KEY_T3) {                                 // stop: every note of the pattern ends now; disarms, and ends a session
        u32 was = op1f_mask();
        transport = TR_STOP;
        tape_armed = 0;
        tape_session = 0;
        ++restart;
        op1f_unmask(was);
        release_voices();
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------- the frame function: edits, the schedule, the page, the log

static struct {
    u32 stood, refusal_said, lane, step, ebar, bars, dirty, built;   // ebar: the bar edited (0 to bars - 1); bars: the length, 1 to 4
    u32 gpreset, gint, view, seen_groove, seen_gpreset, seen_gint;   // the groove (phase 6.0): preset, intensity %, the page up
    u32 fxv, seen_fx, seen_prob;                                     // the STEP FX page (phase 7.1): up; the input function's counters seen
    u32 edv, seen_edit, seen_escope, seen_etarget, seen_eact, seen_eexec;   // the EDIT page (phase 7.4): up; the input function's counters seen
    u32 htime, hvel, hmode, hseed, seen_htime, seen_hvel, seen_hmode;   // humanization (phases 6.1-6.2): timing %, velocity %, FIXED or LIVE, the seed (0: none yet)
    u32 seen_mute, seen_solo, seen_step_click, seen_lane, seen_step, seen_micro, seen_vel, seen_swing, seen_offset, seen_len, seen_bar;
    u32 msg_until, msg_kind, msg_lane, msg_arg;
    u32 countdown, lines, last_sig;
    char text[48];
} st;

enum { MSG_MUTE = 4, MSG_SOLO = 5, MSG_LENGTH = 6, MSG_EDIT = 8 };
enum { MSG_NONE = 0, MSG_STEP_OFF = 1, MSG_LEARNED = 2, MSG_NO_KEY = 3 };

static void say(u32 now_ms, u32 kind, u32 lane, u32 arg) {
    st.msg_kind = kind; st.msg_lane = lane; st.msg_arg = arg;
    st.msg_until = now_ms + (u32)MSG_MS;
    if (!st.msg_until) st.msg_until = 1;
}

// ---------------------------------------------------------------- pattern editing tools (phase 7.4)
// COPY, PASTE, CLEAR and a single UNDO over three scopes: a BAR (all eight lanes of one stored bar: 128 steps), a LANE (one lane's
// 64 steps in all four stored bars) and the PATTERN (all 512 steps), always the stored bars, whatever the length. They work on whole
// steps (on, velocity, microtiming, probability) and nothing else: the lanes' keys, swing, offset, mute and solo, the length, the
// groove, the humanization and the tape's identity are never touched. Only the frame function runs them, between two schedule
// builds, so the scheduler sees the whole edit or none of it. The clipboard and the undo copy (512 steps each, 4 bytes a step) live
// in memory only and are dropped whenever a tape's pattern is loaded or started.
enum { SC_BAR = 0, SC_LANE = 1, SC_PATTERN = 2, SCOPES = 3, A_COPY = 0, A_PASTE = 1, A_CLEAR = 2, A_UNDO = 3, ACTIONS = 4, CLIP_MOST = LANES * ALL_STEPS };
enum { EM_COPIED = 1, EM_PASTED = 2, EM_CLEARED = 3, EM_UNDONE = 4, EM_EMPTY = 5, EM_WRONG = 6, EM_NOUNDO = 7 };
static const char* const SCOPE_NAME[SCOPES] = { "BAR", "LANE", "PATTERN" };
static const char* const ACTION_NAME[ACTIONS] = { "COPY", "PASTE", "CLEAR", "UNDO" };
static Step clip_buf[CLIP_MOST], undo_buf[CLIP_MOST];
static struct { u32 scope, target, action, armed, clip_scope, clip_src, clip_on, undo_scope, undo_target, undo_kind; } ed;   // clip_scope, undo_scope: scope + 1 (0: none); undo_kind: A_PASTE or A_CLEAR

static u32 reg_n(u32 scope) { return scope == (u32)SC_BAR ? (u32)(LANES * STEPS) : scope == (u32)SC_LANE ? (u32)ALL_STEPS : (u32)CLIP_MOST; }
static u32 reg_targets(u32 scope) { return scope == (u32)SC_BAR ? (u32)BARS_MOST : scope == (u32)SC_LANE ? (u32)LANES : 1u; }
static Step* reg_at(u32 scope, u32 target, u32 k) {
    if (scope == (u32)SC_BAR) return &lanes[k >> 4].steps[target * (u32)STEPS + (k & 15u)];
    if (scope == (u32)SC_LANE) return &lanes[target].steps[k];
    return &lanes[k >> 6].steps[k & 63u];
}
// A step copied field by field (a plain struct copy may become a call to memcpy, which the base does not offer).
static void step_copy(Step* d, const Step* s) { d->on = s->on; d->vel = s->vel; d->micro = s->micro; d->cut = s->cut; }
static void step_empty(Step* d) { d->on = 0; d->vel = VEL_DEFAULT; d->micro = 0; d->cut = 0; }
static u32 ed_default_target(u32 scope);
static void ed_reset() { zero(&ed, sizeof ed); }                 // the clipboard, the undo and the page's choices: a tape's pattern was loaded or started

static void pattern_start() {
    ed_reset();
    for (u32 l = 0; l < (u32)LANES; ++l) {
        zero(&lanes[l], sizeof lanes[l]);
        for (u32 s = 0; s < (u32)ALL_STEPS; ++s) lanes[l].steps[s].vel = VEL_DEFAULT;
    }
    st.bars = 1;
    st.ebar = 0;
    st.gpreset = 0;
    st.gint = 0;
    st.htime = 0; st.hvel = 0; st.hmode = H_FIXED; st.hseed = 0;
}

// A step on or off: on with the default velocity and no microtiming; nothing sounds. The step keys and the tan click both use it.
static void toggle_step(u32 now_ms, u32 lane, u32 step, u32 bar) {
    Lane* ln = &lanes[lane];
    Step* s = &ln->steps[bar * (u32)STEPS + step];
    ed.undo_scope = 0;                                          // a step edit: the undo is no longer the last thing done
    if (s->on) { s->on = 0; s->cut = 0; }
    else { s->on = 1; s->vel = VEL_DEFAULT; s->micro = 0; s->cut = 0; }
    if (lane == st.lane && bar == st.ebar) st.step = step;      // the toggled step is selected: the knobs edit it next
    if (!ln->note1 && s->on) say(now_ms, MSG_NO_KEY, lane, 0);
    st.dirty = 1;
}

// Requests from `key`: toggles and learned keys, in the order they came.
static void take_requests(u32 now_ms) {
    Req got[QUEUE];
    u32 n = 0;
    u32 was = op1f_mask();
    while (q_tail != q_head && n < (u32)QUEUE) { got[n++] = queue[q_tail & ((u32)QUEUE - 1u)]; ++q_tail; }
    op1f_unmask(was);
    for (u32 i = 0; i < n; ++i) {
        const Req* r = &got[i];
        if (r->lane >= (u8)LANES) continue;
        Lane* ln = &lanes[r->lane];
        if (r->kind == (u8)RQ_TOGGLE && r->a < (u8)STEPS && r->b < (u8)BARS_MOST) toggle_step(now_ms, r->lane, r->a, r->b);   // the bar the keys edited when pressed
        else if (r->kind == (u8)RQ_LEARN) {
            ln->note1 = (u8)(r->a + 1u);
            ln->key1 = (u8)(r->b + 1u);
            say(now_ms, MSG_LEARNED, r->lane, r->b);
            st.dirty = 1;
        }
    }
}

// Knob detents since the last frame, applied to the selection.
static void take_turns(u32 now_ms) {
    int dl = (int)(turn_lane - st.seen_lane); st.seen_lane += (u32)dl;
    int ds = (int)(turn_step - st.seen_step); st.seen_step += (u32)ds;
    int dm = (int)(turn_micro - st.seen_micro); st.seen_micro += (u32)dm;
    int dv = (int)(turn_vel - st.seen_vel); st.seen_vel += (u32)dv;
    int dw = (int)(turn_swing - st.seen_swing); st.seen_swing += (u32)dw;
    int dof = (int)(turn_offset - st.seen_offset); st.seen_offset += (u32)dof;
    int dn = (int)(turn_len - st.seen_len); st.seen_len += (u32)dn;
    int db = (int)(turn_bar - st.seen_bar); st.seen_bar += (u32)db;
    if (dl) st.lane = (u32)clampi((int)st.lane + dl, 0, LANES - 1);
    if (dn) {                                                    // the length: no step is touched; tick takes it at a bar line
        u32 v = (u32)clampi((int)st.bars + dn, 1, BARS_MOST);
        if (v != st.bars) {
            st.bars = v;
            say(now_ms, MSG_LENGTH, 0, v);
        }
    }
    if (db) st.ebar = (u32)clampi((int)st.ebar + db, 0, (int)st.bars - 1);
    if (st.ebar >= st.bars) st.ebar = st.bars - 1u;              // a shorter pattern: the edited bar comes back inside it
    {   // the selected lane's mute and solo: a click toggles, so only the parity of the clicks since the last frame counts
        u32 cm = click_mute, cs = click_solo;
        u32 nm = cm - st.seen_mute, ns = cs - st.seen_solo;
        st.seen_mute = cm; st.seen_solo = cs;
        Lane* sl = &lanes[st.lane];
        if (nm & 1u) { sl->mute ^= 1u; st.dirty = 1; say(now_ms, MSG_MUTE, st.lane, sl->mute); }
        if (ns & 1u) { sl->solo ^= 1u; st.dirty = 1; say(now_ms, MSG_SOLO, st.lane, sl->solo); }
    }
    if (ds) st.step = (u32)clampi((int)st.step + ds, 0, STEPS - 1);
    {   // plain tan clicks: the selected step of the selected lane in the edited bar, after this frame's turns (only the parity counts)
        u32 ck = click_step, n = ck - st.seen_step_click;
        st.seen_step_click = ck;
        if (n & 1u) toggle_step(now_ms, st.lane, st.step, st.ebar);
    }
    Lane* ln = &lanes[st.lane];
    Step* s = &ln->steps[st.ebar * (u32)STEPS + st.step];
    if (dm || dv) {
        if (!s->on) say(now_ms, MSG_STEP_OFF, st.lane, st.step);
        else {
            if (dm) { int v = clampi((int)s->micro + dm, -MICRO_MOST, MICRO_MOST); if (v != s->micro) { s->micro = (s8)v; st.dirty = 1; ed.undo_scope = 0; } }
            if (dv) { int v = clampi((int)s->vel + dv, 1, 127); if (v != (int)s->vel) { s->vel = (u8)v; st.dirty = 1; ed.undo_scope = 0; } }
        }
    }
    if (dw) { int v = clampi((int)ln->swing + dw, 0, SWING_MOST); if (v != (int)ln->swing) { ln->swing = (u8)v; st.dirty = 1; } }
    if (dof) { int v = clampi((int)ln->offset + dof, -OFFSET_MOST, OFFSET_MOST); if (v != ln->offset) { ln->offset = (s8)v; st.dirty = 1; } }
}

// The tape's seed (humanization draws and probability draws): made once, the first time either is used, and kept with the tape.
static void ensure_seed(u32 now_ms) {
    if (st.hseed) return;
    st.hseed = mix32(now_ms ^ (ticks_total << 12) ^ mix32(hits_played + 0x6a09e667u));
    if (!st.hseed) st.hseed = 1;
}

// Humanization, on the groove page: white turns the timing, orange turns the velocity (5 % a detent), an orange click FIXED or LIVE
// (the parity of the clicks). The first amount above 0 on a tape with no seed gives it one (kept with the tape from then on).
static void take_hum(u32 now_ms) {
    int dt = (int)(turn_htime - st.seen_htime); st.seen_htime += (u32)dt;
    int dv = (int)(turn_hvel - st.seen_hvel); st.seen_hvel += (u32)dv;
    u32 ck = click_hmode, n = ck - st.seen_hmode; st.seen_hmode = ck;
    if (!st.view) return;
    if (dt) { u32 v = (u32)clampi((int)st.htime + dt * H_STEP, 0, H_MOST); if (v != st.htime) { st.htime = v; st.dirty = 1; } }
    if (dv) { u32 v = (u32)clampi((int)st.hvel + dv * H_STEP, 0, H_MOST); if (v != st.hvel) { st.hvel = v; st.dirty = 1; } }
    if (n & 1u) {
        st.hmode ^= 1u; st.dirty = 1;
    }
    if (st.htime || st.hvel) ensure_seed(now_ms);
}

// The STEP FX page (phase 7.1): Shift + orange click opens and closes it (the parity of the clicks); on it the white knob sets the
// selected step's probability, 5 % a detent (lane, step and bar are the grid's own selection, changed by the page's other knobs).
// Only a step that is on has one: an off step says so. A change rebuilds the schedule like any edit (no restart).
static void take_fx(u32 now_ms) {
    u32 ck = click_fx, n = ck - st.seen_fx;
    st.seen_fx = ck;
    if ((n & 1u) && !st.view && !st.edv) { st.fxv ^= 1u; u32 was = op1f_mask(); learn_wait = 0; op1f_unmask(was); }
    int dp = (int)(turn_prob - st.seen_prob); st.seen_prob += (u32)dp;
    if (!st.fxv || !dp) return;
    Step* sp = &lanes[st.lane].steps[st.ebar * (u32)STEPS + st.step];
    if (!sp->on) { say(now_ms, MSG_STEP_OFF, st.lane, st.step); return; }
    int v = clampi((int)sp->cut - dp, 0, 20);                  // up raises the probability: fewer 5 % steps below 100
    if (v != (int)sp->cut) {
        sp->cut = (u8)v; st.dirty = 1; ed.undo_scope = 0;
        if (v) ensure_seed(now_ms);
    }
}

// ---- the EDIT page (phase 7.4): a white click opens and closes it (the parity of the clicks); dark blue turns the scope, tan the target
// (bar or lane), white the action; an orange click runs it. COPY runs at once; PASTE, CLEAR and UNDO ask first: the first orange click
// arms them, a second one runs them, and any turn or the white click cancels.
static u32 ed_default_target(u32 scope) { return scope == (u32)SC_BAR ? st.ebar : scope == (u32)SC_LANE ? st.lane : 0u; }

static void ed_say(u32 now_ms, u32 what, u32 scope, u32 target) { say(now_ms, MSG_EDIT, what, scope * 16u + target); }

static void ed_run(u32 now_ms) {
    u32 sc = ed.scope, tg = ed.target, n = reg_n(sc), a = ed.action;
    if (a == (u32)A_COPY) {
        u32 on = 0;
        for (u32 k = 0; k < n; ++k) { step_copy(&clip_buf[k], reg_at(sc, tg, k)); on += clip_buf[k].on; }
        ed.clip_scope = sc + 1u; ed.clip_src = tg; ed.clip_on = on; ed.armed = 0;
        ed_say(now_ms, EM_COPIED, sc, tg);
        return;
    }
    if (a == (u32)A_PASTE && !ed.clip_scope) { ed.armed = 0; ed_say(now_ms, EM_EMPTY, sc, tg); return; }
    if (a == (u32)A_PASTE && ed.clip_scope != sc + 1u) { ed.armed = 0; ed_say(now_ms, EM_WRONG, sc, tg); return; }   // only a clipboard of the same scope fits
    if (a == (u32)A_UNDO && !ed.undo_scope) { ed.armed = 0; ed_say(now_ms, EM_NOUNDO, sc, tg); return; }
    if (!ed.armed) { ed.armed = 1; return; }                     // destructive: the next orange click confirms
    ed.armed = 0;
    if (a == (u32)A_UNDO) {
        u32 us = ed.undo_scope - 1u, ut = ed.undo_target, un = reg_n(us);
        for (u32 k = 0; k < un; ++k) step_copy(reg_at(us, ut, k), &undo_buf[k]);
        ed.undo_scope = 0;
        st.dirty = 1;
        ed_say(now_ms, EM_UNDONE, us, ut);
        return;
    }
    for (u32 k = 0; k < n; ++k) step_copy(&undo_buf[k], reg_at(sc, tg, k));    // what the undo gives back
    ed.undo_scope = sc + 1u; ed.undo_target = tg; ed.undo_kind = a;
    for (u32 k = 0; k < n; ++k) { if (a == (u32)A_PASTE) step_copy(reg_at(sc, tg, k), &clip_buf[k]); else step_empty(reg_at(sc, tg, k)); }
    st.dirty = 1;
    ed_say(now_ms, a == (u32)A_PASTE ? EM_PASTED : EM_CLEARED, sc, tg);
}

static void take_edit(u32 now_ms) {
    u32 ck = click_edit, n = ck - st.seen_edit;
    st.seen_edit = ck;
    int dsc = (int)(turn_escope - st.seen_escope); st.seen_escope += (u32)dsc;
    int dtg = (int)(turn_etarget - st.seen_etarget); st.seen_etarget += (u32)dtg;
    int dac = (int)(turn_eact - st.seen_eact); st.seen_eact += (u32)dac;
    u32 ce = click_eexec, nx = ce - st.seen_eexec;
    st.seen_eexec = ce;
    if ((n & 1u) && !st.view && !st.fxv) {
        st.edv ^= 1u; ed.armed = 0;
        if (st.edv) ed.target = ed_default_target(ed.scope);
        u32 was = op1f_mask(); learn_wait = 0; op1f_unmask(was);
        return;                                                  // the frame that opens or closes the page does nothing else
    }
    if (!st.edv) return;
    if (dsc || dtg || dac) ed.armed = 0;                         // any turn cancels a confirmation
    if (dsc) { u32 v = (u32)clampi((int)ed.scope + dsc, 0, SCOPES - 1); if (v != ed.scope) { ed.scope = v; ed.target = ed_default_target(v); } }
    if (dtg) ed.target = (u32)clampi((int)ed.target + dtg, 0, (int)reg_targets(ed.scope) - 1);
    if (dac) ed.action = (u32)clampi((int)ed.action + dac, 0, ACTIONS - 1);
    if (ed.target >= reg_targets(ed.scope)) ed.target = 0;
    for (u32 i = 0; i < nx; ++i) ed_run(now_ms);                 // each orange click: run, or arm and then confirm
}

// The groove page: Shift + white click opens and closes it (the parity of the clicks); its turns change the preset and the intensity.
// Choosing a preset while the intensity is 0 % sets it to 100 %. A change rebuilds the schedule like any edit (no restart).
static void take_groove(u32 now_ms) {
    (void)now_ms;
    u32 ck = click_groove, n = ck - st.seen_groove;
    st.seen_groove = ck;
    if ((n & 1u) && !st.fxv && !st.edv) { st.view ^= 1u; u32 was = op1f_mask(); learn_wait = 0; op1f_unmask(was); }
    int dp = (int)(turn_gpreset - st.seen_gpreset); st.seen_gpreset += (u32)dp;
    int di = (int)(turn_gint - st.seen_gint); st.seen_gint += (u32)di;
    if (!st.view) return;                                        // turns only count on the page
    if (dp) {
        u32 v = (u32)clampi((int)st.gpreset + dp, 0, G_PRESETS - 1);
        if (v != st.gpreset) {
            if (!st.gpreset && !st.gint) st.gint = G_INT_MOST;
            st.gpreset = v; st.dirty = 1;
        }
    }
    if (di) { u32 v = (u32)clampi((int)st.gint + di * G_INT_STEP, 0, G_INT_MOST); if (v != st.gint) { st.gint = v; st.dirty = 1; } }
    take_hum(now_ms);
}

static u32 live_on() { return (st.hmode == (u32)H_LIVE && (st.htime || st.hvel)) ? 1u : 0u; }
static void build_now(Sched* s, u32 cycle) {
    Groove g;
    groove_make(&g, st.gpreset, st.gint);
    Hum h;
    hum_make(&h, st.htime, st.hvel, st.hmode, st.hseed, cycle);
    build_schedule(s, lanes, &g, &h);
}
// The pattern changed: built into the buffer tick is not reading and published in one masked pointer swap. Tick sees the old or the
// new. A next cycle already built belongs to the old pattern: it is dropped first (so tick cannot take it meanwhile). LIVE keeps the
// cycle playing (its variation of the other hits stays); stopped, or FIXED, the cycle is 0.
static void publish() {
    u32 was = op1f_mask();
    Sched* lv = live_sched;
    next_sched = 0;
    u32 playing = transport == (u32)TR_PLAY ? 1u : 0u;
    op1f_unmask(was);
    Sched* s = lv == &sched[0] ? &sched[1] : &sched[0];
    build_now(s, (live_on() && lv && playing) ? lv->cycle : 0u);
    was = op1f_mask();
    live_sched = s;
    op1f_unmask(was);
    st.dirty = 0;
}
// LIVE: the next cycle's schedule, built into the other buffer while tick reads the published one, then handed over for tick to take
// at the loop's end. Outside every real-time callback; one build at most a frame.
static void prepare_next() {
    if (!live_on()) return;
    u32 was = op1f_mask();
    Sched* lv = live_sched;
    Sched* nx = next_sched;
    op1f_unmask(was);
    if (!lv || nx) return;
    Sched* s = lv == &sched[0] ? &sched[1] : &sched[0];
    build_now(s, lv->cycle + 1u);
    was = op1f_mask();
    if (live_sched == lv && !next_sched) next_sched = s;
    op1f_unmask(was);
}


// ---------------------------------------------------------------- persistence: a pattern for every tape (phase 5.1)
// Every tape has its own pattern, kept in the pack's folder (user/pf/pocket/) as an A/B pair of files named after the tape's id,
// t<id>a.bin and t<id>b.bin (the id in 8 hex digits), written alternately, each whole and atomically by the base (op1f_write: a
// temporary file, a size check, a rename); the valid one with the newer revision wins (phase 5.0's scheme, VELOCITY's). The id is
// kept in the tape's own file as the member `pocket_bank` (level 7, a `keeps` ask): {"id":"0a1b2c3d","v":1}. The firmware offers
// no tape name, number or path, so that id is the tape's identity. The base writes it into the tape's file when the unit next
// saves the tape and says so (OP1F_KEPT_SAVED); until then the id is UNCONFIRMED (ID WAIT): the pattern is on the disk under it,
// but the tape may not hold it yet. VELOCITY's phase 10.1 rules (proven on hardware there), for one pattern a tape:
//   * a tape with no id starts empty and writes nothing. Its first change of the pattern (not of the selection) mints an id (a
//     counter in the ledger, tapes-a.bin and tapes-b.bin, the same A/B scheme, written before the id is used), sets the id in
//     the tape, then saves under it;
//   * `changed` (pocket_kept) only notes what it is told (kq). A tape loaded or made stops POCKET (transport, arming, a session,
//     learning); the edits already asked for go into the outgoing pattern, which is saved under its own id (for as long as it
//     takes: disk mode, a failed write); only then is the new tape's id read. Key and input leave everything to the unit
//     meanwhile, and nothing asked for before the change reaches the next tape. Files are named by the bound id, so no write
//     can land in another tape's files;
//   * an id the ledger knows to be unsafe (an orphan; the source of an unconfirmed copy; the unconfirmed id just left, back
//     without the base saying it wrote it: the documented save-during-switch race) locks the page (ID LOCK). Nothing is
//     guessed: Shift + tan click twice gives the tape its own copy of that pattern under a new id (a split);
//   * a copied tape (OP1F_KEPT_MADE with an id) gets its own copy under a new id, set in the tape after the copy is written
//     and read back whole;
//   * a change made on a tape with no id that is being left goes to an orphan bank: kept, never bound automatically;
//   * nothing is ever deleted. Phase 5.0's pattern-a.bin and pattern-b.bin (an unapproved build) are never read or written.
// Pattern file, format 2, little endian:
//      0  4  magic 'P' 'K' 'P' '2'          4  2  format (2)            6  1  length in bars (1..4)
//      7  1  selected lane (0..7)           8  1  edited bar (0..length - 1)          9  3  0
//     12  4  save revision (1, 2, 3 ...)
//     16  1  groove preset (0 STRAIGHT ... 6 LIVE; phase 6.0)     17  1  groove intensity % (0..100; 0 when the preset is STRAIGHT)
//     18 30  0: room for humanization settings (builds before 6.0 read only a file whose bytes 16 to 47 are all 0: a tape
//            with a groove is not readable by them; one with STRAIGHT is)
//     48  8 a lane, lanes 1 to 8: note + 1 (0 none), key + 1 (0 none), swing (0..12), offset (s8, -24..24), mute, solo, 0, 0
//    112  3 a step, lane by lane, steps 1 to 64 (bar x 16 + step): on (0, 1), velocity (0..127), microtiming (s8, -12..12)
//   1648  4  CRC-32 (zlib) of every byte before it.        1652 bytes.
// Ledger file, format 1: 'P' 'K' 'L' '1', format (2 bytes), count (2), revision (4), the next id (4); then a 12-byte entry a bank
// (id, flags, aux: the source of a copy); then the CRC-32. At most 128 banks.
enum { F_HEAD = 16, F_EXT = 32, F_LANES_AT = F_HEAD + F_EXT, F_LANE = 8, F_STEP = 3, F_STEPS_AT = F_LANES_AT + LANES * F_LANE, F_CRC_AT = F_STEPS_AT + LANES * ALL_STEPS * F_STEP, F_BYTES = F_CRC_AT + 4, F_FORMAT = 2 };
enum { FOLDER = 0, SAVE_QUIET_MS = 2000, SAVE_MOST_MS = 10000, RETRY_MS = 250, GIVE_UP = 40, NOT_NOW_MS = 1000, FAIL_MS = 5000, NAME_ROOM = 16, SPLIT_MS = 2000 };
static u8 f_buf[F_BYTES], f_best[F_BYTES], f_now[F_BYTES], f_saved[F_BYTES];   // read or written; the best read; the pattern now; the pattern on the disk
static struct {                                                  // the bound pattern's files: bank_reset clears it
    u32 ready, tries, next_try, have_cur, cur_slot, cur_rev, dirty, first_ms, due, last_hash, disabled, fails, saves, bad_files, disk_was;
} ps;

static u32 crc32(const u8* p, u32 n) {
    static const u32 T[16] = { 0x00000000u, 0x1db71064u, 0x3b6e20c8u, 0x26d930acu, 0x76dc4190u, 0x6b6b51f4u, 0x4db26158u, 0x5005713cu,
                               0xedb88320u, 0xf00f9344u, 0xd6d6a3e8u, 0xcb61b38cu, 0x9b64c2b0u, 0x86d3d2d4u, 0xa00ae278u, 0xbdbdf21cu };
    u32 c = 0xffffffffu;
    for (u32 i = 0; i < n; ++i) { c ^= p[i]; c = (c >> 4) ^ T[c & 15u]; c = (c >> 4) ^ T[c & 15u]; }
    return ~c;
}
static void put16(u8* b, u32 v) { b[0] = (u8)v; b[1] = (u8)(v >> 8); }
static void put32(u8* b, u32 v) { put16(b, v & 0xffffu); put16(b + 2, v >> 16); }
static u32 get16(const u8* b) { return (u32)b[0] | ((u32)b[1] << 8); }
static u32 get32(const u8* b) { return get16(b) | (get16(b + 2) << 16); }
static void copy(u8* to, const u8* from, u32 n) { while (n--) *to++ = *from++; }
static u32 same(const u8* a, const u8* b, u32 n) { while (n--) if (*a++ != *b++) return 0; return 1; }
static u32 content_same(const u8* a, const u8* b) { return same(a, b, 7) && same(a + 9, b + 9, F_CRC_AT - 9); }   // the selection (lane, bar) aside
static void hex8(char* out, u32 v) { for (u32 i = 0; i < 8u; ++i) out[i] = "0123456789abcdef"[(v >> (28u - 4u * i)) & 15u]; }
static void bank_file(char* out, u32 id, u32 ab) {               // t<id>a.bin, t<id>b.bin
    out[0] = 't'; hex8(out + 1, id); out[9] = ab ? 'b' : 'a';
    out[10] = '.'; out[11] = 'b'; out[12] = 'i'; out[13] = 'n'; out[14] = 0;
}

// The pattern now, as a file of revision `rev` (0 and no CRC: for comparing).
static void serialize(u8* b, u32 rev) {
    zero(b, F_BYTES);
    b[0] = 'P'; b[1] = 'K'; b[2] = 'P'; b[3] = '2';
    put16(b + 4, F_FORMAT);
    b[6] = (u8)st.bars; b[7] = (u8)st.lane; b[8] = (u8)st.ebar;
    put32(b + 12, rev);
    if (st.gpreset) { b[F_HEAD] = (u8)st.gpreset; b[F_HEAD + 1] = (u8)st.gint; }   // STRAIGHT is written as 0, 0: readable by earlier builds
    b[F_HEAD + 2] = (u8)st.htime; b[F_HEAD + 3] = (u8)st.hvel; b[F_HEAD + 4] = (u8)st.hmode; put32(b + F_HEAD + 6, st.hseed);   // 0s until humanization is used
    for (u32 l = 0; l < (u32)LANES; ++l) {
        const Lane* ln = &lanes[l];
        u8* x = b + F_LANES_AT + l * (u32)F_LANE;
        x[0] = ln->note1; x[1] = ln->key1; x[2] = ln->swing; x[3] = (u8)ln->offset; x[4] = ln->mute; x[5] = ln->solo;
        for (u32 i = 0; i < (u32)ALL_STEPS; ++i) {
            u8* y = b + F_STEPS_AT + (l * (u32)ALL_STEPS + i) * (u32)F_STEP;
            y[0] = (u8)(ln->steps[i].on | (ln->steps[i].cut << 1)); y[1] = ln->steps[i].vel; y[2] = (u8)ln->steps[i].micro;
        }
    }
    if (rev) put32(b + F_CRC_AT, crc32(b, F_CRC_AT));
}

static int s8_of(u8 v) { return v >= 128u ? (int)v - 256 : (int)v; }

// 1 when `b` (n bytes) is a whole file of this format with every field in range; its revision in *rev.
static u32 file_ok(const u8* b, int n, u32* rev) {
    if (n != (int)F_BYTES || b[0] != 'P' || b[1] != 'K' || b[2] != 'P' || b[3] != '2' || get16(b + 4) != (u32)F_FORMAT) return 0;
    if (crc32(b, F_CRC_AT) != get32(b + F_CRC_AT)) return 0;
    if (b[6] < 1u || b[6] > (u32)BARS_MOST || b[7] >= (u32)LANES || b[8] >= b[6] || b[9] || b[10] || b[11] || !get32(b + 12)) return 0;
    if (b[F_HEAD] >= (u32)G_PRESETS || b[F_HEAD + 1] > (u32)G_INT_MOST || (!b[F_HEAD] && b[F_HEAD + 1])) return 0;   // the groove
    {   // humanization: amounts, FIXED or LIVE, a seed whenever an amount is set
        const u8* x = b + F_HEAD;
        if (x[2] > (u32)H_MOST || x[3] > (u32)H_MOST || x[4] > 1u || x[5] || ((x[2] || x[3]) && !get32(x + 6))) return 0;
    }
    for (u32 i = 10; i < (u32)F_EXT; ++i) if (b[F_HEAD + i]) return 0;   // a later format's settings: not this version's to read
    for (u32 l = 0; l < (u32)LANES; ++l) {
        const u8* x = b + F_LANES_AT + l * (u32)F_LANE;
        int off = s8_of(x[3]);
        if (x[0] > 128u || x[1] > (u32)KEYS || x[2] > (u32)SWING_MOST || off < -OFFSET_MOST || off > OFFSET_MOST || x[4] > 1u || x[5] > 1u || x[6] || x[7]) return 0;
        if ((x[0] == 0u) != (x[1] == 0u)) return 0;
    }
    u32 cuts = 0;
    for (u32 i = 0; i < (u32)(LANES * ALL_STEPS); ++i) {
        const u8* y = b + F_STEPS_AT + i * (u32)F_STEP;
        int m = s8_of(y[2]);
        u32 on_ = y[0] & 1u, cut_ = y[0] >> 1;                  // bit 0: on; bits 1 to 5: the probability's 5 % steps below 100 (phase 7.1; 0 in earlier files)
        if (cut_ > 20u || (cut_ && !on_) || y[1] > 127u || (on_ && y[1] == 0u) || m < -MICRO_MOST || m > MICRO_MOST) return 0;
        if (cut_) ++cuts;
    }
    if (cuts && !get32(b + F_HEAD + 6)) return 0;               // a probability needs the tape's seed
    *rev = get32(b + 12);
    return 1;
}

static void apply_file(const u8* b) {
    ed_reset();
    st.bars = b[6]; st.lane = b[7]; st.ebar = b[8]; st.step = 0;
    st.gpreset = b[F_HEAD]; st.gint = b[F_HEAD + 1];
    st.htime = b[F_HEAD + 2]; st.hvel = b[F_HEAD + 3]; st.hmode = b[F_HEAD + 4]; st.hseed = get32(b + F_HEAD + 6);
    for (u32 l = 0; l < (u32)LANES; ++l) {
        Lane* ln = &lanes[l];
        const u8* x = b + F_LANES_AT + l * (u32)F_LANE;
        ln->note1 = x[0]; ln->key1 = x[1]; ln->swing = x[2]; ln->offset = (s8)s8_of(x[3]); ln->mute = x[4]; ln->solo = x[5];
        for (u32 i = 0; i < (u32)ALL_STEPS; ++i) {
            const u8* y = b + F_STEPS_AT + (l * (u32)ALL_STEPS + i) * (u32)F_STEP;
            ln->steps[i].on = (u8)(y[0] & 1u); ln->steps[i].cut = (u8)(y[0] >> 1); ln->steps[i].vel = y[1]; ln->steps[i].micro = (s8)s8_of(y[2]);
        }
    }
    st.dirty = 1;
}

static void persist_log(const char* what) {
    if (st.lines >= (u32)LOG_MOST) return;
    ++st.lines;
    op1f_log(3, LOG_FILE, 10, "pocket: %s", what);
}
static void persist_log_id(const char* what, u32 id) {
    if (st.lines >= (u32)LOG_MOST) return;
    ++st.lines;
    op1f_log(3, LOG_FILE, 11, "pocket: %s %x", what, id);
}

// Reads bank `id`'s two files. 0: not now (disk mode, the folder not ready, a failed read), try again; 1: done (*best_slot is 0,
// 1, or 2 for none valid; the best file in f_best).
static u32 read_both(u32 id, u32* best_slot, u32* best_rev, u32* bad) {
    u32 have = 0, wait = 0;
    char fn[NAME_ROOM];
    *bad = 0; *best_slot = 2; *best_rev = 0;
    for (u32 k = 0; k < 2u; ++k) {
        bank_file(fn, id, k);
        int r = op1f_read(&op1f_card_pocket, FOLDER, fn, f_buf, F_BYTES);
        u32 rev = 0;
        if (r == OP1F_NOT_NOW || r == OP1F_NO_FOLDER || r == OP1F_FAILED) wait = 1;
        else if (r == OP1F_NO_FILE) continue;
        else if (r >= 0 && file_ok(f_buf, r, &rev)) {
            if (!have || (int)(rev - *best_rev) > 0) { have = 1; *best_slot = k; *best_rev = rev; copy(f_best, f_buf, F_BYTES); }
        } else ++*bad;                                           // damaged, of another format, or too large: never read in, never removed
    }
    return wait ? 0u : 1u;
}

// ---- the ledger: every bank the pack made. LF_CONF: the id was read from a tape, or the base said it wrote it into one; LF_CLONE:
// an unconfirmed copy of bank `aux`; LF_ORPH: a bank no tape was given (what an unfinished tape held when it was left).
enum { LB_MAX = 128, LB_HEAD = 16, LB_ENT = 12, LB_BUF = LB_HEAD + LB_ENT * LB_MAX + 4 };
enum { LF_CONF = 1, LF_CLONE = 2, LF_ORPH = 4 };
struct LEnt { u32 id, flags, aux; };
static struct { u32 loaded, bad, rev, slot, have, next, count, dirty, next_try, backoff, tries; LEnt e[LB_MAX]; } L;
static u8 lbuf[LB_BUF];
static const char* const LEDGER_NAME[2] = { "tapes-a.bin", "tapes-b.bin" };
static const char KEPT_KEY[] = "pocket_bank";

static u32 ledger_check(const u8* b, u32 n, u32* rev) {          // 1 when whole: magic 'PKL1', format 1, count, length, CRC-32
    if (n < (u32)LB_HEAD + 4u || b[0] != 'P' || b[1] != 'K' || b[2] != 'L' || b[3] != '1' || get16(b + 4) != 1u) return 0;
    u32 c = get16(b + 6);
    if (c > (u32)LB_MAX || n != (u32)LB_HEAD + (u32)LB_ENT * c + 4u || crc32(b, n - 4u) != get32(b + n - 4u)) return 0;
    *rev = get32(b + 8);
    return *rev != 0u ? 1u : 0u;
}
// 0: not now (disk mode), 1: loaded (no ledger yet is a new one), 2: unusable (files exist, none whole), 3: a read failed (tried again).
static u32 ledger_load(const Op1fFrame* now) {
    u32 ok[2] = { 0, 0 }, rv[2] = { 0, 0 }, ex[2] = { 0, 0 };
    for (u32 ab = 0; ab < 2u; ++ab) {
        int r = op1f_read(&op1f_card_pocket, FOLDER, LEDGER_NAME[ab], lbuf, LB_BUF);
        if (r == OP1F_NOT_NOW) return 0;
        if (r == OP1F_NO_FILE) continue;
        ex[ab] = 1;
        if (r == OP1F_TOO_LARGE) continue;
        if (r < 0) return 3;
        ok[ab] = ledger_check(lbuf, (u32)r, &rv[ab]);
    }
    if (!ok[0] && !ok[1]) {
        if (ex[0] || ex[1]) return 2;
        zero(&L, sizeof L);
        L.next = (now->ms * 2654435761u) ^ 0x5bd1e995u;
        if (L.next < 0x100u) L.next += 0x100u;
        L.loaded = 1;
        return 1;
    }
    u32 w = (ok[0] && (!ok[1] || (int)(rv[0] - rv[1]) > 0)) ? 0u : 1u;
    int r = op1f_read(&op1f_card_pocket, FOLDER, LEDGER_NAME[w], lbuf, LB_BUF);
    u32 rev = 0;
    if (r < 0 || !ledger_check(lbuf, (u32)r, &rev)) return 3;
    zero(&L, sizeof L);
    L.rev = rev; L.slot = w; L.have = 1; L.next = get32(lbuf + 12); L.count = get16(lbuf + 6);
    for (u32 i = 0; i < L.count; ++i) { const u8* q = lbuf + LB_HEAD + LB_ENT * i; L.e[i].id = get32(q); L.e[i].flags = get32(q + 4); L.e[i].aux = get32(q + 8); }
    L.loaded = 1;
    return 1;
}
static u32 ledger_commit() {                                      // the next revision into the other file of the pair
    u32 n = (u32)LB_HEAD + (u32)LB_ENT * L.count + 4u;
    zero(lbuf, LB_HEAD);
    lbuf[0] = 'P'; lbuf[1] = 'K'; lbuf[2] = 'L'; lbuf[3] = '1';
    put16(lbuf + 4, 1u); put16(lbuf + 6, L.count);
    u32 rev = L.rev + 1u ? L.rev + 1u : 1u;
    put32(lbuf + 8, rev); put32(lbuf + 12, L.next);
    for (u32 i = 0; i < L.count; ++i) { u8* q = lbuf + LB_HEAD + LB_ENT * i; put32(q, L.e[i].id); put32(q + 4, L.e[i].flags); put32(q + 8, L.e[i].aux); }
    put32(lbuf + n - 4u, crc32(lbuf, n - 4u));
    u32 slot = L.have ? 1u - L.slot : 0u;
    int r = op1f_write(&op1f_card_pocket, FOLDER, LEDGER_NAME[slot], lbuf, n);
    if (r != (int)n) return 0;
    L.rev = rev; L.slot = slot; L.have = 1;
    return 1;
}
static void ledger_step(const Op1fFrame* now) {                   // a change to the ledger is written here, with a wait after a failure
    if (!L.loaded || L.bad || !L.dirty || now->disk || (int)(now->ms - L.next_try) < 0) return;
    if (ledger_commit()) { L.dirty = 0; L.backoff = 0; }
    else { L.backoff = L.backoff ? (L.backoff < 8000u ? L.backoff * 2u : 8000u) : 500u; L.next_try = now->ms + L.backoff; persist_log("the tape list was not written: trying again"); }
}
static int ledger_find(u32 id) {
    for (u32 i = 0; i < L.count; ++i) if (L.e[i].id == id) return (int)i;
    return -1;
}
static void ledger_flags(u32 id, u32 set, u32 clear) {
    int ix = ledger_find(id);
    if (ix < 0) return;
    u32 f = (L.e[ix].flags | set) & ~clear;
    if (f != L.e[ix].flags) { L.e[ix].flags = f; L.dirty = 1; }
}

// ---- the id in the tape: {"id":"0a1b2c3d","v":1} (the base writes an object's members in the order of their names)
static u32 id_text(char* out, u32 id) {
    const char* a = "{\"id\":\"";
    u32 n = 0;
    while (a[n]) { out[n] = a[n]; ++n; }
    hex8(out + n, id);
    n += 8;
    const char* b = "\",\"v\":1}";
    for (u32 i = 0; b[i]; ++i) out[n++] = b[i];
    out[n] = 0;
    return n;
}
static u32 text_has(const char* t, u32 n, const char* w) {       // where w occurs in t[0..n), + 1; 0 if nowhere
    u32 m = 0;
    while (w[m]) ++m;
    for (u32 i = 0; i + m <= n; ++i) {
        u32 k = 0;
        while (k < m && t[i + k] == w[k]) ++k;
        if (k == m) return i + 1u;
    }
    return 0;
}
static u32 id_parse(const char* t, u32 n, u32* id) {            // 1 when it holds an id of this form and version 1 (the id in *id)
    u32 at = text_has(t, n, "\"id\":\"");
    if (!at || !text_has(t, n, "\"v\":1}")) return 0;
    at += 5u;                                                    // the first hex digit (at is the match's place + 1; the match is 6 long)
    if (at + 9u > n) return 0;
    u32 v = 0;
    for (u32 i = 0; i < 8u; ++i) {
        char c = t[at + i];
        u32 d = (c >= '0' && c <= '9') ? (u32)(c - '0') : (c >= 'a' && c <= 'f') ? (u32)(c - 'a') + 10u : 99u;
        if (d > 15u) return 0;
        v = (v << 4) | d;
    }
    if (t[at + 8] != '"' || v == 0u) return 0;
    *id = v;
    return 1;
}
static int tape_set_id(u32 id) {
    char t[40];
    id_text(t, id);
    return op1f_value_set(&op1f_card_pocket, OP1F_KEEP_TAPE, 0, KEPT_KEY, t);
}

// ---- the tape's state (the frame function's)
enum { TS_INIT = 0, TS_NONE = 1, TS_FLUSH = 2, TS_READ = 3, TS_JOB = 4, TS_REST = 5, TS_READY = 6, TS_LOCK = 7 };   // 0: not started
enum { TL_AMBIG = 1, TL_BADID = 2, TL_LEDGER = 3, TL_JOB = 4 };
enum { CH_NONE = 0, CH_LOADED = 1, CH_MADE = 2, CH_LOST = 3 };   // what changed the tape (CH_LOST: notices were missed)
enum { JP_MINT = 0, JP_COPY = 1, JP_SET = 2 };
static volatile u8 kq[16];                                       // `changed`'s notices, in order
static volatile u32 kq_n;
static struct {
    u32 st, why, change, kind, seen, peek_ms, reads;
    u32 bank, bank_on, conf, set_ok, prev_id, prev_conf, amb_id;   // the bound bank; the one left last; the one in doubt
    u32 tg_on, tg_id, tg_flags, tg_aux, tg_fail, tg_next;       // an id being minted
    u32 job_src, job_dst, job_ph, job_fail, job_next, job_split, job_had;
    u32 split_seen, split_ms;
    u32 binds, confirms, clones, locks;
} tp;

// An id chosen (nonzero, not in the ledger, no file under it), put in the ledger with tg_flags and tg_aux, the ledger written: 1
// once it is on the disk. The counter moves on with every id and is written with the entry, so an id is never made twice.
static u32 mint_step(const Op1fFrame* now) {
    if (!tp.tg_id) {
        if (!L.loaded || L.bad || (int)(now->ms - tp.tg_next) < 0) return 0;
        if (L.count >= (u32)LB_MAX) { tp.tg_fail = 1; return 0; }
        u32 id = L.next ? L.next : 1u;
        L.next = id + 1u ? id + 1u : 1u;
        L.dirty = 1;
        if (ledger_find(id) >= 0) return 0;
        char fn[NAME_ROOM];
        u8 probe[4];
        for (u32 ab = 0; ab < 2u; ++ab) {
            bank_file(fn, id, ab);
            int r = op1f_read(&op1f_card_pocket, FOLDER, fn, probe, sizeof probe);
            if (r == OP1F_NOT_NOW) { tp.tg_next = now->ms + 100u; return 0; }
            if (r != OP1F_NO_FILE) return 0;                     // a file lives under this id: the next one, at the next frame
        }
        L.e[L.count].id = id; L.e[L.count].flags = tp.tg_flags; L.e[L.count].aux = tp.tg_aux;
        ++L.count;
        tp.tg_id = id;
    }
    return L.dirty ? 0u : 1u;
}
static void mint_clear() { tp.tg_on = 0; tp.tg_id = 0; tp.tg_flags = 0; tp.tg_aux = 0; tp.tg_fail = 0; tp.tg_next = 0; }

// The sequencer stopped and the page's controls back to the unit: the first thing a change of tape (or a lock) does. The next
// tick ends what the pattern left sounding.
static void tape_quiesce() {
    u32 was = op1f_mask();
    persist_ready = 0;
    tape_lock_pub = 0;
    transport = TR_STOP;
    ++restart;
    tape_armed = 0;
    tape_session = 0;
    learn_wait = 0;
    op1f_unmask(was);
    st.msg_kind = MSG_NONE;
}
// The bound tape is ready: what was asked for while it was not (keys, turns, clicks) is dropped, then key and input act again.
static void enter_ready() {
    tp.st = TS_READY;
    u32 was = op1f_mask();
    q_tail = q_head;
    st.seen_lane = turn_lane; st.seen_step = turn_step; st.seen_micro = turn_micro; st.seen_vel = turn_vel;
    st.seen_swing = turn_swing; st.seen_offset = turn_offset; st.seen_len = turn_len; st.seen_bar = turn_bar;
    st.seen_mute = click_mute; st.seen_solo = click_solo; st.seen_step_click = click_step;
    st.seen_groove = click_groove; st.seen_gpreset = turn_gpreset; st.seen_gint = turn_gint;
    st.seen_htime = turn_htime; st.seen_hvel = turn_hvel; st.seen_hmode = click_hmode;
    st.seen_fx = click_fx; st.seen_prob = turn_prob;
    st.seen_edit = click_edit; st.seen_escope = turn_escope; st.seen_etarget = turn_etarget; st.seen_eact = turn_eact; st.seen_eexec = click_eexec;
    learn_wait = 0;
    tape_lock_pub = 0;
    persist_ready = 1;
    op1f_unmask(was);
}
static void tape_lock_set(u32 why, u32 id) {
    tape_quiesce();
    tp.st = TS_LOCK; tp.why = why; tp.amb_id = id;
    tp.split_seen = split_clicks; tp.split_ms = 0;
    ++tp.locks;
    u32 was = op1f_mask();
    tape_lock_pub = why;
    op1f_unmask(was);
}

static void bank_reset() {                                        // nothing bound, nothing read or saved
    zero(&ps, sizeof ps);
    tp.bank = 0; tp.bank_on = 0; tp.conf = 0; tp.set_ok = 0;
}
static void mem_empty() {                                         // the empty pattern, editing from lane 1, bar 1, step 1
    pattern_start();
    st.lane = 0; st.step = 0;
    st.dirty = 1;
}
static void bank_unbind() {                                       // after the bank was saved: the memory belongs to no tape
    tp.prev_id = tp.bank_on ? tp.bank : 0u;
    tp.prev_conf = tp.conf;
    mem_empty();
    bank_reset();
}
static void bank_bind(u32 id, u32 conf, u32 set_ok) {              // bank `id`'s files are read next
    bank_reset();
    tp.bank = id; tp.bank_on = 1; tp.conf = conf; tp.set_ok = set_ok;
    tp.st = TS_REST;
}
static void bind_untagged() {                                     // a tape with no id: empty, no files, nothing written until a change
    bank_reset();
    mem_empty();
    serialize(f_saved, 0);
    ps.ready = 1;
    ++tp.binds;
    enter_ready();
}

// Writes the pattern now (f_now, serialized this frame) into the bound bank's older file with the next revision. 1: written.
static u32 persist_write(const Op1fFrame* now) {
    u32 slot = ps.have_cur ? ps.cur_slot ^ 1u : 0u, rev = ps.cur_rev + 1u;
    if (!rev) rev = 1;
    serialize(f_buf, rev);
    char fn[NAME_ROOM];
    bank_file(fn, tp.bank, slot);
    int r = op1f_write(&op1f_card_pocket, FOLDER, fn, f_buf, F_BYTES);
    if (r == (int)F_BYTES) {
        ps.have_cur = 1; ps.cur_slot = slot; ps.cur_rev = rev;
        copy(f_saved, f_now, F_BYTES);
        ps.dirty = 0;
        if (ps.fails) persist_log("saved again");
        ps.fails = 0;
        ++ps.saves;
        return 1;
    }
    if (r == OP1F_NOT_NOW) ps.next_try = now->ms + (u32)NOT_NOW_MS;
    else {
        if (!ps.fails) persist_log("a save failed: trying again every 5 seconds");
        ++ps.fails;
        ps.next_try = now->ms + (u32)FAIL_MS;
    }
    return 0;
}

// The bound bank's files read into the pattern (or the empty pattern): never writes. Disk mode waits; a folder that cannot be
// read for 10 seconds leaves the tape empty with saving off (SAVE OFF), so a file that may be good is never replaced.
static void persist_restore(const Op1fFrame* now) {
    if (now->disk || (int)(now->ms - ps.next_try) < 0) return;
    u32 slot, rev, bad;
    if (!read_both(tp.bank, &slot, &rev, &bad)) {
        ++ps.tries;
        ps.next_try = now->ms + (u32)RETRY_MS;
        if (ps.tries < (u32)GIVE_UP) return;
        ps.disabled = 1;
        persist_log_id("this tape's pattern could not be read: saving is off for it until it is loaded again; bank", tp.bank);
    } else {
        ps.bad_files = bad;
        if (slot < 2u) {
            apply_file(f_best);
            ps.have_cur = 1; ps.cur_slot = slot; ps.cur_rev = rev;
            persist_log_id(bad ? "restored (a damaged file stays until a save replaces it) bank" : "restored bank", tp.bank);
        } else persist_log_id(bad ? "no valid file: empty (a damaged file stays until a save replaces it) bank" : "no file yet: empty, bank", tp.bank);
    }
    serialize(f_saved, 0);                                       // what the disk holds counts as saved: nothing is written until it changes
    ps.ready = 1;
    ++tp.binds;
    enter_ready();
}

static u32 hash_of(const u8* b, u32 n) { u32 h = 2166136261u; while (n--) { h ^= *b++; h *= 16777619u; } return h; }

// A bound bank: the pattern is written once it has stood still SAVE_QUIET_MS (at most SAVE_MOST_MS after its first unsaved
// change). Never in a tape session or in the disk mode; after the disk mode the files are read again.
static void persist_save(const Op1fFrame* now) {
    if (!ps.ready || ps.disabled) return;
    if (now->disk) { ps.disk_was = 1; return; }
    if (ps.disk_was) {                                           // back from the disk mode: the computer may have changed the files
        ps.disk_was = 0;
        u32 slot, rev, bad;
        if (read_both(tp.bank, &slot, &rev, &bad)) {
            ps.bad_files = bad;
            if (slot < 2u) {
                ps.have_cur = 1; ps.cur_slot = slot; ps.cur_rev = rev;   // the next save goes past the newest, whoever wrote it
                if (!ps.dirty) { apply_file(f_best); serialize(f_saved, 0); persist_log("reloaded the pattern after the disk mode"); }
            }
        }
    }
    serialize(f_now, 0);
    u32 h = hash_of(f_now, F_CRC_AT);
    if (h != ps.last_hash) { ps.last_hash = h; ps.due = now->ms + (u32)SAVE_QUIET_MS; }   // still changing: wait for it to stand still
    if (same(f_now, f_saved, F_CRC_AT)) { ps.dirty = 0; return; }
    if (!ps.dirty) { ps.dirty = 1; ps.first_ms = now->ms; }
    if (tape_session) return;                                    // never while recording with the tape: after it
    if ((int)(now->ms - ps.due) < 0 && (int)(now->ms - (ps.first_ms + (u32)SAVE_MOST_MS)) < 0) return;
    if ((int)(now->ms - ps.next_try) < 0) return;
    persist_write(now);
}

// 1 when the pattern in memory is whole on the disk under its own id, or there is nothing to keep. A change on a tape with no id
// (none set yet) goes into an orphan bank.
static u32 bank_flush(const Op1fFrame* now) {
    if (!ps.ready || ps.disabled) return 1;
    if (now->disk) return 0;
    serialize(f_now, 0);
    if (!tp.bank_on) {
        if (content_same(f_now, f_saved)) return 1;
        if (!tp.tg_on) { mint_clear(); tp.tg_on = 1; tp.tg_flags = LF_ORPH; }
        if (!mint_step(now)) {
            if (tp.tg_fail) { mint_clear(); persist_log("the tape list is full: a change on a tape with no id is lost"); return 1; }
            return 0;
        }
        tp.bank = tp.tg_id; tp.bank_on = 1; tp.conf = 0; tp.set_ok = 0;
        mint_clear();
        persist_log_id("a change on a tape with no id is kept in an unattached bank", tp.bank);
    }
    if (same(f_now, f_saved, F_CRC_AT)) return 1;
    if ((int)(now->ms - ps.next_try) < 0) return 0;
    return persist_write(now);
}

// A change on a tape with no id: an id is minted, set in the tape, and from then on the pattern saves under it.
static void tag_step(const Op1fFrame* now) {
    if (!tp.tg_on) { mint_clear(); tp.tg_on = 1; }
    if (!mint_step(now)) { if (tp.tg_fail) { mint_clear(); tape_lock_set(TL_LEDGER, 0); persist_log("the tape list is full: no new tape can be given a pattern"); } return; }
    int r = tape_set_id(tp.tg_id);
    if (r == OP1F_NOT_NOW) return;
    if (r != 0) { mint_clear(); tape_lock_set(TL_BADID, 0); return; }
    tp.bank = tp.tg_id; tp.bank_on = 1; tp.conf = 0; tp.set_ok = 1;
    ps.dirty = 0;                                                // saved as any change: once it stands still
    mint_clear();
    persist_log_id("a new bank for this tape (ID WAIT until the unit saves the tape):", tp.bank);
}

static void tape_confirm() {                                      // the base wrote the id into the tape: the tape holds it
    tp.conf = 1;
    tp.set_ok = 0;
    ++tp.confirms;
    if (!tp.bank_on || !tp.bank) return;
    ledger_flags(tp.bank, LF_CONF, LF_CLONE);
    persist_log_id("the tape holds its id:", tp.bank);
}
static void note_change(u32 c) { if (tp.change != (u32)CH_LOST) tp.change = c; }
// What `changed` said, in order. SAVED confirms the id only while no change of tape waits to be taken: it may be the old tape's.
static void tape_notes() {
    u32 n = kq_n;
    if (n - tp.seen > 16u) { tp.seen = n - 16u; tp.change = CH_LOST; }
    while (tp.seen != n) {
        u32 how = kq[tp.seen & 15u];
        ++tp.seen;
        if (how == (u32)OP1F_KEPT_LOADED) note_change(CH_LOADED);
        else if (how == (u32)OP1F_KEPT_MADE) note_change(CH_MADE);
        else if (how == (u32)OP1F_KEPT_SAVED && tp.change == (u32)CH_NONE && tp.bank_on && tp.set_ok && !tp.conf && (tp.st == (u32)TS_READY || tp.st == (u32)TS_REST)) tape_confirm();
    }
}
extern "C" void pocket_kept(unsigned where, unsigned which, unsigned how) OP1F_NAMED("pocket_kept");
extern "C" void pocket_kept(unsigned where, unsigned which, unsigned how) {   // the display thread: notes it, nothing else
    if (where != (unsigned)OP1F_KEEP_TAPE || which != 0u || how > 31u) return;
    u32 n = kq_n;
    kq[n & 15u] = (u8)how;
    kq_n = n + 1u;
}

// ---- a copy of a bank (a copied tape, or a split): its newest valid file, written under a new id and read back, then the id set
static void job_start(u32 src, u32 split) {
    tp.job_src = src; tp.job_dst = 0; tp.job_ph = JP_MINT; tp.job_fail = 0; tp.job_next = 0; tp.job_split = split; tp.job_had = 0;
    mint_clear();
    tp.tg_on = 1; tp.tg_flags = LF_CLONE; tp.tg_aux = src;
    tp.amb_id = src;
    tp.st = TS_JOB;
}
static void job_retry(const Op1fFrame* now) {                     // a failure that may pass: a wait, a few times, then the lock
    if (++tp.job_fail > 6u) { mint_clear(); tape_lock_set(TL_JOB, tp.job_src); persist_log("a copy failed: the page is locked"); return; }
    tp.job_next = now->ms + 400u * tp.job_fail;
}
static void job_step(const Op1fFrame* now) {
    if (now->disk || (int)(now->ms - tp.job_next) < 0) return;
    if (tp.job_ph == (u32)JP_MINT) {
        if (!mint_step(now)) { if (tp.tg_fail) { mint_clear(); tape_lock_set(TL_LEDGER, tp.job_src); } return; }
        tp.job_dst = tp.tg_id;
        mint_clear();
        tp.job_ph = JP_COPY;
        return;
    }
    if (tp.job_ph == (u32)JP_COPY) {
        u32 slot, rev, bad;
        if (!read_both(tp.job_src, &slot, &rev, &bad)) { job_retry(now); return; }
        if (slot < 2u) {
            char fn[NAME_ROOM];
            bank_file(fn, tp.job_dst, 0);
            int r = op1f_write(&op1f_card_pocket, FOLDER, fn, f_best, F_BYTES);
            if (r == OP1F_NOT_NOW) return;
            if (r != (int)F_BYTES) { job_retry(now); return; }
            int r2 = op1f_read(&op1f_card_pocket, FOLDER, fn, f_buf, F_BYTES);
            if (r2 == OP1F_NOT_NOW) return;
            u32 rv = 0;
            if (r2 != (int)F_BYTES || !file_ok(f_buf, r2, &rv) || !same(f_buf, f_best, F_BYTES)) { job_retry(now); return; }
        }
        tp.job_had = slot < 2u ? 1u : 0u;
        tp.job_ph = JP_SET;
        return;
    }
    int r = tape_set_id(tp.job_dst);                             // JP_SET: the new id into the tape, then the copy is read
    if (r == OP1F_NOT_NOW) return;
    if (r != 0) { tape_lock_set(TL_BADID, 0); return; }
    if (tp.job_split)                                            // other unconfirmed copies of the source: no tape is known to hold them
        for (u32 i = 0; i < L.count; ++i)
            if ((L.e[i].flags & LF_CLONE) && !(L.e[i].flags & LF_CONF) && L.e[i].aux == tp.job_src && L.e[i].id != tp.job_dst) ledger_flags(L.e[i].id, LF_ORPH, LF_CLONE);
    ++tp.clones;
    persist_log_id(tp.job_had ? "this tape's own copy of the pattern:" : "this tape's own (empty) bank:", tp.job_dst);
    bank_bind(tp.job_dst, 0u, 1u);
}

// ---- the tape's id read, and what it means
static void tape_resolve(u32 id) {
    u32 kind = tp.kind;
    tp.kind = CH_NONE;
    if (!id) { bind_untagged(); persist_log("a tape with no id: empty, no files until a change"); return; }
    if (kind == (u32)CH_LOST) { tape_lock_set(TL_AMBIG, id); persist_log("tape changes were missed: the page is locked"); return; }
    if (kind == (u32)CH_MADE) { job_start(id, 0); persist_log("a copied tape: its own pattern is made by copying"); return; }
    int ix = ledger_find(id);
    if (ix < 0) {                                                // an id the ledger does not list: the tape's own (made before the ledger, or elsewhere)
        if (L.count >= (u32)LB_MAX) { tape_lock_set(TL_LEDGER, id); return; }
        L.e[L.count].id = id; L.e[L.count].flags = LF_CONF; L.e[L.count].aux = 0;
        ++L.count;
        L.dirty = 1;
    } else {
        u32 amb = (L.e[ix].flags & LF_ORPH) ? 1u : 0u;           // a bank no tape was given
        for (u32 j = 0; j < L.count; ++j)                        // an unconfirmed copy of it exists: this may be the original or the copy
            if ((int)j != ix && (L.e[j].flags & LF_CLONE) && !(L.e[j].flags & LF_CONF) && L.e[j].aux == id) amb = 1;
        if (id == tp.prev_id && !tp.prev_conf) amb = 1;          // the unconfirmed id just left came back: the save-during-switch race
        if (amb) { tape_lock_set(TL_AMBIG, id); persist_log_id("the tape's id cannot be told safely: locked:", id); return; }
    }
    ledger_flags(id, LF_CONF, LF_CLONE);
    bank_bind(id, 1u, 0u);
}
static void tape_read() {
    if (tp.change) { tp.kind = tp.kind == (u32)CH_LOST ? (u32)CH_LOST : tp.change; tp.change = CH_NONE; }
    if (!L.loaded) { if (L.bad) tape_lock_set(TL_LEDGER, 0); return; }
    char t[48];
    int r = op1f_value_get(&op1f_card_pocket, OP1F_KEEP_TAPE, 0, KEPT_KEY, t, sizeof t);
    if (r == OP1F_NOT_NOW) { ++tp.reads; return; }               // normal right after a tape loads: asked again at the next frame
    u32 id = 0;
    if (r == OP1F_NO_FILE) id = 0;
    else if (r < 0) { tape_lock_set(TL_BADID, 0); return; }
    else if (r == 4 && t[0] == 'n' && t[1] == 'u' && t[2] == 'l' && t[3] == 'l') id = 0;
    else if (!id_parse(t, (u32)r, &id)) { tape_lock_set(TL_BADID, 0); persist_log("the tape holds a value this version cannot read: nothing is written"); return; }
    tape_resolve(id);
}

static void tape_step(const Op1fFrame* now) {
    if (tp.st == (u32)TS_INIT) { zero(&L, sizeof L); tp.st = TS_NONE; tp.peek_ms = now->ms + 3000u; }
    tape_notes();
    if (!L.loaded && !L.bad && !now->disk && (int)(now->ms - L.next_try) >= 0) {
        u32 r = ledger_load(now);
        if (r == 2u) { L.bad = 1; persist_log("the tape list is damaged: nothing is read or written"); }
        else if (r != 1u) { L.next_try = now->ms + (u32)RETRY_MS; if (++L.tries > (u32)GIVE_UP) { L.bad = 1; persist_log("the tape list could not be read"); } }
    }
    ledger_step(now);
    if (tp.st == (u32)TS_NONE && !tp.change && L.loaded && (int)(now->ms - tp.peek_ms) >= 0) {   // no tape told yet: a tape that holds an id says so too (read only)
        tp.peek_ms = now->ms + 500u;
        char t[48];
        u32 pid = 0;
        int r = op1f_value_get(&op1f_card_pocket, OP1F_KEEP_TAPE, 0, KEPT_KEY, t, sizeof t);
        if (r > 0 && id_parse(t, (u32)r, &pid)) tp.change = CH_LOADED;
    }
    if (tp.change && tp.st != (u32)TS_FLUSH && tp.st != (u32)TS_READ) {   // a tape loaded or made: POCKET stops, the pattern in memory is saved
        if (tp.st == (u32)TS_READY) { take_requests(now->ms); take_turns(now->ms); }   // edits asked for before the change: the outgoing tape's
        tape_quiesce();
        tp.kind = tp.change;
        tp.change = CH_NONE;
        mint_clear();
        tp.reads = 0;
        if (ps.ready) tp.st = TS_FLUSH;
        else { bank_unbind(); tp.st = TS_READ; }
    }
    if (tp.st == (u32)TS_LOCK) {                                 // Shift + tan click twice (within 2 seconds): this tape's own copy
        u32 sc = split_clicks, n = sc - tp.split_seen;
        tp.split_seen = sc;
        if (n && (tp.why == (u32)TL_AMBIG || tp.why == (u32)TL_JOB) && tp.amb_id && L.loaded && !L.bad) {
            if (n >= 2u || (tp.split_ms && (int)(now->ms - tp.split_ms) < (int)SPLIT_MS)) { tp.split_ms = 0; job_start(tp.amb_id, 1); persist_log("split: this tape gets its own copy"); }
            else tp.split_ms = now->ms ? now->ms : 1u;
        }
    }
    if (tp.st == (u32)TS_FLUSH) {
        if (tp.change) { tp.kind = tp.kind == (u32)CH_LOST ? (u32)CH_LOST : tp.change; tp.change = CH_NONE; }
        if (bank_flush(now)) { bank_unbind(); tp.st = TS_READ; tp.reads = 0; }
    } else if (tp.st == (u32)TS_READ) {
        tape_read();
    } else if (tp.st == (u32)TS_JOB) {
        job_step(now);
    } else if (tp.st == (u32)TS_REST) {
        persist_restore(now);
    }
}

// After the frame's edits: a bound bank saves; a tape with no id is given one at its first change of the pattern.
static void persist_step(const Op1fFrame* now) {
    if (tp.st != (u32)TS_READY) return;
    if (tp.bank_on) { persist_save(now); return; }
    if (now->disk || !ps.ready) return;
    serialize(f_now, 0);
    ps.dirty = content_same(f_now, f_saved) ? 0u : 1u;
    if (ps.dirty) tag_step(now);
}

// ---------------------------------------------------------------- painting (480 x 224; the 5 x 7 font is 6 pixels a character a scale)

static const unsigned BG = OP1F_COLOUR(0x17, 0x19, 0x1b);
static const unsigned INK = OP1F_COLOUR(0xd7, 0xd9, 0xcf);
static const unsigned DIM = OP1F_COLOUR(0x8e, 0x91, 0x8d);
static const unsigned FAINT = OP1F_COLOUR(0x62, 0x64, 0x60);
static const unsigned RULE = OP1F_COLOUR(0x37, 0x3a, 0x3b);
static const unsigned CELL_OFF = OP1F_COLOUR(0x2a, 0x2d, 0x2e);
static const unsigned CELL_BEAT = OP1F_COLOUR(0x3a, 0x3d, 0x3e);
static const unsigned CELL_ON = OP1F_COLOUR(0x6e, 0x71, 0x6b);
static const unsigned LANE_FOCUS = OP1F_COLOUR(0x2b, 0x34, 0x43);
static const unsigned LANE_LEARN = OP1F_COLOUR(0x4a, 0x33, 0x1c);
static const unsigned CELL_ON_OUT = OP1F_COLOUR(0x33, 0x36, 0x37);     // a programmed step of a lane that does not sound now
static const unsigned CELL_VEL_OUT = OP1F_COLOUR(0x5c, 0x5f, 0x5b);
static const unsigned CELL_OFF_OUT = OP1F_COLOUR(0x1f, 0x22, 0x23);
static const unsigned MUTE_COL = OP1F_COLOUR(0xd9, 0x50, 0x3f);
static const unsigned SOLO_COL = OP1F_COLOUR(0xe0, 0xc0, 0x40);
static const unsigned CELL_PLAY = OP1F_COLOUR(0x5a, 0x5d, 0x5e);       // an inactive cell under the playhead
static const unsigned ORANGE = OP1F_COLOUR(0xe4, 0x9b, 0x50);
static const unsigned TAPE_COL = OP1F_COLOUR(0xd9, 0x50, 0x3f);       // a tape session (recording or playing with the tape)

static const char* const LABEL[4] = { "LANE", "STEP", "TIME", "VEL" };
static const unsigned SWATCH_BLUE = OP1F_COLOUR(0x3c, 0x60, 0x87), SWATCH_TAN = OP1F_COLOUR(0xbc, 0xa1, 0x7d), SWATCH_WHITE = OP1F_COLOUR(0xe8, 0xe8, 0xe2);
static const unsigned HELP_SHIFT = OP1F_COLOUR(0x6c, 0xc0, 0xcf);      // a Shift control on the HELP sheet
static const unsigned SWATCH[4] = { SWATCH_BLUE, SWATCH_TAN, SWATCH_WHITE, OP1F_COLOUR(0xe4, 0x9b, 0x50) };   // dark blue, tan, white, orange

enum { MAP_X = 4, MAP_Y = 23, MAP_W = 16, MAP_GAP = 3 };   // the bar map above the lane names
enum { SHOWN = 4, GRID_X = 84, CELL_W = 20, CELL_H = 26, LANE_Y = 30, LANE_H = 34, STRIP_Y = 22, CTX_Y = 166, ENC_Y = 180, VAL_Y = 192, LEG_Y = 212 };   // the rows below the grid: the context line, the encoder labels and values, the legend

static int cell_x(u32 s) { return GRID_X + (int)s * 24 + (int)(s >> 2) * 4; }

static u32 put(char* out, u32 at, const char* text) {
    while (*text && at + 1u < sizeof st.text) out[at++] = *text++;
    out[at] = 0;
    return at;
}

static u32 put_number(char* out, u32 at, u32 n) {
    char digits[12];
    u32 k = 0;
    do {
        u32 tens = 0;
        while (n >= 10u) { n -= 10u; ++tens; }                    // by subtraction: nothing is divided
        digits[k++] = (char)('0' + n);
        n = tens;
    } while (n != 0u && k < sizeof digits);
    while (k > 0 && at + 1u < sizeof st.text) out[at++] = digits[--k];
    out[at] = 0;
    return at;
}

static u32 put_signed(char* out, u32 at, int v) {
    at = put(out, at, v < 0 ? "-" : v > 0 ? "+" : "");
    return put_number(out, at, (u32)(v < 0 ? -v : v));
}

static int text_w(const char* s, int scale) { int n = 0; while (s[n]) ++n; return n ? n * 6 * scale - scale : 0; }

// Swing in pulses (0 to 12 of the 48 of two sixteenths) as the usual percentage, rounded: 50 + p x 100 / 48.
static const u8 SWING_PCT[SWING_MOST + 1] = { 50, 52, 54, 56, 58, 60, 63, 65, 67, 69, 71, 73, 75 };

static u32 step_of(u32 pos) { u32 s = 0; while (pos >= (u32)STEP_PULSES && s < (u32)STEPS - 1u) { pos -= (u32)STEP_PULSES; ++s; } return s; }

static void frame_box(void* c, int x, int y, int w, int h, int t, unsigned colour) {
    op1f_paint_box(c, x, y, w, t, colour);
    op1f_paint_box(c, x, y + h - t, w, t, colour);
    op1f_paint_box(c, x, y + t, t, h - 2 * t, colour);
    op1f_paint_box(c, x + w - t, y + t, t, h - 2 * t, colour);
}

// Over the grid or the groove page: what the tape waits for, and the way out of a lock.
static void paint_tape_panel(void* c) {
    if (tp.st == (u32)TS_READY) return;                          // over the grid: what the tape waits for, and the way out of a lock
    {
        const char* a = "LOADING THE PATTERN OF THIS TAPE";
        const char* b = "THE PAGE WORKS AGAIN IN A MOMENT";
        if (tp.st == (u32)TS_NONE) { a = "WAITING FOR THE TAPE"; b = "STILL HERE? LOAD A TAPE FROM THE TAPE LIST"; }
        else if (tp.st == (u32)TS_FLUSH) { a = "SAVING THE PATTERN OF THE LAST TAPE"; b = "LEAVE THE DISK MODE IF IT IS ON"; }
        else if (tp.st == (u32)TS_JOB) { a = "COPYING THE PATTERN"; b = "FOR A COPY OF ITS OWN"; }
        else if (tp.st == (u32)TS_LOCK) {
            if (tp.why == (u32)TL_AMBIG) { a = "ID LOCK: THE PATTERN OF THIS TAPE IS IN DOUBT"; b = "SHIFT + TAN CLICK TWICE: GIVE IT ITS OWN COPY"; }
            else if (tp.why == (u32)TL_JOB) { a = "ID LOCK: THE COPY FAILED"; b = "SHIFT + TAN CLICK TWICE: TRY AGAIN"; }
            else if (tp.why == (u32)TL_LEDGER) { a = "ID LOCK: THE TAPE LIST CANNOT BE USED"; b = "NOTHING IS WRITTEN FOR THIS TAPE"; }
            else { a = "ID LOCK: THE POCKET ID OF THE TAPE IS UNREADABLE"; b = "NOTHING IS WRITTEN FOR THIS TAPE"; }
        }
        op1f_paint_box(c, GRID_X - 4, LANE_Y + 26, 480 - GRID_X, 64, BG);
        frame_box(c, GRID_X - 4, LANE_Y + 26, 480 - GRID_X, 64, 1, tp.st == (u32)TS_LOCK ? ORANGE : RULE);
        op1f_paint_text(c, GRID_X + 8, LANE_Y + 40, a, tp.st == (u32)TS_LOCK ? ORANGE : INK, 1);
        op1f_paint_text(c, GRID_X + 8, LANE_Y + 62, b, DIM, 1);
    }

}

// ---- the parts every page shares: the encoder strip (a swatch and its label, the value under it at scale 2), a context line, and the foot line
static void enc_label(void* c, u32 k, const char* label) {
    int x = 4 + (int)k * 120;
    op1f_paint_box(c, x, ENC_Y + 1, 8, 8, SWATCH[k]);
    op1f_paint_text(c, x + 13, ENC_Y + 2, label, DIM, 1);
}
static void enc_value(void* c, u32 k, const char* v, unsigned col) { op1f_paint_text(c, 4 + (int)k * 120, VAL_Y, v, col, 2); }
static void enc_tag(void* c, u32 k, int dx, const char* t) { op1f_paint_text(c, 4 + (int)k * 120 + dx, ENC_Y + 2, t, HELP_SHIFT, 1); }   // a Shift value, only while it is not the default
static void foot(void* c, const char* back) {                      // how to leave the page, and the way to Help
    op1f_paint_text(c, 4, LEG_Y, back, DIM, 1);
    op1f_paint_text(c, 476 - text_w("HOLD HELP", 1), LEG_Y, "HOLD HELP", FAINT, 1);
}

// The groove page: a map of what the groove does to each role on each step (a tick moved by the timing, 1 pixel a pulse, its height the
// velocity factor) over a mark on the grid, then the four encoders. Painted from the same rules the schedule uses.
static const char* const G_ROW[5] = { "KICK", "SNARE", "CL HAT", "OP HAT", "PERC" };
static const u8 G_ROW_LANE[5] = { 0, 1, 2, 3, 4 };
enum { GMAP_Y = 40, GMAP_H = 20 };
static void paint_groove(void* c) {
    char* tx = st.text;
    Groove g;
    groove_make(&g, st.gpreset, st.gint);
    op1f_paint_text(c, 4, 24, "GROOVE", DIM, 1);
    Hum hm;
    hum_make(&hm, st.htime, st.hvel, st.hmode, st.hseed, 0u);
    u32 live = st.hmode == (u32)H_LIVE ? 1u : 0u;
    for (u32 r = 0; r < 5u; ++r) {
        int y = GMAP_Y + (int)r * GMAP_H;
        u32 lane = G_ROW_LANE[r];
        op1f_paint_text(c, 4, y + 8, G_ROW[r], DIM, 1);
        for (u32 st16 = 0; st16 < (u32)STEPS; ++st16) {
            int cx = cell_x(st16) + CELL_W / 2;
            op1f_paint_box(c, cx, y + GMAP_H - 2, 1, 2, (st16 & 3u) ? RULE : DIM);   // the grid
            if (!g.on && !hm.tq) continue;
            int dt = g.on ? groove_dt(&g, lane, st16) + ((st16 & 1u) ? (int)g.swing : 0) : 0;
            if (hm.tq && !live) dt += hum_dt(&hm, lane, st16);  // FIXED: this lane's own timing in bar 1, as it plays
            int h = g.on ? (int)g_scale(groove_pct(&g, lane, st16), 9u) : 9;   // 9 pixels at 100 %
            if (h < 1) h = 1;
            if (h > GMAP_H - 5) h = GMAP_H - 5;
            if (hm.tq && live) {                                // LIVE: a line over the range each cycle may take
                int a = cx + dt - (int)hm.tmax, b = cx + dt + (int)hm.tmax;
                if (a < 0) a = 0;
                if (b > 479) b = 479;
                op1f_paint_box(c, a, y + GMAP_H - 3, b - a + 1, 1, DIM);
            }
            int tx0 = cx + dt - 1;
            if (tx0 > 476) tx0 = 476;
            op1f_paint_box(c, tx0, y + GMAP_H - 3 - h, 3, h, dt > 0 ? ORANGE : dt < 0 ? SWATCH[0] : INK);
        }
    }
    if (st.htime || st.hvel) op1f_paint_text(c, 4, CTX_Y, live ? "LIVE: NEW EVERY LOOP" : "FIXED: THE SAME EVERY LOOP", live ? ORANGE : DIM, 1);
    static const char* const GL[4] = { "PRESET", "INTENSITY", "TIMING", "VELOCITY" };
    for (u32 k = 0; k < 4u; ++k) enc_label(c, k, GL[k]);
    enc_value(c, 0, G_NAME[st.gpreset < (u32)G_PRESETS ? st.gpreset : 0u], INK);
    { u32 a = put_number(tx, 0, st.gint); put(tx, a, "%"); enc_value(c, 1, tx, st.gpreset ? INK : FAINT); }
    { u32 a = put_number(tx, 0, st.htime); put(tx, a, "%"); enc_value(c, 2, tx, st.htime ? INK : FAINT); }
    { u32 a = put_number(tx, 0, st.hvel); put(tx, a, "%"); enc_value(c, 3, tx, st.hvel ? INK : FAINT); }
    foot(c, "SHIFT + WHITE CLICK: BACK");
}

enum { FX_Y = 44, FX_H = 92 };

// The STEP FX page: the lane's 16 steps of the edited bar as columns as high as their probability (an off step an empty slot), the
// selected step framed; the encoders say the lane, the step and the probability.
static void paint_fx(void* c) {
    char* tx = st.text;
    const Lane* ln = &lanes[st.lane];
    const Step* sp = &ln->steps[st.ebar * (u32)STEPS + st.step];
    u32 prob = 100u - 5u * (u32)sp->cut;
    op1f_paint_text(c, 4, 24, "STEP FX", DIM, 1);
    for (u32 s16 = 0; s16 < (u32)STEPS; ++s16) {
        const Step* q = &ln->steps[st.ebar * (u32)STEPS + s16];
        int x = cell_x(s16);
        op1f_paint_box(c, x, FX_Y, CELL_W, FX_H, (s16 & 3u) == 0u ? CELL_BEAT : CELL_OFF);
        if (q->on) {
            u32 pr = 100u - 5u * (u32)q->cut;
            int h = (int)g_scale((u32)FX_H, pr);
            if (pr && h < 2) h = 2;
            if (h > 0) op1f_paint_box(c, x, FX_Y + FX_H - h, CELL_W, h, pr < 100u ? ORANGE : CELL_ON);
        }
        if (s16 == st.step) frame_box(c, x - 2, FX_Y - 2, CELL_W + 4, FX_H + 4, 2, INK);
        { put_number(tx, 0, s16 + 1u); op1f_paint_text(c, x + (s16 < 9u ? 7 : 4), FX_Y + FX_H + 6, tx, s16 == st.step ? INK : FAINT, 1); }
    }
    if (!sp->on) op1f_paint_text(c, 4, CTX_Y, "STEP IS OFF", FAINT, 1);
    static const char* const FL[3] = { "LANE", "STEP", "PROBABILITY" };
    for (u32 k = 0; k < 3u; ++k) enc_label(c, k, FL[k]);
    enc_value(c, 0, LANE_NAME[st.lane & 7u], INK);
    { put_number(tx, 0, st.step + 1u); enc_value(c, 1, tx, INK); }
    if (st.bars > 1u) { u32 a = put(tx, 0, "BAR "); a = put_number(tx, a, st.ebar + 1u); a = put(tx, a, "/"); put_number(tx, a, st.bars); enc_tag(c, 1, 44, tx); }
    if (sp->on) { u32 a = put_number(tx, 0, prob); put(tx, a, "%"); enc_value(c, 2, tx, prob < 100u ? ORANGE : INK); }
    else enc_value(c, 2, "--", FAINT);
    foot(c, "SHIFT + ORANGE CLICK: BACK");
}

enum { EM_X = 76, EM_Y = 38, EM_ROW = 11, EM_CELL = 6, EM_BAR = 100 };   // the pattern map of the EDIT page: a step 6 x 9 pixels, a bar 100 wide

// The EDIT page: the whole pattern as a map (eight lanes of the four stored bars, hidden ones dim), the target framed; the clipboard
// and the undo only when there is one; the question while a confirmation waits. Dark blue scope, tan target, white action.
static void paint_edit(void* c) {
    char* tx = st.text;
    u32 sc = ed.scope, tg = ed.target, act = ed.action;
    op1f_paint_text(c, 4, 24, "EDIT", DIM, 1);
    for (u32 b = 0; b < (u32)BARS_MOST; ++b) {
        int bx = EM_X + (int)b * EM_BAR;
        u32 a = put(tx, 0, "BAR "); put_number(tx, a, b + 1u);
        op1f_paint_text(c, bx, 25, tx, b < st.bars ? DIM : FAINT, 1);
    }
    for (u32 l = 0; l < (u32)LANES; ++l) {
        int y = EM_Y + (int)l * EM_ROW;
        op1f_paint_text(c, 4, y + 1, LANE_NAME[l], l == st.lane ? INK : DIM, 1);
        for (u32 b = 0; b < (u32)BARS_MOST; ++b) {
            int bx = EM_X + (int)b * EM_BAR;
            u32 vis = b < st.bars ? 1u : 0u;
            op1f_paint_box(c, bx, y, EM_CELL * STEPS - 1, 9, vis ? CELL_OFF : CELL_OFF_OUT);
            const Step* row = &lanes[l].steps[b * (u32)STEPS];
            for (u32 s0 = 0; s0 < (u32)STEPS; ++s0) {
                if (!row[s0].on) continue;
                u32 s1 = s0 + 1u;
                while (s1 < (u32)STEPS && row[s1].on) ++s1;      // a run of steps on: one box
                op1f_paint_box(c, bx + (int)s0 * EM_CELL, y + 1, (int)(s1 - s0) * EM_CELL - 1, 7, vis ? CELL_ON : CELL_VEL_OUT);
                s0 = s1;
            }
        }
    }
    {   // the target
        unsigned col = ed.armed ? ORANGE : INK;
        if (sc == (u32)SC_BAR) frame_box(c, EM_X + (int)tg * EM_BAR - 2, EM_Y - 2, EM_CELL * STEPS + 3, EM_ROW * LANES + 3, 2, col);
        else if (sc == (u32)SC_LANE) frame_box(c, EM_X - 2, EM_Y + (int)tg * EM_ROW - 2, EM_BAR * BARS_MOST - 4 + 3, EM_ROW + 3, 2, col);
        else frame_box(c, EM_X - 2, EM_Y - 2, EM_BAR * BARS_MOST - 4 + 3, EM_ROW * LANES + 3, 2, col);
    }
    if (ed.armed) {   // what the next orange click will do
        u32 a = 0;
        a = put(tx, a, act == (u32)A_PASTE ? "PASTE THE CLIPBOARD INTO " : act == (u32)A_CLEAR ? "CLEAR " : "UNDO ");
        if (act == (u32)A_UNDO) { a = put(tx, a, SCOPE_NAME[ed.undo_scope ? ed.undo_scope - 1u : 0u]); if (ed.undo_scope - 1u != (u32)SC_PATTERN) { a = put(tx, a, " "); a = put_number(tx, a, ed.undo_target + 1u); } }
        else { a = put(tx, a, SCOPE_NAME[sc]); if (sc != (u32)SC_PATTERN) { a = put(tx, a, " "); a = put_number(tx, a, tg + 1u); } }
        put(tx, a, "?");
        op1f_paint_text(c, 4, 134, tx, ORANGE, 1);
        op1f_paint_text(c, 4, 146, "ORANGE CLICK: CONFIRM   ANY TURN: CANCEL", ORANGE, 1);
    } else {          // the clipboard and the undo, once there is one
        if (ed.clip_scope) {
            u32 a = put(tx, 0, "CLIPBOARD: ");
            a = put(tx, a, SCOPE_NAME[ed.clip_scope - 1u]);
            if (ed.clip_scope - 1u != (u32)SC_PATTERN) { a = put(tx, a, " "); a = put_number(tx, a, ed.clip_src + 1u); }
            a = put(tx, a, ", "); a = put_number(tx, a, ed.clip_on); a = put(tx, a, " OF "); a = put_number(tx, a, reg_n(ed.clip_scope - 1u)); put(tx, a, " STEPS ON");
            op1f_paint_text(c, 4, 134, tx, INK, 1);
        }
        if (ed.undo_scope) {
            u32 a = put(tx, 0, "UNDO: ");
            a = put(tx, a, ed.undo_kind == (u32)A_PASTE ? "THE LAST PASTE INTO " : "THE LAST CLEAR OF ");
            a = put(tx, a, SCOPE_NAME[ed.undo_scope - 1u]);
            if (ed.undo_scope - 1u != (u32)SC_PATTERN) { a = put(tx, a, " "); put_number(tx, a, ed.undo_target + 1u); }
            op1f_paint_text(c, 4, 146, tx, INK, 1);
        }
        if (sc == (u32)SC_BAR && tg >= st.bars) op1f_paint_text(c, 4, CTX_Y, "HIDDEN BAR", FAINT, 1);
    }
    static const char* const EL[4] = { "SCOPE", "TARGET", "ACTION", "RUN" };
    for (u32 k = 0; k < 4u; ++k) enc_label(c, k, EL[k]);
    enc_value(c, 0, SCOPE_NAME[sc], INK);
    if (sc == (u32)SC_BAR) { u32 a = put(tx, 0, "BAR "); put_number(tx, a, tg + 1u); enc_value(c, 1, tx, INK); }
    else if (sc == (u32)SC_LANE) enc_value(c, 1, LANE_NAME[tg & 7u], INK);
    else enc_value(c, 1, "ALL", INK);
    enc_value(c, 2, ACTION_NAME[act], INK);
    enc_value(c, 3, ed.armed ? "CONFIRM" : "GO", ed.armed ? ORANGE : INK);
    foot(c, "WHITE CLICK: BACK");
}

// ---------------------------------------------------------------- the HELP sheet (phase 8.0)
// The physical HELP key, held, paints a cheat sheet over the whole page; releasing it brings the page back untouched. The sheet is
// painted, never stored: no pattern, selection, page, setting, transport or tape is read for change or changed by it, and the
// knobs' turns and clicks and T1 to T4 do nothing while it is up (turns move its pages). Which sheet shows follows the page under
// it. Rows are 22 pixels apart, text at scale 2 (12 pixels a character, at most 37 from x = 22), with a swatch in the encoder's
// colour (dark blue, tan, white, orange); a Shift control is cyan, a note grey. EVERY CHANGE TO A CONTROL MUST UPDATE THESE TABLES.
struct HelpRow { u8 sw, col; const char* text; };               // sw: 0 none, 1 dark blue, 2 tan, 3 white, 4 orange; col: 0 white, 1 cyan (Shift), 2 grey (a note)
struct HelpPage { const char* title; u8 n; HelpRow row[8]; };
static const HelpPage HELP_GRID[5] = {
    { "GRID: KNOB TURNS", 8, { {1,0,"LANE 1 TO 8"}, {1,1,"SHIFT: LENGTH 1 TO 4 BARS"}, {2,0,"STEP 1 TO 16"}, {2,1,"SHIFT: THE BAR YOU EDIT"},
        {3,0,"TIMING OF THE STEP, +-12"}, {3,1,"SHIFT: LANE SWING"}, {4,0,"VELOCITY OF THE STEP"}, {4,1,"SHIFT: LANE OFFSET, +-24"} } },
    { "GRID: KNOB CLICKS", 8, { {1,0,"LEARN, THEN PRESS A DRUM KEY"}, {1,1,"SHIFT: MUTE THE LANE"}, {2,0,"STEP ON OR OFF"}, {2,1,"SHIFT: SOLO THE LANE"},
        {3,0,"EDIT PAGE"}, {3,1,"SHIFT: GROOVE PAGE"}, {4,0,"NOT USED"}, {4,1,"SHIFT: STEP FX PAGE"} } },
    { "GRID: KEYS AND TRANSPORT", 8, { {0,0,"KEYS 1-16: STEP ON OR OFF, SILENT"}, {0,2,"LEARNING: THE KEY YOU PRESS IS KEPT"}, {0,0,"T2  PLAY, OR RESTART AT BAR 1"}, {0,0,"T3  STOP"},
        {0,1,"SHIFT T2  ARM THE TAPE START"}, {0,2,"OCTAVE KEYS: LOCKED ON THIS PAGE"}, {0,2,"HOLD HELP ON ANY PAGE"}, {0,2,"THE SHEET CHANGES NOTHING"} } },
    { "GRID: READING THE SCREEN", 8, { {0,0,"ORANGE FRAME: SELECTED STEP"}, {0,0,"LIGHT STRIP: THE PLAYHEAD"}, {0,0,"STEP HEIGHT: ITS VELOCITY"}, {0,0,"ORANGE TOP LINE: BELOW 100%"},
        {0,0,"M, S: LANE MUTED, SOLO"}, {0,0,"DIM LANE: NOT SOUNDING NOW"}, {0,0,"TOP BOXES: BARS, ORANGE EDITED"}, {0,0,"WHITE MARK UNDER: BAR PLAYING"} } },
    { "TAPE AND SAVING", 8, { {0,2,"SAVED FOR EACH TAPE, AUTOMATICALLY"}, {0,2,"NO SAVE KEY: EVERY CHANGE IS KEPT"}, {0,2,"A NEW TAPE STARTS EMPTY"}, {0,2,"UNSAVED: A CHANGE NOT KEPT YET"},
        {0,2,"SAVE ERROR OR OFF: NOT SAVING"}, {0,1,"SHIFT T2, THEN HOLD REC + PLAY"}, {0,2,"STOP THE TAPE TO END; T3 CANCELS"}, {0,1,"ID LOCK: SHIFT TAN CLICK TWICE"} } },
};
static const HelpPage HELP_GROOVE[2] = {
    { "GROOVE: KNOBS", 8, { {1,0,"PRESET 1 TO 7, 1 IS OFF"}, {2,0,"INTENSITY 0 TO 100%"}, {3,0,"HUMAN TIMING 0 TO 100%"}, {4,0,"HUMAN VELOCITY 0 TO 100%"},
        {4,0,"CLICK: FIXED OR LIVE"}, {3,1,"SHIFT + CLICK: BACK TO GRID"}, {0,2,"KEYS PLAY THE DRUM"}, {0,2,"T2, T3: PLAY, STOP"} } },
    { "GROOVE: WHAT IT DOES", 8, { {0,2,"THE PATTERN IS NEVER CHANGED"}, {0,2,"INTENSITY: HOW FAR A PRESET MOVES"}, {0,2,"SWING: THE LARGER OF LANE, PRESET"}, {0,2,"HUMAN TIMING: UP TO 6 PULSES"},
        {0,2,"HUMAN VELOCITY: UP TO 15%"}, {0,0,"FIXED: THE SAME EVERY LOOP"}, {0,0,"LIVE: NEW EVERY LOOP"}, {0,2,"MAP: ORANGE LATE, BLUE EARLY"} } },
};
static const HelpPage HELP_FX[2] = {
    { "STEP FX: KNOBS", 8, { {1,0,"LANE 1 TO 8"}, {2,0,"STEP 1 TO 16"}, {2,1,"SHIFT: THE BAR YOU EDIT"}, {3,0,"PROBABILITY, 5% A DETENT"},
        {4,0,"NOT USED"}, {4,1,"SHIFT + CLICK: BACK TO GRID"}, {0,2,"KEYS PLAY THE DRUM"}, {0,2,"T2, T3: PLAY, STOP"} } },
    { "STEP FX: PROBABILITY", 8, { {0,0,"100%: THE STEP ALWAYS PLAYS"}, {0,0,"0%: THE STEP NEVER PLAYS"}, {0,0,"EACH PASS DRAWS AGAIN"}, {0,2,"THE STEP ITSELF IS NOT CHANGED"},
        {0,2,"ONLY A STEP THAT IS ON HAS ONE"}, {0,2,"ORANGE LINE ON GRID: BELOW 100%"}, {0,2,"SAVED WITH THE TAPE"}, {0,2,"A STEP TURNED OFF LOSES IT"} } },
};
static const HelpPage HELP_EDIT[2] = {
    { "EDIT: KNOBS", 8, { {1,0,"SCOPE: BAR, LANE OR PATTERN"}, {2,0,"TARGET: WHICH BAR OR LANE"}, {3,0,"ACTION: COPY PASTE CLEAR UNDO"}, {4,0,"CLICK: RUN THE ACTION"},
        {3,0,"CLICK: BACK TO THE GRID"}, {0,2,"STEPS ONLY: KEYS, MIX, LENGTH STAY"}, {0,2,"KEYS PLAY THE DRUM"}, {0,2,"T2, T3: PLAY, STOP"} } },
    { "EDIT: CLIPBOARD AND UNDO", 8, { {0,0,"COPY: AT ONCE, CHANGES NOTHING"}, {0,0,"PASTE, CLEAR, UNDO ASK FIRST"}, {4,0,"CLICK AGAIN: CONFIRM"}, {0,0,"ANY TURN OR WHITE CLICK: CANCEL"},
        {0,2,"PASTE NEEDS THE SAME SCOPE"}, {0,2,"UNDO: THE LAST PASTE OR CLEAR"}, {0,2,"KEPT IN MEMORY ONLY"}, {0,2,"A TAPE CHANGE CLEARS THEM"} } },
};
enum { HELP_COLS = 37 };

static const HelpPage* help_sheet(u32* np) {
    if (st.view) { *np = 2; return HELP_GROOVE; }
    if (st.fxv) { *np = 2; return HELP_FX; }
    if (st.edv) { *np = 2; return HELP_EDIT; }
    *np = (u32)HELP_MOST;
    return HELP_GRID;
}

static void paint_help(void* c) {
    u32 np;
    const HelpPage* pg = help_sheet(&np);
    u32 page = help_page;
    if (page >= np) page = np - 1u;
    const HelpPage* p = &pg[page];
    static const unsigned SW[5] = { 0, SWATCH_BLUE, SWATCH_TAN, SWATCH_WHITE, ORANGE };
    char* tx = st.text;
    op1f_paint_box(c, 0, 0, 480, 224, BG);
    op1f_paint_text(c, 4, 4, "HELP", ORANGE, 2);
    op1f_paint_text(c, 64, 4, p->title, INK, 2);
    { u32 a = put_number(tx, 0, page + 1u); a = put(tx, a, "/"); put_number(tx, a, np); op1f_paint_text(c, 480 - 4 - text_w(tx, 2), 4, tx, DIM, 2); }
    op1f_paint_box(c, 0, 22, 480, 1, RULE);
    for (u32 i = 0; i < p->n && i < 8u; ++i) {
        int y = 28 + (int)i * 22;
        const HelpRow* r = &p->row[i];
        if (r->sw) op1f_paint_box(c, 4, y - 2, 10, 20, SW[r->sw < 5u ? r->sw : 0u]);
        op1f_paint_text(c, 22, y, r->text, r->col == 1u ? HELP_SHIFT : r->col == 2u ? DIM : INK, 2);
    }
    op1f_paint_text(c, 4, 210, "RELEASE HELP: BACK   TURN ANY KNOB: NEXT PAGE", DIM, 1);
}

// The transport legend of the grid: what the three transport gestures do, or, while a tape start is armed or running, what to do next.
static void legend_pair(void* c, int* x, const char* key, const char* word) {
    op1f_paint_text(c, *x, LEG_Y, key, INK, 1);
    *x += text_w(key, 1) + 6;
    op1f_paint_text(c, *x, LEG_Y, word, DIM, 1);
    *x += text_w(word, 1) + 16;
}
static void paint_legend(void* c, u32 armed, u32 session) {
    int x = 4;
    if (session) {                                               // the tape started the pattern: the tape ends it
        op1f_paint_text(c, x, LEG_Y, "STOP THE TAPE TO END", TAPE_COL, 1);
        x += text_w("STOP THE TAPE TO END", 1) + 16;
        legend_pair(c, &x, "T3", "STOPS POCKET");
    } else if (armed) {                                          // armed: the unit's own REC and PLAY start the session
        op1f_paint_text(c, x, LEG_Y, "NOW HOLD REC AND PRESS PLAY", ORANGE, 1);
        x += text_w("NOW HOLD REC AND PRESS PLAY", 1) + 16;
        legend_pair(c, &x, "SHIFT+T2", "OR T3: CANCEL");
    } else {
        legend_pair(c, &x, "T2", "PLAY");
        legend_pair(c, &x, "T3", "STOP");
        legend_pair(c, &x, "SHIFT+T2", "ARM TAPE");
    }
    op1f_paint_text(c, 476 - text_w("HOLD HELP", 1), LEG_Y, "HOLD HELP", FAINT, 1);
}

static void paint(void* c, u32 now_ms) {
    char* tx = st.text;
    u32 tr = transport, pos = loop_pos, pb = play_bar, lw = learn_wait;
    u32 here = (tr == (u32)TR_PLAY && pb == st.ebar) ? 1u : 0u;   // the bar playing is the bar shown: the playhead shows
    op1f_paint_box(c, 0, 0, 480, 224, BG);

    // header: the transport on the left, a message or the state of the save on the right
    u32 armed = tape_armed, session = tape_session;
    if (tr == (u32)TR_PLAY) {
        unsigned col = session ? TAPE_COL : armed ? ORANGE : INK;
        for (int i = 0; i < 9; ++i) op1f_paint_box(c, 4, 4 + i, (i < 5 ? i + 1 : 9 - i) * 2 - 1, 1, col);   // a triangle
        u32 a = put(tx, 0, session ? "TAPE BAR " : armed ? "ARMED BAR " : "PLAY BAR "); put_number(tx, a, pb + 1u);
        op1f_paint_text(c, 20, 2, tx, col, 2);
    } else {
        op1f_paint_box(c, 5, 5, 8, 8, armed ? ORANGE : DIM);                                                    // a square
        op1f_paint_text(c, 20, 2, armed ? "TAPE ARMED" : "STOPPED", armed ? ORANGE : DIM, 2);
    }
    { u32 any = 0; for (u32 i = 0; i < (u32)LANES; ++i) if (lanes[i].solo) any = 1; if (any) op1f_paint_text(c, 170, 5, "SOLO", SOLO_COL, 1); }   // a soloed lane in either bank
    const char* m = 0;
    unsigned mcol = DIM;
    if (shown_where != (u32)DRUM) { m = "POCKET PLAYS THE DRUM ONLY"; mcol = ORANGE; }
    else if (lw) { u32 a = put(tx, 0, "LEARN: PRESS A DRUM KEY FOR "); put(tx, a, LANE_NAME[(lw - 1u) & 7u]); m = tx; mcol = ORANGE; }
    else if (st.msg_kind != (u32)MSG_NONE && st.msg_until && (int)(st.msg_until - now_ms) > 0) {
        u32 a = 0;
        if (st.msg_kind == (u32)MSG_STEP_OFF) { a = put(tx, a, "STEP "); a = put_number(tx, a, st.msg_arg + 1u); put(tx, a, " IS OFF"); }
        else if (st.msg_kind == (u32)MSG_LEARNED) { a = put(tx, a, LANE_NAME[st.msg_lane & 7u]); a = put(tx, a, " = KEY "); put_number(tx, a, st.msg_arg + 1u); mcol = INK; }
        else if (st.msg_kind == (u32)MSG_MUTE) { a = put(tx, a, LANE_NAME[st.msg_lane & 7u]); put(tx, a, st.msg_arg ? " MUTED" : " UNMUTED"); mcol = INK; }
        else if (st.msg_kind == (u32)MSG_SOLO) { a = put(tx, a, LANE_NAME[st.msg_lane & 7u]); put(tx, a, st.msg_arg ? " SOLO" : " SOLO OFF"); mcol = INK; }
        else if (st.msg_kind == (u32)MSG_EDIT) {
            u32 w = st.msg_lane, sc = (st.msg_arg >> 4) & 3u, tg = st.msg_arg & 15u;
            if (w == (u32)EM_EMPTY) put(tx, a, "CLIPBOARD IS EMPTY");
            else if (w == (u32)EM_WRONG) put(tx, a, "SCOPE DOES NOT MATCH THE CLIPBOARD");
            else if (w == (u32)EM_NOUNDO) put(tx, a, "NOTHING TO UNDO");
            else {
                a = put(tx, a, w == (u32)EM_COPIED ? "COPIED " : w == (u32)EM_PASTED ? "PASTED INTO " : w == (u32)EM_CLEARED ? "CLEARED " : "UNDONE: ");
                a = put(tx, a, SCOPE_NAME[sc < (u32)SCOPES ? sc : 0u]);
                if (sc != (u32)SC_PATTERN) { a = put(tx, a, " "); put_number(tx, a, tg + 1u); }
                mcol = INK;
            }
        }
        else if (st.msg_kind == (u32)MSG_LENGTH) { a = put(tx, a, "LENGTH "); a = put_number(tx, a, st.msg_arg); put(tx, a, st.msg_arg == 1u ? " BAR" : " BARS"); mcol = INK; }
        else if (st.msg_kind == (u32)MSG_NO_KEY) { a = put(tx, a, LANE_NAME[st.msg_lane & 7u]); put(tx, a, " HAS NO KEY: CLICK DARK BLUE"); mcol = ORANGE; }
        m = tx;
    }
    if (tp.st != (u32)TS_READY) {                                // the tape is not ready: its state, before any message
        m = tp.st == (u32)TS_LOCK ? "ID LOCK" : tp.st == (u32)TS_FLUSH ? "SAVING" : tp.st == (u32)TS_JOB ? "COPYING" : tp.st == (u32)TS_NONE ? "NO TAPE YET" : "LOADING";
        mcol = tp.st == (u32)TS_LOCK ? ORANGE : FAINT;
    }
    if (!m) {                                                    // the save state, only when it needs a look
        if (ps.disabled) { m = "SAVE OFF"; mcol = ORANGE; }
        else if (ps.fails) { m = "SAVE ERROR"; mcol = ORANGE; }
        else if (ps.dirty) { m = "UNSAVED"; mcol = FAINT; }
        else if (tp.bank_on && !tp.conf) { m = "ID WAIT"; mcol = FAINT; }   // saved, but the tape may not hold its id yet
    }
    if (m) op1f_paint_text(c, 476 - text_w(m, 1), 5, m, mcol, 1);

    if (st.view) { paint_groove(c); paint_tape_panel(c); return; }
    if (st.fxv) { paint_fx(c); paint_tape_panel(c); return; }
    if (st.edv) { paint_edit(c); paint_tape_panel(c); return; }

    // the bar map: a box a bar (dim past the length; the edited bar orange), a mark under the bar playing
    for (u32 b = 0; b < (u32)BARS_MOST; ++b) {
        int x = MAP_X + (int)b * (MAP_W + MAP_GAP);
        op1f_paint_box(c, x, MAP_Y, MAP_W, 4, b == st.ebar ? ORANGE : b < st.bars ? DIM : CELL_OFF);
        if (tr == (u32)TR_PLAY && b == pb) op1f_paint_box(c, x, MAP_Y + 5, MAP_W, 2, INK);
    }
    // the position strip (the playing step's cells are lit too, below), only on the bar playing
    u32 ps = step_of(pos);
    for (u32 s = 0; s < (u32)STEPS; ++s) op1f_paint_box(c, cell_x(s), STRIP_Y, CELL_W, 3, (here && s == ps) ? INK : RULE);

    // the lanes: the name, M and S, and the steps
    u32 bank = st.lane >> 2;                                     // the shown lanes follow the selected one: 1 to 4, or 5 to 8
    for (u32 row = 0; row < (u32)SHOWN; ++row) {
        u32 l = bank * (u32)SHOWN + row;
        const Lane* ln = &lanes[l];
        int y = LANE_Y + (int)row * LANE_H;
        u32 sel = l == st.lane ? 1u : 0u, learning = (lw && lw - 1u == l) ? 1u : 0u;
        if (learning) op1f_paint_box(c, 0, y, 80, LANE_H - 4, LANE_LEARN);
        else if (sel) op1f_paint_box(c, 0, y, 80, LANE_H - 4, LANE_FOCUS);
        u32 sounds = lane_plays(lanes, l);
        op1f_paint_text(c, 4, y + 4, LANE_NAME[l], learning ? ORANGE : !sounds ? FAINT : sel ? INK : DIM, 2);
        if (ln->mute) { op1f_paint_box(c, 60, y + 19, 9, 9, MUTE_COL); op1f_paint_text(c, 62, y + 20, "M", BG, 1); }
        if (ln->solo) { op1f_paint_box(c, 70, y + 19, 9, 9, SOLO_COL); op1f_paint_text(c, 72, y + 20, "S", BG, 1); }
        for (u32 s = 0; s < (u32)STEPS; ++s) {
            int x = cell_x(s), cy = y + 2;
            const Step* sp = &ln->steps[st.ebar * (u32)STEPS + s];
            if (sp->on) {
                op1f_paint_box(c, x, cy, CELL_W, CELL_H, sounds ? CELL_ON : CELL_ON_OUT);
                int h = 4 + (int)(((u32)sp->vel * 22u) >> 7);       // the velocity: the light part's height, 4 to 25 pixels
                op1f_paint_box(c, x, cy + CELL_H - h, CELL_W, h, !sounds ? CELL_VEL_OUT : ln->note1 ? INK : DIM);
            } else {
                op1f_paint_box(c, x, cy, CELL_W, CELL_H, (here && s == ps) ? (sounds ? CELL_PLAY : CELL_BEAT) : !sounds ? CELL_OFF_OUT : (s & 3u) == 0u ? CELL_BEAT : CELL_OFF);
            }
            if (sp->on && sp->cut) op1f_paint_box(c, x, cy, (int)g_scale((u32)CELL_W, 100u - 5u * (u32)sp->cut) + 1, 3, ORANGE);   // a probability below 100 %: a bar on the cell's top edge
            if (sel && s == st.step) frame_box(c, x - 2, cy - 2, CELL_W + 4, CELL_H + 4, 2, ORANGE);
        }
    }

    paint_tape_panel(c);

    // under the grid: what the selected lane needs (a key), and the groove while it is on
    const Lane* ln = &lanes[st.lane];
    const Step* sp = &ln->steps[st.ebar * (u32)STEPS + st.step];
    if (!ln->key1) op1f_paint_text(c, 4, CTX_Y, "NO KEY: DARK BLUE CLICK, THEN PRESS A DRUM KEY", ORANGE, 1);
    else { u32 a = put(tx, 0, "KEY "); put_number(tx, a, ln->key1); op1f_paint_text(c, 4, CTX_Y, tx, FAINT, 1); }
    if (st.gpreset || st.htime || st.hvel) {
        u32 a = put(tx, 0, "GROOVE ");
        if (st.gpreset) { a = put(tx, a, G_NAME[st.gpreset < (u32)G_PRESETS ? st.gpreset : 0u]); a = put(tx, a, " "); a = put_number(tx, a, st.gint); a = put(tx, a, "%"); }
        else a = put(tx, a, "OFF");
        if (st.htime || st.hvel) put(tx, a, st.hmode == (u32)H_LIVE ? " + HUMAN LIVE" : " + HUMAN");
        op1f_paint_text(c, 476 - text_w(tx, 1), CTX_Y, tx, ORANGE, 1);
    }

    // the encoders, in their physical order: their colour, what they set, the value now; a Shift value only while it is not the default
    for (u32 k = 0; k < 4u; ++k) enc_label(c, k, LABEL[k]);
    enc_value(c, 0, LANE_NAME[st.lane], INK);
    { put_number(tx, 0, st.step + 1u); enc_value(c, 1, tx, INK); }
    if (sp->on && sp->cut) { u32 a = put_number(tx, 0, 100u - 5u * (u32)sp->cut); put(tx, a, "%"); op1f_paint_text(c, 4 + 120 + 30, VAL_Y + 7, tx, ORANGE, 1); }
    else if (!sp->on) op1f_paint_text(c, 4 + 120 + 30, VAL_Y + 7, "OFF", FAINT, 1);
    if (st.bars > 1u) { u32 a = put(tx, 0, "BAR "); a = put_number(tx, a, st.ebar + 1u); a = put(tx, a, "/"); put_number(tx, a, st.bars); enc_tag(c, 1, 44, tx); }
    if (sp->on) { put_signed(tx, 0, sp->micro); enc_value(c, 2, tx, INK); } else enc_value(c, 2, "--", FAINT);
    if (sp->on) { put_number(tx, 0, sp->vel); enc_value(c, 3, tx, INK); } else enc_value(c, 3, "--", FAINT);
    if (ln->swing) { u32 a = put(tx, 0, "SWING "); a = put_number(tx, a, SWING_PCT[ln->swing]); put(tx, a, "%"); enc_tag(c, 2, 44, tx); }
    if (ln->offset) { u32 a = put(tx, 0, "OFFSET "); put_signed(tx, a, ln->offset); enc_tag(c, 3, 36, tx); }
    paint_legend(c, armed, session);
}

extern "C" void pocket_frame(const Op1fFrame* now) OP1F_NAMED("pocket_frame");
extern "C" void pocket_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!st.stood) {
        if (op1f_page_stand_in(&op1f_card_pocket, ASK, 0)) st.stood = 1;
        else if (!st.refusal_said) { st.refusal_said = 1; op1f_log(2, LOG_FILE, 2, "pocket: the base did not take its page"); }
    }
    if (!st.built) { pattern_start(); st.built = 1; st.dirty = 1; }
    tape_step(now);                                              // the tape's id, its pattern: before anything of the page acts
    u32 on_page = now->page == &op1f_card_pocket ? 1u : 0u;
    if (!on_page && learn_wait) { u32 was = op1f_mask(); learn_wait = 0; op1f_unmask(was); }   // learning ends with the page
    if (tp.st == (u32)TS_READY) { take_requests(now->ms); take_turns(now->ms); take_groove(now->ms); take_fx(now->ms); take_edit(now->ms); }
    if (live_on() && transport != (u32)TR_PLAY) { u32 was = op1f_mask(); Sched* lv = live_sched; op1f_unmask(was); if (lv && lv->cycle) st.dirty = 1; }   // LIVE, stopped: cycle 0 again
    prob_seed = st.hseed;                                        // before the schedule it belongs to is published
    if (st.dirty) publish();
    else prepare_next();
    persist_step(now);
    {   // the lane the step keys toggle, and the lane a waiting learn is for, follow the selection
        u32 was = op1f_mask();
        sel_lane_pub = st.lane;
        sel_bar_pub = st.ebar;
        bars_want = st.bars;
        groove_view = st.view;
        fx_view = st.fxv;
        edit_view = st.edv;
        hum_live_pub = live_on();
        if (learn_wait) learn_wait = st.lane + 1u;
        op1f_unmask(was);
    }
    if (help_open && !on_page) help_set(0);                      // the page went away with HELP held: no sheet outlives it
    if (on_page && now->canvas != 0) { if (help_open) paint_help(now->canvas); else paint(now->canvas, now->ms); }
    if (st.countdown) { --st.countdown; return; }
    st.countdown = PERIOD_FRAMES;
    {   // trouble only: a note the base refused, no voice free, late or skipped pulses, a lost request, a cut pulse, a LIVE cycle repeated
        u32 sig = refused + voice_full * 3u + gaps * 5u + late_skipped * 7u + q_lost * 11u + pulse_cut * 13u + cycles_same * 17u;
        if (sig != st.last_sig && st.lines < (u32)LOG_MOST) {
            st.last_sig = sig; ++st.lines;
            op1f_log(3, LOG_FILE, 4, "pocket: %u refused, %u without voice, %u pulses late, %u late skipped, %u requests lost, %u pulses cut, %u LIVE cycles repeated",
                     refused, voice_full, gaps, late_skipped, q_lost, pulse_cut, cycles_same);
        }
    }
}
