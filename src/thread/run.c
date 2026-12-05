#include "internal.h"

void	wait_gate(t_simulation *simulation)
{
	pthread_mutex_lock(&simulation->simulation_mutex);
	while (!simulation->started)
		pthread_cond_wait(&simulation->gate, &simulation->simulation_mutex);
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

bool	simulation_stopped(t_simulation *simulation)
{
	bool	stop;

	pthread_mutex_lock(&simulation->simulation_mutex);
	stop = simulation->stop;
	pthread_mutex_unlock(&simulation->simulation_mutex);
	return (stop);
}

void	simulation_set_stop(t_simulation *simulation)
{
	pthread_mutex_lock(&simulation->simulation_mutex);
	simulation->stop = 1;
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

/*
** 全スレッドを先に作ってから一斉に動かすので、全員が同じ時刻から始まる。
** 全員が時刻 0 にドングルを要求する。この開始時の要求は、誰も動く前に
** ここで「奇数番号が先、次に番号順」で入れる。key はすべて同じ
** (edf: 同じ期限)なので、この投入順が到着順になり、最初の調停を
** 決まった形で決める。number_of_compiles_required == 0 のときは、全員が
** すでに「0回以上」コンパイル済みなので、その場で終了する。
*/
static void	open_gate(t_simulation *simulation)
{
	t_coder	*coder;
	int		count;
	int		i;

	simulation->start = now_nanoseconds();
	count = simulation->params.number_of_coders;
	i = 0;
	while (i < count)
	{
		coder = &simulation->coders[i];
		pthread_mutex_lock(&coder->state_mutex);
		coder->last_start = simulation->start;
		pthread_mutex_unlock(&coder->state_mutex);
		if (count > 1)
			coder_enqueue(coder);
		i += 2;
		if (i >= count && i % 2 == 0)
			i = 1;
	}
	pthread_mutex_lock(&simulation->simulation_mutex);
	if (simulation->params.number_of_compiles_required == 0)
		simulation->stop = 1;
	simulation->started = 1;
	pthread_cond_broadcast(&simulation->gate);
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

bool	simulation_run(t_simulation *simulation)
{
	t_coder	*coders;
	int		i;
	int		failed;

	coders = simulation->coders;
	if (pthread_create(&simulation->monitor, NULL, monitor_routine,
			simulation) != 0)
		return (false);
	failed = 0;
	i = 0;
	while (i < simulation->params.number_of_coders && !failed)
	{
		if (pthread_create(&coders[i].thread, NULL, coder_routine,
				&coders[i]) != 0)
			failed = 1;
		else
			i++;
	}
	if (failed)
		simulation_set_stop(simulation);
	open_gate(simulation);
	pthread_join(simulation->monitor, NULL);
	while (i-- > 0)
		pthread_join(coders[i].thread, NULL);
	return (!failed);
}
