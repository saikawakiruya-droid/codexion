# Design Document

## Overview
**Purpose**: 42 課題「Codexion」の必須部分を完成させる実行ファイル `codexion` を作る。N 人のコーダーが円環上で N 個のドングルを共有する様子を、pthread でシミュレーションする。
**Users**: 評価者(ピア・Deepthought)はログ・Makefile・README で検証する。作者は防御(Recode)で設計を説明する。
**Impact**: 既存の引数パースはそのまま使い、シミュレーション本体(時刻・ログ・ヒープ・ドングル・コーダー・モニター・初期化/後始末)を追加する。あわせて `include/` と `src/` に整理する。

### Goals
- 要件 1〜9 をすべて満たす(10ms 以内の burnout ログ、デッドロックなし、決定的な裁定、リークなし、競合なし)。
- 各ファイル・各関数が42 Norm(1ファイル5関数以内、1関数25行以内、引数4個以内、変数5個以内)に収まる構成にする。
- 防御で説明しやすいように、ロック順と停止の仕組みを単純に保つ。

### Non-Goals
- ボーナス部分、`_bonus` ファイル。
- 42ヘッダの挿入(ユーザーが行う)。
- ログの可視化ツール。

## Boundary Commitments

### This Spec Owns
- `codexion` の起動から終了まで: 引数検証(既存)、初期化、スレッド生成、シミュレーション、停止、後始末。
- ドングルの状態(保持者・クールダウン明け時刻・待ち行列)と、その取得・解放の規約。
- 自前ヒープ(優先度付きキュー)と、fifo/edf の比較規則。
- ログ形式と、停止フラグの直列化。
- `Makefile`、`README.md` / `README.ja.md`、`test/` 配下のテスト。

### Out of Boundary
- ボーナス部分、`bonus` ルール。
- 42標準ヘッダコメント。
- 評価環境の構築(norminette・valgrind のインストール)。

### Allowed Dependencies
- libc のホワイトリスト関数のみ(要件 8.4): `pthread_*`, `gettimeofday`, `usleep`, `write`, `malloc`, `free`, `printf`, `fprintf`, `strcmp`, `strlen`, `atoi`, `memset`(`clock_gettime` も可)。
- `<stdbool.h>`, `<limits.h>`, `<pthread.h>`, `<sys/time.h>`, `<unistd.h>`, `<stdlib.h>`, `<stdio.h>`, `<string.h>` のヘッダ。
- `test/` のみ: 上記に加えて `popen`/`pclose`/`fgets`/`sscanf` などを使ってよい(提出・採点の対象外)。
- 依存の方向: `types(codexion.h) → [time + log] → heap → dongle → coder / monitor → init / cleanup → simulation → main`。左のモジュールは右のモジュールを呼ばない。time と log は相互に呼び合う1つの基盤単位として扱う(`precise_sleep` → `sim_is_stopped`、`log_state` → `sim_now`)。

### Revalidation Triggers
- `t_request` の比較規則(key → seq → coder_id)を変えたとき → heap テストと EDF タイブレークの記述を見直す。
- ロック順(dongle → log → state)を変えたとき → デッドロックの説明(README)を見直す。
- ドングルの割り当て(左 = k-1、右 = k % n、奇数偶数逆順)を変えたとき → デッドロック証明とシナリオテストを見直す。

## Architecture

### Existing Architecture Analysis
- `parse_args()` / `arg_fail()` / `print_usage()` はそのまま維持する(要件 1.7)。
- `codexion.h` を `include/` に、`main.c` を `src/` に移す。それに伴い、Makefile は `-Iinclude` に、`test/test_parse_args.c` のビルド行も変える。

### Architecture Pattern & Boundary Map

```mermaid
graph TB
    Main[main] --> Parse[parse_args]
    Main --> Sim[simulation run]
    Sim --> Init[init]
    Sim --> CoderT[coder threads x N]
    Sim --> MonT[monitor thread]
    Sim --> Clean[cleanup]
    CoderT --> Dongle[dongle take release]
    Dongle --> Heap[heap per dongle]
    CoderT --> Log[log and stop flag]
    MonT --> Log
    MonT --> Dongle
    CoderT --> Time[time and precise sleep]
    MonT --> Time
```

