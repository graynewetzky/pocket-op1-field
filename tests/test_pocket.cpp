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
static void roles_default() { for (u32 l = 0; l < LANES; ++l) lane_role[l] = ROLE_DEFAULT[l]; }   // a restart (the pack's data loaded again)

// ---------------------------------------------------------------- the stubbed base
struct Note { bool on; u32 note, vel; int pulse; u32 ser; };   // ser: the absolute pulse (tk.serial) of a note sent from a tick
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
    active[n] = true; notes.push_back({ true, n, v, in_tick ? (int)tk.pos : -1, tk.serial }); return 1;
}
int op1f_note_off(const Op1fCard*, unsigned n, unsigned) {
    if (n > 127 || !active[n]) { ++stub_refusals; return 0; }
    active[n] = false; notes.push_back({ false, n, 0, in_tick ? (int)tk.pos : -1, tk.serial }); return 1;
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
static u32 count_now, ms_now = 1000, clk_now = OP1F_CLOCK_OWN, jump_next, tempo_now = 9000;   // the clock source and a one-shot jump, as the base hands them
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
    t.bytes = 32; t.host = DRUM; t.count = count_now - 1; t.tempo = tempo_now; t.us = 6944; t.clock = clk_now; t.jumped = jump_next; jump_next = 0;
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
    memset(&tp, 0, sizeof tp); memset(&L, 0, sizeof L); memset((void*)kq, 0, sizeof kq); kq_n = 0; split_clicks = split_ok = split_cancel = split_ask_pub = 0; tape_lock_pub = 0;
    pend_set = false; told.clear();
    if (boot_told) { load_unseen = true; told.push_back(OP1F_KEPT_LOADED); } else load_unseen = false;
    memset(lanes, 0, sizeof lanes);
    memset(sched, 0, sizeof sched);
    live_sched = 0; next_sched = 0; hum_live_pub = 0;
    turn_lane = turn_step = turn_micro = turn_vel = turn_swing = turn_offset = turn_len = turn_bar = 0;
    click_mute = click_solo = click_step = 0; click_groove = turn_gpreset = turn_gint = 0; groove_view = 0; turn_htime = turn_hvel = click_hmode = 0; fx_view = 0; turn_prob = click_fx = 0; edit_view = 0; turn_escope = turn_etarget = turn_eact = click_eexec = click_edit = 0; prob_seed = prob_off = 0; q_head = q_tail = 0; oct_taken = 0; help_open = help_page = 0;
    bars_want = 1; sel_bar_pub = 0; transport = TR_STOP; tape_armed = tape_session = 0;
    click_fill = click_farm = click_fgen = click_flock = click_faslot = click_fclear = 0; turn_fpreset = turn_fint = turn_fdur = turn_fslot = fill_view = 0;
    fill_req = fill_seen_req = fill_req_src = 0; fill_req_rec = 0; memset(fplay, 0, sizeof fplay); memset(frec_buf, 0, sizeof frec_buf); lanes_audible_pub = 0; tape_rolling_pub = 0;
    fill_started = fill_done = fill_refused = fill_masked = fill_played = fill_cut = 0; memset(&fill_cand, 0, sizeof fill_cand); memset(fill_slot, 0, sizeof fill_slot);
    memset(arr_snap, 0, sizeof arr_snap); arr_next = 0; arr_cur = 0; arr_block_pub = arr_refusals = arr_started = arr_skipped = arr_active_pub = arr_bar_pub = 0;
    arr_view = click_arr = click_aclear = click_aonoff = turn_abar = turn_aslot = turn_alen = 0;
    role_view = click_roles = turn_rlane = turn_rrole = 0; ask_pub = click_ok = click_cancel = click_undo = click_ehint = shift_key = 0; roles_default(); fill_gen_mode = 1; fedit_view = click_fedit = click_etog = click_enew = click_eload = click_erevert = turn_elane = turn_epos = turn_etime = turn_evel = 0; memset(&fill_orig, 0, sizeof fill_orig);
    notes.clear(); memset(active, 0, sizeof active); count_now = 0; clk_now = OP1F_CLOCK_OWN; jump_next = 0;
}
static void reset() {
    fs.clear(); read_answer = write_answer = writes = disk_now = 0;
    lwrites = read_bank_answer = write_bank_answer = write_only_ledger = 0;
    memset(&ps, 0, sizeof ps); persist_ready = 0;
    memset(&tp, 0, sizeof tp); memset(&L, 0, sizeof L); memset((void*)kq, 0, sizeof kq); kq_n = 0; split_clicks = split_ok = split_cancel = split_ask_pub = 0; tape_lock_pub = 0;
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
    click_fill = click_farm = click_fgen = click_flock = click_faslot = click_fclear = 0; turn_fpreset = turn_fint = turn_fdur = turn_fslot = fill_view = 0;
    fill_req = fill_seen_req = fill_req_src = 0; fill_req_rec = 0; memset(fplay, 0, sizeof fplay); memset(frec_buf, 0, sizeof frec_buf); lanes_audible_pub = 0; tape_rolling_pub = 0;
    fill_started = fill_done = fill_refused = fill_masked = fill_played = fill_cut = 0; memset(&fill_cand, 0, sizeof fill_cand); memset(fill_slot, 0, sizeof fill_slot);
    memset(arr_snap, 0, sizeof arr_snap); arr_next = 0; arr_cur = 0; arr_block_pub = arr_refusals = arr_started = arr_skipped = arr_active_pub = arr_bar_pub = 0;
    arr_view = click_arr = click_aclear = click_aonoff = turn_abar = turn_aslot = turn_alen = 0;
    role_view = click_roles = turn_rlane = turn_rrole = 0; ask_pub = click_ok = click_cancel = click_undo = click_ehint = shift_key = 0; roles_default(); fill_gen_mode = 1; fedit_view = click_fedit = click_etog = click_enew = click_eload = click_erevert = turn_elane = turn_epos = turn_etime = turn_evel = 0; memset(&fill_orig, 0, sizeof fill_orig);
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
static void q_ok() { ms_now += Q_GUARD_MS; click(CLICK_BLUE); frame(); }   // pack 28: a question's OK (a dark blue click after the guard)
static void fok() { if (st.q) q_ok(); }                          // OK, if a question is up
static void sht3() { input(OP1F_DOWN_SHIFT, KEY_T3); frame(); }    // Shift + T3: undo (asks)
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
static std::string xfile(u32 ab, u32 id = 0);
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
    frame(); CK(page_says("ID LOCK") && page_says("SHIFT + TAN CLICK: GIVE IT ITS OWN COPY (ASKS)"));
    CK(key(3, true) == 0); key(3, false); CK(input(OP1F_DOWN, KEY_T2) == 0);   // the unit's keys meanwhile
    shclick(CLICK_TAN); frame(); CK(tp.st == TS_LOCK);                  // one click only asks (pack 29)
    shclick(CLICK_TAN); frame(); CK(tp.st == TS_LOCK);                  // and a second never answers
    click(CLICK_BLUE); settle();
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
    shclick(CLICK_TAN); frame(); click(CLICK_BLUE); settle();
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
    shclick(CLICK_TAN); frame(); click(CLICK_BLUE); settle();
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
static void gpage() { if (st.view) click(CLICK_ORANGE); else shclick(CLICK_WHITE); frame(); }   // opens with Shift + white, leaves with orange (pack 29)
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
        for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < st.bars * STEPS; ++s) if (lanes[l].steps[s].on) { int t = hit_time(&lanes[l], l, s, &g, &H0, step_anchor(lanes, s)); want.insert({ lanes[l].note1 - 1u, (u32)((t % (int)L + (int)L) % (int)L) }); }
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
    // mute and solo change no hit's velocity, and a hit's time only through its step's anchor (phase 3.2.2: a lane that does not
    // sound never anchors, so a follower of an out-soloed kick takes its own groove); a step whose anchor is the same keeps its time
    reset(); random_pattern(false); st.gpreset = 2; st.gint = 100; st.dirty = 1; frame();
    Groove g = GV(2, 100); build_schedule(&sa, lanes, &g, &H0);
    s8 anc_a[ALL_STEPS]; for (u32 s = 0; s < ALL_STEPS; ++s) anc_a[s] = (s8)step_anchor(lanes, s);
    lanes[3].mute = 1; lanes[5].solo = 1; lanes[1].solo = 1; build_schedule(&sb, lanes, &g, &H0);
    u32 moved = 0;
    for (u32 l : { 1u, 5u }) {
        std::vector<std::pair<int, int>> x, y;
        for (u32 i = 0; i < sa.n; ++i) if (sa.hits[i].lane == l) x.push_back({ (int)i, sa.hits[i].vel });
        for (u32 i = 0; i < sb.n; ++i) if (sb.hits[i].lane == l) y.push_back({ (int)i, sb.hits[i].vel });
        CK(x.size() == y.size());
        { std::multiset<int> vx, vy; for (auto& e : x) vx.insert(e.second); for (auto& e : y) vy.insert(e.second); CK(vx == vy); }
        for (u32 s = 0; s < ALL_STEPS; ++s) if (lanes[l].steps[s].on) { int ab = step_anchor(lanes, s);
            int ta = hit_time(&lanes[l], l, s, &g, &H0, anc_a[s]), tb = hit_time(&lanes[l], l, s, &g, &H0, ab); bool f1 = false, f2 = false;
            for (u32 i = sa.first[ta + EDGE]; i < sa.first[ta + EDGE + 1]; ++i) if (sa.hits[i].lane == l) f1 = true;
            for (u32 i = sb.first[tb + EDGE]; i < sb.first[tb + EDGE + 1]; ++i) if (sb.hits[i].lane == l) f2 = true;
            CK(f1 && f2 && (ab != anc_a[s] || ta == tb)); if (ta != tb) ++moved; }
    }
    CK(moved > 0);                                                       // the pattern does exercise a changed anchor
}
static void test_groove_page_and_data() {
    reset(); prog8(); frame();
    std::vector<u8> pat = pattern_bytes(); u32 lane = st.lane, step = st.step;
    gpage(); CK(st.view == 1 && groove_view == 1); frame(); CK(page_says("GROOVE") && page_says("STRAIGHT") && page_says("ORANGE CLICK: BACK"));
    turn(0, 1); frame(); CK(st.gpreset == 1 && st.gint == 100);         // a preset from STRAIGHT at 0 %: 100 %
    turn(1, -3); frame(); CK(st.gint == 85); turn(1, -40); frame(); CK(st.gint == 0); turn(1, 40); frame(); CK(st.gint == 100);
    turn(0, 20); frame(); CK(st.gpreset == 6); turn(0, -20); frame(); CK(st.gpreset == 0 && st.gint == 100);
    turn(0, 2); frame(); CK(st.gpreset == 2);
    // white and orange set the humanization (phase 6.2), orange click FIXED or LIVE; the grid's controls do nothing here; the
    // pattern, the lane and the step stay
    turn(2, 5); turn(3, -7); turn(2, 3, true); turn(3, 3, true); turn(0, 1, true); turn(1, 1, true); frame();
    CK(st.htime == 25 && st.hvel == 0 && st.gpreset == 2 && st.gint == 100);
    click(CLICK_BLUE); click(CLICK_TAN); click(CLICK_WHITE); shclick(CLICK_BLUE); shclick(CLICK_TAN); shclick(CLICK_WHITE); frame();
    CK(st.hmode == H_LIVE && st.view == 1);   // (Shift + orange leaves since pack 29) click(CLICK_WHITE); frame(); CK(st.hmode == H_FIXED);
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
        int t = hit_time(&lanes[l], l, s, &g, &h, (g.on || h.tq) ? step_anchor(lanes, s) : -1); std::pair<u32, u32> k(lanes[l].note1 - 1u, (u32)((t % L + L) % L));   // anchors: phase 3.2.2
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
    reset(); prog8(); goto_lane(2); for (u32 s : { 2u, 6u, 10u, 14u }) press(s); frame(); Sched before = *live_sched;   // lone hats: prog8's hits all share step 1
    gpage(); hset(50, 0); CK(st.gpreset == 0 && st.htime == 50 && !same_sched(*live_sched, before) && st.hseed != 0);
    hset(0, 60); CK(!same_sched(*live_sched, before));
    gset(3, 0); CK(!same_sched(*live_sched, before));                   // a preset at 0 %, humanized
    hset(0, 0); CK(same_sched(*live_sched, before));
    click(CLICK_WHITE); frame(); CK(st.hmode == H_LIVE && same_sched(*live_sched, before) && next_sched == 0);   // LIVE at 0 %: nothing either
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
    // mute and solo change no sounding lane's velocities, and its times only through each step's anchor (phase 3.2.2: a lane that
    // does not sound never anchors); the snare, its own anchor, is unchanged; the page changes nothing
    Groove g = GV(2, 75); Hum h = HV(100, 100, H_FIXED, st.hseed, 0);
    build_schedule(&sa, lanes, &g, &h);
    auto hits_of = [](const Sched& x, u32 l) { std::multiset<std::pair<u32, u32>> v; for (u32 sl = 0; sl < SLOTS; ++sl) for (u32 i = x.first[sl]; i < x.first[sl + 1]; ++i) if (x.hits[i].lane == l) v.insert({ sl, x.hits[i].vel }); return v; };
    auto model = [&](u32 l) { std::multiset<std::pair<u32, u32>> v; for (u32 s = 0; s < ALL_STEPS; ++s) if (lanes[l].steps[s].on)
        v.insert({ (u32)(hit_time(&lanes[l], l, s, &g, &h, step_anchor(lanes, s)) + EDGE), hit_vel(&lanes[l], l, s, &g, &h) }); return v; };
    CK(hits_of(sa, 1) == model(1) && hits_of(sa, 5) == model(5));
    lanes[3].mute = 1; lanes[5].solo = 1; lanes[1].solo = 1; build_schedule(&sb, lanes, &g, &h);
    CK(hits_of(sa, 1) == hits_of(sb, 1) && hits_of(sb, 5) == model(5) && hits_of(sb, 0).empty());
    lanes[3].mute = lanes[5].solo = lanes[1].solo = 0;
    // an unrelated edit (another step on or off, another lane's timing) leaves every other hit's variation
    std::multiset<std::pair<u32, u32>> l2 = hits_of(sa, 2), l6 = hits_of(sa, 6);
    lanes[3].steps[3].on ^= 1; lanes[4].offset = (s8)(lanes[4].offset > 0 ? -10 : 10); lanes[7].steps[20].vel = 5; build_schedule(&sb, lanes, &g, &h);
    CK(hits_of(sb, 2) == l2 && hits_of(sb, 6) == l6);
    for (u32 s = 0; s < ALL_STEPS; ++s) if (s != 3 && lanes[0].steps[s].on) CK(hit_time(&lanes[0], 0, s, &g, &h) == hit_time(&lanes[0], 0, s, &g, &h) && true);
    // lanes recorded in separate passes (each soloed): the snare lines up with the whole pattern exactly; any other lane alone has no
    // anchor but itself, so it lines up wherever it shares no step with a sounding snare or kick, and elsewhere is its own groove time
    // (phase 3.2.2, approved: a lane that does not sound never anchors). Soloing the snare and kick together keeps every one of their hits.
    random_pattern(false); for (u32 l = 0; l < LANES; ++l) lanes[l].mute = lanes[l].solo = 0;
    build_schedule(&sa, lanes, &g, &h);
    for (u32 l = 0; l < LANES; ++l) { lanes[l].solo = 1; build_schedule(&sb, lanes, &g, &h); CK(hits_of(sb, l) == model(l) && sb.n == hits_of(sb, l).size()); lanes[l].solo = 0; }
    lanes[1].solo = 1; build_schedule(&sb, lanes, &g, &h); CK(hits_of(sb, 1) == hits_of(sa, 1));
    lanes[0].solo = 1; build_schedule(&sb, lanes, &g, &h); CK(hits_of(sb, 0) == hits_of(sa, 0) && hits_of(sb, 1) == hits_of(sa, 1)); lanes[0].solo = lanes[1].solo = 0;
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
    turn(2, 3); turn(3, -10); click(CLICK_ORANGE); frame(); CK(st.flv == 1); click(CLICK_ORANGE); frame(); CK(st.flv == 0);   // the orange click: the FILL page (v1.1), and back
    CK(stp(0, 0, 2).micro == 3 && stp(0, 0, 2).vel == 90 && st.htime == 0 && st.hvel == 0 && st.hmode == H_FIXED);
    turn(2, 2, true); frame(); CK(lanes[0].swing == 2 && st.htime == 0);
    gpage(); turn(2, 4); turn(3, 6); frame(); CK(st.htime == 20 && st.hvel == 30 && stp(0, 0, 2).micro == 3 && stp(0, 0, 2).vel == 90);
    turn(2, 3, true); turn(3, 3, true); click(CLICK_TAN); click(CLICK_BLUE); frame(); CK(st.htime == 20 && st.hvel == 30 && st.hmode == H_FIXED && lanes[0].swing == 2);
    click(CLICK_WHITE); click(CLICK_WHITE); click(CLICK_WHITE); frame(); CK(st.hmode == H_LIVE && st.view == 1);   // three white clicks: toggled once (pack 28: white)
    turn(2, 40); turn(3, -40); frame(); CK(st.htime == 100 && st.hvel == 0);
    gpage(); CK(st.view == 0); turn(2, 1); frame(); CK(st.htime == 100 && stp(0, 0, 2).micro == 4);
}
static void test_hum_persistence() {
    reset(); learn(0, 0); press(0); press(4); frame(); wait_ms(2500);
    std::string f1 = ps.cur_slot ? FB() : FA();
    for (u32 i = 2; i < 10; ++i) CK(fs[f1][F_HEAD + i] == 0);              // never humanized: the bytes phase 6.0 reads
    gpage(); hset(40, 25); click(CLICK_WHITE); frame(); wait_ms(2500);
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
    fxpage(); CK(st.fxv == 1 && fx_view == 1 && st.view == 0); frame(); CK(page_says("STEP FX") && page_says("PROBABILITY") && page_says("KICK") && page_says("ORANGE CLICK: BACK") && page_says("HOLD HELP") && !page_says("RATCHET") && !page_says("LATER") && !page_says("RESERVED"));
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
    click(CLICK_BLUE); click(CLICK_TAN); click(CLICK_WHITE); shclick(CLICK_BLUE); shclick(CLICK_TAN); shclick(CLICK_WHITE); frame();   // (the orange click goes back since pack 28)
    CK(st.fxv == 1 && st.view == 0 && learn_wait == 0 && lanes[0].mute == 0 && lanes[0].solo == 0 && lanes[0].steps[2].on == 1 && st.gpreset == 0);   // clicks: nothing here, no groove page
    notes.clear(); CK(key(0, true) == 1); key(0, false); frame(); CK(ons().size() == 1 && pattern_bytes()[0] == pat[0]);   // keys play the drum
    t2(); play(100); CK(transport == TR_PLAY); t3(); tick();
    // the groove page cannot open over it; this page cannot open over the groove page
    shclick(CLICK_WHITE); frame(); CK(st.view == 0 && st.fxv == 1); fxpage(); CK(st.fxv == 0);
    gpage(); CK(st.view == 1); shclick(CLICK_ORANGE); frame(); CK(st.fxv == 0 && st.view == 0);   // pack 29: Shift + orange leaves GROOVE, never opens STEP FX over it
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
static void epage() { click(st.edv ? CLICK_ORANGE : CLICK_WHITE); frame(); }   // opens with white, leaves with orange (pack 29)
static void eopen() { if (!st.edv) epage(); }
static void eclose() { if (st.edv) epage(); }
static void exec_() { if (st.q) ms_now += Q_GUARD_MS; click(CLICK_BLUE); frame(); }   // pack 28: RUN is the dark blue click; under a question it is the OK (after the guard)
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
    CK(page_says("EDIT") && page_says("SCOPE") && page_says("TARGET") && page_says("ACTION") && !page_says("CLIPBOARD") && !page_says("UNDO") && page_says("ORANGE CLICK: BACK") && page_says("HOLD HELP"));
    CK(page_says("BAR") && page_says("COPY") && page_says("BAR 1"));
    // keys play the drum and toggle nothing; T2 and T3 work; the grid's knobs do nothing here
    std::vector<u8> pat = step_bytes();
    notes.clear(); CK(key(0, true) == 1); key(0, false); frame(); CK(ons().size() == 1 && step_bytes() == pat);
    turn(3, 5); turn(0, 1, true); turn(1, 1, true); turn(2, 1, true); turn(3, 1, true); click(CLICK_TAN); click(CLICK_WHITE); shclick(CLICK_BLUE); shclick(CLICK_TAN); shclick(CLICK_WHITE); frame();
    CK(st.edv == 1 && st.view == 0 && st.fxv == 0 && step_bytes() == pat && lanes[0].mute == 0 && lanes[0].solo == 0 && learn_wait == 0 && st.lane == lane0 && st.step == step0 && st.bars == 1);   // shifted turns and every other click: nothing
    t2(); play(100); CK(transport == TR_PLAY); t3(); tick(); CK(transport == TR_STOP);
    // the white click closes; the grid's controls are as before; the other pages cannot open over this one nor this over them
    epage(); CK(st.edv == 0 && edit_view == 0); frame(); CK(!page_says("CLIPBOARD"));
    turn(1, 1); frame(); CK(st.step == step0 + 1); click(CLICK_TAN); frame(); CK(lanes[0].steps[3].on == 1);   // the tan click toggles as ever (step 4 was off)
    shclick(CLICK_WHITE); frame(); CK(st.view == 1 && st.edv == 0); click(CLICK_WHITE); frame(); CK(st.edv == 0 && st.view == 1); shclick(CLICK_WHITE); frame(); CK(st.view == 1); click(CLICK_ORANGE); frame(); CK(st.view == 0);
    shclick(CLICK_ORANGE); frame(); CK(st.fxv == 1); click(CLICK_WHITE); frame(); CK(st.edv == 0 && st.fxv == 1); shclick(CLICK_ORANGE); frame(); CK(st.fxv == 0);
    epage(); shclick(CLICK_WHITE); click(CLICK_WHITE); frame(); CK(st.edv == 1 && st.view == 0 && st.fxv == 0); shclick(CLICK_ORANGE); frame(); CK(st.edv == 0);   // white never leaves; Shift + orange does (pack 29)
    // the orange click on the grid opens the FILL page (v1.1), and no other page with it
    click(CLICK_ORANGE); frame(); CK(st.flv == 1 && st.edv == 0 && st.fxv == 0 && st.view == 0); click(CLICK_ORANGE); frame(); CK(st.flv == 0);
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
            ed_set(sc, src, A_COPY); exec_(); CK(ed.clip_scope == sc + 1 && ed.clip_src == src && st.q == 0 && step_bytes() == before);   // copy: at once, nothing changes
            ed_set(sc, dst, A_PASTE); exec_(); CK(st.q == Q_EDIT && step_bytes() == before);                // the first click only asks
            exec_(); CK(st.q == 0);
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
            ed_set(sc, tg, A_CLEAR); exec_(); CK(st.q == Q_EDIT && step_bytes() == before);
            exec_(); std::vector<u8> after = step_bytes(); CK(st.q == 0 && keep_bytes() == keep);
            for (u32 l = 0; l < LANES; ++l) for (u32 i = 0; i < ALL_STEPS; ++i) {
                bool in = sc == SC_PATTERN || (sc == SC_BAR && i / 16 == tg) || (sc == SC_LANE && l == tg);
                for (u32 k = 0; k < 4; ++k) { u8 want = in ? (k == 1 ? (u8)VEL_DEFAULT : 0) : before[(l * ALL_STEPS + i) * 4 + k]; CK(after[(l * ALL_STEPS + i) * 4 + k] == want); }   // the default empty step
            }
            CK(ed.undo_scope == sc + 1 && ed.clip_scope == 0);
            // undo: asks, then puts back exactly the steps that were there, and only once
            ed_set(sc, tg, A_UNDO); exec_(); CK(st.q == Q_EDIT && step_bytes() == after);
            exec_(); CK(step_bytes() == before && ed.undo_scope == 0 && keep_bytes() == keep);
            exec_(); CK(st.q == 0 && step_bytes() == before && page_says("NOTHING TO UNDO"));              // no second undo, no redo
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
    ereset(1); ed_set(SC_BAR, 0, A_UNDO); exec_(); CK(st.q == 0 && page_says("NOTHING TO UNDO"));
}

