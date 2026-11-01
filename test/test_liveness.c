/*
** Liveness matrix: every scenario is run `runs` times and each log is
** validated by check_log().
**   - feasible scenarios must finish without any burnout
**   - infeasible scenarios (and the single coder) must end with exactly
**     one, final "burned out" line, reported on time
** Prints the number of failures per scenario.
** usage: test_liveness <codexion binary> [runs] [done|burnout "<8 args>"]
**        (with the last two arguments, only that scenario is run)
*/
#include "harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct s_scenario
{
	int			expect;
	const char	*args;
}	t_scenario;

static const t_scenario	g_cases[] = {
	{EXPECT_DONE, "3 700 200 100 100 15 0 edf"},
	{EXPECT_DONE, "5 800 200 100 100 20 0 edf"},
	{EXPECT_DONE, "7 800 200 100 100 15 0 edf"},
	{EXPECT_DONE, "4 410 200 100 100 20 0 edf"},
	{EXPECT_DONE, "6 610 200 100 100 10 0 edf"},
	{EXPECT_DONE, "8 610 200 100 100 10 0 edf"},
	{EXPECT_DONE, "5 800 200 200 200 7 0 edf"},
	{EXPECT_DONE, "5 1000 200 200 200 7 0 edf"},
	{EXPECT_DONE, "5 1000 200 100 100 20 0 edf"},
	{EXPECT_DONE, "3 700 200 90 100 15 0 edf"},
	{EXPECT_DONE, "3 700 200 100 100 15 10 edf"},
	{EXPECT_DONE, "200 800 200 200 200 3 0 edf"},
	{EXPECT_DONE, "4 1000 100 100 100 5 300 edf"},
	{EXPECT_DONE, "2 410 200 0 0 10 0 edf"},
	{EXPECT_DONE, "5 800 200 200 200 7 0 fifo"},
	{EXPECT_DONE, "4 410 200 100 100 20 0 fifo"},
	{EXPECT_BURNOUT, "3 590 200 100 100 15 0 edf"},
	{EXPECT_BURNOUT, "4 310 200 100 100 10 0 edf"},
	{EXPECT_BURNOUT, "2 410 200 200 200 5 0 fifo"},
	{EXPECT_BURNOUT, "1 800 200 200 200 5 0 fifo"},
	{EXPECT_BURNOUT, "1 800 200 200 200 5 0 edf"},
	{0, NULL}
};

/* Run one scenario once; returns 0 if the log is valid. */
static int	run_once(const char *bin, const t_scenario *s, char *why,
	size_t sz)
{
	char	buf[256];
	char	*a[16];
	t_case	c;
	t_run	r;
	int		bad;

	snprintf(buf, sizeof(buf), "%s", s->args);
	if (split_words(buf, a, 16) != 8)
		return (snprintf(why, sz, "bad scenario"), 1);
	case_from_args(a, &c);
	bad = 1;
	if (run_prog(bin, a, 60, &r) != 0)
		snprintf(why, sz, "cannot run");
	else if (r.status != 0)
		snprintf(why, sz, "exit status %d%s", r.status,
			r.timed_out ? " (timeout)" : "");
	else
		bad = check_log(r.out, &c, s->expect, why, sz);
	run_free(&r);
	return (bad);
}

static int	run_scenario(const char *bin, const t_scenario *s, int runs)
{
	char	why[512];
	char	first[512];
	int		fails;

	fails = 0;
	first[0] = '\0';
	for (int i = 0; i < runs; i++)
	{
		if (run_once(bin, s, why, sizeof(why)))
		{
			if (fails++ == 0)
				snprintf(first, sizeof(first), "%s", why);
		}
	}
	printf("%-34s %-8s %d/%d%s%s\n", s->args,
		s->expect == EXPECT_DONE ? "done" : "burnout", fails, runs,
		fails ? "  first failure: " : "", first);
	fflush(stdout);
	return (fails);
}

int	main(int argc, char **argv)
{
	t_scenario	one;
	int			runs;
	int			total;

	if (argc != 2 && argc != 3 && argc != 5)
		return (fprintf(stderr, "usage: %s <codexion> [runs] "
				"[done|burnout \"<args>\"]\n", argv[0]), 2);
	runs = 5;
	if (argc >= 3)
		runs = atoi(argv[2]);
	printf("%-34s %-8s %s\n", "arguments", "expect", "failures/runs");
	total = 0;
	if (argc == 5)
	{
		one.expect = EXPECT_BURNOUT;
		if (strcmp(argv[3], "done") == 0)
			one.expect = EXPECT_DONE;
		one.args = argv[4];
		total = run_scenario(argv[1], &one, runs);
	}
	else
		for (int i = 0; g_cases[i].args; i++)
			total += run_scenario(argv[1], &g_cases[i], runs);
	printf("liveness: %s\n", total ? "FAILED" : "OK");
	return (total != 0);
}