**Architecture Integration**:
- 採用パターン: ドングルごとに mutex・cond・ヒープを持つ分散型の裁定。各ドングルを奪い合うのは隣接する2人だけなので、局所的なロックで済む。
- 直列化点: `log_mtx` が「ログ出力」「停止フラグ」「burnout 判定」「compile 開始時刻の更新」を一括して守る。
- グローバル変数は使わない。すべての状態は `t_sim` から辿る(`t_coder.sim` で逆参照する)。

### Lock Order(全体で固定)
1. `t_dongle.mtx`(同時に1つだけ持つ。2つのドングル mutex を重ねて持たない)
2. `t_sim.log_mtx`
3. `t_coder.state_mtx`

逆順のロック取得は禁止する。モニターが broadcast するときは `log_mtx` を離してから、各 `dongle.mtx` を1つずつ取る。

### Technology Stack

| Layer | Choice / Version | Role in Feature | Notes |
|---|---|---|---|
| Language | C (C99相当) / `cc` | 実装言語 | `-Wall -Wextra -Werror -pthread` |
| Concurrency | POSIX threads | コーダー N 個 + モニター1個 | mutex / cond / timedwait |
| Build | GNU make | `NAME/all/clean/fclean/re/debug/test` | 再リンクしない |
| Runtime (dev) | WSL Ubuntu (cc 15.2) | ビルド・テスト・valgrind | 評価環境は Linux を想定 |

## File Structure Plan

### Directory Structure
```
cordection/
├── Makefile                 # NAME=codexion, -Iinclude, all/clean/fclean/re/debug/test
├── include/
│   └── codexion.h           # 全型定義・定数・全プロトタイプ(唯一のヘッダ)
├── src/
│   ├── main.c               # 移動: argc 確認 → parse_args → sim_run の結果を終了コードへ
│   ├── parse_args.c         # 既存(変更なし)
│   ├── arg_error.c          # 既存(変更なし)
│   ├── time.c               # now_ms, sim_now, precise_sleep, ms_to_timespec
│   ├── log.c                # log_state, sim_is_stopped, sim_stop
│   ├── log_line.c           # log_line_locked, (static) 10進変換・メッセージ選択
│   ├── heap.c               # heap_init, heap_destroy, heap_push, heap_pop, heap_peek
│   ├── heap_order.c         # request_before(比較), sift_up, sift_down(static 含む)
│   ├── dongle.c             # dongle_take, dongle_release, (static) can_take / wait_turn
│   ├── coder.c              # coder_routine, (static) take_dongles, do_compile, rest_phase
│   ├── monitor.c            # monitor_routine, (static) check_burnout, all_done, wake_all_dongles
│   ├── init.c               # sim_init, (static) init_dongles, init_coders, assign_dongles
│   ├── cleanup.c            # sim_destroy, (static) destroy_dongles, destroy_coders
│   └── simulation.c         # sim_run, (static) start_threads, join_coders, abort_threads, wake_dongles
├── test/
│   ├── README.md / README.ja.md  # 実行方法(英・日)
│   ├── test_parse_args.c    # 既存(include パスのみ追随)
│   ├── test_heap.c          # ヒープ・比較規則の単体テスト
│   ├── test_time_log.c      # 時刻・sleep・ログ・停止の単体テスト
│   ├── test_dongle.c        # ドングル取得・クールダウン・裁定の単体テスト
│   └── test_scenarios.c     # ./codexion を popen で実行し、ログを検査するシナリオテスト
├── README.md                # 英語(課題必須セクション)
└── README.ja.md             # 日本語版
```

### Modified Files
- `codexion.h` → `include/codexion.h` — 移動し、シミュレーション用の型とプロトタイプを追加する。既存の宣言は変えない。
- `main.c` → `src/main.c` — 移動し、`parse_args` 成功後に `sim_run(&config)` を呼んで、その戻り値で終了する。
- `Makefile` — SRCS・`-Iinclude`・`test` ターゲット(3つのテストバイナリをビルドして実行)を更新する。
- `test/test_parse_args.c`, `test/README*.md` — include パスと実行方法を更新する。

## System Flows