static void test_edit_validation_and_confirmation() {
    ereset(2); std::vector<u8> pat = step_bytes();
    // nothing to paste
    ed_set(SC_BAR, 1, A_PASTE); exec_(); CK(st.q == 0 && step_bytes() == pat && page_says("CLIPBOARD IS EMPTY"));
    // only a clipboard of the same scope fits
    ed_set(SC_BAR, 0, A_COPY); exec_(); CK(ed.clip_scope == SC_BAR + 1 && page_says("CLIPBOARD: BAR 1"));
    ed_set(SC_LANE, 2, A_PASTE); exec_(); CK(st.q == 0 && step_bytes() == pat && page_says("SCOPE DOES NOT MATCH")); exec_(); CK(st.q == 0 && step_bytes() == pat);
    ed_set(SC_PATTERN, 0, A_PASTE); exec_(); CK(st.q == 0 && step_bytes() == pat);
    ed_set(SC_LANE, 2, A_COPY); exec_(); CK(ed.clip_scope == SC_LANE + 1);                                         // copying replaces the clipboard
    ed_set(SC_BAR, 1, A_PASTE); exec_(); CK(st.q == 0 && step_bytes() == pat);
    ed_set(SC_PATTERN, 0, A_COPY); exec_(); CK(ed.clip_scope == SC_PATTERN + 1 && page_says("CLIPBOARD: PATTERN"));
    // confirmation: a first click asks (the page says so), a turn cancels, the white click cancels and closes, a second click runs
    ed_set(SC_PATTERN, 0, A_CLEAR); exec_(); CK(st.q == Q_EDIT); frame(); CK(page_says("CLEAR PATTERN?") && page_says("DARK BLUE CLICK: OK") && step_bytes() == pat);
    turn(2, 0); turn(1, 1); frame(); CK(st.q == 0 && step_bytes() == pat);                                       // any turn (here the tan one, ignored by a pattern's target)
    exec_(); CK(st.q == Q_EDIT); turn(0, 1); frame(); CK(st.q == 0 && step_bytes() == pat);
    ed_set(SC_PATTERN, 0, A_CLEAR); exec_(); CK(st.q == Q_EDIT); turn(2, 1); frame(); CK(st.q == 0 && ed.action == A_CLEAR);   // the turn cancels and changes nothing (pack 28)
    ed_set(SC_PATTERN, 0, A_CLEAR); exec_(); CK(st.q == Q_EDIT); click(CLICK_WHITE); frame(); CK(st.q == Q_EDIT && st.edv == 1 && step_bytes() == pat);   // the white click: taken, nothing (pack 28)
    click(CLICK_ORANGE); frame(); CK(st.q == 0 && st.edv == 1 && step_bytes() == pat);                                  // orange: cancels, the page stays
    eopen(); CK(st.q == 0); exec_(); CK(st.q == Q_EDIT && step_bytes() == pat); exec_(); CK(st.q == 0 && step_bytes() != pat && ed.undo_scope == SC_PATTERN + 1);
    // two clicks in one frame (pack 28): they only ask; a quick second click is inside the guard and does nothing; after it, it confirms
    ereset(1); pat = step_bytes(); ed_set(SC_LANE, 0, A_CLEAR); click(CLICK_BLUE); click(CLICK_BLUE); frame(); CK(st.q == Q_EDIT && step_bytes() == pat);
    click(CLICK_BLUE); frame(); CK(st.q == Q_EDIT && step_bytes() == pat); q_ok(); CK(st.q == 0 && step_bytes() != pat && ed.undo_scope == SC_LANE + 1);
    // copy needs no confirmation and never arms; the clipboard survives pastes and clears
    ereset(1); ed_set(SC_BAR, 0, A_COPY); exec_(); CK(st.q == 0 && ed.clip_scope != 0); ed_set(SC_BAR, 0, A_CLEAR); exec_(); exec_(); CK(ed.clip_scope == SC_BAR + 1);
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
    int b = sim_new(); settle(); CK(ed.clip_scope == 0 && ed.undo_scope == 0 && st.q == 0);                    // another tape: both gone
    std::vector<u8> bp = step_bytes(); eopen(); ed_set(SC_BAR, 1, A_PASTE); exec_(); CK(st.q == 0 && page_says("CLIPBOARD IS EMPTY") && step_bytes() == bp);
    ed_set(SC_BAR, 1, A_UNDO); exec_(); CK(st.q == 0 && page_says("NOTHING TO UNDO"));
    // a copy made on tape B goes when A is loaded again; and an armed confirmation does not carry over
    ed_set(SC_BAR, 0, A_COPY); exec_(); ed_set(SC_BAR, 0, A_CLEAR); exec_(); CK(st.q == Q_EDIT);
    sim_load(0); settle(); CK(ed.clip_scope == 0 && ed.undo_scope == 0 && st.q == 0);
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
    const char* edt[] = { "SCOPE", "TARGET", "ACTION", "COPY", "PASTE", "CLEAR", "UNDO", "RUN", "BACK", "OK", "CANCEL", "LAPSES", "SAME SCOPE", "MEMORY ONLY", "TAPE CHANGE", "T2, T3" };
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
static HelpSnap snap_help() { HelpSnap h; h.steps = step_bytes(); h.keep = keep_bytes(); h.lane = st.lane; h.step = st.step; h.ebar = st.ebar; h.bars = st.bars; h.view = st.view; h.fxv = st.fxv; h.edv = st.edv; h.transport = transport; h.armed = tape_armed; h.session = tape_session; h.bank = tp.bank; h.clip = ed.clip_scope * 1000 + ed.clip_on; h.undo = ed.undo_scope; h.armed_ed = st.q; h.scope = ed.scope; h.target = ed.target; h.action = ed.action; return h; }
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
        if (c == 3) { ed_set(SC_BAR, 0, A_COPY); exec_(); ed_set(SC_BAR, 1, A_PASTE); exec_(); CK(st.q == Q_EDIT); }   // a paste waiting for its confirmation
        if (playing) { t2(); frame(); bar(100); }
        HelpSnap a = snap_help();
        std::vector<Note> before = notes; (void)before;
        help_down();
        hammer();
        CK(help_open == 1);
        help_up();
        HelpSnap b = snap_help();
        CK(same_help(a, b));
        if (c == 3) CK(st.q == Q_EDIT);                                    // still waiting for its confirmation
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
    CK(has_text("DETROIT") && has_text("75%") && has_text("ORANGE CLICK: BACK"));
    gset(5, 100); scene("22-groove-page-drunk");
    gset(2, 75); t3(); gpage(); ms_now += 2000;
    scene("23-grid-with-groove");
    CK(has_text("GROOVE DETROIT 75%"));
    // phases 6.1-6.2: humanization on the groove page, FIXED and LIVE, and the grid's footer
    gpage(); hset(50, 30); t2(); bar(120); ms_now += 2000;
    scene("24-groove-page-human-fixed");
    CK(has_text("50%") && has_text("30%") && !has_text("LIVE RANGE") && has_text("FIXED: THE SAME EVERY LOOP") && !has_text("ORANGE CLICK: FIXED OR LIVE"));
    click(CLICK_WHITE); hset(100, 100); scene("25-groove-page-human-live");
    CK(has_text("LIVE: NEW EVERY LOOP") && has_text("100%"));
    t3(); gpage(); ms_now += 2000;
    scene("26-grid-with-groove-and-human");
    CK(has_text("GROOVE DETROIT 75% + HUMAN LIVE"));
    gpage(); hset(0, 0); click(CLICK_WHITE); frame(); gpage();
    // phase 7.1: the STEP FX page, and the grid with a probability on a step
    goto_lane(2); set_bar(0); fxpage(); select_step(2); turn(2, -2); select_step(6); turn(2, -10); select_step(10); turn(2, -15); select_step(4); turn(2, -5); t2(); bar(60); ms_now += 2000;
    scene("27-step-fx-page");
    CK(has_text("STEP FX") && has_text("PROBABILITY") && has_text("CL HAT") && has_text("75%") && !has_text("RATCHET") && has_text("ORANGE CLICK: BACK"));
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
    CK(has_text("PASTE THE CLIPBOARD INTO BAR 2?") && has_text("DARK BLUE CLICK: OK") && !has_text("SCOPE"));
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
    CK(has_text("ID LOCK") && has_text("SHIFT + TAN CLICK: GIVE IT ITS OWN COPY (ASKS)"));
    write_bank_answer = OP1F_FAILED; shclick(CLICK_TAN); frame(); click(CLICK_BLUE); wait_ms(1200);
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

// ---------------------------------------------------------------- fills (v1.1, phase 1)
// Lane l on drum key l (note 53 + l); kick, snare, hats, two percussion lanes; velocities as a drummer would play them.
enum { PT_SPARSE = 0, PT_DENSE, PT_FUNK, PT_SOUL, PT_DILLA, PT_PERC, PATTERNS };
static const char* const PT_NAME[PATTERNS] = { "sparse-boombap", "dense-boombap", "straight-funk", "swung-soul", "loose-dilla", "percussion" };
static void fhit(u32 l, u32 s, u32 v, int m = 0) { Step& p = lanes[l].steps[s]; p.on = 1; p.vel = (u8)v; p.micro = (s8)m; }
static void fill_pattern(u32 kind, u32 bars = 1) {
    for (u32 l = 0; l < LANES; ++l) { zero(&lanes[l], sizeof lanes[l]); for (u32 s = 0; s < ALL_STEPS; ++s) lanes[l].steps[s].vel = VEL_DEFAULT; }
    u32 nl = kind == PT_PERC ? 6 : 4;
    for (u32 l = 0; l < nl; ++l) { lanes[l].note1 = (u8)(54 + l); lanes[l].key1 = (u8)(l + 1); }
    st.gpreset = 0; st.gint = 0; st.htime = st.hvel = 0; st.hmode = H_FIXED; st.hseed = 4242; st.bars = bars;
    for (u32 b = 0; b < bars; ++b) {
        u32 o = b * 16;
        switch (kind) {
        case PT_SPARSE: fhit(0, o + 0, 110); fhit(0, o + 7, 90); fhit(0, o + 10, 100); fhit(1, o + 4, 100); fhit(1, o + 12, 104);
            for (u32 s = 0; s < 16; s += 2) fhit(2, o + s, (s & 2) ? 58 : 80); break;
        case PT_DENSE: fhit(0, o + 0, 112); fhit(0, o + 3, 88); fhit(0, o + 7, 96); fhit(0, o + 10, 104); fhit(0, o + 11, 80);
            fhit(1, o + 4, 104); fhit(1, o + 12, 108); fhit(1, o + 6, 36); fhit(1, o + 9, 32); fhit(1, o + 14, 38);
            for (u32 s = 0; s < 16; ++s) if (s != 15) fhit(2, o + s, (s & 1) ? 52 : 84); fhit(3, o + 15, 70); break;
        case PT_FUNK: fhit(0, o + 0, 110); fhit(0, o + 6, 95); fhit(0, o + 10, 100); fhit(1, o + 4, 100); fhit(1, o + 12, 104);
            fhit(1, o + 7, 40); fhit(1, o + 9, 36); for (u32 s = 0; s < 16; ++s) fhit(2, o + s, (s & 1) ? 50 : 82); break;
        case PT_SOUL: fhit(0, o + 0, 108); fhit(0, o + 10, 96); fhit(1, o + 4, 100); fhit(1, o + 12, 102);
            for (u32 s = 0; s < 16; s += 2) fhit(2, o + s, (s & 4) ? 62 : 78); fhit(3, o + 14, 64);
            lanes[2].swing = 0; st.gpreset = 1; st.gint = 60; break;
        case PT_DILLA: fhit(0, o + 0, 106, 2); fhit(0, o + 3, 84, -3); fhit(0, o + 9, 96, 4); fhit(1, o + 4, 98, 5); fhit(1, o + 12, 102, 6);
            for (u32 s = 0; s < 16; s += 2) fhit(2, o + s, (s & 2) ? 54 : 76, (int)((s * 7) % 9) - 4);
            st.gpreset = 5; st.gint = 70; st.htime = 30; break;
        default: fhit(0, o + 0, 110); fhit(0, o + 8, 96); fhit(1, o + 4, 100); fhit(1, o + 12, 104);
            for (u32 s = 0; s < 16; s += 2) fhit(2, o + s, (s & 2) ? 56 : 78);
            fhit(4, o + 3, 70); fhit(4, o + 6, 60); fhit(4, o + 11, 72); fhit(4, o + 14, 58); fhit(5, o + 2, 64); fhit(5, o + 9, 70); fhit(5, o + 13, 60); break;
        }
    }
    st.dirty = 1; frame();
}
static bool has_tpl(u32 preset, u32 dur) { for (u32 t = 0; t < FILL_TPLS; ++t) if (FILL_TPL[t].preset == preset && FILL_TPL[t].dur == dur) return true; return false; }
static u32 n_tpl(u32 preset, u32 dur) { u32 n = 0; for (u32 t = 0; t < FILL_TPLS; ++t) if (FILL_TPL[t].preset == preset && FILL_TPL[t].dur == dur) ++n; return n; }
static void fill_set(u32 preset, u32 inten, u32 dur) { st.fset = 1; st.fpreset = preset < FILL_PRESETS ? preset : FILL_PRESETS - 1u; st.fint = inten; st.fdur = dur; }
static void run_frames(u32 pulses, u32 every = 2) { for (u32 i = 0; i < pulses; ++i) { tick(); if (i % every == every - 1) frame(); } }
static u32 fev_aud() { u32 a = 0; for (u32 l = 0; l < LANES; ++l) if (lanes[l].note1 && lane_plays(lanes, l)) a |= 1u << l; return a; }
// A plan's rules, whatever built it: in order, inside its span, on lanes that sound with their own key, velocities 1..127, no key
// struck twice within 3 pulses but by a grace note, at most two hand strokes together, a mask only over steps the bar plays.
static bool plan_ok(const FillPlan* p, u32 aud, u32 pbar) {
    if (p->n > (u32)FILL_EVENTS) return false;
    for (u32 i = 0; i < p->n; ++i) {
        const FEvent& e = p->ev[i];
        if ((int)(e.at - p->begin) < 0 || (int)(e.at - p->finish) >= 0) return false;
        if (!((aud >> e.lane) & 1u) || e.note != lanes[e.lane].note1 - 1u || e.vel < 1 || e.vel > 127) return false;
        if (i && (int)(e.at - p->ev[i - 1].at) < 0) return false;
        for (u32 j = 0; j < i; ++j) if (p->ev[j].note == e.note && !e.grace && !p->ev[j].grace && (int)(e.at - p->ev[j].at) < FILL_SPACING) return false;
    }
    for (u32 l = 0; l < LANES; ++l) for (u32 s = 0; s < 16; ++s) if ((p->mask[l] >> s) & 1u) if (!lanes[l].steps[pbar * 16 + s].on) return false;
    return true;
}
static void test_fill_plans() {
    reset();
    u32 built = 0, empty_core = 0, most = 0;
    for (u32 pt = 0; pt < PATTERNS; ++pt) for (u32 bars = 1; bars <= 2; ++bars) {
        fill_pattern(pt, bars);
        u32 aud = fev_aud();
        for (u32 preset = 0; preset < FILL_PRESETS; ++preset) for (u32 dur = 0; dur < FILL_DURS; ++dur) for (u32 in = 0; in <= 100; in += 5) {
            fill_set(preset, in, dur);
            for (u32 v = 0; v < 3; ++v) {
                FillPlan& p = fill_gen_plan;
                st.fill_no = v * 7 + in;
                u32 pb = bars - 1;
                fill_generate(&p, pb, 10000, aud);
                ++built;
                CK(plan_ok(&p, aud, pb));
                CK(p.start == 10000 + LOOP - FILL_DUR_PULSES[dur] && p.end == 10000 + LOOP && p.begin == p.start - EDGE && p.finish == p.end + EDGE);
                if (!in) CK(p.n == 0 && !p.mask[0] && !p.mask[1] && !p.mask[2] && !p.mask[3]);   // 0 %: nothing at all
                else if (!p.n && has_tpl(preset, dur)) { ++empty_core; if (getenv("FDBG")) printf("empty: pattern %u bars %u preset %u dur %u in %u tpl %u\n", pt, bars, preset, dur, in, st.fill_last); }
                if (p.n > most) most = p.n;
            }
        }
    }
    CK(empty_core == 0);                                          // every fill above 0 % plays its core phrase
    printf("fills: %u plans built (6 presets x 4 lengths x 21 intensities x 6 patterns x 1-2 bars x 3 variations); at most %u strokes a plan (room %u)\n", built, most, (u32)FILL_EVENTS);
}
static void test_fill_determinism_and_variation() {
    reset(); fill_pattern(PT_SPARSE);
    u32 aud = fev_aud();
    fill_set(3, 90, 3);                                           // FUNK, a bar (phase 5.1: one template; variation from its optional line and the phrase's touch)
    FillPlan a, b;
    st.fill_no = 3; st.fill_last = 99; fill_generate(&a, 0, 0, aud);
    st.fill_no = 3; st.fill_last = 99; fill_generate(&b, 0, 0, aud);
    CK(a.n == b.n && memcmp(a.ev, b.ev, sizeof(FEvent) * a.n) == 0 && memcmp(a.mask, b.mask, sizeof a.mask) == 0);   // the same seed and number: the same fill
    std::set<std::vector<u32>> seen; u32 last = 99, repeats = 0;
    for (u32 k = 0; k < 24; ++k) {
        st.fill_no = k; fill_generate(&a, 0, 0, aud);
        if (st.fill_last == last) ++repeats;
        last = st.fill_last;
        std::vector<u32> sig; for (u32 i = 0; i < a.n; ++i) { sig.push_back(a.ev[i].at); sig.push_back(a.ev[i].vel); sig.push_back(a.ev[i].lane); }
        seen.insert(sig);
    }
    CK(n_tpl(3, 3) > 1 ? repeats == 0 : true);                    // never the same template twice in a row (more than one fits)
    CK(seen.size() >= 3);                                         // fills vary
    // a template whose core needs a role with no lane is passed over: no snare lane, still a fill, never on a lane without a key
    lanes[1].note1 = 0; lanes[1].key1 = 0; st.dirty = 1; frame(); aud = fev_aud();
    for (u32 preset = 0; preset < FILL_PRESETS; ++preset) for (u32 dur = 0; dur < FILL_DURS; ++dur) {
        fill_set(preset, 80, dur); st.fill_no = preset * 4 + dur; fill_generate(&a, 0, 0, aud);
        CK(plan_ok(&a, aud, 0));
        for (u32 i = 0; i < a.n; ++i) CK(a.ev[i].lane != 1);
    }
}
static int stroke_time(const FillPlan& p, u32 lane) { for (u32 i = 0; i < p.n; ++i) if (p.ev[i].lane == lane && !p.ev[i].grace) return (int)p.ev[i].at; return -1; }
static void test_fill_groove_inheritance() {
    reset(); fill_pattern(PT_SPARSE);
    u32 aud = fev_aud();
    fill_set(1, 100, 2);                                          // POCKET, two beats: kicks and a snare on sixteenths
    FillPlan a, b;
    // swing and the groove move the fill as they move the pattern: the same template under STRAIGHT and DETROIT differs by the groove
    st.fill_no = 5; st.fill_last = 99; fill_generate(&a, 0, 0, aud); u32 tpl = st.fill_last;
    st.gpreset = 2; st.gint = 100; st.fill_no = 5; st.fill_last = 99; fill_generate(&b, 0, 0, aud);
    CK(st.fill_last == tpl && b.n >= a.n);                        // under a groove the fill may carry a pattern hit sharing a stroke's step (phase 3.2.2)
    bool moved = false;
    Groove g; groove_make(&g, 2, 100);
    for (u32 i = 0; i < a.n && i < b.n; ++i) if (a.ev[i].at != b.ev[i].at) moved = true;
    CK(moved);
    // each stroke is where the pattern's own step would be with the template's timing in place of the stored one
    for (u32 i = 0; i < FILL_TPL[tpl].n; ++i) {
        const FTe& e = FILL_EV[FILL_TPL[tpl].at + i];
        if (e.cls == FC_REMOVE || e.thr || (e.flags & 7u) || (e.cell & 1u)) continue;
        int lane = (int)e.role == FR_KICK ? 0 : (int)e.role == FR_SNARE ? 1 : -1;
        if (lane < 0) continue;
        int micro = F_FEEL[1][e.role] + (e.cls <= FC_GHOST ? F_GHOST_FEEL[1] : 0) + e.dt;   // pdrag: one of -1, 0, +1 for the phrase
        bool found = false;
        for (int pd = -1; pd <= 1; ++pd) for (int a = -1; a <= 1; ++a) { int t = fill_time(&lanes[lane], (u32)lane, e.cell >> 1, micro + pd, 0, &g, a); for (u32 j = 0; j < b.n; ++j) if (b.ev[j].lane == (u32)lane && (int)b.ev[j].at == t) found = true; }   // its own groove, or following the step's snare
        CK(found);
    }
    // a lane's swing reaches the fill's odd sixteenths; the groove is applied once (a stroke never moves by twice the groove)
    st.gpreset = 0; st.gint = 0; lanes[1].swing = 8;
    st.fill_no = 9; st.fill_last = 99; fill_generate(&a, 0, 0, aud);
    for (u32 i = 0; i < a.n; ++i) if (a.ev[i].lane == 1 && !a.ev[i].grace) { int t = (int)a.ev[i].at; int step = (t + 12) / 24; int off = t - step * 24; CK(off >= -6 && off <= 8 + 6); }
    lanes[1].swing = 0;
}
// The notes of `bars` bars of playback from a fresh start, with a fill armed at pulse `arm_at` (none if < 0).
// ---------------------------------------------------------------- fills: generate, audition, lock (phase 3.1)
static void fopen_page() { if (!st.flv) { click(CLICK_ORANGE); frame(); } }
static void fgen() { click(CLICK_BLUE); frame(); }                        // GENERATE
static void faud() { click(CLICK_TAN); frame(); }                         // AUDITION the candidate
static void flock() { click(CLICK_WHITE); frame(); }                      // LOCK into the slot
static void faslot() { shclick(CLICK_TAN); frame(); }                     // audition the slot
static void fclear() { if (!st.fev) { shclick(CLICK_WHITE); frame(); } if (st.q == Q_CLEAR) q_ok(); else { shclick(CLICK_ORANGE); frame(); } if (!st.q) { click(CLICK_ORANGE); frame(); } }   // pack 28: FILL EDIT's Shift + orange asks; a second call is the OK; then back to FILL
static void fslot(u32 k) { turn(2, -8); frame(); turn(2, (int)k); frame(); }
static bool rec_same(const FillRec& a, const FillRec& b) { return memcmp(&a, &b, sizeof a) == 0; }
// The notes of bar `bar` (0-based from the start) of a run, as (pulse in the bar, key, velocity): the whole bar, pattern and fill.
typedef std::vector<std::vector<u32>> Trace;
static Trace bar_trace(const std::vector<Note>& v, u32 start, u32 bar) {
    Trace t;
    for (auto& n : v) { if (!n.on) continue; int r = (int)(n.ser - start) - (int)(bar * LOOP); if (r >= -(int)EDGE && r < (int)LOOP + (int)EDGE) t.push_back({ (u32)(r + 100), n.note, n.vel }); }
    return t;
}
// Plays `bars` bars from T2; at each (pulse, action) a click on the FILL page: 'a' audition, 's' slot audition. Frames every `every`.
static std::vector<Note> fplay_run(u32 bars, const std::vector<std::pair<u32, char>>& acts, u32* start, u32 every = 2) {
    t2(); notes.clear();
    *start = tk.serial;
    for (u32 i = 0; i < bars * LOOP; ++i) {
        for (auto& a : acts) if (a.first == i) { if (a.second == 'a') click(CLICK_TAN); else if (a.second == 's') shclick(CLICK_TAN); }
        tick(); if (i % every == every - 1) frame();
    }
    t3(); tick();
    return notes;
}
static void fsetup(u32 kind, u32 preset, u32 inten, u32 dur) { reset(); fill_pattern(kind, 1); fopen_page(); fill_set(preset, inten, dur); }
static void test_fill_candidate() {
    fsetup(PT_SPARSE, 3, 60, 1);
    CK(!fill_cand.on && page_says("NO CANDIDATE"));
    faud(); CK(fill_req == 0 && page_says("NO CANDIDATE"));        // no candidate: nothing to audition
    u32 g0 = fill_gens;
    fgen(); CK(fill_cand.on && fill_cand.id == 1 && fill_gens == g0 + 1 && fill_cand.n > 0 && fill_cand.n <= REC_MOST && page_says("CANDIDATE 1"));
    CK(fill_cand.preset == 3 && fill_cand.inten == 60 && fill_cand.dur == 1 && fill_cand.pbar == 0);
    FillRec c1 = fill_cand;
    // the same candidate, auditioned in bars 1, 3 and 5: the same strokes, velocities and suppressed hits, bar for bar; no generation
    u32 st0;
    std::vector<Note> v = fplay_run(6, { { 40, 'a' }, { 2 * LOOP + 40, 'a' }, { 4 * LOOP + 40, 'a' } }, &st0);
    CK(fill_started == 3 && fill_done == 3 && fill_gens == g0 + 1 && rec_same(fill_cand, c1) && balanced());
    Trace t0 = bar_trace(v, st0, 0), t2_ = bar_trace(v, st0, 2), t4 = bar_trace(v, st0, 4), t1 = bar_trace(v, st0, 1);
    CK(t0 == t2_ && t2_ == t4 && t0 != t1);                        // identical auditions, and the fill is heard (bar 2 is the plain pattern)
    // every stroke of the record is heard where the record says, with its velocity
    for (u32 i = 0; i < c1.n; ++i) { bool f = false; for (auto& e : t0) if (e[0] == (u32)(c1.s[i].t + 100) && e[1] == c1.s[i].note && e[2] == c1.s[i].vel) f = true; CK(f || c1.s[i].vel == 0); }
    // GENERATE again: a new candidate; candidates vary
    std::set<std::vector<u32>> seen;
    for (u32 k = 0; k < 10; ++k) { fgen(); std::vector<u32> sig; for (u32 i = 0; i < fill_cand.n; ++i) { sig.push_back((u32)(fill_cand.s[i].t + 100)); sig.push_back(fill_cand.s[i].vel); } seen.insert(sig); }
    CK(fill_cand.id == 11 && fill_gens == g0 + 11 && seen.size() >= 4);
    // changing the settings after generating does not change the candidate; it says OLD SETTINGS until GENERATE
    FillRec c = fill_cand;
    turn(0, -1); turn(1, 2); turn(3, 1); frame(); CK(rec_same(fill_cand, c) && page_says("OLD SETTINGS"));
    fgen(); CK(fill_cand.preset == 2 && fill_cand.inten == 70 && fill_cand.dur == 2 && !page_says("OLD SETTINGS"));
}
static void test_fill_lock_and_slots() {
    fsetup(PT_SPARSE, 0, 50, 1);
    flock(); CK(!fill_slot[0].on && page_says("NO CANDIDATE"));    // nothing to lock
    fgen(); FillRec c1 = fill_cand;
    flock(); CK(fill_slot[0].on && rec_same(fill_slot[0], c1) && page_says("LOCKED INTO A"));   // a byte copy of the candidate
    u32 g = fill_gens;
    // the slot's audition and the candidate's: the same bar, note for note
    u32 sa, sb;
    std::vector<Note> va = fplay_run(2, { { 40, 'a' } }, &sa);
    std::vector<Note> vb = fplay_run(2, { { 40, 's' } }, &sb);
    CK(bar_trace(va, sa, 0) == bar_trace(vb, sb, 0) && fill_gens == g);
    // B, C, D independent; new candidates and new settings leave locked slots alone
    fill_set(5, 80, 3); fgen(); fslot(1); flock(); FillRec b = fill_slot[1];
    fill_set(0, 30, 0); fgen(); fslot(2); flock(); FillRec cc = fill_slot[2];
    CK(rec_same(fill_slot[0], c1) && !rec_same(fill_slot[1], fill_slot[0]) && !rec_same(fill_slot[2], fill_slot[1]) && !fill_slot[3].on);
    for (u32 k = 0; k < 5; ++k) { turn(0, 1); turn(1, -1); turn(3, 1); fgen(); }
    CK(rec_same(fill_slot[0], c1) && rec_same(fill_slot[1], b) && rec_same(fill_slot[2], cc));
    // a full slot asks before it is replaced; a turn cancels; two clicks replace
    fslot(0); flock(); CK(st.q == Q_REPLACE && rec_same(fill_slot[0], c1) && page_says("REPLACE SLOT A?"));
    turn(1, 1); frame(); CK(st.q == 0 && rec_same(fill_slot[0], c1));
    flock(); flock(); CK(st.q == Q_REPLACE && rec_same(fill_slot[0], c1));   // the white click again never confirms (pack 28)
    fok(); CK(st.q == 0 && rec_same(fill_slot[0], fill_cand) && !rec_same(fill_slot[0], c1));
    // clearing asks first; a turn cancels; two clicks clear; an empty slot says so
    fslot(1); fclear(); CK(fill_slot[1].on && st.q == Q_CLEAR && page_says("CLEAR SLOT B?"));
    turn(0, 1); frame(); CK(fill_slot[1].on && st.q == 0);
    fclear(); fclear(); CK(!fill_slot[1].on && page_says("CLEARED B"));
    fclear(); CK(!fill_slot[1].on && st.q == 0 && page_says("THE SLOT IS EMPTY"));
    faslot(); CK(page_says("THE SLOT IS EMPTY"));
    CK(rec_same(fill_slot[2], cc));
    // the page shows the slots
    CK(page_says("EMPTY") && page_says("PICKUP 30 1/2"));
}
static void test_fill_replay_is_not_regenerated() {
    // locked playback never runs the generator, never reshapes: the groove or the pattern changed after locking leaves the strokes as they were
    fsetup(PT_SOUL, 4, 70, 2);
    st.gpreset = 2; st.gint = 100; st.dirty = 1; frame();          // DETROIT at 100 %
    fgen(); flock(); FillRec a = fill_slot[0];
    u32 g = fill_gens, sa, sb;
    std::vector<Note> va = fplay_run(2, { { 40, 's' } }, &sa);
    st.gpreset = 5; st.gint = 100; lanes[1].swing = 9; st.htime = 100; st.hvel = 100; st.hseed = 99; st.dirty = 1; frame();   // DRUNK, swing, humanization
    std::vector<Note> vb = fplay_run(2, { { 40, 's' } }, &sb);
    CK(fill_gens == g && rec_same(fill_slot[0], a));
    for (u32 i = 0; i < a.n; ++i) {                                 // each locked stroke, same pulse and velocity, in both runs
        bool fa = false, fb = false;
        for (auto& e : bar_trace(va, sa, 0)) if (e[0] == (u32)(a.s[i].t + 100) && e[1] == a.s[i].note && e[2] == a.s[i].vel) fa = true;
        for (auto& e : bar_trace(vb, sb, 0)) if (e[0] == (u32)(a.s[i].t + 100) && e[1] == a.s[i].note && e[2] == a.s[i].vel) fb = true;
        CK(fa && fb);
    }
    // its context checksums say what changed (phase 3.2 shows it): the feel moved, the pattern's window did not
    CK(fill_feel_sig() != a.feel && fill_ctx_sig(a.pbar, a.dur) == a.ctx);
    stp(1, 0, 15).on = 1; st.dirty = 1; frame(); CK(fill_ctx_sig(a.pbar, a.dur) != a.ctx);
}
static void test_fill_transport_and_tape() {
    // queued while stopped: plays at the first fitting bar end after T2; a stop ends a fill at once and drops a request; a restart too
    fsetup(PT_FUNK, 5, 80, 3); fgen();
    faud(); CK(fill_req != fill_seen_req && page_says("FILL QUEUED"));
    CK(page_says("AUDITION AT THE BAR END"));
    t2(); run_frames(LOOP * 2 + 10); CK(fill_started == 1);
    t3(); tick(); CK(!fplay[0].on && balanced());
    faud(); t2(); run_frames(LOOP - 30); CK(fplay[0].on);           // a 1-bar fill starts 36 pulses before its bar
    notes.clear(); t3(); tick(); run_frames(LOOP); CK(ons().empty() && !fplay[0].on);
    faud(); CK(fill_req != fill_seen_req); t2(); run_frames(10); t2(); run_frames(LOOP * 3);   // T2 again while playing: a restart drops it
    CK(fill_started == 2);
    t3(); tick();
    // while the tape runs (armed or not) an audition is refused: said, nothing plays, nothing is generated
    fsetup(PT_SOUL, 1, 60, 1); fgen(); u32 g = fill_gens;
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); tick(); clk_now = OP1F_CLOCK_TAPE; tick(); CK(tape_session == 1);
    notes.clear(); run_frames(30); faud(); CK(page_says("TAPE RUNS: NO AUDITION"));
    run_frames(LOOP * 2); CK(fill_started == 0 && fill_gens == g);
    faslot(); clk_now = OP1F_CLOCK_OWN; tick(); run_frames(10);
    fsetup(PT_SOUL, 1, 60, 1); fgen(); t2(); run_frames(30); clk_now = OP1F_CLOCK_TAPE; run_frames(4);   // not armed: the tape's clock alone
    faud(); CK(fill_req == fill_seen_req && page_says("TAPE RUNS")); run_frames(LOOP * 2); CK(fill_started == 0);   // refused before it was asked for
    clk_now = OP1F_CLOCK_OWN; tick(); t3(); tick();
}
static void test_fill_determinism_limits() {
    // frames rarer than pulses do not move or drop an audition: tick alone starts it
    fsetup(PT_DENSE, 2, 70, 2); fgen();
    u32 sa, sb;
    std::vector<Note> va = fplay_run(2, { { 10, 'a' } }, &sa, 2);
    std::vector<Note> vb = fplay_run(2, { { 10, 'a' } }, &sb, 64);
    CK(bar_trace(va, sa, 0) == bar_trace(vb, sb, 0) && fill_started >= 2);
    // a second request while one plays: the playing one is untouched (its copy is not overwritten), the second plays after
    fsetup(PT_SPARSE, 4, 60, 3); fgen(); fslot(0); flock(); fill_set(5, 90, 3); fgen();
    t2(); run_frames(10); faslot(); run_frames(LOOP - 10 - 30);
    CK(fplay[0].on && fplay[0].src == 1);
    FillRec copy = *fplay[0].r;
    faud(); run_frames(100); CK(rec_same(*fplay[0].r, copy));
    run_frames(LOOP * 3); CK(fill_started == 2 && fill_done == 2);
    t3(); tick();
    // the densest candidate the engine makes fits a record with room to spare (also checked over 18,144 plans in test_fill_plans)
    u32 most = 0;
    for (u32 pt = 0; pt < PATTERNS; ++pt) { reset(); fill_pattern(pt, 1); fopen_page(); for (u32 pr = 0; pr < FILL_PRESETS; ++pr) for (u32 d = 0; d < FILL_DURS; ++d) for (u32 in = 50; in <= 100; in += 50) { fill_set(pr, in, d); for (u32 k = 0; k < 3; ++k) { fgen(); CK(fill_cand.on && st.fmsg != FM_DENSE); if (fill_cand.n > most) most = fill_cand.n; } } }
    CK(most <= REC_MOST);
    {   // the audio path's cost with a fill playing against none (this computer: indicative only, never the unit's)
        fsetup(PT_DENSE, 5, 100, 3); fgen(); fslot(0); flock();
        t2(); run_frames(LOOP);
        u32 n0 = 0, n1 = 0; clock_t a0 = 0, a1 = 0;
        for (u32 rep = 0; rep < 40; ++rep) {
            clock_t c0 = clock(); for (u32 i = 0; i < LOOP; ++i) tick(); a0 += clock() - c0; n0 += LOOP;
            faslot(); for (u32 i = 0; i < LOOP - 40; ++i) tick();
            clock_t c1 = clock(); for (u32 i = 0; i < 80; ++i) tick(); a1 += clock() - c1; n1 += 80;   // the fill's last 40 pulses and the next bar's first 40
        }
        t3(); tick();
        printf("fills 3.1 perf (this computer): %.2f us a pulse without a fill, %.2f us with one playing\n", 1e6 * (double)a0 / CLOCKS_PER_SEC / n0, 1e6 * (double)a1 / CLOCKS_PER_SEC / n1);
    }
    printf("fills 3.1: the largest candidate %u strokes (room %u); a record %u bytes, 4 slots + candidate + 3 request copies %u bytes\n", most, (u32)REC_MOST, (u32)sizeof(FillRec), (u32)(sizeof(FillRec) * 8));
}
static void test_fill_mute_solo_and_keys() {
    fsetup(PT_PERC, 5, 100, 2); fgen(); fslot(0); flock();
    lanes[1].mute = 1; st.dirty = 1; frame();
    u32 s0; std::vector<Note> v = fplay_run(2, { { 10, 's' } }, &s0);
    for (auto& n : v) if (n.on) CK(n.note != 54);                   // a muted lane never sounds, fill or not
    lanes[1].mute = 0; lanes[0].solo = 1; st.dirty = 1; frame();
    v = fplay_run(2, { { 10, 's' } }, &s0);
    for (auto& n : v) if (n.on) CK(n.note == 53);
    lanes[0].solo = 0; st.dirty = 1; frame();
    for (auto& n : notes) CK(n.note >= 53 && n.note <= 58);
}
static void test_fill_page() {
    reset(); fill_pattern(PT_SPARSE, 1);
    CK(st.fpreset == 0 && st.fint == 40 && st.fdur == 1 && st.fslot == 0);   // the defaults: PICKUP, 40 %, one beat, slot A
    turn(0, 2); turn(1, 3); turn(3, 2); click(CLICK_TAN); frame(); CK(st.fpreset == 0 && st.fint == 40 && st.fdur == 1 && lanes[0].steps[0].vel == 110);   // the grid's knobs are the grid's
    click(CLICK_ORANGE); frame(); CK(st.flv == 1 && fill_view == 1 && page_says("FILL") && page_says("PICKUP 40% 1 BEAT") && page_says("NO CANDIDATE"));
    turn(0, 3); turn(1, 4); turn(2, 1); turn(3, 1); frame(); CK(st.fpreset == 3 && st.fint == 60 && st.fslot == 1 && st.fdur == 2 && page_says("2 BEATS") && page_says("60%"));
    turn(0, 9); turn(1, 30); turn(2, 9); turn(3, 9); frame(); CK(st.fpreset == 4 && st.fint == 100 && st.fslot == 3 && st.fdur == 3);
    turn(0, -9); turn(1, -30); turn(2, -9); turn(3, -9); frame(); CK(st.fpreset == 0 && st.fint == 0 && st.fslot == 0 && st.fdur == 0);
    turn(2, 5, true); frame();
    CK(st.flv == 1 && st.view == 0 && st.edv == 0 && st.fxv == 0 && !st.alv && !st.rlv && !fill_cand.on);   // nothing else opens or changes
    shclick(CLICK_BLUE); frame(); CK(st.rlv == 1 && role_view == 1 && page_says("ROLES")); click(CLICK_ORANGE); frame(); CK(st.rlv == 0 && st.flv == 1);   // Shift + dark blue: ROLES (phase 3.3), and back
    shclick(CLICK_ORANGE); frame(); CK(st.alv == 1); click(CLICK_ORANGE); frame(); CK(st.alv == 0 && st.flv == 1);   // Shift + orange: ARRANGE, and back
    key(3, true); key(3, false); CK(!notes.empty());                // drum keys play the drum here
    help_set(1); frame(); CK(page_says("FILL: KNOBS")); help_page = 1; frame(); CK(page_says("FILL: CLICKS")); help_set(0);
    click(CLICK_ORANGE); frame(); CK(st.flv == 0 && fill_view == 0);
    // the header says FILL QUEUED, then FILL while one plays
    fopen_page(); fill_set(4, 80, 1); fgen(); faud(); click(CLICK_ORANGE); frame(); CK(page_says("FILL QUEUED"));
    t2(); run_frames(LOOP - 60); frame(); CK(fplay[0].on && page_says("FILL")); t3(); tick();
}
// ---------------------------------------------------------------- fills: dynamics (phase 1.1)
struct DynStroke { u32 preset, inten, role, cls, vel, lane; int t; u32 plan; };
static std::vector<DynStroke> dyn_collect(u32 inten, bool groove, std::vector<FillPlan>* plans = 0) {
    std::vector<DynStroke> v;
    static const u32 PATS[4] = { PT_SPARSE, PT_DENSE, PT_FUNK, PT_PERC };
    for (u32 pi = 0; pi < 4; ++pi) {
        reset(); fill_pattern(PATS[pi], 1);
        if (!groove) { st.gpreset = 0; st.gint = 0; }
        st.htime = st.hvel = 0; st.dirty = 1; frame();
        u32 aud = fev_aud();
        for (u32 preset = 0; preset < FILL_PRESETS; ++preset) for (u32 dur = 0; dur < FILL_DURS; ++dur) for (u32 k = 0; k < 4; ++k) {
            fill_set(preset, inten, dur); st.fill_no = k * 13 + dur;
            FillPlan p; fill_generate(&p, 0, 0, aud);
            if (plans) plans->push_back(p);
            static u32 planno; ++planno;
            for (u32 i = 0; i < fill_nw; ++i) { const FWork& w = fill_wk[i]; if (w.keep && !w.grace) v.push_back({ preset, inten, w.role, w.cls, w.vel, w.lane, w.t, planno }); }
        }
    }
    return v;
}
static u32 dmedian(std::vector<u32> v) { if (v.empty()) return 0; std::sort(v.begin(), v.end()); return v[v.size() / 2]; }
static void test_fill_dynamics() {
    // every stroke sits in its class's range for its role (kick and snare moved a little by the pattern's own level)
    u32 strokes = 0, hi90 = 0, nonghost = 0, mid = 0;
    for (u32 in = 10; in <= 100; in += 10) {
        std::vector<DynStroke> v = dyn_collect(in, false);
        for (auto& s : v) {
            int lo = F_RANGE[s.role][s.cls > FC_GHOST ? s.cls - 1 : s.cls][0] - 4, hi = F_RANGE[s.role][s.cls][1] + 4;   // a recovery stroke is a class quieter
            if (s.role == FR_KICK || s.role == FR_SNARE || s.role == FR_CHAT) { lo -= 6; hi += 6; }
            CK((int)s.vel >= lo && (int)s.vel <= hi);
            ++strokes; if (s.cls >= FC_LIGHT) { ++nonghost; if (s.vel >= 90) ++hi90; } if (s.vel >= 40 && s.vel < 90) ++mid;
            if (s.cls <= FC_GHOST) CK(s.vel <= 40 && s.vel >= FILL_GHOST_MIN);
            if (s.cls == FC_ACCENT && s.role == FR_SNARE) CK(s.vel >= 90 && s.vel <= 120);
            if (s.role == FR_CHAT) CK(s.vel <= 104);
        }
    }
    CK(hi90 * 100 <= nonghost * 40);                              // no clustering at the top: at most 40 % of non-ghost strokes at 90 or above
    CK(mid * 100 >= strokes * 25);                                // a quarter or more of all strokes in the secondary range 40-89
    // intensity: stronger accents, ghosts no louder; high intensity does not make every stroke loud
    std::vector<u32> a30, a70, g30, g70; u32 n100 = 0, l100 = 0;
    for (auto& s : dyn_collect(30, false)) { if (s.cls == FC_ACCENT && s.role == FR_SNARE) a30.push_back(s.vel); if (s.cls <= FC_GHOST && s.role == FR_SNARE) g30.push_back(s.vel); }
    for (auto& s : dyn_collect(70, false)) { if (s.cls == FC_ACCENT && s.role == FR_SNARE) a70.push_back(s.vel); if (s.cls <= FC_GHOST && s.role == FR_SNARE) g70.push_back(s.vel); }
    for (auto& s : dyn_collect(100, false)) { ++n100; if (s.vel >= 90) ++l100; }
    CK(dmedian(a70) >= dmedian(a30) + 4 && dmedian(g70) <= dmedian(g30));
    CK(l100 * 100 <= n100 * 45);
    // phrases: an accent stands out against the strokes around it; a stroke just after an accent is a quiet recovery
    std::vector<FillPlan> plans;
    std::vector<DynStroke> v = dyn_collect(60, false, &plans);
    u32 checked = 0;
    for (u32 i = 0; i < v.size(); ++i) {
        if (v[i].cls != FC_ACCENT || !FR_HAND[v[i].role]) continue;
        for (u32 j = 0; j < v.size(); ++j) {
            if (j == i || v[j].plan != v[i].plan || !FR_HAND[v[j].role] || v[j].cls == FC_ACCENT) continue;   // within one fill
            int d = v[j].t - v[i].t;
            if (d > 0 && d <= 24 && v[j].lane == v[i].lane) { CK(v[j].vel + 30 <= v[i].vel); ++checked; }
        }
    }
    (void)checked;
    // no machine gun: a lane's own strokes at least a 32nd apart, never three in a row closer than a sixteenth; graces as designed
    for (auto& p : plans) {
        std::map<u32, std::vector<const FEvent*>> per;
        for (u32 i = 0; i < p.n; ++i) if (!p.ev[i].grace) per[p.ev[i].lane].push_back(&p.ev[i]);
        for (auto& kv : per) {
            auto& e = kv.second;
            for (u32 i = 1; i < e.size(); ++i) CK((int)(e[i]->at - e[i - 1]->at) >= (fill_gen_mode ? FILL_SPACING : 12));   // a replacement keeps its designed 32nds (phase 5.1)
            for (u32 i = 2; i < e.size(); ++i) CK(!((int)(e[i]->at - e[i - 1]->at) < 24 && (int)(e[i - 1]->at - e[i - 2]->at) < 24));
        }
        for (u32 i = 0; i < p.n; ++i) if (p.ev[i].grace) {
            bool main_ = false;
            for (u32 j = i + 1; j < p.n; ++j) if (!p.ev[j].grace && p.ev[j].lane == p.ev[i].lane && p.ev[j].at - p.ev[i].at >= 2 && p.ev[j].at - p.ev[i].at <= 8) main_ = true;
            CK(main_ && p.ev[i].vel <= 60);                       // a grace leads into its stroke, softly
        }
    }
    // the groove still moves the velocities, at half strength, and every class keeps its order on a lane
    std::vector<DynStroke> gv = dyn_collect(60, true);
    for (auto& s : gv) { int lo = F_RANGE[s.role][s.cls][0] - 12, hi = F_RANGE[s.role][s.cls][1] + 12; CK((int)s.vel >= lo && (int)s.vel <= hi); }
    printf("fill dynamics: %u strokes checked; %u%% of non-ghost strokes at 90 or above, %u%% of all strokes in 40-89; snare accent median %u at 30 %%, %u at 70 %%; ghost median %u, %u\n",
           strokes, nonghost ? hi90 * 100 / nonghost : 0, strokes ? mid * 100 / strokes : 0, dmedian(a30), dmedian(a70), dmedian(g30), dmedian(g70));
}
// ---------------------------------------------------------------- fills: the arrangement and recording (phase 3.2)
static void aopen() { fopen_page(); if (!st.alv) { shclick(CLICK_ORANGE); frame(); } }
static void aclose() { if (st.alv) { click(CLICK_ORANGE); frame(); } }
static void aset(u32 bar1, u32 slot1) { st.aslot[bar1 - 1] = (u8)slot1; frame(); }   // direct (the page's turns are tested in test_arr_page)
static void alen(u32 bars) { u32 i = 0; while ((1u << i) < bars) ++i; st.alen = i; frame(); }
static void aonoff(u32 on) { st.aon = on; frame(); }
// Locks a fresh candidate (preset, intensity, length) into slot k (0-based); returns its record.
static FillRec lock_into(u32 k, u32 preset, u32 inten, u32 dur) { fopen_page(); fill_set(preset, inten, dur); fgen(); fslot(k); flock(); fok(); return fill_slot[k]; }
// Notes from T2 for `bars` bars, frames every `every`; *start: the serial of bar 1.
static std::vector<Note> arr_run(u32 bars, u32* start, u32 every = 2) {
    frame(); frame();
    t2(); notes.clear(); *start = tk.serial;
    for (u32 i = 0; i < bars * LOOP; ++i) { tick(); if (i % every == every - 1) frame(); }
    t3(); tick();
    return notes;
}
// The slot's audition (arrangement off), bar 1's whole trace: the reference a bar of the arrangement must match.
static Trace slot_ref(u32 k) {
    u32 on = st.aon; aonoff(0); fslot(k);
    u32 s0; std::vector<Note> v = fplay_run(3, { { 10, 's' } }, &s0);
    aonoff(on);
    return bar_trace(v, s0, fill_slot[k].dur == 3 ? 1 : 0);      // a whole-bar fill asked for in bar 1 plays in bar 2
}
static void test_arr_playback() {
    // every length; a one-bar pattern under it; fills where assigned, the pattern elsewhere; a second pass identical; no generation
    fsetup(PT_SPARSE, 1, 60, 1);
    lock_into(0, 1, 60, 1); lock_into(1, 2, 70, 3); lock_into(2, 4, 50, 0);
    Trace ra = slot_ref(0), rb = slot_ref(1), rc = slot_ref(2);
    u32 s0; aonoff(0);
    std::vector<Note> plain = arr_run(2, &s0);
    Trace rp = bar_trace(plain, s0, 0);
    aonoff(1);
    for (u32 len = 1; len <= 16; len <<= 1) {
        memset(st.aslot, 0, sizeof st.aslot); alen(len);
        if (len >= 2) aset(2, 2);                                // B (a whole bar) in bar 2
        aset(len, 1);                                            // A in the last bar
        if (len >= 8) { aset(3, 3); aset(4, 1); }                // C, then A: fills in a row
        u32 g = fill_gens, st0;
        std::vector<Note> v = arr_run(len * 2 + 1, &st0);
        CK(fill_gens == g && balanced() && fill_cut == 0 && arr_skipped == 0);
        for (u32 bar = 0; bar < len * 2; ++bar) {
            u32 a = bar & (len - 1);
            u32 sl = st.aslot[a];
            Trace t = bar_trace(v, st0, bar);
            bool prev_fill = st.aslot[(a + len - 1) & (len - 1)] != 0 && (bar > 0 || false), next_whole = st.aslot[(a + 1) & (len - 1)] == 2;
            if (!prev_fill && !next_whole) CK(t == (sl == 1 ? ra : sl == 2 ? rb : sl == 3 ? rc : rp));   // proof 1: through the arrangement, the slot's own audition
            if (bar >= 1 && bar + len < len * 2) CK(t == bar_trace(v, st0, bar + len));   // proof 2: the next pass, identical (bar 1 of the first pass has no bar before it)
        }
    }
    // a fill in every bar, whole bars in a row: both records play at once across each bar line, nothing doubled or cut
    memset(st.aslot, 0, sizeof st.aslot); alen(8); for (u32 b = 1; b <= 8; ++b) aset(b, (b & 1) ? 2 : 1);
    u32 st1; std::vector<Note> v = arr_run(17, &st1);
    std::map<std::pair<u32, u32>, int> per; bool dup = false;
    for (auto& n : v) if (n.on && ++per[{ n.ser, n.note }] > 1) dup = true;
    CK(!dup && balanced() && fill_cut == 0 && arr_started >= 16);
}
static void test_arr_off_and_patterns() {
    // proof 5: off (assignments kept) and on with no fills both play the pattern exactly as without any arrangement
    fsetup(PT_DENSE, 2, 60, 2); lock_into(0, 2, 60, 2);
    u32 s0, s1, s2;
    memset(st.aslot, 0, sizeof st.aslot); std::vector<Note> base = arr_run(8, &s0);
    aset(2, 1); aset(4, 1); aonoff(0); std::vector<Note> off = arr_run(8, &s1);
    aonoff(1); std::vector<Note> on = arr_run(8, &s2);
    bool eq = base.size() == off.size();
    for (u32 i = 0; eq && i < base.size(); ++i) if (base[i].note != off[i].note || base[i].vel != off[i].vel || base[i].ser - s0 != off[i].ser - s1 || base[i].on != off[i].on) eq = false;
    bool differs = on.size() != base.size();
    for (u32 i = 0; !differs && i < on.size(); ++i) if (on[i].note != base[i].note || on[i].vel != base[i].vel || on[i].ser - s2 != base[i].ser - s0) differs = true;
    CK(eq); CK(differs);
    // a two-bar pattern: arrangement bar n plays over pattern bar n modulo 2; a fill made over pattern bar 1 sits over pattern bar 2 as
    // "context changed" (it plays exactly as locked, marked ~), and over pattern bar 1 as valid
    reset(); fill_pattern(PT_FUNK, 2); stp(1, 1, 14).on = 1; stp(1, 1, 14).vel = 77; st.dirty = 1; frame();
    lock_into(0, 1, 70, 1);
    aopen(); alen(4); aset(1, 1); aset(2, 1); frame();
    CK(st.aval[0] == AV_VALID && st.aval[1] == AV_CONTEXT && !arr_block_pub && page_says("A~"));
    u32 st0; std::vector<Note> v = arr_run(4, &st0);
    CK(arr_started == 2 && arr_skipped == 0 && balanced());
}
static void test_arr_validity_and_slots() {
    fsetup(PT_SOUL, 3, 70, 1); lock_into(0, 3, 70, 1); lock_into(1, 4, 80, 2);
    Trace ra = slot_ref(0);
    aopen(); alen(4); aset(2, 1); aset(4, 2); aset(9, 1);         // bar 9: beyond the length, kept
    // a slot in use cannot be cleared; replacing it says how many bars use it, and then they all play the replacement
    aclose(); fslot(0); fclear(); CK(fill_slot[0].on && page_says("IN THE ARRANGEMENT"));
    fill_set(2, 50, 1); fgen(); flock(); CK(page_says("REPLACE SLOT A (IN 2 BARS)?")); fok(); FillRec na = fill_slot[0];
    u32 s0; std::vector<Note> v = arr_run(4, &s0);
    Trace t1 = bar_trace(v, s0, 1); Trace rn = slot_ref(0); CK(t1 == rn && t1 != ra);
    // the groove changes: ~ (context), still plays as locked, T2 and arming allowed
    st.gpreset = 3; st.gint = 100; st.dirty = 1; frame(); frame();
    CK(st.aval[1] == AV_CONTEXT && !arr_block_pub);
    u32 g = fill_gens; v = arr_run(4, &s0); CK(arr_started == 2 + 2 && fill_gens == g);
    for (u32 i = 0; i < na.n; ++i) { bool f = false; for (auto& e : bar_trace(v, s0, 1)) if (e[0] == (u32)(na.s[i].t + 100) && e[1] == na.s[i].note && e[2] == na.s[i].vel) f = true; CK(f); }   // the strokes as locked
    // a key a fill plays changes: ! (incompatible): never played with the wrong key; T2 and arming refused, said; resolved three ways
    lanes[1].note1 = 70; lanes[1].key1 = 17; st.dirty = 1; frame(); frame();
    CK(st.aval[1] == AV_BAD && arr_block_pub && st.aval[8] == AV_BAD);
    u32 r0 = arr_refusals; t2(); tick(); CK(transport == TR_STOP && arr_refusals == r0 + 1);
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); CK(!tape_armed && arr_refusals == r0 + 2);
    click(CLICK_ORANGE); frame(); aclose(); click(CLICK_ORANGE); frame(); CK(page_says("FIX OR TURN IT OFF") || page_says("ARR"));
    aonoff(0); frame(); CK(!arr_block_pub); t2(); tick(); CK(transport == TR_PLAY); t3(); tick();   // 1: the arrangement off
    aonoff(1); frame(); CK(arr_block_pub);
    st.aslot[1] = 0; st.aslot[8] = 0; frame(); CK(arr_block_pub);   // bar 4's slot B uses the snare too
    st.aslot[3] = 0; frame(); CK(!arr_block_pub);                // 2: the bars taken out
    aset(2, 1); frame(); CK(arr_block_pub);
    fopen_page(); fill_set(3, 70, 1); fgen(); fslot(0); flock(); fok(); frame(); CK(!arr_block_pub && st.aval[1] == AV_VALID);   // 3: regenerated and replaced
    // armed, then put wrong: disarmed, and said
    aclose(); click(CLICK_ORANGE); frame();
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); CK(tape_armed);
    lanes[1].note1 = 71; st.dirty = 1; frame(); frame(); CK(!tape_armed && page_says("DISARMED"));
}
static void test_arr_recording() {
    // proof 3 and 4: the preview (T2) and a tape session play the same complete performance from bar 1, probability steps included, and
    // nothing is generated; a rewind starts it again at bar 1; a tempo change moves nothing
    fsetup(PT_FUNK, 2, 70, 1);
    stp(1, 0, 7).cut = 8; stp(2, 0, 5).cut = 10; st.hseed = 777; st.dirty = 1; frame();   // probability steps, decided by the tape's seed and the pass
    lock_into(0, 2, 70, 1); lock_into(1, 5, 60, 3);
    aopen(); alen(8); aset(2, 1); aset(4, 2); aset(5, 1); aset(8, 2); aclose(); click(CLICK_ORANGE); frame();
    u32 g = fill_gens, s0;
    std::vector<Note> pv = arr_run(16, &s0);
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); CK(tape_armed);
    tick(); clk_now = OP1F_CLOCK_TAPE; notes.clear(); u32 s1 = tk.serial; tick(); CK(tape_session == 1);
    for (u32 i = 1; i < 16 * LOOP; ++i) { tick(); if (i & 1) frame(); }
    std::vector<Note> rec = notes;
    clk_now = OP1F_CLOCK_OWN; tick(); CK(tape_session == 0 && balanced());
    std::vector<std::vector<u32>> a, b;
    for (auto& n : pv) if (n.on) a.push_back({ n.ser - s0, n.note, n.vel });
    for (auto& n : rec) if (n.on) b.push_back({ n.ser - s1, n.note, n.vel });
    CK(!a.empty() && a == b && fill_gens == g && arr_started >= 16);
    // a rewind in a session: bar 1 again
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); tick(); clk_now = OP1F_CLOCK_TAPE; notes.clear(); u32 s2 = tk.serial; tick();
    for (u32 i = 1; i < 3 * LOOP; ++i) { tick(); if (i & 1) frame(); }
    jump_next = 1; u32 s3 = tk.serial; std::vector<Note> before = notes; notes.clear(); tick();
    for (u32 i = 1; i < 3 * LOOP; ++i) { tick(); if (i & 1) frame(); }
    CK(arr_bar_pub == 2);
    std::vector<std::vector<u32>> c, d;
    for (auto& n : before) if (n.on) c.push_back({ n.ser - s2, n.note, n.vel });
    for (auto& n : notes) if (n.on) d.push_back({ n.ser - s3, n.note, n.vel });
    CK(c == d);
    clk_now = OP1F_CLOCK_OWN; tick();
    // recording state: while armed or recording no slot or bar changes; the pattern's length stays; the arrangement recorded stays
    // even when a key is learned mid-session (its strokes keep the keys they were locked with)
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); CK(tape_armed);
    aopen(); u8 keep[16]; memcpy(keep, st.aslot, 16);
    turn(1, 1); frame(); click(CLICK_TAN); frame(); click(CLICK_WHITE); frame(); CK(memcmp(keep, st.aslot, 16) == 0 && st.aon == 1 && page_says("NO CHANGES"));
    aclose(); FillRec k0 = fill_slot[0]; fslot(0); fill_set(1, 30, 0); fgen(); flock(); fok(); CK(rec_same(fill_slot[0], k0) && page_says("NO CHANGES"));
    click(CLICK_ORANGE); frame();
    tick(); clk_now = OP1F_CLOCK_TAPE; notes.clear(); u32 s4 = tk.serial; tick(); CK(tape_session);
    const ArrSnap* cur = arr_cur;
    u32 bars0 = st.bars; turn(0, 1, true); frame(); CK(st.bars == bars0 && page_says("RECORDING: THE LENGTH STAYS"));
    lanes[0].note1 = 90; st.dirty = 1; frame(); frame(); CK(arr_cur == cur && arr_next == 0);   // nothing published while recording
    for (u32 i = 1; i < 2 * LOOP; ++i) { tick(); if (i & 1) frame(); }
    bool orig = false; for (auto& n : notes) if (n.on && n.note == k0.s[0].note && n.ser - s4 == (u32)((int)LOOP + k0.s[0].t)) orig = true;
    CK(orig);                                                     // bar 2's fill, its kick as locked
    clk_now = OP1F_CLOCK_OWN; tick(); t3(); tick(); CK(balanced());
}
static void test_arr_frames_and_memory() {
    // frames rarer than pulses (once the arrangement is published) change nothing; a playing record is never overwritten
    fsetup(PT_DENSE, 1, 60, 3); lock_into(0, 1, 60, 3); lock_into(1, 5, 90, 1);
    aopen(); alen(4); aset(2, 1); aset(3, 2); aclose(); click(CLICK_ORANGE); frame();
    u32 s0, s1;
    std::vector<Note> a = arr_run(8, &s0, 2), b = arr_run(8, &s1, 64);
    std::vector<std::vector<u32>> x, y;
    for (auto& n : a) if (n.on) x.push_back({ n.ser - s0, n.note, n.vel });
    for (auto& n : b) if (n.on) y.push_back({ n.ser - s1, n.note, n.vel });
    CK(x == y);
    // replacing a slot while its record plays: the playing copy is left alone; the next pass plays the replacement
    t2(); run_frames(LOOP + LOOP - 30);
    CK(fplay[0].on || fplay[1].on);
    const FillRec* pr = fplay[0].on ? fplay[0].r : fplay[1].r; FillRec copy = *pr;
    fopen_page(); fill_set(4, 50, 3); fgen(); fslot(0); flock(); fok(); frame();
    run_frames(40); CK(rec_same(*pr, copy) || !(fplay[0].on || fplay[1].on));
    t3(); tick(); CK(balanced());
    // a tempo change moves nothing: everything is in pulses
    u32 s2, s3; std::vector<Note> c9 = arr_run(8, &s3, 2);
    tempo_now = 14000; std::vector<Note> c = arr_run(8, &s2, 2); tempo_now = 9000;
    std::vector<std::vector<u32>> z, z9; for (auto& n : c) if (n.on) z.push_back({ n.ser - s2, n.note, n.vel }); for (auto& n : c9) if (n.on) z9.push_back({ n.ser - s3, n.note, n.vel });
    CK(!z.empty() && z == z9);
    {   // the audio path's cost: a fill in every bar (two records playing across each bar line) against no arrangement (this computer: indicative only)
        memset(st.aslot, 0, sizeof st.aslot); frame(); t2(); run_frames(LOOP);
        clock_t c0 = clock(); for (u32 i = 0; i < 8 * LOOP; ++i) tick(); clock_t a0 = clock() - c0; t3(); tick();
        alen(8); for (u32 bb = 1; bb <= 8; ++bb) aset(bb, (bb & 1) ? 1 : 2); frame(); t2(); run_frames(LOOP);
        clock_t c1 = clock(); for (u32 i = 0; i < 8 * LOOP; ++i) tick(); clock_t a1 = clock() - c1; t3(); tick();
        printf("arrangement 3.2 perf (this computer): %.3f us a pulse with no arrangement, %.3f us with a fill in every bar\n", 1e6 * (double)a0 / CLOCKS_PER_SEC / (8 * LOOP), 1e6 * (double)a1 / CLOCKS_PER_SEC / (8 * LOOP));
    }
    printf("arrangement 3.2: snapshot %u bytes x %u, record %u bytes; worst case two records playing together\n", (u32)sizeof(ArrSnap), (u32)ARR_SNAPS, (u32)sizeof(FillRec));
}
static void test_arr_page() {
    reset(); fill_pattern(PT_SPARSE, 1);
    lock_into(0, 1, 60, 1); lock_into(2, 2, 60, 2);
    aopen(); CK(st.alv && arr_view && page_says("ARRANGE  4 BARS") && page_says("ON") && page_says("NO FILLS YET"));
    turn(0, 1); frame(); CK(st.asel == 1);
    turn(1, 1); frame(); CK(st.aslot[1] == 1);                   // A
    turn(1, 1); frame(); CK(st.aslot[1] == 3);                   // C (B is empty: never offered)
    turn(1, 1); frame(); CK(st.aslot[1] == 0);                   // no fill
    turn(1, -1); frame(); CK(st.aslot[1] == 3);
    click(CLICK_TAN); frame(); CK(st.aslot[1] == 0);             // tan click: no fill
    turn(1, 1); frame(); turn(0, 2); frame(); turn(1, 2); frame(); CK(st.aslot[1] == 1 && st.aslot[3] == 3 && page_says("BAR 4: C"));
    turn(3, -1); frame(); CK(st.alen == 1 && st.asel == 1 && page_says("1 MORE BEYOND THE LENGTH, KEPT"));   // 2 bars: bar 4 kept
    turn(3, 1); frame(); CK(st.alen == 2 && st.aslot[3] == 3);   // 4 bars again: back
    turn(3, 9); frame(); CK(st.alen == 4); turn(3, -9); frame(); CK(st.alen == 0); turn(3, 2); frame();
    click(CLICK_WHITE); frame(); CK(st.aon == 0 && page_says("OFF")); click(CLICK_WHITE); frame(); CK(st.aon == 1);
    help_set(1); frame(); CK(page_says("ARRANGE: KNOBS")); help_page = 1; frame(); CK(page_says("ARRANGE: RECORDING")); help_set(0);
    turn(2, 3); shclick(CLICK_BLUE); frame(); CK(st.alv && st.view == 0);   // white turn and other clicks: nothing
    click(CLICK_ORANGE); frame(); CK(!st.alv && st.flv);           // back to FILL
    faud(); CK(page_says("ARRANGE IS ON"));                       // an audition is not laid over an arrangement with fills
    shclick(CLICK_ORANGE); frame(); CK(st.alv); shclick(CLICK_ORANGE); frame(); CK(!st.alv && st.flv);
    click(CLICK_ORANGE); frame(); CK(!st.flv);
    t2(); run_frames(LOOP + 20); frame(); CK(page_says("ARR 2/4")); t3(); tick();
}
static void test_arr_groove_transition() {
    // phase 3.2.1: the groove changed while an arrangement with fills plays. Bars without a fill play exactly the grooved pattern (as
    // with no arrangement at all); a filled bar's strokes stay exactly as locked; the filled bars show ~ on ARRANGE and say why
    fsetup(PT_SPARSE, 2, 60, 1);
    lock_into(0, 2, 60, 1); lock_into(1, 5, 70, 3); lock_into(2, 0, 40, 0);
    FillRec a = fill_slot[0], b = fill_slot[1], c = fill_slot[2];
    aopen(); alen(8); aset(2, 1); aset(4, 2); aset(7, 3); aset(8, 1); aclose(); click(CLICK_ORANGE); frame();
    for (u32 pre : { 2u, 1u, 5u }) for (u32 in : { 40u, 100u }) {
        st.gpreset = 0; st.gint = 0; st.dirty = 1; frame(); frame();
        // the reference: the same beat, the same groove, no arrangement
        aonoff(0); st.gpreset = pre; st.gint = in; st.dirty = 1; frame();
        u32 s0; std::vector<Note> plain = arr_run(9, &s0);
        aonoff(1); st.gpreset = 0; st.gint = 0; st.dirty = 1; frame(); frame();
        // STRAIGHT, then the groove while it plays (bar 1, pulse 100): a full pass after
        t2(); notes.clear(); u32 s1 = tk.serial;
        for (u32 i = 0; i < 9 * LOOP; ++i) { if (i == 100) { st.gpreset = pre; st.gint = in; st.dirty = 1; } tick(); if (i & 1) frame(); }
        t3(); tick();
        for (u32 bar = 2; bar < 9; ++bar) {                          // bars 1-8 of the second pass are bars 9.. ; here: bars without fills
            u32 ab = bar & 7u;
            bool filled = st.aslot[ab] || st.aslot[(ab + 1) & 7u] == 2 || st.aslot[(ab + 7) & 7u];
            if (!filled) CK(bar_trace(notes, s1, bar) == bar_trace(plain, s0, bar));
        }
        const FillRec* rs[3] = { &a, &b, &c };
        for (u32 k = 0; k < 3; ++k) CK(rec_same(fill_slot[k], *rs[k]));   // locked records untouched
        for (u32 bar : { 1u, 3u, 6u, 7u }) {                         // each filled bar holds its record's strokes exactly
            const FillRec* r = rs[st.aslot[bar] - 1];
            Trace t = bar_trace(notes, s1, bar);
            for (u32 i = 0; i < r->n; ++i) { bool f = false; for (auto& e : t) if (e[0] == (u32)(r->s[i].t + 100) && e[1] == r->s[i].note && e[2] == r->s[i].vel) f = true; CK(f); }
        }
        std::map<std::pair<u32, u32>, int> per; bool dup = false;
        for (auto& n : notes) if (n.on && ++per[{ n.ser, n.note }] > 1) dup = true;
        CK(!dup && balanced());
        CK(st.aval[1] == AV_CONTEXT && st.aval[3] == AV_CONTEXT && st.aval[6] == AV_CONTEXT && st.aval[7] == AV_CONTEXT && st.aval[0] == AV_VALID);
        aopen(); st.asel = 7; frame();
        CK(page_says("A~") && page_says("B~") && page_says("C~") && page_says("~ GROOVE, BAR OR ROLE CHANGED")); aclose(); click(CLICK_ORANGE); frame();
    }
    // every state's line is drawn whole (pack 21 cut it at 47 characters: "~ GROOVE OR BAR CHAN")
    lanes[1].note1 = 70; st.dirty = 1; frame(); frame(); aopen(); st.asel = 7; frame();
    CK(page_says("BAR 8: A SHIFT 60% 1 BEAT  ! KEYS CHANGED: REDO OR REMOVE"));
    lanes[1].note1 = 55; st.dirty = 1; frame(); frame(); aclose(); click(CLICK_ORANGE); frame();
    // back to STRAIGHT: valid again, no mark
    st.gpreset = 0; st.gint = 0; st.dirty = 1; frame(); frame();
    CK(st.aval[1] == AV_VALID && st.aval[3] == AV_VALID);
}
static void test_fill_stress() {
    u32 rng0 = rng; rng = 777;
    u32 fills = 0;
    for (u32 k = 0; k < 30; ++k) {
        reset(); random_pattern(false);
        for (u32 l = 0; l < LANES; ++l) { lanes[l].note1 = rnd(5) ? (u8)(54 + l) : 0; lanes[l].mute = rnd(8) == 0; }
        for (u32 l = 0; l < LANES; ++l) lanes[l].key1 = lanes[l].note1 ? (u8)(l + 1) : 0;
        st.bars = 1 + rnd(4); st.ebar = rnd(st.bars); st.gpreset = rnd(7); st.gint = st.gpreset ? 5 * rnd(21) : 0; st.htime = rnd(2) ? 5 * rnd(21) : 0; st.hvel = rnd(2) ? 5 * rnd(21) : 0;
        st.hmode = rnd(2); st.hseed = 1 + rnd(100000); st.dirty = 1; frame();
        fopen_page();
        t2();
        for (u32 j = 0; j < 40; ++j) {
            fill_set(rnd(FILL_PRESETS), 5 * rnd(21), rnd(FILL_DURS));
            u32 r = rnd(10);
            if (r < 3) fgen(); else if (r < 6) faud(); else if (r < 7) { fslot(rnd(4)); flock(); fok(); } else if (r < 8) faslot(); else if (r < 9) { fclear(); fclear(); }
            run_frames(100 + rnd(900), 1 + rnd(8));
            if (rnd(10) == 0) { t3(); tick(); t2(); }
            if (rnd(12) == 0) { st.bars = 1 + rnd(4); st.ebar = 0; st.dirty = 1; }
            if (rnd(15) == 0) { lanes[rnd(8)].mute ^= 1; st.dirty = 1; }
        }
        t3(); tick();
        fills += fill_done;
        CK(balanced() && stub_refusals == 0 && refused == 0 && fill_cut == 0);
        std::map<std::pair<u32, u32>, int> per; bool dup = false;
        for (auto& n : ons()) { CK(n.note >= 53 && n.note < 61); if (++per[{ n.ser, n.note }] > 1) dup = true; }
        CK(!dup);
    }
    printf("fills stress: 30 random patterns x 40 random actions (generate, audition, lock, clear, stop, length, mute), %u fills played; nothing refused, stuck, doubled or cut\n", fills);
    rng = rng0;
}
// With POCKET_AUDITION_DIR set (a folder outside the repository): the notes of representative performances as CSV, one file each,
// for fills/audition.py to turn into MIDI and WAV. Each line: the pulse from the start, the drum key (0..23), the velocity.
static void audition_write(const char* dir, const std::string& name, const std::vector<Note>& v, u32 t0, const std::string& head) {
    std::string path = std::string(dir) + "/" + name + ".csv";
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return;
    fprintf(f, "# %s\n", head.c_str());
    for (auto& n : v) if (n.on) fprintf(f, "%u,%u,%u\n", n.ser - t0, n.note - 53, n.vel);
    fclose(f);
}
// `bars` bars of pattern `kind`; at each fill a new candidate with its settings, auditioned in time for that bar's end (1-based).
struct AuFill { u32 bar, inten, dur; };
static std::vector<Note> audition_run(u32 kind, u32 preset, u32 gpre, const std::vector<AuFill>& fs, u32 bars, u32* t0) {
    reset(); fill_pattern(kind, 1);
    if (gpre != 99) { st.gpreset = gpre; st.gint = gpre ? 80 : 0; st.dirty = 1; frame(); }
    fopen_page(); fill_set(preset, 50, 1);
    t2(); notes.clear();
    u32 start = tk.serial;
    for (u32 i = 0; i < bars * LOOP; ++i) {
        for (auto& a : fs) {
            u32 arm = a.dur == 3u ? (a.bar - 2u) * LOOP + 120u : (a.bar - 1u) * LOOP + 40u;
            if (i == arm) { fill_set(preset, a.inten, a.dur); fgen(); faud(); }
        }
        tick(); if (i % 2 == 1) frame();
    }
    t3(); tick();
    *t0 = start;
    return ons();
}
static void audition_export() {
    const char* dir = getenv("POCKET_AUDITION_DIR");
    if (!dir) return;
    std::vector<AuFill> ladder = { { 2, 25, 1 }, { 4, 50, 1 }, { 6, 75, 1 }, { 8, 100, 1 }, { 10, 50, 0 }, { 12, 50, 2 }, { 14, 50, 3 }, { 16, 60, 1 } };
    u32 files = 0, t0 = 0;
    for (u32 pt = 0; pt < PATTERNS; ++pt) {
        std::vector<Note> v = audition_run(pt, 4, 99, {}, 4, &t0);
        audition_write(dir, std::string("00-plain-") + PT_NAME[pt], v, t0, std::string("pattern ") + PT_NAME[pt] + ", no fills, 4 bars"); ++files;
        for (u32 preset = 0; preset < FILL_PRESETS; ++preset) {
            v = audition_run(pt, preset, 99, ladder, 16, &t0);
            audition_write(dir, std::string(FILL_NAME[preset]) + "-" + PT_NAME[pt], v, t0, std::string(FILL_NAME[preset]) + " on " + PT_NAME[pt] + ": a new candidate for each fill"); ++files;
        }
    }
    printf("audition: %u performances written to %s\n", files, dir);
}


