/*
** Log checkers.
**
** check_log() validates one codexion log:
**   - line format "<ms> <id> <message>\n", id in 1..n
**   - timestamps never decrease
**   - per-coder state machine: take, take, compile, debug, refactor
**     (a single coder may take only one dongle)
**   - exactly two dongles taken before "is compiling"
**   - no neighbour (sharing a dongle) compiling at the same time
**   - dongle cooldown respected since the neighbour's release
**   - compile lasts at least time_to_compile
**   - no compile started after the coder's burnout deadline
**   - nothing after "burned out"; burnout reported between the deadline
**     and deadline + 10 ms
**   - stop condition: without burnout every coder compiled `req` times;
**     EXPECT_DONE forbids a burnout, EXPECT_BURNOUT needs exactly one.
**
** check_order() checks the scheduler order when n <= 3 (every pair of
** coders shares a dongle): when coder X starts compiling, no coder Y that
** was already waiting may come before X (fifo: earlier arrival, edf:
** earlier deadline). A margin absorbs millisecond truncation.
**
** Timestamps are truncated to the millisecond: 1 ms of tolerance.
*/
#include "harness.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TOL 1
#define ORDER_MARGIN 2

enum e_state { ST_START, ST_TAKEN, ST_COMP, ST_DEBUG, ST_REFAC };
enum e_msg { M_TAKE, M_COMP, M_DEBUG, M_REFAC, M_BURN, M_BAD };

typedef struct s_coder_st
{
	int			state;
	int			takes;
	long long	cstart;
	long long	cend;
	int			count;
}	t_coder_st;

typedef struct s_line
{
	long long	ts;
	int			id;
	int			msg;
	const char	*text;
	size_t		len;
	int			no;
}	t_line;

static const char	*g_msgs[] = {"has taken a dongle", "is compiling",
	"is debugging", "is refactoring", "burned out"};

static int	fail(char *why, size_t sz, const t_line *l, const char *fmt, ...)
{
	va_list	ap;
	int		off;

	off = 0;
	if (l)
		off = snprintf(why, sz, "line %d [%.*s]: ", l->no,
				(int)l->len, l->text);
	if (off < 0 || (size_t)off >= sz)
		off = 0;
	va_start(ap, fmt);
	vsnprintf(why + off, sz - (size_t)off, fmt, ap);
	va_end(ap);
	return (1);
}

/* Parse one line (without its '\n'). Returns 0 if the format is valid. */
static int	parse_line(t_line *l)
{
	const char	*p;
	const char	*end;
	int			i;

	p = l->text;
	end = l->text + l->len;
	l->ts = 0;
	l->id = 0;
	if (p == end || *p < '0' || *p > '9')
		return (1);
	while (p < end && *p >= '0' && *p <= '9')
		l->ts = l->ts * 10 + (*p++ - '0');
	if (p == end || *p++ != ' ' || p == end || *p < '0' || *p > '9')
		return (1);
	while (p < end && *p >= '0' && *p <= '9' && l->id < 100000)
		l->id = l->id * 10 + (*p++ - '0');
	if (p == end || *p++ != ' ')
		return (1);
	l->msg = M_BAD;
	i = 0;
	while (i < M_BAD)
	{
		if ((size_t)(end - p) == strlen(g_msgs[i])
			&& strncmp(p, g_msgs[i], (size_t)(end - p)) == 0)
			l->msg = i;
		i++;
	}
	return (l->msg == M_BAD);
}

static int	left_nb(int x, int n)
{
	if (x == 1)
		return (n);
	return (x - 1);
}

static int	right_nb(int x, int n)
{
	if (x == n)
		return (1);
	return (x + 1);
}

static int	on_compile(t_coder_st *st, const t_case *c, const t_line *l,
	char *why, size_t sz)
{
	t_coder_st	*me;
	t_coder_st	*a;
	t_coder_st	*b;

	me = &st[l->id];
	a = &st[left_nb(l->id, c->n)];
	b = &st[right_nb(l->id, c->n)];
	if (me->state != ST_TAKEN || me->takes != 2)
		return (fail(why, sz, l, "compiling without exactly two dongles"));
	if (l->ts - me->cstart > c->ttb)
		return (fail(why, sz, l, "compiled after its burnout deadline "
				"(%lld ms)", l->ts - me->cstart));
	if ((a != me && a->state == ST_COMP) || (b != me && b->state == ST_COMP))
		return (fail(why, sz, l, "neighbour is compiling with a shared "
				"dongle"));
	if (l->ts + TOL < a->cend + c->cd || l->ts + TOL < b->cend + c->cd)
		return (fail(why, sz, l, "dongle taken before its cooldown "
				"elapsed"));
	me->cstart = l->ts;
	me->takes = 0;
	me->state = ST_COMP;
	return (0);
}

