// HUD state and input — visibility/auto-hide, focus navigation across the
// control row, popup menu cursor, and the public setter API.

#include <stdio.h>
#include <string.h>

#include <ppu-types.h>

#include "player_hud.h"
#include "player_hud_internal.h"
#include "ui.h"
#include "timing.h"
#include "audio.h"
#include "audio_bitstream.h"   // passthrough: the receiver owns the volume
#include "statsovl.h"
#include "plog.h"
#include "../../build_config.h"   // ENABLE_PLAYER_STATS (relative: source/ is not on the -I path)

HudState g_hud;

static const int s_incr_vals[3] = { 10, 30, 300 };

void hud_show(void) {
    g_hud.visible = true;
    g_hud.show_us = timing_get_us();
}

// -------------------------------------------------------
// Public API
// -------------------------------------------------------

void hud_init(u32 total_secs, const char *audio_label) {
    g_hud.total_secs = total_secs;
    snprintf(g_hud.audio_label, sizeof(g_hud.audio_label), "%s",
             (audio_label && audio_label[0]) ? audio_label : "AUDIO");
    g_hud.visible      = false;
    g_hud.show_us      = 0;
    g_hud.seek_delta   = 0;
    g_hud.focus        = -1;
    g_hud.incr_idx     = 0;
    g_hud.cc_active    = false;
    g_hud.vol_active   = false;
    g_hud.menu_visible = false;
    g_hud.menu_n       = 0;
    g_hud.menu_choice  = -1;
    g_hud.menu_epoch   = 0;
    g_hud.title[0]     = '\0';
    g_hud.live          = false;
    g_hud.live_title[0] = g_hud.live_times[0] = '\0';
    g_hud.live_permille = -1;
    g_hud.live_epoch    = 0;
    g_hud.banner[0] = g_hud.banner_sub[0] = '\0';
    g_hud.banner_until_us = 0;
    g_hud.banner_solo     = false;
    hud_gpu_init();
}

void hud_shutdown(void) {
    g_hud.visible = false;
    hud_gpu_shutdown();
}

bool hud_is_visible(void) { return g_hud.visible || g_hud.banner_solo; }
int  hud_seek_delta(void) { return g_hud.seek_delta; }

void hud_set_audio_label(const char *label) {
    snprintf(g_hud.audio_label, sizeof(g_hud.audio_label), "%s",
             (label && label[0]) ? label : "AUDIO");
}

void hud_set_cc_active(bool active) { g_hud.cc_active = active; }

void hud_set_title(const char *title) {
    snprintf(g_hud.title, sizeof(g_hud.title), "%s", title ? title : "");
}

void hud_set_live(bool live) {
    g_hud.live = live;
    g_hud.live_epoch++;
}

void hud_set_live_programme(const char *title, const char *times, int permille) {
    char t[sizeof g_hud.live_title], tm[sizeof g_hud.live_times];
    snprintf(t,  sizeof t,  "%s", title ? title : "");
    snprintf(tm, sizeof tm, "%s", times ? times : "");
    if (strcmp(t, g_hud.live_title) == 0 && strcmp(tm, g_hud.live_times) == 0 &&
        permille == g_hud.live_permille) return;
    memcpy(g_hud.live_title, t, sizeof t);
    memcpy(g_hud.live_times, tm, sizeof tm);
    g_hud.live_permille = permille;
    g_hud.live_epoch++;
}

void hud_set_live_next(const char *name) {
    char n[sizeof g_hud.live_next];
    snprintf(n, sizeof n, "%s", name ? name : "");
    if (strcmp(n, g_hud.live_next) == 0) return;
    memcpy(g_hud.live_next, n, sizeof n);
    g_hud.live_epoch++;
}

bool hud_scrub_focused(void) {
    return g_hud.visible && !g_hud.live && g_hud.focus == FOCUS_REW &&
           !g_hud.menu_visible && !g_hud.vol_active;
}

void hud_set_scrub_moving(bool moving) { g_hud.scrub_moving = moving; }

void hud_set_item_nav(bool has_prev, bool has_next) {
    g_hud.has_prev = has_prev;
    g_hud.has_next = has_next;
    g_hud.live_epoch++;
}