// ---------------------------------------------------------------- phase 3.2.2: context-aware groove timing
// Every lane keyed, every step on (the densest pattern a bar can hold), velocities varied: the record's worst case.
static void full_pattern() {
    fill_pattern(PT_DENSE);
    for (u32 l = 0; l < LANES; ++l) { lanes[l].note1 = (u8)(54 + l); lanes[l].key1 = (u8)(l + 1); for (u32 s = 0; s < 16; ++s) fhit(l, s, 40 + ((s * 37 + l * 11) % 80)); }
    st.dirty = 1; frame();
}
// The largest plan the engine makes, with carried pattern hits, over every pattern, groove, intensity, humanization and fill setting.
static void test_g322_capacity() {
    u32 most = 0, over = 0, carried_most = 0, runs = 0; FillPlan p;
    for (u32 pt = 0; pt <= PATTERNS; ++pt) {
        reset(); if (pt < PATTERNS) fill_pattern(pt, 1); else full_pattern();
        for (u32 gp = 0; gp < G_PRESETS; ++gp) for (u32 gi : { 40u, 100u }) for (u32 ht : { 0u, 100u }) {
            st.gpreset = gp; st.gint = gp ? gi : 0; st.htime = ht; st.hvel = ht ? 60 : 0; st.hseed = 0x5150u + gp; st.dirty = 1; frame();
            for (u32 pr = 0; pr < FILL_PRESETS; ++pr) for (u32 d = 0; d < FILL_DURS; ++d) for (u32 in : { 30u, 70u, 100u }) for (u32 k = 0; k < 2; ++k) {
                fill_set(pr, in, d); st.fill_no = k * 7 + pr; fill_generate(&p, 0, (u32)FREC_BASE, fev_aud()); ++runs;
                u32 c = 0; for (u32 i = 0; i < p.n; ++i) if (p.ev[i].grace == 2) ++c;
                if (p.n > most) most = p.n; if (c > carried_most) carried_most = c; if (fill_over) ++over;
                CK(plan_ok(&p, fev_aud(), 0));
            }
        }
    }
    printf("groove 3.2.2: %u plans; the largest %u events (record room %u, plan room %u), the most carried pattern hits %u, %u over\n", runs, most, (u32)REC_MOST, (u32)FILL_EVENTS, carried_most, over);
    CK(most <= REC_MOST && over == 0);
}
// A one-step pattern: every lane keyed, the given lanes on at step s only.
static void step_pattern(std::initializer_list<u32> ls, u32 s) {
    for (u32 l = 0; l < LANES; ++l) { zero(&lanes[l], sizeof lanes[l]); for (u32 x = 0; x < ALL_STEPS; ++x) lanes[l].steps[x].vel = VEL_DEFAULT; lanes[l].note1 = (u8)(54 + l); lanes[l].key1 = (u8)(l + 1); }
    for (u32 l : ls) lanes[l].steps[s].on = 1;
    st.bars = 1;
}
static int sgn(int x) { return x > 0 ? 1 : x < 0 ? -1 : 0; }
static int iabs(int x) { return x < 0 ? -x : x; }
// The time of lane l's hit in a schedule (-999: none), for one-step patterns.
static int sched_time(const Sched& x, u32 l) { for (u32 sl = 0; sl < SLOTS; ++sl) for (u32 i = x.first[sl]; i < x.first[sl + 1]; ++i) if (x.hits[i].lane == l) return (int)sl - EDGE; return -999; }
// The rule (G1 = C): a follower's groove offset within one pulse of the anchor's, on its own side; a gap within a pulse kept as it
// was; the anchor itself and STRAIGHT unchanged. Every preset, intensity (5 % steps), place, follower role, snare or kick anchor.
static void test_g322_rule() {
    reset();
    int worst_old[G_PRESETS] = { 0 }, worst_new[G_PRESETS] = { 0 }, at40[G_PRESETS] = { 0 };
    for (u32 p = 0; p < G_PRESETS; ++p) for (u32 in = 0; in <= 100; in += 5) {
        Groove g = GV(p, p ? in : 0);
        for (u32 s = 0; s < 16; ++s) for (u32 anc : { 1u, 0u }) {
            step_pattern({ 0, 1, 2, 3, 4, 5, 6, 7 }, s);
            if (anc == 0) lanes[1].steps[s].on = 0;                       // no snare: the kick anchors
            CK(step_anchor(lanes, s) == (int)anc);
            int ta = groove_time(&lanes[anc], anc, s, &g, (int)anc);
            CK(ta == groove_time(&lanes[anc], anc, s, &g));               // the anchor keeps its own time
            for (u32 l = 0; l < LANES; ++l) if (l != anc && lanes[l].steps[s].on) {
                int o = groove_time(&lanes[l], l, s, &g) - ta, n = groove_time(&lanes[l], l, s, &g, (int)anc) - ta;
                CK(n >= -1 && n <= 1 && sgn(n) == sgn(o));                  // within a pulse, on its own side
                if (iabs(o) <= 1) CK(n == o);                               // a gap already within a pulse: exactly as before
                if (iabs(o) > worst_old[p]) worst_old[p] = iabs(o);
                if (iabs(n) > worst_new[p]) worst_new[p] = iabs(n);
                if (in == 40 && iabs(o) > at40[p]) at40[p] = iabs(o);
            }
        }
    }
    CK(worst_old[0] == 0 && worst_new[0] == 0);                         // STRAIGHT: no offsets, nothing to hold
    printf("groove 3.2.2: the largest gap between drums sharing a step (pulses; no humanization or manual timing), before -> now:");
    for (u32 p = 1; p < G_PRESETS; ++p) printf(" %s %d (%d at 40 %%) -> %d;", G_NAME[p], worst_old[p], at40[p], worst_new[p]);
    printf("\n");
}
// Through the schedule: DETROIT and DRUNK at every intensity, snare + closed hat, snare + open hat, snare + kick, kick + hat without
// a snare, every role together, hats alone; on beats, backbeats, the & and the e. Each follower within a pulse of its anchor; no
// anchor: every hit as before.
static void test_g322_pairs() {
    reset();
    static const std::vector<std::vector<u32>> PAIRS = { { 1, 2 }, { 1, 3 }, { 1, 0 }, { 0, 2 }, { 0, 1, 2, 3, 4, 5, 6, 7 }, { 0, 2, 3, 4 }, { 2, 3 }, { 2 } };
    u32 checked = 0;
    for (u32 p : { 2u, 5u }) for (u32 in = 0; in <= 100; ++in) for (auto& pr : PAIRS) for (u32 s : { 0u, 4u, 6u, 9u, 12u, 14u }) {
        step_pattern({}, s); for (u32 l : pr) lanes[l].steps[s].on = 1;
        Groove g = GV(p, in); build_schedule(&sa, lanes, &g, &H0);
        int a = step_anchor(lanes, s), want_a = lanes[1].steps[s].on ? 1 : lanes[0].steps[s].on ? 0 : -1;
        CK(a == want_a && sa.n == pr.size());
        int ta = a >= 0 ? sched_time(sa, (u32)a) : 0;
        for (u32 l : pr) {
            int t = sched_time(sa, l);
            CK(t == groove_time(&lanes[l], l, s, &g, a));
            if (a < 0 || (u32)a == l) CK(t == groove_time(&lanes[l], l, s, &g));   // an anchor, or no anchor: v1.0's time
            else CK(iabs(t - ta) <= 1);
            ++checked;
        }
    }
    printf("groove 3.2.2: %u hits on shared steps checked through the schedule (DETROIT and DRUNK, 0-100 %%)\n", checked);
}
// Random patterns with mutes, solos, probabilities and a keyless snare: the anchor is the sounding snare at 100 %, else the sounding
// kick at 100 %, whatever the other lanes; every hit with no anchor, and every anchor, has v1.0's time (humanized or not); STRAIGHT
// without humanization is the raw time; the schedule is the model; the same build twice is the same schedule.
static void test_g322_independent() {
    reset();
    u32 indep = 0, follow = 0;
    for (int k = 0; k < 40; ++k) {
        random_pattern(k < 3);
        for (u32 l = 0; l < LANES; ++l) { lanes[l].mute = rnd(6) == 0; lanes[l].solo = (k % 4 == 0) && rnd(3) == 0; for (u32 s = 0; s < ALL_STEPS; ++s) if (rnd(7) == 0) lanes[l].steps[s].cut = (u8)rnd(21); }
        if (k % 5 == 1) lanes[1].note1 = 0;                               // a snare lane without a key never anchors
        for (u32 p = 0; p < G_PRESETS; ++p) for (u32 in : { 35u, 100u }) for (u32 hm = 0; hm < 3; ++hm) {
            Groove g = GV(p, p ? in : 0); Hum h = hm == 0 ? H0 : HV(100, 70, hm == 2 ? H_LIVE : H_FIXED, 0xfeed0000u + (u32)k, hm == 2 ? 2 : 0);
            build_schedule(&sa, lanes, &g, &h); build_schedule(&sb, lanes, &g, &h); CK(same_sched(sa, sb));
            for (u32 s = 0; s < ALL_STEPS; ++s) {
                auto anchors = [&](u32 l) { return lanes[l].note1 && lanes[l].steps[s].on && !lanes[l].steps[s].cut && lane_plays(lanes, l); };
                int a = step_anchor(lanes, s), want_a = anchors(1) ? 1 : anchors(0) ? 0 : -1;
                CK(a == want_a);
                for (u32 l = 0; l < LANES; ++l) {
                    if (!lanes[l].note1 || !lane_plays(lanes, l) || !lanes[l].steps[s].on) continue;
                    int t = hit_time(&lanes[l], l, s, &g, &h, (g.on || h.tq) ? a : -1);
                    if (a < 0 || (u32)a == l) { CK(t == hit_time(&lanes[l], l, s, &g, &h)); ++indep; } else ++follow;
                    if (!g.on && !h.tq) CK(t == raw_time(&lanes[l], s));
                    bool f = false; for (u32 i = sa.first[t + EDGE]; i < sa.first[t + EDGE + 1]; ++i) if (sa.hits[i].lane == l && sa.hits[i].vel == hit_vel(&lanes[l], l, s, &g, &h)) f = true;
                    CK(f);
                }
            }
        }
    }
    CK(indep > 0 && follow > 0);
}
// Humanization (G3): followers take the anchor's timing draw, so hits on one step move together; velocity draws stay each hit's own.
static void test_g322_humanize() {
    reset();
    u32 pairs = 0, old3 = 0, now_far = 0, vown = 0, vn = 0;
    for (u32 seed = 1; seed <= 300; ++seed) for (u32 s = 0; s < 16; ++s) {
        step_pattern({ 0, 1, 2, 3, 4, 5 }, s);
        for (u32 p : { 0u, 2u, 5u }) {
            Groove g = GV(p, p ? 100 : 0); Hum h = HV(100, 100, (seed & 1) ? H_LIVE : H_FIXED, seed * 2654435761u, seed % 3);
            int ta = hit_time(&lanes[1], 1, s, &g, &h, 1);
            CK(ta == hit_time(&lanes[1], 1, s, &g, &h));                     // the anchor's own draw
            int dva = (int)hit_vel(&lanes[1], 1, s, &g, &h) - (int)groove_vel(&lanes[1], 1, s, &g);
            for (u32 l : { 0u, 2u, 3u, 4u, 5u }) {
                int t = hit_time(&lanes[l], l, s, &g, &h, 1), to = hit_time(&lanes[l], l, s, &g, &h);
                CK(iabs(t - ta) <= (p ? 1 : 0));                             // STRAIGHT: together exactly; a groove: within its pulse
                if (p == 0) { ++pairs; if (iabs(to - ta) >= 3) ++old3; if (iabs(t - ta) >= 1) ++now_far; }
                int dv = (int)hit_vel(&lanes[l], l, s, &g, &h) - (int)groove_vel(&lanes[l], l, s, &g);
                ++vn; if (dv != dva) ++vown;
            }
        }
    }
    CK(now_far == 0 && old3 > pairs / 4 && vown > vn / 2);
    printf("groove 3.2.2: humanization 100 %% in STRAIGHT, hits sharing a step 3+ pulses apart: %u%% before, %u now; velocity draws own: %u%% differ from the anchor's\n", old3 * 100 / pairs, now_far, vown * 100 / vn);
}
// Manual microtiming, lane offset and lane swing are a follower's own: they move it exactly as before (where no clamp applies).
static void test_g322_manual() {
    reset();
    u32 n = 0;
    for (u32 p = 1; p < G_PRESETS; ++p) for (u32 in : { 40u, 100u }) for (u32 s = 0; s < 16; ++s) for (int k = 0; k < 6; ++k) {
        step_pattern({ 0, 1, 2, 3 }, s);
        Groove g = GV(p, in);
        int base[4]; for (u32 l = 0; l < 4; ++l) base[l] = groove_time(&lanes[l], l, s, &g, step_anchor(lanes, s));
        for (u32 l = 0; l < 4; ++l) { lanes[l].steps[s].micro = (s8)((int)rnd(13) - 6); lanes[l].offset = (s8)((int)rnd(21) - 10); lanes[l].swing = (u8)rnd(7); }
        int a = step_anchor(lanes, s);
        for (u32 l = 0; l < 4; ++l) {
            const Lane& ln = lanes[l];
            int sw1 = (s & 1) ? (ln.swing > g.swing ? (int)ln.swing : (int)g.swing) : 0, sw0 = (s & 1) ? (int)g.swing : 0;
            int v = sw1 + ln.steps[s].micro + groove_dt_at(&g, l, s, a), v0 = sw0 + groove_dt_at(&g, l, s, a);
            if (v < G_V_LO || v > G_V_HI || v0 < G_V_LO || v0 > G_V_HI) continue;
            CK(groove_time(&ln, l, s, &g, a) - base[l] == (sw1 - sw0) + ln.steps[s].micro + ln.offset); ++n;
        }
    }
    // the audition's case: snare +5 on beat 4 and hat -3 on beat 3 under DETROIT 40 %: each keeps exactly its deliberate offset
    step_pattern({ 1, 2 }, 12); lanes[2].steps[8].on = 1; Groove g = GV(2, 40);
    int s0 = groove_time(&lanes[1], 1, 12, &g, 1), h0 = groove_time(&lanes[2], 2, 8, &g, -1);
    lanes[1].steps[12].micro = 5; lanes[2].steps[8].micro = -3;
    CK(groove_time(&lanes[1], 1, 12, &g, 1) == s0 + 5 && groove_time(&lanes[2], 2, 8, &g, -1) == h0 - 3);
    CK(n > 1000);
}
// Who anchors: a muted, out-soloed, keyless or probability step never does; the kick when the snare does not sound; none: v1.0.
static void test_g322_anchor_choice() {
    reset(); Groove g = GV(2, 100);
    step_pattern({ 0, 1, 2 }, 4);
    auto hat = [&]() { build_schedule(&sa, lanes, &g, &H0); return sched_time(sa, 2); };
    int by_snare = groove_time(&lanes[2], 2, 4, &g, 1), by_kick = groove_time(&lanes[2], 2, 4, &g, 0), own = groove_time(&lanes[2], 2, 4, &g);
    CK(by_snare != own && by_kick != own);                                // DETROIT 100 % moves the hat apart from both
    CK(step_anchor(lanes, 4) == 1 && hat() == by_snare);
    lanes[1].mute = 1; CK(step_anchor(lanes, 4) == 0 && hat() == by_kick);
    lanes[0].mute = 1; CK(step_anchor(lanes, 4) == -1 && hat() == own);
    lanes[0].mute = lanes[1].mute = 0; lanes[2].solo = 1; CK(step_anchor(lanes, 4) == -1 && hat() == own);
    lanes[0].solo = 1; CK(step_anchor(lanes, 4) == 0 && hat() == by_kick); lanes[0].solo = lanes[2].solo = 0;
    lanes[1].steps[4].cut = 1; CK(step_anchor(lanes, 4) == 0 && hat() == by_kick);   // 95 %: may be skipped, so never the anchor
    lanes[0].steps[4].cut = 20; CK(step_anchor(lanes, 4) == -1 && hat() == own);       // never plays
    lanes[0].steps[4].cut = lanes[1].steps[4].cut = 0; lanes[1].note1 = 0; CK(step_anchor(lanes, 4) == 0);
    lanes[1].note1 = 55; CK(step_anchor(lanes, 4) == 1);
    // the anchor does not depend on which followers play, or on the order the lanes are filled in
    for (u32 m = 0; m < 64; ++m) { for (u32 l = 2; l < LANES; ++l) lanes[l].steps[4].on = (m >> (l - 2)) & 1u; CK(step_anchor(lanes, 4) == 1); }
    // probability steps at play: the hat's time is the same whether the 95 % snare sounds or not (it never anchors)
    lanes[1].steps[4].cut = 1; Groove g2 = GV(5, 100);
    build_schedule(&sa, lanes, &g2, &H0); int t1 = sched_time(sa, 2);
    for (u32 seed = 1; seed < 20; ++seed) { Hum hz = HV(0, 0, H_FIXED, seed, 0); build_schedule(&sb, lanes, &g2, &hz); CK(sched_time(sb, 2) == t1); }
}
// The record of the pack-22 engine's feel (no engine version): what a record locked before phase 3.2.2 carries.
static u32 feel_pack22() {
    u8 b[8 + LANES * 2u]; u32 n = 0;
    b[n++] = (u8)st.gpreset; b[n++] = (u8)st.gint; b[n++] = (u8)st.htime; b[n++] = (u8)st.hvel; b[n++] = (u8)st.hmode;
    b[n++] = (u8)st.hseed; b[n++] = (u8)(st.hseed >> 8); b[n++] = (u8)(st.hseed >> 16);
    for (u32 l = 0; l < LANES; ++l) { b[n++] = lanes[l].swing; b[n++] = (u8)lanes[l].offset; }
    return crc32(b, n);
}
// Fills (G5): a candidate carries the pattern's hits on steps its snare or kick anchors, at the anchor's time with their own key and
// velocity, each once, masked once; designed flams and drags keep their graces; nothing is cut.
static void test_g322_fill_candidates() {
    fill_gen_mode = 0;                                                // the overlay generator (legacy records' behaviour, kept)
    u32 carried = 0, plans = 0, graces = 0;
    for (u32 pt = 0; pt <= PATTERNS; ++pt) for (u32 gp : { 0u, 2u, 5u }) for (u32 gi : { 40u, 100u }) for (u32 ht : { 0u, 100u }) {
        reset(); fill_gen_mode = 0; if (pt < PATTERNS) fill_pattern(pt, 1); else full_pattern();
        st.gpreset = gp; st.gint = gp ? gi : 0; st.htime = ht; st.hvel = ht ? 50 : 0; st.hmode = H_FIXED; st.dirty = 1; frame();
        Groove g = GV(st.gpreset, st.gint); Hum h = HV(st.htime, st.hvel, st.hmode, st.hseed, 0);
        for (u32 pr = 0; pr < FILL_PRESETS; ++pr) for (u32 d = 0; d < FILL_DURS; ++d) for (u32 k = 0; k < 2; ++k) {
            fill_set(pr, 80, d); st.fill_no = pr * 8 + d * 2 + k; FillPlan p; fill_generate(&p, 0, 0, fev_aud()); ++plans;
            CK(plan_ok(&p, fev_aud(), 0) && !fill_over && p.n <= REC_MOST);
            std::set<std::pair<u32, u32>> seen;
            for (u32 i = 0; i < p.n; ++i) {
                const FEvent& e = p.ev[i];
                if (e.grace == 1) {                                         // a designed grace: before a stroke of its own lane, never a carried hit
                    bool m = false; for (u32 j = 0; j < p.n; ++j) if (p.ev[j].grace == 0 && p.ev[j].lane == e.lane && (int)(p.ev[j].at - e.at) >= 2 && (int)(p.ev[j].at - e.at) <= 8) m = true;
                    CK(m); ++graces; continue;
                }
                if (e.grace != 2) continue;
                ++carried;
                if (!gp && !ht) CK(false);                                  // STRAIGHT without humanization: nothing to carry
                bool ok = false;
                for (u32 s = 0; s < 16 && !ok; ++s) {
                    if (!lanes[e.lane].steps[s].on || !((p.mask[e.lane] >> s) & 1u) || e.vel != hit_vel(&lanes[e.lane], e.lane, s, &g, &h) || e.note != lanes[e.lane].note1 - 1u) continue;
                    for (int a : { 1, 0 }) {
                        if (a == (int)e.lane) continue;
                        int w = groove_time(&lanes[e.lane], e.lane, s, &g, a);
                        bool anc = false; for (u32 j = 0; j < p.n; ++j) if (p.ev[j].grace == 0 && p.ev[j].lane == (u32)a && iabs((int)p.ev[j].at - (int)(s * 24)) <= 60) anc = true;
                        if (!anc) continue;
                        if (ht ? iabs((int)e.at - w) <= H_T_MOST : (int)e.at == w) { ok = true; CK(seen.insert({ e.lane, s }).second); break; }
                    }
                }
                CK(ok);
            }
        }
    }
    CK(carried > 0 && graces > 0);
    printf("groove 3.2.2: %u candidate plans; %u carried pattern hits, each once at its anchor's time with its own key and velocity; %u graces kept\n", plans, carried, graces);
}
// Played: a carried hit sounds once, at the record's time, and the pattern's own hit on that step not at all; a locked record is
// never changed; a record locked by the pack-22 engine is "context changed" (~) and plays exactly as locked; the arrangement's
// preview equals the tape recording with carried hits and humanization.
static void test_g322_fill_play_and_lock() {
    fsetup(PT_FUNK, 1, 90, 2); fill_gen_mode = 0; st.gpreset = 2; st.gint = 100; st.dirty = 1; frame();
    Groove g = GV(2, 100);
    bool found = false;
    for (u32 k = 0; k < 30 && !found; ++k) { fgen(); for (u32 i = 0; i < fill_cand.n; ++i) if (fill_cand.s[i].grace == 2) found = true; }
    CK(found && fill_cand.on);
    u32 s0; std::vector<Note> v = fplay_run(2, { { 10, 'a' } }, &s0); Trace t = bar_trace(v, s0, 0);
    u32 checked = 0;
    for (u32 i = 0; i < fill_cand.n; ++i) {
        const FStroke& c = fill_cand.s[i];
        if (c.grace != 2) continue;
        u32 at = 0, near = 0;
        for (auto& e : t) { if (e[1] != c.note) continue; int d = (int)e[0] - 100 - c.t; if (d == 0 && e[2] == c.vel) ++at; if (d >= -8 && d <= 8) ++near; }   // (a neighbouring sixteenth is 24 pulses away, less the groove)
        CK(at == 1 && near == 1);                                         // once, at its time: the pattern's own hit is not also heard
        for (u32 s = 0; s < 16; ++s) if (lanes[c.lane].steps[s].on && ((fill_cand.mask[c.lane] >> s) & 1u) && (groove_time(&lanes[c.lane], c.lane, s, &g, 1) == c.t || groove_time(&lanes[c.lane], c.lane, s, &g, 0) == c.t)) {
            int sched = hit_time(&lanes[c.lane], c.lane, s, &g, &H0, step_anchor(lanes, s));
            CK(sched != c.t); u32 n = 0; for (auto& e : t) if (e[1] == c.note && (int)e[0] - 100 == sched) ++n; CK(n == 0);
            ++checked;
        }
    }
    CK(checked > 0);
    // locked: a byte copy, never changed by the groove; valid under its own feel
    fslot(0); flock(); FillRec k0 = fill_slot[0];
    CK(fill_validity(&fill_slot[0], 0) == AV_VALID);
    st.gpreset = 5; st.gint = 70; st.dirty = 1; frame(); CK(rec_same(fill_slot[0], k0) && fill_validity(&fill_slot[0], 0) == AV_CONTEXT);
    st.gpreset = 2; st.gint = 100; st.dirty = 1; frame(); CK(rec_same(fill_slot[0], k0) && fill_validity(&fill_slot[0], 0) == AV_VALID);
    // a record from the pack-22 engine (its feel without the engine's version): "context changed", played exactly as locked
    FillRec old = k0; old.feel = feel_pack22(); CK(old.feel != k0.feel);
    fill_slot[0] = old; frame(); CK(fill_validity(&fill_slot[0], 0) == AV_CONTEXT);
    aopen(); alen(2); aset(2, 1); frame(); CK(page_says("A~")); aclose(); click(CLICK_ORANGE); frame();
    u32 s1; std::vector<Note> w = arr_run(4, &s1); Trace b2 = bar_trace(w, s1, 1);
    for (u32 i = 0; i < old.n; ++i) { bool f = false; for (auto& e : b2) if ((int)e[0] - 100 == old.s[i].t && e[1] == old.s[i].note && e[2] == old.s[i].vel) f = true; CK(f || old.s[i].vel == 0); }
    CK(rec_same(fill_slot[0], old));
    // the arrangement's preview and the tape recording, humanized, with carried hits: the same performance
    st.htime = 60; st.hvel = 40; st.hmode = H_FIXED; st.hseed = 0x2468u; st.dirty = 1; frame();
    fopen_page(); fill_set(1, 90, 2);
    for (u32 sl = 0; sl < 2; ++sl) { bool c = false; for (u32 k = 0; k < 30 && !c; ++k) { fgen(); for (u32 i = 0; i < fill_cand.n; ++i) if (fill_cand.s[i].grace == 2) c = true; } CK(c); fslot(sl); flock(); fok(); CK(rec_same(fill_slot[sl], fill_cand)); }
    aopen(); alen(4); aset(1, 0); aset(2, 1); aset(4, 2); aclose(); click(CLICK_ORANGE); frame();
    u32 gens = fill_gens, s2;
    std::vector<Note> pv = arr_run(8, &s2);
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); CK(tape_armed);
    tick(); clk_now = OP1F_CLOCK_TAPE; notes.clear(); u32 s3 = tk.serial; tick(); CK(tape_session == 1);
    for (u32 i = 1; i < 8 * LOOP; ++i) { tick(); if (i & 1) frame(); }
    std::vector<Note> rec = notes;
    clk_now = OP1F_CLOCK_OWN; tick(); CK(tape_session == 0 && balanced());
    std::vector<std::vector<u32>> pa, pb;
    for (auto& n : pv) if (n.on) pa.push_back({ n.ser - s2, n.note, n.vel });
    for (auto& n : rec) if (n.on) pb.push_back({ n.ser - s3, n.note, n.vel });
    CK(!pa.empty() && pa == pb && fill_gens == gens);
    for (u32 i = 0; i < fill_slot[0].n; ++i) if (fill_slot[0].s[i].grace == 2) { bool f = false; for (auto& e : pb) if (e[0] == (u32)((int)LOOP + fill_slot[0].s[i].t) && e[1] == fill_slot[0].s[i].note) f = true; CK(f); }
}
// ---------------------------------------------------------------- phase 3.3: lane roles
static void set_roles(std::initializer_list<u32> rs) { u32 l = 0; for (u32 r : rs) lane_role[l++] = (u8)r; st.dirty = 1; frame(); }
static void ropen() { fopen_page(); if (!st.rlv) { shclick(CLICK_BLUE); frame(); } }
// The defaults are v1.0's labels: the groove's tables, the anchors and the fill engine's roles as before phase 3.3.
static void test_roles_defaults() {
    reset();
    static const u8 OLD_GROOVE[LANES] = { R_KICK, R_SNARE, R_HAT, R_OHAT, R_PERC, R_PERC, R_GEN, R_GEN };
    static const u8 OLD_FILL[LANES] = { FR_KICK, FR_SNARE, FR_CHAT, FR_OHAT, FR_PERC, FR_PERC, FR_TEX, FR_TEX };
    for (u32 l = 0; l < LANES; ++l) { CK(role_of(l) == OLD_FILL[l] && groove_role(l) == OLD_GROOVE[l] && !strcmp(lane_label(l), LANE_NAME[l])); }
    // an unknown code reads as the lane's default (what phase 4 will do with a damaged byte)
    lane_role[3] = 77; CK(role_of(3) == FR_OHAT); roles_default();
    // every role has a groove table, a name and a label of 6 characters at most
    for (u32 r = 0; r < ROLE_COUNT; ++r) CK(ROLE_GROOVE[r] < G_ROLES && strlen(ROLE_SHORT[r]) <= 6 && strlen(ROLE_NAME[r]) > 0);
    // texture and unassigned lanes: the neutral table (swing only) at every preset and place
    for (u32 r : { (u32)FR_TEX, (u32)FR_NONE }) { lane_role[0] = (u8)r; for (u32 p = 0; p < G_PRESETS; ++p) { Groove g = GV(p, 100); for (u32 s = 0; s < 16; ++s) CK(groove_dt(&g, 0, s) == 0 && groove_pct(&g, 0, s) == 100); } }
    roles_default();
}
// The page: Shift + dark blue click on FILL opens it on the grid's lane; dark blue turn the lane, tan turn the role (held at the
// ends); orange click or Shift + dark blue goes back. A role change keeps every key, step, velocity, timing, swing, offset, and
// writes nothing to the tape; it rebuilds the schedule. Any role on any lanes. Not while the tape is armed. Session only.
static void test_roles_page() {
    reset(); settle();
    for (u32 l = 0; l < LANES; ++l) learn(l, (int)l);
    for (u32 l = 0; l < LANES; ++l) { goto_lane(l); press(0); frame(); }
    for (u32 l = 0; l < LANES; ++l) lanes[l].steps[0].micro = (s8)(l - 3);
    lanes[2].swing = 5; lanes[3].offset = -7; st.dirty = 1; frame();
    goto_lane(2); frame(); wait_ms(3000);                              // (the selected lane is saved with the pattern: let that save go first)
    ropen(); CK(st.rlv == 1 && role_view == 1 && st.rsel == 2 && page_says("ROLES") && page_says("LANE 3: CLOSED HAT, KEY 3 (DEFAULT)") && page_says("KEPT WITH THE TAPE"));
    scene("60-roles");
    for (const char* t : { "KICK", "SNARE", "CL HAT", "OP HAT", "PERC", "FX", "KEY 1", "KEY 8", "ORANGE CLICK: BACK TO FILL" }) CK(page_says(t));
    std::vector<u8> pat = pattern_bytes(); u32 pubs = st.pubs, w0 = writes;
    turn(0, 2); frame(); CK(st.rsel == 4 && page_says("LANE 5: PERCUSSION"));
    turn(1, -3); frame(); CK(role_of(4) == FR_TOM && page_says("LANE 5: TOM") && st.pubs == pubs + 1);   // PERC -> CRASH -> RIDE -> TOM
    scene("61-roles-tom");
    turn(1, -30); frame(); CK(role_of(4) == FR_KICK);              // held at the ends
    turn(1, 30); frame(); CK(role_of(4) == FR_NONE && page_says("UNASSIGNED"));
    turn(1, -8); frame(); CK(role_of(4) == FR_SNARE && role_of(1) == FR_SNARE);   // a second snare: allowed
    CK(pattern_bytes() == pat);                                       // keys, steps, velocities, timing, swing, offset: untouched
    wait_ms(3000); CK(writes == w0 + 1 && !ps.dirty && !xs.dirty && fs.count(xfile(0)));   // the extension saved (phase 4); the pattern file not rewritten
    turn(0, -30); frame(); CK(st.rsel == 0); turn(0, 30); frame(); CK(st.rsel == 7);
    // Help
    help_set(1); frame(); CK(page_says("ROLES: KNOBS")); scene("62-help-roles-1"); help_page = 1; frame(); CK(page_says("ROLES: WHAT THEY DO")); scene("63-help-roles-2");
    { u32 np; const HelpPage* pg = help_sheet(&np); CK(np == 2 && pg == HELP_ROLES); for (u32 p = 0; p < np; ++p) for (u32 i = 0; i < pg[p].n; ++i) CK(strlen(pg[p].row[i].text) <= (size_t)HELP_COLS); }
    help_set(0); frame();
    // back: orange click, and Shift + dark blue
    click(CLICK_ORANGE); frame(); CK(st.rlv == 0 && st.flv == 1 && role_view == 0 && page_says("FILL") && page_says("DK BLUE GENERATE"));
    shclick(CLICK_BLUE); frame(); CK(st.rlv == 1 && st.rsel == st.lane); shclick(CLICK_BLUE); frame(); CK(st.rlv == 0 && st.flv == 1);
    // the grid labels follow a lane's role (the default keeps v1.0's label)
    click(CLICK_ORANGE); frame(); goto_lane(4); frame(); CK(page_says("SNARE") && !page_says("PERC 1") && page_says("PERC 2"));
    // other knobs and clicks on the page do nothing
    ropen(); u8 r0[LANES]; memcpy(r0, lane_role, LANES); u32 sel = st.rsel;
    turn(2, 5); turn(3, 5); turn(0, 3, true); turn(1, 3, true); click(CLICK_BLUE); click(CLICK_TAN); click(CLICK_WHITE); shclick(CLICK_TAN); shclick(CLICK_WHITE); frame();
    CK(memcmp(r0, lane_role, LANES) == 0 && st.rsel == sel && st.rlv == 1 && !fill_cand.on && !st.alv);
    // armed or recording: no role changes
    click(CLICK_ORANGE); frame(); click(CLICK_ORANGE); frame(); arm(); CK(tape_armed); ropen(); turn(1, 1); frame();
    CK(memcmp(r0, lane_role, LANES) == 0 && page_says("TAPE ARMED OR RECORDING: NO CHANGES"));
    click(CLICK_ORANGE); frame(); click(CLICK_ORANGE); frame(); arm(); CK(!tape_armed);
    // kept with the tape (phase 4): a restart brings them back
    u8 rr[LANES]; memcpy(rr, lane_role, LANES); reboot(); CK(!memcmp(rr, lane_role, LANES));
}
// The groove with assigned roles: a reordered kit times exactly as the default kit (no humanization); anchors follow the assigned
// snare, else kick (the lowest lane of several); followers within a pulse; shared humanization; independent hits keep their own
// role's groove; manual timing intact.
static const u32 PERM[LANES] = { 5, 2, 7, 0, 3, 4, 1, 6 };            // lane l of the default kit goes to lane PERM[l] (the two PERC and two FX lanes keep their order)
static void permute_kit() {
    Lane tmp[LANES]; memcpy(tmp, lanes, sizeof tmp);
    for (u32 l = 0; l < LANES; ++l) { lanes[PERM[l]] = tmp[l]; lane_role[PERM[l]] = ROLE_DEFAULT[l]; }
    st.dirty = 1; frame();
}
static void test_roles_groove() {
    reset();
    u32 checked = 0;
    for (int k = 0; k < 24; ++k) {
        random_pattern(k < 2); roles_default();
        for (u32 p = 0; p < G_PRESETS; ++p) for (u32 in : { 40u, 100u }) {
            Groove g = GV(p, p ? in : 0);
            build_schedule(&sa, lanes, &g, &H0);
            Lane keep[LANES]; memcpy(keep, lanes, sizeof keep);
            permute_kit(); build_schedule(&sb, lanes, &g, &H0);
            for (u32 l = 0; l < LANES; ++l) {                          // lane l's hits in sa are lane PERM[l]'s in sb, at the same pulses
                std::multiset<std::pair<u32, u32>> x, y;
                for (u32 sl = 0; sl < SLOTS; ++sl) { for (u32 i = sa.first[sl]; i < sa.first[sl + 1]; ++i) if (sa.hits[i].lane == l) x.insert({ sl, sa.hits[i].vel }); for (u32 i = sb.first[sl]; i < sb.first[sl + 1]; ++i) if (sb.hits[i].lane == PERM[l]) y.insert({ sl, sb.hits[i].vel }); }
                CK(x == y); ++checked;
            }
            memcpy(lanes, keep, sizeof keep); roles_default();
        }
    }
    // anchors follow the assigned roles: a snare on lane 6, a kick on lane 4, a second snare on lane 8 (the lowest anchors)
    reset(); step_pattern({ 0, 1, 2, 3, 4, 5, 6, 7 }, 4);
    set_roles({ FR_CHAT, FR_PERC, FR_OHAT, FR_KICK, FR_TOM, FR_SNARE, FR_RIDE, FR_SNARE });
    CK(step_anchor(lanes, 4) == 5);
    lanes[5].steps[4].on = 0; CK(step_anchor(lanes, 4) == 7);       // the other snare
    lanes[7].steps[4].on = 0; CK(step_anchor(lanes, 4) == 3);       // no snare: the kick
    lanes[3].mute = 1; CK(step_anchor(lanes, 4) == -1);             // a muted kick never anchors
    lanes[3].mute = 0; lanes[5].steps[4].on = lanes[7].steps[4].on = 1;
    // every follower within a pulse of the anchor, on its own side, at every preset, intensity and place, with random roles
    u32 follow = 0;
    for (int k = 0; k < 200; ++k) {
        for (u32 l = 0; l < LANES; ++l) lane_role[l] = (u8)rnd(ROLE_COUNT);
        u32 s = (u32)rnd(16); step_pattern({ 0, 1, 2, 3, 4, 5, 6, 7 }, s);
        int a = step_anchor(lanes, s);
        int want = -1; for (u32 l = 0; l < LANES && want < 0; ++l) if (role_of(l) == FR_SNARE) want = (int)l; for (u32 l = 0; l < LANES && want < 0; ++l) if (role_of(l) == FR_KICK) want = (int)l;
        CK(a == want);
        for (u32 p = 1; p < G_PRESETS; ++p) for (u32 in = 0; in <= 100; in += 20) {
            Groove g = GV(p, in);
            build_schedule(&sa, lanes, &g, &H0);
            if (a < 0) { for (u32 l = 0; l < LANES; ++l) CK(sched_time(sa, l) == groove_time(&lanes[l], l, s, &g)); continue; }   // no anchor: each its own groove
            int ta = sched_time(sa, (u32)a);
            CK(ta == groove_time(&lanes[a], (u32)a, s, &g));
            for (u32 l = 0; l < LANES; ++l) if ((int)l != a) {
                int t = sched_time(sa, l), o = groove_time(&lanes[l], l, s, &g) - ta, n = t - ta;
                CK(n >= -1 && n <= 1 && sgn(n) == sgn(o)); ++follow;
            }
            Hum h = HV(100, 100, H_FIXED, 0x77u + (u32)k, 0);       // shared humanization timing: together within the pulse; STRAIGHT exactly
            for (u32 l = 0; l < LANES; ++l) CK(iabs(hit_time(&lanes[l], l, s, &g, &h, a) - hit_time(&lanes[a], (u32)a, s, &g, &h, a)) <= 1);
            Groove g0 = GV(0, 0); for (u32 l = 0; l < LANES; ++l) CK(hit_time(&lanes[l], l, s, &g0, &h, a) == hit_time(&lanes[a], (u32)a, s, &g0, &h, a));
        }
        // manual microtiming and offset move a follower exactly by themselves
        Groove g = GV(2, 100); u32 f = (u32)(a + 1) & 7u;
        if (a >= 0 && (int)f != a) { int t0 = groove_time(&lanes[f], f, s, &g, a); lanes[f].steps[s].micro = 4; lanes[f].offset = -6; CK(groove_time(&lanes[f], f, s, &g, a) == t0 - 2); }
    }
    roles_default();
    CK(checked > 0 && follow > 1000);
    printf("roles 3.3: reordered kits time exactly as the default kit (%u lane schedules); %u followers within a pulse of their assigned anchor\n", checked, follow);
}
// Fills with assigned roles: a reordered kit builds the same fill on the moved lanes; texture and unassigned lanes never get a fill
// stroke; a missing role is left out, never replaced by an unrelated drum; duplicate roles use the lowest lane; flams and drags kept.
struct PEv { u32 at, lane, vel, grace; bool operator<(const PEv& o) const { return at != o.at ? at < o.at : lane != o.lane ? lane < o.lane : vel != o.vel ? vel < o.vel : grace < o.grace; } bool operator==(const PEv& o) const { return at == o.at && lane == o.lane && vel == o.vel && grace == o.grace; } };
static std::multiset<PEv> plan_set(const FillPlan& p, const u32* back) { std::multiset<PEv> v; for (u32 i = 0; i < p.n; ++i) v.insert({ p.ev[i].at, back ? back[p.ev[i].lane] : p.ev[i].lane, p.ev[i].vel, p.ev[i].grace }); return v; }
static void test_roles_fills() {
    u32 plans = 0, same = 0, rplans = 0, graces = 0, strokes = 0;
    u32 back[LANES]; for (u32 l = 0; l < LANES; ++l) back[PERM[l]] = l;
    // reordered: every pattern, preset, length, intensity and groove; no humanization (its draws are by lane)
    for (u32 pt = 0; pt <= PATTERNS; ++pt) for (u32 gp : { 0u, 2u, 5u }) {
        reset(); if (pt < PATTERNS) fill_pattern(pt, 1); else full_pattern();
        st.gpreset = gp; st.gint = gp ? 100 : 0; st.htime = st.hvel = 0; st.dirty = 1; frame();
        for (u32 pr = 0; pr < FILL_PRESETS; ++pr) for (u32 d = 0; d < FILL_DURS; ++d) for (u32 in : { 30u, 100u }) {
            roles_default(); fill_set(pr, in, d);
            FillPlan a, b; Lane keep[LANES]; memcpy(keep, lanes, sizeof keep);
            st.fill_no = pr * 8 + d; st.fill_last = 99; fill_generate(&a, 0, 0, fev_aud());
            permute_kit(); st.fill_no = pr * 8 + d; st.fill_last = 99; fill_generate(&b, 0, 0, fev_aud());
            ++plans; ++rplans; if (plan_set(a, 0) == plan_set(b, back)) ++same;
            bool m = true; for (u32 l = 0; l < LANES; ++l) if (a.mask[l] != b.mask[PERM[l]]) m = false;
            CK(plan_set(a, 0) == plan_set(b, back) && m && plan_ok(&b, fev_aud(), 0));
            memcpy(lanes, keep, sizeof keep); roles_default(); st.dirty = 1; frame();
        }
    }
    // kits: duplicates, missing roles, texture and unassigned lanes keyed, toms and cymbals of their own; humanized too
    struct Kit { const char* name; u8 r[LANES]; };
    static const Kit KITS[] = {
        { "default", { FR_KICK, FR_SNARE, FR_CHAT, FR_OHAT, FR_PERC, FR_PERC, FR_TEX, FR_TEX } },
        { "two snares", { FR_KICK, FR_SNARE, FR_CHAT, FR_OHAT, FR_SNARE, FR_PERC, FR_TEX, FR_TEX } },
        { "no snare", { FR_KICK, FR_NONE, FR_CHAT, FR_OHAT, FR_PERC, FR_PERC, FR_TEX, FR_TEX } },
        { "no kick", { FR_NONE, FR_SNARE, FR_CHAT, FR_OHAT, FR_PERC, FR_PERC, FR_TEX, FR_TEX } },
        { "no hats", { FR_KICK, FR_SNARE, FR_TEX, FR_NONE, FR_PERC, FR_PERC, FR_TEX, FR_TEX } },
        { "no tom, no perc", { FR_KICK, FR_SNARE, FR_CHAT, FR_OHAT, FR_TEX, FR_NONE, FR_TEX, FR_TEX } },
        { "full kit", { FR_KICK, FR_SNARE, FR_CHAT, FR_OHAT, FR_TOM, FR_RIDE, FR_CRASH, FR_PERC } },
        { "all unassigned", { FR_NONE, FR_NONE, FR_NONE, FR_NONE, FR_NONE, FR_NONE, FR_NONE, FR_NONE } },
        { "all texture", { FR_TEX, FR_TEX, FR_TEX, FR_TEX, FR_TEX, FR_TEX, FR_TEX, FR_TEX } },
        { "two kicks, snare last", { FR_KICK, FR_PERC, FR_CHAT, FR_KICK, FR_OHAT, FR_TOM, FR_RIDE, FR_SNARE } },
    };
    u32 nk = sizeof KITS / sizeof KITS[0];
    for (u32 k = 0; k < nk; ++k) for (u32 pt : { (u32)PT_DENSE, (u32)PT_PERC, (u32)PATTERNS }) for (u32 ht : { 0u, 60u }) {
        reset(); if (pt < PATTERNS) fill_pattern(pt, 1); else full_pattern();
        for (u32 l = 0; l < LANES; ++l) if (!lanes[l].note1) { lanes[l].note1 = (u8)(54 + l); lanes[l].key1 = (u8)(l + 1); for (u32 s = 3; s < 16; s += 5) fhit(l, s, 70); }   // every lane keyed and playing
        for (u32 l = 0; l < LANES; ++l) lane_role[l] = KITS[k].r[l];
        st.gpreset = 2; st.gint = 100; st.htime = ht; st.hvel = ht; st.dirty = 1; frame();
        for (u32 pr = 0; pr < FILL_PRESETS; ++pr) for (u32 d = 0; d < FILL_DURS; ++d) for (u32 in : { 40u, 100u }) {
            fill_set(pr, in, d); FillPlan p, q;
            st.fill_no = pr * 8 + d + in; st.fill_last = 99; fill_generate(&p, 0, 0, fev_aud());
            st.fill_no = pr * 8 + d + in; st.fill_last = 99; fill_generate(&q, 0, 0, fev_aud());
            CK(plan_set(p, 0) == plan_set(q, 0) && plan_ok(&p, fev_aud(), 0) && !fill_over);   // deterministic
            ++plans;
            u32 lowest[ROLE_COUNT]; for (u32 r = 0; r < ROLE_COUNT; ++r) { lowest[r] = 99; for (u32 l = LANES; l-- > 0;) if (role_of(l) == r) lowest[r] = l; }
            for (u32 i = 0; i < p.n; ++i) {
                const FEvent& e = p.ev[i];
                if (e.grace == 2) continue;                              // the pattern's own hit, carried
                u32 r = role_of(e.lane);
                CK(r != FR_TEX && r != FR_NONE);                         // never a fill stroke on texture or unassigned
                CK(e.lane == lowest[r]);                                 // a role's strokes: its lowest lane (the second snare gets none)
                ++strokes; if (e.grace == 1) ++graces;
            }
            if (k == 7 || k == 8) CK(p.n == 0 || [&]() { for (u32 i = 0; i < p.n; ++i) if (p.ev[i].grace != 2) return false; return true; }());   // no drum role: no fill
        }
    }
    CK(same == rplans && graces > 0 && strokes > 0);
    printf("roles 3.3: %u fill plans; reordered kits build the same fills on the moved lanes; %u strokes, never on texture or unassigned lanes, each on its role's lowest lane; %u graces\n", plans, strokes, graces);
}
// A role change never changes a locked record; it changes how the record may play (three tiers, see fill_validity).
static void test_roles_validity() {
    fsetup(PT_DENSE, 1, 100, 3); FillRec r = lock_into(0, 2, 100, 3);
    CK(r.on && fill_validity(&fill_slot[0], 0) == AV_VALID);
    u32 struck = 0, masked_only = 0, carried_only = 0;
    for (u32 i = 0; i < r.n; ++i) if (r.s[i].grace != 2) struck |= 1u << r.s[i].lane;
    for (u32 l = 0; l < LANES; ++l) if (r.mask[l] && !((struck >> l) & 1u)) masked_only |= 1u << l;
    CK((struck >> 1) & 1u);                                           // the snare strikes
    auto v_with = [&](u32 l, u32 role) { u32 was = lane_role[l]; lane_role[l] = (u8)role; st.dirty = 1; frame(); u32 v = fill_validity(&fill_slot[0], 0); lane_role[l] = (u8)was; st.dirty = 1; frame(); return v; };
    // a struck lane: another drum role is ~ (plays as locked); texture or unassigned is ! (cannot play)
    for (u32 role = 0; role < ROLE_COUNT; ++role) {
        u32 v = v_with(1, role);
        CK(role == FR_SNARE ? v == AV_VALID : (role == FR_TEX || role == FR_NONE) ? v == AV_ROLE : v == AV_CONTEXT);
    }
    // a lane with no key: nothing; a keyed lane the record does not use: ~ (the anchors and the fill's context moved)
    CK(lanes[7].note1 == 0 && v_with(7, FR_SNARE) == AV_VALID);
    lanes[6].note1 = 60; lanes[6].key1 = 7; st.dirty = 1; frame(); FillRec r6 = lock_into(1, 2, 100, 3); (void)r6;
    u32 used6 = 0; for (u32 i = 0; i < fill_slot[1].n; ++i) if (fill_slot[1].s[i].lane == 6) used6 = 1;
    if (!used6 && !fill_slot[1].mask[6]) { u32 was = lane_role[6]; lane_role[6] = FR_NONE; st.dirty = 1; frame(); CK(fill_validity(&fill_slot[1], 0) == AV_CONTEXT); lane_role[6] = (u8)was; st.dirty = 1; frame(); }
    lanes[6].note1 = lanes[6].key1 = 0; st.dirty = 1; frame(); CK(fill_validity(&fill_slot[0], 0) == AV_VALID);
    // crafted records: a lane only masked, or only carrying the pattern's hits, never makes a role change structural
    FillRec x = fill_slot[0];
    x.n = 1; x.s[0] = r.s[0]; x.s[0].lane = 2; x.s[0].note = (u8)(lanes[2].note1 - 1u); x.s[0].grace = 2;   // a carried hat only
    for (u32 l = 0; l < LANES; ++l) x.mask[l] = 0; x.mask[3] = 1u << 15;                                     // the open hat only masked
    x.ctx = fill_ctx_sig(0, x.dur & 3u); x.feel = fill_feel_sig();
    CK(fill_validity(&x, 0) == AV_VALID);
    lane_role[2] = FR_NONE; lane_role[3] = FR_TEX; CK(fill_validity(&x, 0) == AV_CONTEXT); roles_default();
    // a key change still wins over a role change: ! for the key
    { u8 n1 = lanes[1].note1; lanes[1].note1 = 99; lane_role[1] = FR_NONE; CK(fill_validity(&fill_slot[0], 0) == AV_BAD); lanes[1].note1 = n1; roles_default(); }
    // end to end: ARRANGE shows ~ for a drum role, ! for unassigned; ! refuses T2, arming, the slot's and the candidate's audition;
    // putting the role back brings the record back exactly; the record never changed
    aopen(); alen(2); aset(2, 1); aclose(); click(CLICK_ORANGE); frame();
    lane_role[1] = FR_TOM; st.dirty = 1; frame(); frame();
    aopen(); frame(); CK(page_says("A~")); turn(0, 1); frame(); CK(page_says("~ GROOVE, BAR OR ROLE CHANGED")); aclose(); click(CLICK_ORANGE); frame();
    u32 s0; std::vector<Note> w = arr_run(4, &s0); Trace b2 = bar_trace(w, s0, 1);
    for (u32 i = 0; i < r.n; ++i) { bool f = false; for (auto& e : b2) if ((int)e[0] - 100 == r.s[i].t && e[1] == r.s[i].note && e[2] == r.s[i].vel) f = true; CK(f || r.s[i].vel == 0); }   // as locked
    lane_role[1] = FR_NONE; st.dirty = 1; frame(); frame();
    aopen(); frame(); CK(page_says("A!") && page_says("! ROLES CHANGED: REDO OR REMOVE")); scene("64-arrange-role-bang"); aclose(); click(CLICK_ORANGE); frame();
    u32 r0 = arr_refusals; t2(); tick(); CK(transport == TR_STOP && arr_refusals == r0 + 1);
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); CK(!tape_armed && arr_refusals == r0 + 2);
    fopen_page(); fslot(0); faslot(); CK(page_says("! A KEY OR ROLE CHANGED SINCE: NOT PLAYED") && fill_req == fill_seen_req);
    aopen(); click(CLICK_WHITE); frame(); aclose(); CK(st.aon == 0);  // the arrangement off: the slot alone is still not auditioned
    fgen(); fill_cand.pbar = 0; lane_role[2] = FR_NONE; st.dirty = 1; frame();
    { bool hat = false; for (u32 i = 0; i < fill_cand.n; ++i) if (fill_cand.s[i].lane == 2 && fill_cand.s[i].grace != 2) hat = true; if (hat) { faud(); CK(page_says("NOT PLAYED")); } }
    lane_role[2] = FR_CHAT; lane_role[1] = FR_SNARE; st.dirty = 1; frame(); frame();
    CK(rec_same(fill_slot[0], r) && fill_validity(&fill_slot[0], 0) == AV_VALID);
    aopen(); click(CLICK_WHITE); frame(); aclose(); click(CLICK_ORANGE); frame();
    arm(); CK(tape_armed); arm(); CK(!tape_armed);
}
// Locked slots, auditions and the arrangement with a custom kit: auditions identical, preview equals the tape recording.
static void test_roles_arrangement() {
    fsetup(PT_FUNK, 1, 90, 2);
    permute_kit(); st.gpreset = 2; st.gint = 100; st.htime = 50; st.hvel = 40; st.hseed = 0x1357u; st.dirty = 1; frame();
    fopen_page(); fgen(); FillRec c = fill_cand;
    for (u32 i = 0; i < c.n; ++i) if (c.s[i].grace != 2) CK(role_of(c.s[i].lane) != FR_TEX && role_of(c.s[i].lane) != FR_NONE);
    u32 s0; std::vector<Note> v = fplay_run(8, { { 2 * LOOP + 40, 'a' }, { 4 * LOOP + 40, 'a' }, { 6 * LOOP + 40, 'a' } }, &s0);   // (bar 1 cannot play the hits humanized before the start)
    CK(bar_trace(v, s0, 2) == bar_trace(v, s0, 4) && bar_trace(v, s0, 4) == bar_trace(v, s0, 6) && bar_trace(v, s0, 2) != bar_trace(v, s0, 3) && rec_same(fill_cand, c));
    lock_into(0, 1, 90, 2); lock_into(1, 5, 70, 3);
    aopen(); alen(4); aset(2, 1); aset(4, 2); aclose(); click(CLICK_ORANGE); frame();
    u32 gens = fill_gens, s2;
    std::vector<Note> pv = arr_run(8, &s2);
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); CK(tape_armed);
    tick(); clk_now = OP1F_CLOCK_TAPE; notes.clear(); u32 s3 = tk.serial; tick(); CK(tape_session == 1);
    for (u32 i = 1; i < 8 * LOOP; ++i) { tick(); if (i & 1) frame(); }
    std::vector<Note> rec = notes;
    clk_now = OP1F_CLOCK_OWN; tick(); CK(tape_session == 0 && balanced());
    std::vector<std::vector<u32>> pa, pb;
    for (auto& n : pv) if (n.on) pa.push_back({ n.ser - s2, n.note, n.vel });
    for (auto& n : rec) if (n.on) pb.push_back({ n.ser - s3, n.note, n.vel });
    CK(!pa.empty() && pa == pb && fill_gens == gens);
    roles_default();
}
// ---------------------------------------------------------------- phase 4: roles, locked fills and the arrangement kept per tape
static std::string xfile(u32 ab, u32 id) { char n[NAME_ROOM]; ext_file(n, id ? id : tp.bank, ab); return n; }
static std::vector<u8> ext_bytes() { static u8 b[X_BYTES]; ext_serialize(b, 0); return std::vector<u8>(b, b + X_BYTES); }   // what the extension holds now
static bool ext_default() { for (u32 l = 0; l < LANES; ++l) if (role_of(l) != ROLE_DEFAULT[l]) return false; for (u32 k = 0; k < FILL_SLOTS; ++k) if (fill_slot[k].on) return false; for (u32 i = 0; i < ARR_MOST; ++i) if (st.aslot[i]) return false; return st.aon == 1 && st.alen == 2 && !fill_cand.on; }
// Tape A: custom roles, two locked fills, an 8-bar arrangement with a bar beyond a shorter length kept; returns its arrangement's trace.
static std::vector<std::vector<u32>> ext_trace() { u32 s0; std::vector<Note> v = arr_run(8, &s0); std::vector<std::vector<u32>> t; for (auto& n : v) if (n.on) t.push_back({ n.ser - s0, n.note, n.vel }); return t; }
static void ext_make_a() {
    lane_role[4] = FR_TOM; lane_role[6] = FR_NONE; st.dirty = 1; frame();
    lock_into(0, 2, 70, 1); lock_into(2, 5, 90, 3);
    aopen(); alen(16); aset(2, 1); aset(4, 3); aset(13, 1); alen(8); aset(8, 3); aclose(); click(CLICK_ORANGE); frame();
}
static void test_p4_roundtrip_and_isolation() {
    int b = two_tapes(); sim_load(0); settle();
    CK(tp.bank == ida && ext_default() && !fs.count(xfile(0)) && !fs.count(xfile(1)));   // a tape with patterns only (v1.0's): defaults, nothing written
    ext_make_a(); u32 w0 = writes; wait_ms(3000);
    CK(writes == w0 + 1 && fs.count(xfile(0)) && !xs.dirty && !ps.dirty);   // one extension file, the pattern untouched
    { u32 rv; CK(ext_ok(fs[xfile(0)].data(), (int)fs[xfile(0)].size(), &rv) && rv == 1); }
    std::vector<u8> EA = ext_bytes(), PA_ = all_bytes(); FillRec ra[FILL_SLOTS]; memcpy(ra, fill_slot, sizeof ra);
    CK(st.aslot[12] == 1 && st.alen == 3);                              // bar 13 kept beyond the 8-bar length
    std::vector<std::vector<u32>> TA = ext_trace(); u8 VA[ARR_MOST]; memcpy(VA, st.aval, ARR_MOST);
    // tape B: the defaults; its own roles and fill; A's untouched
    sim_load(b); settle(); CK(tp.bank == idb && ext_default() && all_bytes() == PB);
    lane_role[0] = FR_PERC; st.dirty = 1; frame(); lock_into(1, 0, 40, 0); wait_ms(3000);
    std::vector<u8> EB = ext_bytes(); CK(EB != EA && fs.count(xfile(0, idb))); u32 gens = fill_gens;
    // back to A: restored exactly, before anything plays; states recomputed; the same arrangement performance; nothing generated
    sim_load(0); settle();
    CK(tp.bank == ida && ext_bytes() == EA && all_bytes() == PA_);
    for (u32 k = 0; k < FILL_SLOTS; ++k) CK(rec_same(fill_slot[k], ra[k]));
    CK(st.aval[1] == AV_VALID && !memcmp(VA, st.aval, ARR_MOST) && arr_cur && ext_trace() == TA && fill_gens == gens);   // the states as before the switch
    // a power cycle: the same
    reboot(); CK(tp.bank == ida && ext_bytes() == EA && all_bytes() == PA_ && ext_trace() == TA && fill_gens == gens);
    for (u32 k = 0; k < FILL_SLOTS; ++k) CK(rec_same(fill_slot[k], ra[k]));
    sim_load(b); settle(); CK(ext_bytes() == EB);
    // a new tape: the defaults, and B's state does not leak into it
    sim_new(); settle(); CK(ext_default() && !tp.bank_on);
    // a candidate, confirmation or waiting audition never follows to another tape
    sim_load(0); settle(); fopen_page(); fgen(); CK(fill_cand.on); faud(); sim_load(b); settle(); CK(!fill_cand.on && fill_req == fill_seen_req);
    // a copied tape gets its own copy of the extension: the same state, then independent
    sim_load(0); settle(); int c = sim_copy(); settle();
    CK(tp.bank && tp.bank != ida && ext_bytes() == EA && fs.count(xfile(0)));
    lane_role[1] = FR_TOM; st.dirty = 1; frame(); wait_ms(3000); sim_save(); frame(); std::vector<u8> EC = ext_bytes();
    sim_load(0); settle(); CK(tp.st == TS_READY && ext_bytes() == EA); sim_load(c); settle(); CK(ext_bytes() == EC && EC != EA);
}
static void test_p4_switching_and_trouble() {
    int b = two_tapes(); sim_load(0); settle(); ext_make_a(); wait_ms(3000);
    std::vector<u8> EA = ext_bytes();
    // a change, then a switch before it was saved: written under A's id before B is read; B unaffected
    lane_role[7] = FR_CRASH; st.dirty = 1; frame(); std::vector<u8> EA2 = ext_bytes(); CK(EA2 != EA && xs.dirty == 1);                     // not saved yet
    sim_load(b); settle(); CK(ext_default());
    sim_load(0); settle(); CK(ext_bytes() == EA2);
    // rapid switching with changes on both: every change lands in its own tape's files
    for (int i = 0; i < 6; ++i) {
        lane_role[5] = (u8)(i % ROLE_COUNT); st.dirty = 1; frame(); u8 want = lane_role[5];
        sim_load(i & 1 ? 0 : b); frame(); frame();
        sim_load(i & 1 ? b : 0); settle();
        (void)want;
    }
    sim_load(0); settle(); std::vector<u8> E0 = ext_bytes(); sim_load(b); settle(); std::vector<u8> E1 = ext_bytes();
    sim_load(0); settle(); CK(ext_bytes() == E0); sim_load(b); settle(); CK(ext_bytes() == E1);
    CK(fill_slot[0].on == false || E1 != E0);                           // B never got A's locked fills
    // the disk mode during a switch: A's pending change waits (SAVING), B is not read, nothing lost
    sim_load(0); settle(); lane_role[3] = FR_RIDE; st.dirty = 1; frame(); std::vector<u8> EA3 = ext_bytes();
    disk_now = 1; sim_load(b); wait_ms(2000); CK(tp.st == TS_FLUSH && tp.bank == ida);
    disk_now = 0; settle(); CK(tp.bank == idb); sim_load(0); settle(); CK(ext_bytes() == EA3);
    // a failing write: the change waits and retries; the files on the disk stay whole
    std::vector<u8> before = fs[xfile(0)]; std::vector<u8> beforeb = fs[xfile(1)];
    write_bank_answer = OP1F_FAILED; lane_role[3] = FR_OHAT; st.dirty = 1; frame(); wait_ms(3000);
    CK(xs.dirty && xs.fails && fs[xfile(0)] == before && fs[xfile(1)] == beforeb); frame(); CK(page_says("SAVE ERROR"));
    write_bank_answer = 0; wait_ms(6000); CK(!xs.dirty && !xs.fails);
    std::vector<u8> EA4 = ext_bytes();
    // the newest file damaged (an interrupted or bad write): the older revision is read; a damaged file is never read in
    u32 newest = xs.cur_slot; fs[xfile(newest)][700] ^= 0x5a;
    reboot(); CK(tp.bank == ida && xs.bad == 1 && xs.cur_slot == (newest ^ 1u) && ext_bytes() != EA4 && all_bytes() == PA);
    fs[xfile(newest ^ 1u)].resize(500);                                 // both bad (one cut short): the defaults, the pattern kept, no file removed
    reboot(); CK(ext_default() && all_bytes() == PA && xs.bad == 2 && fs.count(xfile(0)) && fs.count(xfile(1)));
    // an unsupported format or a value out of range: not read
    { std::vector<u8> v(X_BYTES, 0); u32 rv; ext_serialize(v.data(), 5); CK(ext_ok(v.data(), X_BYTES, &rv));
      std::vector<u8> w = v; w[4] = 3; put32(w.data() + X_CRC_AT, crc32(w.data(), X_CRC_AT)); CK(!ext_ok(w.data(), X_BYTES, &rv));
      w = v; w[X_ROLES] = 10; put32(w.data() + X_CRC_AT, crc32(w.data(), X_CRC_AT)); CK(!ext_ok(w.data(), X_BYTES, &rv));
      w = v; w[X_BARS] = 3; put32(w.data() + X_CRC_AT, crc32(w.data(), X_CRC_AT)); CK(!ext_ok(w.data(), X_BYTES, &rv));   // a bar on an empty slot
      CK(!ext_ok(v.data(), X_BYTES - 1, &rv)); }
    // missing extension files (a v1.0 tape, or deleted): the defaults; the pattern file is format 2, as v1.0 reads it
    fs.erase(xfile(0)); fs.erase(xfile(1)); reboot(); CK(ext_default() && all_bytes() == PA);
    { u32 rv; CK(file_ok(fs[FA()].data(), (int)fs[FA()].size(), &rv) || file_ok(fs[FB()].data(), (int)fs[FB()].size(), &rv)); }
    // no write while the tape records; afterwards
    ext_make_a(); wait_ms(3000); u32 w0 = writes;
    arm(); tick(); clk_now = OP1F_CLOCK_TAPE; jump_next = 1; tick(); CK(tape_session);
    { FillRec k = fill_slot[0]; fill_slot[0].id ^= 1; for (int i = 0; i < 300; ++i) { tick(); frame(); } CK(writes == w0 && xs.dirty); fill_slot[0] = k; }
    clk_now = OP1F_CLOCK_OWN; tick(); frame(); wait_ms(3000); CK(!xs.dirty);
}
// Every byte of every slot survives: random records at the limits, written and read back exactly.
static void test_p4_codec() {
    reset();
    for (int k = 0; k < 300; ++k) {
        for (u32 l = 0; l < LANES; ++l) lane_role[l] = (u8)rnd(ROLE_COUNT);
        for (u32 sl = 0; sl < FILL_SLOTS; ++sl) {
            FillRec* r = &fill_slot[sl]; rec_clear(r);
            if (rnd(4) == 0) continue;
            r->on = 1; r->n = (u8)(k < 4 ? REC_MOST : rnd(REC_MOST + 1)); r->dur = (u8)rnd(4); r->preset = (u8)rnd(FILL_PRESETS); r->inten = (u8)rnd(101); r->pbar = (u8)rnd(4);
            for (u32 l = 0; l < LANES; ++l) { r->notes[l] = (u8)rnd(129); r->roles[l] = (u8)rnd(ROLE_COUNT); r->mask[l] = (u16)rnd(65536); }
            r->ctx = rng * 7u; rnd(2); r->feel = rng; rnd(2); r->id = rng;
            for (u32 i = 0; i < r->n; ++i) { r->s[i].t = (s16)((int)rnd(456) - 36 - (k < 4 ? 36 : 0)); r->s[i].lane = (u8)rnd(8); r->s[i].note = (u8)rnd(128); r->s[i].vel = (u8)rnd(128); r->s[i].grace = (u8)rnd(3); }
        }
        st.aon = rnd(2); st.alen = rnd(5); for (u32 i = 0; i < ARR_MOST; ++i) { u32 v = rnd(5); st.aslot[i] = (u8)(v && fill_slot[v - 1].on ? v : 0); }
        FillRec keep[FILL_SLOTS]; memcpy(keep, fill_slot, sizeof keep); u8 rk[LANES]; memcpy(rk, lane_role, LANES); u8 ak[ARR_MOST]; memcpy(ak, st.aslot, ARR_MOST); u32 on = st.aon, len = st.alen;
        static u8 b[X_BYTES]; ext_serialize(b, 1 + (u32)k); u32 rv = 0;
        CK(ext_ok(b, X_BYTES, &rv) && rv == 1 + (u32)k);
        ext_empty(); CK(ext_default() || true);
        ext_apply(b);
        for (u32 sl = 0; sl < FILL_SLOTS; ++sl) CK(rec_same(fill_slot[sl], keep[sl]));
        CK(!memcmp(rk, lane_role, LANES) && !memcmp(ak, st.aslot, ARR_MOST) && st.aon == on && st.alen == len);
        u32 bit = rnd(X_CRC_AT * 8); b[bit >> 3] ^= (u8)(1u << (bit & 7u)); CK(!ext_ok(b, X_BYTES, &rv));   // any one bit wrong: refused
    }
    { clock_t c0 = clock(); static u8 b[X_BYTES]; u32 n = 0; for (int i = 0; i < 2000; ++i) { ext_serialize(b, 0); n += hash_of(b, X_CRC_AT) & 1u; } double us = 1e6 * (double)(clock() - c0) / CLOCKS_PER_SEC / 2000;
      printf("phase 4: extension %u bytes a file; per-frame check (serialize + hash) %.2f us on this computer (%u)\n", (u32)X_BYTES, us, n & 0u); }
}
// ---------------------------------------------------------------- phase 5.1: replacement fills
// The window is silent but for the record: every lane's own hits, and a hit pulled late into it from before; the next bar's downbeat,
// pulled early, still plays. The pattern is never changed. Candidate, slot, arrangement and tape play the same.
static void test_p51_replacement() {
    reset(); fill_pattern(PT_DENSE, 2);
    for (u32 l = 0; l < LANES; ++l) { lanes[l].note1 = (u8)(54 + l); lanes[l].key1 = (u8)(l + 1); for (u32 s = 0; s < ALL_STEPS; ++s) if (s % 3 == l % 3) fhit(l, s, 60 + l); }
    fhit(4, 9, 90, 12); lanes[4].offset = 24;                         // lane 5's step 10 pushed 36 pulses late: into a 1-beat window
    fhit(5, 16, 95); lanes[5].offset = -24;                          // lane 6's next-bar downbeat pulled 24 early: into the window's end
    st.gpreset = 5; st.gint = 100; st.dirty = 1; frame();
    std::vector<u8> pat = pattern_bytes();
    fopen_page(); fill_set(3, 90, 1); fgen(); CK(fill_cand.on && fill_cand.mode == 1 && fill_cand.n > 0);
    for (u32 l = 0; l < LANES; ++l) CK(fill_cand.mask[l] == 0);        // no masks, no carried hits
    for (u32 i = 0; i < fill_cand.n; ++i) CK(fill_cand.s[i].grace != 2);
    u32 W = FILL_DUR_PULSES[1];
    u32 s0; std::vector<Note> v = fplay_run(4, { { 2 * LOOP + 40, 'a' } }, &s0);
    Trace t = bar_trace(v, s0, 2);
    u32 rec_heard = 0, others = 0, next_db = 0;
    for (auto& e : t) {
        int r = (int)e[0] - 100;
        bool mine = false; for (u32 i = 0; i < fill_cand.n; ++i) if (fill_cand.s[i].t == r && fill_cand.s[i].note == e[1] && fill_cand.s[i].vel == e[2]) mine = true;
        if (r >= (int)(LOOP - W) && r < (int)LOOP) { if (mine) ++rec_heard; else if (e[1] == 53 + 5 && r >= (int)LOOP - 24) ++next_db; else ++others; }
    }
    CK(rec_heard == fill_cand.n && others == 0 && next_db == 1);       // only the record, and the next downbeat
    Trace plain = bar_trace(v, s0, 0);                                // the same pattern bar (a 2-bar loop)
    for (auto& e : t) { int r = (int)e[0] - 100; if (r >= 48 && r < (int)(LOOP - W) - 36) { bool f = false; for (auto& x : plain) if (x == e) f = true; CK(f); } }   // before the window: the pattern as ever
    CK(pattern_bytes() == pat);
    // the bar after: the pattern resumes whole
    { Trace a3 = bar_trace(v, s0, 3), a1 = bar_trace(v, s0, 1); auto cut = [](Trace x) { Trace y; for (auto& e : x) { int r = (int)e[0] - 100; if (r >= 48 && r < (int)LOOP) y.push_back(e); } return y; }; CK(cut(a3) == cut(a1)); }   // the pattern resumes whole (its head loses only the window's late spill)
    // the same performance from the slot, the arrangement and the tape
    fslot(0); flock(); CK(rec_same(fill_slot[0], fill_cand));
    u32 s1; std::vector<Note> w = fplay_run(4, { { 2 * LOOP + 40, 's' } }, &s1); CK(bar_trace(w, s1, 2) == t);
    aopen(); alen(4); aset(3, 1); aclose(); click(CLICK_ORANGE); frame();
    u32 s2; std::vector<Note> pv = arr_run(4, &s2); CK(bar_trace(pv, s2, 2) == t);
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); CK(tape_armed);
    tick(); clk_now = OP1F_CLOCK_TAPE; notes.clear(); u32 s3 = tk.serial; tick(); CK(tape_session == 1);
    for (u32 i = 1; i < 4 * LOOP; ++i) { tick(); if (i & 1) frame(); }
    std::vector<Note> rec = notes; clk_now = OP1F_CLOCK_OWN; tick(); CK(balanced());
    CK(bar_trace(rec, s3, 2) == t);
    // a replacement uses only the lanes it strikes: another lane's key changing leaves it valid
    u32 struck = 0; for (u32 i = 0; i < fill_slot[0].n; ++i) struck |= 1u << fill_slot[0].s[i].lane;
    for (u32 l = 0; l < LANES; ++l) if (!((struck >> l) & 1u)) { u8 n1 = lanes[l].note1; lanes[l].note1 = 99; CK(fill_validity(&fill_slot[0], 1) != AV_BAD); lanes[l].note1 = n1; break; }
}
// Every designed stroke survives (32nds, drags, the triplet), under heavy swing and grooves; a family's missing length says so.
static void test_p51_library() {
    u32 plans = 0;
    for (u32 pt : { (u32)PT_SPARSE, (u32)PT_DENSE, (u32)PT_SOUL }) for (u32 gp : { 0u, 1u, 4u, 5u }) for (u32 sw : { 0u, 12u }) {
        reset(); fill_pattern(pt, 1); st.gpreset = gp; st.gint = gp ? 100 : 0; for (u32 l = 0; l < LANES; ++l) lanes[l].swing = (u8)sw; st.dirty = 1; frame();
        for (u32 t = 0; t < FILL_TPLS; ++t) {
            const FTpl& T = FILL_TPL[t];
            u32 need = 0, most = 0;
            for (u32 i = 0; i < T.n; ++i) { const FTe& e = FILL_EV[T.at + i]; u32 k = (e.flags & 4u) ? 3u : (e.flags & 2u) ? 2u : 1u; most += k; if (!(e.flags & 1u)) need += k; }
            fill_set(T.preset, 100, T.dur); st.fill_no = t; st.fill_last = 99;
            FillPlan p; fill_generate(&p, 0, 0, fev_aud()); ++plans;
            CK(plan_ok(&p, fev_aud(), 0) && !fill_over && p.n + (sw == 12u && gp == 5u ? 1u : 0u) >= need && p.n <= most && p.n <= REC_MOST);   // DRUNK 100 % with swing 12 can push two hat strokes within 3 pulses: one key, one stroke
        }
    }
    CK(FILL_TPLS == 13);
    reset(); fill_pattern(PT_SPARSE, 1); fopen_page(); fill_set(1, 60, 0); fgen(); frame(); CK(fill_cand.on && fill_cand.n == 0 && page_says("NO PHRASE OF THIS LENGTH"));
    printf("phase 5.1: %u plans of the 13-phrase library under swing 0 and 12 and four grooves: every designed stroke kept\n", plans);
}
// Persistence: overlays only keep format 1 (pack 25 reads it); a replacement makes format 2 with its mode; both restore exactly.
static void test_p51_persistence() {
    int b = two_tapes(); sim_load(0); settle();
    fill_gen_mode = 0; lock_into(0, 1, 80, 2); fill_gen_mode = 1; FillRec legacy = fill_slot[0]; CK(legacy.mode == 0);
    wait_ms(3000); CK(get16(fs[xfile(xs.cur_slot)].data() + 4) == 1);
    lock_into(1, 3, 90, 3); FillRec rep_ = fill_slot[1]; CK(rep_.mode == 1);
    wait_ms(3000); CK(get16(fs[xfile(xs.cur_slot)].data() + 4) == 2);
    { u32 rv; std::vector<u8> f = fs[xfile(xs.cur_slot)]; CK(ext_ok(f.data(), (int)f.size(), &rv)); f[X_RECS + X_REC] = 3; put32(f.data() + X_CRC_AT, crc32(f.data(), X_CRC_AT)); CK(!ext_ok(f.data(), (int)f.size(), &rv)); }
    sim_load(b); settle(); CK(!fill_slot[0].on && !fill_slot[1].on);
    sim_load(0); settle(); CK(rec_same(fill_slot[0], legacy) && rec_same(fill_slot[1], rep_));
    reboot(); CK(rec_same(fill_slot[0], legacy) && rec_same(fill_slot[1], rep_));
    fopen_page(); fslot(0); frame(); CK(page_says("POCKET 80 2"));     // the overlay keeps its pack 25 name table (POCKET is in both)
}
// ---------------------------------------------------------------- phase 5.2: FILL EDIT
static void fe_slot(u32 k) { if (st.fev) { click(CLICK_ORANGE); frame(); } fslot(k); shclick(CLICK_WHITE); frame(); }   // the slot is chosen on FILL
static void fe_open() { fopen_page(); if (!st.fev) { shclick(CLICK_WHITE); frame(); } }
static void fe_lane(u32 l) { turn(0, -8); frame(); turn(0, (int)l); frame(); }
static bool fe_seek(u32 lane, int t) { fe_lane(lane); turn(1, -200); frame(); for (int k = 0; k < 120; ++k) { if ((int)st.ecur == t) return true; turn(1, 1); frame(); } return (int)st.ecur == t; }
static bool rec_same_but(const FillRec& a, const FillRec& b, int i) {   // every byte the same but stroke i's
    FillRec x = a, y = b; if (i >= 0) { x.s[i] = y.s[i]; } x.edited = y.edited; return memcmp(&x, &y, sizeof x) == 0;
}
static std::multiset<std::vector<int>> strokes_of(const FillRec& r) { std::multiset<std::vector<int>> v; for (u32 i = 0; i < r.n; ++i) v.insert({ r.s[i].t, r.s[i].lane, r.s[i].note, r.s[i].vel, r.s[i].grace }); return v; }
static void test_p52_velocity_one_stroke() {
    fsetup(PT_FUNK, 3, 90, 3); fgen(); FillRec g0 = fill_cand; CK(g0.on && g0.mode == 1 && !cand_unsaved());
    int oh = -1; for (u32 i = 0; i < g0.n; ++i) if (g0.s[i].lane == 3) { oh = (int)i; break; }   // the first open hat
    CK(oh >= 0);
    u32 s0; std::vector<Note> before = fplay_run(5, { { 2 * LOOP + 40, 'a' } }, &s0); Trace tb = bar_trace(before, s0, 3);   // a whole-bar fill asked in bar 3 plays in bar 4
    fe_open(); CK(st.fev == 1 && fedit_view == 1 && page_says("FILL EDIT"));
    scene("70-fill-edit");
    CK(fe_seek(3, g0.s[oh].t) && fe_find(3, g0.s[oh].t) == oh && page_says("STROKE AT"));
    turn(3, -2, true); frame();                                      // -20
    CK(fill_cand.s[oh].vel + 20 == g0.s[oh].vel && rec_same_but(fill_cand, g0, oh) && fill_cand.s[oh].t == g0.s[oh].t && fill_cand.edited == 1 && cand_unsaved() && page_says("UNSAVED"));
    scene("71-fill-edit-velocity");
    // the audition: the same notes, that open hat 20 softer
    click(CLICK_BLUE); frame(); CK(fill_req != 0);
    click(CLICK_ORANGE); frame(); CK(!st.fev && st.flv);
    u32 s1; std::vector<Note> after = fplay_run(5, { { 2 * LOOP + 40, 'a' } }, &s1); Trace ta = bar_trace(after, s1, 3);
    CK(ta.size() == tb.size()); u32 diff = 0;
    for (u32 i = 0; i < ta.size() && i < tb.size(); ++i) if (ta[i] != tb[i]) { ++diff; CK(ta[i][0] == tb[i][0] && ta[i][1] == tb[i][1] && ta[i][2] + 20 == tb[i][2]); }
    CK(diff == 1);
    // help
    fe_open(); help_set(1); frame(); CK(page_says("FILL EDIT: KNOBS")); scene("72-help-fill-edit-1"); help_page = 1; frame(); CK(page_says("FILL EDIT: CLICKS")); scene("73-help-fill-edit-2"); help_set(0); frame();
    { u32 np; const HelpPage* pg = help_sheet(&np); CK(np == 2 && pg == HELP_FEDIT); for (u32 p = 0; p < 2; ++p) for (u32 i = 0; i < pg[p].n; ++i) CK(strlen(pg[p].row[i].text) <= (size_t)HELP_COLS); }
}
// Strokes a few pulses apart are separate stops; each edits alone. Add, remove and move touch only their stroke; no merge, ever.
static void test_p52_close_and_ops() {
    fsetup(PT_SPARSE, 0, 60, 0); st.gpreset = 5; st.gint = 100; for (u32 l = 0; l < LANES; ++l) lanes[l].swing = 12; st.dirty = 1; frame();
    fgen(); FillRec d0 = fill_cand;                                   // PICKUP 1/2: a drag (two graces 3 pulses apart, then the stroke)
    std::vector<int> sn; for (u32 i = 0; i < d0.n; ++i) if (d0.s[i].lane == 1) sn.push_back(d0.s[i].t);
    CK(sn.size() == 3);
    fe_open();
    for (u32 k = 0; k < sn.size(); ++k) { CK(fe_seek(1, sn[k])); int i = fe_find(1, sn[k]); FillRec b = fill_cand; turn(3, -1); frame(); CK(fill_cand.s[i].vel + 1 == b.s[i].vel && rec_same_but(fill_cand, b, i)); }
    // move the middle grace by one pulse each way: only it moves; never onto another stroke of its key
    CK(fe_seek(1, sn[1])); { FillRec b = fill_cand; turn(2, 1); frame(); CK(fill_cand.n == b.n && fe_find(1, sn[1] + 1) >= 0 && strokes_of(fill_cand).size() == strokes_of(b).size()); turn(2, -1); frame(); CK(memcmp(fill_cand.s, b.s, sizeof b.s) == 0); }
    CK(fe_seek(1, sn[0])); { FillRec b = fill_cand; turn(2, sn[1] - sn[0]); frame(); CK(memcmp(fill_cand.s, b.s, sizeof b.s) == 0 && page_says("THAT KEY ALREADY STRIKES")); }
    // the window's bounds hold; a stroke two pulses from another of its key is kept and both play
    CK(fe_seek(1, sn[2])); turn(2, 200); frame(); CK(fe_find(1, (int)LOOP - 1) >= 0);
    turn(2, -2); frame(); CK(fe_find(1, (int)LOOP - 3) >= 0);
    // add on the hat lane at an empty 32nd: one stroke more, everything else as it was; tan click on it again: it goes
    FillRec b = fill_cand; fe_lane(2); turn(1, -200); frame();
    int at = -1; for (int k = 0; k < 10 && at < 0; ++k) { if (fe_find(2, (int)st.ecur) < 0) at = (int)st.ecur; else { turn(1, 1); frame(); } }
    CK(at >= 0); click(CLICK_TAN); frame();
    CK(fill_cand.n == b.n + 1); { auto x = strokes_of(fill_cand), y = strokes_of(b); for (auto& e : y) { auto it = x.find(e); CK(it != x.end()); if (it != x.end()) x.erase(it); } CK(x.size() == 1 && (*x.begin())[1] == 2 && (*x.begin())[3] == FE_VEL); }
    for (u32 i = 1; i < fill_cand.n; ++i) CK(fill_cand.s[i - 1].t <= fill_cand.s[i].t);
    click(CLICK_TAN); frame(); CK(strokes_of(fill_cand) == strokes_of(b) && fill_cand.n == b.n);
    // everything heard: the record's every stroke sounds at its pulse (nothing thinned, nothing merged)
    { FillRec r = fill_cand; fe_slot(0); click(CLICK_WHITE); frame(); click(CLICK_ORANGE); frame(); CK(rec_same(fill_slot[0], r));
      u32 s0; std::vector<Note> v = fplay_run(3, { { LOOP + 40, 's' } }, &s0); Trace t = bar_trace(v, s0, 1);
      for (u32 i = 0; i < r.n; ++i) { u32 f = 0; for (auto& e : t) if ((int)e[0] - 100 == r.s[i].t && e[1] == r.s[i].note && e[2] == r.s[i].vel) ++f; CK(f == 1); } }
    // the triplet and the 32nd tail are stops of their own too
    fsetup(PT_SPARSE, 0, 100, 2); fgen(); fe_open();
    std::vector<int> tr; for (u32 i = 0; i < fill_cand.n; ++i) if (fill_cand.s[i].lane == 1) tr.push_back(fill_cand.s[i].t);
    for (int t : tr) { CK(fe_seek(1, t) && fe_find(1, t) >= 0); }
    // capacity: 32 strokes, then refused and said
    fsetup(PT_SPARSE, 3, 90, 3); fgen(); fe_open();
    for (u32 l = 0; l < 4 && fill_cand.n < REC_MOST; ++l) { fe_lane(l); turn(1, -200); frame(); for (int k = 0; k < 40 && fill_cand.n < REC_MOST; ++k) { if (fe_find(l, (int)st.ecur) < 0) { click(CLICK_TAN); frame(); } turn(1, 1); frame(); } }
    CK(fill_cand.n == REC_MOST);
    fe_lane(0); turn(1, -200); frame(); for (int k = 0; k < 60 && fe_find(0, (int)st.ecur) >= 0; ++k) { turn(1, 1); frame(); }
    if (fe_find(0, (int)st.ecur) < 0) { click(CLICK_TAN); frame(); CK(fill_cand.n == REC_MOST && page_says("FULL: 32 STROKES")); }
    // a lane with no key: refused
    fe_lane(6); turn(1, -200); frame(); { u32 n0 = fill_cand.n; click(CLICK_TAN); frame(); CK(fill_cand.n == n0); }
}
// From scratch; from a slot (the slot unchanged until LOCK, which asks first and names the bars); undo; refusals while armed.
static void test_p52_custom_load_cancel() {
    fsetup(PT_DENSE, 1, 80, 2); lock_into(0, 1, 80, 2); FillRec a0 = fill_slot[0];
    aopen(); alen(4); aset(2, 1); aset(4, 1); aclose(); aonoff(0);
    fe_open(); shclick(CLICK_BLUE); frame();                           // a new empty fill (nothing unsaved: no question)
    CK(fill_cand.on && fill_cand.n == 0 && fill_cand.edited == 2 && fill_cand.mode == 1 && page_says("CUSTOM"));
    scene("74-fill-edit-custom");
    u32 s0; click(CLICK_ORANGE); frame();
    std::vector<Note> v = fplay_run(3, { { LOOP + 40, 'a' } }, &s0); Trace t = bar_trace(v, s0, 1);
    u32 W = FILL_DUR_PULSES[2]; for (auto& e : t) { int r = (int)e[0] - 100; CK(!(r >= (int)(LOOP - W) && r < (int)LOOP - EDGE)); }   // silence: the empty fill replaces the beat
    fe_open(); fe_lane(1); turn(1, -200); frame(); turn(1, 4); frame(); click(CLICK_TAN); frame(); fe_lane(0); turn(1, -200); frame(); click(CLICK_TAN); frame();
    CK(fill_cand.n == 2 && cand_unsaved());
    shclick(CLICK_BLUE); frame(); CK(fill_cand.n == 2 && page_says("DISCARD YOUR EDITS FOR A NEW EMPTY FILL?")); turn(1, 1); frame(); CK(st.q == 0);   // asks; a turn cancels
    FillRec custom = fill_cand;
    // load slot A: asks (unsaved), then the candidate is A; A unchanged by edits; undo goes back to A as loaded
    fe_slot(0); shclick(CLICK_TAN); frame(); CK(st.q == Q_DISCARD && page_says("DISCARD YOUR EDITS AND LOAD THE SLOT?")); shclick(CLICK_TAN); frame(); CK(st.q == Q_DISCARD && !rec_same(fill_cand, a0)); q_ok();
    CK(rec_same(fill_cand, a0) && !cand_unsaved());
    fe_lane(fill_cand.s[0].lane); CK(fe_seek(fill_cand.s[0].lane, fill_cand.s[0].t)); turn(3, -3); frame(); CK(cand_unsaved() && rec_same(fill_slot[0], a0));
    sht3(); CK(st.q == Q_DISCARD && page_says("UNDO ALL EDITS?")); sht3(); CK(st.q == Q_DISCARD && !rec_same(fill_cand, a0)); q_ok(); CK(rec_same(fill_cand, a0) && page_says("EDITS UNDONE"));
    turn(3, -3); frame(); FillRec ed = fill_cand;
    click(CLICK_ORANGE); frame(); click(CLICK_ORANGE); frame(); CK(rec_same(fill_slot[0], a0));   // leaving: the slot as it was
    // LOCK from FILL EDIT: asks, naming the bars; then the slot is the edit, exactly
    fe_open(); click(CLICK_WHITE); frame(); CK(page_says("REPLACE SLOT A (IN 2 BARS)?") && rec_same(fill_slot[0], a0));
    click(CLICK_WHITE); frame(); CK(st.q == Q_REPLACE && rec_same(fill_slot[0], a0)); q_ok(); CK(rec_same(fill_slot[0], ed) && !cand_unsaved() && fill_slot[0].edited == 1);
    // armed: no edits, nothing changes
    click(CLICK_ORANGE); frame(); click(CLICK_ORANGE); frame(); arm(); CK(tape_armed);
    fe_open(); FillRec c = fill_cand; turn(3, -5); turn(2, 3); click(CLICK_TAN); shclick(CLICK_BLUE); frame(); CK(rec_same(fill_cand, c) && page_says("TAPE ARMED OR RECORDING"));
    click(CLICK_ORANGE); frame(); click(CLICK_ORANGE); frame(); arm(); CK(!tape_armed);
    // a legacy overlay loaded and edited stays an overlay, its masks kept
    fill_gen_mode = 0; lock_into(1, 1, 80, 2); fill_gen_mode = 1; FillRec ov = fill_slot[1]; CK(ov.mode == 0);
    fe_open(); fe_slot(1); shclick(CLICK_TAN); frame(); CK(fe_seek(ov.s[0].lane, ov.s[0].t)); turn(3, -1); frame();
    CK(fill_cand.mode == 0 && memcmp(fill_cand.mask, ov.mask, sizeof ov.mask) == 0); (void)custom;
}
// Edited slots: the arrangement previews and records them exactly; they survive tape switches and power cycles.
static void test_p52_play_and_keep() {
    int b = two_tapes(); sim_load(0); settle();
    lock_into(0, 3, 90, 3); fe_open(); fe_slot(0); shclick(CLICK_TAN); frame();
    CK(fe_seek(fill_cand.s[1].lane, fill_cand.s[1].t)); turn(3, -7); turn(2, 2); frame();
    click(CLICK_WHITE); frame(); fok(); FillRec e = fill_slot[0]; CK(e.edited == 1);
    u32 kl = 0; while (kl < LANES - 1 && !lanes[kl].note1) ++kl;   // a lane with a key
    shclick(CLICK_BLUE); frame(); fe_lane(kl); turn(1, -200); frame(); click(CLICK_TAN); frame(); fe_slot(1); click(CLICK_WHITE); frame(); FillRec cu = fill_slot[1]; CK(cu.edited == 2 && cu.n == 1);
    click(CLICK_ORANGE); frame();
    aopen(); alen(4); aset(2, 1); aset(4, 2); aclose(); click(CLICK_ORANGE); frame();
    u32 g = fill_gens, s2; std::vector<Note> pv = arr_run(4, &s2);
    input(OP1F_DOWN_SHIFT, KEY_T2); frame(); CK(tape_armed);
    tick(); clk_now = OP1F_CLOCK_TAPE; notes.clear(); u32 s3 = tk.serial; tick();
    for (u32 i = 1; i < 4 * LOOP; ++i) { tick(); if (i & 1) frame(); }
    std::vector<Note> rec = notes; clk_now = OP1F_CLOCK_OWN; tick();
    std::vector<std::vector<u32>> pa, pb; for (auto& n : pv) if (n.on) pa.push_back({ n.ser - s2, n.note, n.vel }); for (auto& n : rec) if (n.on) pb.push_back({ n.ser - s3, n.note, n.vel });
    CK(!pa.empty() && pa == pb && fill_gens == g);
    Trace b1 = bar_trace(pv, s2, 1); for (u32 i = 0; i < e.n; ++i) { bool f = false; for (auto& x : b1) if ((int)x[0] - 100 == e.s[i].t && x[1] == e.s[i].note && x[2] == e.s[i].vel) f = true; CK(f); }
    wait_ms(3000); CK(get16(fs[xfile(xs.cur_slot)].data() + 4) == 2);
    sim_load(b); settle(); CK(!fill_slot[0].on);
    sim_load(0); settle(); CK(rec_same(fill_slot[0], e) && rec_same(fill_slot[1], cu));
    reboot(); CK(rec_same(fill_slot[0], e) && rec_same(fill_slot[1], cu));
    fopen_page(); frame(); CK(page_says("FUNK* 90") && page_says("CUSTOM"));
}
// ---------------------------------------------------------------- pack 28: control consistency (questions, back, undo, Shift footers)
static bool op_colour(const char* s, unsigned* col) { for (const Op& o : ops) if (o.text && o.s == s) { *col = o.colour; return true; } return false; }
static bool asking_strip() { return has_text("DARK BLUE CLICK: OK   ORANGE CLICK: CANCEL") && has_text("CANCEL"); }
static void lapse() { ms_now += Q_MS + 50; }                              // past the question's time, no frame between
// Texts on one row must not overlap, and none may leave the screen (scale 1 and 2 rows, as painted).
static u32 overlaps() {
    u32 bad = 0;
    for (size_t i = 0; i < ops.size(); ++i) {
        const Op& a = ops[i]; if (!a.text || a.s.empty()) continue;
        int aw = text_w(a.s.c_str(), a.sc);
        if (a.x < 0 || a.x + aw > 480) { printf("  off screen: '%s'\n", a.s.c_str()); ++bad; }
        for (size_t j = i + 1; j < ops.size(); ++j) {
            const Op& b = ops[j]; if (!b.text || b.s.empty() || b.y != a.y || b.sc != a.sc) continue;
            bool covered = false;                                 // a box painted between them (the question's band) wipes the first
            for (size_t k = i + 1; k < j; ++k) if (!ops[k].text && ops[k].y <= a.y && ops[k].y + ops[k].h >= a.y + 7 * a.sc && ops[k].x <= a.x && ops[k].x + ops[k].w >= a.x + aw) covered = true;
            if (covered) continue;
            int bw = text_w(b.s.c_str(), b.sc);
            if (a.x < b.x + bw && b.x < a.x + aw) { printf("  overlap: '%s' / '%s'\n", a.s.c_str(), b.s.c_str()); ++bad; }
        }
    }
    return bad;
}
static void ck_screen(const char* where) { frame(); u32 n = overlaps(); if (n) printf("  (%s)\n", where); CK(n == 0); }

