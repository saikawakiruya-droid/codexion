#include "internal.h"

/*
** 調停。コーダーの両ドングルの mutex を持った状態で呼ぶ。
** ドングルは、ヒープの先頭の要求に、机の上にあって
** クールダウンが明けているときだけ渡す。コーダーは2本を同時に取るので、
** 両方の行列で先頭である必要がある。
** 今すぐ両方取れるなら 0、通知を待つなら -1、それ以外は
** もう一度確かめる絶対時刻(ドングルのクールダウンの終わり)を返す。
*/
static long long	check_take(t_coder *coder, long long now)
{
	t_dongle	*left;
	t_dongle	*right;
	long long	ready;

	left = &coder->simulation->dongles[coder->left];
	right = &coder->simulation->dongles[coder->right];
	if (left->held || right->held)
		return (-1);
	if (heap_top_id(&left->queue) != coder->index
		|| heap_top_id(&right->queue) != coder->index)
		return (-1);
	ready = left->available_at;
	if (right->available_at > ready)
		ready = right->available_at;
	if (ready > now)
		return (ready);
	return (0);
}

/*
** 2本を同時に取り(保持と待機をしない)、両方の行列から要求を取り下げる。
** 取った時点がコンパイルの開始なので、開始時刻の記録と
** "is compiling" の出力(log_compile_start)もここで行う。
** 両ドングルと simulation_mutex を持った状態で呼ぶ。
*/
static void	take_dongles(t_coder *coder)
{
	coder_dequeue(coder);
	coder->simulation->dongles[coder->left].held = 1;
	coder->simulation->dongles[coder->right].held = 1;
	log_compile_start(coder);
}

/*
** 両ドングルの mutex を持って1回判定する。stop の確認から取得・ログまでを
** simulation_mutex の1つの区間で行う(stop 後に "is compiling" が出ない)。
** 2本取れたら 1、シミュレーションが止まったら 0(要求は取り下げる)、
** 待つ必要があれば 2 を返す。そのとき *wake にいつまで待つかを入れる
** (-1 は通知が来るまで)。
*/
static int	attempt(t_coder *coder, int *dongle_ids, long long *wake)
{
	t_simulation	*simulation;
	int				result;

	simulation = coder->simulation;
	lock_dongles(simulation, dongle_ids, 2);
	pthread_mutex_lock(&simulation->simulation_mutex);
	*wake = -1;
	result = 2;
	if (simulation->stop)
	{
		coder_dequeue(coder);
		result = 0;
	}
	else
	{
		*wake = check_take(coder, now_nanoseconds());
		if (*wake == 0)
		{
			take_dongles(coder);
			result = 1;
		}
	}
	pthread_mutex_unlock(&simulation->simulation_mutex);
	unlock_dongles(simulation, dongle_ids, 2);
	return (result);
}

/*
** 要求を出し(開始時の要求がまだ行列にあれば出さない)、ドングルが
** 渡してくれるまで待つ。2本持てたら true、シミュレーションが止まったら false を
** 返す。取得で両隣の行列の先頭が変わるので、両隣に通知する。
*/
bool	coder_acquire(t_coder *coder)
{
	int			dongle_ids[2];
	int			result;
	long long	wake;

	pair_dongle_ids(coder, dongle_ids);
	coder_enqueue(coder);
	result = attempt(coder, dongle_ids, &wake);
	while (result == 2)
	{
		event_wait(&coder->event, wake);
		result = attempt(coder, dongle_ids, &wake);
	}
	if (result == 1)
		notify_neighbours(coder);
	return (result == 1);
}
