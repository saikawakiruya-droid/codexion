# 許可関数の利用箇所(2026-11-01)

依頼: 「今回の許可関数について、実際の利用箇所をしめしながらおしえて」

課題の許可関数(`docs/translation_ja.md` 178行目):
`pthread_create`, `pthread_join`, `pthread_mutex_init`, `pthread_mutex_lock`, `pthread_mutex_unlock`,
`pthread_mutex_destroy`, `pthread_cond_init`, `pthread_cond_wait`, `pthread_cond_timedwait`,
`pthread_cond_signal`, `pthread_cond_broadcast`, `pthread_cond_destroy`, `gettimeofday`, `clock_gettime`,
`usleep`, `write`, `malloc`, `free`, `printf`, `fprintf`, `strcmp`, `strlen`, `atoi`, `memset`

## 確認方法

- ソース(`main.c`、`src/**/*.c`)を grep して呼び出し箇所を確認。
- ビルド済みの `codexion` を `nm -u` で見て、実際にリンクされる外部関数を確認。
  許可関数以外は `__libc_start_main`・`__stack_chk_fail`・`__cxa_finalize` などコンパイラ/起動処理が入れるものだけ
  (ソースからは呼んでいない)。**許可外の関数は使っていない。**

## 使っている関数(20個)

### スレッド

| 関数 | 箇所 | 役割 |
|---|---|---|
| `pthread_create` | src/thread/run.c:55(モニター)、:62(各コーダー) | スレッドを作る |
| `pthread_join` | src/thread/run.c:71(モニター)、:73(各コーダー) | 終了を待つ |

### mutex

| 関数 | 箇所 | 役割 |
|---|---|---|
| `pthread_mutex_init` | src/setup/init.c:36-38(ドングル・`state_mutex`・`event.mutex`)、:57・:60(`simulation_mutex`・`sequence_mutex`) | 初期化 |
| `pthread_mutex_destroy` | src/setup/init.c:43-47(初期化失敗時の巻き戻し)、:66、:79-87(後片付け) | 破棄 |
| `pthread_mutex_lock` / `unlock` | 下表 | 共有データを守る |

lock/unlock の主な箇所と守るもの:

| mutex | 箇所 | 守るもの |
|---|---|---|
| ドングルの `mutex` | src/dongle/dongle.c:14・:20(複数本をまとめて取る/放す)、src/thread/coder.c:12-19(1人のとき) | ドングルの状態・待ち行列 |
| `sequence_mutex` | src/dongle/request.c:23-26 | FIFO 用の到着番号 |
| `state_mutex` | src/thread/monitor.c:12-15、src/thread/run.c:31-33、src/util/log.c:79-81・:110-112 | コーダーの最終コンパイル開始時刻など |
| `simulation_mutex` | src/util/log.c:31-34・:48-58・:78-90・:106-115、src/thread/run.c:5-8・:40-45・:81-91 | ログ出力の直列化、`stop`、`finished_count`、開始の合図 |
| `event.mutex` | src/thread/event.c:5-8・:21-36 | 起こす合図のフラグ |

### 条件変数

| 関数 | 箇所 | 役割 |
|---|---|---|
| `pthread_cond_init` | src/setup/init.c:39(各コーダーの `event.condition`)、:58(`gate`) | 初期化 |
| `pthread_cond_destroy` | src/setup/init.c:64、:82、:86 | 破棄 |
| `pthread_cond_wait` | src/thread/event.c:28(期限なしで待つ)、src/thread/run.c:7(開始の合図 `gate` を待つ) | 待つ |
| `pthread_cond_timedwait` | src/thread/event.c:32 | 期限つきで待つ(sleep の代わり。stop で早めに起こせる) |
| `pthread_cond_signal` | src/thread/event.c:7(`event_notify`) | 特定のコーダー1人を起こす |
| `pthread_cond_broadcast` | src/thread/run.c:44 | 全スレッドに開始を知らせる |

### 時間・待機

| 関数 | 箇所 | 役割 |
|---|---|---|
| `gettimeofday` | src/util/time.c:7(`now_microseconds`) | 現在時刻(µs)。`pthread_cond_timedwait` の期限もこの時計から作る(src/util/time.c:11 `microseconds_to_timespec`) |
| `usleep` | src/thread/monitor.c:47 | モニターが1周見て誰も burnout していなければ少し休む |

### 出力

| 関数 | 箇所 | 役割 |
|---|---|---|
| `write` | src/util/log.c:22 | ログ行をまとめた1つのバッファを1回で出す(`simulation_mutex` の中) |
| `fprintf` | main.c:5、:14 | 引数エラーを stderr に出す |

### メモリ・文字列

| 関数 | 箇所 | 役割 |
|---|---|---|
| `malloc` | src/setup/init.c:98-100 | ドングル・コーダー・要求プールの配列 |
| `free` | src/setup/init.c:88-90(後片付け)、:104-106(確保失敗時) | 解放 |
| `memset` | main.c:23 | `t_simulation` を0で初期化 |
| `strcmp` | src/setup/parse.c:41 | スケジューラ名(`fifo` / `edf`)の照合 |

## 使っていない関数(4個)

| 関数 | 使っていない理由 |
|---|---|
| `clock_gettime` | 時計は `gettimeofday` に統一。`pthread_cond_timedwait` の期限は既定で CLOCK_REALTIME なので、同じ実時間の時計で揃う |
| `printf` | ログは `write` 1回、エラーは `fprintf(stderr, ...)` |
| `strlen` | ログは自前の整形(src/util/log_format.c)で長さを返すので不要 |
| `atoi` | 符号・範囲・不正文字を検出できないため、自前の `parse_unsigned_int`(src/setup/parse.c:8)で解析 |

## 補足

- ヘッダー: `include/internal.h` で `<pthread.h>`・`<sys/time.h>`・`<unistd.h>`・`<stdlib.h>`・`<string.h>`・`<stdio.h>` に加え、
  `ETIMEDOUT` のための `<errno.h>`、`INT_MAX` のための `<limits.h>` を読む(マクロだけで関数は使っていない)。
- 戻り値: `pthread_*_init` と `pthread_create`・`malloc` は失敗を見て巻き戻している。`write` は失敗時に何もせず戻るだけ(src/util/log.c:22)。