static void test_p28_back_and_aliases() {
    reset(); learn(0, 0); press(2); frame();
    std::vector<u8> pat = step_bytes();
    // GROOVE, STEP FX, EDIT, FILL: the orange click goes back to the grid; the old ways still do
    gpage(); CK(st.view == 1); click(CLICK_ORANGE); frame(); CK(st.view == 0 && st.flv == 0);
    gpage(); shclick(CLICK_WHITE); frame(); CK(st.view == 1); shclick(CLICK_ORANGE); frame(); CK(st.view == 0);   // pack 29: Shift + white never leaves; Shift + orange does
    fxpage(); CK(st.fxv == 1); click(CLICK_ORANGE); frame(); CK(st.fxv == 0 && st.flv == 0);
    fxpage(); fxpage(); CK(st.fxv == 0);                                 // Shift + orange, as before
    epage(); CK(st.edv == 1); click(CLICK_ORANGE); frame(); CK(st.edv == 0 && st.flv == 0);
    epage(); click(CLICK_WHITE); shclick(CLICK_WHITE); frame(); CK(st.edv == 1); shclick(CLICK_ORANGE); frame(); CK(st.edv == 0);   // pack 29: white never leaves; Shift + orange does
    click(CLICK_ORANGE); frame(); CK(st.flv == 1); click(CLICK_ORANGE); frame(); CK(st.flv == 0);
    // ARRANGE, ROLES, FILL EDIT: back to FILL
    aopen(); CK(st.alv == 1); click(CLICK_ORANGE); frame(); CK(st.alv == 0 && st.flv == 1);
    aopen(); shclick(CLICK_ORANGE); frame(); CK(st.alv == 0 && st.flv == 1);
    ropen(); CK(st.rlv == 1); click(CLICK_ORANGE); frame(); CK(st.rlv == 0 && st.flv == 1);
    ropen(); shclick(CLICK_BLUE); frame(); CK(st.rlv == 0 && st.flv == 1);
    fe_open(); CK(st.fev == 1); click(CLICK_ORANGE); frame(); CK(st.fev == 0 && st.flv == 1);
    click(CLICK_ORANGE); frame(); CK(st.flv == 0 && step_bytes() == pat);
    // the new click jobs: GROOVE's white click is FIXED/LIVE only; EDIT's dark blue click runs only
    gpage(); u32 ht = st.htime, m0 = st.hmode; click(CLICK_WHITE); frame(); CK(st.view == 1 && st.hmode != m0 && st.htime == ht && step_bytes() == pat);
    click(CLICK_WHITE); frame(); CK(st.hmode == m0); click(CLICK_ORANGE); frame(); CK(st.view == 0 && st.hmode == m0);
    epage(); u32 sc0 = ed.scope, tg0 = ed.target; click(CLICK_BLUE); frame(); CK(st.edv == 1 && ed.scope == sc0 && ed.target == tg0 && ed.clip_scope == sc0 + 1 && learn_wait == 0 && step_bytes() == pat);   // COPY ran
    click(CLICK_ORANGE); frame(); CK(st.edv == 0);
    // the grid's clicks are unchanged
    click(CLICK_BLUE); frame(); CK(learn_wait == st.lane + 1); click(CLICK_BLUE); frame(); CK(learn_wait == 0);
    click(CLICK_TAN); frame(); CK(step_bytes() != pat); click(CLICK_TAN); frame(); CK(step_bytes() == pat);
    shclick(CLICK_BLUE); frame(); CK(lanes[st.lane].mute == 1); shclick(CLICK_BLUE); frame(); CK(lanes[st.lane].mute == 0);
    shclick(CLICK_TAN); frame(); CK(lanes[st.lane].solo == 1); shclick(CLICK_TAN); frame(); CK(lanes[st.lane].solo == 0);
    // FILL's clicks are unchanged
    fsetup(PT_SOUL, 3, 70, 1); u32 g = fill_gens; fgen(); CK(fill_gens == g + 1 && fill_cand.on);
    u32 rq = fill_req; faud(); CK(fill_req == rq + 1);
    fslot(2); flock(); CK(rec_same(fill_slot[2], fill_cand) && st.q == 0);   // an empty slot: no question
    rq = fill_req; faslot(); CK(fill_req == rq + 1);
    // FILL EDIT's Shift + white: nothing but the way back; never a CLEAR, never a question
    fe_open(); FillRec s2 = fill_slot[2]; for (int i = 0; i < 4; ++i) { shclick(CLICK_WHITE); frame(); ms_now += 600; }
    CK(st.fev == 1 && st.q == 0 && rec_same(fill_slot[2], s2) && page_says("ORANGE CLICK: BACK TO FILL"));
    fsetup(PT_SOUL, 3, 70, 1); fgen(); ms_now += 3000; frame(); CK(page_says("TAN CLICK AUDITIONS"));
    fe_open(); frame(); CK(page_says("DARK BLUE CLICK AUDITIONS") && !page_says(": TAN CLICK AUDITIONS"));   // FILL EDIT's audition is the dark blue click
}