### コーダーの1サイクル
```mermaid
sequenceDiagram
    participant C as Coder
    participant D1 as FirstDongle
    participant D2 as SecondDongle
    participant L as LogAndStop
    C->>D1: enqueue and wait turn
    D1-->>C: granted
    C->>L: has taken a dongle
    C->>D2: enqueue and wait turn
    D2-->>C: granted
    C->>L: has taken a dongle
    C->>L: is compiling and set last compile start
    C->>C: precise sleep compile
    C->>D1: release and set cooldown
    C->>D2: release and set cooldown
    C->>C: compiles done plus one
    C->>L: is debugging
    C->>C: precise sleep debug
    C->>L: is refactoring
    C->>C: precise sleep refactor
```
- いずれかの手順で `sim_is_stopped` が真、またはログ関数が false を返したら、保持中のドングルを解放してスレッドを終える。
- 1人の場合: `second == NULL`。1個目を取ってログを出し、停止を検出するまで `precise_sleep(sim, 1)` を繰り返す(要件 3.8)。

### ドングル待ち(`dongle_take`)
```mermaid
stateDiagram-v2
    [*] --> Enqueued: push request key seq id
    Enqueued --> Waiting: not my turn
    Waiting --> Enqueued: woken or timeout recheck
    Enqueued --> Taken: holder none and cooldown over and heap top is me
    Enqueued --> Aborted: stopped
    Taken --> [*]
    Aborted --> [*]
```
- 判定と待機はすべて `dongle.mtx` の中で行う。停止の確認は `sim_is_stopped`(`log_mtx` を取る。ロック順に沿う)で行う。
- 待機は `pthread_cond_timedwait` を使う。期限は、クールダウン中ならクールダウン明け時刻、そうでなければ現在 + 1ms。上限付きなので、通知を取りこぼしても止まらない。
- 取得時は `heap_pop` してから `holder = coder id` にし、broadcast する(次の先頭が再判定できるように)。

### モニター
```mermaid
flowchart TD
    Start --> Loop
    Loop --> LockLog[lock log mtx]
    LockLog --> Check{some coder now ge deadline}
    Check -- yes --> Burn[stop true and print burned out]
    Check -- no --> Done{all compiles done ge required}
    Done -- yes --> StopOk[stop true no message]
    Done -- no --> Unlock[unlock and sleep 1ms]
    Unlock --> Loop
    Burn --> Wake[unlock and broadcast all dongles]
    StopOk --> Wake
    Wake --> End
```

## Requirements Traceability