void hud_set_banner(const char *line1, const char *line2, u64 until_us) {
    snprintf(g_hud.banner,     sizeof g_hud.banner,     "%s", line1 ? line1 : "");
    snprintf(g_hud.banner_sub, sizeof g_hud.banner_sub, "%s", line2 ? line2 : "");
    g_hud.banner_until_us = until_us;
    g_hud.live_epoch++;
    hud_show();
}

void hud_hide(void) {
    g_hud.visible      = false;
    g_hud.focus        = -1;
    g_hud.menu_visible = false;
    g_hud.vol_active   = false;
}

void hud_set_picture_banner(const char *line1, const char *line2) {
    snprintf(g_hud.banner,     sizeof g_hud.banner,     "%s", line1 ? line1 : "");
    snprintf(g_hud.banner_sub, sizeof g_hud.banner_sub, "%s", line2 ? line2 : "");
    g_hud.banner_until_us = ~0ULL;
    g_hud.banner_solo     = true;
    g_hud.live_epoch++;
}

void hud_clear_picture_banner(void) {
    g_hud.banner[0] = g_hud.banner_sub[0] = '\0';
    g_hud.banner_until_us = 0;
    g_hud.banner_solo     = false;
    g_hud.live_epoch++;
}

void hud_open_menu(const char *title, const char *const *items,
                   int n_items, int current) {
    if (n_items > MENU_MAX) n_items = MENU_MAX;
    snprintf(g_hud.menu_title, sizeof(g_hud.menu_title), "%s", title ? title : "");
    for (int i = 0; i < n_items; i++) {
        g_hud.menu_items[i]  = items[i];
        g_hud.menu_values[i] = NULL;
        g_hud.menu_adjust[i] = false;
    }
    g_hud.menu_n   = n_items;
    // No current entry (-1): no dot, and the cursor starts at the top.
    g_hud.menu_cur = (current >= 0 && current < n_items) ? current : -1;
    g_hud.menu_sel = g_hud.menu_cur >= 0 ? g_hud.menu_cur : 0;
    g_hud.menu_visible = (n_items > 0);
    g_hud.menu_switch  = NULL;
    g_hud.menu_epoch++;
    hud_show();
}

void hud_set_menu_switch(const char *label) {
    g_hud.menu_switch = label;
    g_hud.menu_epoch++;
}

void hud_set_menu_values(const char *const *values) {
    for (int i = 0; i < g_hud.menu_n; i++) g_hud.menu_values[i] = values ? values[i] : NULL;
    g_hud.menu_epoch++;
}

void hud_set_menu_cursor(int row) {
    if (row >= 0 && row < g_hud.menu_n) g_hud.menu_sel = row;
    g_hud.menu_epoch++;
}

void hud_set_menu_adjust(int row) {
    if (row >= 0 && row < g_hud.menu_n) g_hud.menu_adjust[row] = true;
    g_hud.menu_epoch++;
}

int hud_menu_step(void) { return g_hud.menu_step; }

bool hud_menu_open(void) { return g_hud.menu_visible; }

void hud_close_menu(void) {
    if (!g_hud.menu_visible) return;
    g_hud.menu_visible = false;
    g_hud.menu_epoch++;
}

int hud_menu_choice(void) { return g_hud.menu_choice; }

// When the live d-pad last stepped the volume (0: the slider was not opened
// that way).
static u64 s_vol_pad_us = 0;
static const u64 VOL_PAD_SHOW_US = 2000000ULL;

static bool s_skip_offered = false;
void hud_set_skip_offered(bool offered) { s_skip_offered = offered; }