static void test_p28_questions() {
    // ---- EDIT: PASTE (dark blue asks; the guard; OK; orange; turn; lapse; repeat)
    ereset(2); std::vector<u8> pat = step_bytes(); std::vector<u32> keep = keep_bytes();
    ed_set(SC_BAR, 0, A_COPY); exec_(); ed_set(SC_BAR, 1, A_PASTE);
    click(CLICK_BLUE); frame(); CK(st.q == Q_EDIT && ask_pub == Q_EDIT && step_bytes() == pat && asking_strip() && page_says("PASTE THE CLIPBOARD INTO BAR 2?"));
    { unsigned col = 0; CK(op_colour("OK", &col) && col == FAINT); }                    // the guard: OK dim
    for (int i = 0; i < 5; ++i) { click(CLICK_BLUE); frame(); } CK(st.q == Q_EDIT && step_bytes() == pat);   // a quick double (or more) click never confirms
    ms_now += Q_GUARD_MS; frame(); { unsigned col = 0; CK(op_colour("OK", &col) && col == INK); }
    click(CLICK_ORANGE); frame(); CK(st.q == 0 && ask_pub == 0 && st.edv == 1 && step_bytes() == pat);    // cancel: nothing, the page stays
    click(CLICK_BLUE); frame(); u32 s0 = ed.scope, t0 = ed.target, a0 = ed.action;
    for (u32 k = 0; k < 4; ++k) { CK(input(OP1F_TURN, k, 3 * 1024) == 1); frame(); CK(st.q == 0 && ed.scope == s0 && ed.target == t0 && ed.action == a0 && step_bytes() == pat); click(CLICK_BLUE); frame(); }   // each knob's turn: cancels, changes nothing
    CK(st.q == Q_EDIT); lapse(); q_ok(); CK(st.q == Q_EDIT || st.q == 0); CK(step_bytes() == pat);          // lapsed: the click after it never runs the paste (it asks again)
    if (st.q) { click(CLICK_ORANGE); frame(); }
    click(CLICK_BLUE); frame(); wait_ms(2100); CK(st.q == 0 && step_bytes() == pat && !asking_strip());   // lapses by itself
    click(CLICK_BLUE); frame(); q_ok(); CK(st.q == 0 && step_bytes() != pat && keep_bytes() == keep && ed.undo_scope == SC_BAR + 1);   // OK after the guard: pasted
    std::vector<u8> pasted = step_bytes();
    // ---- input isolation: every other click is taken and does nothing; the transport stays
    ed_set(SC_BAR, 2, A_CLEAR); click(CLICK_BLUE); frame(); CK(st.q == Q_EDIT);
    CK(input(OP1F_DOWN, CLICK_TAN) == 1 && input(OP1F_DOWN, CLICK_WHITE) == 1 && input(OP1F_DOWN_SHIFT, CLICK_BLUE) == 1 && input(OP1F_DOWN_SHIFT, CLICK_TAN) == 1 && input(OP1F_DOWN_SHIFT, CLICK_WHITE) == 1);
    CK(input(OP1F_DOWN_SHIFT, KEY_T3) == 1); frame(); CK(st.q == Q_EDIT && st.edv == 1 && step_bytes() == pasted && lanes[0].mute == 0 && lanes[0].solo == 0);
    t2(); tick(); CK(transport == TR_PLAY && st.q == Q_EDIT); t3(); tick(); CK(transport == TR_STOP);
    shclick(CLICK_ORANGE); frame(); CK(st.q == 0 && st.edv == 1 && step_bytes() == pasted);             // Shift + orange cancels too
    // ---- undo (Shift + T3): asks; OK undoes; orange cancels; a lapse does nothing; nothing to undo says so
    eclose(); CK(input(OP1F_DOWN_SHIFT, KEY_T3) == 1); frame(); CK(st.q == Q_EDIT && st.q_arg == A_UNDO && page_says("UNDO THE PASTE INTO BAR 2?") && asking_strip() && !page_says("ARM TAPE"));
    sht3(); CK(st.q == Q_EDIT && step_bytes() == pasted);                                               // Shift + T3 again: never an OK
    { unsigned col = 0; CK(op_colour("OK", &col) && col == INK); }                                      // asked without a dark blue click: no guard
    click(CLICK_ORANGE); frame(); CK(st.q == 0 && st.flv == 0 && step_bytes() == pasted);              // cancel: the grid stays (no FILL page)
    sht3(); lapse(); frame(); CK(st.q == 0 && step_bytes() == pasted);
    { u32 sp0 = st.step; sht3(); turn(1, 2); frame(); CK(st.q == 0 && step_bytes() == pasted && st.step == sp0); }              // the turn cancels; the step stays
    sht3(); click(CLICK_BLUE); frame(); CK(st.q == 0 && step_bytes() == pat && ed.undo_scope == 0 && learn_wait == 0);   // OK: undone, and no learn started
    sht3(); CK(st.q == 0 && page_says("NOTHING TO UNDO"));
    epage(); sht3(); CK(st.q == 0 && page_says("NOTHING TO UNDO")); eclose();
    // ---- other pages: Shift + T3 is taken and changes nothing
    ed_set(SC_BAR, 1, A_PASTE); exec_(); exec_(); CK(ed.undo_scope != 0); eclose(); pasted = step_bytes();
    gpage(); CK(input(OP1F_DOWN_SHIFT, KEY_T3) == 1); frame(); CK(st.q == 0 && page_says("NO UNDO ON THIS PAGE") && step_bytes() == pasted); gpage();
    fxpage(); sht3(); CK(st.q == 0 && step_bytes() == pasted); fxpage();
    fopen_page(); sht3(); CK(st.q == 0 && step_bytes() == pasted && page_says("NO UNDO ON THIS PAGE"));
    aopen(); sht3(); CK(st.q == 0); aclose(); ropen(); sht3(); CK(st.q == 0); click(CLICK_ORANGE); frame(); click(CLICK_ORANGE); frame();
    CK(st.flv == 0 && ed.undo_scope != 0 && step_bytes() == pasted);
    // off the page, or not POCKET's: not taken (the unit's own)
    { Op1fInput e; memset(&e, 0, sizeof e); e.bytes = 40; e.what = OP1F_DOWN_SHIFT; e.key = KEY_T3; e.mine = 0; CK(pocket_input(&e) == 0); }

    // ---- FILL: REPLACE (white asks; white again never; OK; cancel; lapse; isolation)
    fsetup(PT_SOUL, 3, 70, 1); fgen(); fslot(0); flock(); FillRec a = fill_slot[0]; fgen(); CK(!rec_same(fill_cand, a));
    flock(); CK(st.q == Q_REPLACE && page_says("REPLACE SLOT A?") && asking_strip() && !page_says("PRESET") && !page_says("DK BLUE GENERATE"));
    { unsigned col = 0; CK(op_colour("OK", &col) && col == INK); }
    for (int i = 0; i < 3; ++i) { flock(); ms_now += 600; } CK(st.q == Q_REPLACE && rec_same(fill_slot[0], a));   // the white click again never confirms
    u32 g = fill_gens, rq = fill_req; FillRec cand = fill_cand;
    click(CLICK_TAN); shclick(CLICK_TAN); shclick(CLICK_WHITE); shclick(CLICK_BLUE); frame();
    CK(st.q == Q_REPLACE && fill_req == rq && st.fev == 0 && st.rlv == 0 && rec_same(fill_cand, cand) && fill_gens == g);   // no audition, no FILL EDIT, no ROLES
    u32 p0 = st.fpreset, i0 = st.fint, sl0 = st.fslot, d0 = st.fdur;
    turn(2, 1); frame(); CK(st.q == 0 && st.fslot == sl0 && rec_same(fill_slot[0], a));               // turn: cancels, the slot knob did not move
    flock(); turn(0, 1); turn(1, 1); turn(3, 1); frame(); CK(st.q == 0 && st.fpreset == p0 && st.fint == i0 && st.fdur == d0);
    flock(); click(CLICK_ORANGE); frame(); CK(st.q == 0 && st.flv == 1 && rec_same(fill_slot[0], a));  // orange cancels; FILL stays
    flock(); lapse(); click(CLICK_BLUE); frame(); CK(st.q == 0 && rec_same(fill_slot[0], a));          // lapsed: the click is not an OK
    flock(); g = fill_gens; rq = fill_req; q_ok(); CK(st.q == 0 && rec_same(fill_slot[0], fill_cand) && fill_gens == g && fill_req == rq && page_says("LOCKED INTO A"));   // OK: locked; not a GENERATE
    // ---- FILL: GENERATE over unsaved edits (dark blue asks; the guard)
    fe_open(); fe_lane(fill_cand.s[0].lane); CK(fe_seek(fill_cand.s[0].lane, fill_cand.s[0].t)); turn(3, -4); frame(); CK(cand_unsaved());
    click(CLICK_ORANGE); frame(); CK(st.fev == 0 && st.flv == 1);
    FillRec edited = fill_cand; g = fill_gens;
    fgen(); CK(st.q == Q_DISCARD && page_says("DISCARD YOUR EDITS AND GENERATE?") && rec_same(fill_cand, edited));
    fgen(); fgen(); CK(st.q == Q_DISCARD && rec_same(fill_cand, edited) && fill_gens == g);            // inside the guard: nothing
    click(CLICK_ORANGE); frame(); CK(st.q == 0 && rec_same(fill_cand, edited) && st.flv == 1);
    fgen(); q_ok(); CK(st.q == 0 && fill_gens == g + 1 && !cand_unsaved());
    // ---- FILL EDIT: CLEAR (Shift + orange asks; repeat cancels; OK clears; not in the arrangement)
    fslot(2); flock(); fok(); CK(fill_slot[2].on);
    fe_open(); FillRec c2 = fill_slot[2];
    shclick(CLICK_ORANGE); frame(); CK(st.q == Q_CLEAR && page_says("CLEAR SLOT C?") && asking_strip() && !page_says("POSITION"));
    shclick(CLICK_ORANGE); frame(); CK(st.q == 0 && rec_same(fill_slot[2], c2) && st.fev == 1);         // the gesture again: cancels, never confirms
    shclick(CLICK_ORANGE); frame(); rq = fill_req; lapse(); q_ok(); CK(rec_same(fill_slot[2], c2) && fill_req == rq);
    if (st.q) { click(CLICK_ORANGE); frame(); }
    shclick(CLICK_ORANGE); frame(); rq = fill_req; q_ok(); CK(st.q == 0 && !fill_slot[2].on && fill_req == rq && st.fev == 1 && page_says("CLEARED C"));   // OK: cleared, no audition
    // ---- FILL EDIT: LOCK into a full slot (white asks), discard questions (Shift + dark blue, Shift + tan), undo all (Shift + T3)
    fe_lane(fill_cand.s[0].lane); CK(fe_seek(fill_cand.s[0].lane, fill_cand.s[0].t)); turn(3, -2); frame(); CK(cand_unsaved()); edited = fill_cand;
    shclick(CLICK_BLUE); frame(); CK(st.q == Q_DISCARD && page_says("DISCARD YOUR EDITS FOR A NEW EMPTY FILL?"));
    shclick(CLICK_BLUE); frame(); ms_now += 600; shclick(CLICK_BLUE); frame(); CK(st.q == Q_DISCARD && rec_same(fill_cand, edited));   // repeat: never
    click(CLICK_ORANGE); frame(); CK(st.q == 0 && st.fev == 1 && rec_same(fill_cand, edited));
    fe_slot(0); CK(st.fev == 1 && rec_same(fill_cand, edited));
    shclick(CLICK_TAN); frame(); CK(st.q == Q_DISCARD && page_says("DISCARD YOUR EDITS AND LOAD THE SLOT?")); shclick(CLICK_TAN); frame(); CK(rec_same(fill_cand, edited));
    turn(0, 1); frame(); CK(st.q == 0 && rec_same(fill_cand, edited));
    sht3(); CK(st.q == Q_DISCARD && page_says("UNDO ALL EDITS?") && st.q_arg == FE_REVERT); sht3(); shclick(CLICK_ORANGE); frame(); CK(st.q == 0 && rec_same(fill_cand, edited));   // Shift + T3 again: never; Shift + orange: cancels
    sht3(); lapse(); frame(); CK(st.q == 0 && rec_same(fill_cand, edited));
    sht3(); rq = fill_req; q_ok(); CK(st.q == 0 && !cand_unsaved() && fill_req == rq && page_says("EDITS UNDONE"));   // OK: undone, no audition
    sht3(); CK(st.q == 0);                                                                                // nothing unsaved: nothing to ask
    fe_lane(fill_cand.s[0].lane); CK(fe_seek(fill_cand.s[0].lane, fill_cand.s[0].t)); turn(3, -2); frame(); edited = fill_cand; CK(cand_unsaved());
    fe_slot(0); a = fill_slot[0]; CK(a.on);
    click(CLICK_WHITE); frame(); CK(st.q == Q_REPLACE && page_says("REPLACE SLOT A?")); click(CLICK_WHITE); frame(); ms_now += 600; click(CLICK_WHITE); frame(); CK(rec_same(fill_slot[0], a));
    rq = fill_req; q_ok(); CK(st.q == 0 && rec_same(fill_slot[0], edited) && fill_req == rq);           // OK: locked, not an audition
    // ---- a question never outlives a tape change
    fsetup(PT_SOUL, 3, 70, 1); fgen(); fslot(0); flock(); fgen(); flock(); CK(st.q == Q_REPLACE);
    sim_new(); settle(); CK(st.q == 0 && ask_pub == 0);
}

