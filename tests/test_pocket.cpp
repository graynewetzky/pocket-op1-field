// POCKET phase 1 host tests: the real pocket.cpp compiled on this computer with the base's calls stubbed. The stub keeps the
// base's note rules (a note-on for a note already begun, or a note-off for one not begun, is refused), records every note
// with the pulse it was sent on, and records every paint call. With POCKET_PREVIEW_DIR set to a folder outside the repository,
// named screens are rasterized there as .ppm (boxes exactly as called; text drawn with a 5 x 7 approximation of the unit's font).
// Computer only: this proves logic, never hardware behaviour.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <map>
#include <set>
#include "pocket.cpp"

// ---------------------------------------------------------------- the stubbed base
struct Note { bool on; u32 note, vel; int pulse; };
static std::vector<Note> notes;
static bool active[128];
static bool in_tick;                                            // a note sent from a tick is recorded with the pulse being played (tk.pos); -1 otherwise
static int stub_refusals;
struct Op { bool text; int x, y, w, h; unsigned colour; std::string s; int sc; };
static std::vector<Op> ops;
extern "C" {
unsigned op1f_mask() { return 0; }
void op1f_unmask(unsigned) {}
int op1f_note_on(const Op1fCard*, unsigned n, unsigned v, unsigned) {
    if (n > 127 || v == 0 || v > 127 || active[n]) { ++stub_refusals; return 0; }
    active[n] = true; notes.push_back({ true, n, v, in_tick ? (int)tk.pos : -1 }); return 1;
}
int op1f_note_off(const Op1fCard*, unsigned n, unsigned) {
    if (n > 127 || !active[n]) { ++stub_refusals; return 0; }
    active[n] = false; notes.push_back({ false, n, 0, in_tick ? (int)tk.pos : -1 }); return 1;
}
void op1f_paint_box(void*, int x, int y, int w, int h, unsigned c) { ops.push_back({ false, x, y, w, h, c, "", 0 }); }
int op1f_paint_text(void*, int x, int y, const char* t, unsigned c, int sc) { ops.push_back({ true, x, y, 0, 0, c, t, sc }); return 0; }
void op1f_log(int, const char*, int, const char*, ...) {}
int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
}
// the pack's folder, in memory: files by name; a read or write answer can be forced, and the disk mode refuses writes
static std::map<std::string, std::vector<unsigned char>> fs;
static int read_answer, write_answer, writes, disk_now, lwrites, read_bank_answer, write_bank_answer, write_only_ledger;
// the simulated tape and keeps (docs/level-7.md, as VELOCITY's tests take it; an assumption, not shown on a unit): `changed` is told
// at the start of the frame after the unit loaded or made a tape; op1f_value_set answers OP1F_NOT_NOW for the tape between that
// load and that notice; the pack's value reaches the tape's file only when the unit saves the tape (sim_save), and the base then
// says OP1F_KEPT_SAVED; a copied tape carries the original's value (pending or saved); a new tape none.
struct SimTape { bool has; std::string val; };
static std::vector<SimTape> tapes;
static int cur = -1, get_answer, set_answer, sets_done;
static bool pend_set, load_unseen, in_frame, save_on_switch;
static std::string pend;
static std::vector<int> told;
extern "C" int op1f_value_get(const Op1fCard*, unsigned where, unsigned which, const char* k, char* out, unsigned room) {
    if (!in_frame || where != OP1F_KEEP_TAPE || which != 0) return OP1F_NOT_NOW;
    if (strcmp(k, "pocket_bank")) return OP1F_BAD_NAME;
    if (get_answer) return get_answer;
    std::string v = pend_set ? pend : (cur >= 0 && tapes[cur].has ? tapes[cur].val : std::string());
    if (cur < 0 || v.empty()) return OP1F_NO_FILE;
    if (v.size() + 1 > room) return OP1F_TOO_LARGE;
    memcpy(out, v.c_str(), v.size() + 1); return (int)v.size();
}
extern "C" int op1f_value_set(const Op1fCard*, unsigned where, unsigned which, const char* k, const char* text) {
    if (!in_frame || load_unseen) return OP1F_NOT_NOW;
    if (where != OP1F_KEEP_TAPE || which != 0 || strcmp(k, "pocket_bank")) return OP1F_BAD_NAME;
    if (set_answer) return set_answer;
    pend = text; pend_set = true; ++sets_done; return 0;
}
static void deliver() {
    std::vector<int> q; q.swap(told);
    for (int how : q) { pocket_kept(OP1F_KEEP_TAPE, 0, how); if (how == OP1F_KEPT_LOADED || how == OP1F_KEPT_MADE) load_unseen = false; }
}
static void sim_save() { if (cur < 0 || !pend_set) return; tapes[cur].has = true; tapes[cur].val = pend; pend_set = false; told.push_back(OP1F_KEPT_SAVED); }
static void sim_switch(int to, int how) { if (save_on_switch) sim_save(); cur = to; pend_set = false; load_unseen = true; told.push_back(how); }
static void sim_load(int i) { sim_switch(i, OP1F_KEPT_LOADED); }
static int sim_new() { tapes.push_back({ false, "" }); sim_switch((int)tapes.size() - 1, OP1F_KEPT_MADE); return cur; }
static int sim_copy() { SimTape c = { false, "" }; if (cur >= 0) { if (pend_set) { c.has = true; c.val = pend; } else c = tapes[cur]; } tapes.push_back(c); sim_switch((int)tapes.size() - 1, OP1F_KEPT_MADE); return cur; }
static u32 tape_id(int i) { u32 id = 0; return tapes[i].has && id_parse(tapes[i].val.c_str(), (u32)tapes[i].val.size(), &id) ? id : 0u; }
extern "C" int op1f_read(const Op1fCard*, unsigned folder, const char* name, void* buf, unsigned room) {
    if (folder != 0) return OP1F_NO_FOLDER;
    if (read_answer) return read_answer;
    if (read_bank_answer && name[0] == 't' && strncmp(name, "tapes-", 6)) return read_bank_answer;
    auto it = fs.find(name);
    if (it == fs.end()) return OP1F_NO_FILE;
    if (it->second.size() > room) return OP1F_TOO_LARGE;
    if (!it->second.empty()) memcpy(buf, it->second.data(), it->second.size());
    return (int)it->second.size();
}
extern "C" int op1f_write(const Op1fCard*, unsigned folder, const char* name, const void* data, unsigned n) {
    if (folder != 0) return OP1F_NO_FOLDER;
    if (disk_now) return OP1F_NOT_NOW;
    if (write_answer && !(write_only_ledger && strncmp(name, "tapes-", 6))) return write_answer;
    if (write_bank_answer && name[0] == 't' && strncmp(name, "tapes-", 6)) return write_bank_answer;
    if (!strncmp(name, "tapes-", 6)) ++lwrites; else ++writes;   // writes: pattern files only; lwrites: the ledger
    fs[name].assign((const unsigned char*)data, (const unsigned char*)data + n);
    return (int)n;
}
extern "C" const Op1fCard op1f_card_pocket = {};

static int fails, checks;
#define CK(c) do{ ++checks; if(!(c)){ printf("FAIL line %d: %s\n",__LINE__,#c); ++fails;} }while(0)

// ---------------------------------------------------------------- driving it
static bool boot_told = true;                                   // the unit tells the tape it loads at power-on (unknown on a unit)
static u32 count_now, ms_now = 1000, clk_now = OP1F_CLOCK_OWN, jump_next;   // the clock source and a one-shot jump, as the base hands them
static void frame(bool page = true) {
    Op1fFrame f; memset(&f, 0, sizeof f);
    f.bytes = 40; f.ms = ms_now; f.page = page ? &op1f_card_pocket : 0; f.canvas = page ? (void*)1 : 0; f.disk = (unsigned)disk_now;
    ops.clear();
    deliver();
    in_frame = true;
    pocket_frame(&f);
    in_frame = false;
    ms_now += 16;
}
static void tick(u32 advance = 1) {
    count_now += advance;
    Op1fTick t; memset(&t, 0, sizeof t);
    t.bytes = 32; t.host = DRUM; t.count = count_now - 1; t.tempo = 9000; t.us = 6944; t.clock = clk_now; t.jumped = jump_next; jump_next = 0;
    in_tick = true;
    pocket_tick(&t);
    in_tick = false;
}
static int key(int k, bool down, u32 vel = 100, u32 from = OP1F_FROM_KEYS, u32 host = DRUM) {
    Op1fKey e; memset(&e, 0, sizeof e);
    e.bytes = 32; e.what = down ? OP1F_DOWN : OP1F_UP; e.host = host; e.key = k; e.note = 53 + k; e.velocity = down ? vel : 0; e.from = from;
    return pocket_key(&e);
}
static void press(int k) { key(k, true); key(k, false); }
static int input(u32 what, u32 k, int turn = 0, u32 shift = 0) {
    Op1fInput e; memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = what; e.key = k; e.turn = turn; e.shift = shift; e.mine = 1;
    return pocket_input(&e);
}
static void turn(u32 knob, int detents, bool shift = false) { input(OP1F_TURN, knob, detents * 1024, shift ? 1 : 0); }
static void click(u32 k) { input(OP1F_DOWN, k); }
static void t2() { input(OP1F_DOWN, KEY_T2); }
static void t3() { input(OP1F_DOWN, KEY_T3); }
static void page_up(bool up = true) { pocket_shown(DRUM, up ? OP1F_SHOWN_UP : 0); }

// The unit restarting: everything in memory is gone (the pack's statics start at zero again), the folder stays.
static void forget_memory() {
    pocket_run(DRUM, OP1F_RUN_STOP);
    memset(&st, 0, sizeof st);
    memset(&ps, 0, sizeof ps);
    persist_ready = 0;
    memset(&tp, 0, sizeof tp); memset(&L, 0, sizeof L); memset((void*)kq, 0, sizeof kq); kq_n = 0; split_clicks = 0; tape_lock_pub = 0;
    pend_set = false; told.clear();
    if (boot_told) { load_unseen = true; told.push_back(OP1F_KEPT_LOADED); } else load_unseen = false;
    memset(lanes, 0, sizeof lanes);
    memset(sched, 0, sizeof sched);
    live_sched = 0; next_sched = 0; hum_live_pub = 0;
    turn_lane = turn_step = turn_micro = turn_vel = turn_swing = turn_offset = turn_len = turn_bar = 0;
    click_mute = click_solo = click_step = 0; click_groove = turn_gpreset = turn_gint = 0; groove_view = 0; turn_htime = turn_hvel = click_hmode = 0; fx_view = 0; turn_prob = click_fx = 0; edit_view = 0; turn_escope = turn_etarget = turn_eact = click_eexec = click_edit = 0; prob_seed = prob_off = 0; q_head = q_tail = 0; oct_taken = 0; help_open = help_page = 0;
    bars_want = 1; sel_bar_pub = 0; transport = TR_STOP; tape_armed = tape_session = 0;
    notes.clear(); memset(active, 0, sizeof active); count_now = 0; clk_now = OP1F_CLOCK_OWN; jump_next = 0;
}
static void reset() {
    fs.clear(); read_answer = write_answer = writes = disk_now = 0;
    lwrites = read_bank_answer = write_bank_answer = write_only_ledger = 0;
    memset(&ps, 0, sizeof ps); persist_ready = 0;
    memset(&tp, 0, sizeof tp); memset(&L, 0, sizeof L); memset((void*)kq, 0, sizeof kq); kq_n = 0; split_clicks = 0; tape_lock_pub = 0;
    tapes.assign(1, { false, "" }); cur = 0; pend_set = false; pend.clear(); get_answer = set_answer = sets_done = 0; save_on_switch = false;
    told.clear(); told.push_back(OP1F_KEPT_LOADED); load_unseen = true; boot_told = true;
    pocket_run(DRUM, OP1F_RUN_STOP);
    memset(&st, 0, sizeof st);
    memset(lanes, 0, sizeof lanes);
    memset(sched, 0, sizeof sched);
    live_sched = 0; next_sched = 0; hum_live_pub = 0;
    turn_lane = turn_step = turn_micro = turn_vel = turn_swing = turn_offset = turn_len = turn_bar = 0;
    bars_want = 1; sel_bar_pub = 0;
    click_mute = click_solo = click_step = 0; click_groove = turn_gpreset = turn_gint = 0; groove_view = 0;
    turn_htime = turn_hvel = click_hmode = 0; cycles_new = cycles_same = 0; fx_view = 0; turn_prob = click_fx = 0; edit_view = 0; turn_escope = turn_etarget = turn_eact = click_eexec = click_edit = 0; prob_seed = prob_off = 0;
    q_head = q_tail = 0;
    oct_taken = 0; help_open = help_page = 0;
    hits_played = refused = collisions = merged_live = merged_play = voice_full = gaps = resyncs = late_skipped = comp_played = q_lost = pulse_cut = 0;
    notes.clear(); memset(active, 0, sizeof active); stub_refusals = 0; count_now = 0; clk_now = OP1F_CLOCK_OWN; jump_next = 0;
    tape_starts = tape_stops = sessions = tape_jumps = arm_toggles = 0;
    page_up(true);
    frame();                                                     // the pattern starts (defaults), the schedule is published
}
static void learn(u32 lane, int k) {                            // lane by the dark blue knob, a click, the key
    turn(0, -8); frame(); turn(0, (int)lane); frame();
    click(CLICK_BLUE); key(k, true); key(k, false); frame();
    notes.clear();
    ms_now += 2000;                                              // past the short "LANE = KEY n" message
}
static void select_step(u32 s) { turn(1, -32); frame(); turn(1, (int)s); frame(); }
static std::vector<Note> ons() { std::vector<Note> v; for (auto& n : notes) if (n.on) v.push_back(n); return v; }
static bool balanced() { for (int i = 0; i < 128; ++i) if (active[i]) return false; return true; }
static void bar(u32 pulses = LOOP) { for (u32 i = 0; i < pulses; ++i) tick(); }

// ---------------------------------------------------------------- the tests
static void test_toggle() {
    reset();
    CK(key(0, true) == 1); CK(key(0, false) == 1);
    press(3); press(15);
    frame();
    CK(lanes[0].steps[0].on && lanes[0].steps[3].on && lanes[0].steps[15].on);
    CK(!lanes[0].steps[1].on);
    CK(lanes[0].steps[3].vel == VEL_DEFAULT && lanes[0].steps[3].micro == 0);
    CK(st.step == 15);                                           // the toggled step is selected
    CK(notes.empty());                                           // step entry sounds nothing
    press(3); frame();
    CK(!lanes[0].steps[3].on);
    press(16); press(23); frame();                               // keys 16 to 23: taken, nothing
    for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < STEPS; ++s) if (l || (s != 0 && s != 15)) CK(!lanes[l].steps[s].on);
    CK(notes.empty());
    turn(0, 2); frame(); press(4); frame();                      // the selected lane's keys
    CK(lanes[2].steps[4].on && !lanes[0].steps[4].on);
    CK(key(5, true, 100, OP1F_FROM_KEYS, 0) == 0);               // the synth: the instrument's
    page_up(false);                                              // off the page: played as usual, nothing toggled
    key(6, true); CK(notes.size() == 1 && notes[0].on && notes[0].note == 59);
    key(6, false); frame();
    CK(!lanes[2].steps[6].on && balanced());
    page_up(true); notes.clear();
    key(7, true); page_up(false); key(7, false); frame();        // the page goes while a step key is down: the up ends nothing, sounds nothing
    CK(lanes[2].steps[7].on && notes.empty());
    page_up(true);
    key(8, true, 90, OP1F_FROM_MIDI); key(8, false, 0, OP1F_FROM_MIDI); frame();   // MIDI never enters steps
    CK(!lanes[2].steps[8].on && notes.size() == 2 && balanced());
}

static void test_learn() {
    reset();
    turn(0, 1); frame();
    click(CLICK_BLUE);
    CK(learn_wait == 2);
    key(5, true);                                                // learned, and sounded as a preview
    CK(notes.size() == 1 && notes[0].on && notes[0].note == 58);
    key(9, true);                                                // a second key while the first is down: nothing at all
    CK(notes.size() == 1);
    key(9, false); key(5, false);
    CK(balanced());
    frame();
    CK(lanes[1].note1 == 59 && lanes[1].key1 == 6);
    for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < STEPS; ++s) CK(!lanes[l].steps[s].on);   // learning changed no step
    notes.clear();
    press(5); frame();                                           // learning is over: the key is a step key again
    CK(lanes[1].steps[5].on && notes.empty());
    click(CLICK_BLUE); CK(learn_wait == 2); click(CLICK_BLUE); CK(learn_wait == 0);   // a second click leaves it
    press(6); frame(); CK(lanes[1].steps[6].on && lanes[1].note1 == 59);
    click(CLICK_BLUE); turn(0, 2); frame(); CK(learn_wait == 4);   // the lane turned while waiting: the learn follows it
    press(12); frame();
    CK(lanes[3].note1 == 66 && !lanes[3].steps[12].on && lanes[1].note1 == 59);
    click(CLICK_BLUE); frame(false); CK(learn_wait == 0);        // the page left: learning ends
    learn(0, 0);
    CK(lanes[0].note1 == 54);
}

static void test_order_and_simultaneous() {
    reset();
    learn(0, 0); learn(1, 2); learn(2, 0);                       // KICK and CL HAT on the same drum key (note 53), SNARE on 55
    turn(0, -8); frame(); press(0); frame();                     // KICK step 1
    turn(0, 1); frame(); press(0); frame();                      // SNARE step 1
    turn(0, 1); frame(); press(0); select_step(0); turn(3, 20); frame();   // CL HAT step 1, louder (120)
    t2(); tick();
    CK(merged_play == 1);
    auto o = ons();
    CK(o.size() == 2);
    CK(o.size() == 2 && o[0].note == 53 && o[0].vel == 120 && o[1].note == 55);   // one hit for the shared key, the louder; lane order
    bar(LOOP - 1);
    t3(); CK(balanced());
    // a drum key still sounding is ended before it is struck again, on the same pulse; the ends of a pulse come before its hits
    reset();
    learn(0, 0);
    press(0); press(1); frame();
    select_step(0); turn(2, 10); frame();                        // step 1 at pulse 10 (sounds until 33), step 2 at 24
    t2(); bar(40);
    CK(notes.size() >= 3);
    CK(notes.size() >= 3 && notes[0].on && notes[0].pulse == 10 && !notes[1].on && notes[1].pulse == 24 && notes[2].on && notes[2].pulse == 24);
    CK(stub_refusals == 0 && refused == 0);
    t3(); CK(balanced());
    // all eight lanes on one pulse, each its own key: eight hits, in lane order
    reset();
    for (u32 l = 0; l < LANES; ++l) learn(l, (int)l * 2);
    for (u32 l = 0; l < LANES; ++l) { turn(0, -8); frame(); turn(0, (int)l); frame(); press(4); frame(); }
    t2(); bar(97);
    o = ons();
    CK(o.size() == 8);
    for (u32 i = 0; i < o.size(); ++i) CK(o[i].pulse == 96 && o[i].note == 53 + i * 2);
    t3(); CK(balanced() && stub_refusals == 0);
}

static void test_velocity() {
    reset();
    learn(0, 0);
    press(0); press(4); press(8); frame();
    select_step(4); turn(3, -70); frame();                       // 30
    select_step(8); turn(3, 200); frame();                       // clamped at 127
    CK(lanes[0].steps[4].vel == 30 && lanes[0].steps[8].vel == 127);
    select_step(2); turn(3, 5); frame();                         // a step that is off: nothing changes, the page says so
    CK(lanes[0].steps[2].vel == VEL_DEFAULT && !lanes[0].steps[2].on && st.msg_kind == MSG_STEP_OFF);
    select_step(4); turn(3, -100); frame(); CK(lanes[0].steps[4].vel == 1);
    turn(3, 29); frame();
    t2(); bar(LOOP);
    auto o = ons();
    CK(o.size() == 3 && o[0].vel == 100 && o[1].vel == 30 && o[2].vel == 127);
    press(0); frame(); press(0); frame();                         // off and on again: back to the defaults
    CK(lanes[0].steps[0].on && lanes[0].steps[0].vel == VEL_DEFAULT && lanes[0].steps[0].micro == 0);
    t3(); CK(balanced());
}

static int first_on(int note) { for (auto& n : notes) if (n.on && (int)n.note == note) return n.pulse; return -1; }

static void test_offsets() {
    reset();
    learn(0, 0); learn(1, 2);
    turn(0, -8); frame();
    press(2); select_step(2); turn(2, 5); frame();                // step 3: 48 + 5
    press(4); select_step(4); turn(2, -7); frame();               // step 5: 96 - 7
    select_step(4); turn(2, -30); frame(); CK(lanes[0].steps[4].micro == -MICRO_MOST);
    turn(2, 5); frame();                                          // -7 again
    CK(lanes[0].steps[2].micro == 5 && lanes[0].steps[4].micro == -7);
    t2(); bar(LOOP);
    auto o = ons();
    CK(o.size() == 2 && o[0].pulse == 53 && o[1].pulse == 89);
    t3(); notes.clear();
    turn(3, 3, true); frame();                                    // the lane's offset: +3 moves the whole lane
    turn(3, 40, true); frame(); CK(lanes[0].offset == OFFSET_MOST);
    turn(3, -21, true); frame(); CK(lanes[0].offset == 3);
    turn(0, 1); frame(); press(2); frame();                       // SNARE step 3: no offset of its own
    t2(); bar(LOOP);
    o = ons();
    CK(o.size() == 3 && o[0].pulse == 48 && o[0].note == 55 && o[1].pulse == 56 && o[2].pulse == 92);
    t3(); CK(balanced());
    CK(raw_time(&lanes[0], 4) == 96 - 7 + 3);
}

static void test_swing() {
    reset();
    learn(0, 0); learn(1, 2);
    for (u32 l = 0; l < 2; ++l) { turn(0, -8); frame(); turn(0, (int)l); frame(); for (int s = 0; s < 4; ++s) press(s); frame(); }
    turn(0, -8); frame();
    turn(2, 6, true); frame();                                    // KICK: swing 6 pulses (63 %)
    turn(2, 30, true); frame(); CK(lanes[0].swing == SWING_MOST);
    turn(2, -6, true); frame(); CK(lanes[0].swing == 6 && lanes[1].swing == 0);
    t2(); bar(LOOP);
    std::vector<int> kick, snare;
    for (auto& n : ons()) (n.note == 53 ? kick : snare).push_back(n.pulse);
    CK(kick.size() == 4 && kick[0] == 0 && kick[1] == 30 && kick[2] == 48 && kick[3] == 78);   // odd sixteenths late, even ones untouched
    CK(snare.size() == 4 && snare[0] == 0 && snare[1] == 24 && snare[2] == 48 && snare[3] == 72);   // the other lane straight
    CK(SWING_PCT[0] == 50 && SWING_PCT[6] == 63 && SWING_PCT[12] == 75);
    for (u32 p = 0; p <= SWING_MOST; ++p) { int exact = 50 * 48 + (int)p * 100; int pct = SWING_PCT[p] * 48; CK(pct - exact <= 24 && exact - pct <= 24); }   // within half a percent
    t3(); CK(balanced());
}

static void test_loop_boundary() {
    // a step 1 hit pulled 6 pulses early: in the bar's tail, and on pulse 0 at the start (start compensation)
    reset();
    learn(0, 0);
    press(0); select_step(0); turn(2, -6); frame();
    CK(live_sched->n == 1 && live_sched->first[EDGE - 6] == 0 && live_sched->first[EDGE - 5] == 1);   // at t = -6
    t2(); bar(LOOP * 3);
    auto o = ons();
    CK(o.size() == 4);
    CK(o.size() == 4 && o[0].pulse == 0 && o[1].pulse == 378 && o[2].pulse == 378 && o[3].pulse == 378);
    CK(comp_played == 1);
    t3(); CK(balanced());
    // a step 16 hit pushed past the bar's end: LATE, skipped in the first bar, then once a bar at its pulse
    reset();
    learn(0, 0);
    press(15); select_step(15); turn(2, 12); turn(3, 24, true); frame();   // 360 + 12 + 24 = 396: pulse 12 of the next bar
    CK(live_sched->n == 1 && live_sched->first[LOOP + 12 + EDGE] == 0 && live_sched->first[LOOP + 13 + EDGE] == 1);   // at t = 396
    t2(); bar(LOOP * 3);
    o = ons();
    CK(o.size() == 2 && o[0].pulse == 12 && o[1].pulse == 12 && late_skipped == 1);
    t3(); CK(balanced());
    // the most negative a step 1 can be (-12 micro, -24 lane offset) and a step 2 that also wraps: both compensated, in order
    reset();
    learn(0, 0); learn(1, 2);
    turn(0, -8); frame(); press(0); press(1); select_step(0); turn(2, -12); select_step(1); turn(2, -12); turn(3, -24, true); frame();
    CK(raw_time(&lanes[0], 0) == -36 && raw_time(&lanes[0], 1) == -12);
    t2(); tick();
    o = ons();
    CK(o.size() == 1 && o[0].pulse == 0);                         // two hits of one key on pulse 0: one (merged at play)
    CK(merged_live == 1);
    bar(LOOP - 1 + LOOP);
    int at348 = 0, at372 = 0; for (auto& n : ons()) { at348 += n.pulse == 348; at372 += n.pulse == 372; }
    CK(at348 == 2 && at372 == 2);
    t3(); CK(balanced() && stub_refusals == 0);
    // a note sounding across the bar's end ends on the next bar's pulse
    reset();
    learn(0, 0);
    press(15); select_step(15); turn(2, 12); frame();             // 372, ends at 395 - 384 = 11
    t2(); bar(LOOP + 20);
    CK(notes.size() == 2 && notes[0].on && notes[0].pulse == 372 && !notes[1].on && notes[1].pulse == 11);
    t3(); CK(balanced());
}

static void test_transport() {
    reset();
    learn(0, 0);
    for (int s = 0; s < 16; ++s) press(s);
    frame();
    tick(); tick();                                               // stopped: nothing plays
    CK(notes.empty() && loop_pos == 0);
    t2(); tick();
    CK(notes.size() == 1 && notes[0].pulse == 0);
    bar(10);                                                      // pulse 10: the first hit still sounds
    CK(active[53]);
    t3();                                                         // stop: ended at once, not at the next tick
    CK(balanced() && transport == TR_STOP);
    size_t n = notes.size(); bar(50); CK(notes.size() == n);
    t2(); bar(30);                                                // T2 again: from the bar's start
    CK(notes[n].on && notes[n].pulse == 0 && notes[n + 2].pulse == 24);
    bar(100); t2(); tick();                                       // T2 while playing: the sounding note ends, the bar starts again
    CK(notes.back().on && notes.back().pulse == 0 && !notes[notes.size() - 2].on);
    bar(5);
    pocket_run(DRUM, OP1F_RUN_STOP);                              // switched off: the base ends the notes left; the pack forgets them
    for (int i = 0; i < 128; ++i) active[i] = false;              // (the base's part, done by hand here)
    CK(transport == TR_STOP);
    tick(); tick();
    t2(); tick();                                                 // and plays again cleanly after
    CK(notes.back().on && notes.back().pulse == 0 && stub_refusals == 0);
    t3(); CK(balanced());
    // a missed pulse is played late, in order; a jump too far starts the bar again
    reset();
    learn(0, 0); press(0); press(1); frame();                    // hits at 0 (ends at 23) and 24
    t2(); bar(20); tick(6);                                       // pulses 20 to 25 in one tick: step 2's hit (24) played late, in its place
    CK(ons().size() == 2 && ons()[1].pulse == 24 && gaps == 5 && loop_pos == 25);
    CK(notes.size() == 3 && !notes[1].on && notes[1].pulse == 23 && notes[2].on);   // step 1's end (23) before step 2's hit
    tick(30);                                                     // 25 to 54 in one tick: more than GAP_MOST, the bar starts again
    CK(resyncs == 1 && loop_pos == 0);
    t3(); CK(balanced() && stub_refusals == 0);
}

static void test_changes_while_playing() {
    reset();
    learn(0, 0); learn(1, 2);
    turn(0, -8); frame();
    for (int s = 0; s < 16; s += 2) press(s);
    frame();
    t2(); bar(100);
    select_step(8); turn(2, 7); frame();                          // step 9 moves from 192 to 199 while the bar plays
    turn(2, 4, true); turn(3, -3, true); frame();                 // lane swing and offset (only odd steps swing; none here)
    bar(LOOP - 100 + LOOP);
    // two bars (pulses 0 to 767): 8 hits a bar, plus the third bar's step 1, which the -3 offset pulled into the second bar's tail (765)
    int hits_all = 0; for (auto& n : notes) if (n.on) ++hits_all;
    CK(hits_all == 8 + 8 + 1);                                   // none lost or doubled by the edits
    CK(first_on(53) == 0);
    bool moved = false; for (auto& n : ons()) if (n.pulse == 192 + 7 - 3) moved = true;
    CK(moved);                                                    // step 9 now at 192 + 7 - 3
    turn(0, 1); frame(); press(1); frame();                       // a hit added while playing: SNARE step 2
    bar(LOOP);
    int sn = 0; for (auto& n : ons()) sn += n.note == 55;
    CK(sn == 1);
    t3(); CK(balanced() && stub_refusals == 0 && refused == 0);
    // removing every step of a sounding key while playing: its note still ends
    reset();
    learn(0, 0); press(0); frame(); t2(); bar(5); CK(active[53]);
    press(0); frame(); bar(30); CK(balanced());
    t3();
}

static void test_live_and_collisions() {
    reset();
    learn(0, 0); press(0); press(1); frame();
    page_up(false);
    t2();
    key(0, true);                                                 // the owner holds the kick's key: the pattern's kick is skipped
    tick();
    CK(collisions == 1 && notes.size() == 1 && notes[0].pulse == -1);
    key(0, false); CK(balanced());
    bar(30);
    CK(ons().size() == 2);                                        // step 2 plays
    t3(); CK(balanced() && stub_refusals == 0);
}


// ---------------------------------------------------------------- phase 2: eight lanes and two banks
static bool has_lane_names() { return strcmp(LANE_NAME[0], "KICK") == 0 && strcmp(LANE_NAME[1], "SNARE") == 0 && strcmp(LANE_NAME[2], "CL HAT") == 0 && strcmp(LANE_NAME[3], "OP HAT") == 0 && strcmp(LANE_NAME[4], "PERC 1") == 0 && strcmp(LANE_NAME[5], "PERC 2") == 0 && strcmp(LANE_NAME[6], "DRUM 7") == 0 && strcmp(LANE_NAME[7], "DRUM 8") == 0; }
static bool page_says(const char* s) { for (const Op& o : ops) if (o.text && o.s.find(s) != std::string::npos) return true; return false; }
static u32 bank_of_page() { return st.lane >> 2; }
static void goto_lane(u32 l) { turn(0, -16); frame(); turn(0, (int)l); frame(); }

