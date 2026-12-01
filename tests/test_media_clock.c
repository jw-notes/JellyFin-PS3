// JellyFin [PS] for PS3 - Copyright (C) 2026 jw-notes <https://github.com/jw-notes>
// GPL-3.0-or-later, with the attribution terms in NOTICE.
// Host test for source/util/media_clock.h: how far into a server stream playback is.
//
//   make -f Makefile.host test_media_clock && ./test_media_clock

#include "media_clock.h"

#include <stdio.h>

static int s_checks = 0, s_failed = 0;
#define CHECK(cond) do { s_checks++; if (!(cond)) { s_failed++; \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main(void) {
    // Off (local files, Live TV): the clock as it is.
    CHECK(media_clock_played_us(5000000, 1400000, 0) == 5000000);

    // No first PTS yet: the block count stands in, from 0.
    CHECK(media_clock_played_us(21333, 0, 1) == 21333);

    // A stream from the start: the muxer's 1.4 s is not time played.
    CHECK(media_clock_played_us(1400000, 1400000, 1) == 0);
    CHECK(media_clock_played_us(11400000, 1400000, 1) == 10000000);

    // A resume to 600 s whose copied video starts at the keyframe at 594 s:
    // the sound starts at 600 s with PTS 6 + 1.4 s.  Ten seconds later the
    // position is 610 s, not 617.4 s.
    {
        const uint64_t base = 600000000, first = 7400000;
        CHECK(base + media_clock_played_us(first + 10000000, first, 1) == 610000000);
    }

    // The output latency puts the clock just behind the first PTS at the
    // start: nothing played yet, never a wrap to a huge position.
    CHECK(media_clock_played_us(1400000 - 42666, 1400000, 1) == 0);

    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed ? 1 : 0;
}