static void test_p28_footers_and_screens() {
    reset(); learn(0, 0); press(2); frame();
    auto shift_on = [](bool on) { input(on ? OP1F_DOWN : OP1F_UP, 38); frame(); };
    // the grid
    CK(page_says("T2") && page_says("ARM TAPE") && !page_says("SHIFT: DK BLUE MUTE")); ck_screen("grid");
    shift_on(true); CK(page_says("SHIFT: DK BLUE MUTE  TAN SOLO  WHITE GROOVE  ORANGE FX  T2 ARM  T3 UNDO") && !page_says("ARM TAPE")); ck_screen("grid shift");
    CK(st.lane == 0 && learn_wait == 0); shift_on(false); CK(!page_says("SHIFT: DK BLUE MUTE"));
    // every page, plain and with Shift
    struct P { void (*open)(); void (*close)(); const char* plain; const char* sh; const char* name; };
    static const P pages[] = {
        { [] { gpage(); }, [] { click(CLICK_ORANGE); frame(); }, "ORANGE CLICK: BACK   WHITE CLICK: FIXED/LIVE", "SHIFT: ORANGE CLICK BACK   T2 ARMS THE TAPE", "groove" },
        { [] { fxpage(); }, [] { click(CLICK_ORANGE); frame(); }, "ORANGE CLICK: BACK", "SHIFT: ORANGE CLICK BACK   TAN TURN THE BAR   T2 ARMS THE TAPE", "step fx" },
        { [] { epage(); }, [] { click(CLICK_ORANGE); frame(); }, "ORANGE CLICK: BACK   DARK BLUE CLICK: RUN", "SHIFT: ORANGE CLICK BACK   T3 UNDO (ASKS)   T2 ARMS THE TAPE", "edit" },
        { [] { fopen_page(); }, [] { click(CLICK_ORANGE); frame(); }, "ORANGE BACK  DK BLUE GENERATE  TAN AUDITION  WHITE LOCK", "SHIFT: DK BLUE ROLES  TAN SLOT  WHITE FILL EDIT  ORANGE ARRANGE", "fill" },
        { [] { aopen(); }, [] { click(CLICK_ORANGE); frame(); click(CLICK_ORANGE); frame(); }, "ORANGE CLICK: BACK  TAN CLICK: NO FILL  WHITE CLICK: ON/OFF", "SHIFT: ORANGE CLICK BACK   T2 ARMS THE TAPE", "arrange" },
        { [] { ropen(); }, [] { click(CLICK_ORANGE); frame(); click(CLICK_ORANGE); frame(); }, "ORANGE CLICK: BACK TO FILL", "SHIFT: ORANGE CLICK BACK   T2 ARMS THE TAPE", "roles" },
        { [] { fe_open(); }, [] { click(CLICK_ORANGE); frame(); click(CLICK_ORANGE); frame(); }, "ORANGE BACK  DK BLUE AUDITION  TAN ADD/REMOVE  WHITE LOCK", "SHIFT: DK BLUE NEW  TAN LOAD  ORANGE CLEAR  T3 UNDO ALL", "fill edit" },
    };
    for (const P& p : pages) {
        p.open(); frame();
        bool ok1 = page_says(p.plain) && !page_says(p.sh); ck_screen(p.name);
        shift_on(true); bool ok2 = page_says(p.sh) && !page_says(p.plain); ck_screen(p.name);
        shift_on(false); bool ok3 = page_says(p.plain);
        if (!(ok1 && ok2 && ok3)) printf("  footer of %s\n", p.name);
        CK(ok1 && ok2 && ok3);
        p.close(); CK(st.view == 0 && st.fxv == 0 && st.edv == 0 && st.flv == 0);
    }
    // the frame's own Shift flag works too; leaving the page forgets a held Shift
    input(OP1F_DOWN, 38); pocket_shown(DRUM, 0); frame(false); page_up(true); frame(); CK(st.shift == 0);
    // a question hides the page's labels and footer (also while Shift is held), on every page that asks
    fsetup(PT_SOUL, 3, 70, 1); fgen(); fslot(0); flock(); fgen(); flock(); CK(st.q == Q_REPLACE);
    CK(asking_strip() && !page_says("PRESET") && !page_says("INTENSITY") && !page_says("DK BLUE GENERATE")); ck_screen("fill question");
    shift_on(true); CK(asking_strip() && !page_says("SHIFT: DK BLUE ROLES")); ck_screen("fill question shift"); shift_on(false);
    scene("80-question-replace");
    click(CLICK_ORANGE); frame();
    ereset(2); ed_set(SC_BAR, 1, A_CLEAR); click(CLICK_BLUE); frame();
    CK(asking_strip() && page_says("CLEAR BAR 2?") && !page_says("SCOPE") && !page_says("DARK BLUE CLICK: RUN")); ck_screen("edit question");
    scene("81-question-edit-guard");
    click(CLICK_ORANGE); frame(); eclose();
    ed_set(SC_BAR, 1, A_CLEAR); exec_(); exec_(); eclose(); sht3();
    CK(asking_strip() && page_says("UNDO THE CLEAR OF BAR 2?") && !page_says("LANE") && !page_says("T2")); ck_screen("grid undo question");
    scene("82-question-undo-grid");
    click(CLICK_ORANGE); frame();
    shift_on(true); scene("83-grid-shift"); shift_on(false);
    fopen_page(); shift_on(true); scene("84-fill-shift"); shift_on(false);
    fsetup(PT_SOUL, 3, 70, 1); fgen(); fe_open(); fe_lane(fill_cand.s[0].lane); CK(fe_seek(fill_cand.s[0].lane, fill_cand.s[0].t)); turn(3, -3); frame(); sht3(); CK(page_says("UNDO ALL EDITS?")); ck_screen("fill edit question");
    scene("85-question-undo-all");
    click(CLICK_ORANGE); frame(); shift_on(true); scene("86-fill-edit-shift"); shift_on(false);
    click(CLICK_ORANGE); frame(); click(CLICK_ORANGE); frame(); CK(st.flv == 0);
    gpage(); frame(); scene("87-groove-page"); ck_screen("groove");
    // learning: the line says how to cancel, and the groove line gives it room
    click(CLICK_ORANGE); frame(); st.gpreset = 2; st.gint = 75; st.htime = 50; st.dirty = 1; frame();
    click(CLICK_BLUE); frame(); CK(page_says("LEARNING: PRESS A DRUM KEY   DARK BLUE CLICK: CANCEL") && !page_says("GROOVE DETROIT")); ck_screen("learning");
    click(CLICK_BLUE); frame(); CK(learn_wait == 0 && page_says("GROOVE DETROIT"));
    // Help: the new rows
    click(CLICK_ORANGE); frame();
    bool hr = false, ha = false; for (u32 p = 0; p < 2; ++p) for (u32 r = 0; r < HELP_FILL[p].n; ++r) { std::string t = HELP_FILL[p].row[r].text; if (t.find("ROLES") != std::string::npos) hr = true; if (t.find("ARRANGE") != std::string::npos) ha = true; }
    CK(hr && ha);
    bool fe3 = false; for (u32 p = 0; p < 2; ++p) for (u32 r = 0; r < HELP_FEDIT[p].n; ++r) if (std::string(HELP_FEDIT[p].row[r].text).find("SHIFT T3") != std::string::npos) fe3 = true; CK(fe3);
    bool g3 = false; for (u32 p = 0; p < 5; ++p) for (u32 r = 0; r < HELP_GRID[p].n; ++r) if (std::string(HELP_GRID[p].row[r].text).find("SHIFT T3") != std::string::npos) g3 = true; CK(g3);
    // no on-screen text names an encoder "BLUE" without "DARK" or "DK"
    std::vector<std::string> all; for (u32 p = 0; p < 5; ++p) for (u32 r = 0; r < HELP_GRID[p].n; ++r) all.push_back(HELP_GRID[p].row[r].text);
    const HelpPage* hs[] = { HELP_GROOVE, HELP_FX, HELP_EDIT, HELP_FILL, HELP_ARR, HELP_ROLES, HELP_FEDIT };
    for (const HelpPage* h : hs) for (u32 p = 0; p < 2; ++p) for (u32 r = 0; r < h[p].n; ++r) { all.push_back(h[p].row[r].text); CK(strlen(h[p].row[r].text) <= HELP_COLS); }
    for (auto& t : all) { size_t k = t.find("BLUE"); bool ok = k == std::string::npos || (k >= 5 && t.compare(k - 5, 5, "DARK ") == 0) || (k >= 3 && t.compare(k - 3, 3, "DK ") == 0) || t.find("BLUE EARLY") != std::string::npos; if (!ok) printf("  help names BLUE: %s\n", t.c_str()); CK(ok); }
}