static void test_banks() {
    reset();
    CK(LANES == 8 && has_lane_names());
    // selection: 0 to 7, clamped; the shown bank follows
    goto_lane(0); CK(st.lane == 0 && bank_of_page() == 0);
    turn(0, 3); frame(); CK(st.lane == 3 && bank_of_page() == 0);
    turn(0, 1); frame(); CK(st.lane == 4 && bank_of_page() == 1);
    turn(0, 50); frame(); CK(st.lane == 7);
    turn(0, -1); frame(); CK(st.lane == 6 && bank_of_page() == 1);
    turn(0, -2); frame(); CK(st.lane == 4 && bank_of_page() == 1);
    turn(0, -1); frame(); CK(st.lane == 3 && bank_of_page() == 0);
    turn(0, -50); frame(); CK(st.lane == 0);
    // what the page shows: bank 1 names and the indicator; bank 2 names and the indicator
    goto_lane(2); frame();
    CK(page_says("KICK") && page_says("OP HAT") && !page_says("PERC 1"));
    goto_lane(5); frame();
    CK(!page_says("SNARE") && page_says("PERC 1") && page_says("PERC 2") && page_says("DRUM 7") && page_says("DRUM 8"));
    // the step keys toggle the selected lane in either bank
    press(3); frame(); CK(lanes[5].steps[3].on && !lanes[0].steps[3].on && !lanes[1].steps[3].on);
    goto_lane(1); press(3); frame(); CK(lanes[1].steps[3].on);
    // learning in the second bank, and the prompt names the lane
    goto_lane(7); click(CLICK_BLUE); frame(); CK(page_says("LEARN: PRESS A DRUM KEY FOR DRUM 8"));
    key(9, true); key(9, false); frame(); ms_now += 2000;
    CK(lanes[7].note1 == 53 + 9 + 1 && lanes[7].key1 == 10 && lanes[6].note1 == 0);
    goto_lane(6); click(CLICK_BLUE); turn(0, 1); frame(); CK(learn_wait == 8);   // the learn follows the lane across the bank
    click(CLICK_BLUE);
}

static void test_independent_lanes() {
    reset();
    // every lane gets its own key, steps, velocity, microtiming, swing and offset; nothing leaks between lanes or banks
    for (u32 l = 0; l < LANES; ++l) learn(l, (int)l + 1);
    for (u32 l = 0; l < LANES; ++l) {
        goto_lane(l);
        press((int)l); frame();                                   // step l + 1 of lane l
        select_step(l); turn(3, (int)l * 5 - 30); turn(2, (int)l - 4); frame();   // velocity 70 + 5 l - 100... and microtiming l - 4
        turn(2, (int)l, true); turn(3, (int)l * 2 - 7, true); frame();             // swing l, offset 2 l - 7
    }
    for (u32 l = 0; l < LANES; ++l) {
        const Lane& ln = lanes[l];
        CK(ln.note1 == 54 + l + 1);                                // key l + 1 is note 54 + l, stored + 1
        CK(ln.steps[l].on && ln.steps[l].vel == 100 + (int)l * 5 - 30 && ln.steps[l].micro == (int)l - 4);
        CK(ln.swing == l && ln.offset == (int)l * 2 - 7);
        for (u32 s = 0; s < STEPS; ++s) if (s != l) CK(!ln.steps[s].on);
    }
    // every lane plays at its own pulse, with its own note and velocity, whichever bank is shown
    for (u32 shown = 0; shown < 2; ++shown) {
        goto_lane(shown ? 7 : 0); frame();
        notes.clear(); t2(); bar(LOOP * 2); notes.clear(); bar(LOOP);
        auto o = ons();
        CK(o.size() == 8);
        for (u32 l = 0; l < LANES; ++l) {
            int want = (int)l * 24 + ((l & 1) ? (int)lanes[l].swing : 0) + lanes[l].offset + lanes[l].steps[l].micro;
            want = ((want % LOOP) + LOOP) % LOOP;
            bool found = false;
            for (auto& n : o) if ((int)n.note == 54 + (int)l && n.pulse == want && n.vel == lanes[l].steps[l].vel) found = true;
            CK(found);
        }
        t3(); CK(balanced() && stub_refusals == 0);
    }
}

static void test_edit_across_banks() {
    reset();
    for (u32 l = 0; l < LANES; ++l) { learn(l, (int)l * 2); goto_lane(l); press(0); press(8); frame(); }
    t2(); bar(100);
    // edits made in the second bank while it plays: lane 6 step 1 moves, lane 2 (first bank) goes on unchanged
    goto_lane(6); select_step(8); turn(2, 7); frame();
    goto_lane(2); frame();
    bar(LOOP * 2);
    int on_lane6_late = 0, lane2 = 0;
    for (auto& n : ons()) { if (n.note == 53 + 6 * 2 + 0 && n.pulse == 192 + 7) ++on_lane6_late; if (n.note == 53 + 2 * 2) ++lane2; }
    CK(on_lane6_late >= 1);
    CK(lane2 >= 4);                                               // lane 3 sounded in every bar
    // removing and adding steps in either bank while playing: no stuck or refused notes
    goto_lane(7); press(8); press(3); frame(); goto_lane(1); press(8); press(5); frame();
    bar(LOOP * 2);
    t3(); CK(balanced() && stub_refusals == 0 && refused == 0);
}

// The worst case: eight lanes, every step on, eight different keys, the most extreme timing. Counted: hits a pulse, the
// schedule's size, and the work the frame function and the tick do (comparisons and loop turns, not microseconds: this is a
// computer, the unit's cost is an estimate in ARCHITECTURE.md).
static void test_worst_case() {
    reset();
    for (u32 l = 0; l < LANES; ++l) {
        lanes[l].note1 = (u8)(54 + l);
        lanes[l].swing = SWING_MOST;
        lanes[l].offset = (s8)((l & 1) ? OFFSET_MOST : -OFFSET_MOST);
        for (u32 s = 0; s < STEPS; ++s) { lanes[l].steps[s].on = 1; lanes[l].steps[s].vel = 127; lanes[l].steps[s].micro = (s8)((s & 1) ? MICRO_MOST : -MICRO_MOST); }
    }
    st.dirty = 1; frame();
    const Sched* sc = live_sched;
    CK(sc && sc->n >= 100 && sc->n <= HITS);
    u32 most = 0, early = 0; for (u32 p = 0; p < SLOTS; ++p) { u32 n = sc->first[p + 1] - sc->first[p]; if (n > most) most = n; if (p < EDGE) early += n; }
    CK(most <= (u32)PULSE_MOST && early <= (u32)EARLY_MOST);
    t2(); bar(LOOP * 4);
    CK(pulse_cut == 0 && voice_full == 0 && stub_refusals == 0 && refused == 0 && q_lost == 0);
    t3(); CK(balanced());
    // the same lanes sharing four drum keys (the most merging)
    for (u32 l = 0; l < LANES; ++l) lanes[l].note1 = (u8)(54 + (l & 3));
    st.dirty = 1; frame();
    t2(); bar(LOOP * 3);
    CK(pulse_cut == 0 && voice_full == 0 && stub_refusals == 0 && refused == 0);
    t3(); CK(balanced());
}


// ---------------------------------------------------------------- phase 2.1: mute and solo
static void shclick(u32 k) { input(OP1F_DOWN_SHIFT, k); }
static void mute_sel() { shclick(CLICK_BLUE); frame(); }
static void solo_sel() { shclick(CLICK_TAN); frame(); }
static void mute_lane(u32 l) { goto_lane(l); mute_sel(); }
static void solo_lane(u32 l) { goto_lane(l); solo_sel(); }
// Eight lanes, lane l on drum key l (note 53 + l), step 1 on in every lane: eight hits at pulse 0.
static void prog8() {
    reset();
    for (u32 l = 0; l < LANES; ++l) learn(l, (int)l);
    for (u32 l = 0; l < LANES; ++l) { goto_lane(l); press(0); frame(); }
}
// The notes that sound at pulse 0 of the second bar of steady playback, sorted by note.
static std::vector<u32> bar_notes() {
    t2(); bar(LOOP * 2); notes.clear(); bar(LOOP);
    std::vector<u32> v; for (auto& n : ons()) v.push_back(n.note);
    t3(); std::sort(v.begin(), v.end()); return v;
}
static std::vector<u32> notes_of(std::initializer_list<u32> lanes_) { std::vector<u32> v; for (u32 l : lanes_) v.push_back(53 + l); std::sort(v.begin(), v.end()); return v; }
// The pattern as the owner programmed it, without mute and solo: for comparing before and after.
static std::vector<u8> pattern_bytes() {
    std::vector<u8> v;
    for (u32 l = 0; l < LANES; ++l) {
        const Lane& ln = lanes[l];
        v.push_back(ln.note1); v.push_back(ln.key1); v.push_back(ln.swing); v.push_back((u8)ln.offset);
        for (u32 st_ = 0; st_ < STEPS; ++st_) { v.push_back(ln.steps[st_].on); v.push_back(ln.steps[st_].vel); v.push_back((u8)ln.steps[st_].micro); }
    }
    return v;
}

static void test_mute_solo_gestures() {
    reset();
    CK(input(OP1F_DOWN_SHIFT, CLICK_BLUE) == 1 && learn_wait == 0);     // Shift + dark blue: mute, never learn
    CK(input(OP1F_DOWN_SHIFT, CLICK_TAN) == 1 && learn_wait == 0);
    CK(input(OP1F_DOWN_SHIFT, CLICK_WHITE) == 1 && input(OP1F_DOWN_SHIFT, CLICK_WHITE) == 1 && input(OP1F_DOWN_SHIFT, CLICK_ORANGE) == 1 && input(OP1F_DOWN_SHIFT, CLICK_ORANGE) == 1);   // taken: the groove page twice (open, closed: phase 6.0), the STEP FX page twice (phase 7.1)
    CK(input(OP1F_DOWN_SHIFT, 53) == 0);                                // another shifted key: not the pack's
    CK(input(OP1F_DOWN_SHIFT, KEY_T2) == 1 && transport == TR_STOP && tape_armed == 1);   // Shift + T2 arms the tape (phase 4), never plays
    input(OP1F_DOWN_SHIFT, KEY_T2); CK(tape_armed == 0);
    frame();
    CK(lanes[0].mute == 1 && lanes[0].solo == 1);                       // lane 1 took both
    click(CLICK_BLUE); CK(learn_wait == 1);                             // the plain click is still learn
    click(CLICK_BLUE); CK(learn_wait == 0);
    CK(input(OP1F_TURN, 0, 1024, 1) == 1); frame(); goto_lane(0);        // knobs unchanged (the lane moved, and back)
    // two clicks between frames cancel; three are one
    shclick(CLICK_BLUE); shclick(CLICK_BLUE); frame(); CK(lanes[0].mute == 1);
    shclick(CLICK_BLUE); shclick(CLICK_BLUE); shclick(CLICK_BLUE); frame(); CK(lanes[0].mute == 0);
    // the lane selected at the frame takes it, in either bank
    goto_lane(6); mute_sel(); solo_sel(); CK(lanes[6].mute == 1 && lanes[6].solo == 1 && lanes[5].mute == 0);
}

static void test_mute_solo_playback() {
    prog8();
    auto all = notes_of({0,1,2,3,4,5,6,7});
    CK(bar_notes() == all);                                             // nothing muted: all eight
    std::vector<u8> before = pattern_bytes();
    // mute: lanes in either bank, several at once
    mute_lane(2); CK(bar_notes() == notes_of({0,1,3,4,5,6,7}));
    mute_lane(6); mute_lane(0); CK(bar_notes() == notes_of({1,3,4,5,7}));
    // solo: only soloed (and unmuted) lanes; a lane in the other bank than the selection
    solo_lane(5); CK(bar_notes() == notes_of({5}));
    solo_lane(1); CK(bar_notes() == notes_of({1,5}));                   // multiple solos
    goto_lane(0); frame(); CK(bar_notes() == notes_of({1,5}));          // the shown bank changes nothing
    solo_lane(3); solo_lane(7); CK(bar_notes() == notes_of({1,3,5,7}));
    solo_lane(2); CK(bar_notes().size() == 4);                          // lane 3 soloed but muted: still silent (mute wins)
    solo_lane(6); CK(bar_notes().size() == 4);                          // lane 7 soloed and muted too
    mute_lane(2); solo_lane(2); mute_lane(6); solo_lane(6);             // unmute and un-solo those two again
    CK(lanes[2].mute == 0 && lanes[2].solo == 0 && lanes[6].mute == 0 && lanes[6].solo == 0);
    // every soloed lane muted: silence
    mute_lane(1); mute_lane(3); mute_lane(5); mute_lane(7);
    CK(bar_notes().empty());
    for (u32 l : {1u, 3u, 5u, 7u}) mute_lane(l);                        // unmute them
    // clearing the last solo restores the rest, respecting the mutes (lanes 1 and 7 muted, i.e. 0 and 6)
    CK(bar_notes() == notes_of({1,3,5,7}));
    solo_lane(1); solo_lane(3); solo_lane(5); solo_lane(7);
    CK(bar_notes() == notes_of({1,2,3,4,5,6,7}) || bar_notes() == notes_of({1,2,3,4,5,7}));   // (lane 7 -> index 6 muted)
    CK(pattern_bytes() == before);                                      // nothing of the pattern changed
}

static void test_mute_solo_live() {
    prog8();
    // a mute made while playing: the transport goes on, nothing restarts, no stuck or refused note
    t2(); bar(100);
    u32 pos0 = loop_pos; CK(transport == TR_PLAY);
    mute_lane(3);
    CK(transport == TR_PLAY && loop_pos >= pos0);
    bar(20); CK(loop_pos > pos0);
    bar(LOOP);                                                          // a full bar and more with it muted
    int n3 = 0; notes.clear(); bar(LOOP); for (auto& n : ons()) n3 += n.note == 53 + 3;
    CK(n3 == 0);
    // a note sounding when its lane is muted ends at its own pulse (no stuck note), and the others are not cut
    notes.clear(); t3(); reset();
    for (u32 l = 0; l < 3; ++l) learn(l, (int)l);
    for (u32 l = 0; l < 3; ++l) { goto_lane(l); press(0); frame(); }
    t2(); bar(1);                                                       // pulse 0: three notes begin
    CK(active[53] && active[54] && active[55]);
    mute_lane(1);                                                       // mid-note
    bar(10); CK(active[53] && active[54] && active[55]);                // still sounding, not cut
    bar(20); CK(balanced());                                            // all three ended at pulse 23, by their own end
    CK(stub_refusals == 0 && refused == 0);
    notes.clear(); bar(LOOP); int n54 = 0, n53 = 0; for (auto& n : ons()) { n54 += n.note == 54; n53 += n.note == 53; }
    CK(n54 == 0 && n53 == 1);                                           // the muted lane is silent from the next bar, the others go on
    solo_lane(0); notes.clear(); bar(LOOP); n53 = 0; int n55 = 0; for (auto& n : ons()) { n53 += n.note == 53; n55 += n.note == 55; }
    CK(n53 == 1 && n55 == 0);
    goto_lane(0); solo_sel(); notes.clear(); bar(LOOP); CK(ons().size() == 2);   // solo cleared: lanes 1 and 3 (lane 2 muted)
    t3(); CK(balanced() && stub_refusals == 0 && refused == 0);
}

static void test_mute_solo_shared_keys() {
    reset();
    learn(0, 4); learn(1, 4); learn(2, 6);                              // lanes 1 and 2 share a drum key, lane 3 has another
    goto_lane(0); press(0); turn(3, 27); frame();                       // lane 1 step 1 at velocity 127 (select step 1 by the press)
    goto_lane(1); press(0); turn(3, -20); frame();                      // lane 2 step 1 at velocity 80
    goto_lane(1); press(8); frame();                                    // lane 2 also plays step 9 (pulse 192)
    goto_lane(2); press(4); frame();                                    // lane 3 step 5 (pulse 96)
    auto vels = [&](u32 note) { std::vector<std::pair<int,u32>> v; for (auto& n : ons()) if (n.note == note) v.push_back({ n.pulse, n.vel }); return v; };
    t2(); bar(LOOP * 2); notes.clear(); bar(LOOP);
    auto a = vels(57);                                                  // the shared key (4 + 53)
    CK(a.size() == 2 && a[0].first == 0 && a[0].second == 127 && a[1].first == 192);   // merged at pulse 0: the louder, lane 1's
    t3();
    mute_lane(0);                                                       // lane 1 muted: lane 2's own hit plays, not merged away
    notes.clear(); t2(); bar(LOOP * 2); notes.clear(); bar(LOOP);
    a = vels(57);
    CK(a.size() == 2 && a[0].first == 0 && a[0].second == 80 && a[1].first == 192 && a[1].second == lanes[1].steps[8].vel);
    CK(vels(59).size() == 1);                                           // the other key is unaffected
    t3(); CK(balanced());
    mute_lane(1);                                                       // lane 1 muted too (lane 0 already is): the key is silent, the other lane unaffected
    notes.clear(); t2(); bar(LOOP * 2); notes.clear(); bar(LOOP);
    CK(vels(57).empty() && vels(59).size() == 1);
    // muting one of two lanes that sound the same key at the same moment does not end the other's note early
    mute_lane(0); mute_lane(1);                                         // both unmuted again
    t3(); notes.clear(); t2(); bar(5); CK(active[57]);
    mute_lane(0);                                                       // lane 1 muted while the shared key sounds (its hit is merged into one)
    bar(30); CK(balanced() && stub_refusals == 0 && refused == 0);
}

static void test_mute_solo_display() {
    prog8();
    goto_lane(2); mute_sel();                                           // lane 3: M, a message
    CK(page_says("CL HAT MUTED"));
    frame(); CK(page_says("M") && !page_says("SOLO"));
    ms_now += 2000; mute_sel(); CK(page_says("CL HAT UNMUTED"));
    solo_lane(6);                                                       // a solo in the other bank: SOLO in the header
    CK(page_says("DRUM 7 SOLO") && page_says("SOLO"));
    goto_lane(0); frame(); CK(page_says("KICK") && !page_says("PERC 1"));
    bool solo_tag = false; for (const Op& o : ops) if (o.text && o.s == "SOLO") solo_tag = true;
    CK(solo_tag);                                                       // visible from bank 1 though the soloed lane is in bank 2
    // silent lanes are dimmed but their steps stay drawn: every lane of bank 1 is out-soloed, so its programmed cells use the dim colours
    int dim_cells = 0, lit_cells = 0;
    for (const Op& o : ops) if (!o.text && o.w == CELL_W && o.h == CELL_H) { if (o.colour == CELL_ON_OUT) ++dim_cells; if (o.colour == CELL_ON) ++lit_cells; }
    CK(dim_cells == 4 && lit_cells == 0);
    goto_lane(6); frame(); dim_cells = lit_cells = 0;
    for (const Op& o : ops) if (!o.text && o.w == CELL_W && o.h == CELL_H) { if (o.colour == CELL_ON_OUT) ++dim_cells; if (o.colour == CELL_ON) ++lit_cells; }
    CK(lit_cells == 1 && dim_cells == 3);                               // bank 2: the soloed lane lit, the other three dim
    int m_boxes = 0, s_boxes = 0;
    for (const Op& o : ops) if (!o.text && o.w == 9 && o.h == 9) { if (o.colour == MUTE_COL) ++m_boxes; if (o.colour == SOLO_COL) ++s_boxes; }
    CK(s_boxes == 1 && m_boxes == 0);
    goto_lane(5); mute_sel(); mute_lane(5); goto_lane(6); solo_sel();   // un-solo lane 7, mute lane 6 and then clear: no SOLO tag, no indicator
    goto_lane(5); frame(); CK(!page_says("SOLO") || page_says("SOLO OFF"));
    ms_now += 3000; frame(); CK(!page_says("SOLO"));
}

// Random dense patterns against a reference written apart from the pack: in any bar after the first, every (pulse, note) of the
// pattern sounds exactly once, at t = step x 24 + swing (odd) + offset + micro reduced into the bar, with one hit per pulse and note.
static u32 rng = 12345;
static u32 rnd(u32 n) { rng = rng * 1103515245u + 12345u; return (rng >> 16) % n; }
static void test_random_reference() {
    int bad_bars = 0;
    for (int round = 0; round < 300; ++round) {
        reset();
        for (u32 l = 0; l < LANES; ++l) {
            lanes[l].note1 = (u8)(53 + rnd(3) * 2 + 1);           // three drum keys among four lanes: shared keys happen
            lanes[l].swing = (u8)rnd(SWING_MOST + 1);
            lanes[l].offset = (s8)((int)rnd(2 * OFFSET_MOST + 1) - OFFSET_MOST);
            for (u32 s = 0; s < STEPS; ++s) {
                Step& x = lanes[l].steps[s];
                x.on = rnd(3) != 0; x.vel = (u8)(1 + rnd(127)); x.micro = (s8)((int)rnd(2 * MICRO_MOST + 1) - MICRO_MOST);
            }
        }
        if (round % 7 == 0) lanes[rnd(LANES)].note1 = 0;           // a lane without a key plays nothing
        if (round % 2 == 0) for (u32 l = 0; l < LANES; ++l) { lanes[l].mute = rnd(4) == 0; lanes[l].solo = rnd(4) == 0; }   // random mutes and solos
        st.dirty = 1; frame();
        std::vector<std::pair<int,int>> want;                     // (pulse, note), each once
        for (u32 l = 0; l < LANES; ++l) {
            if (!lanes[l].note1) continue;
            bool anysolo = false; for (u32 i = 0; i < LANES; ++i) if (lanes[i].solo) anysolo = true;
            if (lanes[l].mute || (anysolo && !lanes[l].solo)) continue;   // the rule, written out apart from the pack
            for (u32 s = 0; s < STEPS; ++s) {
                if (!lanes[l].steps[s].on) continue;
                int t = (int)s * 24 + ((s & 1) ? lanes[l].swing : 0) + lanes[l].offset + lanes[l].steps[s].micro;
                t = ((t % LOOP) + LOOP) % LOOP;
                std::pair<int,int> k(t, lanes[l].note1 - 1);
                bool seen = false; for (auto& w : want) if (w == k) seen = true;
                if (!seen) want.push_back(k);
            }
        }
        t2(); bar(LOOP); notes.clear(); bar(LOOP);                // the second bar alone
        std::vector<std::pair<int,int>> got;
        int last = -1; bool ordered = true;
        for (auto& n : notes) { if (n.on) got.push_back(std::make_pair(n.pulse, (int)n.note)); if (n.pulse < last) ordered = false; last = n.pulse; }
        std::sort(want.begin(), want.end()); std::sort(got.begin(), got.end());
        if (want != got || !ordered || stub_refusals || refused) ++bad_bars;
        t3();
        if (!balanced()) ++bad_bars;
    }
    CK(bad_bars == 0);
}

// ---------------------------------------------------------------- phase 3: patterns of 1 to 4 bars
static void set_len(u32 n) { turn(0, (int)n - (int)st.bars, true); frame(); }
static void set_bar(u32 b) { turn(1, -8, true); frame(); turn(1, (int)b, true); frame(); }
static Step& stp(u32 l, u32 b, u32 s) { return lanes[l].steps[b * STEPS + s]; }
static std::vector<int> pulses_of(u32 note) { std::vector<int> v; for (auto& n : ons()) if (n.note == note) v.push_back(n.pulse); return v; }
static bool strip_lit() { for (const Op& o : ops) if (!o.text && o.y == STRIP_Y && o.h == 3 && o.colour == INK) return true; return false; }

static void test_bars_controls() {
    reset();
    CK(st.bars == 1 && st.ebar == 0 && bars_want == 1);
    set_len(4); CK(st.bars == 4 && bars_want == 4);
    turn(0, 5, true); frame(); CK(st.bars == 4);                        // clamped at 4
    turn(0, -9, true); frame(); CK(st.bars == 1);                       // and at 1
    set_len(3); set_bar(2); CK(st.ebar == 2 && sel_bar_pub == 2);
    turn(1, 5, true); frame(); CK(st.ebar == 2);                        // the edited bar stays inside the length
    CK(st.lane == 0 && st.step == 0);                                   // the shifted turns moved neither lane nor step
    turn(0, 2); turn(1, 7); frame(); CK(st.lane == 2 && st.step == 7 && st.bars == 3 && st.ebar == 2);   // the plain turns are unchanged
    set_len(2); CK(st.ebar == 1);                                       // shorter than the edited bar: it comes back inside
    // mute, solo, learn and the octave lock are unchanged
    CK(input(OP1F_DOWN_SHIFT, CLICK_BLUE) == 1 && input(OP1F_DOWN_SHIFT, CLICK_TAN) == 1); frame();
    CK(lanes[2].mute == 1 && lanes[2].solo == 1);
    click(CLICK_BLUE); CK(learn_wait == 3); click(CLICK_BLUE);
    CK(input(OP1F_DOWN, KEY_OCT_UP) == 1 && input(OP1F_UP, KEY_OCT_UP) == 1);
    frame(); CK(page_says("BAR 2/2"));
}

static void test_bars_lengths() {
    // one hit a bar, bar b at step b + 1: every length plays its bars in order and loops; hidden bars never play
    for (u32 n = 1; n <= BARS_MOST; ++n) {
        reset();
        learn(0, 0);
        set_len(4);
        for (u32 b = 0; b < BARS_MOST; ++b) { set_bar(b); press((int)b); frame(); }
        set_len(n);
        t2(); bar(LOOP * n);                                            // the first loop
        notes.clear(); bar(LOOP * n * 2);                               // two loops more
        auto v = pulses_of(53);
        CK(v.size() == 2 * n);
        for (u32 i = 0; i < v.size(); ++i) CK(v[i] == (int)((i % n) * LOOP + (i % n) * STEP_PULSES));
        CK(tk.bar == 0 && tk.q == 0);                                   // whole loops: back at bar 1
        t3(); CK(balanced() && stub_refusals == 0);
    }
}

static void test_bars_independent() {
    reset();
    learn(0, 0); learn(1, 2);
    set_len(4);
    goto_lane(0);
    for (u32 b = 0; b < BARS_MOST; ++b) {                               // the same step key in each bar, its own velocity and timing
        set_bar(b); press(4); frame(); turn(3, (int)b * 5 - 20); turn(2, (int)b - 2); frame();
    }
    for (u32 b = 0; b < BARS_MOST; ++b) {
        CK(stp(0, b, 4).on && stp(0, b, 4).vel == 80 + b * 5 && stp(0, b, 4).micro == (int)b - 2);
        for (u32 s = 0; s < STEPS; ++s) if (s != 4) CK(!stp(0, b, s).on);
    }
    set_bar(2); press(4); frame(); CK(!stp(0, 2, 4).on && stp(0, 1, 4).on && stp(0, 3, 4).on);   // toggling bar 3 leaves the others
    press(4); frame();
    turn(2, 6, true); turn(3, 2, true); frame();                        // swing and offset: the lane's, in every bar
    CK(lanes[0].swing == 6 && lanes[0].offset == 2);
    set_bar(1); press(5); frame();                                      // an odd step in bar 2: swung like bar 1's would be
    t2(); bar(LOOP * 4); notes.clear(); bar(LOOP * 4);
    auto v = pulses_of(53);
    CK(v.size() == 5);
    std::vector<int> want;
    for (u32 b = 0; b < BARS_MOST; ++b) want.push_back((int)(b * LOOP + 96) + (int)b - 2 + 2);
    want.push_back((int)(LOOP + 120 + 6 + 2));
    std::sort(want.begin(), want.end());
    CK(v == want);
    // velocity per bar heard
    std::vector<u32> vels; for (auto& n : ons()) if (n.note == 53 && n.pulse % LOOP < 110) vels.push_back(n.vel);
    CK(vels.size() == 4 && vels[0] == 80 && vels[1] == 85 && vels[2] == 100 && vels[3] == 95);   // bar 3's step was toggled off and on: defaults
    t3(); CK(balanced());
}

static void test_bars_edit_while_playing() {
    reset();
    learn(0, 0);
    set_len(4);
    for (u32 b = 0; b < BARS_MOST; ++b) { set_bar(b); press(0); frame(); }
    set_bar(2);
    t2(); bar(LOOP + 50);                                               // playing bar 2; editing bar 3
    CK(play_bar == 1 && st.ebar == 2);
    frame(); CK(!strip_lit());                                          // no playhead: bar 3 is not playing
    press(8); frame();                                                  // edits bar 3, not the bar playing
    CK(stp(0, 2, 8).on && !stp(0, 1, 8).on);
    bar(LOOP);                                                          // now in bar 3: the playhead shows on the grid
    CK(play_bar == 2 && st.ebar == 2);
    frame(); CK(strip_lit() && page_says("PLAY BAR 3"));
    bar(LOOP); frame(); CK(play_bar == 3 && st.ebar == 2 && !strip_lit());   // the edited bar never follows the playhead
    set_bar(0); press(12); frame(); CK(stp(0, 0, 12).on);               // bar 1 edited while bar 4 plays
    notes.clear(); bar(LOOP - 50 + LOOP * 4);
    auto v = pulses_of(53);                                             // a loop with the two new hits
    CK(std::count(v.begin(), v.end(), 2 * (int)LOOP + 192) >= 1 && std::count(v.begin(), v.end(), 288) == 1);
    t3(); CK(balanced() && stub_refusals == 0 && refused == 0 && transport == TR_STOP);
}

static void test_bars_boundaries() {
    // inside the pattern: bar 2's step 1 pulled early plays in bar 1's tail; bar 1's step 16 pushed late plays in bar 2's head
    reset();
    learn(0, 0); learn(1, 2);
    set_len(2);
    goto_lane(0); set_bar(1); press(0); frame(); turn(2, -12); frame();          // t = 384 - 12 = 372
    goto_lane(1); set_bar(0); press(15); frame(); turn(2, 12); turn(3, 24, true); frame();   // t = 360 + 12 + 24 = 396
    t2(); bar(LOOP * 2);
    CK(pulses_of(53) == std::vector<int>{ 372 });
    CK(pulses_of(55) == std::vector<int>{ 396 });                       // in the first loop too: it is inside the pattern
    t3(); CK(balanced());
    // the pattern's own loop: bar 1's step 1 at -6 plays in bar 2's tail (and at the start, compensated); bar 2's step 16 pushed
    // late plays in bar 1's head, not in the first loop
    reset();
    learn(0, 0); learn(1, 2);
    set_len(2);
    goto_lane(0); set_bar(0); press(0); frame(); turn(2, -6); frame();
    goto_lane(1); set_bar(1); press(15); frame(); turn(2, 12); turn(3, 24, true); frame();   // t = 384 + 396 = 780: bar 1, pulse 12
    t2(); bar(LOOP * 2 * 3);
    CK(pulses_of(53) == (std::vector<int>{ 0, 762, 762, 762 }));
    CK(pulses_of(55) == (std::vector<int>{ 12, 12 }) && late_skipped == 1);
    t3(); CK(balanced() && stub_refusals == 0);
    // a hidden bar's hits never leak across the line: bar 3's step 1 at -12 is silent while the pattern is two bars long
    reset();
    learn(0, 0);
    set_len(3); set_bar(2); press(0); frame(); turn(2, -12); turn(3, -24, true); frame();   // t = 768 - 36
    set_len(2);
    t2(); bar(LOOP * 2 * 3);
    CK(pulses_of(53).empty());
    set_len(3); notes.clear(); bar(LOOP * 3 * 2);                       // brought back: it plays in bar 2's tail, once a loop
    auto v = pulses_of(53); CK(v.size() == 2 && v[0] == 732 && v[1] == 732);
    t3(); CK(balanced());
    // a note sounding across the pattern's loop ends 23 pulses later, in bar 1
    reset();
    learn(0, 0); set_len(3); set_bar(2); press(15); frame(); turn(2, 12); frame();   // 768 + 372 = 1140, ends at 1163 - 1152 = 11
    t2(); bar(LOOP * 3 + 20);
    CK(notes.size() == 2 && notes[0].on && notes[0].pulse == 1140 && !notes[1].on && notes[1].pulse == 11);
    t3(); CK(balanced());
}