| Requirement | Summary | Components | Interfaces | Flows |
|---|---|---|---|---|
| 1.1–1.7 | 引数検証 | main, parse_args(既存) | `parse_args` | — |
| 2.1 | コーダー = スレッド | simulation, coder | `sim_run`, `coder_routine` | サイクル |
| 2.2–2.5 | compile/debug/refactor の順序と時間 | coder, time | `precise_sleep`, `log_state` | サイクル |
| 2.6 | 状態は排他 | coder | 単一スレッドで逐次実行 | サイクル |
| 2.7 | 達成後も継続 | coder | ループ条件は停止のみ | サイクル |
| 3.1, 3.2 | 配置・1人1個 | init | `assign_dongles` | — |
| 3.3 | 重複保持なし | dongle | `dongle_take` の `holder` | ドングル待ち |
| 3.4 | クールダウン | dongle | `available_at` | ドングル待ち |
| 3.5 | 取得ごとのログ | coder, log | `log_state(TAKEN)` | サイクル |
| 3.6, 3.7 | 奇数偶数逆順・デッドロックなし | init, dongle | `first`/`second` の割り当て | ドングル待ち |
| 3.8 | 1人ケース | init, coder | `second == NULL` | サイクル |
| 4.1–4.4 | fifo/edf・タイブレーク・決定的 | heap_order, dongle | `request_before` | ドングル待ち |
| 4.5 | EDF ライブネス | dongle, heap_order, init | 期限順 + 奇数偶数逆順 | ドングル待ち |
| 4.6 | 自前ヒープ | heap, heap_order | `heap_*` | — |
| 5.1–5.5 | burnout 検出 | monitor, log | `monitor_routine`, `sim_stop` | モニター |
| 6.1–6.5 | ログ形式・直列化・単調性・停止後なし | log | `log_state` | 全体 |
| 7.1 | 全員達成で停止 | monitor | `all_done` | モニター |
| 7.2–7.4 | join・解放・終了コード0 | simulation, cleanup | `sim_run`, `sim_destroy` | — |
| 7.5 | 生成失敗時 | init, simulation, cleanup | 戻り値 false/1 | — |
| 7.6 | 停止後すぐ終了 | time | `precise_sleep` の停止確認 | — |
| 8.1–8.8 | ビルド・Norm・制約 | Makefile, 全ファイル | — | — |
| 9.1–9.5 | README | README.md, README.ja.md | — | — |
| 9.6, 9.7 | テスト | test/* | `make test` | — |

## Components and Interfaces

| Component | Layer | Intent | Req Coverage | Key Dependencies | Contracts |
|---|---|---|---|---|---|
| types (`codexion.h`) | Types | 全型・定数・プロトタイプ | 全体 | — | State |
| time | Util | 時刻取得と停止を意識した sleep(log と相互依存の基盤単位) | 2.2–2.5, 5.2, 7.6 | log (P0) | Service |
| log | Core | ログ出力・停止フラグの直列化 | 5.4, 5.5, 6.1–6.5 | time (P0) | Service, State |
| heap / heap_order | Core | 自前の優先度付きキュー | 4.1–4.4, 4.6 | — | Service |
| dongle | Core | ドングルの取得・解放・クールダウン | 3.3–3.7, 4.5 | heap, log, time (P0) | Service, State |
| coder | Runtime | コーダーのライフサイクル | 2.x, 3.5, 3.8 | dongle, log, time (P0) | Service |
| monitor | Runtime | burnout・全員達成の検出と停止 | 5.x, 7.1 | log, time (P0) | Service |
| init / cleanup | Lifecycle | 確保・初期化・破棄 | 3.1, 3.2, 3.6, 7.3, 7.5 | heap (P0) | Service |
| simulation | Lifecycle | スレッド起動と join | 2.1, 7.2, 7.4, 7.5 | init, coder, monitor, cleanup (P0) | Service |

### Types (`include/codexion.h`)

```c
typedef enum e_state { ST_TAKEN, ST_COMPILING, ST_DEBUGGING,
	ST_REFACTORING, ST_BURNED_OUT }	t_state;

typedef struct s_request {
	long long	key;      /* fifo: 0 / edf: deadline (ms, sim 相対) */
	long long	seq;      /* そのドングルに並んだ通し番号 */
	int			coder_id; /* 1..n */
}	t_request;

typedef struct s_heap {
	t_request			*items;
	int					size;
	int					cap;
}	t_heap;

typedef struct s_dongle {
	pthread_mutex_t		mtx;
	pthread_cond_t		cond;
	int					holder;       /* 0 = 空き, それ以外 = コーダー番号 */
	long long			available_at; /* sim 相対 ms。解放時刻 + cooldown */
	long long			next_seq;
	t_heap				queue;        /* cap = 2 */
}	t_dongle;

typedef struct s_coder {
	int					id;
	pthread_t			thread;
	t_dongle			*first;
	t_dongle			*second;      /* number_of_coders == 1 なら NULL */
	pthread_mutex_t		state_mtx;
	long long			last_compile_start; /* sim 相対 ms, 初期 0 */
	int					compiles_done;
	struct s_sim		*sim;
}	t_coder;

typedef struct s_sim {
	t_config			cfg;
	long long			start_ms;     /* 絶対 ms (gettimeofday) */
	t_coder				*coders;
	t_dongle			*dongles;
	pthread_mutex_t		log_mtx;      /* 出力 + stop を保護 */
	bool				stop;
	pthread_t			monitor;
}	t_sim;
```
- 時刻は `start_ms` を基準にした相対ミリ秒(`long long`)で統一する。
- `stop` は `log_mtx` の中でのみ読み書きする。`last_compile_start`・`compiles_done` は `state_mtx` の中でのみ読み書きする。`holder`・`available_at`・`next_seq`・`queue` は `dongle.mtx` の中でのみ読み書きする。
- 部分破棄用に、`t_sim` に `int n_dongles_ready; int n_coders_ready;`(初期化に成功した個数)を持たせる。`sim_destroy` はこの個数ぶんだけ破棄する。
- ヘッダには、本書のコードブロックに載っている関数をすべて宣言する(`heap_sift_up` / `heap_sift_down` / `request_before` は heap.c から呼ぶため公開する)。「(static)」と書いた関数は宣言しない。

### time (`src/time.c`)
```c
long long	now_ms(void);                       /* gettimeofday の絶対 ms */
long long	sim_now(t_sim *sim);                 /* now_ms() - start_ms */
void		precise_sleep(t_sim *sim, long long ms); /* 500µs 刻み。停止で即 return */
void		ms_to_timespec(t_sim *sim, long long rel_ms, struct timespec *ts);
```
- `precise_sleep`: 目標 = `sim_now + ms`。`sim_is_stopped` が真になるか、目標に達するまで `usleep(500)` を繰り返す。
- `ms_to_timespec`: sim 相対 ms を `pthread_cond_timedwait` 用の絶対時刻に変換する。

### log (`src/log.c`)
```c
bool	log_state(t_coder *c, t_state st); /* 出力したら true。停止済みなら false */
bool	sim_is_stopped(t_sim *sim);
void	sim_stop(t_sim *sim);               /* log_mtx 内で stop = true(メッセージなし) */
void	log_line_locked(t_sim *sim, long long ts, int id, t_state st);
                                    /* log_mtx 保持前提。write 1回で1行 */
