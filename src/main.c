#include "codexion.h"

static int	fail(const char *msg)
{
	fprintf(stderr, "Error: %s\n", msg);
	return (1);
}

/* One line naming the invalid value; an empty value is shown as "". */
static int	bad_value(const char *value)
{
	if (!value[0])
		value = "\"\"";
	fprintf(stderr, "Error: invalid argument: %s\n", value);
	return (1);
}

int	main(int argc, char **argv)
{
	t_sim	sim;
	int		err;

	memset(&sim, 0, sizeof(sim));
	err = parse_args(argc, argv, &sim.p);
	if (err < 0)
		return (fail("invalid arguments (usage: ./codexion number_of_coders "
				"time_to_burnout time_to_compile time_to_debug "
				"time_to_refactor number_of_compiles_required "
				"dongle_cooldown fifo|edf)"));
	if (err > 0)
		return (bad_value(argv[err]));
	if (sim_init(&sim))
		return (fail("initialisation failed"));
	err = sim_run(&sim);
	sim_destroy(&sim);
	if (err)
		return (fail("thread creation failed"));
	return (0);
}