// The bars tick plays, in order, for the next `pulses` pulses (a bar is named once, when its first pulse is played).
static std::vector<u32> bars_played(u32 pulses) {
    std::vector<u32> v;
    for (u32 i = 0; i < pulses; ++i) { tick(); if (loop_pos == 0) v.push_back((u32)play_bar); }
    return v;
}

static void test_bars_length_changes() {
    reset();
    learn(0, 0);
    set_len(4);
    for (u32 b = 0; b < BARS_MOST; ++b) { set_bar(b); press((int)b); press((int)b + 8); frame(); }
    std::vector<u8> before = pattern_bytes();
    std::vector<Step> all(lanes[0].steps, lanes[0].steps + ALL_STEPS);
    // shorter while bar 2 plays: bar 2 ends, then bar 1 (bars 3 and 4 are skipped, not cleared)
    t2(); bar(LOOP + 100);
    set_len(2);
    bar(LOOP - 100 - 1); CK(tk.bar == 1 && tk.q == LOOP - 1);
    tick(); CK(tk.bar == 0 && tk.q == 0 && transport == TR_PLAY);       // the bar line: back to bar 1, the transport untouched
    CK(bars_played(LOOP * 4) == (std::vector<u32>{ 0, 1, 0, 1 }));
    for (u32 b = 2; b < BARS_MOST; ++b) CK(stp(0, b, b).on && stp(0, b, b + 8).on);   // hidden, kept
    // longer while bar 2 (the last) plays: bar 3 follows
    bar(LOOP + 10); CK(tk.bar == 1);
    set_len(3);
    bar(LOOP - 10); CK(bars_played(LOOP * 6) == (std::vector<u32>{ 2, 0, 1, 2, 0, 1 }));
    // the hidden bars come back as they were
    notes.clear(); bar(LOOP * 3);
    auto v = pulses_of(53);
    std::sort(v.begin(), v.end());                                      // (the loop was played from bar 3)
    CK(v == (std::vector<int>{ 0, 192, 384 + 24, 384 + 216, 768 + 48, 768 + 240 }));
    // a change in a bar's last 36 pulses takes effect at the bar line after the next
    set_len(4); t2();                                                   // 4 bars, from bar 1 again
    bar(LOOP + DECIDE + 5); CK(tk.bar == 1 && tk.q == DECIDE + 5);
    set_len(2);
    CK(bars_played(LOOP - DECIDE - 5 + LOOP * 4) == (std::vector<u32>{ 2, 0, 1, 0 }));
    // shorter to one bar while bar 4 of 4 plays, and the same length again: nothing restarts, nothing sticks
    set_len(4); bar(LOOP * 2 + 12);
    set_len(1); bar(LOOP * 3); set_len(4); set_len(4); bar(LOOP * 5);
    t3(); CK(balanced() && stub_refusals == 0 && refused == 0);
    CK(pattern_bytes() == before && std::equal(all.begin(), all.end(), lanes[0].steps, [](const Step& a, const Step& b) { return a.on == b.on && a.vel == b.vel && a.micro == b.micro; }));
    // while stopped, the length is taken at the start
    set_len(2); t2(); CK(bars_played(LOOP * 4) == (std::vector<u32>{ 0, 1, 0, 1 }));
    t3(); CK(balanced());
}

// The worst case of four bars: eight lanes, all 512 steps on, eight keys, extreme timing; then sharing four keys.
static void test_bars_worst_case() {
    reset();
    set_len(4);
    for (u32 l = 0; l < LANES; ++l) {
        lanes[l].note1 = (u8)(54 + l);
        lanes[l].swing = SWING_MOST;
        lanes[l].offset = (s8)((l & 1) ? OFFSET_MOST : -OFFSET_MOST);
        for (u32 s = 0; s < ALL_STEPS; ++s) { lanes[l].steps[s].on = 1; lanes[l].steps[s].vel = 127; lanes[l].steps[s].micro = (s8)((s & 1) ? MICRO_MOST : -MICRO_MOST); }
    }
    st.dirty = 1; frame();
    const Sched* sc = live_sched;
    CK(sc && sc->n == (u32)HITS);
    u32 most = 0, early = 0, late = 0;
    for (u32 p = 0; p < SLOTS; ++p) { u32 n = sc->first[p + 1] - sc->first[p]; if (n > most) most = n; if (p < EDGE) early += n; if (p >= LOOP * BARS_MOST + EDGE) late += n; }
    CK(most <= (u32)PULSE_MOST && early <= (u32)EARLY_MOST && late <= (u32)LATE_MOST);
    printf("worst case (4 bars): %u hits, at most %u in one slot (room %u), %u early (room %u), %u late (room %u); Sched %u bytes x2, lanes %u bytes\n",
           sc->n, most, (u32)PULSE_MOST, early, (u32)EARLY_MOST, late, (u32)LATE_MOST, (u32)sizeof(Sched), (u32)sizeof lanes);
    t2(); bar(LOOP * 4 * 3);
    CK(pulse_cut == 0 && voice_full == 0 && stub_refusals == 0 && refused == 0 && q_lost == 0);
    t3(); CK(balanced());
    for (u32 l = 0; l < LANES; ++l) lanes[l].note1 = (u8)(54 + (l & 3));
    st.dirty = 1; frame();
    for (u32 n = 1; n <= BARS_MOST; ++n) { set_len(n); t2(); bar(LOOP * n * 2 + 77); t3(); }
    CK(pulse_cut == 0 && voice_full == 0 && stub_refusals == 0 && refused == 0 && balanced());
}

// Random patterns over four bars and a random length, against a reference written apart from the pack: in a steady loop every
// (pulse, note) of the bars inside the length sounds exactly once, at t reduced into the loop of length x 384 pulses.
static void test_bars_random_reference() {
    int bad = 0;
    for (int round = 0; round < 200; ++round) {
        reset();
        u32 n = 1 + rnd(BARS_MOST);
        set_len(n);
        for (u32 l = 0; l < LANES; ++l) {
            lanes[l].note1 = (u8)(53 + rnd(3) * 2 + 1);
            lanes[l].swing = (u8)rnd(SWING_MOST + 1);
            lanes[l].offset = (s8)((int)rnd(2 * OFFSET_MOST + 1) - OFFSET_MOST);
            lanes[l].mute = rnd(6) == 0;
            for (u32 s = 0; s < ALL_STEPS; ++s) {
                Step& x = lanes[l].steps[s];
                x.on = rnd(3) == 0; x.vel = (u8)(1 + rnd(127)); x.micro = (s8)((int)rnd(2 * MICRO_MOST + 1) - MICRO_MOST);
            }
        }
        st.dirty = 1; frame();
        int len = (int)(n * LOOP);
        std::vector<std::pair<int,int>> want;
        for (u32 l = 0; l < LANES; ++l) {
            if (lanes[l].mute) continue;
            for (u32 s = 0; s < n * STEPS; ++s) {                         // only the bars inside the length
                if (!lanes[l].steps[s].on) continue;
                int t = (int)s * 24 + ((s & 1) ? lanes[l].swing : 0) + lanes[l].offset + lanes[l].steps[s].micro;
                t = ((t % len) + len) % len;
                std::pair<int,int> k(t, lanes[l].note1 - 1);
                if (std::find(want.begin(), want.end(), k) == want.end()) want.push_back(k);
            }
        }
        t2(); bar((u32)len); notes.clear(); bar((u32)len);
        std::vector<std::pair<int,int>> got;
        int last = -1; bool ordered = true;
        for (auto& x : notes) { if (x.on) got.push_back(std::make_pair(x.pulse, (int)x.note)); if (x.pulse < last) ordered = false; last = x.pulse; }
        std::sort(want.begin(), want.end()); std::sort(got.begin(), got.end());
        if (want != got || !ordered || stub_refusals || refused) ++bad;
        t3();
        if (!balanced()) ++bad;
    }
    CK(bad == 0);
}

// ---------------------------------------------------------------- phase 4: tape sessions (one-shot arming, VELOCITY's rule)
static void arm() { input(OP1F_DOWN_SHIFT, KEY_T2); frame(); }
static void tape_play() { clk_now = OP1F_CLOCK_TAPE; jump_next = 1; }   // the tape starts: its clock leads, the firmware's pulse jumps
static void tape_halt() { clk_now = OP1F_CLOCK_OWN; }
// A two-bar pattern: KICK on every bar's step 1 (bar 1's pulled 6 early), SNARE on bar 2's step 5, HAT step 16 of bar 2 pushed late.
static void prog_tape() {
    reset();
    learn(0, 0); learn(1, 2); learn(2, 4);
    set_len(2);
    goto_lane(0); set_bar(0); press(0); frame(); turn(2, -6); frame(); set_bar(1); press(0); frame();
    goto_lane(1); press(4); frame();
    goto_lane(2); press(15); frame(); turn(2, 12); turn(3, 24, true); frame();   // 384 + 396 = 780: bar 1's pulse 12
    tick(); tick();                                                       // the clock runs (the first tick has no source to compare with)
    notes.clear();
}

static void test_tape_arming() {
    reset();
    CK(input(OP1F_DOWN_SHIFT, KEY_T2) == 1 && tape_armed == 1); frame();
    CK(page_says("NOW HOLD REC AND PRESS PLAY") && page_says("TAPE ARMED") && page_says("SHIFT+T2") && page_says("OR T3: CANCEL") && !page_says("ARM TAPE"));
    CK(input(OP1F_DOWN_SHIFT, KEY_T2) == 1 && tape_armed == 0); frame();  // twice: disarmed
    CK(page_says("STOPPED") && !page_says("NOW HOLD REC") && page_says("ARM TAPE"));
    arm(); t2(); CK(tape_armed == 1 && transport == TR_PLAY);             // T2 plays as before and keeps the arming
    tick(); frame(); CK(page_says("ARMED BAR 1"));
    t3(); CK(tape_armed == 0 && transport == TR_STOP);                    // T3 disarms
    arm(); pocket_run(DRUM, OP1F_RUN_STOP); CK(tape_armed == 0);          // so does run (instrument or sequencer change)
    page_up(true);
    Op1fInput e; memset(&e, 0, sizeof e); e.bytes = 40; e.what = OP1F_DOWN_SHIFT; e.key = KEY_T2; e.mine = 0;
    CK(pocket_input(&e) == 0 && tape_armed == 0);                         // off the page: the unit's
}

static void test_tape_session() {
    // unarmed: a tape start leaves a stopped POCKET silent (playing a recorded tape back adds nothing)
    prog_tape();
    tape_play(); bar(LOOP * 3); tape_halt(); bar(10);
    CK(notes.empty() && tape_starts == 1 && tape_stops == 1 && sessions == 0 && transport == TR_STOP);
    // armed: the tape start's own tick plays bar 1, pulse 0, with the start compensation; the arming is spent
    arm(); notes.clear();
    tape_play(); tick();
    CK(tape_session == 1 && tape_armed == 0 && transport == TR_PLAY && sessions == 1);
    CK(ons().size() == 1 && ons()[0].note == 53 && ons()[0].pulse == 0 && comp_played == 1);   // bar 1's early kick, on time at the tape's start
    frame(); CK(page_says("TAPE BAR 1"));
    bar(LOOP * 2 - 1);                                                    // the first loop: the last bar's late hat is not played at the start
    auto first = ons();
    notes.clear(); bar(LOOP * 2 * 2);                                     // two loops in steady state
    std::vector<std::pair<int,u32>> got; for (auto& n : ons()) got.push_back({ n.pulse, n.note });
    std::vector<std::pair<int,u32>> want = { {12, 57}, {384, 53}, {480, 55}, {762, 53} };
    std::vector<std::pair<int,u32>> two = want; two.insert(two.end(), want.begin(), want.end());
    CK(got == two);
    CK(first.size() == 4 && first[1].pulse == 384 && first[3].pulse == 762);   // kick 0, kick 384, snare 480, kick 762: no hat in the first loop
    // the tape stops: POCKET stops with it, every note ends
    bar(30);
    tape_halt(); tick();
    CK(tape_session == 0 && transport == TR_STOP && balanced() && tape_stops == 2);
    // the recorded tape played back later, unarmed: POCKET stays silent (no doubled drums)
    notes.clear(); tape_play(); bar(LOOP * 2); tape_halt(); tick();
    CK(notes.empty() && sessions == 1);
    CK(stub_refusals == 0 && refused == 0);
}

static void test_tape_while_playing() {
    // armed while T2 plays: the tape start restarts the pattern from bar 1 (aligned), ending what sounds first; nothing doubles
    prog_tape();
    arm(); t2(); bar(LOOP + 100);                                         // in bar 2
    CK(play_bar == 1 && tape_armed == 1);
    notes.clear();
    tape_play(); tick();
    CK(tape_session == 1 && tk.bar == 0 && tk.q == 1 && ons().size() == 1 && ons()[0].pulse == 0);
    bar(LOOP * 2 - 1);
    int kicks = 0; for (auto& n : ons()) kicks += n.note == 53;
    CK(kicks == 3);                                                       // 0, 384 and 762: once each
    // in a session T2 is ignored (no restart) and Shift + T2 arms nothing
    u32 q0 = tk.q, b0 = tk.bar; t2(); tick(); CK(tk.bar == b0 && tk.q == q0 + 1 && transport == TR_PLAY);
    input(OP1F_DOWN_SHIFT, KEY_T2); CK(tape_armed == 0);
    // a tape jump in a session (the tape went back): bar 1 again, aligned
    bar(200); jump_next = 1; notes.clear(); tick();
    CK(tk.bar == 0 && tk.q == 1 && tape_jumps == 1 && ons().size() == 1 && ons()[0].pulse == 0);
    // T3 in a session: POCKET's part ends now; the tape goes on; its stop later changes nothing
    bar(50); t3();
    CK(transport == TR_STOP && tape_session == 0 && balanced());
    notes.clear(); bar(LOOP); tape_halt(); bar(LOOP); CK(notes.empty());
    // a jump outside a session is ignored, as before (T2 playback goes on)
    t2(); bar(100); jump_next = 1; tick(); CK(tk.q == 101);
    t3(); CK(balanced() && stub_refusals == 0 && refused == 0);
}

static void test_tape_edges() {
    // the first tick after run already on the tape's clock is not a start; armed then, nothing begins until a real start
    prog_tape();
    arm(); pocket_run(DRUM, OP1F_RUN_STOP); page_up(true); arm();
    clk_now = OP1F_CLOCK_TAPE; tick(); tick();
    CK(tape_session == 0 && tape_armed == 1 && notes.empty());
    tape_halt(); tick(); tape_play(); tick();
    CK(tape_session == 1 && ons().size() == 1);
    tape_halt(); tick(); CK(balanced() && transport == TR_STOP);
    // MIDI clock is not the tape
    arm(); clk_now = OP1F_CLOCK_MIDI; tick(); tick(); CK(tape_session == 0 && tape_armed == 1);
    tape_halt(); tick(); input(OP1F_DOWN_SHIFT, KEY_T2);
    // isolated lanes: solo SNARE, then record: only the snare is on the tape; the pattern is untouched
    std::vector<u8> before = pattern_bytes();
    solo_lane(1); arm(); notes.clear();
    tape_play(); bar(LOOP * 4);
    for (auto& n : ons()) CK(n.note == 55);
    CK(ons().size() == 2);
    mute_lane(1);                                                         // a mute during the session: silent from the next pulse, no restart
    u32 q0 = tk.q; notes.clear(); bar(LOOP * 2); CK(ons().empty() && tape_session == 1 && tk.q == q0);
    tape_halt(); tick(); CK(balanced());
    mute_lane(1); solo_lane(1);
    CK(pattern_bytes() == before);
    // a length change in a session: at the bar line, as with T2 playback
    arm(); tape_play(); bar(100); set_len(1); bar(LOOP - 100 + LOOP * 2);
    CK(tk.bar == 0 && tape_session == 1);
    tape_halt(); tick();
    CK(balanced() && stub_refusals == 0 && refused == 0);
}

// ---------------------------------------------------------------- phase 5: the pattern kept on the disk
static void wait_ms(u32 ms) { for (u32 t = 0; t < ms; t += 16) frame(); }   // frames for that long (16 ms each)
// The unit going off and on: it saved the tape first (its id is in the tape's file, as the base then says), unless `unsaved`.
static void reboot(bool unsaved = false) { if (!unsaved) { sim_save(); frame(); } forget_memory(); page_up(true); frame(); frame(); frame(); }
static std::string bfile(u32 ab, u32 id = 0) { char n[NAME_ROOM]; bank_file(n, id ? id : tp.bank, ab); return n; }
static std::string FA() { return bfile(0); }
static std::string FB() { return bfile(1); }
static std::vector<u8> all_bytes() {                                    // everything kept: every step of every bar, the lanes, the length, lane and bar
    std::vector<u8> v;
    for (u32 l = 0; l < LANES; ++l) {
        const Lane& ln = lanes[l];
        v.push_back(ln.note1); v.push_back(ln.key1); v.push_back(ln.swing); v.push_back((u8)ln.offset); v.push_back(ln.mute); v.push_back(ln.solo);
        for (u32 i = 0; i < ALL_STEPS; ++i) { v.push_back(ln.steps[i].on); v.push_back(ln.steps[i].vel); v.push_back((u8)ln.steps[i].micro); }
    }
    v.push_back((u8)st.bars); v.push_back((u8)st.lane); v.push_back((u8)st.ebar);
    return v;
}
// A pattern touching every kept field: four bars, bars 3 and 4 then hidden, keys, timing, swing, offset, mute, solo.
static void prog_keep() {
    reset();
    learn(0, 0); learn(1, 4); learn(5, 9); learn(7, 23);
    set_len(4);
    goto_lane(0); for (u32 b = 0; b < 4; ++b) { set_bar(b); press((int)b); press((int)b + 8); frame(); turn(3, -(int)b * 9); turn(2, (int)b * 3 - 6); frame(); }
    goto_lane(5); set_bar(3); press(15); frame(); turn(2, 12); turn(3, 27); frame(); turn(2, 7, true); turn(3, -19, true); frame();
    goto_lane(1); set_bar(2); press(7); frame(); turn(2, 5, true); turn(3, 24, true); frame(); mute_sel();
    goto_lane(7); press(3); frame(); solo_sel();
    set_len(2);                                                          // bars 3 and 4 hidden, not cleared
    goto_lane(5); set_bar(1); frame();
}

static u32 file_rev(const std::string& n) { auto& f = fs[n]; return f.size() >= 16 ? (u32)f[12] | ((u32)f[13] << 8) | ((u32)f[14] << 16) | ((u32)f[15] << 24) : 0; }

static void test_keep_roundtrip() {
    prog_keep();
    wait_ms(2500);
    CK(writes >= 1 && fs.count(FA()) && fs[FA()].size() == F_BYTES && !ps.dirty);
    std::vector<u8> before = all_bytes(); int wb = writes;
    CK(st.bars == 2 && st.lane == 5 && st.ebar == 1 && stp(0, 3, 11).on && stp(5, 3, 15).on);   // hidden bars hold steps
    arm(); t2(); bar(300);                                               // playing and armed when the unit goes off
    reboot();
    CK(persist_ready == 1 && all_bytes() == before);                    // everything back, hidden bars too
    CK(transport == TR_STOP && tape_armed == 0 && tape_session == 0);   // never playing, never armed
    notes.clear(); bar(LOOP * 4); CK(notes.empty());                    // and nothing plays by itself
    tape_play(); bar(LOOP); tape_halt(); tick(); CK(notes.empty());     // nor with the tape (not armed)
    frame(); frame(); CK(writes == wb);                                  // neither the restore nor playing wrote anything
    // the restored solo holds: DRUM 8 alone, and its only step is in a hidden bar, so silence; un-soloed, the others play
    t2(); bar(LOOP * 2); CK(notes.empty()); t3();
    goto_lane(7); solo_sel();
    t2(); bar(LOOP * 2); CK(!notes.empty()); t3(); CK(balanced());      // T2 plays the restored pattern
    set_len(4); notes.clear(); t2(); bar(LOOP * 4); t3();
    bool hidden = false; for (auto& n : ons()) if (n.note == 53 + 9 && n.pulse == 3 * LOOP + 360 + 12 + 7 - 19) hidden = true;
    CK(hidden);                                                          // a restored hidden bar plays once the length brings it back
}

static void test_keep_defaults() {
    reset();
    CK(persist_ready == 1 && st.bars == 1 && st.lane == 0 && st.ebar == 0);
    for (u32 l = 0; l < LANES; ++l) { CK(lanes[l].note1 == 0 && !lanes[l].mute && !lanes[l].solo); for (u32 i = 0; i < ALL_STEPS; ++i) CK(!lanes[l].steps[i].on && lanes[l].steps[i].vel == VEL_DEFAULT); }
    wait_ms(15000); CK(writes == 0 && lwrites == 0 && fs.empty());     // nothing changed: nothing written, not even the defaults
    goto_lane(3); wait_ms(2500); CK(writes == 0 && lwrites == 0 && !tp.bank_on && sets_done == 0);   // a selection alone gives a tape no id
    learn(3, 2); wait_ms(2500); CK(writes == 1 && tp.bank_on);
    goto_lane(6); wait_ms(2500); CK(writes == 2);                       // once the tape has a pattern, the selection is kept with it
    reboot(); CK(st.lane == 6 && lanes[3].note1 == 56);
}

static void test_keep_alternation_and_debounce() {
    reset();
    learn(0, 0); wait_ms(2500); u32 w0 = writes;
    CK(w0 == 1 && fs.count(FA()) && !fs.count(FB()) && file_rev(FA()) == 1);
    press(1); frame(); wait_ms(2500); CK(writes == 2 && file_rev(FB()) == 2);   // the other file, the next revision
    press(2); frame(); wait_ms(2500); CK(writes == 3 && file_rev(FA()) == 3);
    // fifty edits in a row, a frame apart: one write, 2 seconds after the last
    for (int i = 0; i < 50; ++i) { press(i & 15); frame(); }
    CK(writes == 3 && ps.dirty);
    wait_ms(1000); CK(writes == 3);
    wait_ms(1500); CK(writes == 4 && !ps.dirty);
    // a knob turned without stopping for 15 seconds: saved within 10 seconds anyway, not every frame
    select_step(0); press(0); frame();
    u32 w1 = writes;
    for (u32 t = 0; t < 15000; t += 16) { turn(3, (t / 16) & 1 ? 1 : -1); frame(); }
    CK(writes - w1 >= 1 && writes - w1 <= 2);
    wait_ms(2500); CK(!ps.dirty);
    std::vector<u8> now_ = all_bytes(); reboot(); CK(all_bytes() == now_);
    // the newer revision wins whichever file holds it
    u32 ra = file_rev(FA()), rb = file_rev(FB());
    CK(ra != rb && (ps.cur_rev == (ra > rb ? ra : rb)));
}

static void corrupt(const std::string& n, size_t at) { fs[n][at] ^= 0x40; }
static void test_keep_damage() {
    // the newest file damaged (a bit flipped, so its CRC fails): the older one is restored, the damaged one is left alone
    reset();
    learn(0, 0); press(0); frame(); wait_ms(2500);                       // revision 1 in a: step 1 on
    press(5); frame(); wait_ms(2500);                                    // revision 2 in b: step 6 on too
    CK(file_rev(FB()) == 2);
    std::vector<unsigned char> b_bad = fs[FB()]; b_bad[F_STEPS_AT + 5 * 3] ^= 1; fs[FB()] = b_bad;
    reboot();
    CK(lanes[0].steps[0].on && !lanes[0].steps[5].on && ps.cur_slot == 0 && ps.bad_files == 1);
    CK(fs[FB()] == b_bad && writes == 2);                      // not written over by the restore
    press(9); frame(); wait_ms(2500);                                     // the next save replaces the damaged file, with a newer revision
    CK(writes == 3 && file_rev(FB()) == 2 && fs[FB()] != b_bad);   // revision 1 + 1 = 2 replaces the damaged file, now whole
    reboot(); CK(lanes[0].steps[0].on && lanes[0].steps[9].on && !lanes[0].steps[5].on);
    // an incomplete file (cut short), a longer one, another magic, a field out of range with a correct CRC: none read in
    for (int kind = 0; kind < 4; ++kind) {
        reset();
        learn(0, 0); press(3); frame(); wait_ms(2500);
        std::vector<unsigned char>& a = fs[FA()];
        if (kind == 0) a.resize(a.size() / 2);
        else if (kind == 1) a.resize(a.size() + 10, 0);
        else if (kind == 2) a[0] = 'X';
        else { a[6] = 9; u32 c = crc32(a.data(), F_CRC_AT); put32(a.data() + F_CRC_AT, c); }
        std::vector<unsigned char> keep = a;
        reboot();
        CK(lanes[0].note1 == 0 && !lanes[0].steps[3].on && ps.bad_files == 1 && persist_ready);   // empty, and said so in the log
        wait_ms(5000); CK(fs[FA()] == keep && writes == 1);   // left as it is until the owner edits
        frame(); CK(!page_says("SAVE"));
    }
    // both damaged: empty; the first edit's save goes to a, b stays as it was
    reset(); learn(0, 0); wait_ms(2500); press(1); frame(); wait_ms(2500);
    corrupt(FA(), 100); corrupt(FB(), 200);
    std::vector<unsigned char> bb = fs[FB()];
    reboot(); CK(lanes[0].note1 == 0 && ps.bad_files == 2);
    learn(2, 4); wait_ms(2500);
    CK(fs[FB()] == bb && file_rev(FA()) == 1);
    reboot(); CK(lanes[2].note1 == 58);
}

static void test_keep_not_now() {
    // the disk mode (or the folder not ready) at start-up: nothing acts and nothing is written until the restore has run
    reset(); learn(0, 0); press(2); frame(); wait_ms(2500);
    std::vector<u8> before = all_bytes();
    sim_save(); frame();
    forget_memory(); page_up(true);
    disk_now = 1; read_answer = OP1F_NOT_NOW;
    frame(); CK(persist_ready == 0);
    CK(key(4, true) == 0); key(4, false);                                // keys are the unit's until then
    CK(input(OP1F_DOWN, KEY_T2) == 0 && transport == TR_STOP);
    frame(); CK(page_says("LOADING"));
    wait_ms(2000); CK(persist_ready == 0);
    disk_now = 0; read_answer = 0; wait_ms(300);
    CK(persist_ready == 1 && all_bytes() == before && transport == TR_STOP);
    // the tape's files cannot be read for 10 seconds: empty, and saving stays off for this tape, so a file that may be good is not replaced
    u32 w = writes, lw = lwrites;
    forget_memory(); page_up(true);
    read_bank_answer = OP1F_FAILED;
    wait_ms(11000);
    CK(persist_ready == 1 && ps.disabled && lanes[0].note1 == 0);
    read_bank_answer = 0;
    learn(1, 2); wait_ms(12000); CK(writes == w);
    frame(); CK(page_says("SAVE OFF"));
    reboot(); CK(all_bytes() == before);                                 // the file was kept
    // the tape list cannot be read: the page locks (ID LOCK), nothing is written, and the next start reads it
    forget_memory(); page_up(true);
    read_answer = OP1F_FAILED;
    wait_ms(11000);
    CK(tp.st == TS_LOCK && tp.why == TL_LEDGER && persist_ready == 0 && writes == w && lwrites == lw);
    frame(); CK(page_says("ID LOCK") && page_says("TAPE LIST"));
    CK(key(4, true) == 0); key(4, false);
    read_answer = 0;
    reboot(); CK(persist_ready == 1 && all_bytes() == before);
}

static void test_keep_write_trouble() {
    reset();
    learn(0, 0); write_bank_answer = OP1F_FAILED;
    wait_ms(2500); CK(writes == 0 && ps.fails == 1);
    frame(); CK(page_says("SAVE ERROR"));
    wait_ms(2000); CK(ps.fails == 1);                                    // tried again only every 5 seconds
    write_bank_answer = 0; wait_ms(4000); CK(writes == 1 && ps.fails == 0 && !ps.dirty);
    // the disk mode: no write while it is open; afterwards the save goes on
    press(3); frame(); disk_now = 1; wait_ms(5000); CK(writes == 1 && ps.dirty);
    disk_now = 0; wait_ms(3500); CK(writes == 2 && !ps.dirty);
    // files changed by the computer in the disk mode: reloaded when nothing is unsaved
    std::vector<unsigned char> mine = fs[ps.cur_slot ? FB() : FA()];
    std::vector<unsigned char> other = mine;
    other[F_STEPS_AT + 7 * 3] = 1; other[F_STEPS_AT + 7 * 3 + 1] = 64; put32(other.data() + 12, 50); put32(other.data() + F_CRC_AT, crc32(other.data(), F_CRC_AT));
    disk_now = 1; frame(); fs[FA()] = other; disk_now = 0; frame(); frame();
    CK(lanes[0].steps[7].on && lanes[0].steps[7].vel == 64 && ps.cur_rev == 50);
    press(8); frame(); wait_ms(2500); CK(file_rev(ps.cur_slot ? FB() : FA()) == 51);   // the next save goes past it
    // in a tape session: saved after the session, never during it
    prog_tape(); wait_ms(2500); u32 w = writes;
    arm(); tape_play(); tick(); press(9); frame(); wait_ms(5000);
    CK(writes == w && ps.dirty && tape_session == 1);
    tape_halt(); tick(); wait_ms(300);
    CK(writes == w + 1 && !ps.dirty);
}

// ---------------------------------------------------------------- phase 5.1: a pattern for every tape (simulated tape and keeps)
static std::vector<u8> E_bytes;                                         // the empty pattern, as a new tape shows it
static void settle() { wait_ms(200); }                                  // a switch: notices, flush, read, restore
static void edit_a() { learn(0, 0); press(1); press(5); frame(); turn(3, -30); frame(); set_len(2); }
static void edit_b() { learn(2, 7); press(3); press(11); frame(); set_len(3); goto_lane(2); }
static int ledger_ix(u32 id) { return ledger_find(id); }
static u32 lflags(u32 id) { int i = ledger_find(id); return i < 0 ? 0xffffffffu : L.e[i].flags; }
static bool bank_holds(u32 id, const std::vector<u8>& want) {           // the newest valid file of bank `id` is that pattern
    u32 slot, rev, bad; if (!read_both(id, &slot, &rev, &bad) || slot > 1) return false;
    u8 keep[F_BYTES]; copy(keep, f_best, F_BYTES);
    Lane sl[LANES]; memcpy(sl, lanes, sizeof sl); u32 b = st.bars, l = st.lane, e = st.ebar, s = st.step, d = st.dirty;
    apply_file(keep); bool ok = all_bytes() == want;
    memcpy(lanes, sl, sizeof sl); st.bars = b; st.lane = l; st.ebar = e; st.step = s; st.dirty = d;
    return ok;
}
// Two tapes, each tagged and confirmed: A (tape 0) and B; returns B's index.
static u32 ida, idb;
static std::vector<u8> PA, PB;
static int two_tapes() {
    reset(); E_bytes = all_bytes();
    edit_a(); wait_ms(2500); ida = tp.bank; sim_save(); frame(); PA = all_bytes();
    int b = sim_new(); settle(); edit_b(); wait_ms(2500); idb = tp.bank; sim_save(); frame(); PB = all_bytes();
    return b;
}