```
- `log_state`: `log_mtx` を lock → `stop` なら unlock して false。`ts = sim_now`。`st == ST_COMPILING` なら `state_mtx` の中で `last_compile_start = ts` にする。`log_line_locked(sim, ts, id, st)` で1行出力 → unlock して true。
- `log_line_locked`(`src/log_line.c`): 呼び出し側が `log_mtx` を保持している前提で、`"<ts> <id> <msg>\n"` をローカルバッファに組み立て、`write(1, buf, len)` を1回だけ呼ぶ。`printf` は使わない(パイプ出力時に全バッファリングされ、`fflush` はホワイトリスト外のため)。
- `ST_BURNED_OUT` はモニター専用。モニターは `log_mtx` を持ったまま判定し、`log_line_locked` で出力する。

### heap / heap_order (`src/heap.c`, `src/heap_order.c`)
```c
bool		heap_init(t_heap *h, int cap);      /* malloc。失敗で false */
void		heap_destroy(t_heap *h);
bool		heap_push(t_heap *h, t_request r);  /* 満杯なら false */
bool		heap_pop(t_heap *h, t_request *out); /* 空なら false */
t_request	*heap_peek(t_heap *h);               /* 空なら NULL */
bool		request_before(t_request *a, t_request *b); /* key→seq→coder_id の昇順 */
void		heap_sift_up(t_heap *h, int i);
void		heap_sift_down(t_heap *h, int i);
```
- 不変条件: 親は子より `request_before` で前、または等しい。標準ライブラリの優先度付きキューは使わない。

### dongle (`src/dongle.c`)
```c
bool	dongle_take(t_coder *c, t_dongle *d); /* 取得で true。停止で false(列は放置してよい) */
void	dongle_release(t_coder *c, t_dongle *d);
```
- `dongle_take`: lock → `r = {key, d->next_seq++, c->id}` を push(key は edf なら `last_compile_start + time_to_burnout`、fifo なら 0)→ 「`holder == 0` かつ `sim_now >= available_at` かつ `peek` が自分」になるまで timedwait → pop、`holder = id`、broadcast → unlock。停止を検出したら unlock して false。
- `dongle_release`: lock → `holder = 0`、`available_at = sim_now + dongle_cooldown` → broadcast → unlock。自分が保持者のときだけ解放する。
- 2つの dongle mutex を同時に持たない。

### coder (`src/coder.c`)
```c
void	*coder_routine(void *arg); /* arg = t_coder* */
```
- 停止までループする: 1個目を取る → TAKEN ログ → (`second` が NULL なら停止まで待って抜ける)→ 2個目を取る → TAKEN ログ → COMPILING ログ(`last_compile_start` 更新)→ sleep(compile) → 2個とも release → `compiles_done++`(`state_mtx`)→ DEBUGGING ログ → sleep → REFACTORING ログ → sleep。
- 途中で false(停止)になったら、保持中のドングルを release して return する。

### monitor (`src/monitor.c`)
```c
void	*monitor_routine(void *arg); /* arg = t_sim* */
```
- 約1ms ごとに巡回する: `log_mtx` を lock → 各コーダーの `state_mtx` を読み、`sim_now >= last_compile_start + time_to_burnout` なら `stop = true` にし、`log_line_locked(sim, ts, id, ST_BURNED_OUT)` で出力して unlock → 全ドングルを broadcast して return。
- burnout がいなければ全員の `compiles_done >= required` を確認し、真なら `stop = true` にして unlock → broadcast → return。
- 判定は最小番号のコーダーから順に行い、最初の1人だけ出力する(要件 5.5)。

### init / cleanup / simulation
```c
bool	sim_init(t_sim *sim, t_config *cfg);   /* 失敗時は自分で部分解放して false */
void	sim_destroy(t_sim *sim);
int		sim_run(t_config *cfg);                /* 0 = 正常停止, 1 = 資源確保・スレッド生成の失敗 */
```
- 割り当て: コーダー k(1..n)の `left = dongles[k-1]`、`right = dongles[k % n]`。奇数なら `first = left, second = right`、偶数なら `first = right, second = left`。n == 1 なら `second = NULL`。
- `sim_run`: init → `start_ms = now_ms()` → コーダースレッドを生成 → モニターを生成 → 全 join → destroy。生成に失敗したら `sim_stop` して broadcast し、生成済みのスレッドだけ join → destroy → 1。

## Error Handling
- 引数エラー: 既存どおり(usage は stderr、検証エラーは DEBUG 時のみ診断)→ 終了コード1。
- `malloc` / mutex / cond の初期化失敗: 初期化済みの分だけ破棄して `sim_run` が1を返す。ログは出さない。
- `pthread_create` の失敗: 停止させ、生成済みのスレッドを join → destroy → 1。
- 実行中のエラーは想定しない(lock/unlock の戻り値は無視してよい)。

## Testing Strategy
- **Unit (`test/test_heap.c`)**: (1) fifo の key = 0 で seq 順に取り出せる、(2) edf の key 昇順、(3) 同じ key なら seq → coder_id の順(4.3)、(4) ランダム順に push しても昇順に pop できる(容量 64)、(5) 満杯で push が false、空で pop が false。
- **Unit (`test/test_parse_args.c`)**: 既存22ケースが include 移動後も通る(1.7)。
- **Scenario (`test/test_scenarios.c`)**: `./codexion` を popen で実行し、全行を解析する。
  - 1人: `1 800 200 200 200 5 0 fifo` → `has taken a dongle` が1行、最終行が `burned out` で時刻は 800〜810(3.8, 5.2)。
  - burnout: `4 310 200 100 100 10 0 edf` など、確実に burnout するケース → `burned out` がちょうど1行で、最終行である(5.5, 6.5)。
  - 全員達成: `5 1000 200 200 200 7 0 edf`、`4 1000 200 200 200 7 0 fifo`(どちらも十分な余裕あり)→ `burned out` なし、各コーダーの `is compiling` が7回以上、終了コード0(7.1, 7.4)。境界に近い値(例: `5 800 200 200 200 7 0 edf`)は手動確認に回す。
  - 形式: すべての行が5形式のどれかに一致し、時刻が単調非減少(6.1, 6.4)。各 `is compiling` の直前に同じコーダーの `has taken` が2回ある(6.3)。
  - 不正引数: 出力なし、終了コード非0(1.6)。
- **Unit (`test/test_time_log.c`)**: 停止後に `log_state` が false を返して出力しない、`precise_sleep` が指定時間 ±2ms で戻る、停止すると1ms以内に戻る、COMPILING ログで `last_compile_start` が更新される。
- **Unit (`test/test_dongle.c`)**: テスト内で `t_sim` と1個のドングルを手で初期化し、2スレッドで交互に取得させる。重複保持がない、クールダウン中は取れないことを確認する。順序(fifo/edf)は、容量3以上の列に3つ以上のスレッドを待たせて確認する。
- **ビルド**: `make test` は `$(NAME)` に依存する。各テストバイナリは必要な `src/*.c`(`main.c` を除く)にリンクする。
- **品質確認(手動)**: `valgrind --leak-check=full`(8.6)、`-fsanitize=thread` ビルド(8.7)、norminette(8.8)。人数の多いケース(例: `200 800 200 200 200 3 0 edf`)でも burnout ログの精度を確認する(`precise_sleep` が `log_mtx` を頻繁に取るため)。結果は `docs/research/<実施日>_quality-check.md` に記録する。
