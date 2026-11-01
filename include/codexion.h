#ifndef CODEXION_H
# define CODEXION_H

# include <stdio.h>
# include <string.h>

# include "codexion_types.h"

/*
** main.c が呼ぶ入口の関数。それ以外は src/ の内部用で、
** internal.h で宣言する。
*/

/* setup/parse.c */
int		parse_arguments(int argc, char **argv, t_params *params);

/* setup/init.c */
int		simulation_initialize(t_simulation *simulation);
void	simulation_destroy(t_simulation *simulation);

/* thread/run.c */
int		simulation_run(t_simulation *simulation);

#endif