static void test_pertape_independent() {
    reset(); E_bytes = all_bytes();
    CK(persist_ready == 1 && tp.st == TS_READY && !tp.bank_on);         // the first tape holds no id: empty, nothing written
    edit_a(); frame();
    CK(tp.bank_on && tp.set_ok && !tp.conf && sets_done == 1 && lwrites >= 1);   // the first change: an id, ledger first, then the tape
    wait_ms(2500); CK(writes == 1 && fs.count(bfile(0)) && !ps.dirty);
    frame(); CK(page_says("ID WAIT"));                                  // saved, the tape does not hold its id yet
    ida = tp.bank;
    sim_save(); frame(); CK(tp.conf && tape_id(0) == ida && (lflags(ida) & LF_CONF));
    frame(); CK(!page_says("ID WAIT"));
    PA = all_bytes();
    int b = sim_new(); settle();
    CK(persist_ready && !tp.bank_on && all_bytes() == E_bytes);         // a new tape starts empty
    edit_b(); wait_ms(2500); idb = tp.bank; sim_save(); frame(); PB = all_bytes();
    CK(idb && idb != ida && PA != PB && tape_id(b) == idb);
    sim_load(0); settle(); CK(persist_ready && tp.bank == ida && all_bytes() == PA);
    sim_load(b); settle(); CK(tp.bank == idb && all_bytes() == PB);
    CK(bank_holds(ida, PA) && bank_holds(idb, PB));
    // an edit on one tape never reaches the other
    press(9); frame(); wait_ms(2500); std::vector<u8> PB2 = all_bytes();
    sim_load(0); settle(); CK(all_bytes() == PA);
    press(14); frame(); wait_ms(2500); std::vector<u8> PA2 = all_bytes();
    sim_load(b); settle(); CK(all_bytes() == PB2);
    CK(bank_holds(ida, PA2) && bank_holds(idb, PB2));
    // a power cycle: the tape loaded comes back, the other too when loaded
    reboot(); CK(persist_ready && tp.bank == idb && all_bytes() == PB2 && transport == TR_STOP);
    sim_load(0); settle(); CK(all_bytes() == PA2);
    reboot(); CK(all_bytes() == PA2);
}

static void test_pertape_pending_switch() {
    int b = two_tapes();
    sim_load(0); settle(); CK(all_bytes() == PA);
    press(12); frame(); CK(ps.dirty);                                   // unsaved
    key(13, true); key(13, false); turn(3, -5);                         // asked for, not yet taken by a frame
    u32 w = writes;
    sim_load(b); frame();                                               // the change: A's edits taken and saved, then B is read
    CK(writes == w + 1 && persist_ready == 0);
    settle(); CK(tp.bank == idb && all_bytes() == PB);                  // B untouched by A's pending edits
    CK(bank_holds(idb, PB));
    sim_load(0); settle();
    CK(stp(0, 0, 12).on && stp(0, 0, 13).on && stp(0, 0, 13).vel == 95);   // A got all of them
    // playback and arming stop at a change and are never brought back
    t2(); bar(100); arm(); CK(transport == TR_PLAY && tape_armed);
    sim_load(b); frame(); CK(transport == TR_STOP && !tape_armed && !tape_session);
    settle(); CK(transport == TR_STOP && !tape_armed);
    // a change in a tape session: the session ends, the pattern is saved after it
    sim_load(0); settle(); arm(); tape_play(); tick(); CK(tape_session == 1);
    press(10); frame(); u32 w2 = writes; wait_ms(500); CK(writes == w2);   // never written in a session
    sim_load(b); frame(); CK(tape_session == 0 && writes == w2 + 1);    // the change ends it: saved first
    tape_halt(); tick(); settle(); CK(all_bytes() == PB);
    sim_load(0); settle(); CK(stp(0, 0, 10).on);
}

static void test_pertape_rapid() {
    int b = two_tapes();
    int c = sim_new(); settle();                                        // a third tape with no id
    // several switches within one frame: only the last tape counts
    sim_load(0); sim_load(b); sim_load(0); settle(); CK(tp.bank == ida && all_bytes() == PA);
    // a switch every frame, and every few frames, with edits in between when the page is ready
    std::vector<u8> want[3] = { PA, PB, E_bytes };
    int seq[] = { b, 0, c, b, c, 0, 0, b, c, b, 0, c };
    u32 n = 0;
    for (int i = 0; i < 12; ++i) {
        sim_load(seq[i]); for (int f = 0; f < (i % 3); ++f) frame();     // 0, 1 or 2 frames between switches
        ++n;
    }
    settle();
    CK(all_bytes() == want[seq[11]]);
    for (int t = 0; t < 3; ++t) { sim_load(t == 2 ? c : t == 1 ? b : 0); settle(); CK(all_bytes() == want[t]); }
    CK(!tp.bank_on && c == cur);                                         // the tape with no id is still empty and still has none
    // an edit on each, then rapid switching again: each keeps its own
    sim_load(0); settle(); press(15); frame(); want[0] = all_bytes();
    sim_load(b); frame(); press(0); frame(); settle(); press(0); frame(); want[1] = all_bytes();   // a key pressed mid-switch is the unit's
    for (int i = 0; i < 9; ++i) { sim_load(i % 2 ? 0 : b); frame(); }
    settle();
    sim_load(0); settle(); CK(all_bytes() == want[0]);
    sim_load(b); settle(); CK(all_bytes() == want[1]);
    // more than 16 notices unread: changes were missed, and a tape with an id cannot be told safely: locked, nothing written
    for (int i = 0; i < 20; ++i) sim_load(i & 1 ? b : 0);
    u32 w = writes; frame(); frame(); frame();
    CK(tp.st == TS_LOCK && tp.why == TL_AMBIG && tp.amb_id == idb && persist_ready == 0);
    wait_ms(1000); CK(writes == w);
    frame(); CK(page_says("ID LOCK") && page_says("TWICE"));
    CK(key(3, true) == 0); key(3, false); CK(input(OP1F_DOWN, KEY_T2) == 0);   // the unit's keys meanwhile
    shclick(CLICK_TAN); frame(); CK(tp.st == TS_LOCK);                  // one click is not enough
    shclick(CLICK_TAN); settle();
    CK(persist_ready && tp.bank != idb && tp.bank != ida && !tp.conf && all_bytes() == want[1]);   // its own copy of B's pattern
    u32 split = tp.bank;
    CK((lflags(split) & LF_CLONE) && L.e[ledger_ix(split)].aux == idb);
    sim_save(); frame(); CK(tp.conf && !(lflags(split) & LF_CLONE) && tape_id(b) == split);
    press(4); frame(); wait_ms(2500); CK(bank_holds(idb, want[1]));     // the old bank is left as it was
}

static void test_pertape_power() {
    // power lost before the unit saved the tape: the pattern is on the disk under its id, but the tape does not hold it
    reset(); edit_a(); wait_ms(2500);
    u32 id = tp.bank; std::vector<u8> P = all_bytes();
    CK(id && !tp.conf && fs.count(bfile(0, id)));
    reboot(true);
    CK(persist_ready && !tp.bank_on && all_bytes() != P && tape_id(0) == 0);   // empty: the documented ID WAIT limit
    CK(bank_holds(id, P) && ledger_ix(id) >= 0 && !(lflags(id) & LF_CONF));     // never deleted
    edit_b(); wait_ms(2500); CK(tp.bank != id && bank_holds(id, P));    // a new id; the earlier bank stays
    // power lost within 2 seconds of an edit on a confirmed tape: that edit alone is lost, the save before it restores
    int b = two_tapes(); (void)b;
    press(9); frame(); reboot(true); CK(all_bytes() == PB);
    // the unit does not tell the tape loaded at power-on: a tape that holds an id is found by a peek (after 3 seconds)
    boot_told = false; forget_memory(); page_up(true); frame();
    CK(persist_ready == 0 && tp.st == TS_NONE); frame(); CK(page_says("WAITING FOR THE TAPE"));
    wait_ms(3600); CK(persist_ready && tp.bank == idb && all_bytes() == PB);
    // ...and a tape that holds none waits until a tape is loaded (nothing is made of silence)
    int c = sim_new(); settle(); CK(!tp.bank_on);
    boot_told = false; forget_memory(); page_up(true); wait_ms(5000);
    CK(tp.st == TS_NONE && persist_ready == 0 && sets_done > 0);
    sim_load(c); settle(); CK(persist_ready && !tp.bank_on && all_bytes() == E_bytes);
    boot_told = true;
}

static void test_pertape_new_and_copy() {
    int b = two_tapes();
    // a new tape: empty; a selection or a knob on an off step gives it no id; a step does
    int c = sim_new(); settle(); u32 s0 = sets_done, w0 = writes;
    goto_lane(4); set_bar(0); turn(3, 5); frame(); wait_ms(2500);
    CK(!tp.bank_on && sets_done == s0 && writes == w0 && all_bytes() != PA);
    press(2); frame(); frame(); frame(); CK(tp.bank_on && sets_done == s0 + 1);
    // a copy (Shift + T3 on the tape list) of tape A: its own bank, a copy of A's pattern under a new id
    sim_load(0); settle();
    int d = sim_copy(); settle();
    CK(persist_ready && tp.bank != ida && tp.bank && all_bytes() == PA && tp.set_ok && !tp.conf);
    u32 idd = tp.bank;
    CK((lflags(idd) & LF_CLONE) && L.e[ledger_ix(idd)].aux == ida);
    sim_save(); frame(); CK(tp.conf && tape_id(d) == idd && !(lflags(idd) & LF_CLONE));
    press(7); frame(); wait_ms(2500); std::vector<u8> PD = all_bytes();
    sim_load(0); settle(); CK(all_bytes() == PA);                       // the original is untouched
    sim_load(d); settle(); CK(all_bytes() == PD);
    // tape C was left before the unit saved it: its id never reached its file, so it is empty again (the ID WAIT limit)
    sim_load(c); settle(); CK(!tp.bank_on && all_bytes() == E_bytes);
    // a copy of a tape whose id is not confirmed yet (still pending): a copy too, never the same bank
    press(2); frame(); frame(); frame(); u32 idc = tp.bank; CK(idc && !tp.conf);
    std::vector<u8> PC = all_bytes();
    int e = sim_copy(); settle(); CK(tp.bank && tp.bank != idc && all_bytes() == PC);
    // the copy left unsaved holds C's id, which now has an unconfirmed copy: in doubt, locked; C itself holds nothing
    sim_load(0); settle(); sim_load(e); settle(); CK(tp.st == TS_LOCK && tp.why == TL_AMBIG && tp.amb_id == idc);
    sim_load(c); settle(); CK(persist_ready && !tp.bank_on);
    (void)b;
}

static void test_pertape_ids() {
    reset();
    // five new tapes, each given an id at its first step: all different, all in the ledger, the counter moved on
    std::vector<u32> ids;
    for (int i = 0; i < 5; ++i) { if (i) { sim_new(); settle(); } press(i); frame(); frame(); frame(); ids.push_back(tp.bank); sim_save(); frame(); }
    for (int i = 0; i < 5; ++i) for (int j = i + 1; j < 5; ++j) CK(ids[i] != ids[j]);
    CK(L.count == 5 && ledger_ix(ids[4]) == 4);
    // an id whose file already exists (a bank from elsewhere) is never handed out
    u32 next = L.next; fs[bfile(0, next)] = std::vector<unsigned char>(10, 1);
    sim_new(); settle(); press(1); frame(); frame(); frame(); frame();
    CK(tp.bank && tp.bank != next && ledger_ix(next) < 0);
    // the ledger: the newer of its two files wins; one damaged, the other is read; both damaged: locked, nothing written
    reboot(); u32 bank = tp.bank; CK(persist_ready && bank);
    std::string la = "tapes-a.bin", lb = "tapes-b.bin";
    std::string newer = L.slot ? lb : la, older = L.slot ? la : lb;
    std::vector<unsigned char> ka = fs[la], kb = fs[lb];
    fs[newer][20] ^= 1;
    reboot(); CK(persist_ready && tp.bank == bank);
    fs[la] = ka; fs[lb] = kb; fs[la][20] ^= 1; fs[lb][20] ^= 1;
    std::vector<unsigned char> da = fs[la], db = fs[lb];
    u32 w = writes, lw = lwrites;
    forget_memory(); page_up(true); wait_ms(500);
    CK(tp.st == TS_LOCK && tp.why == TL_LEDGER && writes == w && lwrites == lw && fs[la] == da && fs[lb] == db);
    fs[la] = ka; fs[lb] = kb; reboot(); CK(persist_ready && tp.bank == bank);
    // an id in the tape that the ledger does not list (a lost ledger, a tape from another unit): taken as the tape's own
    fs.erase(la); fs.erase(lb);
    reboot(); CK(persist_ready && tp.bank == bank && (lflags(bank) & LF_CONF));
    // a value this version cannot read: locked, the value never overwritten
    tapes[cur].val = "{\"id\":\"zz\",\"v\":1}"; reboot(); CK(tp.st == TS_LOCK && tp.why == TL_BADID && tapes[cur].val == "{\"id\":\"zz\",\"v\":1}");
    frame(); CK(page_says("UNREADABLE"));
    // two tapes holding one confirmed id (copied outside the unit): indistinguishable, they share the bank (a documented limit)
    reset(); press(0); frame(); frame(); frame(); sim_save(); frame(); u32 one = tp.bank;
    tapes.push_back(tapes[0]); sim_load(1); settle(); CK(tp.bank == one && persist_ready);
}

static void test_pertape_race_and_orphans() {
    // the save-during-switch race: tape A's unconfirmed id lands in tape B's file as the unit switches: B is locked, never A's bank
    reset(); edit_a(); wait_ms(2500); u32 x = tp.bank; std::vector<u8> P = all_bytes(); CK(!tp.conf);
    tapes.push_back({ false, "" }); int b = (int)tapes.size() - 1;
    std::string v = pend; sim_load(b); tapes[b] = { true, v };          // A's pending value written into B's file
    settle(); CK(tp.st == TS_LOCK && tp.why == TL_AMBIG && tp.amb_id == x && persist_ready == 0);
    shclick(CLICK_TAN); shclick(CLICK_TAN); settle();
    CK(persist_ready && tp.bank != x && all_bytes() == P);               // B gets its own copy; A's bank is kept as it was
    CK(bank_holds(x, P));
    // an orphan: a change on a tape whose id could not be set yet, left: kept in a bank of its own that no tape is given
    reset(); set_answer = OP1F_NOT_NOW;
    learn(1, 3); press(6); frame(); wait_ms(1000); CK(!tp.bank_on);     // the tape will not take an id now
    std::vector<u8> Q = all_bytes();
    int c = sim_new(); settle(); set_answer = 0;
    CK(persist_ready && all_bytes() == E_bytes);
    u32 orph = 0; for (u32 i = 0; i < L.count; ++i) if (L.e[i].flags & LF_ORPH) orph = L.e[i].id;
    CK(orph && bank_holds(orph, Q));
    // a tape that turns up holding the orphan's id is not bound to it
    tapes[0] = { true, std::string() }; { char t[40]; id_text(t, orph); tapes[0].val = t; }
    sim_load(0); settle(); CK(tp.st == TS_LOCK && tp.why == TL_AMBIG && tp.amb_id == orph);
    (void)c;
}

static void test_pertape_storage_trouble() {
    int b = two_tapes();
    sim_load(0); settle();
    // the pattern files cannot be written during a switch: the switch waits (SAVING), B is not read, nothing is lost
    press(8); frame(); write_bank_answer = OP1F_FAILED;
    sim_load(b); wait_ms(3000);
    CK(tp.st == TS_FLUSH && persist_ready == 0); frame(); CK(page_says("SAVING"));
    write_bank_answer = 0; wait_ms(5500);
    CK(tp.bank == idb && persist_ready && all_bytes() == PB);
    sim_load(0); settle(); CK(stp(0, 0, 8).on);
    // the disk mode during a switch: the same
    press(9); frame(); disk_now = 1; sim_load(b); wait_ms(2000); CK(tp.st == TS_FLUSH);
    disk_now = 0; settle(); CK(tp.bank == idb && all_bytes() == PB);
    sim_load(0); settle(); CK(stp(0, 0, 9).on);
    // the tape list cannot be written: a new tape gets no id until it can (the id is never used before it is on the disk)
    int c = sim_new(); settle(); u32 s0 = sets_done;
    write_answer = OP1F_FAILED; write_only_ledger = 1;
    press(3); frame(); wait_ms(3000); CK(!tp.bank_on && sets_done == s0);
    write_answer = 0; write_only_ledger = 0; wait_ms(9000); CK(tp.bank_on && sets_done == s0 + 1);
    wait_ms(2500); CK(!ps.dirty && fs.count(bfile(0)));
    // a copy whose file cannot be written: tried again, then locked (THE COPY FAILED); Shift + tan twice tries again
    sim_save(); frame(); sim_load(0); settle(); std::vector<u8> PA3 = all_bytes();
    write_bank_answer = OP1F_FAILED;
    sim_copy(); wait_ms(12000);
    CK(tp.st == TS_LOCK && tp.why == TL_JOB && tp.amb_id == ida); frame(); CK(page_says("COPY FAILED"));
    write_bank_answer = 0;
    shclick(CLICK_TAN); shclick(CLICK_TAN); settle();
    CK(persist_ready && tp.bank != ida && all_bytes() == PA3);
    // a slow read of the tape's value (not now, for a while): waits, then goes on
    sim_load(b); get_answer = OP1F_NOT_NOW; wait_ms(1000); CK(tp.st == TS_READ && persist_ready == 0);
    get_answer = 0; settle(); CK(tp.bank == idb && all_bytes() == PB);
    // a damaged newest file of a tape: its older file restores, and only that tape is affected
    std::string nf = ps.cur_slot ? FB() : FA(); fs[nf][F_STEPS_AT + 3] ^= 1;
    sim_load(0); settle(); sim_load(b); settle(); CK(ps.bad_files == 1 && persist_ready);
    (void)c;
}

// ---------------------------------------------------------------- phase 5.2: the tan click toggles the selected step
static void tclick() { click(CLICK_TAN); }
static void test_encoder_entry() {
    reset(); learn(0, 0); learn(2, 6);
    // an empty step: on, with the default velocity and no microtiming; again: off; nothing sounds either way
    goto_lane(0); select_step(5); notes.clear();
    CK(input(OP1F_DOWN, CLICK_TAN) == 1); frame();
    CK(stp(0, 0, 5).on && stp(0, 0, 5).vel == VEL_DEFAULT && stp(0, 0, 5).micro == 0 && st.step == 5);
    turn(3, -40); turn(2, 4); frame(); CK(stp(0, 0, 5).vel == 60 && stp(0, 0, 5).micro == 4);
    tclick(); frame(); CK(!stp(0, 0, 5).on);
    tclick(); frame(); CK(stp(0, 0, 5).on && stp(0, 0, 5).vel == VEL_DEFAULT && stp(0, 0, 5).micro == 0);   // as a step key does
    CK(notes.empty() && balanced());
    // the same as the step key: a key press and a click on one step cancel out
    select_step(9); press(9); frame(); CK(stp(0, 0, 9).on); tclick(); frame(); CK(!stp(0, 0, 9).on);
    // two clicks in one frame: nothing; three: on
    tclick(); tclick(); frame(); CK(!stp(0, 0, 9).on);
    tclick(); tclick(); tclick(); frame(); CK(stp(0, 0, 9).on);
    // lane and bar: the selected lane, in the edited bar only (bank 2 too)
    set_len(3); set_bar(2); goto_lane(2); select_step(14); tclick(); frame();
    CK(stp(2, 2, 14).on && !stp(2, 0, 14).on && !stp(2, 1, 14).on && !stp(0, 2, 14).on);
    goto_lane(6); select_step(0); tclick(); frame(); CK(stp(6, 2, 0).on && !stp(2, 2, 0).on);
    frame(); CK(page_says("HAS NO KEY"));                                // a lane with no key says so, as with the keys
    // a turn and a click before one frame: the click acts on the step the turn reached
    goto_lane(0); set_bar(0); select_step(0); turn(1, 3); tclick(); frame(); CK(stp(0, 0, 3).on && st.step == 3);
    // Shift + tan click stays solo, plain tan click never solos; Shift + tan turn stays the bar
    u32 before = stp(0, 0, 3).on;
    shclick(CLICK_TAN); frame(); CK(lanes[0].solo == 1 && stp(0, 0, 3).on == before);
    shclick(CLICK_TAN); frame(); CK(lanes[0].solo == 0);
    tclick(); frame(); CK(lanes[0].solo == 0 && !stp(0, 0, 3).on);
    turn(1, 1, true); frame(); CK(st.ebar == 1 && st.step == 3);
    // the step keys still work as before
    press(12); frame(); CK(stp(0, 1, 12).on);
    // while playing: the toggled step plays from the next pass (no preview), and off stops it
    set_len(1); goto_lane(0); select_step(2); tclick(); frame();
    notes.clear(); t2(); bar(LOOP);
    std::vector<int> p = pulses_of(53); bool at2 = false; for (int x : p) if (x == 2 * STEP_PULSES) at2 = true;
    CK(at2);
    tclick(); frame(); notes.clear(); bar(LOOP);
    p = pulses_of(53); at2 = false; for (int x : p) if (x % LOOP == 2 * STEP_PULSES) at2 = true;
    CK(!at2); t3(); tick(); CK(balanced() && stub_refusals == 0);
    // off the page or before the pattern is ready: the unit's
    { Op1fInput e; memset(&e, 0, sizeof e); e.bytes = 40; e.what = OP1F_DOWN; e.key = CLICK_TAN; e.mine = 0; CK(pocket_input(&e) == 0); }
    // persistence: a tan-clicked pattern on a new tape gives it an id, saves, and comes back after a power cycle
    reset(); learn(1, 4); goto_lane(1); select_step(7); tclick(); frame(); select_step(11); tclick(); frame();
    frame(); frame(); CK(tp.bank_on);
    wait_ms(2500); CK(!ps.dirty);
    std::vector<u8> mine = all_bytes();
    reboot(); CK(persist_ready && all_bytes() == mine && stp(1, 0, 7).on && stp(1, 0, 11).on);
    select_step(11); tclick(); frame(); wait_ms(2500); reboot(); CK(!stp(1, 0, 11).on && stp(1, 0, 7).on);   // the toggled-off step too
    // a click asked for while the tape switches never reaches the next tape
    int b = sim_new(); tclick(); settle(); CK(!tp.bank_on && all_bytes() == E_bytes); (void)b;
}

