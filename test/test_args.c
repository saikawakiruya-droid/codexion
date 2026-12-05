/*
** Argument validation.
**   - wrong number of arguments: usage message, one stderr line, no stdout,
**     exit status 1
**   - invalid value: exactly "Error: invalid argument <position>: <value>\n"
**     on stderr (the first invalid value in argument order and its 1-based
**     position; an empty string is shown as ""), no stdout, exit status 1
**   - valid edge values (zeros, INT_MAX, leading zeros, leading '+') are
**     accepted
** usage: test_args <codexion binary>
*/
#include "harness.h"

#include <stdio.h>
#include <string.h>

static int	g_fails;

static int	count_lines(const char *s)
{
	int	n;

	n = 0;
	while (*s)
		n += (*s++ == '\n');
	return (n);
}

static void	show(char **a)
{
	int	i;

	printf("[");
	i = 0;
	while (a[i])
	{
		printf("%s'%s'", i ? " " : "", a[i]);
		i++;
	}
	printf("]");
}

static void	run(const char *bin, char **a, t_run *r)
{
	if (run_prog(bin, a, 5, r) != 0)
	{
		printf("FAIL cannot run %s\n", bin);
		g_fails++;
	}
}

/* bad == NULL: wrong argument count (usage line). Otherwise pos is the
** 1-based position of the first invalid value, bad is that value. */
static void	expect_reject(const char *bin, char **a, int pos, const char *bad)
{
	t_run	r;
	char	want[256];
	int		ok;

	run(bin, a, &r);
	ok = (r.status == 1 && r.out_len == 0 && count_lines(r.err) == 1
			&& r.err[r.err_len - 1] == '\n');
	if (ok && bad)
	{
		snprintf(want, sizeof(want), "Error: invalid argument %d: %s\n", pos,
			bad[0] ? bad : "\"\"");
		ok = (strcmp(r.err, want) == 0);
	}
	else if (ok)
		ok = (strstr(r.err, "usage") != NULL);
	if (!ok)
	{
		printf("FAIL reject ");
		show(a);
		printf(" status=%d stdout=%zuB stderr='%s'\n", r.status, r.out_len,
			r.err ? r.err : "");
		g_fails++;
	}
	run_free(&r);
}

static void	expect_accept(const char *bin, char **a, int quiet)
{
	t_run	r;

	run(bin, a, &r);
	if (r.status != 0 || r.err_len != 0 || (quiet && r.out_len != 0))
	{
		printf("FAIL accept ");
		show(a);
		printf(" status=%d stdout=%zuB stderr='%s'\n", r.status, r.out_len,
			r.err ? r.err : "");
		g_fails++;
	}
	run_free(&r);
}

/* Replace argument i of a valid list by v and expect "invalid i+1: v". */
static void	bad_at(const char *bin, int i, const char *v)
{
	char	*a[9] = {"4", "800", "200", "200", "200", "5", "0", "edf", NULL};

	a[i] = (char *)v;
	expect_reject(bin, a, i + 1, v);
}

int	main(int argc, char **argv)
{
	const char	*bin;
	static const char	*bad_num[] = {"-4", "-1", "4.5", "800.0", "abc",
		"0x10", "", " 4", "4 ", "+", "+-5", "++5", "-+5", "+ 5", "2147483648",
		"+2147483648", "99999999999999999999", "1e3", NULL};
	static const char	*bad_sched[] = {"FIFO", "EDF", "rr", "edf ", " fifo",
		"", "fifoo", "+edf", NULL};

	if (argc != 2)
		return (fprintf(stderr, "usage: %s <codexion>\n", argv[0]), 2);
	bin = argv[1];
	/* wrong number of arguments */
	expect_reject(bin, (char *[]){NULL}, 0, NULL);
	expect_reject(bin, (char *[]){"4", "800", "200", "200", "200", "5", "0",
		NULL}, 0, NULL);
	expect_reject(bin, (char *[]){"4", "800", "200", "200", "200", "5", "0",
		"edf", "extra", NULL}, 0, NULL);
	/* invalid numeric value, at every numeric position */
	for (int i = 0; bad_num[i]; i++)
		for (int pos = 0; pos < 7; pos++)
			bad_at(bin, pos, bad_num[i]);
	/* number_of_coders must be at least 1 */
	bad_at(bin, 0, "0");
	bad_at(bin, 0, "+0");
	bad_at(bin, 0, "000");
	/* scheduler must be exactly fifo or edf */
	for (int i = 0; bad_sched[i]; i++)
		bad_at(bin, 7, bad_sched[i]);
	/* several invalid values: the first one in argument order is shown */
	expect_reject(bin, (char *[]){"4", "abc", "-1", "200", "200", "5", "0",
		"rr", NULL}, 2, "abc");
	expect_reject(bin, (char *[]){"0", "abc", "200", "200", "200", "5", "0",
		"edf", NULL}, 1, "0");
	expect_reject(bin, (char *[]){"4", "800", "200", "200", "200", "5", "0",
		"rr", NULL}, 8, "rr");
	/* the same value twice: the position tells which one is shown */
	expect_reject(bin, (char *[]){"4", "800", "x", "x", "200", "5", "0",
		"edf", NULL}, 3, "x");
	/* accepted edge values */
	expect_accept(bin, (char *[]){"1", "800", "200", "200", "200", "5", "0",
		"edf", NULL}, 0);
	expect_accept(bin, (char *[]){"4", "0", "200", "200", "200", "5", "0",
		"edf", NULL}, 0);
	expect_accept(bin, (char *[]){"4", "800", "0", "0", "0", "3", "0",
		"edf", NULL}, 0);
	expect_accept(bin, (char *[]){"3", "2147483647", "0", "0", "0", "1", "0",
		"fifo", NULL}, 0);
	expect_accept(bin, (char *[]){"004", "0800", "200", "200", "200", "2",
		"000", "edf", NULL}, 0);
	expect_accept(bin, (char *[]){"+4", "+800", "+200", "+200", "+200", "+2",
		"+0", "edf", NULL}, 0);
	expect_accept(bin, (char *[]){"+3", "+2147483647", "+0", "+00", "0",
		"+1", "+0", "fifo", NULL}, 0);
	/* number_of_compiles_required == 0: nothing to do, no output at all */
	expect_accept(bin, (char *[]){"4", "800", "200", "200", "200", "0", "0",
		"fifo", NULL}, 1);
	expect_accept(bin, (char *[]){"4", "800", "200", "200", "200", "+0", "0",
		"edf", NULL}, 1);
	if (g_fails == 0)
		printf("args: OK\n");
	else
		printf("args: %d failure(s)\n", g_fails);
	return (g_fails != 0);
}