HudAction hud_handle_input(bool l2_pressed, bool r2_pressed, bool paused) {
    g_hud.seek_delta = 0;

    // The skip badge only shows while the bar is hidden, and then X is its
    // button -- checked before anything else so the press does not also
    // reveal the bar.
    if (s_skip_offered && !g_hud.visible && BTN_PRESSED(cross))
        return HUD_ACTION_SKIP_SEGMENT;
    // Media keys (Blu-ray remote, keyboard) act at once, bar shown or not, as
    // on a disc player -- no reveal press first.  PLAY only resumes and PAUSE
    // only pauses, so pressing either twice is harmless.  There are no
    // chapters for NEXT/PREV to skip between, so they jump by the largest HUD
    // increment; SCAN repeats while held.
    // A live channel has no pause: the keys do nothing, and the bar has no such control.
    if (!g_hud.live && (BTN_PRESSED(playpause) || (BTN_PRESSED(play) && paused) ||
                        (BTN_PRESSED(pause) && !paused))) {
        hud_show();
        return HUD_ACTION_TOGGLE_PAUSE;
    }
    if (BTN_PRESSED(stop))     return HUD_ACTION_STOP;
    if (BTN_PRESSED(audio))    return HUD_ACTION_AUDIO_TRACK;
    if (BTN_PRESSED(subtitle)) return HUD_ACTION_SUBTITLE;
    // L1 / R1 go to the previous / next channel or episode, bar up or not.  A
    // slider the live d-pad opened is only a readout, so it does not hold them
    // back; one opened from the bar, or a menu, does.
    if ((!g_hud.vol_active || s_vol_pad_us) && !g_hud.menu_visible) {
        if (g_hud.live) {
            if (BTN_PRESSED(r1)) return HUD_ACTION_CHANNEL_NEXT;
            if (BTN_PRESSED(l1)) return HUD_ACTION_CHANNEL_PREV;
        } else {
            if (BTN_PRESSED(r1) && g_hud.has_next) return HUD_ACTION_NEXT_ITEM;
            if (BTN_PRESSED(l1) && g_hud.has_prev) return HUD_ACTION_PREV_ITEM;
        }
    }
    // A live channel has nothing to seek in, so Up/Down change the volume, bar
    // hidden or shown, and Left/Right move around the bar.  The left stick
    // moves around all of it (it is ORed into up..right, which the code below
    // reads).  An open menu keeps the d-pad for its list.  The remote's
    // NEXT/PREV change channel too.
    if (g_hud.live) {
        if (BTN_PRESSED(next)) return HUD_ACTION_CHANNEL_NEXT;
        if (BTN_PRESSED(prev)) return HUD_ACTION_CHANNEL_PREV;
        if (!g_hud.menu_visible) {
            const bool pad_up    = btn_cur.up    && !btn_cur.stk_up;
            const bool pad_down  = btn_cur.down  && !btn_cur.stk_down;
            const bool vol_up   = btn_nav_repeat(pad_up,   NAV_up);
            const bool vol_down = btn_nav_repeat(pad_down, NAV_down);
            if (vol_up || vol_down) {
                if (!audio_passthrough_active())
                    audio_set_volume(audio_get_volume() + (vol_up ? VOL_STEP : -VOL_STEP));
                hud_show();
                g_hud.focus      = FOCUS_VOLUME;
                g_hud.vol_active = true;
                s_vol_pad_us     = timing_get_us();
                return HUD_ACTION_NONE;
            }
            // A held d-pad direction must not also steer the bar below.
            if (pad_up || pad_down) return HUD_ACTION_NONE;
        }
    } else {
        const bool scan = btn_nav_repeat(btn_cur.ffwd || btn_cur.rew, NAV_media);
        const bool skip = BTN_PRESSED(next) || BTN_PRESSED(prev);
        if (scan || skip) {
            const int step = skip ? s_incr_vals[2] : s_incr_vals[g_hud.incr_idx];
            g_hud.seek_delta = (btn_cur.rew || btn_cur.prev) ? -step : step;
            hud_show();
            return HUD_ACTION_SEEK;
        }
    }
    // R3 (or the remote's INFO key: the remote has no sticks) shows or hides the
    // stats overlay for this playback, bar up or not; the overlay is its own
    // layer, so the bar stays as it is.  Settings > Playback > Playback
    // Statistics keeps it on.
    if (BTN_PRESSED(info) || BTN_PRESSED(r3)) {
#if ENABLE_PLAYER_STATS
        statsovl_toggle_shown();
        plog(statsovl_shown() ? "stats_ovl: shown (R3 / DISPLAY)" : "stats_ovl: hidden (R3 / DISPLAY)");
#endif
        return HUD_ACTION_NONE;
    }

    // Any button press wakes the HUD, and a held one keeps it up.  A hold must
    // not WAKE it: Square puts the bar away, and the finger is still down on
    // the next frame, which used to bring it straight back.
    bool was_hidden = !g_hud.visible;
    const bool pressed_any =
        BTN_PRESSED(cross) || BTN_PRESSED(circle) || BTN_PRESSED(square) ||
        BTN_PRESSED(triangle) || BTN_PRESSED(l1) || BTN_PRESSED(r1) ||
        BTN_PRESSED(up) || BTN_PRESSED(down) || BTN_PRESSED(left) ||
        BTN_PRESSED(right) || l2_pressed || r2_pressed;
    const bool held_any =
        btn_cur.cross || btn_cur.circle || btn_cur.square || btn_cur.triangle ||
        btn_cur.l1 || btn_cur.r1 || btn_cur.l2 || btn_cur.r2 ||
        btn_cur.up || btn_cur.down || btn_cur.left || btn_cur.right;
    if (pressed_any || (held_any && !was_hidden)) {
        hud_show();
        // First button while the bar was hidden reveals it with the seek bar
        // highlighted, so Left / Right scrub from the first press, and that
        // same press counts (player_seek.cpp reads it this frame).
        if (was_hidden) g_hud.focus = g_hud.live ? FOCUS_ASPECT : FOCUS_REW;
    }

    // Auto-hide after an idle timeout, a longer one while paused.
    if (g_hud.visible &&
        (timing_get_us() - g_hud.show_us) >= (paused ? HUD_SHOW_PAUSED_US : HUD_SHOW_US)) {
        g_hud.visible      = false;
        g_hud.focus        = -1;
        g_hud.menu_visible = false;
        g_hud.vol_active   = false;
        return HUD_ACTION_NONE;
    }
    if (!g_hud.visible) return HUD_ACTION_NONE;

    // Volume slider modal: while open, up/down change the level and X/O close
    // it (d-pad left/right are swallowed so focus stays on the speaker).
    // With Dolby Digital output nothing is mixed here (the receiver decodes
    // and owns the volume), so up/down change nothing; the drawn panel says so.
    // The slider the live d-pad opened is a readout, not a mode: it closes
    // two seconds after the last step, or on any other input, which then
    // goes on to do its own job.
    if (g_hud.vol_active && s_vol_pad_us) {
        const bool other = btn_cur.stk_up || btn_cur.stk_down || btn_cur.stk_left ||
                           btn_cur.stk_right || BTN_PRESSED(cross) || BTN_PRESSED(circle) ||
                           BTN_PRESSED(square) || BTN_PRESSED(triangle) ||
                           BTN_PRESSED(l1) || BTN_PRESSED(r1) || l2_pressed || r2_pressed;
        if (other || timing_get_us() - s_vol_pad_us > VOL_PAD_SHOW_US) {
            g_hud.vol_active = false;
            s_vol_pad_us     = 0;
            if (!other) return HUD_ACTION_NONE;
        } else {
            return HUD_ACTION_NONE;
        }
    }
    if (g_hud.vol_active) {
        const bool receiver_owns = audio_passthrough_active();
        if (BTN_REPEAT(up)   && !receiver_owns) audio_set_volume(audio_get_volume() + VOL_STEP);
        else if (BTN_REPEAT(down) && !receiver_owns) audio_set_volume(audio_get_volume() - VOL_STEP);
        else if (BTN_PRESSED(cross) || BTN_PRESSED(circle)) g_hud.vol_active = false;
        return HUD_ACTION_NONE;
    }

    // While a popup menu is open it owns the input: up/down move the cursor,
    // X picks the entry, circle closes without picking.  In the track menu
    // Triangle (the button that opened it) and Left / Right flip between the
    // Audio and Subtitles lists -- before this, Triangle only ever showed the
    // audio and the subtitles hid behind the CC chip (issue #2).
    if (g_hud.menu_visible) {
        int step = 0;
        if (BTN_PRESSED(up)) {
            if (g_hud.menu_sel > 0) g_hud.menu_sel--;
        } else if (BTN_PRESSED(down)) {
            if (g_hud.menu_sel < g_hud.menu_n - 1) g_hud.menu_sel++;
        } else if (g_hud.menu_sel >= 0 && g_hud.menu_sel < g_hud.menu_n &&
                   g_hud.menu_adjust[g_hud.menu_sel] &&
                   (step = BTN_REPEAT(left) ? -1 : BTN_REPEAT(right) ? +1 : 0) != 0) {
            // An adjustable value: the menu stays open while it is stepped.
            // (BTN_REPEAT keeps the hold's timing, so each is asked once.)
            g_hud.menu_choice = g_hud.menu_sel;
            g_hud.menu_step   = step;
            return HUD_ACTION_MENU_STEP;
        } else if (g_hud.menu_switch &&
                   (BTN_PRESSED(triangle) || BTN_PRESSED(left) || BTN_PRESSED(right))) {
            return HUD_ACTION_MENU_SWITCH;
        } else if (BTN_PRESSED(cross)) {
            g_hud.menu_visible = false;
            g_hud.menu_choice  = g_hud.menu_sel;
            return HUD_ACTION_MENU_SELECT;
        } else if (BTN_PRESSED(circle)) {
            g_hud.menu_visible = false;
        }
        return HUD_ACTION_NONE;
    }

    // O stops playback, bar up or not, as START does: O backs out of
    // everything on the XMB and people reach for it (tester, 2026-09-27).
    // A popup menu or the volume slider, above, takes O as "close" first.
    if (BTN_PRESSED(circle)) return HUD_ACTION_STOP;

    // Square with the bar already up puts it away without waiting for the
    // timeout; the press that brings it up only does that.
    if (BTN_PRESSED(square) && !was_hidden) {
        g_hud.visible = false;
        g_hud.focus   = -1;
        return HUD_ACTION_NONE;
    }

    // D-pad left/right move the focus cursor across the control row, in screen
    // order: REW · PLAY/PAUSE · FF · AUDIO · VOLUME · CC.  This is how you reach
    // the AUDIO, VOLUME and CC controls.  R2/L2 (handled in the main loop) scrub.
    // The reveal press above is swallowed so the bar only navigates once it's
    // already showing.
    if (!was_hidden) {
        // The seek bar sits below the control row: Down goes to it, Up comes back.
        if (!g_hud.live) {
            if (BTN_PRESSED(up) && g_hud.focus == FOCUS_REW) { g_hud.focus = FOCUS_PP; return HUD_ACTION_NONE; }
            if (BTN_PRESSED(down) && g_hud.focus != FOCUS_REW) { g_hud.focus = FOCUS_REW; return HUD_ACTION_NONE; }
        }
        if (hud_scrub_focused() && (btn_cur.left || btn_cur.right)) return HUD_ACTION_NONE;
        if (BTN_PRESSED(left)) {
            if (g_hud.focus < 0)      g_hud.focus = g_hud.live ? FOCUS_ASPECT : FOCUS_REW;
            else if (g_hud.focus > (g_hud.live ? FOCUS_AUDIO : 0)) g_hud.focus--;
            // The redesigned HUD has no REW / FF buttons: those stops only
            // said "back 10s" / "ahead 10s" and confused (user, 09-27).
            // L2 / R2 seek.  Step over them.
            if (g_hud.focus == FOCUS_FF)  g_hud.focus = FOCUS_PP;
            if (g_hud.focus == FOCUS_REW) g_hud.focus = FOCUS_PP;
            return HUD_ACTION_NONE;
        }
        if (BTN_PRESSED(right)) {
            if (g_hud.focus < 0)                   g_hud.focus = g_hud.live ? FOCUS_ASPECT : FOCUS_REW;
            else if (g_hud.focus < FOCUS_COUNT - 1) g_hud.focus++;
            if (g_hud.focus == FOCUS_FF)  g_hud.focus = FOCUS_AUDIO;
            return HUD_ACTION_NONE;
        }
    }

    // The HUD (design-import-v3 "07 · Player HUD") names Triangle Tracks in
    // its hint cluster -- not on the press that revealed the bar.  (O and
    // Square are handled above; the stats overlay is on DISPLAY and in
    // Settings.)
    if (!was_hidden && BTN_PRESSED(triangle)) return HUD_ACTION_AUDIO_TRACK;

    // X (cross) activates the focused control.  On a live channel the press that
    // brought the bar up only does that: its first control is not a pause to undo.
    if (g_hud.live && was_hidden) return HUD_ACTION_NONE;
    if (BTN_PRESSED(cross)) {
        if (g_hud.live && (g_hud.focus < FOCUS_AUDIO || g_hud.focus >= FOCUS_COUNT))
            return HUD_ACTION_NONE;
        switch (g_hud.focus) {
        case FOCUS_AUDIO:  return HUD_ACTION_AUDIO_TRACK;
        case FOCUS_VOLUME: g_hud.vol_active = true; s_vol_pad_us = 0; return HUD_ACTION_NONE;
        case FOCUS_CC:     return HUD_ACTION_SUBTITLE;
        case FOCUS_ASPECT: return HUD_ACTION_ASPECT;
        case FOCUS_PP:
        default:          return HUD_ACTION_TOGGLE_PAUSE;
        }
    }

    return HUD_ACTION_NONE;
}