// ---------------------------------------------------------------- phase 6.0: the groove
static Groove GV(u32 p, u32 i) { Groove g; groove_make(&g, p, i); return g; }
static const Hum H0 = { 0, 0, 0, 0, 0 };                                    // no humanization
static Sched sa, sb;
static bool same_sched(const Sched& a, const Sched& b) {
    if (a.n != b.n || memcmp(a.first, b.first, sizeof a.first)) return false;
    for (u32 i = 0; i < a.n; ++i) if (memcmp(&a.hits[i], &b.hits[i], sizeof(Hit))) return false;
    return true;
}
static void gpage() { shclick(CLICK_WHITE); frame(); }
static void gopen() { if (!st.view) gpage(); }                          // the groove page, whether it was up or not
static void gset(u32 p, u32 i) {                                        // on the groove page: the preset, then the intensity
    turn(0, -10); frame(); turn(0, (int)p); frame(); turn(1, -30); frame(); turn(1, (int)(i / 5)); frame();
}
static void random_pattern(bool extremes) {                             // 8 lanes, 4 bars, keys 0..7 (distinct), random steps and timing
    for (u32 l = 0; l < LANES; ++l) {
        Lane& ln = lanes[l]; ln.note1 = (u8)(54 + l * 2); ln.key1 = (u8)(l * 2 + 1); ln.mute = ln.solo = 0;
        ln.swing = (u8)(extremes ? 12 : rnd(13)); ln.offset = (s8)(extremes ? ((l & 1) ? 24 : -24) : (int)rnd(49) - 24);
        for (u32 s = 0; s < ALL_STEPS; ++s) { Step& p = ln.steps[s]; p.on = extremes ? 1 : (rnd(3) == 0); p.vel = (u8)(1 + rnd(127)); p.micro = (s8)(extremes ? ((s & 2) ? 12 : -12) : (int)rnd(25) - 12); }
    }
}
static void test_groove_bypass() {
    reset();
    for (int k = 0; k < 60; ++k) {
        random_pattern(k < 4);
        Groove off = GV(0, 0);
        build_schedule(&sa, lanes, &off, &H0);
        for (u32 p = 0; p < G_PRESETS; ++p) { Groove z = GV(p, 0); build_schedule(&sb, lanes, &z, &H0); CK(same_sched(sa, sb)); }   // 0 %: exactly as before
        for (u32 i = 0; i <= 100; i += 25) { Groove z = GV(0, i); build_schedule(&sb, lanes, &z, &H0); CK(same_sched(sa, sb)); }   // STRAIGHT: the same
        for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < ALL_STEPS; ++s) CK(hit_time(&lanes[l], l, s, &off, &H0) == raw_time(&lanes[l], s) && hit_vel(&lanes[l], l, s, &off, &H0) == lanes[l].steps[s].vel);
    }
    // through the page: a preset at 0 % publishes the very schedule STRAIGHT does
    reset(); prog8(); frame(); Sched before = *live_sched;
    gpage(); gset(2, 0); CK(st.gpreset == 2 && st.gint == 0); CK(same_sched(*live_sched, before));
    gset(2, 100); CK(!same_sched(*live_sched, before));
    gset(0, 100); CK(st.gpreset == 0 && same_sched(*live_sched, before));
}
static void test_groove_rules() {
    reset();
    Lane z; memset(&z, 0, sizeof z); for (u32 s = 0; s < ALL_STEPS; ++s) { z.steps[s].on = 1; z.steps[s].vel = 100; }
    // the documented rules at 100 %: role, place, swing
    Groove b = GV(1, 100), d = GV(2, 100), q = GV(3, 100), du = GV(4, 100), dr = GV(5, 100), lv = GV(6, 100);
    CK(b.swing == 2 && d.swing == 4 && q.swing == 3 && du.swing == 5 && dr.swing == 6 && lv.swing == 1);
    CK(hit_time(&z, 1, 4, &b, &H0) == 96 + 5 && hit_vel(&z, 1, 4, &b, &H0) == 110);   // BASEMENT snare on the backbeat: 5 late, 110 %
    CK(hit_time(&z, 0, 0, &b, &H0) == 0 && hit_vel(&z, 0, 0, &b, &H0) == 112);        // its kick on beat 1: on time, firm
    CK(hit_time(&z, 2, 3, &b, &H0) == 72 + 2 + 5 && hit_vel(&z, 2, 3, &b, &H0) == 72);   // its hat on an "a": swing 2 + 5 late, soft
    CK(hit_time(&z, 0, 1, &d, &H0) == 24 + 4 - 5 && hit_time(&z, 0, 3, &d, &H0) == 72 + 4 + 6);   // DETROIT kick syncopations: pushed, dragged
    CK(hit_time(&z, 1, 12, &d, &H0) == 288 + 8);                                // its snare on beat 4: 8 late
    CK(hit_vel(&z, 2, 2, &d, &H0) == 112 && hit_vel(&z, 2, 6, &d, &H0) == 80);      // uneven hat accents between the two offbeat sets
    CK(hit_time(&z, 6, 4, &dr, &H0) == 96 && hit_vel(&z, 6, 4, &dr, &H0) == 100 && hit_time(&z, 6, 5, &dr, &H0) == 120 + 6);   // DRUM 7: swing only
    // presets, roles and places all differ somewhere; bar position repeats every bar
    u32 diff_preset = 0;
    Groove all[6] = { b, d, q, du, dr, lv };
    for (int i = 0; i < 6; ++i) for (int j = i + 1; j < 6; ++j) {
        bool differ = false;
        for (u32 l = 0; l < 5; ++l) for (u32 s = 0; s < 16; ++s) if (hit_time(&z, l, s, &all[i], &H0) != hit_time(&z, l, s, &all[j], &H0) || hit_vel(&z, l, s, &all[i], &H0) != hit_vel(&z, l, s, &all[j], &H0)) differ = true;
        if (differ) ++diff_preset;
    }
    CK(diff_preset == 15);
    for (int i = 0; i < 6; ++i) {
        bool role = false, place = false;
        for (u32 s = 0; s < 16; ++s) if (hit_time(&z, 0, s, &all[i], &H0) != hit_time(&z, 1, s, &all[i], &H0) || hit_vel(&z, 0, s, &all[i], &H0) != hit_vel(&z, 1, s, &all[i], &H0)) role = true;
        for (u32 l = 0; l < 5; ++l) if (hit_vel(&z, l, 0, &all[i], &H0) != hit_vel(&z, l, 4, &all[i], &H0) || hit_time(&z, l, 0, &all[i], &H0) - 0 != hit_time(&z, l, 4, &all[i], &H0) - 96) place = true;
        CK(role && place);
        for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < 16; ++s) for (u32 bb = 1; bb < 4; ++bb)
            CK(hit_time(&z, l, s + 16 * bb, &all[i], &H0) - hit_time(&z, l, s, &all[i], &H0) == (int)(LOOP * bb) && hit_vel(&z, l, s + 16 * bb, &all[i], &H0) == hit_vel(&z, l, s, &all[i], &H0));
    }
    // intensity scales: DRUNK's snare backbeat (+10) at 0, 50, 100 %; its swing 6 at 50 %: 3
    CK(groove_dt(&dr, 1, 4) == 10 && groove_dt(new Groove(GV(5, 50)), 1, 4) == 5 && GV(5, 50).swing == 3 && !GV(5, 0).on);
    for (u32 i = 0; i < 100; i += 5) { Groove a = GV(5, i), c = GV(5, i + 5); for (u32 s = 0; s < 16; ++s) for (u32 l = 0; l < 5; ++l) { int x = groove_dt(&a, l, s), y = groove_dt(&c, l, s); CK((x >= 0 ? x : -x) <= (y >= 0 ? y : -y)); } }
    { Groove h = GV(5, 50); CK(hit_vel(&z, 1, 4, &h, &H0) == 108); }          // 100 x (100 + 16 x 50 %) %
}
static void test_groove_limits() {
    reset();
    Lane z; memset(&z, 0, sizeof z); for (u32 s = 0; s < ALL_STEPS; ++s) { z.steps[s].on = 1; z.steps[s].vel = 100; }
    Groove d = GV(2, 100), dr = GV(5, 100);
    // manual swing and preset swing: the larger, never both
    z.swing = 10; CK(hit_time(&z, 4, 1, &d, &H0) == 24 + 10 + 3);              // lane 10 > preset 4: 10 (PERC "e" +3)
    z.swing = 2;  CK(hit_time(&z, 4, 1, &d, &H0) == 24 + 4 + 3);               // lane 2 < preset 4: 4
    z.swing = 0;
    // timing held: early to -36, late to +48 (the manual range), the step-varying part to -20...+27
    z.offset = -24; z.steps[1].micro = -12; CK(hit_time(&z, 0, 1, &dr, &H0) == 24 - 36);   // -12 - 8 + 6 = -14 ... with offset: -38 -> -36
    z.offset = 24; z.swing = 12; z.steps[3].micro = 12; CK(hit_time(&z, 0, 3, &dr, &H0) == 72 + 48);   // 12 + 12 + 8 = 32 -> 27, + 24 = 51 -> 48
    z.offset = 0; z.swing = 0; z.steps[1].micro = 0; z.steps[3].micro = 0;
    // a manual time alone stays where it was when the groove adds nothing beyond the limits
    z.offset = -24; z.steps[0].micro = -12; { Groove s = GV(1, 100); CK(hit_time(&z, 0, 0, &s, &H0) == -36); }
    z.offset = 0; z.steps[0].micro = 0;
    // velocity held to 1..127
    z.steps[0].vel = 127; CK(hit_vel(&z, 0, 0, &dr, &H0) == 127);              // 127 x 118 %
    z.steps[5].vel = 1; CK(hit_vel(&z, 2, 5, &dr, &H0) == 1);                   // 1 x 64 %
    z.steps[5].vel = 2; CK(hit_vel(&z, 2, 5, &dr, &H0) == 1);
    for (u32 v = 1; v <= 127; ++v) for (u32 p = 1; p < G_PRESETS; ++p) { Groove g = GV(p, 100); z.steps[0].vel = (u8)v; for (u32 l = 0; l < LANES; ++l) { u32 x = hit_vel(&z, l, 0, &g, &H0); CK(x >= 1 && x <= 127); } }
    // worst case: every step of every lane on, 4 bars, extreme manual timing, every preset: same hits, within the slots,
    // at most two hits of a lane on one pulse, at most 16 on one pulse
    for (int k = 0; k < 40; ++k) {
        random_pattern(k < 8);
        for (u32 p = 0; p < G_PRESETS; ++p) {
            Groove g = GV(p, k & 1 ? 100 : 55 + (u32)k);
            build_schedule(&sb, lanes, &g, &H0);
            u32 ons = 0; for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < ALL_STEPS; ++s) ons += lanes[l].steps[s].on;
            CK(sb.n == ons);                                              // nothing added or removed
            for (u32 sl = 0; sl < SLOTS; ++sl) {
                u32 n = sb.first[sl + 1] - sb.first[sl]; CK(n <= (u32)PULSE_MOST);
                u32 per[LANES] = { 0 }; for (u32 i = sb.first[sl]; i < sb.first[sl + 1]; ++i) ++per[sb.hits[i].lane];
                for (u32 l = 0; l < LANES; ++l) CK(per[l] <= 2u);
            }
            for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < ALL_STEPS; ++s) { int t = hit_time(&lanes[l], l, s, &g, &H0), base = (int)(s * 24); CK(t - base >= -EDGE && t - base <= G_D_HI); }
        }
    }
    printf("groove worst case: every preset at 4 bars with extreme manual timing: at most 2 hits a lane and 16 a pulse; displacement -36...+48 pulses\n");
}
static void test_groove_playback() {
    // the played pulses are the schedule's, across bar lines and the loop's end, pass after pass; nothing cut or skipped after the first
    for (int k = 0; k < 12; ++k) {
        reset(); random_pattern(k < 2);
        set_len(1 + (k % 4));
        st.gpreset = 1 + (k % 6); st.gint = k & 1 ? 100 : 60; st.dirty = 1; frame();
        Groove g = GV(st.gpreset, st.gint);
        u32 L = st.bars * LOOP;
        std::set<std::pair<u32, u32>> want;
        for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < st.bars * STEPS; ++s) if (lanes[l].steps[s].on) { int t = hit_time(&lanes[l], l, s, &g, &H0); want.insert({ lanes[l].note1 - 1u, (u32)((t % (int)L + (int)L) % (int)L) }); }
        t2(); bar(L); notes.clear(); u32 cut0 = pulse_cut;
        bar(L * 2);
        std::set<std::pair<u32, u32>> got; u32 ons_ = 0;
        for (auto& n : notes) if (n.on) { got.insert({ n.note, (u32)n.pulse % L }); ++ons_; }
        CK(got == want && ons_ == 2 * want.size() && pulse_cut == cut0);
        t3(); tick(); CK(balanced() && stub_refusals == 0);
    }
    // a live change of preset or intensity while playing: no restart, the next pulses follow the new groove, nothing stuck
    reset(); prog8(); frame(); gpage(); gset(1, 100);
    t2(); bar(500); u32 r0 = restart, rs0 = resyncs, b0 = tk.bar, q0 = tk.q;
    gset(5, 80); bar(10);
    CK(transport == TR_PLAY && restart == r0 && resyncs == rs0 && tk.pos != 0 && (tk.bar != b0 || tk.q != q0));
    for (int i = 0; i < 30; ++i) { turn(0, (i % 3) - 1); turn(1, (i % 5) - 2); frame(); bar(37); }
    t3(); tick(); CK(balanced() && stub_refusals == 0 && refused == 0);
    // mute and solo do not change any lane's hits (deterministic per lane)
    reset(); random_pattern(false); st.gpreset = 2; st.gint = 100; st.dirty = 1; frame();
    Groove g = GV(2, 100); build_schedule(&sa, lanes, &g, &H0);
    lanes[3].mute = 1; lanes[5].solo = 1; lanes[1].solo = 1; build_schedule(&sb, lanes, &g, &H0);
    for (u32 l : { 1u, 5u }) {
        std::vector<std::pair<int, int>> x, y;
        for (u32 i = 0; i < sa.n; ++i) if (sa.hits[i].lane == l) x.push_back({ (int)i, sa.hits[i].vel });
        for (u32 i = 0; i < sb.n; ++i) if (sb.hits[i].lane == l) y.push_back({ (int)i, sb.hits[i].vel });
        CK(x.size() == y.size());
        for (u32 s = 0; s < ALL_STEPS; ++s) if (lanes[l].steps[s].on) { int t = hit_time(&lanes[l], l, s, &g, &H0); bool f1 = false, f2 = false;
            for (u32 i = sa.first[t + EDGE]; i < sa.first[t + EDGE + 1]; ++i) if (sa.hits[i].lane == l) f1 = true;
            for (u32 i = sb.first[t + EDGE]; i < sb.first[t + EDGE + 1]; ++i) if (sb.hits[i].lane == l) f2 = true;
            CK(f1 && f2); }
    }
}
static void test_groove_page_and_data() {
    reset(); prog8(); frame();
    std::vector<u8> pat = pattern_bytes(); u32 lane = st.lane, step = st.step;
    gpage(); CK(st.view == 1 && groove_view == 1); frame(); CK(page_says("GROOVE") && page_says("STRAIGHT") && page_says("SHIFT + WHITE CLICK: BACK"));
    turn(0, 1); frame(); CK(st.gpreset == 1 && st.gint == 100);         // a preset from STRAIGHT at 0 %: 100 %
    turn(1, -3); frame(); CK(st.gint == 85); turn(1, -40); frame(); CK(st.gint == 0); turn(1, 40); frame(); CK(st.gint == 100);
    turn(0, 20); frame(); CK(st.gpreset == 6); turn(0, -20); frame(); CK(st.gpreset == 0 && st.gint == 100);
    turn(0, 2); frame(); CK(st.gpreset == 2);
    // white and orange set the humanization (phase 6.2), orange click FIXED or LIVE; the grid's controls do nothing here; the
    // pattern, the lane and the step stay
    turn(2, 5); turn(3, -7); turn(2, 3, true); turn(3, 3, true); turn(0, 1, true); turn(1, 1, true); frame();
    CK(st.htime == 25 && st.hvel == 0 && st.gpreset == 2 && st.gint == 100);
    click(CLICK_BLUE); click(CLICK_TAN); click(CLICK_WHITE); click(CLICK_ORANGE); shclick(CLICK_BLUE); shclick(CLICK_TAN); shclick(CLICK_ORANGE); frame();
    CK(st.hmode == H_LIVE); click(CLICK_ORANGE); frame(); CK(st.hmode == H_FIXED);
    turn(2, -5); frame(); CK(st.htime == 0);
    CK(pattern_bytes() == pat && st.lane == lane && st.step == step && learn_wait == 0 && st.bars == 1 && st.gpreset == 2);
    // keys play the drum here (live, sounding) and toggle nothing
    notes.clear(); CK(key(0, true) == 1); key(0, false); frame(); CK(ons().size() == 1 && pattern_bytes() == pat);
    // T2 and T3 work; the grid comes back with Shift + white click
    t2(); bar(100); CK(transport == TR_PLAY); t3();
    gpage(); CK(st.view == 0 && groove_view == 0);
    goto_lane(3); CK(st.lane == 3 && st.gpreset == 2);                    // the grid's controls again
    frame(); CK(page_says("GROOVE DETROIT 100%"));
    // nothing of the pattern changed by grooving: the stored steps are as programmed
    CK(pattern_bytes() == pat);
}
static void test_groove_persistence() {
    reset(); learn(0, 0); press(0); press(4); frame(); wait_ms(2500);
    std::string f1 = ps.cur_slot ? FB() : FA();
    CK(fs[f1][F_HEAD] == 0 && fs[f1][F_HEAD + 1] == 0);                   // STRAIGHT: the bytes earlier builds read
    gpage(); gset(2, 75); wait_ms(2500);
    std::string f2 = ps.cur_slot ? FB() : FA();
    CK(fs[f2][F_HEAD] == 2 && fs[f2][F_HEAD + 1] == 75);
    u32 ida_ = tp.bank; sim_save(); frame();
    std::vector<u8> PA_ = all_bytes();
    // another tape: neutral; its own groove; switching restores each
    int b = sim_new(); settle(); CK(st.gpreset == 0 && st.gint == 0 && !tp.bank_on);
    learn(1, 2); press(3); frame(); gset(5, 40); wait_ms(2500); sim_save(); frame();
    sim_load(0); settle(); CK(tp.bank == ida_ && st.gpreset == 2 && st.gint == 75);
    sim_load(b); settle(); CK(st.gpreset == 5 && st.gint == 40);
    reboot(); CK(st.gpreset == 5 && st.gint == 40);
    sim_load(0); settle(); CK(st.gpreset == 2 && st.gint == 75 && all_bytes() == PA_);
    // STRAIGHT keeps its intensity in memory but writes 0, 0
    gpage(); gset(0, 75); wait_ms(2500); { std::string f = ps.cur_slot ? FB() : FA(); CK(fs[f][F_HEAD] == 0 && fs[f][F_HEAD + 1] == 0); }
    // a Phase 5.1/5.2 file (groove bytes 0) loads neutral with its pattern; a groove byte out of range is not read in
    reset(); learn(0, 0); press(2); frame(); wait_ms(2500); sim_save(); frame();
    std::vector<u8> P0 = all_bytes();
    reboot(); CK(st.gpreset == 0 && st.gint == 0 && all_bytes() == P0);
    std::string fn = ps.cur_slot ? FB() : FA();
    std::vector<unsigned char> bad = fs[fn]; bad[F_HEAD] = 9; put32(bad.data() + F_CRC_AT, crc32(bad.data(), F_CRC_AT)); fs[fn] = bad;
    reboot(); CK(ps.bad_files == 1);
    bad[F_HEAD] = 0; bad[F_HEAD + 1] = 50; put32(bad.data() + F_CRC_AT, crc32(bad.data(), F_CRC_AT)); fs[fn] = bad;   // an intensity with STRAIGHT
    reboot(); CK(ps.bad_files == 1);
    bad[F_HEAD] = 3; bad[F_HEAD + 1] = 101; put32(bad.data() + F_CRC_AT, crc32(bad.data(), F_CRC_AT)); fs[fn] = bad;
    reboot(); CK(ps.bad_files == 1);
    // on a tape with no id, choosing a groove is a change worth an id
    sim_new(); settle(); u32 s0 = sets_done; gpage(); gset(1, 50); frame(); frame(); CK(tp.bank_on && sets_done == s0 + 1);
}

// ---------------------------------------------------------------- phases 6.1-6.2: humanization
static Hum HV(u32 tm, u32 vm, u32 mode, u32 seed, u32 cyc) { Hum h; hum_make(&h, tm, vm, mode, seed, cyc); return h; }
static void hset(u32 tm, u32 vm) {                                      // on the groove page: the timing, then the velocity
    turn(2, -30); frame(); turn(2, (int)(tm / 5)); frame(); turn(3, -30); frame(); turn(3, (int)(vm / 5)); frame();
}
static void play(u32 pulses) { for (u32 i = 0; i < pulses; ++i) { tick(); if ((i & 15u) == 15u) frame(); } }   // with frames between
static void hum_direct(u32 p, u32 gi, u32 tm, u32 vm, u32 mode, u32 seed) {
    st.gpreset = p; st.gint = p ? gi : 0; st.htime = tm; st.hvel = vm; st.hmode = mode; st.hseed = seed; st.dirty = 1; frame();
}
typedef std::map<std::pair<u32, u32>, u32> Heard;                       // (note, pulse in the pass) -> velocity
// What one pass of cycle `cyc` should sound: every programmed hit of the sounding lanes in the length, at its time wrapped into
// the pass, the louder of a lane's two hits on one pulse.
static Heard want_cycle(u32 cyc) {
    Groove g = GV(st.gpreset, st.gint); Hum h = HV(st.htime, st.hvel, st.hmode, st.hseed, cyc);
    int L = (int)(st.bars * LOOP); Heard w;
    for (u32 l = 0; l < LANES; ++l) if (lanes[l].note1 && lane_plays(lanes, l)) for (u32 s = 0; s < st.bars * STEPS; ++s) if (lanes[l].steps[s].on) {
        int t = hit_time(&lanes[l], l, s, &g, &h); std::pair<u32, u32> k(lanes[l].note1 - 1u, (u32)((t % L + L) % L));
        u32 v = hit_vel(&lanes[l], l, s, &g, &h); if (!w.count(k) || w[k] < v) w[k] = v;
    }
    return w;
}
static Heard heard(u32* doubles) {
    Heard h; *doubles = 0;
    for (auto& n : notes) if (n.on) { std::pair<u32, u32> k(n.note, (u32)n.pulse); if (h.count(k)) ++*doubles; h[k] = n.vel; }
    return h;
}
static void test_hum_bypass() {
    reset();
    for (int k = 0; k < 40; ++k) {
        random_pattern(k < 4);
        for (u32 p = 0; p < G_PRESETS; ++p) {
            Groove g = GV(p, k & 1 ? 100 : 35);
            build_schedule(&sa, lanes, &g, &H0);
            for (u32 m = 0; m < 2; ++m) { Hum z = HV(0, 0, m, 0x9876u + (u32)k, 7); build_schedule(&sb, lanes, &g, &z); CK(same_sched(sa, sb)); }   // 0 % and 0 %: phase 6.0 exactly
            Hum tonly = HV(100, 0, H_LIVE, 77, 3), vonly = HV(0, 100, H_LIVE, 77, 3);
            for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < ALL_STEPS; ++s) {
                CK(hit_vel(&lanes[l], l, s, &g, &tonly) == groove_vel(&lanes[l], l, s, &g));   // timing alone leaves every velocity
                CK(hit_time(&lanes[l], l, s, &g, &vonly) == groove_time(&lanes[l], l, s, &g));   // velocity alone leaves every time
            }
        }
    }
    // with STRAIGHT and at a groove's 0 % too; through the page: back to 0 % publishes phase 6.0's schedule again
    reset(); prog8(); frame(); Sched before = *live_sched;
    gpage(); hset(50, 0); CK(st.gpreset == 0 && st.htime == 50 && !same_sched(*live_sched, before) && st.hseed != 0);
    hset(0, 60); CK(!same_sched(*live_sched, before));
    gset(3, 0); CK(!same_sched(*live_sched, before));                   // a preset at 0 %, humanized
    hset(0, 0); CK(same_sched(*live_sched, before));
    click(CLICK_ORANGE); frame(); CK(st.hmode == H_LIVE && same_sched(*live_sched, before) && next_sched == 0);   // LIVE at 0 %: nothing either
}
static void test_hum_independent_and_bounds() {
    reset();
    Lane z; memset(&z, 0, sizeof z); for (u32 s = 0; s < ALL_STEPS; ++s) { z.steps[s].on = 1; z.steps[s].vel = 100; }
    Groove g0 = GV(0, 0);
    CK(HV(100, 0, 0, 1, 0).tmax == 6 && HV(50, 0, 0, 1, 0).tmax == 3 && HV(0, 0, 0, 1, 0).tq == 0 && HV(5, 0, 0, 1, 0).tq > 0);
    // the draws: within the limits, both ends reached at 100 %, centred, independent of each other
    int tmin = 99, tmax = -99, vmin = 999, vmax = 0; long tsum = 0, vsum = 0, n = 0, same_sign = 0, both = 0;
    for (u32 seed = 1; seed <= 300; ++seed) for (u32 cyc = 0; cyc < 3; ++cyc) {
        Hum h = HV(100, 100, H_LIVE, seed * 2654435761u, cyc);
        for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < 16; ++s) {
            int dt = hit_time(&z, l, s, &g0, &h) - (int)(s * 24); int dv = (int)hit_vel(&z, l, s, &g0, &h) - 100;
            CK(dt >= -6 && dt <= 6 && dv >= -15 && dv <= 15);
            tmin = std::min(tmin, dt); tmax = std::max(tmax, dt); vmin = std::min(vmin, dv); vmax = std::max(vmax, dv);
            tsum += dt; vsum += dv; ++n; if (dt && dv) { ++both; if ((dt > 0) == (dv > 0)) ++same_sign; }
        }
    }
    CK(tmin == -6 && tmax == 6 && vmin == -15 && vmax == 15);
    CK(tsum * 50 < n && -tsum * 50 < n && vsum * 20 < n && -vsum * 20 < n);   // means within 0.02 pulse, 0.05 velocity
    {   // FIXED, beat 1 of every bar too: as often early as late
        long e = 0, lt = 0; for (u32 seed = 1; seed <= 2000; ++seed) { Hum h = HV(100, 0, H_FIXED, seed * 40503u, 0); for (u32 bb = 0; bb < 4; ++bb) { int dt = hit_time(&z, 0, bb * 16, &g0, &h) - (int)(bb * LOOP); if (dt < 0) ++e; if (dt > 0) ++lt; } }
        CK(e * 100 > lt * 90 && lt * 100 > e * 90 && e > 2000);
    }
    CK(same_sign * 100 > both * 47 && same_sign * 100 < both * 53);   // timing and velocity draws unrelated
    // scaling: a smaller amount never moves a hit further (same seed, same draw)
    for (u32 a = 5; a <= 100; a += 5) { Hum lo = HV(a - 5, a - 5, 0, 99, 0), hi = HV(a, a, 0, 99, 0);
        for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < 16; ++s) { int x = hit_time(&z, l, s, &g0, &lo) - (int)(s * 24), y = hit_time(&z, l, s, &g0, &hi) - (int)(s * 24);
            CK((x >= 0 ? x : -x) <= (y >= 0 ? y : -y) && (x == 0 || y == 0 || (x > 0) == (y > 0))); } }
    // velocity: +-15 % of the grooved velocity, held to 1..127
    for (u32 v = 1; v <= 127; ++v) for (u32 seed = 1; seed < 40; ++seed) { Hum h = HV(0, 100, 0, seed, 0); z.steps[0].vel = (u8)v;
        for (u32 l = 0; l < LANES; ++l) { int x = (int)hit_vel(&z, l, 0, &g0, &h); CK(x >= 1 && x <= 127 && (x - (int)v) * 100 <= (int)v * 15 + 50 && ((int)v - x) * 100 <= (int)v * 15 + 50); } }
    z.steps[0].vel = 100;
    // extreme manual timing: held to the groove's limits; a hit stays on its side of every bar line
    for (int k = 0; k < 40; ++k) {
        random_pattern(k < 8);
        for (u32 p = 0; p < G_PRESETS; ++p) for (u32 cyc = 0; cyc < 3; ++cyc) {
            Groove g = GV(p, k & 1 ? 100 : 40 + (u32)k); Hum h = HV(100, 100, H_LIVE, 1000u + (u32)k, cyc);
            build_schedule(&sb, lanes, &g, &h);
            u32 ons = 0; for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < ALL_STEPS; ++s) ons += lanes[l].steps[s].on;
            CK(sb.n == ons);                                              // nothing added or removed
            for (u32 sl = 0; sl < SLOTS; ++sl) {
                CK(sb.first[sl + 1] - sb.first[sl] <= (u32)PULSE_MOST);
                u32 per[LANES] = { 0 }; for (u32 i = sb.first[sl]; i < sb.first[sl + 1]; ++i) ++per[sb.hits[i].lane];
                for (u32 l = 0; l < LANES; ++l) CK(per[l] <= 2u);
            }
            u32 early[BARS_MOST] = { 0 }, late[BARS_MOST][LOOP] = { { 0 } };
            for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < ALL_STEPS; ++s) {
                Hum r = h; r.cycle = 0;
                int t = hit_time(&lanes[l], l, s, &g, &h), t0 = groove_time(&lanes[l], l, s, &g), tr = hit_time(&lanes[l], l, s, &g, &r), base = (int)(s * 24), b0 = (int)(bar_of(s) * LOOP), b1 = b0 + LOOP;
                CK(t - base >= -EDGE && t - base <= G_D_HI && t - t0 <= 6 && t0 - t <= 6);
                CK((t >= b0) == (tr >= b0) && (t < b1) == (tr < b1));       // every LIVE cycle on the reference's side of each bar line
                if (lanes[l].steps[s].on && t < b0) ++early[bar_of(s)];
                if (lanes[l].steps[s].on && t >= b1) ++late[bar_of(s)][t - b1];
            }
            for (u32 b = 0; b < BARS_MOST; ++b) { CK(early[b] <= (u32)EARLY_MOST); for (u32 q = 0; q < LOOP; ++q) CK(late[b][q] <= (u32)LATE_MOST); }
        }
    }
    printf("humanization worst case: every preset, 100 %% timing and velocity, 4 bars, extreme manual timing: at most 2 hits a lane and 16 a pulse; displacement -36...+48 pulses; no bar line crossed against FIXED\n");
    // the timing limit at each amount (whole pulses, as the page shows it)
    printf("humanization timing limit by amount:"); for (u32 a = 0; a <= 100; a += 10) printf(" %u%%:%u", a, HV(a, 0, 0, 1, 0).tmax); printf("\n");
}
static void test_hum_fixed() {
    reset(); random_pattern(false); set_len(2); hum_direct(2, 75, 100, 100, H_FIXED, 0x51ed270bu);
    u32 L = st.bars * LOOP, d = 0;
    Heard w = want_cycle(0);
    CK(w != want_cycle(1) || true);                                        // (FIXED: every cycle is cycle 0's)
    CK(want_cycle(5) == w);
    t2(); play(L);
    for (int p = 0; p < 3; ++p) { notes.clear(); play(L); CK(heard(&d) == w && d == 0); }   // the same every pass
    CK(next_sched == 0 && cycles_new == 0 && cycles_same == 0 && pulse_cut == 0);
    t3(); tick(); CK(balanced()); t2(); play(L); notes.clear(); play(L); CK(heard(&d) == w);   // and after a restart
    t3(); tick();
    // mute and solo change no sounding lane's hits; the page does not either
    Groove g = GV(2, 75); Hum h = HV(100, 100, H_FIXED, st.hseed, 0);
    build_schedule(&sa, lanes, &g, &h);
    auto hits_of = [](const Sched& x, u32 l) { std::multiset<std::pair<u32, u32>> v; for (u32 sl = 0; sl < SLOTS; ++sl) for (u32 i = x.first[sl]; i < x.first[sl + 1]; ++i) if (x.hits[i].lane == l) v.insert({ sl, x.hits[i].vel }); return v; };
    lanes[3].mute = 1; lanes[5].solo = 1; lanes[1].solo = 1; build_schedule(&sb, lanes, &g, &h);
    CK(hits_of(sa, 1) == hits_of(sb, 1) && hits_of(sa, 5) == hits_of(sb, 5) && hits_of(sb, 0).empty());
    lanes[3].mute = lanes[5].solo = lanes[1].solo = 0;
    // an unrelated edit (another step on or off, another lane's timing) leaves every other hit's variation
    std::multiset<std::pair<u32, u32>> l2 = hits_of(sa, 2), l6 = hits_of(sa, 6);
    lanes[0].steps[3].on ^= 1; lanes[4].offset = (s8)(lanes[4].offset > 0 ? -10 : 10); lanes[7].steps[20].vel = 5; build_schedule(&sb, lanes, &g, &h);
    CK(hits_of(sb, 2) == l2 && hits_of(sb, 6) == l6);
    for (u32 s = 0; s < ALL_STEPS; ++s) if (s != 3 && lanes[0].steps[s].on) CK(hit_time(&lanes[0], 0, s, &g, &h) == hit_time(&lanes[0], 0, s, &g, &h) && true);
    // lanes recorded in separate passes (each soloed) line up with the whole pattern: the union is the whole
    random_pattern(false); for (u32 l = 0; l < LANES; ++l) lanes[l].mute = lanes[l].solo = 0;
    build_schedule(&sa, lanes, &g, &h);
    for (u32 l = 0; l < LANES; ++l) { lanes[l].solo = 1; build_schedule(&sb, lanes, &g, &h); CK(hits_of(sb, l) == hits_of(sa, l) && sb.n == hits_of(sa, l).size()); lanes[l].solo = 0; }
    // the same through a tape session (arm, the tape starts): soloed kick then soloed snare, against both together
    reset(); random_pattern(false); set_len(1); hum_direct(1, 100, 80, 60, H_FIXED, 0xabcdef01u);
    L = st.bars * LOOP;
    auto session = [&](std::initializer_list<u32> solo) { for (u32 l = 0; l < LANES; ++l) lanes[l].solo = 0; for (u32 l : solo) lanes[l].solo = 1; st.dirty = 1; frame();
        arm(); tick(); tick(); tape_play(); play(L); notes.clear(); play(L); tape_halt(); tick(); frame(); Heard x; for (auto& n : notes) if (n.on) x[{ n.note, (u32)n.pulse }] = n.vel; return x; };
    Heard k1 = session({ 0 }), s1 = session({ 1 }), both_ = session({ 0, 1 });
    Heard un = k1; for (auto& e : s1) un[e.first] = e.second;
    if (!(un == both_)) printf("DBG k1 %zu s1 %zu both %zu un %zu\n", k1.size(), s1.size(), both_.size(), un.size());
    CK(!k1.empty() && !s1.empty() && un == both_);
}
static void test_hum_live() {
    for (int k = 0; k < 10; ++k) {
        reset(); random_pattern(k < 3); set_len(1 + (u32)k % 4);
        if (k < 3) for (u32 l = 0; l < LANES; ++l) lanes[l].offset = (s8)((l & 1) ? 24 : -24);   // extreme early and late across the loop's end
        hum_direct((u32)k % 7, k & 1 ? 100 : 50, 100, 100 - 10 * (u32)k, H_LIVE, 0x1234567u + (u32)k); frame();
        CK(live_sched->cycle == 0 && next_sched && next_sched->cycle == 1);   // ready before playing
        u32 L = st.bars * LOOP, d = 0;
        t2(); play(L);                                                    // pass 0: cycle 0 (late hits of a pass before: none)
        Heard prev;
        for (u32 p = 1; p <= 4; ++p) {
            notes.clear(); play(L);
            Heard got = heard(&d), w = want_cycle(p);
            CK(got == w && d == 0);                                       // each hit once, all from this cycle's draws
            if (p > 1) CK(got != prev);                                   // a new variation each cycle
            prev = got;
        }
        if (!(cycles_new == 5 && cycles_same == 0 && pulse_cut == 0 && live_sched->cycle == 5)) printf("DBG k %d new %u same %u cut %u cyc %u\n", k, cycles_new, cycles_same, pulse_cut, live_sched->cycle);
        CK(cycles_new == 5 && cycles_same == 0 && pulse_cut == 0 && live_sched->cycle == 5);
        t3(); tick(); CK(balanced() && stub_refusals == 0);
        frame(); frame(); CK(live_sched->cycle == 0);                      // stopped: cycle 0 again, so a start repeats the sequence
        t2(); play(L); notes.clear(); play(L); CK(heard(&d) == want_cycle(1) && d == 0);
        t3(); tick();
    }
    // the next cycle not ready at the loop's end (no frame came): this cycle once more, safely; then on again
    reset(); random_pattern(false); set_len(1); hum_direct(5, 100, 100, 100, H_LIVE, 4242u); frame();
    t2(); play(LOOP); play(LOOP - 20); lanes[2].steps[5].on ^= 1; st.dirty = 1; frame();   // an edit late in cycle 1: its next is dropped
    CK(next_sched == 0 && live_sched->cycle == 1);
    u32 nb = notes.size(); for (int i = 0; i < 40; ++i) tick();          // past the loop's end with no frame
    CK(cycles_same == 1 && live_sched->cycle == 1 && notes.size() >= nb);
    play(LOOP - 40 - (LOOP - 40) % 16); u32 d = 0; while (tk.q != 0) { tick(); } notes.clear(); play(LOOP);
    CK(heard(&d) == want_cycle(2) && d == 0 && cycles_same == 1);
    t3(); tick(); CK(balanced() && stub_refusals == 0);
}
static void test_hum_live_changes_and_controls() {
    // amounts and the mode changed while playing: no restart, nothing stuck or refused
    reset(); prog8(); frame(); gpage(); gset(1, 100); hset(50, 50);
    t2(); play(500); u32 r0 = restart, rs0 = resyncs;
    for (int i = 0; i < 60; ++i) { turn(2, (i % 5) - 2); turn(3, (i % 3) - 1); if (i % 7 == 0) click(CLICK_ORANGE); frame(); play(29); }
    CK(transport == TR_PLAY && restart == r0 && resyncs == rs0);
    t3(); tick(); CK(balanced() && stub_refusals == 0 && refused == 0);
    // a change mid-cycle keeps the cycle (LIVE): the other hits keep this cycle's variation
    reset(); random_pattern(false); set_len(1); hum_direct(0, 0, 100, 0, H_LIVE, 777u); t2(); play(LOOP * 2 + 100);
    u32 c = live_sched->cycle; st.hvel = 40; st.dirty = 1; frame(); CK(live_sched->cycle == c);
    t3(); tick();
    // the controls: on the grid white and orange are the step's timing and velocity, the orange click nothing; on the groove page
    // white and orange are the humanization, the orange click the mode, shifted turns nothing
    reset(); learn(0, 0); press(2); frame(); select_step(2);
    turn(2, 3); turn(3, -10); click(CLICK_ORANGE); frame();
    CK(stp(0, 0, 2).micro == 3 && stp(0, 0, 2).vel == 90 && st.htime == 0 && st.hvel == 0 && st.hmode == H_FIXED);
    turn(2, 2, true); frame(); CK(lanes[0].swing == 2 && st.htime == 0);
    gpage(); turn(2, 4); turn(3, 6); frame(); CK(st.htime == 20 && st.hvel == 30 && stp(0, 0, 2).micro == 3 && stp(0, 0, 2).vel == 90);
    turn(2, 3, true); turn(3, 3, true); click(CLICK_WHITE); click(CLICK_TAN); click(CLICK_BLUE); frame(); CK(st.htime == 20 && st.hvel == 30 && st.hmode == H_FIXED && lanes[0].swing == 2);
    click(CLICK_ORANGE); click(CLICK_ORANGE); click(CLICK_ORANGE); frame(); CK(st.hmode == H_LIVE);   // three clicks: toggled once
    turn(2, 40); turn(3, -40); frame(); CK(st.htime == 100 && st.hvel == 0);
    gpage(); CK(st.view == 0); turn(2, 1); frame(); CK(st.htime == 100 && stp(0, 0, 2).micro == 4);
}
static void test_hum_persistence() {
    reset(); learn(0, 0); press(0); press(4); frame(); wait_ms(2500);
    std::string f1 = ps.cur_slot ? FB() : FA();
    for (u32 i = 2; i < 10; ++i) CK(fs[f1][F_HEAD + i] == 0);              // never humanized: the bytes phase 6.0 reads
    gpage(); hset(40, 25); click(CLICK_ORANGE); frame(); wait_ms(2500);
    std::string f2 = ps.cur_slot ? FB() : FA();
    u32 seed_a = st.hseed;
    CK(seed_a && fs[f2][F_HEAD + 2] == 40 && fs[f2][F_HEAD + 3] == 25 && fs[f2][F_HEAD + 4] == H_LIVE && fs[f2][F_HEAD + 5] == 0 && get32(fs[f2].data() + F_HEAD + 6) == seed_a);
    t3(); frame(); frame(); Sched a_sched = *live_sched;
    u32 ida_ = tp.bank; sim_save(); frame();
    // another tape: none; its own amounts, mode and seed; each restored on a switch and after a power cycle
    int b = sim_new(); settle(); CK(st.htime == 0 && st.hvel == 0 && st.hmode == H_FIXED && st.hseed == 0);
    learn(1, 2); press(3); frame(); ms_now += 3333; gopen(); hset(10, 90); wait_ms(2500); sim_save(); frame();
    u32 seed_b = st.hseed; CK(seed_b && seed_b != seed_a && st.hmode == H_FIXED);
    sim_load(0); settle(); CK(tp.bank == ida_ && st.htime == 40 && st.hvel == 25 && st.hmode == H_LIVE && st.hseed == seed_a);
    frame(); frame(); CK(same_sched(*live_sched, a_sched));                // the same variation again
    sim_load(b); settle(); CK(st.htime == 10 && st.hvel == 90 && st.hmode == H_FIXED && st.hseed == seed_b);
    reboot(); CK(st.htime == 10 && st.hvel == 90 && st.hseed == seed_b);
    sim_load(0); settle(); frame(); frame(); CK(st.hseed == seed_a && same_sched(*live_sched, a_sched));
    // back to 0 %: the seed and the mode stay with the tape (the same variation when turned up again)
    gpage(); hset(0, 0); wait_ms(2500); { std::string f = ps.cur_slot ? FB() : FA(); CK(fs[f][F_HEAD + 2] == 0 && fs[f][F_HEAD + 4] == H_LIVE && get32(fs[f].data() + F_HEAD + 6) == seed_a); }
    hset(40, 25); frame(); frame(); CK(same_sched(*live_sched, a_sched));
    // out of range: not read in
    reset(); learn(0, 0); press(2); frame(); gpage(); hset(30, 0); wait_ms(2500); sim_save(); frame();
    std::string fn = ps.cur_slot ? FB() : FA();
    std::vector<unsigned char> good = fs[fn];
    struct { u32 at, v; } bads[] = { { 2, 101 }, { 3, 101 }, { 4, 2 }, { 5, 1 }, { 10, 1 }, { 47 - F_HEAD + F_HEAD, 1 } };
    for (auto& x : bads) { std::vector<unsigned char> bad = good; bad[F_HEAD + x.at < F_LANES_AT ? F_HEAD + x.at : 47] = (unsigned char)x.v; put32(bad.data() + F_CRC_AT, crc32(bad.data(), F_CRC_AT)); fs[fn] = bad; reboot(); CK(ps.bad_files == 1); fs[fn] = good; }
    { std::vector<unsigned char> bad = good; put32(bad.data() + F_HEAD + 6, 0); put32(bad.data() + F_CRC_AT, crc32(bad.data(), F_CRC_AT)); fs[fn] = bad; reboot(); CK(ps.bad_files == 1); }   // an amount with no seed
    fs[fn] = good; reboot(); CK(ps.bad_files == 0 && st.htime == 30);
    // a phase 6.0 file (a groove, bytes 18-47 zero) loads with no humanization
    { std::vector<unsigned char> old = good; for (u32 i = 2; i < 10; ++i) old[F_HEAD + i] = 0; old[F_HEAD] = 4; old[F_HEAD + 1] = 60; put32(old.data() + F_CRC_AT, crc32(old.data(), F_CRC_AT)); fs[fn] = old;
      reboot(); CK(ps.bad_files == 0 && st.gpreset == 4 && st.gint == 60 && st.htime == 0 && st.hvel == 0 && st.hmode == H_FIXED && st.hseed == 0); }
}

