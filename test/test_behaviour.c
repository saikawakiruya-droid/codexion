/*
** Behaviour checks on single runs (each log is also validated by
** check_log()).
**   - single coder: takes its only dongle at 0, burns out at
**     time_to_burnout (within 10 ms), two lines in total
**   - output is unbuffered: the first line reaches a pipe at once
**   - deterministic start: the initial requests are enqueued before the
**     gate opens, odd-numbered coders first, then by number, so at t = 0
**     the arrival order is that order (edf ties -> arrival order)
**   - scheduler order with 2 and 3 coders (check_order())
**   - burnout is the single, last line
**   - all done: the program stops by itself, every coder compiled enough
** usage: test_behaviour <codexion binary>
*/
#include "harness.h"

#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int	g_fails;

static void	failf(const char *what, const char *args, const char *why)
{
	printf("FAIL %s [%s]: %s\n", what, args, why);
	g_fails++;
}

/*
** Run the binary with the argument string `args`, validate the log with
** check_log(expect). Returns the run (caller frees) or status -1.
*/
static int	run_checked(const char *bin, const char *args, int expect,
	int timeout_s, t_run *r)
{
	char	buf[256];
	char	*a[16];
	char	why[512];
	t_case	c;

	snprintf(buf, sizeof(buf), "%s", args);
	split_words(buf, a, 16);
	case_from_args(a, &c);
	if (run_prog(bin, a, timeout_s, r) != 0 || r->status != 0)
	{
		snprintf(why, sizeof(why), "status %d", r->status);
		failf("run", args, why);
		return (1);
	}
	if (check_log(r->out, &c, expect, why, sizeof(why)))
	{
		failf("log", args, why);
		return (1);
	}
	return (0);
}

static void	single_coder(const char *bin)
{
	t_run	r;
	long	ts;
	char	tail[64];

	if (run_checked(bin, "1 800 200 200 200 5 0 edf", EXPECT_BURNOUT, 5,
			&r) == 0)
	{
		if (strncmp(r.out, "0 1 has taken a dongle\n", 23) != 0
			|| sscanf(r.out + 23, "%ld 1 %63[^\n]", &ts, tail) != 2
			|| strcmp(tail, "burned out") != 0 || ts < 800 || ts > 810
			|| strchr(r.out + 23, '\n')[1] != '\0')
			failf("single coder", "1 800 200 200 200 5 0 edf", r.out);
	}
	run_free(&r);
}

/* The first line must reach a pipe within 1 s (burnout only at 3 s). */
static void	unbuffered(const char *bin)
{
	int		fd[2];
	pid_t	pid;
	char	buf[128];
	ssize_t	len;
	struct pollfd	p;

	if (pipe(fd) != 0)
		return (failf("pipe", "", "pipe() failed"));
	pid = fork();
	if (pid == 0)
	{
		dup2(fd[1], 1);
		close(fd[0]);
		close(fd[1]);
		alarm(10);
		execl(bin, bin, "1", "3000", "200", "200", "200", "5", "0", "edf",
			(char *)NULL);
		_exit(127);
	}
	close(fd[1]);
	p.fd = fd[0];
	p.events = POLLIN;
	len = 0;
	if (poll(&p, 1, 1000) == 1)
		len = read(fd[0], buf, sizeof(buf) - 1);
	buf[len < 0 ? 0 : len] = '\0';
	if (strcmp(buf, "0 1 has taken a dongle\n") != 0)
		failf("unbuffered", "1 3000 200 200 200 5 0 edf",
			"first line not delivered through a pipe within 1 s");
	while (read(fd[0], buf, sizeof(buf)) > 0)
		;
	close(fd[0]);
	waitpid(pid, NULL, 0);
}

/* Ids of the first k "is compiling" lines, space-separated. */
static void	first_compilers(const char *log, int k, char *out, size_t sz)
{
	const char	*p;
	long		ts;
	int			id;

	out[0] = '\0';
	p = log;
	while (k > 0 && (p = strstr(p, " is compiling\n")) != NULL)
	{
		while (p > log && p[-1] != '\n')
			p--;
		if (sscanf(p, "%ld %d", &ts, &id) == 2)
			snprintf(out + strlen(out), sz - strlen(out), "%d ", id);
		p = strchr(p, '\n') + 1;
		k--;
	}
}

static void	start_order(const char *bin)
{
	t_run	r;
	char	ids[64];

	if (run_checked(bin, "3 700 200 100 100 2 0 edf", EXPECT_DONE, 10,
			&r) == 0)
	{
		first_compilers(r.out, 3, ids, sizeof(ids));
		if (strcmp(ids, "1 3 2 ") != 0)
			failf("edf start order", "3 700 200 100 100 2 0 edf", ids);
	}
	run_free(&r);
	/* 1 and 3 start together; their lines may come in either order */
	if (run_checked(bin, "4 1000 200 100 100 2 0 fifo", EXPECT_DONE, 10,
			&r) == 0)
	{
		first_compilers(r.out, 2, ids, sizeof(ids));
		if (strcmp(ids, "1 3 ") != 0 && strcmp(ids, "3 1 ") != 0)
			failf("fifo start order", "4 1000 200 100 100 2 0 fifo", ids);
	}
	run_free(&r);
}

static void	scheduler_order(const char *bin)
{
	static const char	*cases[] = {"3 700 200 100 100 10 0 fifo",
		"3 700 200 100 100 10 0 edf", "3 1000 200 50 120 8 0 fifo",
		"3 1000 200 50 120 8 0 edf", "2 1000 100 0 300 8 0 fifo",
		"3 800 100 0 0 10 50 edf", NULL};
	t_run		r;
	char		buf[256];
	char		*a[16];
	char		why[512];
	t_case		c;

	for (int i = 0; cases[i]; i++)
	{
		snprintf(buf, sizeof(buf), "%s", cases[i]);
		split_words(buf, a, 16);
		case_from_args(a, &c);
		if (run_checked(bin, cases[i], EXPECT_ANY, 30, &r) == 0
			&& check_order(r.out, &c, why, sizeof(why)))
			failf("order", cases[i], why);
		run_free(&r);
	}
}

static void	completion(const char *bin)
{
	t_run	r;
	char	pat[32];
	int		cnt;

	run_checked(bin, "4 310 200 100 100 10 0 edf", EXPECT_BURNOUT, 10, &r);
	run_free(&r);
	if (run_checked(bin, "5 800 200 100 100 4 0 edf", EXPECT_DONE, 20,
			&r) == 0)
	{
		for (int id = 1; id <= 5; id++)
		{
			snprintf(pat, sizeof(pat), " %d is debugging\n", id);
			cnt = 0;
			for (char *p = strstr(r.out, pat); p; p = strstr(p + 1, pat))
				cnt++;
			if (cnt < 4)
				failf("completion", "5 800 200 100 100 4 0 edf",
					"a coder compiled fewer than 4 times");
		}
	}
	run_free(&r);
}

int	main(int argc, char **argv)
{
	if (argc != 2)
		return (fprintf(stderr, "usage: %s <codexion>\n", argv[0]), 2);
	single_coder(argv[1]);
	unbuffered(argv[1]);
	start_order(argv[1]);
	scheduler_order(argv[1]);
	completion(argv[1]);
	if (g_fails == 0)
		printf("behaviour: OK\n");
	else
		printf("behaviour: %d failure(s)\n", g_fails);
	return (g_fails != 0);
}
