#include "internal.h"

/* コーダー自身の2本のドングル。昇順(= ロックする順)に並べる。 */
void	pair_dongle_ids(t_coder *coder, int *dongle_ids)
{
	dongle_ids[0] = coder->left;
	dongle_ids[1] = coder->right;
	if (coder->right < coder->left)
	{
		dongle_ids[0] = coder->right;
		dongle_ids[1] = coder->left;
	}
}

/*
** 新しい要求の到着番号: 全体の通し番号。コーダーの両ドングルを
** ロックした状態で取るので、番号の順が要求がドングルに届いた順になる。
*/
static long long	next_sequence(t_simulation *simulation)
{
	long long	sequence;

	pthread_mutex_lock(&simulation->sequence_mutex);
	sequence = simulation->sequence;
	simulation->sequence++;
	pthread_mutex_unlock(&simulation->sequence_mutex);
	return (sequence);
}

/*
** このコーダーの要求を1つ、両方のドングルの行列に入れる
** (すでに行列にあれば何もしない。例: シミュレーション開始前に
** 全員ぶん入れる開始時の要求)。
** 優先度はスケジューラの関数で決める(priority.c を参照)。
** key が同じなら到着順(heap.c を参照)。
*/
void	coder_enqueue(t_coder *coder)
{
	t_simulation	*simulation;
	int				dongle_ids[2];
	t_request		request;

	if (coder->queued)
		return ;
	simulation = coder->simulation;
	pair_dongle_ids(coder, dongle_ids);
	lock_dongles(simulation, dongle_ids, 2);
	coder->queued = 1;
	request.sequence = next_sequence(simulation);
	request.key = simulation->priority(coder, request.sequence);
	request.id = coder->index;
	heap_push(&simulation->dongles[coder->left].queue, request);
	heap_push(&simulation->dongles[coder->right].queue, request);
	unlock_dongles(simulation, dongle_ids, 2);
}

/*
** 2本を机に戻す。クールダウンが明けるまで(available_at)は使えない。
** そのあと両隣を起こす。
*/
void	coder_release(t_coder *coder)
{
	t_simulation	*simulation;
	int				dongle_ids[2];
	long long		available;
	t_dongle		*dongle;

	simulation = coder->simulation;
	pair_dongle_ids(coder, dongle_ids);
	lock_dongles(simulation, dongle_ids, 2);
	available = now_nanoseconds()
		+ (long long)simulation->params.dongle_cooldown * NS_PER_MS;
	dongle = &simulation->dongles[coder->left];
	dongle->held = 0;
	dongle->available_at = available;
	dongle = &simulation->dongles[coder->right];
	dongle->held = 0;
	dongle->available_at = available;
	unlock_dongles(simulation, dongle_ids, 2);
	notify_neighbours(coder);
}

/* 待っている要求を取り下げる(呼び出し側が両ドングルの mutex を持つ)。 */
void	coder_dequeue(t_coder *coder)
{
	t_simulation	*simulation;

	simulation = coder->simulation;
	coder->queued = 0;
	heap_remove(&simulation->dongles[coder->left].queue, coder->index);
	heap_remove(&simulation->dongles[coder->right].queue, coder->index);
}
