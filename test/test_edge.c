/*
** Failure cases and edge cases.
**   - the log cannot be written (standard output closed, /dev/full): the
**     simulation stops, one stderr line "Error: write failed", exit status 1
**   - nobody reads the pipe (SIGPIPE): the process is killed by the signal
**     (status 128 + SIGPIPE); this cannot be handled with the allowed
**     functions, the test only records that it stays that way
**   - not enough memory for the threads (RLIMIT_AS): exit status 1 and one
**     of the two error lines, no crash, no hang
**   - edge values that run: time_to_burnout 0, durations 0, INT_MAX
** usage: test_edge <codexion binary>
*/
#include "harness.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int	g_fails;

static void	failf(const char *what, const char *args, const char *why)
{
	printf("FAIL %s [%s]: %s\n", what, args, why);
	g_fails++;
}

static int	count_of(const char *s, const char *pat)
{
	int	n;

	n = 0;
	for (const char *p = strstr(s, pat); p; p = strstr(p + 1, pat))
		n++;
	return (n);
}

/* Run "line" (8 arguments separated by spaces) with the given options. */
static int	run_line(const char *bin, const char *line, int timeout_s,
	const t_run_opts *opts, t_run *r)
{
	char	buf[128];
	char	*args[16];

	snprintf(buf, sizeof(buf), "%s", line);
	split_words(buf, args, 16);
	if (run_prog_ex(bin, args, timeout_s, opts, r) != 0)
	{
		failf("run", line, "cannot run the program");
		return (-1);
	}
	return (0);
}

static void	write_fails(const char *bin, const char *line, int mode)
{
	t_run_opts	opts;
	t_run		r;

	opts.out = mode;
	opts.as_limit = 0;
	if (run_line(bin, line, 20, &opts, &r) != 0)
		return ;
	if (r.timed_out)
		failf(mode == OUT_CLOSED ? "stdout closed" : "/dev/full", line,
			"did not stop (timeout)");
	else if (r.status != 1)
		failf(mode == OUT_CLOSED ? "stdout closed" : "/dev/full", line,
			"exit status is not 1");
	else if (strcmp(r.err, "Error: write failed\n") != 0)
		failf(mode == OUT_CLOSED ? "stdout closed" : "/dev/full", line,
			"stderr is not exactly 'Error: write failed'");
	run_free(&r);
}

static void	write_failure_cases(const char *bin)
{
	static const char	*lines[] = {"4 800 200 100 100 2 0 edf",
		"4 800 200 100 100 2 0 fifo", "1 800 200 200 200 5 0 fifo",
		"2 800 200 100 100 3 0 edf", "4 310 200 100 100 10 0 edf",
		"20 800 50 20 20 2 0 edf", NULL};

	for (int i = 0; lines[i]; i++)
	{
		write_fails(bin, lines[i], OUT_CLOSED);
		write_fails(bin, lines[i], OUT_FULL);
	}
}

static void	broken_pipe(const char *bin)
{
	t_run_opts	opts;
	t_run		r;

	opts.out = OUT_BROKEN_PIPE;
	opts.as_limit = 0;
	if (run_line(bin, "4 800 200 100 100 2 0 edf", 20, &opts, &r) != 0)
		return ;
	if (r.timed_out || r.status != 128 + SIGPIPE)
		failf("broken pipe", "4 800 200 100 100 2 0 edf",
			"expected to be killed by SIGPIPE");
	run_free(&r);
}

static void	out_of_memory(const char *bin)
{
	t_run_opts	opts;
	t_run		r;

	opts.out = OUT_CAPTURE;
	opts.as_limit = 150L * 1024 * 1024;
	if (run_line(bin, "3000 800 200 100 100 3 0 edf", 30, &opts, &r) != 0)
		return ;
	if (r.timed_out)
		failf("memory limit", "3000 ...", "did not stop (timeout)");
	else if (r.status != 1)
		failf("memory limit", "3000 ...", "exit status is not 1");
	else if (strcmp(r.err, "Error: thread creation failed\n") != 0
		&& strcmp(r.err, "Error: initialisation failed\n") != 0)
		failf("memory limit", "3000 ...", "unexpected stderr");
	run_free(&r);
}

/* A run that must end by itself with status 0 and no stderr. */
static int	plain_run(const char *bin, const char *line, t_run *r)
{
	t_run_opts	opts;

	opts.out = OUT_CAPTURE;
	opts.as_limit = 0;
	if (run_line(bin, line, 20, &opts, r) != 0)
		return (-1);
	if (r->timed_out || r->status != 0 || r->err_len != 0)
	{
		failf("edge run", line, "did not end with status 0 and no stderr");
		run_free(r);
		return (-1);
	}
	return (0);
}

static void	edge_values(const char *bin)
{
	t_run	r;

	if (plain_run(bin, "4 0 200 100 100 5 0 edf", &r) == 0)
	{
		if (count_of(r.out, "burned out") != 1)
			failf("burnout 0", "4 0 200 100 100 5 0 edf",
				"not exactly one 'burned out' line");
		else if (strcmp(strstr(r.out, "burned out"), "burned out\n") != 0)
			failf("burnout 0", "4 0 200 100 100 5 0 edf",
				"'burned out' is not the last line");
		run_free(&r);
	}
	if (plain_run(bin, "4 100 0 0 0 5 0 edf", &r) == 0)
	{
		if (count_of(r.out, "burned out") != 0)
			failf("durations 0", "4 100 0 0 0 5 0 edf", "someone burned out");
		run_free(&r);
	}
	if (plain_run(bin, "4 2147483647 10 10 10 3 0 edf", &r) == 0)
	{
		if (count_of(r.out, "burned out") != 0)
			failf("INT_MAX burnout", "4 2147483647 ...", "someone burned out");
		run_free(&r);
	}
}

int	main(int argc, char **argv)
{
	if (argc != 2)
		return (fprintf(stderr, "usage: %s <codexion>\n", argv[0]), 2);
	write_failure_cases(argv[1]);
	broken_pipe(argv[1]);
	out_of_memory(argv[1]);
	edge_values(argv[1]);
	if (g_fails == 0)
		printf("edge: OK\n");
	else
		printf("edge: %d failure(s)\n", g_fails);
	return (g_fails != 0);
}