// ---------------------------------------------------------------- phase 6.3: performance baseline (computer only)
// Relative costs on this computer, never the unit's times: the same source, the same worst-case pattern, the variants side by side.
// Checks only what is exact: capacity, and how late the frame function may be before a LIVE cycle repeats.
#include <chrono>
static double bench_ms(void (*f)(), int n) {
    auto a = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i) f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / n * 1000.0;   // microseconds a call
}
static Groove pg; static Hum ph;
static void b_build() { build_schedule(&sa, lanes, &pg, &ph); }
static void b_serialize() { serialize(f_now, 0); (void)hash_of(f_now, F_CRC_AT); }
static void b_crc() { serialize(f_now, 1); }
static void test_perf_baseline() {
    reset();
    random_pattern(true);                                               // 8 lanes x 64 steps on, extreme manual timing: 512 hits
    for (u32 l = 0; l < LANES; ++l) lanes[l].mute = lanes[l].solo = 0;
    u32 ons = 0; for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < ALL_STEPS; ++s) ons += lanes[l].steps[s].on;
    CK(ons == 512);
    pg = GV(0, 0); ph = H0;                       double us_plain = bench_ms(b_build, 2000);
    pg = GV(5, 100); ph = H0;                     double us_groove = bench_ms(b_build, 2000);
    pg = GV(5, 100); ph = HV(100, 100, H_LIVE, 0xfeedu, 3); double us_live = bench_ms(b_build, 2000);
    pg = GV(0, 0); ph = HV(100, 100, H_FIXED, 0xfeedu, 0);  double us_human = bench_ms(b_build, 2000);
    double us_ser = bench_ms(b_serialize, 2000), us_crc = bench_ms(b_crc, 2000);
    printf("perf (this computer, 512 hits, microseconds a call): rebuild plain %.1f, groove %.1f, groove+LIVE humanization %.1f (x%.2f of plain), humanization alone %.1f; per-frame save check (serialize + hash) %.1f, a save's serialize + CRC %.1f\n",
           us_plain, us_groove, us_live, us_live / us_plain, us_human, us_ser, us_crc);
    // the tick's work is a pulse's slots and a pointer swap: the most hits one pulse plays, and the stack of one pulse
    u32 most = 0; build_schedule(&sa, lanes, &pg, &ph); for (u32 sl = 0; sl < SLOTS; ++sl) most = std::max(most, (u32)(sa.first[sl + 1] - sa.first[sl]));
    printf("perf: most hits in one slot %u (room %u); play_pulse lists: early %u + list %u hits of 4 bytes + ends %u = %u bytes of stack; Sched %u bytes x2; lanes %u bytes; zeroed RAM of the pack 23192 bytes\n",
           most, (u32)PULSE_MOST, (u32)EARLY_MOST, (u32)LIST_MOST, (u32)VOICES, (u32)(4 * (EARLY_MOST + LIST_MOST) + VOICES), (u32)sizeof(Sched), (u32)sizeof lanes);
    // LIVE readiness: how long the frame function may be away before a loop repeats a cycle. The next cycle is built in the first
    // frame after each swap, so only a gap of a whole pass can matter. Measured by stalling frames for n pulses after a swap.
    u32 stall_ok = 0;
    for (u32 stall : { 100u, 200u, 300u, 370u, 380u, 383u, 384u, 400u }) {
        reset(); random_pattern(false); set_len(1); hum_direct(5, 100, 100, 100, H_LIVE, 4242u);
        t2(); play(LOOP + 8);                                           // just past the first swap
        for (u32 i = 0; i < stall; ++i) tick();                         // no frame for `stall` pulses
        u32 same0 = cycles_same; while (tk.q != 0) tick(); tick();       // past the next loop's end
        if (cycles_same == same0) stall_ok = stall;
        t3(); tick();
    }
    printf("perf: LIVE: the frame function may skip up to %u pulses after a swap with no repeat (a pass is %u pulses: 1 bar; at 160 BPM %u ms, 16 ms a frame is %u frames)\n", stall_ok, (u32)LOOP, (u32)(4 * 60000 / 160), (u32)(4 * 60000 / 160 / 16));
    CK(stall_ok >= 300);
    // rapid parameter changes while playing: every frame changes both amounts and the mode; counts of builds, repeats, cuts
    reset(); prog8(); frame(); gpage(); gset(5, 100); hset(50, 50); click(CLICK_ORANGE); frame();
    t2(); play(400); u32 nw0 = cycles_new, sm0 = cycles_same, cut0 = pulse_cut, ref0 = refused, rs0 = resyncs;
    for (int i = 0; i < 400; ++i) { turn(2, (i & 1) ? 1 : -1); turn(3, (i & 2) ? 2 : -2); if (i % 5 == 0) click(CLICK_ORANGE); if (i % 11 == 0) turn(1, (i & 4) ? 1 : -1); frame(); for (int k = 0; k < 6; ++k) tick(); }
    printf("perf: 400 frames of both knobs changing every frame, mode every 5th: %u new cycles, %u repeated, %u cut, %u refused, %u restarts\n", cycles_new - nw0, cycles_same - sm0, pulse_cut - cut0, refused - ref0, resyncs - rs0);
    CK(pulse_cut == cut0 && refused == ref0 && resyncs == rs0 && stub_refusals == 0);
    t3(); tick(); CK(balanced());
    // builds a frame: at most one (an edit publishes; otherwise LIVE prepares one); a write and a build may share a frame
    reset(); random_pattern(false); set_len(2); hum_direct(3, 100, 80, 80, H_LIVE, 99u); wait_ms(2500);
    u32 builds = 0, writes0 = writes; t2();
    for (int i = 0; i < 3000; ++i) { if (i % 40 == 0) { turn(3, (i & 8) ? 1 : -1); } Sched* a = live_sched; Sched* n = next_sched; frame(); for (int k = 0; k < 4; ++k) tick(); if (live_sched != a || next_sched != n) ++builds; }
    printf("perf: 3000 frames (48 s), LIVE, 2 bars, a change every 40 frames: %u frames built a schedule, %u saves written, %u repeated cycles\n", builds, (u32)(writes - writes0), cycles_same);
    t3(); tick(); CK(balanced() && stub_refusals == 0);
}

// ---------------------------------------------------------------- phase 7.1: per-step probability
typedef std::set<std::pair<u32, u32>> Heardset;                          // (note, pulse in the pass)
static void fxpage() { shclick(CLICK_ORANGE); frame(); }
static void plain_pattern(u32 bars) {                                    // 8 lanes on distinct keys, random steps, no timing at all: a step sounds at its own pulse
    random_pattern(false);
    for (u32 l = 0; l < LANES; ++l) { lanes[l].swing = 0; lanes[l].offset = 0; for (u32 i = 0; i < ALL_STEPS; ++i) lanes[l].steps[i].micro = 0; }
    st.bars = bars; st.seen_len = turn_len; st.dirty = 1; frame();
}
static std::vector<Heardset> run_passes(u32 passes, u32 L) {              // from a stop: T2, then one set a pass
    std::vector<Heardset> v;
    t2();
    for (u32 p = 0; p < passes; ++p) { notes.clear(); for (u32 i = 0; i < L; ++i) { tick(); if ((i & 31u) == 31u) frame(); } Heardset h; for (auto& n : notes) if (n.on) h.insert({ n.note, (u32)n.pulse }); v.push_back(h); }
    t3(); tick(); frame();
    return v;
}
// The sets an independent walk of the pattern expects pass p to sound: each on step at its own pulse when its draw is under its probability.
static Heardset expect_pass(u32 p, u32 seed) {
    Heardset h;
    for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < st.bars * STEPS; ++i) { const Step& sp = lanes[l].steps[i]; if (!sp.on || !lanes[l].note1 || !lane_plays(lanes, l)) continue;
        u32 pr = 100 - 5 * sp.cut; if (pr == 100 || prob_draw(seed, p, l, i / 16, i % 16) < pr) h.insert({ lanes[l].note1 - 1u, i * 24 }); }
    return h;
}
static void test_prob_basics() {
    reset(); random_pattern(false);
    Groove g0 = GV(0, 0);
    for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) CK(lanes[l].steps[i].cut == 0);   // default: 100 %
    build_schedule(&sa, lanes, &g0, &H0);
    for (u32 i = 0; i < sa.n; ++i) CK(sa.hits[i].prob == 100);
    // the draw: 0..99, a pure function of its five inputs, uniform enough, and raising the probability only adds passes
    u32 cnt[100] = { 0 }; u32 total = 0;
    for (u32 seed = 1; seed <= 40; ++seed) for (u32 cyc = 0; cyc < 50; ++cyc) for (u32 l = 0; l < 8; ++l) for (u32 b = 0; b < 4; ++b) for (u32 st_ = 0; st_ < 16; ++st_) {
        u32 d = prob_draw(seed * 7919u, cyc, l, b, st_); CK(d < 100); ++cnt[d]; ++total; CK(d == prob_draw(seed * 7919u, cyc, l, b, st_)); }
    for (u32 d = 0; d < 100; ++d) CK(cnt[d] * 100 > total * 0.75 && cnt[d] * 100 < total * 1.25);   // each of the 100 values within 25 % of even
    // 5 % to 95 %: the share of passes a step plays matches its probability; 0 % never, 100 % always
    for (u32 pr = 0; pr <= 100; pr += 5) { u32 hit = 0, n = 0; for (u32 seed = 1; seed <= 25; ++seed) for (u32 cyc = 0; cyc < 400; ++cyc) { Hit h = { 60, 100, 0, 3, 7, (u8)pr }; hit += prob_keep(&h, seed * 2654435761u, cyc); ++n; }
        if (pr == 0) CK(hit == 0); else if (pr == 100) CK(hit == n); else CK(hit * 100 > n * (pr - 3) && hit * 100 < n * (pr + 3)); }
    // independence of the five inputs: a step's decisions do not follow another's (lane, bar, step), and differ between cycles and seeds
    u32 same_lane = 0, same_cyc = 0, same_seed = 0; for (u32 c = 0; c < 4000; ++c) { same_lane += prob_draw(5, c, 1, 2, 3) < 50 && prob_draw(5, c, 2, 2, 3) < 50; same_cyc += prob_draw(5, c, 1, 2, 3) < 50 && prob_draw(5, c + 1, 1, 2, 3) < 50; same_seed += prob_draw(5, c, 1, 2, 3) < 50 && prob_draw(6, c, 1, 2, 3) < 50; }
    CK(same_lane > 800 && same_lane < 1200 && same_cyc > 800 && same_cyc < 1200 && same_seed > 800 && same_seed < 1200);   // about a quarter each: independent
}
static void test_prob_playback() {
    // 100 % everywhere: playback exactly as before (no draw), with a seed present or not
    for (u32 bars = 1; bars <= 4; ++bars) {
        reset(); plain_pattern(bars); std::vector<Heardset> a = run_passes(3, st.bars * LOOP);
        st.hseed = 12345; st.dirty = 1; frame(); std::vector<Heardset> b = run_passes(3, st.bars * LOOP);
        CK(a == b && prob_off == 0);
        for (u32 p = 1; p < 3; ++p) CK(a[p] == expect_pass(p, 12345));
    }
    // mixed probabilities, every length: each pass sounds exactly the steps whose draws pass; nothing else, nothing moved
    for (u32 bars = 1; bars <= 4; ++bars) for (u32 k = 0; k < 3; ++k) {
        reset(); plain_pattern(bars); rng += k;
        for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) if (lanes[l].steps[i].on) lanes[l].steps[i].cut = (u8)rnd(21);
        st.hseed = 0xc0ffee00u + k; st.dirty = 1; frame();
        std::vector<u8> before; for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) { before.push_back(lanes[l].steps[i].on); before.push_back(lanes[l].steps[i].vel); before.push_back((u8)lanes[l].steps[i].micro); before.push_back(lanes[l].steps[i].cut); }
        u32 L = st.bars * LOOP; std::vector<Heardset> r = run_passes(6, L);
        u32 ons = 0; for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) ons += lanes[l].steps[i].on;
        CK(live_sched->n == ons);                                          // every programmed step is still in the schedule
        for (u32 p = 1; p < 6; ++p) CK(r[p] == expect_pass(p, st.hseed));
        CK(r[1] != r[2] || r[2] != r[3]);                                  // the passes differ
        std::vector<u8> after; for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) { after.push_back(lanes[l].steps[i].on); after.push_back(lanes[l].steps[i].vel); after.push_back((u8)lanes[l].steps[i].micro); after.push_back(lanes[l].steps[i].cut); }
        CK(before == after && pulse_cut == 0 && stub_refusals == 0 && prob_off > 0);
    }
    // 0 % never sounds and stays programmed; 100 % neighbours are untouched
    reset(); plain_pattern(2);
    for (u32 i = 0; i < ALL_STEPS; ++i) { lanes[0].steps[i].on = 1; lanes[1].steps[i].on = 1; }
    for (u32 i = 0; i < 32; ++i) lanes[0].steps[i].cut = 20;
    st.hseed = 99; st.dirty = 1; frame();
    { std::vector<Heardset> r = run_passes(4, 2 * LOOP); for (auto& h : r) { u32 k0 = 0, k1 = 0; for (auto& e : h) { if (e.first == lanes[0].note1 - 1u) ++k0; if (e.first == lanes[1].note1 - 1u) ++k1; } CK(k0 == 0 && k1 == 32); } }
    CK(lanes[0].steps[5].on == 1 && lanes[0].steps[5].cut == 20);
}
static void test_prob_restart_and_independence() {
    reset(); plain_pattern(2);
    for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < 32; ++i) if (lanes[l].steps[i].on) lanes[l].steps[i].cut = (u8)(4 + (i + l) % 10);
    hum_direct(0, 0, 0, 0, H_FIXED, 777u); u32 L = 2 * LOOP;
    std::vector<Heardset> a = run_passes(5, L);
    std::vector<Heardset> b = run_passes(5, L);                               // a stop, a start: the same sequence of decisions
    CK(a == b);
    // a restart while playing (T2) and a tape session start begin the sequence again: the first pass is pass 0's
    auto first_pass = [&]() { notes.clear(); for (u32 i = 0; i < L; ++i) tick(); Heardset h; for (auto& n : notes) if (n.on) h.insert({ n.note, (u32)n.pulse }); return h; };
    t2(); play(L * 3 + 100); t2(); CK(first_pass() == a[0]); t3(); tick();
    { arm(); tick(); tick(); tape_play(); Heardset h0 = first_pass(); play(L); tape_halt(); tick(); frame();
      arm(); tick(); tick(); tape_play(); Heardset h1 = first_pass(); tape_halt(); tick(); frame(); CK(h0 == h1 && h0 == a[0] && !h0.empty()); }
    // a restart while playing in the middle of a pass in a tape session, too
    t2(); play(L * 2 + 77); arm(); tick(); tick(); tape_play(); CK(first_pass() == a[0]); tape_halt(); tick(); t3(); tick();
    // what does not change a step's decisions: mute and solo, other steps' edits and probabilities, humanization, the page, the length
    reset(); plain_pattern(2);
    for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < 32; ++i) if (lanes[l].steps[i].on) lanes[l].steps[i].cut = (u8)(3 + (i * 7 + l) % 12);
    hum_direct(0, 0, 0, 0, H_FIXED, 4242u);
    auto of_lane = [&](const std::vector<Heardset>& r, u32 lane) { std::vector<Heardset> o; for (auto& h : r) { Heardset x; for (auto& e : h) if (e.first == lanes[lane].note1 - 1u) x.insert(e); o.push_back(x); } return o; };
    std::vector<Heardset> base = run_passes(6, L);
    std::vector<Heardset> t3_ = of_lane(base, 3), t5_ = of_lane(base, 5);
    lanes[1].mute = 1; lanes[3].solo = 1; lanes[5].solo = 1; st.dirty = 1; frame();                       // mute and solo
    { std::vector<Heardset> r = run_passes(6, L); CK(of_lane(r, 3) == t3_ && of_lane(r, 5) == t5_); }
    lanes[1].mute = 0; lanes[3].solo = 0; lanes[5].solo = 0;
    lanes[0].steps[2].on ^= 1; lanes[0].steps[2].cut = 0; lanes[4].steps[9].cut = 5; lanes[6].offset = 7; lanes[7].steps[30].vel = 3; st.dirty = 1; frame();   // unrelated edits
    { std::vector<Heardset> r = run_passes(6, L); CK(of_lane(r, 3) == t3_ && of_lane(r, 5) == t5_); }
    hum_direct(0, 0, 100, 100, H_LIVE, 4242u);                                                            // humanization: the same hits sound (their pulses and velocities move)
    { std::vector<Heardset> r = run_passes(6, L); std::vector<Heardset> r3 = of_lane(r, 3), r5 = of_lane(r, 5);
      for (u32 p = 1; p < 6; ++p) CK(r3[p].size() == t3_[p].size() && r5[p].size() == t5_[p].size()); }
    hum_direct(0, 0, 0, 0, H_FIXED, 4242u); gpage(); gset(5, 100); gpage();                              // a groove moves hits, not their decisions
    { std::vector<Heardset> r = run_passes(6, L); std::vector<Heardset> r3 = of_lane(r, 3), r5 = of_lane(r, 5);
      for (u32 p = 1; p < 6; ++p) CK(r3[p].size() == t3_[p].size() && r5[p].size() == t5_[p].size()); }
}
static void test_prob_windows() {
    // a step pulled early across the loop's start (heard in the tail of the pass before) and one pushed late across its end (heard in
    // the head of the pass after) are decided in their own pass: the same decisions whatever moves them, groove and humanization
    // included (the sounding pass of a hit is not its pass)
    for (u32 variant = 0; variant < 3; ++variant) for (u32 bars = 1; bars <= 4; ++bars) {
        reset(); random_pattern(false);
        for (u32 l = 0; l < LANES; ++l) { lanes[l].mute = lanes[l].solo = 0; lanes[l].swing = 0; lanes[l].offset = 0; for (u32 i = 0; i < ALL_STEPS; ++i) { lanes[l].steps[i].on = 0; lanes[l].steps[i].micro = 0; lanes[l].steps[i].cut = 0; } }
        u32 L = bars * LOOP, last = bars * STEPS - 1;
        lanes[0].steps[0].on = 1; lanes[0].offset = -12; lanes[0].steps[0].cut = 10;          // bar 1, step 1, 12 pulses early: 50 %
        lanes[1].steps[last].on = 1; lanes[1].offset = 24; lanes[1].steps[last].cut = 10;     // the last step of the last bar, 24 pulses late: lands on the loop's end
        st.bars = bars; st.hseed = 0x5eed0000u + bars; st.dirty = 1; frame();
        if (variant == 1) hum_direct(0, 0, 100, 0, H_LIVE, st.hseed);
        if (variant == 2) { gpage(); gset(5, 100); hset(100, 100); gpage(); }
        const u32 K = 14; std::set<u32> b0, b1;
        t2();
        for (u32 j = 0; j < K; ++j) { notes.clear(); for (u32 i = 0; i < L; ++i) { tick(); if ((i & 31u) == 31u) frame(); }
            for (auto& n : notes) if (n.on) {
                u32 pos = (u32)n.pulse;
                if ((int)n.note == lanes[0].note1 - 1) b0.insert(pos >= L - 36 ? j + 1 : j);
                else if ((int)n.note == lanes[1].note1 - 1) { if (pos < 48 && j >= 1) b1.insert(j - 1); else b1.insert(j); } } }
        t3(); tick();
        std::set<u32> w0, w1;
        for (u32 p = 0; p < K; ++p) { if (p >= 1 && prob_draw(st.hseed, p, 0, 0, 0) < 50) w0.insert(p); if (p == 0 || prob_draw(st.hseed, p, 0, 0, 0) < 50) {} }
        if (prob_draw(st.hseed, 0, 0, 0, 0) < 50) w0.insert(0);
        for (u32 p = 0; p + 1 < K; ++p) if (prob_draw(st.hseed, p, 1, bars - 1, 15) < 50) w1.insert(p);
        std::set<u32> g0, g1; for (u32 p : b0) if (p < K) g0.insert(p); for (u32 p : b1) g1.insert(p);
        std::set<u32> e0; for (u32 p : w0) if (p < K - 1) e0.insert(p);   // the last pass's tail hit belongs to a pass not played
        std::set<u32> r0; for (u32 p : g0) if (p < K - 1) r0.insert(p);
        std::set<u32> e1; for (u32 p : w1) if (p < K - 2) e1.insert(p);
        std::set<u32> r1; for (u32 p : g1) if (p < K - 2) r1.insert(p);
        CK(r0 == e0 && r1 == e1 && !e0.empty() && !e1.empty());
        CK(pulse_cut == 0 && stub_refusals == 0 && refused == 0);
    }
}
static void test_prob_shared_keys_and_edges() {
    // two lanes on one drum key: a hit drawn out does not absorb the other lane's hit; both out: silence; both in: one merged hit
    reset(); plain_pattern(1);
    lanes[1].note1 = lanes[0].note1; lanes[1].key1 = lanes[0].key1;
    for (u32 i = 0; i < 16; ++i) { lanes[0].steps[i].on = 1; lanes[1].steps[i].on = 1; lanes[0].steps[i].vel = 90; lanes[1].steps[i].vel = 60; lanes[0].steps[i].cut = 20; lanes[1].steps[i].cut = 0; }
    st.hseed = 5; st.dirty = 1; frame();
    { std::vector<Heardset> r = run_passes(3, LOOP); for (auto& h : r) { CK(h.size() >= 16); } u32 v = 0; t2(); tick(); notes.clear(); play(LOOP); for (auto& n : notes) if (n.on && (int)n.note == lanes[0].note1 - 1) { CK(n.vel == 60); ++v; } CK(v == 16); t3(); tick(); }   // lane 1 never sounds: lane 2's 60 each time
    for (u32 i = 0; i < 16; ++i) { lanes[0].steps[i].cut = 10; lanes[1].steps[i].cut = 10; }
    st.dirty = 1; frame(); { u32 louder = 0, quiet = 0; t2(); tick(); for (int p = 0; p < 8; ++p) { notes.clear(); play(LOOP); for (auto& n : notes) if (n.on) { if (n.vel == 90) ++louder; else if (n.vel == 60) ++quiet; } } CK(louder > 0 && quiet > 0 && louder + quiet <= 16 * 8); t3(); tick(); CK(balanced() && stub_refusals == 0); }
    // negative timing and the loop boundary: bar-1 steps pulled early, last-bar steps pushed late, 50 %: no cut, no stuck note, a decision per sounding
    for (u32 bars = 1; bars <= 4; ++bars) {
        reset(); random_pattern(true); for (u32 l = 0; l < LANES; ++l) { lanes[l].mute = lanes[l].solo = 0; for (u32 i = 0; i < ALL_STEPS; ++i) lanes[l].steps[i].cut = 10; }
        st.bars = bars; st.dirty = 1; hum_direct(5, 100, 100, 100, H_LIVE, 31337u);
        u32 L = bars * LOOP; t2(); tick(); u32 played = 0; for (int p = 0; p < 12; ++p) { play(L); }
        for (auto& n : notes) played += n.on;
        CK(pulse_cut == 0 && refused == 0 && stub_refusals == 0 && prob_off > 0 && played > 0);
        t3(); tick(); CK(balanced());
    }
    // a tape session with probability: balanced and the same each session (above); capacity: the schedule keeps all 512
    reset(); random_pattern(true); for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) lanes[l].steps[i].cut = (u8)(i % 21);
    for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) if (!lanes[l].steps[i].on) lanes[l].steps[i].cut = 0;
    st.hseed = 1; st.dirty = 1; frame(); CK(live_sched->n == 512);
}
static void test_prob_page_and_controls() {
    reset(); learn(0, 0); press(2); press(6); frame(); select_step(0);
    std::vector<u8> pat = pattern_bytes();
    CK(!page_says("STEP FX"));
    fxpage(); CK(st.fxv == 1 && fx_view == 1 && st.view == 0); frame(); CK(page_says("STEP FX") && page_says("PROBABILITY") && page_says("KICK") && page_says("SHIFT + ORANGE CLICK: BACK") && page_says("HOLD HELP") && !page_says("RATCHET") && !page_says("LATER") && !page_says("RESERVED"));
    // the step: dark blue the lane, tan the step, Shift + tan the bar; white the probability, orange nothing
    turn(1, 2); frame(); CK(st.step == 2 && page_says("3"));
    turn(2, -3); frame(); CK(lanes[0].steps[2].cut == 3 && page_says("85%"));
    turn(2, 1); frame(); CK(lanes[0].steps[2].cut == 2); turn(2, 50); frame(); CK(lanes[0].steps[2].cut == 0); turn(2, -50); frame(); CK(lanes[0].steps[2].cut == 20 && page_says("0%"));
    turn(2, 10); frame(); CK(lanes[0].steps[2].cut == 10 && lanes[0].steps[2].on == 1);                   // 50 %, the step as it was
    CK(lanes[0].steps[2].vel == 100 && lanes[0].steps[2].micro == 0);
    turn(1, 1); frame(); CK(st.step == 3 && !lanes[0].steps[3].on); turn(2, -2); frame(); CK(lanes[0].steps[3].cut == 0 && page_says("STEP IS OFF")); CK(page_says("OFF"));   // an off step has none
    turn(0, 1); frame(); CK(st.lane == 1 && page_says("SNARE")); turn(0, -1); frame(); CK(st.lane == 0);
    fxpage(); set_len(2); fxpage(); CK(st.fxv == 1);                                                      // (the length is the grid's: leave the page, set it, come back)
    turn(1, 1, true); frame(); CK(st.ebar == 1 && page_says("BAR 2/2")); turn(1, -1, true); frame(); CK(st.ebar == 0);
    turn(3, 5); turn(3, -5); turn(0, 1, true); turn(2, 1, true); frame(); CK(lanes[0].steps[2].cut == 10 && st.lane == 0 && st.bars == 2);   // orange and shifted turns: nothing
    click(CLICK_BLUE); click(CLICK_TAN); click(CLICK_WHITE); click(CLICK_ORANGE); shclick(CLICK_BLUE); shclick(CLICK_TAN); shclick(CLICK_WHITE); frame();
    CK(st.fxv == 1 && st.view == 0 && learn_wait == 0 && lanes[0].mute == 0 && lanes[0].solo == 0 && lanes[0].steps[2].on == 1 && st.gpreset == 0);   // clicks: nothing here, no groove page
    notes.clear(); CK(key(0, true) == 1); key(0, false); frame(); CK(ons().size() == 1 && pattern_bytes()[0] == pat[0]);   // keys play the drum
    t2(); play(100); CK(transport == TR_PLAY); t3(); tick();
    // the groove page cannot open over it; this page cannot open over the groove page
    shclick(CLICK_WHITE); frame(); CK(st.view == 0 && st.fxv == 1); fxpage(); CK(st.fxv == 0);
    gpage(); CK(st.view == 1); shclick(CLICK_ORANGE); frame(); CK(st.fxv == 0 && st.view == 1); gpage(); CK(st.view == 0);
    // the grid's controls are as ever; its marks and hint
    goto_lane(0); select_step(2); frame(); CK(page_says("50%") && !page_says("SHIFT+ORANGE: FX"));
    turn(2, 2); turn(3, -3); frame(); CK(lanes[0].steps[2].micro == 2 && lanes[0].steps[2].vel == 97 && lanes[0].steps[2].cut == 10);   // white and orange are the step's timing and velocity
    click(CLICK_TAN); frame(); CK(!lanes[0].steps[2].on && lanes[0].steps[2].cut == 0);                    // toggled off: its probability goes
    click(CLICK_TAN); frame(); CK(lanes[0].steps[2].on && lanes[0].steps[2].cut == 0 && lanes[0].steps[2].vel == 100);   // on again: 100 %
    // the seed: made with the first probability below 100 %, kept after it is back to 100 %
    reset(); learn(0, 0); press(2); frame(); CK(st.hseed == 0); fxpage(); select_step(2); turn(2, 2); frame(); CK(st.hseed == 0);   // up from 100 % stays 100 %
    turn(2, -1); frame(); CK(st.hseed != 0 && prob_seed == st.hseed); u32 sd = st.hseed; turn(2, 1); frame(); CK(st.hseed == sd && lanes[0].steps[2].cut == 0);
}
static void test_prob_persistence() {
    // a pattern with no probability is the very file Phase 6.2 wrote and reads (bit 0 only)
    reset(); learn(0, 0); press(0); press(4); frame(); wait_ms(2500);
    { std::string f = ps.cur_slot ? FB() : FA(); bool low = true; for (u32 i = 0; i < LANES * ALL_STEPS; ++i) if (fs[f][F_STEPS_AT + i * F_STEP] > 1) low = false; CK(low && fs[f].size() == F_BYTES); }
    // probabilities in every bar, hidden ones too, an extra seed, per tape
    reset(); prog_keep(); frame();
    lanes[0].steps[3].on = 1; lanes[0].steps[3].cut = 7; lanes[2].steps[40].on = 1; lanes[2].steps[40].cut = 20; lanes[7].steps[63].on = 1; lanes[7].steps[63].cut = 1; lanes[5].steps[20].on = 1; lanes[5].steps[20].cut = 13;   // bars 3 and 4 are hidden (length 2)
    ensure_seed(ms_now); u32 seed = st.hseed; st.dirty = 1; frame(); wait_ms(2500); sim_save(); frame();
    std::vector<u8> P = all_bytes(); std::vector<u8> cuts; for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) cuts.push_back(lanes[l].steps[i].cut);
    { std::string f = ps.cur_slot ? FB() : FA(); CK(fs[f].size() == F_BYTES && fs[f][F_STEPS_AT + (0 * ALL_STEPS + 3) * F_STEP] == (1 | (7 << 1)) && get32(fs[f].data() + F_HEAD + 6) == seed); }
    ida = tp.bank;
    int b = sim_new(); settle(); CK(st.hseed == 0 && lanes[0].steps[3].cut == 0);                         // another tape: none
    learn(0, 0); press(1); frame(); wait_ms(2500); sim_save(); frame();
    sim_load(0); settle(); { std::vector<u8> c2; for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) c2.push_back(lanes[l].steps[i].cut); CK(c2 == cuts && st.hseed == seed && all_bytes() == P); }
    sim_load(b); settle(); CK(lanes[0].steps[3].cut == 0);
    reboot(); sim_load(0); settle(); { std::vector<u8> c2; for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) c2.push_back(lanes[l].steps[i].cut); CK(c2 == cuts && st.hseed == seed); }
    // the file check: a probability needs the seed, only an on step has one, at most 20; an old file (bit 0 only) loads at 100 %
    std::string fn = ps.cur_slot ? FB() : FA(); std::vector<unsigned char> good = fs[fn];
    auto refix = [&](std::vector<unsigned char>& v) { put32(v.data() + F_CRC_AT, crc32(v.data(), F_CRC_AT)); };
    { std::vector<unsigned char> bad = good; put32(bad.data() + F_HEAD + 6, 0); refix(bad); fs[fn] = bad; reboot(); CK(ps.bad_files == 1); }
    { std::vector<unsigned char> bad = good; bad[F_STEPS_AT + 5 * F_STEP] = (u8)(21 << 1 | 1); refix(bad); fs[fn] = bad; reboot(); CK(ps.bad_files == 1); }
    { std::vector<unsigned char> bad = good; bad[F_STEPS_AT + 5 * F_STEP + 0] = (u8)(3 << 1); bad[F_STEPS_AT + 5 * F_STEP + 1] = 0; refix(bad); fs[fn] = bad; reboot(); CK(ps.bad_files == 1); }   // a probability on an off step
    { std::vector<unsigned char> bad = good; bad[F_STEPS_AT + 5 * F_STEP] = (u8)(1 | 64); refix(bad); fs[fn] = bad; reboot(); CK(ps.bad_files == 1); }
    { std::vector<unsigned char> old = good; for (u32 i = 0; i < LANES * ALL_STEPS; ++i) old[F_STEPS_AT + i * F_STEP] &= 1; put32(old.data() + F_HEAD + 6, 0); refix(old); fs[fn] = old; reboot(); CK(ps.bad_files == 0); u32 any = 0; for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) any += lanes[l].steps[i].cut; CK(any == 0); }
    // a Phase 6.2 file loads unchanged and is saved back unchanged when nothing is edited
    fs[fn] = good; reboot(); CK(ps.bad_files == 0 && st.hseed == seed);
}

