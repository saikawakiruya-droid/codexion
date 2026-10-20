#include <stdio.h>
#include <string.h>
#include "codexion.h"

static int	fail(const char *msg)
{
	fprintf(stderr, "Error: %s\n", msg);
	return (1);
}

int	main(int argc, char **argv)
{
	t_sim	sim;
	int		err;

	memset(&sim, 0, sizeof(sim));
	if (parse_args(argc, argv, &sim.p))
		return (fail("invalid arguments (usage: ./codexion number_of_coders "
				"time_to_burnout time_to_compile time_to_debug "
				"time_to_refactor number_of_compiles_required "
				"dongle_cooldown fifo|edf)"));
	if (sim_init(&sim))
		return (fail("initialisation failed"));
	err = sim_run(&sim);
	sim_destroy(&sim);
	if (err)
		return (fail("thread creation failed"));
	return (0);
}