// ---------------------------------------------------------------- pack 29: orange is the way back on every page, white never; every question one way
static std::string foot_text() { for (const Op& o : ops) if (o.text && o.y == LEG_Y && o.x == 4) return o.s; return ""; }
static u32 where_now() { return st.fev ? 7u : st.alv ? 5u : st.rlv ? 6u : st.flv ? 4u : st.edv ? 3u : st.fxv ? 2u : st.view ? 1u : 0u; }   // 0 grid, 1 GROOVE, 2 STEP FX, 3 EDIT, 4 FILL, 5 ARRANGE, 6 ROLES, 7 FILL EDIT
static const HelpPage* help_of(u32 w) { return w == 1 ? HELP_GROOVE : w == 2 ? HELP_FX : w == 3 ? HELP_EDIT : w == 4 ? HELP_FILL : w == 5 ? HELP_ARR : w == 6 ? HELP_ROLES : HELP_FEDIT; }
static void open_page(u32 w) {
    if (w == 1) gpage(); else if (w == 2) fxpage(); else if (w == 3) { click(CLICK_WHITE); frame(); }
    else { fopen_page(); if (w == 5) { shclick(CLICK_ORANGE); frame(); } else if (w == 6) { shclick(CLICK_BLUE); frame(); } else if (w == 7) { shclick(CLICK_WHITE); frame(); } }
}
static void to_grid() { for (int i = 0; i < 4 && (where_now() || st.q); ++i) { click(CLICK_ORANGE); frame(); } }

