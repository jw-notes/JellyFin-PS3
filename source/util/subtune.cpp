// JellyFin [PS] for PS3 - Copyright (C) 2026 jw-notes <https://github.com/jw-notes>
// GPL-3.0-or-later, with the attribution terms in NOTICE.
// Subtitle size, position and delay -- see subtune.h.

#include "i18n.h"
#include "subtune.h"
#include "jf_paths.h"
#include <stdio.h>

#define SUBSIZE_FILE "jellyfin_subsize.txt"
#define SUBPOS_FILE  "jellyfin_subpos.txt"
#define ASSBURN_FILE "jellyfin_assburn.txt"

static int s_size  = SUBSIZE_DEFAULT;
static int s_pos   = SUBPOS_DEFAULT;
static int s_delay = 0;
static int s_ass_burn = 0;

int subtune_size(void) { return s_size; }
int subtune_pos(void)  { return s_pos; }

const char *subtune_size_label(void) {
    switch (s_size) {
    case SUBSIZE_SMALL:  return TRN("Small");
    case SUBSIZE_LARGE:  return TRN("Large");
    case SUBSIZE_XLARGE: return TRN("Extra Large");
    default:             return TRN("Default");
    }
}

const char *subtune_pos_label(void) {
    switch (s_pos) {
    case SUBPOS_LOWER:   return TRN("Lower");
    case SUBPOS_RAISED:  return TRN("Raised");
    case SUBPOS_HIGHER:  return TRN("Higher");
    case SUBPOS_HIGHEST: return TRN("Highest");
    default:             return TRN("Default");
    }
}

static void save_int(const char *file, int v) {
    FILE *f = fopen(jf_data_path(file), "w");
    if (!f) return;
    fprintf(f, "%d\n", v);
    fclose(f);
}

static int load_int(const char *file, int count, int dflt) {
    FILE *f = fopen(jf_data_path(file), "r");
    if (!f) return dflt;
    int v = dflt;
    if (fscanf(f, "%d", &v) != 1 || v < 0 || v >= count) v = dflt;
    fclose(f);
    return v;
}

static int wrap(int v, int dir, int count) {
    return (v + (dir < 0 ? count - 1 : 1)) % count;
}

void subtune_size_step(int dir) { s_size = wrap(s_size, dir, SUBSIZE_COUNT); save_int(SUBSIZE_FILE, s_size); }
void subtune_pos_step(int dir)  { s_pos  = wrap(s_pos,  dir, SUBPOS_COUNT);  save_int(SUBPOS_FILE,  s_pos); }

bool subtune_ass_burn(void)        { return s_ass_burn != 0; }
void subtune_ass_burn_toggle(void) { s_ass_burn = !s_ass_burn; save_int(ASSBURN_FILE, s_ass_burn); }

// Missing files: the sizes and place subtitles have always had, drawn here.
void subtune_load(void) {
    s_size = load_int(SUBSIZE_FILE, SUBSIZE_COUNT, SUBSIZE_DEFAULT);
    s_pos  = load_int(SUBPOS_FILE,  SUBPOS_COUNT,  SUBPOS_DEFAULT);
    s_ass_burn = load_int(ASSBURN_FILE, 2, 0);
}

int  subtune_delay_ms(void)      { return s_delay; }
void subtune_delay_set(int ms)   { s_delay = ms; }
void subtune_delay_nudge(int dir) { s_delay = subtune_delay_step(s_delay, dir); }
