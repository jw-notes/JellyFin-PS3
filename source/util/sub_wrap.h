#pragma once

// Breaking a text subtitle cue into the rows it is drawn as.
//
// A cue's own line breaks always start a new row.  A line wider than the
// screen is then wrapped at a space (or after a CJK character, see
// line_break.h), so a long line of dialogue with no break of its own becomes
// two rows instead of running off both edges.  The spaces a row was broken at
// are dropped from both rows, so each row centres on its words.
//
// Pure C so tests/test_sub_wrap.c compiles this exact file.

#include "line_break.h"

typedef struct { int start, len; } sub_row_t;   // bytes of the cue a row draws

#define SUB_WRAP_LINE_MAX 256   // longest hard line wrapped; the rest of it is dropped

// Fills `rows` (at most `max_rows`) and returns how many there are.  Each row
// is at most `row_cap` bytes (the caller's row buffer, less its NUL) and at
// most `max_w` wide as `width` measures it, unless a single character is
// wider.  An empty line of the cue is an empty row.
static inline int sub_wrap(const char *text, int max_w, int row_cap,
                           lb_width_fn width, void *ctx,
                           sub_row_t *rows, int max_rows)
{
    int n = 0;
    if (!text || !rows || max_rows <= 0 || row_cap <= 0) return 0;
    const char *p = text;
    while (*p && n < max_rows) {
        int len = 0;
        while (p[len] && p[len] != '\n') len++;
        const int next = p[len] ? len + 1 : len;       // past the line break

        char buf[SUB_WRAP_LINE_MAX];
        int blen = len < (int)sizeof buf - 1 ? len : (int)sizeof buf - 1;
        // Not into the middle of a UTF-8 character.
        while (blen > 0 && blen < len && (((unsigned char)p[blen]) & 0xC0) == 0x80) blen--;
        for (int i = 0; i < blen; i++) buf[i] = p[i];
        buf[blen] = '\0';

        int off = 0, made = 0;
        while (n < max_rows) {
            while (buf[off] == ' ') off++;
            if (!buf[off]) break;
            const int take = lb_fit(buf + off, max_w, row_cap, width, ctx);
            int rl = take;
            while (rl > 0 && buf[off + rl - 1] == ' ') rl--;
            rows[n].start = (int)(p - text) + off;
            rows[n].len   = rl;
            n++; made++;
            off += take;
        }
        if (!made && n < max_rows) {                   // a blank line keeps its place
            rows[n].start = (int)(p - text);
            rows[n].len   = 0;
            n++;
        }
        p += next;
    }
    return n;
}