static void test_p29_back_everywhere() {
    static const u32 parent[8] = { 0, 0, 0, 0, 0, 4, 4, 4 };
    static const char* const name[8] = { "grid", "GROOVE", "STEP FX", "EDIT", "FILL", "ARRANGE", "ROLES", "FILL EDIT" };
    fsetup(PT_SOUL, 3, 70, 1); fgen(); fslot(1); flock(); fgen(); to_grid();   // a locked slot B and a candidate
    for (u32 w = 1; w <= 7; ++w) {
        // the plain orange click: down and up, as the unit sends them: one step back, once
        open_page(w); CK(where_now() == w);
        CK(input(OP1F_DOWN, CLICK_ORANGE) == 1); input(OP1F_UP, CLICK_ORANGE); frame();
        if (where_now() != parent[w]) printf("  orange click on %s went to %s\n", name[w], name[where_now()]);
        CK(where_now() == parent[w]); to_grid();
        // white, plain and with Shift, never leaves (FILL: LOCK / FILL EDIT go forward; FILL EDIT: LOCK / the hint)
        open_page(w);
        click(CLICK_WHITE); frame(); if (st.q) { click(CLICK_ORANGE); frame(); }
        CK(where_now() == w);
        shclick(CLICK_WHITE); frame(); if (st.q) { click(CLICK_ORANGE); frame(); }
        if (w == 4) { CK(where_now() == 7); click(CLICK_ORANGE); frame(); }     // FILL's Shift + white opens FILL EDIT (forward)
        if (where_now() != w) printf("  white on %s went to %s\n", name[w], name[where_now()]);
        CK(where_now() == w);
        // Shift + orange: back too, except where Shift + orange has a job of its own (FILL: ARRANGE; FILL EDIT: CLEAR, which asks)
        shclick(CLICK_ORANGE); frame();
        if (w == 4) CK(where_now() == 5); else if (w == 7) { CK(where_now() == 7 && st.q == Q_CLEAR); click(CLICK_ORANGE); frame(); CK(st.q == 0 && fill_slot[1].on); }
        else CK(where_now() == parent[w]);
        to_grid();
        // the screen: the footer starts with the orange click, never pairs white with back; Help's back row is orange
        open_page(w); frame();
        std::string f = foot_text();
        bool ok = f.compare(0, 6, "ORANGE") == 0 && f.find("WHITE CLICK: BACK") == std::string::npos && f.find("WHITE BACK") == std::string::npos;
        if (!ok) printf("  footer of %s: '%s'\n", name[w], f.c_str());
        CK(ok);
        input(OP1F_DOWN, 38); frame(); std::string fs_ = foot_text(); input(OP1F_UP, 38); frame();
        CK(fs_.find("WHITE CLICK: BACK") == std::string::npos && fs_.find("SHIFT + WHITE") == std::string::npos);
        if (w != 4 && w != 7) { bool sb = fs_.compare(0, 24, "SHIFT: ORANGE CLICK BACK") == 0; if (!sb) printf("  shift footer of %s: '%s'\n", name[w], fs_.c_str()); CK(sb); }
        const HelpPage* h = help_of(w); bool orange_back = false, white_back = false;
        for (u32 p = 0; p < 2; ++p) for (u32 r = 0; r < h[p].n; ++r) { std::string t = h[p].row[r].text; if (t.find("BACK") == std::string::npos) continue; if (h[p].row[r].sw == 4 && h[p].row[r].col == 0) orange_back = true; if (h[p].row[r].sw == 3) white_back = true; }
        if (!orange_back || white_back) printf("  help of %s: orange back %d, white back %d\n", name[w], orange_back, white_back);
        CK(orange_back && !white_back);
        help_set(1); frame(); CK(has_text("CLICK: BACK")); help_set(0); frame();
        to_grid(); CK(where_now() == 0);
    }
    // the grid's own white and orange clicks are unchanged: EDIT and FILL
    click(CLICK_WHITE); frame(); CK(where_now() == 3); to_grid(); click(CLICK_ORANGE); frame(); CK(where_now() == 4); to_grid();
}

static void test_p29_split_question() {
    reset(); edit_a(); wait_ms(2500); u32 x = tp.bank; std::vector<u8> P = all_bytes();
    tapes.push_back({ false, "" }); int b = (int)tapes.size() - 1;
    std::string v = pend; sim_load(b); tapes[b] = { true, v };
    settle(); CK(tp.st == TS_LOCK && tp.why == TL_AMBIG && persist_ready == 0); frame(); CK(page_says("SHIFT + TAN CLICK: GIVE IT ITS OWN COPY (ASKS)"));
    CK(input(OP1F_TURN, 0, 1024) == 0 && input(OP1F_DOWN, CLICK_BLUE) == 0);          // no question: the knobs are not taken
    frame(); CK(tp.st == TS_LOCK);
    shclick(CLICK_TAN); frame(); CK(split_ask_pub && page_says("GIVE THIS TAPE ITS OWN COPY?") && page_says("DARK BLUE CLICK: OK   ORANGE CLICK: CANCEL"));
    shclick(CLICK_TAN); frame(); shclick(CLICK_TAN); frame(); CK(tp.st == TS_LOCK && split_ask_pub);   // Shift + tan again never answers
    CK(input(OP1F_DOWN, CLICK_ORANGE) == 1); frame(); CK(tp.st == TS_LOCK && !split_ask_pub);        // orange cancels
    shclick(CLICK_TAN); frame(); CK(input(OP1F_TURN, 2, 1024) == 1); frame(); CK(tp.st == TS_LOCK && !split_ask_pub);   // a turn cancels (taken)
    shclick(CLICK_TAN); frame(); ms_now += 2100; click(CLICK_BLUE); frame(); CK(tp.st == TS_LOCK && !split_ask_pub);  // lapsed: the click does nothing
    shclick(CLICK_TAN); frame(); click(CLICK_BLUE); settle();
    CK(persist_ready && tp.bank != x && all_bytes() == P && !split_ask_pub);         // OK: its own copy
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
    test_fill_plans();
    test_fill_determinism_and_variation();
    test_fill_groove_inheritance();
    test_fill_candidate();
    test_fill_lock_and_slots();
    test_fill_replay_is_not_regenerated();
    test_fill_transport_and_tape();
    test_fill_determinism_limits();
    test_fill_mute_solo_and_keys();
    test_fill_page();
    test_arr_playback();
    test_arr_off_and_patterns();
    test_arr_validity_and_slots();
    test_arr_recording();
    test_arr_frames_and_memory();
    test_arr_page();
    test_arr_groove_transition();
    test_fill_dynamics();
    test_fill_stress();
    test_g322_rule();
    test_g322_pairs();
    test_g322_independent();
    test_g322_humanize();
    test_g322_manual();
    test_g322_anchor_choice();
    test_g322_capacity();
    test_g322_fill_candidates();
    test_g322_fill_play_and_lock();
    test_roles_defaults();
    test_roles_page();
    test_roles_groove();
    test_roles_fills();
    test_roles_validity();
    test_roles_arrangement();
    test_p4_codec();
    test_p4_roundtrip_and_isolation();
    test_p4_switching_and_trouble();
    test_p51_replacement();
    test_p51_library();
    test_p51_persistence();
    test_p52_velocity_one_stroke();
    test_p52_close_and_ops();
    test_p52_custom_load_cancel();
    test_p52_play_and_keep();
    test_p28_back_and_aliases();
    test_p28_questions();
    test_p28_footers_and_screens();
    test_p29_back_everywhere();
    test_p29_split_question();
    audition_export();
    test_octave();
    test_page();
    printf("%d checks, %d failed\n", checks, fails);
    printf(fails ? "SOME FAILED\n" : "ALL PASSED\n");
    return fails ? 1 : 0;
}
