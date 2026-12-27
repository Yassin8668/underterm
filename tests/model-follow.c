#include "stubs.h"
/*
 * A selection dragged on through a program that scrolls by itself: the text
 * copied is what went by, with neither the header nor the status line in it,
 * however far the program scrolls at a time and however it draws that.
 */
#define FAIL(...) do { fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); exit(1); } while (0)
#define LINES 4000

static unsigned long long rs = 88172645463325252ULL;
static unsigned rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (unsigned)rs; }
static void feed(const char *s) { int n = strlen(s), k = 0, w; while (k < n) { w = twrite(s + k, n - k, 0); if (!w) break; k += w; } }

static char text[LINES][64];
static int rows, top, head, foot, spin;

/* the program: a header, its text, a status line that always changes */
static void
page(void)
{
	char b[256];
	int i, h = rows - head - foot;

	feed("\033[H");
	for (i = 0; i < head; i++)
		feed("\033[7m header \033[0m\033[K\r\n");
	for (i = 0; i < h; i++) {
		snprintf(b, sizeof(b), "%s\033[K%s", text[top + i], i + 1 < h || foot ? "\r\n" : "");
		feed(b);
	}
	if (foot) {
		snprintf(b, sizeof(b), "status %d of %d %c\033[K", top, LINES, "|/-\\"[spin++ & 3]);
		feed(b);
	}
}

/* the same by scrolling the terminal's rows, as less does */
static void
roll(int by)
{
	char b[256];
	int i, a = head + 1, z = rows - foot;

	snprintf(b, sizeof(b), "\033[%d;%dr", a, z);
	feed(b);
	for (i = 0; i < abs(by); i++) {
		if (by < 0)
			snprintf(b, sizeof(b), "\033[%dH\033M%s\033[K", a, text[--top]);
		else
			snprintf(b, sizeof(b), "\033[%dH\n%s\033[K", z, text[++top + z - a]);
		feed(b);
	}
	feed("\033[r");
}

int
main(void)
{
	static char want[1 << 20];
	int r, i, a, b, x, h, y, by, dir, moves, line, got, last;
	char *s, *w;

	setlocale(LC_CTYPE, "C.UTF-8");
	for (r = 0; r < 3000; r++) {
		selinit();
		tnew(40 + rnd() % 60, rows = 12 + rnd() % 40);
		for (i = 0; i < LINES; i++) {
			if (rnd() % 5 == 0)
				text[i][0] = '\0';
			else
				snprintf(text[i], sizeof(text[i]), "%d %x", i, rnd() % 7 ? rnd() : 0);
		}
		head = rnd() % 3, foot = rnd() % 3 ? 1 : 0, h = rows - head - foot;
		top = 1500 + rnd() % 500;
		feed("before\r\n\033[?1049h");
		page();
		y = head + rnd() % h, x = 0;
		line = top + y - head;
		selstart(x, y, 0);
		dir = rnd() % 2 ? 1 : -1;
		selextend(x, dir > 0 ? 0 : rows - 1, SEL_REGULAR, 0);
		if (!selfollow())
			FAIL("round %d: not followed", r);
		moves = 1 + rnd() % 60;
		last = rnd() % 2;
		for (i = 0, got = 0; i < moves; i++) {
			by = 1 + rnd() % 3;
			/* (now and then back a little) */
			if (rnd() % 12 == 0)
				by = -by;
			by *= -dir;
			if (last) {
				roll(by);
				if (foot && rnd() % 2) { feed("\033[999H"); feed("other status\033[K"); }
			} else {
				top += by;
				page();
			}
			if (selshift() != -by)
				FAIL("round %d: scrolled by %d, seen otherwise", r, by);
			got = 1;
			selextend(x, dir > 0 ? 0 : rows - 1, SEL_REGULAR, 0);
			/* something else changes */
			if (foot && rnd() % 4 == 0) {
				feed("\033[999H\033[K* busy");
				if (selshift())
					FAIL("round %d: a status line scrolled", r);
			}
		}
		selextend(x, dir > 0 ? 0 : rows - 1, SEL_REGULAR, 1);
		selfollowed();
		a = dir > 0 ? top : line;
		b = dir > 0 ? line : top + h - 1;
		if (a > b)
			i = a, a = b, b = i;
		/* the first and the last row are cut where the pointer was */
		for (w = want, i = a; i <= b; i++)
			w += sprintf(w, "%.*s\n", i == b ? 1 : 63, text[i]);
		s = getsel();
		/* (empty rows at the end count for nothing) */
		for (w = want + strlen(want); w > want && w[-1] == '\n'; *--w = '\0')
			;
		for (w = s + (s ? strlen(s) : 0); w > s && w[-1] == '\n'; *--w = '\0')
			;
		if (!s || strcmp(s, want))
			FAIL("round %d (dir %d, header %d, status %d): copied\n%s\nand not\n%s", r, dir, head, foot, s ? s : "nothing", want);
		free(s);
		/* what the program writes later ends the selection */
		page();
		if (sdoc.row || sdoc.on)
			FAIL("round %d: the text is kept", r);
		selclear();
	}
	printf("model-follow: %d selections dragged through a program as they should be\n", r);
	return 0;
}