static int	on_line(t_coder_st *st, const t_case *c, const t_line *l,
	char *why, size_t sz)
{
	t_coder_st	*me;
	long long	late;

	me = &st[l->id];
	if (l->msg == M_TAKE)
	{
		if (me->state != ST_START && me->state != ST_REFAC
			&& me->state != ST_TAKEN)
			return (fail(why, sz, l, "take in the wrong state"));
		me->takes++;
		if (me->takes > 2 || (c->n == 1 && me->takes > 1))
			return (fail(why, sz, l, "more dongles than available"));
		me->state = ST_TAKEN;
	}
	else if (l->msg == M_COMP)
		return (on_compile(st, c, l, why, sz));
	else if (l->msg == M_DEBUG)
	{
		if (me->state != ST_COMP)
			return (fail(why, sz, l, "debugging without compiling"));
		if (l->ts - me->cstart + TOL < c->tc)
			return (fail(why, sz, l, "compile shorter than "
					"time_to_compile"));
		me->cend = l->ts;
		me->count++;
		me->state = ST_DEBUG;
	}
	else if (l->msg == M_REFAC)
	{
		if (me->state != ST_DEBUG)
			return (fail(why, sz, l, "refactoring without debugging"));
		me->state = ST_REFAC;
	}
	else
	{
		late = l->ts - me->cstart;
		if (me->state == ST_COMP)
			return (fail(why, sz, l, "burned out while compiling"));
		if (late + TOL < c->ttb)
			return (fail(why, sz, l, "burned out too early (%lld ms after "
					"compile start)", late));
		if (late > c->ttb + 10)
			return (fail(why, sz, l, "burnout reported too late (%lld ms "
					"after the deadline)", late - c->ttb));
	}
	return (0);
}

static int	check_end(t_coder_st *st, const t_case *c, int expect, int burns,
	char *why, size_t sz)
{
	int	i;
	int	minc;

	minc = -1;
	i = 1;
	while (i <= c->n)
	{
		if (minc < 0 || st[i].count < minc)
			minc = st[i].count;
		i++;
	}
	if (burns == 0 && minc < c->req)
		return (fail(why, sz, NULL, "stopped without burnout before every "
				"coder compiled %d times (min %d)", c->req, minc));
	if (expect == EXPECT_DONE && burns > 0)
		return (fail(why, sz, NULL, "burnout (min compiles %d)", minc));
	if (expect == EXPECT_BURNOUT && burns != 1)
		return (fail(why, sz, NULL, "expected exactly one burnout line, "
				"got %d", burns));
	snprintf(why, sz, "OK %s min_compiles=%d", burns ? "burnout" : "done",
		minc);
	return (0);
}

/* Iterate over the lines of log; returns 0 and fills l, or 1 at the end. */
static int	next_line(const char **cur, t_line *l, char *why, size_t sz,
	int *bad)
{
	const char	*nl;

	if (**cur == '\0')
		return (1);
	nl = strchr(*cur, '\n');
	l->text = *cur;
	l->no++;
	if (!nl)
	{
		l->len = strlen(*cur);
		*bad = fail(why, sz, l, "last line without a newline");
		return (1);
	}
	l->len = (size_t)(nl - *cur);
	*cur = nl + 1;
	return (0);
}

int	check_log(const char *log, const t_case *c, int expect, char *why,
	size_t sz)
{
	t_coder_st	*st;
	t_line		l;
	long long	last;
	int			burns;
	int			bad;

	st = calloc((size_t)c->n + 1, sizeof(*st));
	if (!st)
		return (fail(why, sz, NULL, "out of memory"));
	for (int i = 0; i <= c->n; i++)
		st[i].cend = -1000000;
	memset(&l, 0, sizeof(l));
	last = -1;
	burns = 0;
	bad = 0;
	while (!bad && !next_line(&log, &l, why, sz, &bad))
	{
		if (burns > 0)
			bad = fail(why, sz, &l, "line printed after burned out");
		else if (parse_line(&l))
			bad = fail(why, sz, &l, "bad format");
		else if (l.id < 1 || l.id > c->n)
			bad = fail(why, sz, &l, "coder id out of range");
		else if (l.ts < last)
			bad = fail(why, sz, &l, "timestamp goes backwards");
		else
			bad = on_line(st, c, &l, why, sz);
		burns += (!bad && l.msg == M_BURN);
		last = l.ts;
	}
	if (!bad)
		bad = check_end(st, c, expect, burns, why, sz);
	free(st);
	return (bad);
}

int	check_order(const char *log, const t_case *c, char *why, size_t sz)
{
	long long	arrival[4] = {0, 0, 0, 0};
	long long	last[4] = {0, 0, 0, 0};
	int			waiting[4] = {1, 1, 1, 1};
	long long	kx;
	long long	ky;
	t_line		l;
	int			bad;

	if (c->n > 3)
		return (fail(why, sz, NULL, "check_order needs n <= 3"));
	memset(&l, 0, sizeof(l));
	bad = 0;
	while (!bad && !next_line(&log, &l, why, sz, &bad))
	{
		if (parse_line(&l) || l.id < 1 || l.id > c->n)
			continue ;
		if (l.msg == M_REFAC)
		{
			arrival[l.id] = l.ts + c->tr;
			waiting[l.id] = 1;
		}
		if (l.msg != M_COMP)
			continue ;
		kx = c->edf ? last[l.id] + c->ttb : arrival[l.id];
		for (int y = 1; y <= c->n && !bad; y++)
		{
			if (y == l.id || !waiting[y]
				|| arrival[y] > l.ts - ORDER_MARGIN)
				continue ;
			ky = c->edf ? last[y] + c->ttb : arrival[y];
			if (ky < kx - ORDER_MARGIN)
				bad = fail(why, sz, &l, "coder %d served before coder %d "
						"(keys %lld vs %lld)", l.id, y, kx, ky);
		}
		waiting[l.id] = 0;
		last[l.id] = l.ts;
	}
	if (!bad)
		snprintf(why, sz, "OK order");
	return (bad);
}