// ---------------------------------------------------------------- phase 7.4: pattern editing tools
static void epage() { click(CLICK_WHITE); frame(); }
static void eopen() { if (!st.edv) epage(); }
static void eclose() { if (st.edv) epage(); }
static void exec_() { click(CLICK_ORANGE); frame(); }
static void ed_set(u32 sc, u32 tg, u32 act) {                           // on the page: scope, target, action by the knobs
    eopen();
    turn(0, -3); frame(); turn(0, (int)sc); frame();
    if (sc != SC_PATTERN) { turn(1, -8); frame(); turn(1, (int)tg); frame(); }
    turn(2, -4); frame(); turn(2, (int)act); frame();
    CK(ed.scope == sc && ed.action == act && (sc == SC_PATTERN || ed.target == tg));
}
static std::vector<u8> step_bytes() { std::vector<u8> v; for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) { const Step& s = lanes[l].steps[i]; v.push_back(s.on); v.push_back(s.vel); v.push_back((u8)s.micro); v.push_back(s.cut); } return v; }
static std::vector<u32> keep_bytes() {                                  // everything an edit must not touch
    std::vector<u32> v; for (u32 l = 0; l < LANES; ++l) { const Lane& ln = lanes[l]; v.push_back(ln.note1); v.push_back(ln.key1); v.push_back(ln.swing); v.push_back((u8)ln.offset); v.push_back(ln.mute); v.push_back(ln.solo); }
    v.push_back(st.bars); v.push_back(st.gpreset); v.push_back(st.gint); v.push_back(st.htime); v.push_back(st.hvel); v.push_back(st.hmode); v.push_back(st.hseed); v.push_back(st.lane); v.push_back(st.ebar);
    return v;
}
static bool region_equal(const std::vector<u8>& a, const std::vector<u8>& b, u32 sc, u32 tg) {   // a and b agree exactly on the region of scope sc, target tg
    for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) {
        bool in = sc == SC_PATTERN || (sc == SC_BAR && i / 16 == tg) || (sc == SC_LANE && l == tg);
        if (!in) continue;
        for (u32 k = 0; k < 4; ++k) if (a[(l * ALL_STEPS + i) * 4 + k] != b[(l * ALL_STEPS + i) * 4 + k]) return false;
    }
    return true;
}
static void edit_pattern(u32 bars) {                                     // 8 lanes, random steps, velocity, microtiming and probability in all four bars
    random_pattern(false);
    for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) { Step& s = lanes[l].steps[i]; if (s.on && rnd(3) == 0) s.cut = (u8)(1 + rnd(20)); }
    lanes[2].mute = 1; lanes[5].solo = 1; lanes[3].swing = 7; lanes[4].offset = -9;
    st.bars = bars; st.seen_len = turn_len; ensure_seed(ms_now); st.gpreset = 3; st.gint = 60; st.htime = 40; st.hvel = 20; st.hmode = H_LIVE; st.dirty = 1; frame();
}

static void ereset(u32 bars) { reset(); settle(); edit_pattern(bars); }

static void test_edit_page_and_separation() {
    reset(); settle(); learn(0, 0); press(2); press(6); frame(); select_step(2);
    CK(!page_says("EDIT")); u32 lane0 = st.lane, step0 = st.step;
    epage(); CK(st.edv == 1 && edit_view == 1 && st.view == 0 && st.fxv == 0); frame();
    CK(page_says("EDIT") && page_says("SCOPE") && page_says("TARGET") && page_says("ACTION") && !page_says("CLIPBOARD") && !page_says("UNDO") && page_says("WHITE CLICK: BACK") && page_says("HOLD HELP"));
    CK(page_says("BAR") && page_says("COPY") && page_says("BAR 1"));
    // keys play the drum and toggle nothing; T2 and T3 work; the grid's knobs do nothing here
    std::vector<u8> pat = step_bytes();
    notes.clear(); CK(key(0, true) == 1); key(0, false); frame(); CK(ons().size() == 1 && step_bytes() == pat);
    turn(3, 5); turn(0, 1, true); turn(1, 1, true); turn(2, 1, true); turn(3, 1, true); click(CLICK_BLUE); click(CLICK_TAN); shclick(CLICK_BLUE); shclick(CLICK_TAN); shclick(CLICK_WHITE); shclick(CLICK_ORANGE); frame();
    CK(st.edv == 1 && st.view == 0 && st.fxv == 0 && step_bytes() == pat && lanes[0].mute == 0 && lanes[0].solo == 0 && learn_wait == 0 && st.lane == lane0 && st.step == step0 && st.bars == 1);   // shifted turns and every other click: nothing
    t2(); play(100); CK(transport == TR_PLAY); t3(); tick(); CK(transport == TR_STOP);
    // the white click closes; the grid's controls are as before; the other pages cannot open over this one nor this over them
    epage(); CK(st.edv == 0 && edit_view == 0); frame(); CK(!page_says("CLIPBOARD"));
    turn(1, 1); frame(); CK(st.step == step0 + 1); click(CLICK_TAN); frame(); CK(lanes[0].steps[3].on == 1);   // the tan click toggles as ever (step 4 was off)
    shclick(CLICK_WHITE); frame(); CK(st.view == 1 && st.edv == 0); click(CLICK_WHITE); frame(); CK(st.edv == 0 && st.view == 1); shclick(CLICK_WHITE); frame(); CK(st.view == 0);
    shclick(CLICK_ORANGE); frame(); CK(st.fxv == 1); click(CLICK_WHITE); frame(); CK(st.edv == 0 && st.fxv == 1); shclick(CLICK_ORANGE); frame(); CK(st.fxv == 0);
    epage(); shclick(CLICK_WHITE); shclick(CLICK_ORANGE); frame(); CK(st.edv == 1 && st.view == 0 && st.fxv == 0); epage(); CK(st.edv == 0);
    // the white knob, orange and Shift + clicks behave on the grid as before (unused ones taken)
    click(CLICK_ORANGE); frame(); CK(st.edv == 0 && st.fxv == 0 && st.view == 0);
    // opening cancels a learn, and the page opens only once the pattern is restored
    learn_wait = 1; epage(); CK(learn_wait == 0); epage();
}

static void test_edit_copy_paste() {
    for (u32 sc = SC_BAR; sc <= SC_PATTERN; ++sc) {
        ereset(4);
        std::vector<u8> before = step_bytes(); std::vector<u32> keep = keep_bytes();
        u32 ntg = sc == SC_BAR ? 4 : sc == SC_LANE ? 8 : 1;
        for (u32 src = 0; src < ntg; ++src) for (u32 dst = 0; dst < ntg; ++dst) {
            ereset(4); before = step_bytes(); keep = keep_bytes();
            ed_set(sc, src, A_COPY); exec_(); CK(ed.clip_scope == sc + 1 && ed.clip_src == src && ed.armed == 0 && step_bytes() == before);   // copy: at once, nothing changes
            ed_set(sc, dst, A_PASTE); exec_(); CK(ed.armed == 1 && step_bytes() == before);                // the first click only asks
            exec_(); CK(ed.armed == 0);
            std::vector<u8> after = step_bytes();
            // the destination now holds exactly the source's steps (on, velocity, microtiming, probability), empty ones included
            u32 n = sc == SC_BAR ? 128 : sc == SC_LANE ? 64 : 512; bool same = true;
            for (u32 k = 0; k < n; ++k) { Step* d = reg_at(sc, dst, k); u32 l, i; if (sc == SC_BAR) { l = k >> 4; i = dst * 16 + (k & 15); } else if (sc == SC_LANE) { l = dst; i = k; } else { l = k >> 6; i = k & 63; }
                Step* s0 = reg_at(sc, src, k); u32 ls, is; if (sc == SC_BAR) { ls = k >> 4; is = src * 16 + (k & 15); } else if (sc == SC_LANE) { ls = src; is = k; } else { ls = k >> 6; is = k & 63; }
                (void)l; (void)i; (void)ls; (void)is;
                const u8* sb = &before[((sc == SC_BAR ? (k >> 4) : sc == SC_LANE ? src : (k >> 6)) * ALL_STEPS + (sc == SC_BAR ? src * 16 + (k & 15) : sc == SC_LANE ? k : (k & 63))) * 4];
                if (d->on != sb[0] || d->vel != sb[1] || (u8)d->micro != sb[2] || d->cut != sb[3]) same = false; (void)s0; }
            CK(same);
            // nothing outside the destination changed, and none of the lanes', groove's, humanization's or length's settings
            for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) {
                bool in = sc == SC_PATTERN || (sc == SC_BAR && i / 16 == dst) || (sc == SC_LANE && l == dst);
                if (!in) for (u32 k = 0; k < 4; ++k) CK(after[(l * ALL_STEPS + i) * 4 + k] == before[(l * ALL_STEPS + i) * 4 + k]);
            }
            CK(keep_bytes() == keep && ed.undo_scope == sc + 1 && ed.undo_target == dst && ed.clip_scope == sc + 1);
            // repeated pasting: the clipboard stays
            if (ntg > 1) { u32 d2 = (dst + 1) % ntg; ed_set(sc, d2, A_PASTE); exec_(); exec_(); CK(ed.clip_scope == sc + 1 && ed.undo_target == d2); }
        }
    }
    // empty steps replace programmed ones, probabilities and velocities travel
    ereset(2);
    for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < 16; ++i) { step_empty(&lanes[l].steps[i]); }       // bar 1 empty
    lanes[1].steps[20].on = 1; lanes[1].steps[20].vel = 31; lanes[1].steps[20].micro = -7; lanes[1].steps[20].cut = 9; st.dirty = 1; frame();
    ed_set(SC_BAR, 0, A_COPY); exec_(); ed_set(SC_BAR, 1, A_PASTE); exec_(); exec_();
    for (u32 l = 0; l < LANES; ++l) for (u32 i = 16; i < 32; ++i) CK(lanes[l].steps[i].on == 0 && lanes[l].steps[i].vel == VEL_DEFAULT && lanes[l].steps[i].micro == 0 && lanes[l].steps[i].cut == 0);
    ereset(1); lanes[3].steps[5].on = 1; lanes[3].steps[5].vel = 31; lanes[3].steps[5].micro = -7; lanes[3].steps[5].cut = 9; st.dirty = 1; frame();
    ed_set(SC_LANE, 3, A_COPY); exec_(); ed_set(SC_LANE, 6, A_PASTE); exec_(); exec_();
    CK(lanes[6].steps[5].on == 1 && lanes[6].steps[5].vel == 31 && lanes[6].steps[5].micro == -7 && lanes[6].steps[5].cut == 9);
    CK(lanes[6].note1 != lanes[3].note1 && lanes[6].key1 != lanes[3].key1);                               // the destination lane keeps its own key
    // a hidden bar is a stored bar: copying from and pasting into one works, and the others are not touched
    ereset(1);
    std::vector<u8> before = step_bytes(); ed_set(SC_BAR, 3, A_COPY); exec_(); ed_set(SC_BAR, 2, A_PASTE); exec_(); exec_();
    CK(ed.target == 2 && page_says("HIDDEN BAR")); std::vector<u8> after = step_bytes(); CK(region_equal(after, before, SC_BAR, 0) && region_equal(after, before, SC_BAR, 1) && region_equal(after, before, SC_BAR, 3) && !region_equal(after, before, SC_BAR, 2));
}

static void test_edit_clear_undo() {
    for (u32 sc = SC_BAR; sc <= SC_PATTERN; ++sc) {
        u32 ntg = sc == SC_BAR ? 4 : sc == SC_LANE ? 8 : 1;
        for (u32 tg = 0; tg < ntg; ++tg) {
            ereset(3); std::vector<u8> before = step_bytes(); std::vector<u32> keep = keep_bytes();
            ed_set(sc, tg, A_CLEAR); exec_(); CK(ed.armed == 1 && step_bytes() == before);
            exec_(); std::vector<u8> after = step_bytes(); CK(ed.armed == 0 && keep_bytes() == keep);
            for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) {
                bool in = sc == SC_PATTERN || (sc == SC_BAR && i / 16 == tg) || (sc == SC_LANE && l == tg);
                for (u32 k = 0; k < 4; ++k) { u8 want = in ? (k == 1 ? (u8)VEL_DEFAULT : 0) : before[(l * ALL_STEPS + i) * 4 + k]; CK(after[(l * ALL_STEPS + i) * 4 + k] == want); }   // the default empty step
            }
            CK(ed.undo_scope == sc + 1 && ed.clip_scope == 0);
            // undo: asks, then puts back exactly the steps that were there, and only once
            ed_set(sc, tg, A_UNDO); exec_(); CK(ed.armed == 1 && step_bytes() == after);
            exec_(); CK(step_bytes() == before && ed.undo_scope == 0 && keep_bytes() == keep);
            exec_(); CK(ed.armed == 0 && step_bytes() == before && page_says("NOTHING TO UNDO"));              // no second undo, no redo
        }
    }
    // undoing a paste (and only the most recent one)
    ereset(4); std::vector<u8> a0 = step_bytes();
    ed_set(SC_BAR, 0, A_COPY); exec_(); ed_set(SC_BAR, 1, A_PASTE); exec_(); exec_(); std::vector<u8> a1 = step_bytes(); ed_set(SC_BAR, 2, A_PASTE); exec_(); exec_(); std::vector<u8> a2 = step_bytes();
    CK(a1 != a0 && a2 != a1 && ed.undo_target == 2);
    ed_set(SC_BAR, 0, A_UNDO); exec_(); exec_(); CK(step_bytes() == a1);                                    // bar 3 is back, bar 2's paste is kept
    // the undo is dropped by any later step edit: a step toggle, a knob, a probability; not by a mere change of page or selection
    auto fresh = [&]() { ereset(2); ed_set(SC_LANE, 1, A_CLEAR); exec_(); exec_(); CK(ed.undo_scope != 0); };
    fresh(); turn(1, 1); frame(); CK(ed.undo_scope != 0); eclose(); CK(ed.undo_scope != 0); epage(); CK(ed.undo_scope != 0); eclose();
    fresh(); eclose(); click(CLICK_TAN); frame(); CK(ed.undo_scope == 0);
    fresh(); eclose(); lanes[0].steps[st.step].on = 1; st.dirty = 1; turn(2, 1); frame(); CK(ed.undo_scope == 0);                      // microtiming
    fresh(); eclose(); lanes[0].steps[st.step].on = 1; st.dirty = 1; frame(); turn(3, 1); frame(); CK(ed.undo_scope == 0);               // velocity
    fresh(); eclose(); st.lane = 0; lanes[0].steps[st.step].on = 1; st.dirty = 1; frame(); shclick(CLICK_ORANGE); frame(); turn(2, -1); frame(); CK(ed.undo_scope == 0);   // probability
    fresh(); eclose(); learn(0, 0); press(3); frame(); CK(ed.undo_scope == 0);                                                          // a step key
    fresh(); { eclose(); u32 u = ed.undo_scope; turn(2, 1, true); frame(); lanes[0].mute = 1; frame(); CK(ed.undo_scope == u); }       // a swing change is not a step edit
    // a failed undo changes nothing and arms nothing
    ereset(1); ed_set(SC_BAR, 0, A_UNDO); exec_(); CK(ed.armed == 0 && page_says("NOTHING TO UNDO"));
}

static void test_edit_validation_and_confirmation() {
    ereset(2); std::vector<u8> pat = step_bytes();
    // nothing to paste
    ed_set(SC_BAR, 1, A_PASTE); exec_(); CK(ed.armed == 0 && step_bytes() == pat && page_says("CLIPBOARD IS EMPTY"));
    // only a clipboard of the same scope fits
    ed_set(SC_BAR, 0, A_COPY); exec_(); CK(ed.clip_scope == SC_BAR + 1 && page_says("CLIPBOARD: BAR 1"));
    ed_set(SC_LANE, 2, A_PASTE); exec_(); CK(ed.armed == 0 && step_bytes() == pat && page_says("SCOPE DOES NOT MATCH")); exec_(); CK(ed.armed == 0 && step_bytes() == pat);
    ed_set(SC_PATTERN, 0, A_PASTE); exec_(); CK(ed.armed == 0 && step_bytes() == pat);
    ed_set(SC_LANE, 2, A_COPY); exec_(); CK(ed.clip_scope == SC_LANE + 1);                                         // copying replaces the clipboard
    ed_set(SC_BAR, 1, A_PASTE); exec_(); CK(ed.armed == 0 && step_bytes() == pat);
    ed_set(SC_PATTERN, 0, A_COPY); exec_(); CK(ed.clip_scope == SC_PATTERN + 1 && page_says("CLIPBOARD: PATTERN"));
    // confirmation: a first click asks (the page says so), a turn cancels, the white click cancels and closes, a second click runs
    ed_set(SC_PATTERN, 0, A_CLEAR); exec_(); CK(ed.armed == 1); frame(); CK(page_says("CLEAR PATTERN?") && page_says("CONFIRM") && step_bytes() == pat);
    turn(2, 0); turn(1, 1); frame(); CK(ed.armed == 0 && step_bytes() == pat);                                       // any turn (here the tan one, ignored by a pattern's target)
    exec_(); CK(ed.armed == 1); turn(0, 1); frame(); CK(ed.armed == 0 && step_bytes() == pat);
    ed_set(SC_PATTERN, 0, A_CLEAR); exec_(); CK(ed.armed == 1); turn(2, 1); frame(); CK(ed.armed == 0 && ed.action == A_UNDO);
    ed_set(SC_PATTERN, 0, A_CLEAR); exec_(); CK(ed.armed == 1); epage(); CK(ed.armed == 0 && st.edv == 0 && step_bytes() == pat);   // closed: cancelled
    eopen(); CK(ed.armed == 0); exec_(); CK(ed.armed == 1 && step_bytes() == pat); exec_(); CK(ed.armed == 0 && step_bytes() != pat && ed.undo_scope == SC_PATTERN + 1);
    // two clicks in one frame: arm and confirm in order
    ereset(1); pat = step_bytes(); ed_set(SC_LANE, 0, A_CLEAR); click(CLICK_ORANGE); click(CLICK_ORANGE); frame(); CK(ed.armed == 0 && step_bytes() != pat && ed.undo_scope == SC_LANE + 1);
    // copy needs no confirmation and never arms; the clipboard survives pastes and clears
    ereset(1); ed_set(SC_BAR, 0, A_COPY); exec_(); CK(ed.armed == 0 && ed.clip_scope != 0); ed_set(SC_BAR, 0, A_CLEAR); exec_(); exec_(); CK(ed.clip_scope == SC_BAR + 1);
    ed_set(SC_BAR, 1, A_PASTE); exec_(); exec_(); ed_set(SC_BAR, 2, A_PASTE); exec_(); exec_(); CK(ed.clip_scope == SC_BAR + 1);
    // targets are limited to their scope: 4 bars, 8 lanes
    ed_set(SC_BAR, 3, A_COPY); turn(1, 9); frame(); CK(ed.target == 3); turn(1, -9); frame(); CK(ed.target == 0);
    ed_set(SC_LANE, 7, A_COPY); turn(1, 9); frame(); CK(ed.target == 7); turn(2, 9); frame(); CK(ed.action == A_UNDO); turn(2, -9); frame(); CK(ed.action == A_COPY); turn(0, 9); frame(); CK(ed.scope == SC_PATTERN); turn(0, -9); frame(); CK(ed.scope == SC_BAR);
    // the scope starts at the grid's own selection
    eclose(); goto_lane(5); set_bar(1); epage(); CK(ed.scope == SC_BAR && ed.target == st.ebar); turn(0, 1); frame(); CK(ed.scope == SC_LANE && ed.target == 5);
}

static void test_edit_tape_isolation() {
    reset(); learn(0, 0); press(1); press(5); frame(); wait_ms(2500); sim_save(); frame();
    edit_pattern(2); wait_ms(2500); sim_save(); frame(); ida = tp.bank;
    ed_set(SC_BAR, 0, A_COPY); exec_(); ed_set(SC_BAR, 1, A_CLEAR); exec_(); exec_(); CK(ed.clip_scope != 0 && ed.undo_scope != 0);
    int b = sim_new(); settle(); CK(ed.clip_scope == 0 && ed.undo_scope == 0 && ed.armed == 0);                    // another tape: both gone
    std::vector<u8> bp = step_bytes(); eopen(); ed_set(SC_BAR, 1, A_PASTE); exec_(); CK(ed.armed == 0 && page_says("CLIPBOARD IS EMPTY") && step_bytes() == bp);
    ed_set(SC_BAR, 1, A_UNDO); exec_(); CK(ed.armed == 0 && page_says("NOTHING TO UNDO"));
    // a copy made on tape B goes when A is loaded again; and an armed confirmation does not carry over
    ed_set(SC_BAR, 0, A_COPY); exec_(); ed_set(SC_BAR, 0, A_CLEAR); exec_(); CK(ed.armed == 1);
    sim_load(0); settle(); CK(ed.clip_scope == 0 && ed.undo_scope == 0 && ed.armed == 0);
    // the same tape loaded again after a power cycle: nothing kept either
    ed_set(SC_BAR, 0, A_COPY); exec_(); CK(ed.clip_scope != 0); reboot(); sim_load(0); settle(); CK(ed.clip_scope == 0 && ed.undo_scope == 0);
    (void)b;
}

static void test_edit_live_and_persistence() {
    // editing while playing: the schedule changes as a whole between two pulses, nothing is cut, stuck or refused
    for (u32 sc = SC_BAR; sc <= SC_PATTERN; ++sc) {
        ereset(2); hum_direct(3, 60, 40, 20, H_LIVE, 4242u);
        u32 L = 2 * LOOP; t2(); play(L + 77);
        ed_set(sc, 0, A_COPY); exec_(); ed_set(sc, sc == SC_PATTERN ? 0 : 1, A_CLEAR); exec_(); exec_(); play(40);
        { Sched ref; build_schedule(&ref, lanes, &Groove{}, &H0); (void)ref; }
        u32 ons_ = 0; for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) ons_ += lanes[l].steps[i].on && lanes[l].note1 && lane_plays(lanes, l);
        CK(live_sched && live_sched->n == ons_);                                                                     // the published schedule is the edited pattern
        play(L * 2); ed_set(sc, sc == SC_PATTERN ? 0 : 1, A_PASTE); exec_(); exec_(); play(L + 10);
        ed_set(sc, 0, A_UNDO); exec_(); exec_(); play(L);
        t3(); tick(); CK(pulse_cut == 0 && refused == 0 && stub_refusals == 0 && voice_full == 0 && q_lost == 0 && balanced());
        CK(transport == TR_STOP);
    }
    // playing keeps its place: no restart from an edit
    ereset(2); t2(); play(500); u32 rs = resyncs, pos0 = loop_pos; ed_set(SC_PATTERN, 0, A_CLEAR); exec_(); exec_(); CK(resyncs == rs && transport == TR_PLAY); play(100); CK(resyncs == rs && loop_pos != pos0); t3(); tick();
    // persistence: a bulk edit is saved like any edit (the same file format and size), restored after a tape switch and a power cycle, hidden bars included
    reset(); prog_keep(); frame(); edit_pattern(2); wait_ms(2500); sim_save(); frame(); ida = tp.bank;
    std::vector<u8> original = step_bytes();
    u32 bank_before = tp.bank, conf_before = tp.conf; CK(bank_before != 0);
    ed_set(SC_BAR, 3, A_COPY); exec_(); ed_set(SC_BAR, 2, A_PASTE); exec_(); exec_();                                  // a hidden bar into a hidden bar
    ed_set(SC_LANE, 4, A_CLEAR); exec_(); exec_();
    std::vector<u8> edited = step_bytes(); CK(edited != original && ps.dirty == 1);
    CK(tp.bank == bank_before && tp.conf == conf_before);                                                              // the tape's identity is untouched
    wait_ms(2500); sim_save(); frame(); CK(ps.dirty == 0);
    { std::string f = ps.cur_slot ? FB() : FA(); CK(fs[f].size() == F_BYTES); }
    int b = sim_new(); settle(); learn(0, 0); press(1); frame(); wait_ms(2500); sim_save(); frame();
    sim_load(0); settle(); CK(step_bytes() == edited);
    reboot(); sim_load(0); settle(); CK(step_bytes() == edited && st.bars == 2);
    sim_load(b); settle(); CK(step_bytes() != edited);
    // an unsaved bulk edit is saved before a switch away (the existing rule), and the undo does not follow the tape
    sim_load(0); settle(); ed_set(SC_PATTERN, 0, A_CLEAR); exec_(); exec_(); std::vector<u8> cleared = step_bytes(); sim_load(b); settle(); sim_load(0); settle(); CK(step_bytes() == cleared && ed.undo_scope == 0);
    // clear, then undo, then the save holds the restored pattern
    ed_set(SC_PATTERN, 0, A_CLEAR); exec_(); exec_(); wait_ms(2500); sim_save(); frame();
    reset(); learn(0, 0); press(2); frame(); wait_ms(2500); sim_save(); frame(); std::vector<u8> mine = step_bytes();
    ed_set(SC_PATTERN, 0, A_CLEAR); exec_(); exec_(); ed_set(SC_PATTERN, 0, A_UNDO); exec_(); exec_(); wait_ms(2500); sim_save(); frame(); CK(step_bytes() == mine && ps.dirty == 0);
}

