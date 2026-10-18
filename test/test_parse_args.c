#include "../codexion.h"
#include <stdio.h>
#include <limits.h>
#include <string.h>

typedef struct s_case
{
	const char	*label;
	char		*argv[9];
	bool		expect_ok;
	t_config	expect;
}	t_case;

static int	g_count;
static int	g_case_fail;
static int	g_field_fail;

static void	check_field(const char *label, const char *field,
	int got, int want)
{
	if (got != want)
	{
		printf("  [FAIL] %s: field %s = %d, expected %d\n",
			label, field, got, want);
		g_field_fail++;
	}
}

static void	run_case(const t_case *c)
{
	char		*argv[9];
	t_config	config;
	bool		ok;
	int			i;

	i = 0;
	while (i < 9)
	{
		argv[i] = c->argv[i];
		i++;
	}
	memset(&config, 0, sizeof(config));
	ok = parse_args(argv, &config);
	g_count++;
	if (ok != c->expect_ok)
	{
		printf("[FAIL] %-32s parse_args -> %s (expected %s)\n",
			c->label, ok ? "true" : "false",
			c->expect_ok ? "true" : "false");
		g_case_fail++;
		return ;
	}
	printf("[PASS] %-32s parse_args -> %s\n", c->label,
		ok ? "true" : "false");
	if (!ok)
		return ;
	check_field(c->label, "number_of_coders",
		config.number_of_coders, c->expect.number_of_coders);
	check_field(c->label, "time_to_burnout",
		config.time_to_burnout, c->expect.time_to_burnout);
	check_field(c->label, "time_to_compile",
		config.time_to_compile, c->expect.time_to_compile);
	check_field(c->label, "time_to_debug",
		config.time_to_debug, c->expect.time_to_debug);
	check_field(c->label, "time_to_refactor",
		config.time_to_refactor, c->expect.time_to_refactor);
	check_field(c->label, "number_of_compiles_required",
		config.number_of_compiles_required,
		c->expect.number_of_compiles_required);
	check_field(c->label, "dongle_cooldown",
		config.dongle_cooldown, c->expect.dongle_cooldown);
	check_field(c->label, "scheduler",
		(int)config.scheduler, (int)c->expect.scheduler);
}

int	main(void)
{
	static const t_case	cases[] = {
	{"valid: fifo mid-range",
		{"prog", "5", "800", "200", "200", "200", "3", "100", "fifo"},
		true, {5, 800, 200, 200, 200, 3, 100, fifo}},
	{"valid: edf scheduler",
		{"prog", "5", "800", "200", "200", "200", "3", "100", "edf"},
		true, {5, 800, 200, 200, 200, 3, 100, edf}},
	{"valid: single coder, zero times",
		{"prog", "1", "800", "0", "0", "0", "1", "0", "fifo"},
		true, {1, 800, 0, 0, 0, 1, 0, fifo}},
	{"valid: leading + accepted",
		{"prog", "+5", "800", "200", "200", "200", "3", "100", "fifo"},
		true, {5, 800, 200, 200, 200, 3, 100, fifo}},
	{"valid: leading zeros accepted",
		{"prog", "007", "800", "200", "200", "200", "3", "100", "fifo"},
		true, {7, 800, 200, 200, 200, 3, 100, fifo}},
	{"valid: INT_MAX accepted",
		{"prog", "5", "2147483647", "200", "200", "200", "3", "100", "fifo"},
		true, {5, INT_MAX, 200, 200, 200, 3, 100, fifo}},
	{"invalid: number_of_coders = 0",
		{"prog", "0", "800", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: time_to_burnout = 0",
		{"prog", "5", "0", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: number_of_compiles_required = 0",
		{"prog", "5", "800", "200", "200", "200", "0", "100", "fifo"},
		false, {0}},
	{"invalid: negative number",
		{"prog", "5", "-1", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: non-numeric",
		{"prog", "abc", "800", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: decimal point",
		{"prog", "5", "800", "2.5", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: trailing garbage",
		{"prog", "5abc", "800", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: leading space",
		{"prog", " 5", "800", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: trailing space",
		{"prog", "5 ", "800", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: empty string",
		{"prog", "", "800", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: overflow INT_MAX+1",
		{"prog", "5", "2147483648", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: hex format",
		{"prog", "0x10", "800", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	{"invalid: scheduler wrong case",
		{"prog", "5", "800", "200", "200", "200", "3", "100", "FIFO"},
		false, {0}},
	{"invalid: scheduler unknown value",
		{"prog", "5", "800", "200", "200", "200", "3", "100", "round_robin"},
		false, {0}},
	{"invalid: scheduler empty",
		{"prog", "5", "800", "200", "200", "200", "3", "100", ""},
		false, {0}},
	{"invalid: plus sign alone",
		{"prog", "+", "800", "200", "200", "200", "3", "100", "fifo"},
		false, {0}},
	};
	size_t	n;
	size_t	i;

	n = sizeof(cases) / sizeof(cases[0]);
	i = 0;
	while (i < n)
	{
		run_case(&cases[i]);
		i++;
	}
	printf("---\n%d cases run: %d passed, %d failed, %d field mismatch(es)\n",
		g_count, g_count - g_case_fail, g_case_fail, g_field_fail);
	if (g_case_fail > 0 || g_field_fail > 0)
		return (1);
	return (0);
}
