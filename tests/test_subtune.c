// JellyFin [PS] for PS3 - Copyright (C) 2026 jw-notes <https://github.com/jw-notes>
// GPL-3.0-or-later, with the attribution terms in NOTICE.
// Host test for source/util/subtune.h: subtitle size, position and delay.
//
//   make -f Makefile.host test_subtune && ./test_subtune

#define JF_SUBTUNE_PURE
#include "subtune.h"

#include <stdio.h>
#include <string.h>

static int s_checks = 0, s_failed = 0;
#define CHECK(cond) do { s_checks++; if (!(cond)) { s_failed++; \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static const int k_heights[] = { 480, 576, 720, 1080 };

int main(void) {
    // The defaults draw exactly what subtitles always drew.
    CHECK(subtune_px(SUBSIZE_DEFAULT, 1080) == 32);
    CHECK(subtune_px(SUBSIZE_DEFAULT, 720)  == 32);
    CHECK(subtune_px(SUBSIZE_DEFAULT, 576)  == 22);
    CHECK(subtune_px(SUBSIZE_DEFAULT, 480)  == 22);
    CHECK(subtune_line_h(32) == 40);
    CHECK(subtune_line_h(22) == 30);
    CHECK(subtune_line_h(45) == 56);
    for (int h = 0; h < 4; h++)
        CHECK(subtune_margin(SUBPOS_DEFAULT, k_heights[h]) == k_heights[h] / 12);

    for (int h = 0; h < 4; h++) {
        const int H = k_heights[h];
        // Sizes grow, and none passes the size the band is made for.
        for (int s = 1; s < SUBSIZE_COUNT; s++)
            CHECK(subtune_px(s, H) > subtune_px(s - 1, H));
        CHECK(subtune_px(0, H) > 0);
        CHECK(subtune_max_px(H) == subtune_px(SUBSIZE_COUNT - 1, H));
        // Positions rise, and stay on the screen's lower half.
        for (int p = 1; p < SUBPOS_COUNT; p++)
            CHECK(subtune_margin(p, H) > subtune_margin(p - 1, H));
        CHECK(subtune_margin(0, H) > 0);
        CHECK(subtune_margin(SUBPOS_COUNT - 1, H) <= H / 2);
        // Out of range: the default.
        CHECK(subtune_px(-1, H) == subtune_px(SUBSIZE_DEFAULT, H));
        CHECK(subtune_px(SUBSIZE_COUNT, H) == subtune_px(SUBSIZE_DEFAULT, H));
        CHECK(subtune_margin(99, H) == subtune_margin(SUBPOS_DEFAULT, H));
    }

    // Delay steps, held to the range.
    CHECK(subtune_delay_step(0, +1) == SUBDELAY_STEP_MS);
    CHECK(subtune_delay_step(0, -1) == -SUBDELAY_STEP_MS);
    CHECK(subtune_delay_step(SUBDELAY_MAX_MS, +1) == SUBDELAY_MAX_MS);
    CHECK(subtune_delay_step(-SUBDELAY_MAX_MS, -1) == -SUBDELAY_MAX_MS);
    {
        int d = 0;
        for (int i = 0; i < 2000; i++) d = subtune_delay_step(d, +1);
        CHECK(d == SUBDELAY_MAX_MS);
        for (int i = 0; i < 4000; i++) d = subtune_delay_step(d, -1);
        CHECK(d == -SUBDELAY_MAX_MS);
    }

    // The file's time: later lines for a positive delay, earlier for a negative.
    {
        uint64_t t = 12345;
        CHECK(subtune_cue_time(10000, 0, &t) && t == 10000);
        CHECK(subtune_cue_time(10000, 1500, &t) && t == 8500);
        CHECK(subtune_cue_time(10000, -1500, &t) && t == 11500);
        CHECK(subtune_cue_time(1500, 1500, &t) && t == 0);
        CHECK(!subtune_cue_time(1499, 1500, &t));
        CHECK(subtune_cue_time(0, -SUBDELAY_MAX_MS, &t) && t == (uint64_t)SUBDELAY_MAX_MS);
        // Hours into a film: no overflow either way.
        const uint64_t late = 4ULL * 3600ULL * 1000ULL;
        CHECK(subtune_cue_time(late, SUBDELAY_MAX_MS, &t) && t == late - SUBDELAY_MAX_MS);
        CHECK(subtune_cue_time(late, -SUBDELAY_MAX_MS, &t) && t == late + SUBDELAY_MAX_MS);
    }

    // As Options shows it.
    {
        char b[16];
        subtune_delay_text(0, b, sizeof b);     CHECK(strcmp(b, "0.0 s") == 0);
        subtune_delay_text(1500, b, sizeof b);  CHECK(strcmp(b, "+1.5 s") == 0);
        subtune_delay_text(-300, b, sizeof b);  CHECK(strcmp(b, "-0.3 s") == 0);
        subtune_delay_text(-SUBDELAY_MAX_MS, b, sizeof b); CHECK(strcmp(b, "-60.0 s") == 0);
        subtune_delay_text(100, b, 4);          CHECK(strlen(b) == 3);   // cut, still terminated
    }

    printf("test_subtune: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed ? 1 : 0;
}
