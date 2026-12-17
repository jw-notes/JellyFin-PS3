// JellyFin [PS] for PS3 - Copyright (C) 2026 jw-notes <https://github.com/jw-notes>
// GPL-3.0-or-later, with the attribution terms in NOTICE.
#pragma once
// -------------------------------------------------------------------------
//  Subtitle size, position and delay, and who draws ASS
// -------------------------------------------------------------------------
//  Size and position are settings, kept with the typeface and colour: they
//  suit a TV and a sofa, not a film.  The delay belongs to the file being
//  watched (a subtitle file timed for another release of it), so it is set
//  from the player's Options and lasts for that playback, or for a run of
//  episodes played one after the other.
//
//  Size and position apply to text subtitles: a PGS bitmap is drawn where and
//  how big its disc authored it.  The delay applies to both.
//
//  ASS burn-in (off by default) has the server draw ASS / SSA tracks into the
//  video, with their fonts, styling and placed signs; the console only draws
//  their words.  It costs a transcode, and size, position and delay do not
//  apply to a track that is part of the picture.
//
//  The geometry and the delay arithmetic below are pure and host-tested
//  (tests/test_subtune.c); subtune.cpp keeps the state and the files.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    SUBSIZE_SMALL   = 0,
    SUBSIZE_DEFAULT = 1,
    SUBSIZE_LARGE   = 2,
    SUBSIZE_XLARGE  = 3,
    SUBSIZE_COUNT   = 4,
};

enum {
    SUBPOS_LOWER   = 0,
    SUBPOS_DEFAULT = 1,
    SUBPOS_RAISED  = 2,
    SUBPOS_HIGHER  = 3,
    SUBPOS_HIGHEST = 4,
    SUBPOS_COUNT   = 5,
};

// Left / Right in the player's Options moves the delay by this much.
#define SUBDELAY_STEP_MS 100
// Further than this is a different film, not a timing problem.
#define SUBDELAY_MAX_MS  60000

// ---- pure ------------------------------------------------------------------------

// The text size in pixels for a size choice: 32 px from 720 lines up, 22 px
// below (the sizes subtitles have always used), scaled by 80 / 100 / 120 / 140 %.
static inline int subtune_px(int size, int display_h) {
    static const int pct[SUBSIZE_COUNT] = { 80, 100, 120, 140 };
    if (size < 0 || size >= SUBSIZE_COUNT) size = SUBSIZE_DEFAULT;
    const int base = display_h >= 720 ? 32 : 22;
    return (base * pct[size] + 50) / 100;
}

// The largest size's pixels: what the overlay band is sized for.
static inline int subtune_max_px(int display_h) {
    return subtune_px(SUBSIZE_COUNT - 1, display_h);
}

// One line of text to the next: px + 8 at the default sizes, as before, and a
// quarter of the size as the text grows.
static inline int subtune_line_h(int px) { return px + (px / 4 > 8 ? px / 4 : 8); }

// The gap below the last line, in pixels.  The default is a twelfth of the
// picture, as before; Lower sits closer to the edge (it can be cropped on a TV
// that overscans), the others lift the words up to a quarter of the way up.
static inline int subtune_margin(int pos, int display_h) {
    static const int den[SUBPOS_COUNT] = { 24, 12, 8, 6, 4 };
    if (pos < 0 || pos >= SUBPOS_COUNT) pos = SUBPOS_DEFAULT;
    return display_h / den[pos];
}

// The delay after one step in `dir` (+1 later, -1 earlier), held to the range.
static inline int subtune_delay_step(int cur_ms, int dir) {
    long v = (long)cur_ms + (dir < 0 ? -SUBDELAY_STEP_MS : SUBDELAY_STEP_MS);
    if (v >  SUBDELAY_MAX_MS) v =  SUBDELAY_MAX_MS;
    if (v < -SUBDELAY_MAX_MS) v = -SUBDELAY_MAX_MS;
    return (int)v;
}

// The subtitle file's time for a playback position.  A positive delay shows
// each line later.  False while the position is earlier than the delay: no
// line of the file has started yet.
static inline int subtune_cue_time(uint64_t now_ms, int delay_ms, uint64_t *out) {
    if (delay_ms > 0 && now_ms < (uint64_t)delay_ms) return 0;
    *out = delay_ms >= 0 ? now_ms - (uint64_t)delay_ms : now_ms + (uint64_t)(-(int64_t)delay_ms);
    return 1;
}

// "+1.5 s", "-0.3 s", "0.0 s": the delay as Options shows it.  The same in
// every language, so it needs no translation.
static inline void subtune_delay_text(int ms, char *out, int cap) {
    if (cap <= 0) return;
    const char *sign = ms > 0 ? "+" : ms < 0 ? "-" : "";
    const int a = ms < 0 ? -ms : ms;
    snprintf(out, (size_t)cap, "%s%d.%d s", sign, a / 1000, (a % 1000) / 100);
}

// ---- state (subtune.cpp) -------------------------------------------------------------
#ifndef JF_SUBTUNE_PURE
void        subtune_load(void);
int         subtune_size(void);
int         subtune_pos(void);
void        subtune_size_step(int dir);     // saved
void        subtune_pos_step(int dir);      // saved
const char *subtune_size_label(void);       // TRN(): pass through tr()
const char *subtune_pos_label(void);

bool        subtune_ass_burn(void);
void        subtune_ass_burn_toggle(void);  // saved

int         subtune_delay_ms(void);
void        subtune_delay_set(int ms);      // not saved
void        subtune_delay_nudge(int dir);
#endif

#ifdef __cplusplus
}
#endif