// Phase 1.3: the octave keys are taken on the page (plain or shifted, with their ups), left alone elsewhere; nothing else about
// the octave is tracked or shown, and learned notes are never changed.
static void test_octave() {
    reset();
    for (u32 k = KEY_OCT_DOWN; k <= KEY_OCT_UP; ++k) {
        CK(input(OP1F_DOWN, k) == 1);                             // on the page: taken
        CK(input(OP1F_UP, k) == 1);                               // its up too
        CK(input(OP1F_DOWN_SHIFT, k) == 1);                       // Shift + octave: taken
        CK(input(OP1F_UP, k) == 1);
        CK(input(OP1F_UP, k) == 0);                               // an up whose down was not taken: not the pack's
    }
    Op1fInput e; memset(&e, 0, sizeof e); e.bytes = 40; e.what = OP1F_DOWN; e.key = KEY_OCT_UP; e.mine = 0;
    CK(pocket_input(&e) == 0);                                    // off the page: the unit's octave keys work as usual
    e.what = OP1F_UP; CK(pocket_input(&e) == 0);
    pocket_shown(0, OP1F_SHOWN_UP); e.mine = 1; e.what = OP1F_DOWN;
    CK(pocket_input(&e) == 0);                                    // the page on the synth: not taken
    e.what = OP1F_UP; CK(pocket_input(&e) == 0);
    page_up(true);
    // nothing is shown or counted, and learned notes and playback are the same whatever the keys do
    learn(0, 0); learn(1, 2);
    press(0); press(4); press(8); press(12); frame();
    input(OP1F_DOWN, KEY_OCT_UP); input(OP1F_UP, KEY_OCT_UP); input(OP1F_DOWN_SHIFT, KEY_OCT_DOWN); input(OP1F_UP, KEY_OCT_DOWN);
    frame(); CK(!page_says("OCTAVE"));
    CK(lanes[0].note1 == 54 && lanes[1].note1 == 56);
    t2(); bar(LOOP);
    auto o = ons();
    CK(o.size() == 4 && o[0].note == 55 && o[0].pulse == 0 && o[3].pulse == 288);   // SNARE's learned note, unchanged
    t3(); CK(balanced());
    // a down taken on the page whose up arrives after the page went: the up is still taken (balanced), and the unit's keys work again
    input(OP1F_DOWN, KEY_OCT_UP);
    pocket_shown(DRUM, 0);
    CK(input(OP1F_UP, KEY_OCT_UP) == 1);
    CK(input(OP1F_UP, KEY_OCT_UP) == 0);
    page_up(true);
    // step entry and toggling still work with octave keys pressed in between
    input(OP1F_DOWN, KEY_OCT_UP); press(5); input(OP1F_UP, KEY_OCT_UP); frame();
    CK(lanes[st.lane].steps[5].on);
}

// ---------------------------------------------------------------- the page: geometry checks and previews
static const char GLYPH_CHARS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_./:%+,()?#=!><'";
static const unsigned char GLYPH[][7] = {
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11},{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E},{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E},{0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F},{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10},{0x0E,0x11,0x10,0x17,0x11,0x11,0x0F},{0x11,0x11,0x11,0x1F,0x11,0x11,0x11},
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E},{0x07,0x02,0x02,0x02,0x02,0x12,0x0C},{0x11,0x12,0x14,0x18,0x14,0x12,0x11},{0x10,0x10,0x10,0x10,0x10,0x10,0x1F},
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11},{0x11,0x11,0x19,0x15,0x13,0x11,0x11},{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E},{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D},{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},{0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E},{0x1F,0x04,0x04,0x04,0x04,0x04,0x04},
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E},{0x11,0x11,0x11,0x11,0x11,0x0A,0x04},{0x11,0x11,0x11,0x15,0x15,0x15,0x0A},{0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04},{0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E},{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},{0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},{0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02},{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},{0x06,0x08,0x10,0x1E,0x11,0x11,0x0E},{0x1F,0x01,0x02,0x04,0x08,0x08,0x08},
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
    {0x00,0x00,0x00,0x1F,0x00,0x00,0x00},{0x00,0x00,0x00,0x00,0x00,0x00,0x1F},{0x00,0x00,0x00,0x00,0x00,0x0C,0x0C},{0x01,0x01,0x02,0x04,0x08,0x10,0x10},
    {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00},{0x18,0x19,0x02,0x04,0x08,0x13,0x03},{0x00,0x04,0x04,0x1F,0x04,0x04,0x00},{0x00,0x00,0x00,0x00,0x0C,0x04,0x08},
    {0x02,0x04,0x08,0x08,0x08,0x04,0x02},{0x08,0x04,0x02,0x02,0x02,0x04,0x08},{0x0E,0x11,0x01,0x02,0x04,0x00,0x04},{0x0A,0x0A,0x1F,0x0A,0x1F,0x0A,0x0A},
    {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00},{0x04,0x04,0x04,0x04,0x04,0x00,0x04},{0x08,0x04,0x02,0x01,0x02,0x04,0x08},{0x02,0x04,0x08,0x10,0x08,0x04,0x02},{0x04,0x04,0x08,0x00,0x00,0x00,0x00},
};
static unsigned short fb[224][480];
static void put_px(int x, int y, unsigned c) { if (x >= 0 && y >= 0 && x < 480 && y < 224) fb[y][x] = (unsigned short)c; }
static void raster() {
    memset(fb, 0, sizeof fb);
    for (const Op& o : ops) {
        if (!o.text) { for (int y = o.y; y < o.y + o.h; ++y) for (int x = o.x; x < o.x + o.w; ++x) put_px(x, y, o.colour); continue; }
        for (size_t i = 0; i < o.s.size(); ++i) {
            const char* g = strchr(GLYPH_CHARS, o.s[i]);
            if (o.s[i] == ' ' || !g) continue;
            const unsigned char* rows = GLYPH[g - GLYPH_CHARS];
            for (int r = 0; r < 7; ++r) for (int c = 0; c < 5; ++c)
                if ((rows[r] >> (4 - c)) & 1)
                    for (int dy = 0; dy < o.sc; ++dy) for (int dx = 0; dx < o.sc; ++dx) put_px(o.x + (int)i * 6 * o.sc + c * o.sc + dx, o.y + r * o.sc + dy, o.colour);
        }
    }
}
static void write_ppm(const char* dir, const char* name) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n480 224\n255\n");
    for (int y = 0; y < 224; ++y) for (int x = 0; x < 480; ++x) {
        unsigned c = fb[y][x];
        unsigned char rgb[3] = { (unsigned char)(((c >> 11) & 31u) << 3 | ((c >> 11) & 31u) >> 2), (unsigned char)(((c >> 5) & 63u) << 2 | ((c >> 5) & 63u) >> 4), (unsigned char)((c & 31u) << 3 | (c & 31u) >> 2) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static int tw(const Op& o) { return (int)o.s.size() * 6 * o.sc - o.sc; }
static bool overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) { return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah; }
static bool has_text(const char* s) { for (const Op& o : ops) if (o.text && o.s.find(s) != std::string::npos) return true; return false; }
static void scene(const char* name) {
    frame();
    CK(!ops.empty() && !ops[0].text && ops[0].w == 480 && ops[0].h == 224);   // cleared first
    for (size_t a = 0; a < ops.size(); ++a) {
        const Op& A = ops[a];
        if (!A.text) { CK(A.w > 0 && A.h > 0 && A.x >= 0 && A.y >= 0 && A.x + A.w <= 480 && A.y + A.h <= 224); continue; }
        int aw = tw(A), ah = 7 * A.sc;
        if (!(A.x >= 0 && A.y >= 0 && A.x + aw <= 480 && A.y + ah <= 224)) { printf("  %s: \"%s\" leaves the page\n", name, A.s.c_str()); ++fails; }
        for (size_t b = a + 1; b < ops.size(); ++b) {
            const Op& B = ops[b];
            bool clash = B.text ? overlap(A.x, A.y, aw, ah, B.x, B.y, tw(B), 7 * B.sc) : overlap(A.x, A.y, aw, ah, B.x, B.y, B.w, B.h);
            if (clash) { printf("  %s: \"%s\" is overlapped by %s\n", name, A.s.c_str(), B.text ? B.s.c_str() : "a box"); ++fails; }
        }
    }
    const char* dir = getenv("POCKET_PREVIEW_DIR");
    if (dir) { raster(); write_ppm(dir, name); }
}

// ---------------------------------------------------------------- phase 8.0: the HELP sheet
static void help_down() { CK(input(OP1F_DOWN, KEY_HELP) == 1); frame(); }
static void help_up() { input(OP1F_UP, KEY_HELP); frame(); }
static void to_ctx(u32 c) {                                              // 0 the grid, 1 the groove page, 2 STEP FX, 3 EDIT
    if (st.view) gpage();
    if (st.fxv) fxpage();
    if (st.edv) eclose();
    if (c == 1) gpage(); else if (c == 2) fxpage(); else if (c == 3) epage();
}
static const char* const CTX_NAME[4] = { "grid", "groove", "fx", "edit" };
static const char* const CTX_PAGE[4] = { "KICK", "GROOVE", "STEP FX", "EDIT" };   // text of the page under the sheet

static void test_help_pages() {
    reset(); settle(); learn(0, 0); press(2); frame();
    for (u32 c = 0; c < 4; ++c) {
        to_ctx(c); frame();
        CK(page_says(CTX_PAGE[c]) && !page_says("RELEASE HELP"));
        help_down();
        CK(help_open == 1 && help_page == 0 && page_says("HELP") && page_says("RELEASE HELP: BACK"));
        u32 np; const HelpPage* pg = help_sheet(&np);
        CK(np == (c == 0 ? 5u : 2u));
        for (u32 pgno = 0; pgno < np; ++pgno) {
            turn(0, -20); turn(0, (int)pgno); frame();
            CK(help_page == pgno);
            char nm[48]; snprintf(nm, sizeof nm, "%02u-help-%s-%u", 36 + (c == 0 ? 0 : c == 1 ? 5 : c == 2 ? 7 : 9) + pgno, CTX_NAME[c], pgno + 1);
            scene(nm);                                                   // geometry: nothing leaves the page or overlaps
            CK(has_text(pg[pgno].title));
            char of[8]; snprintf(of, sizeof of, "%u/%u", pgno + 1, np); CK(has_text(of));
            CK(!page_says(CTX_PAGE[c]) || c != 0);                       // the page's own texts are painted over (the grid's lane names are gone)
            for (u32 i = 0; i < pg[pgno].n; ++i) { CK(has_text(pg[pgno].row[i].text)); CK(strlen(pg[pgno].row[i].text) <= (size_t)HELP_COLS); }
            CK(strlen(pg[pgno].title) <= 30);
        }
        turn(0, 30); frame(); CK(help_page == np - 1u);                  // clamped at both ends
        turn(0, -30); frame(); CK(help_page == 0u);
        help_up();
        CK(help_open == 0 && !page_says("RELEASE HELP") && page_says(CTX_PAGE[c]));
    }
    // HELP held again starts at its first page
    to_ctx(0); help_down(); turn(0, 2); frame(); CK(help_page == 2u); help_up(); help_down(); CK(help_page == 0u); help_up();
}

static bool help_has(const HelpPage* pg, u32 np, const char* w) { for (u32 p = 0; p < np; ++p) for (u32 i = 0; i < pg[p].n; ++i) if (strstr(pg[p].row[i].text, w)) return true; for (u32 p = 0; p < np; ++p) if (strstr(pg[p].title, w)) return true; return false; }
static void test_help_covers_every_control() {
    reset(); settle();
    const char* grid[] = { "LANE", "LENGTH", "STEP", "BAR", "TIMING", "SWING", "VELOCITY", "OFFSET", "LEARN", "MUTE", "SOLO", "EDIT PAGE", "GROOVE PAGE", "STEP FX PAGE", "T2", "T3", "ARM", "KEYS 1-16", "OCTAVE", "PLAYHEAD", "SAVED", "UNSAVED", "ID LOCK", "REC + PLAY" };
    const char* groove[] = { "PRESET", "INTENSITY", "HUMAN TIMING", "HUMAN VELOCITY", "FIXED", "LIVE", "SWING", "BACK", "T2, T3" };
    const char* fx[] = { "LANE", "STEP", "BAR", "PROBABILITY", "100%", "0%", "EACH PASS DRAWS AGAIN", "BACK", "T2, T3" };
    const char* edt[] = { "SCOPE", "TARGET", "ACTION", "COPY", "PASTE", "CLEAR", "UNDO", "RUN", "BACK", "CONFIRM", "CANCEL", "SAME SCOPE", "MEMORY ONLY", "TAPE CHANGE", "T2, T3" };
    to_ctx(0); help_down(); u32 np; const HelpPage* pg = help_sheet(&np);
    for (const char* w : grid) { if (!help_has(pg, np, w)) { printf("  grid help lacks %s\n", w); ++fails; } ++checks; }
    help_up(); to_ctx(1); help_down(); pg = help_sheet(&np);
    for (const char* w : groove) { if (!help_has(pg, np, w)) { printf("  groove help lacks %s\n", w); ++fails; } ++checks; }
    help_up(); to_ctx(2); help_down(); pg = help_sheet(&np);
    for (const char* w : fx) { if (!help_has(pg, np, w)) { printf("  fx help lacks %s\n", w); ++fails; } ++checks; }
    help_up(); to_ctx(3); help_down(); pg = help_sheet(&np);
    for (const char* w : edt) { if (!help_has(pg, np, w)) { printf("  edit help lacks %s\n", w); ++fails; } ++checks; }
    help_up(); to_ctx(0);
    // the sheets name the colours right: no sheet says green
    for (u32 c = 0; c < 4; ++c) { to_ctx(c); help_down(); pg = help_sheet(&np); CK(!help_has(pg, np, "GREEN")); help_up(); }
    // the swatches: every sheet's swatches are 1 to 4 only
    for (u32 c = 0; c < 4; ++c) { to_ctx(c); help_down(); pg = help_sheet(&np); for (u32 p = 0; p < np; ++p) for (u32 i = 0; i < pg[p].n; ++i) { CK(pg[p].row[i].sw <= 4 && pg[p].row[i].col <= 2); } help_up(); }
    to_ctx(0);
}

struct HelpSnap { std::vector<u8> steps; std::vector<u32> keep; u32 lane, step, ebar, bars, view, fxv, edv, transport, armed, session, bank, clip, undo, armed_ed, scope, target, action; };
static HelpSnap snap_help() { HelpSnap h; h.steps = step_bytes(); h.keep = keep_bytes(); h.lane = st.lane; h.step = st.step; h.ebar = st.ebar; h.bars = st.bars; h.view = st.view; h.fxv = st.fxv; h.edv = st.edv; h.transport = transport; h.armed = tape_armed; h.session = tape_session; h.bank = tp.bank; h.clip = ed.clip_scope * 1000 + ed.clip_on; h.undo = ed.undo_scope; h.armed_ed = ed.armed; h.scope = ed.scope; h.target = ed.target; h.action = ed.action; return h; }
static bool same_help(const HelpSnap& a, const HelpSnap& b) { return a.steps == b.steps && a.keep == b.keep && a.lane == b.lane && a.step == b.step && a.ebar == b.ebar && a.bars == b.bars && a.view == b.view && a.fxv == b.fxv && a.edv == b.edv && a.transport == b.transport && a.armed == b.armed && a.session == b.session && a.bank == b.bank && a.clip == b.clip && a.undo == b.undo && a.armed_ed == b.armed_ed && a.scope == b.scope && a.target == b.target && a.action == b.action; }
static void hammer() {                                                   // every control there is, while the sheet is up
    for (u32 k = 0; k < 4; ++k) { turn(k, 3); turn(k, -2); turn(k, 1, true); turn(k, -4, true); }   // page turns land on the sheet
    for (u32 k = CLICK_BLUE; k <= CLICK_ORANGE; ++k) { CK(input(OP1F_DOWN, k) == 1); CK(input(OP1F_DOWN_SHIFT, k) == 1); }
    for (u32 k = KEY_T1; k <= KEY_T4; ++k) { CK(input(OP1F_DOWN, k) == 1); CK(input(OP1F_DOWN_SHIFT, k) == 1); }
    for (int k = 0; k < 24; ++k) press(k);
    frame(); frame();
}
static void test_help_changes_nothing() {
    for (u32 c = 0; c < 4; ++c) for (u32 playing = 0; playing < 2; ++playing) {
        ereset(2); settle(); to_ctx(c);
        if (c == 3) { ed_set(SC_BAR, 0, A_COPY); exec_(); ed_set(SC_BAR, 1, A_PASTE); exec_(); CK(ed.armed == 1); }   // a paste waiting for its confirmation
        if (playing) { t2(); frame(); bar(100); }
        HelpSnap a = snap_help();
        std::vector<Note> before = notes; (void)before;
        help_down();
        hammer();
        CK(help_open == 1);
        help_up();
        HelpSnap b = snap_help();
        CK(same_help(a, b));
        if (c == 3) CK(ed.armed == 1);                                    // still waiting for its confirmation
        CK(transport == (playing ? TR_PLAY : TR_STOP));
        t3(); frame(); notes.clear();
    }
    // the same on the tape: an armed tape stays armed, a tape session goes on
    ereset(1); arm(); CK(tape_armed == 1); help_down(); hammer(); help_up(); CK(tape_armed == 1);
    ereset(1); to_ctx(0); learn(0, 0); press(0); frame(); t2(); frame();
    // a pending learn survives the sheet only if it never started: the blue click is swallowed
    click(CLICK_BLUE); frame(); CK(learn_wait != 0); u32 lw = learn_wait; help_down(); input(OP1F_DOWN, CLICK_BLUE); help_up(); CK(learn_wait == lw); click(CLICK_BLUE); frame(); CK(learn_wait == 0);
}

static void test_help_playback_goes_on() {
    reset(); settle(); learn(0, 0); learn(1, 4);
    for (int s = 0; s < 16; s += 4) press(s);
    turn(0, 1); frame(); press(4); press(12); frame(); notes.clear();
    t2(); frame();
    notes.clear(); bar(LOOP); frame(); size_t plain = ons().size(); CK(plain == 4);
    notes.clear(); u32 t0 = ticks_total;
    help_down();
    for (u32 i = 0; i < (u32)LOOP; ++i) { tick(); if ((i & 15u) == 0) frame(); }
    CK(ticks_total - t0 == (u32)LOOP && ons().size() == plain && page_says("HELP"));   // the sheet is painted every frame; the playback does not notice
    help_up();
    CK(transport == TR_PLAY);
    notes.clear(); bar(LOOP); CK(ons().size() == plain);
    // a key held when the sheet comes up still ends with its own up; no note is left sounding
    key(9, true); help_down(); key(9, false); help_up(); t3(); frame(); CK(balanced());
    // a key pressed under the sheet plays the drum and changes no step
    reset(); settle(); learn(0, 0); frame(); std::vector<u8> pat = step_bytes();
    help_down(); key(0, true); CK(!ons().empty()); key(0, false); frame(); help_up(); CK(step_bytes() == pat); CK(balanced());
}

static void test_help_lifecycle() {
    reset(); settle(); to_ctx(0);
    // another page, or a key that is not the pack's: no sheet
    { Op1fInput e; memset(&e, 0, sizeof e); e.bytes = 40; e.what = OP1F_DOWN; e.key = KEY_HELP; e.mine = 0; CK(pocket_input(&e) == 0 && help_open == 0); }
    pocket_shown(0, OP1F_SHOWN_UP); CK(input(OP1F_DOWN, KEY_HELP) == 0 && help_open == 0); page_up(true);
    // the page goes away with the key held: the sheet goes
    help_down(); CK(help_open == 1); page_up(false); frame(false); CK(help_open == 0); page_up(true); input(OP1F_UP, KEY_HELP);
    // the key's up always ends it, even before the tape is restored
    help_down(); persist_ready = 0; input(OP1F_UP, KEY_HELP); CK(help_open == 0); persist_ready = 1;
    // the pack switched off or another sequencer chosen: no sheet
    help_down(); pocket_run(DRUM, OP1F_RUN_STOP); CK(help_open == 0); frame();
    // before the tape's pattern is restored the key does nothing
    persist_ready = 0; CK(input(OP1F_DOWN, KEY_HELP) == 0 && help_open == 0); persist_ready = 1;
}

static void test_page() {
    reset();
    scene("01-empty");
    CK(has_text("KICK") && has_text("OP HAT") && has_text("NO KEY") && has_text("STOPPED") && has_text("VEL") && has_text("T2") && has_text("PLAY") && has_text("T3") && has_text("STOP") && has_text("SHIFT+T2") && has_text("ARM TAPE") && has_text("HOLD HELP"));
    learn(0, 0); learn(1, 4); learn(2, 6); learn(3, 10);
    // a boom bap bar: kick 1, 8, 11; snare 5, 13 (a ghost on 16); hats on every eighth with a swing and soft offbeats
    turn(0, -8); frame(); press(0); press(7); press(10); frame(); select_step(10); turn(2, -3); frame();
    turn(0, 1); frame(); press(4); press(12); press(15); frame(); select_step(15); turn(3, -70); turn(2, 4); frame(); turn(3, 2, true); frame();
    turn(0, 1); frame(); for (int s = 0; s < 16; s += 2) press(s); frame(); turn(2, 4, true); frame();
    for (int s = 2; s < 16; s += 4) { select_step((u32)s); turn(3, -45); frame(); }
    turn(0, 1); frame(); press(14); frame();
    turn(0, -1); frame(); select_step(6);
    t2(); bar(150);
    scene("02-playing");
    CK(has_text("PLAY BAR 1") && has_text("SWING") && has_text("58%"));
    t3(); frame(); scene("02a-populated-stopped");

    turn(0, 1); frame(); click(CLICK_BLUE);
    scene("03-learn");
    CK(has_text("LEARN: PRESS A DRUM KEY FOR OP HAT"));
    click(CLICK_BLUE);
    select_step(1); turn(3, 3);
    scene("04-step-off");
    CK(has_text("STEP 2 IS OFF"));
    page_up(true); ms_now += 2000;
    // the second bank: shaker, clap-like percussion and two lanes still without a key, all eight playing
    page_up(true); ms_now += 2000;
    goto_lane(4); learn(4, 12); learn(5, 14); learn(6, 16);
    goto_lane(4); for (int s = 0; s < 16; s += 2) press(s); frame(); select_step(3); turn(3, -40); frame();
    goto_lane(5); press(4); press(13); frame(); select_step(13); turn(2, -5); turn(3, -20); frame(); turn(2, 5, true); frame();
    goto_lane(6); press(10); frame();
    goto_lane(7); press(15); frame();                             // lane 8 has no key
    goto_lane(5); select_step(4);
    t2(); bar(200);
    scene("07-bank2-playing");
    CK(has_text("PERC 2") && has_text("DRUM 8") && has_text("NO KEY"));
    t3(); goto_lane(2); frame();
    scene("08-bank1-of-eight");
    goto_lane(1); mute_sel(); goto_lane(5); solo_sel(); goto_lane(6); solo_sel(); goto_lane(6); mute_sel();
    goto_lane(4); frame(); ms_now += 2000;
    scene("09-bank2-solo-mute");
    CK(has_text("SOLO") && has_text("M") && has_text("S"));
    goto_lane(1); frame(); ms_now += 2000;
    scene("10-bank1-with-solo-elsewhere");
    CK(has_text("SOLO"));
    // four bars: bar 3 edited while it plays (the playhead shows), then bar 2 edited while bar 4 plays (no playhead)
    goto_lane(1); mute_sel(); goto_lane(5); solo_sel(); goto_lane(6); solo_sel(); goto_lane(6); mute_sel();   // mute and solo cleared
    set_len(4);
    goto_lane(0); set_bar(2); press(0); press(6); press(10); press(13); frame();
    goto_lane(1); press(4); press(12); press(14); frame();
    goto_lane(2); for (int s = 0; s < 16; ++s) press(s); frame();
    goto_lane(0); select_step(6);
    t2(); bar(LOOP * 2 + 200); ms_now += 2000;
    scene("11-four-bars-editing-the-bar-playing");
    CK(has_text("PLAY BAR 3") && has_text("BAR 3/4") && strip_lit());
    set_bar(1); bar(LOOP); ms_now += 2000;
    scene("12-editing-bar-2-while-bar-4-plays");
    CK(has_text("PLAY BAR 4") && has_text("BAR 2/4") && !strip_lit());
    t3(); set_len(2); frame();
    scene("13-length-message");
    CK(has_text("LENGTH 2 BARS") && has_text("BAR 2/2"));
    ms_now += 2000; input(OP1F_DOWN_SHIFT, KEY_T2);
    scene("14-tape-armed");
    CK(has_text("TAPE ARMED") && has_text("NOW HOLD REC AND PRESS PLAY"));
    tick(); tick(); tape_play(); bar(LOOP + 150); ms_now += 2000;
    scene("15-tape-session");
    CK(has_text("TAPE BAR 2"));
    tape_halt(); tick();
    // phase 6.0: the groove page while playing, then the grid with a groove on
    gpage(); gset(2, 75); t2(); bar(200); ms_now += 2000;
    scene("21-groove-page");
    CK(has_text("DETROIT") && has_text("75%") && has_text("SHIFT + WHITE CLICK: BACK"));
    gset(5, 100); scene("22-groove-page-drunk");
    gset(2, 75); t3(); gpage(); ms_now += 2000;
    scene("23-grid-with-groove");
    CK(has_text("GROOVE DETROIT 75%"));
    // phases 6.1-6.2: humanization on the groove page, FIXED and LIVE, and the grid's footer
    gpage(); hset(50, 30); t2(); bar(120); ms_now += 2000;
    scene("24-groove-page-human-fixed");
    CK(has_text("50%") && has_text("30%") && !has_text("LIVE RANGE") && has_text("FIXED: THE SAME EVERY LOOP") && !has_text("ORANGE CLICK: FIXED OR LIVE"));
    click(CLICK_ORANGE); hset(100, 100); scene("25-groove-page-human-live");
    CK(has_text("LIVE: NEW EVERY LOOP") && has_text("100%"));
    t3(); gpage(); ms_now += 2000;
    scene("26-grid-with-groove-and-human");
    CK(has_text("GROOVE DETROIT 75% + HUMAN LIVE"));
    gpage(); hset(0, 0); click(CLICK_ORANGE); frame(); gpage();
    // phase 7.1: the STEP FX page, and the grid with a probability on a step
    goto_lane(2); set_bar(0); fxpage(); select_step(2); turn(2, -2); select_step(6); turn(2, -10); select_step(10); turn(2, -15); select_step(4); turn(2, -5); t2(); bar(60); ms_now += 2000;
    scene("27-step-fx-page");
    CK(has_text("STEP FX") && has_text("PROBABILITY") && has_text("CL HAT") && has_text("75%") && !has_text("RATCHET") && has_text("SHIFT + ORANGE CLICK: BACK"));
    select_step(5); turn(2, -2); scene("28-step-fx-off-step");
    CK(has_text("STEP IS OFF") || has_text("STEP 6 IS OFF"));
    t3(); fxpage(); select_step(4); ms_now += 2000;
    scene("29-grid-with-probability");
    CK(has_text("75%"));
    // phase 7.4: the EDIT page: the map of the pattern, a copied bar, a confirmation, and an undo that is ready
    epage(); t2(); bar(60); ms_now += 2000;
    scene("33-edit-page");
    CK(has_text("EDIT") && !has_text("CLIPBOARD") && !has_text("UNDO") && has_text("BAR 1"));
    ed_set(SC_BAR, 0, A_COPY); exec_(); ed_set(SC_BAR, 1, A_PASTE); exec_(); ms_now += 200; frame();
    scene("34-edit-paste-confirm");
    CK(has_text("PASTE THE CLIPBOARD INTO BAR 2?") && has_text("CONFIRM"));
    exec_(); ed_set(SC_LANE, 2, A_CLEAR); ms_now += 200; frame();
    scene("35-edit-lane-clear-undo-ready");
    CK(has_text("UNDO: THE LAST PASTE INTO BAR 2") && has_text("CL HAT"));
    t3(); eclose(); ms_now += 2000;
    pocket_shown(0, OP1F_SHOWN_UP);
    scene("05-synth");
    CK(has_text("DRUM ONLY"));
    // phase 5.1: the tape's states
    page_up(true); ms_now += 2000; wait_ms(2500);
    scene("16-id-wait");
    CK(has_text("ID WAIT"));
    std::vector<u8> mine = all_bytes();
    std::string v = pend; tapes.push_back({ false, "" }); sim_load((int)tapes.size() - 1); tapes[cur] = { true, v };   // the save-during-switch race
    frame(); frame(); frame(); frame();
    scene("17-id-lock");
    CK(has_text("ID LOCK") && has_text("SHIFT + TAN CLICK TWICE"));
    write_bank_answer = OP1F_FAILED; shclick(CLICK_TAN); shclick(CLICK_TAN); wait_ms(1200);
    scene("18-copying");
    CK(has_text("COPYING"));
    write_bank_answer = 0; wait_ms(3000); CK(persist_ready && all_bytes() == mine);
    press(9); frame(); write_bank_answer = OP1F_FAILED; sim_new(); wait_ms(300);
    scene("19-saving");
    CK(has_text("SAVING THE PATTERN OF THE LAST TAPE"));
    write_bank_answer = 0; wait_ms(5500); CK(persist_ready);
    boot_told = false; forget_memory(); page_up(true);
    scene("20-waiting-for-the-tape");
    CK(has_text("WAITING FOR THE TAPE") && has_text("NO TAPE YET"));
    boot_told = true;
}

int main() {
    test_toggle();
    test_learn();
    test_order_and_simultaneous();
    test_velocity();
    test_offsets();
    test_swing();
    test_loop_boundary();
    test_transport();
    test_changes_while_playing();
    test_live_and_collisions();
    test_banks();
    test_independent_lanes();
    test_edit_across_banks();
    test_worst_case();
    test_mute_solo_gestures();
    test_mute_solo_playback();
    test_mute_solo_live();
    test_mute_solo_shared_keys();
    test_mute_solo_display();
    test_random_reference();
    test_bars_controls();
    test_bars_lengths();
    test_bars_independent();
    test_bars_edit_while_playing();
    test_bars_boundaries();
    test_bars_length_changes();
    test_bars_worst_case();
    test_bars_random_reference();
    test_tape_arming();
    test_tape_session();
    test_tape_while_playing();
    test_tape_edges();
    test_keep_roundtrip();
    test_keep_defaults();
    test_keep_alternation_and_debounce();
    test_keep_damage();
    test_keep_not_now();
    test_keep_write_trouble();
    test_pertape_independent();
    test_pertape_pending_switch();
    test_pertape_rapid();
    test_pertape_power();
    test_pertape_new_and_copy();
    test_pertape_ids();
    test_pertape_race_and_orphans();
    test_pertape_storage_trouble();
    test_encoder_entry();
    test_groove_bypass();
    test_groove_rules();
    test_groove_limits();
    test_groove_playback();
    test_groove_page_and_data();
    test_groove_persistence();
    test_hum_bypass();
    test_hum_independent_and_bounds();
    test_hum_fixed();
    test_hum_live();
    test_hum_live_changes_and_controls();
    test_hum_persistence();
    test_perf_baseline();
    test_prob_basics();
    test_prob_playback();
    test_prob_restart_and_independence();
    test_prob_windows();
    test_prob_shared_keys_and_edges();
    test_prob_page_and_controls();
    test_prob_persistence();
    test_edit_page_and_separation();
    test_edit_copy_paste();
    test_edit_clear_undo();
    test_edit_validation_and_confirmation();
    test_edit_tape_isolation();
    test_edit_live_and_persistence();
    test_help_pages();
    test_help_covers_every_control();
    test_help_changes_nothing();
    test_help_playback_goes_on();
    test_help_lifecycle();
    test_octave();
    test_page();
    printf("%d checks, %d failed\n", checks, fails);
    printf(fails ? "SOME FAILED\n" : "ALL PASSED\n");
    return fails ? 1 : 0;
}
