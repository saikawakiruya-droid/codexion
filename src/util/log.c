#include "internal.h"

/*
** simulation_mutex を持った状態で呼ぶ。timestamp = now_nanoseconds() は
** 臨界区間の中で読むので、出力する時刻が戻ることはない。
** "has taken a dongle" を `takes` 行と、そのあとに message を、このコーダー
** とこの時刻で1つのローカルバッファに組み立て、log_write_all() で出す
** (通常は write() 1回)。臨界区間1回につきシステムコール1回なので、
** 出力先が遅くても simulation_mutex を持つ時間が短く済む。
** 書けなかったら(閉じた標準出力、ディスク満杯など)、ログが出せない
** シミュレーションに意味はないので、write_failed を立てて stop にする。
** main が標準エラーに1行出して終了コード 1 で終わる。
*/
static void	write_lines(t_coder *coder, long long timestamp,
	const char *message, int takes)
{
	char	buffer[LOG_LINE_MAX * 3];
	int		length;

	length = 0;
	while (takes-- > 0)
		length += log_format_line(buffer + length, coder, timestamp,
				"has taken a dongle");
	length += log_format_line(buffer + length, coder, timestamp, message);
	if (!log_write_all(buffer, length))
	{
		coder->simulation->write_failed = 1;
		coder->simulation->stop = 1;
	}
}

void	log_state(t_coder *coder, const char *message)
{
	t_simulation	*simulation;

	simulation = coder->simulation;
	pthread_mutex_lock(&simulation->simulation_mutex);
	if (!simulation->stop)
		write_lines(coder, now_nanoseconds(), message, 0);
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

/*
** コンパイルを終えた: "is debugging" を出し、同じ臨界区間で回数を数える。
** 必要回数にちょうど達したら finished_count を増やし、全員そろったら
** その場で stop を立てる。ドングルを放す前に呼ぶので、起こされた隣は
** stop を見て "is compiling" を出さず、これが最終行になる。
*/
void	log_debugging(t_coder *coder)
{
	t_simulation	*simulation;

	simulation = coder->simulation;
	pthread_mutex_lock(&simulation->simulation_mutex);
	if (!simulation->stop)
	{
		write_lines(coder, now_nanoseconds(), "is debugging", 0);
		coder->compiles++;
		if (coder->compiles == simulation->params.number_of_compiles_required)
			simulation->finished_count++;
		if (simulation->finished_count == simulation->params.number_of_coders)
			simulation->stop = 1;
	}
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

/*
** 期限を過ぎていそうなコーダーについてモニターが呼ぶ。期限は
** simulation_mutex の区間の中でもう一度確かめる。その間にコーダーが
** "is compiling" を出して新しいコンパイル開始時刻を記録している
** かもしれないため(log_compile_start を参照)。まだ過ぎていれば、停止と burnout の
** 出力を不可分に行う。他のログ行はすべて同じ mutex の下で `stop` を
** 確かめるので、これが必ず最終行になる。burnout したら true を返す。
*/
bool	log_burnout(t_coder *coder)
{
	t_simulation	*simulation;
	long long		last;
	long long		now;
	bool			burned;

	simulation = coder->simulation;
	burned = false;
	pthread_mutex_lock(&simulation->simulation_mutex);
	pthread_mutex_lock(&coder->state_mutex);
	last = coder->last_start;
	pthread_mutex_unlock(&coder->state_mutex);
	now = now_nanoseconds();
	if (!simulation->stop && now - last
		> (long long)simulation->params.time_to_burnout * NS_PER_MS)
	{
		simulation->stop = 1;
		write_lines(coder, now, "burned out", 0);
		burned = true;
	}
	pthread_mutex_unlock(&simulation->simulation_mutex);
	return (burned);
}

/*
** コーダーが2本を持った: "has taken a dongle" 2行と "is compiling" を、
** 同じ時刻・1回の write() で出す。その時刻は同じ臨界区間で
** コンパイル開始時刻(last_start。モニターが読み、edf の期限に使う)
** としても記録する。
** 取得(held = 1)と同じ simulation_mutex の区間で呼ぶ(呼び出し側が持つ)。
** 取得の時刻 = 開始時刻 = ログの時刻になり、時刻を mutex の中で読むので
** 他の行と前後することもない。stop でないことも呼び出し側が確かめる。
*/
void	log_compile_start(t_coder *coder)
{
	long long	now;

	now = now_nanoseconds();
	pthread_mutex_lock(&coder->state_mutex);
	coder->last_start = now;
	pthread_mutex_unlock(&coder->state_mutex);
	write_lines(coder, now, "is compiling", 2);
}
