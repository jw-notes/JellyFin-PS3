// JellyFin [PS] for PS3 - Copyright (C) 2026 jw-notes <https://github.com/jw-notes>
// GPL-3.0-or-later, with the attribution terms in NOTICE.
#pragma once
// -------------------------------------------------------------------------
//  How far into a server stream playback is
// -------------------------------------------------------------------------
//  The audio clock is the stream's own PTS, and a server stream's PTS does
//  not start at 0.  The TS muxer starts every stream about 1.4 s in, and a
//  stream opened part way (a resume or a seek) with the video copied starts
//  at the keyframe before the asked-for point while its sound starts AT that
//  point, so the sound's first PTS is later still, by up to a GOP.  Its start
//  is where play_base_us is, so the time played is measured from that first
//  PTS.  Read as "play_base + clock" without it, every position ran ahead:
//  subtitles came seconds early (#12) and the HUD and resume points ran ahead
//  by the same amount.
//
//  A/V sync keeps comparing the raw clock with the video's PTS, which share
//  the muxer's base.  Local files set their own origin (adec_set_pts_origin_us)
//  and are not measured this way.

#include <stdint.h>

// Microseconds played: `clock_us` less the stream's first audio PTS, or
// `clock_us` itself when `from_first` is off or that PTS is not known yet.
static inline uint64_t media_clock_played_us(uint64_t clock_us, uint64_t first_pts_us,
                                             int from_first) {
    if (!from_first || first_pts_us == 0) return clock_us;
    return clock_us > first_pts_us ? clock_us - first_pts_us : 0;
}
