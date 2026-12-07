#include "internal.h"

/*
** buffer の length バイトを標準出力に全部書く。write() が途中までしか
** 書かなかったときは残りを書き直し、シグナルで中断された(EINTR)ときも
** やり直す。書けなければ(エラー、または 0 バイト)false を返す。
*/
bool	log_write_all(const char *buffer, int length)
{
	int		done;
	long	written;

	done = 0;
	while (done < length)
	{
		written = write(1, buffer + done, length - done);
		if (written > 0)
			done += (int)written;
		else if (written == 0 || errno != EINTR)
			return (false);
	}
	return (true);
}
