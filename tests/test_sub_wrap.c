// Host test for text subtitle wrapping (source/util/sub_wrap.h): a cue's own
// line breaks are kept, a line too wide for the screen wraps at a space, and a
// row never ends inside a UTF-8 character.
//
//   make -f Makefile.host test_sub_wrap
#include <stdio.h>
#include <string.h>

#include "sub_wrap.h"

static int s_checks = 0, s_failed = 0;
#define CHECK(cond) do { s_checks++; if (!(cond)) { s_failed++; \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

// A character is 10 px, a CJK character 20 px.
static int width(const char *ch, void *ctx) { (void)ctx; return lb_is_cjk((const unsigned char *)ch) ? 20 : 10; }

static int row_is(const char *text, const sub_row_t *r, const char *want) {
    return r->len == (int)strlen(want) && memcmp(text + r->start, want, r->len) == 0;
}

static void fits(void) {
    printf("- fits\n");
    sub_row_t r[8];
    const char *t = "Hello there";
    CHECK(sub_wrap(t, 1000, 200, width, NULL, r, 8) == 1);
    CHECK(row_is(t, &r[0], "Hello there"));
    CHECK(sub_wrap("", 1000, 200, width, NULL, r, 8) == 0);
}

static void own_breaks(void) {
    printf("- the cue's own line breaks\n");
    sub_row_t r[8];
    const char *t = "- Where?\n- Here.";
    CHECK(sub_wrap(t, 1000, 200, width, NULL, r, 8) == 2);
    CHECK(row_is(t, &r[0], "- Where?"));
    CHECK(row_is(t, &r[1], "- Here."));

    const char *b = "one\n\ntwo";                       // a blank line keeps its row
    CHECK(sub_wrap(b, 1000, 200, width, NULL, r, 8) == 3);
    CHECK(row_is(b, &r[0], "one"));
    CHECK(r[1].len == 0);
    CHECK(row_is(b, &r[2], "two"));
}

static void wraps(void) {
    printf("- a line too wide wraps at a space\n");
    sub_row_t r[8];
    // #14: one long line, no break of its own.
    const char *t = "with whatever's wrong with the AI, everything should be on time";
    const int n = sub_wrap(t, 400, 200, width, NULL, r, 8);
    CHECK(n == 2);
    for (int i = 0; i < n; i++) {
        CHECK(r[i].len * 10 <= 400);
        CHECK(r[i].len > 0 && t[r[i].start] != ' ' && t[r[i].start + r[i].len - 1] != ' ');
    }
    CHECK(row_is(t, &r[0], "with whatever's wrong with the AI,"));
    CHECK(row_is(t, &r[1], "everything should be on time"));

    // Wrapping within a line, then the cue's own break.
    const char *m = "aaa bbb ccc\nddd";
    CHECK(sub_wrap(m, 70, 200, width, NULL, r, 8) == 3);
    CHECK(row_is(m, &r[0], "aaa bbb"));
    CHECK(row_is(m, &r[1], "ccc"));
    CHECK(row_is(m, &r[2], "ddd"));

    // Runs of spaces at the break go with neither row.
    const char *s = "aaa    bbb";
    CHECK(sub_wrap(s, 50, 200, width, NULL, r, 8) == 2);
    CHECK(row_is(s, &r[0], "aaa"));
    CHECK(row_is(s, &r[1], "bbb"));
}

static void long_word(void) {
    printf("- one word wider than the screen\n");
    sub_row_t r[8];
    const char *t = "abcdefghij";
    CHECK(sub_wrap(t, 40, 200, width, NULL, r, 8) == 3);
    CHECK(row_is(t, &r[0], "abcd"));
    CHECK(row_is(t, &r[1], "efgh"));
    CHECK(row_is(t, &r[2], "ij"));
}

static void utf8(void) {
    printf("- UTF-8\n");
    sub_row_t r[16];
    const char *t = "caf\xC3\xA9 cr\xC3\xA8me br\xC3\xBBl\xC3\xA9" "e";   // café crème brûlée
    for (int w = 10; w <= 200; w += 10) {
        const int n = sub_wrap(t, w, 200, width, NULL, r, 16);
        CHECK(n >= 1);
        for (int i = 0; i < n; i++) {
            const int end = r[i].start + r[i].len;
            CHECK(t[end] == '\0' || (((unsigned char)t[end]) & 0xC0) != 0x80);
        }
    }
    // Japanese without spaces breaks between characters.
    const char *j = "\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86\xE3\x81\x88";   // あいうえ
    CHECK(sub_wrap(j, 40, 200, width, NULL, r, 8) == 2);
    CHECK(r[0].len == 6 && r[1].start == 6 && r[1].len == 6);
}

static void caps(void) {
    printf("- row and byte caps\n");
    sub_row_t r[2];
    const char *t = "a\nb\nc";
    CHECK(sub_wrap(t, 1000, 200, width, NULL, r, 2) == 2);   // no more rows than the caller has
    CHECK(row_is(t, &r[1], "b"));
    const char *l = "abcdefgh";
    sub_row_t q[8];
    CHECK(sub_wrap(l, 1000, 3, width, NULL, q, 8) == 3);     // each row fits the row buffer
    CHECK(q[0].len == 3 && q[1].len == 3 && q[2].len == 2);
}

int main(void) {
    fits();
    own_breaks();
    wraps();
    long_word();
    utf8();
    caps();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed ? 1 : 0;
}
