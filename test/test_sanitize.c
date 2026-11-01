/*
** Sanitizer runs: the ASan/LSan/UBSan build and the TSan build are run on
** representative scenarios (completion, burnout, single coder, cooldown,
** 200 coders, required == 0, invalid arguments). A run fails if stderr
** contains any sanitizer report, or if the program was killed or timed
** out. Timings are not checked (sanitizers slow the program down).
** usage: test_sanitize <asan binary> <tsan binary>
*/
#include "harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char	*g_asan[] = {"5 800 200 100 100 5 0 edf",
	"4 310 200 100 100 10 0 edf", "1 800 200 200 200 5 0 fifo",
	"4 1000 100 100 100 3 300 fifo", "200 800 200 200 200 2 0 edf",
	"4 800 200 200 200 0 0 edf", "0 800 200 200 200 5 0 edf",
	"4 800 200 200 200 5 0 rr", "4 +800 200 200 200 5 0 edf",
	"4 abc 200 200 200 5 0 edf", "4 800", NULL};

static const char	*g_tsan[] = {"5 800 200 100 100 5 0 edf",
	"4 310 200 100 100 10 0 edf", "1 800 200 200 200 5 0 fifo",
	"3 700 200 100 100 5 10 fifo", "7 800 200 100 100 4 0 edf",
	"200 800 200 200 200 2 0 edf", "200 800 200 200 200 2 0 fifo",
	"4 0 0 0 0 5 0 edf", NULL};

static int	run_san(const char *kind, const char *bin, const char *args)
{
	char	buf[256];
	char	*a[16];
	t_run	r;
	int		bad;

	snprintf(buf, sizeof(buf), "%s", args);
	split_words(buf, a, 16);
	bad = (run_prog(bin, a, 120, &r) != 0);
	if (!bad)
		bad = (r.timed_out || r.status >= 128
				|| strstr(r.err, "Sanitizer") != NULL
				|| strstr(r.err, "runtime error") != NULL);
	printf("%s %-5s [%s] status=%d\n", bad ? "FAIL" : "ok  ", kind, args,
		r.status);
	if (bad && r.err)
		printf("%.600s\n", r.err);
	fflush(stdout);
	run_free(&r);
	return (bad);
}

int	main(int argc, char **argv)
{
	int	fails;

	if (argc != 3)
		return (fprintf(stderr, "usage: %s <asan bin> <tsan bin>\n",
				argv[0]), 2);
	setenv("ASAN_OPTIONS", "detect_leaks=1", 1);
	setenv("TSAN_OPTIONS", "halt_on_error=0", 1);
	fails = 0;
	for (int i = 0; g_asan[i]; i++)
		fails += run_san("asan", argv[1], g_asan[i]);
	for (int i = 0; g_tsan[i]; i++)
		fails += run_san("tsan", argv[2], g_tsan[i]);
	printf("sanitizers: %s\n", fails ? "FAILED" : "OK");
	return (fails != 0);
}
