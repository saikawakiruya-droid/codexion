#ifndef CODEXION_H
# define CODEXION_H

# include <stdio.h>
# include <string.h>

# include "codexion_types.h"

/*
** The entry points called by main.c. Everything else is internal to src/
** and declared in internal.h.
*/

/* setup/parse.c */
int		parse_arguments(int argc, char **argv, t_params *params);

/* setup/init.c */
int		simulation_initialize(t_simulation *simulation);
void	simulation_destroy(t_simulation *simulation);

/* thread/run.c */
int		simulation_run(t_simulation *simulation);

#endif
