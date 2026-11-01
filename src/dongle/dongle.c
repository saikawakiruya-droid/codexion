#include "internal.h"

/*
** ドングルの mutex は必ずドングル番号の昇順でロックする(呼び出し側は
** 昇順の番号を渡す。pair_dongle_ids を参照)。全体で1つのこの順序により、
** ドングルの mutex どうしの循環待ちが起きない。
*/
void	lock_dongles(t_simulation *simulation, int *dongle_ids, int count)
{
	int	i;

	i = 0;
	while (i < count)
		pthread_mutex_lock(&simulation->dongles[dongle_ids[i++]].mutex);
}

void	unlock_dongles(t_simulation *simulation, int *dongle_ids, int count)
{
	while (count-- > 0)
		pthread_mutex_unlock(&simulation->dongles[dongle_ids[count]].mutex);
}

/*
** コーダーの判定は自分の2本のドングルだけで決まり、それを共有するのは
** 左右の隣だけなので、その2人を起こす。
*/
void	notify_neighbours(t_coder *coder)
{
	t_coder	*left;
	t_coder	*right;
	long	count;

	count = coder->simulation->params.number_of_coders;
	left = &coder->simulation->coders[((long)coder->index + count - 1)
		% count];
	right = &coder->simulation->coders[((long)coder->index + 1) % count];
	if (left != coder)
		event_notify(&left->event);
	if (right != coder && right != left)
		event_notify(&right->event);
}
