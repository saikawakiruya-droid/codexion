# Design Document

> **改訂(2026-10-22)**: 本書は、課題文だけから作り直した現在の本流実装(`feature/codexion_scratch`)を記述する。以前の設計(案A: ドングルごとの待ち行列に1本ずつ並び、奇数偶数逆順で1本ずつ取る)と、その失敗の経緯は `docs/research/2026-10-21_failure-analysis.md` と `research.md` を参照。

## Overview
**Purpose**: 42 課題「Codexion」の必須部分として、N 人のコーダーが N 個のドングルを円環で共有する並行処理シミュレーション `codexion` を、C と POSIX スレッドで提供する。
**Users**: 評価者(ピア・Deepthought)がログと README で正しさを確認し、作者が防御・Recode で設計を説明する。
**Impact**: 各ドングルが自前の二分ヒープで待ち要求を裁定し、コーダーは「両方の待ち行列の先頭 かつ 両方空き かつ 両方クールダウン明け」のときだけ2本を同時に取る(all-or-nothing)。保持と待機がないためデッドロックせず、edf では期限順と、開始時の要求投入順(奇数番号が先)によって飢餓を防ぐ。同点は到着順 → コーダー番号で決める。

### Goals
- 課題のログ形式・停止条件・10ms 以内の burnout 表示を満たす。
- デッドロックしない(Coffman 条件の「保持と待機」を構造的に排除)。
- edf で、実現可能なパラメータなら飢餓による burnout が起きない(`test/test_liveness.c` の行列で確認)。
- リーク・データ競合・不正終了がなく、42 Norm とホワイトリストを守る。

### Non-Goals
- ボーナス、GUI・可視化。
- fifo での期限保証(fifo は到着順を守るだけで、edf が burnout しない条件でも burnout しうる)。
- 出力先そのものが遅い環境(WSL2 の `/mnt/c` 上のファイル、表示の遅い端末など)での時間精度の保証(Known Limitations 参照)。

## Boundary Commitments

### This Spec Owns
- 引数の検証規則とエラー表示(`src/setup/parse.c`, `main.c`)。
- シミュレーションの全状態(`t_simulation`, `t_coder`, `t_dongle`, `t_heap`, `t_event`)と、そのロック規約。
- ログの形式・直列化・停止との整合。
- `Makefile`、`README.md` / `README.ja.md`、`test/` の独立テストスイート。

### Out of Boundary
- 42 標準ヘッダの挿入(ユーザーが拡張機能で行う)。
- 評価環境の出力先の性能。
- `docs/` の旧資料(`requirements_spec.md`, `implementation_plan.md`, `tickets.md`)の更新。

### Allowed Dependencies
- libc のホワイトリスト関数のみ(`pthread_*`, `gettimeofday`, `usleep`, `write`, `malloc`, `free`, `fprintf`, `strcmp`, `memset`)。
- `test/` は C のテストプログラムで、`fork`・`execv`・`tmpfile`・`poll` などホワイトリスト外の関数と、サニタイザ対応の `cc` を使ってよい(提出対象外。Norm も対象外)。

### Revalidation Triggers
- ロック順・裁定条件(`check_take`)・優先度や同点の決め方(到着番号)・初期要求の投入順を変えたとき → デッドロック/飢餓の論証と `test/test_liveness.c`・`test/check_log.c` の `check_order` を見直す。
- ログの出力単位や `simulation_mutex` の使い方を変えたとき → 要件 5.2・5.6・6.x と Known Limitations を見直す。
- 引数規則を変えたとき → README の Input rules と `test/test_args.c` を合わせる。

## Architecture

### Architecture Pattern & Boundary Map

```mermaid
graph TB
    Main[main thread<br/>parse, init, run, destroy] -->|create, open gate, join| Coders
    Main -->|create, join| Monitor
    subgraph Coders[coder threads x N]
        C1[coder i]
    end
    C1 -->|lock both, enqueue, check_take| D[dongle i and i+1<br/>mutex, held, available_at, heap]
    C1 -->|log_compile_start, log_state| Log[simulation_mutex<br/>stop, output, gate]
    C1 -->|event_wait| Ev[own event<br/>mutex, condition, flag]
    C1 -->|notify| EvN[neighbour events]
    Monitor[monitor thread] -->|read under state_mutex| St[coder state<br/>last_start]
    Monitor -->|log_burnout, simulation_set_stop| Log
    Monitor -->|notify_all| Ev
```

- **選んだ方式**: ドングルごとの待ち行列(二分ヒープ)+ 要求を両方の行列に同じ優先度で登録 + 両方の先頭なら2本同時に取得。裁定の主体は各ドングル(課題「arbitration policy used by dongles」)で、取得は all-or-nothing。
- **待機**: コーダーごとの独自イベント(mutex + 条件変数 + フラグ)。起こすのは、両隣の取得・解放、停止、クールダウン明けのタイムアウト。
- **直列化点**: `simulation_mutex` が `stop` フラグ・ログ出力・開始ゲートをまとめて守る。

### Lock Order(全体で固定)

```
dongle mutex(番号の小さい方) → dongle mutex(大きい方) → simulation_mutex → state_mutex
dongle mutex → sequence_mutex
event mutex は末端(保持中に他のロックを取らない)
```
- ドングル mutex は `pair_dongle_ids()` で昇順に並べてから `lock_dongles()` で取る。1人のコーダーが持つドングル mutex は自分の2本だけ。
- `simulation_mutex`・`state_mutex`・event mutex を持ったままドングル mutex を取る箇所はない。
- ドングル mutex を持ったまま条件変数で待つ箇所はない(`attempt()` が解錠してから `event_wait()`)。
- モニターは `state_mutex` を単独で取るか、`simulation_mutex → state_mutex` の順で取る。

### Technology Stack

| Layer | Choice / Version | Role in Feature | Notes |
|-------|------------------|-----------------|-------|
| CLI | `./codexion` 8引数 | 入力・ログ出力 | ログは `write(1, ...)`、エラーは `fprintf(stderr, ...)` |
| 実行時 | POSIX threads | コーダー N + モニター 1 + メイン | `pthread_mutex_t`, `pthread_cond_t`(`timedwait` を含む) |
| 計時 | `gettimeofday` | µs 単位の内部時刻 | 出力時にミリ秒へ切り捨て |
| ビルド | `cc -Wall -Wextra -Werror -pthread`、`Makefile` | `obj/` に分割コンパイル | ヘッダと Makefile も依存に含める |
| テスト | C(`fork`/`execv`/`tmpfile`)、ASan/UBSan/TSan | `test/` | プロジェクトの Makefile とは独立 |

## File Structure Plan

### Directory Structure
```
main.c                  # 引数検証 → 初期化 → 実行 → 破棄、エラー1行の出力(codexion.h だけを読み込む)
include/
├── codexion.h          # main.c が呼ぶ関数の宣言(parse_arguments, simulation_initialize/run/destroy)と codexion_types.h の読み込み
├── codexion_types.h    # 型の定義(t_scheduler enum、t_priority_function、t_request, t_heap, t_dongle, t_event, t_params, t_coder, t_simulation)
└── internal.h          # src/ の .c が読み込むヘッダ。標準ヘッダ・定数・それ以外の全プロトタイプ(codexion.h も読み込む)
src/
├── setup/
│   ├── parse.c         # 引数の検証(先頭 + 可・数字のみ、int 範囲、coders>=1、fifo|edf)
│   └── init.c          # 確保と mutex/cond の初期化(all-or-nothing)、simulation_destroy
├── thread/
│   ├── run.c           # スレッド生成、開始ゲート、初期要求の投入、join、stop フラグ
│   ├── event.c         # 独自イベント(notify/wait)、停止で中断する sleep
│   ├── coder.c         # コーダースレッド本体、1人ケース
│   └── monitor.c       # モニタースレッド(burnout の判定、停止後に全員を起こす)
├── dongle/
│   ├── heap.c          # 二分ヒープの比較・sift_up/down・先頭
│   ├── heap_operations.c # push、任意要素の削除
│   ├── priority.c      # スケジューラごとの優先度関数(fifo: 到着番号、edf: 期限)と、enum で引く priority_function
│   ├── dongle.c        # ドングル mutex の昇順ロック/解錠、両隣の通知
│   ├── request.c       # 要求の優先度、両方の行列への登録・削除、解放(クールダウン)
│   └── acquire.c       # 取得判定(check_take)と待機ループ(coder_acquire)
└── util/
    ├── time.c          # now_microseconds(), µs → timespec
    ├── log.c           # simulation_mutex 下の1回の write()(write_lines)、log_compile_start / log_state / log_burnout
    └── log_format.c       # 1行の整形(log_format_line、最大 LOG_LINE_MAX バイト)。出力はしない
Makefile                # NAME/all/clean/fclean/re、obj/ にサブフォルダごとに分割コンパイル
README.md, README.ja.md
test/               # 独立テストスイート(Testing Strategy 参照)
```

## System Flows

### 開始(`simulation_run` / `open_gate`)
```mermaid
sequenceDiagram
    participant M as main
    participant Mon as monitor
    participant C as coders
    M->>Mon: pthread_create (wait_gate で待機)
    M->>C: pthread_create x N (wait_gate で待機)
    M->>M: start = now_microseconds(), 全員の last_start = start
    M->>M: 初期要求を奇数番号から登録 (1,3,5,...,2,4,...) = 到着順
    M->>M: required == 0 なら stop = 1
    M->>C: started = 1, broadcast(gate)
    M->>Mon: (同上)
    M->>M: join(monitor), join(coders)
```
- スレッド生成に失敗した場合も `simulation_set_stop` してからゲートを開け、生成済みのスレッドだけ join する。
- 初期要求をメインスレッドがゲートを開ける前に「奇数番号が先、次に番号順」で入れるため、時刻0の到着順はこの順になり、最初の裁定はスレッドの起動順に左右されない。

### コーダーの1サイクル(`coder_routine`)
```mermaid
stateDiagram-v2
    [*] --> Gate
    Gate --> Lone: n == 1
    Gate --> Acquire: n >= 2
    Acquire --> Compile: 2本取得 (log_compile_start: taken x2 + compiling)
    Acquire --> [*]: 停止 (要求を取り下げ)
    Compile --> Debug: time_to_compile 後 is debugging + compiles++(全員そろえば stop)→ 2本返却
    Debug --> Refactor: time_to_debug 後 is refactoring
    Refactor --> Acquire: time_to_refactor 後 要求登録
    Lone --> [*]: 1本取得 (has taken a dongle) → 停止まで待つ → 返却
```
- 時間待ち(`sleep_until`)は自分のイベントの時間付き待ちで、停止の通知で即座に戻る。停止後のログは `stop` を見て出力されない。

### ドングル取得(`coder_acquire`)
```mermaid
flowchart TD
    A[coder_enqueue: 両ドングルをロックし同じ要求を両ヒープへ push] --> B[attempt: 両ドングルをロック]
    B --> S{stop?}
    S -- yes --> W0[両ヒープから取り下げ → 0]
    S -- no --> K{check_take}
    K -- どちらか held / どちらかで先頭でない --> X[wake = -1]
    K -- 両方先頭・空き、クールダウン中 --> Y[wake = 遅い方の available_at]
    K -- 両方先頭・空き・明け --> T[両ヒープから削除し held = 1 x2 → 1]
    X --> U[解錠 → event_wait まで待つ] --> B
    Y --> U
    T --> N[解錠 → 両隣に通知]
```

### モニター(`monitor_routine`)
- ゲート通過後、停止するまで 0.5ms(`MONITOR_PERIOD_MICROSECONDS`)ごとに全コーダーを番号順に確認する。
- 各コーダーの `last_start` を `state_mutex` の下で読み、`now - last_start > time_to_burnout` なら `log_burnout()` を呼ぶ。`log_burnout()` は `simulation_mutex → state_mutex` の下で期限を読み直し、まだ超過していれば `stop = 1` と `burned out` 出力を同じ臨界区間で行う。
- 全員の達成はモニターではなくコーダー自身が判定する(`log_debugging`: `is debugging` の出力と同じ `simulation_mutex` 区間で `compiles++`、ちょうど必要回数に達したら `finished_count++`、全員そろったら `stop = 1`。ドングルを返す前なので、最終行はその `is debugging`)。モニターは stop を見たら全員を起こす。
- ループを抜けたら全コーダーのイベントに通知する。

## Requirements Traceability

| Requirement | Summary | Components | Interfaces | Flows |
|-------------|---------|------------|------------|-------|
| 1.1 | 個数違いは usage の1行エラー・終了コード1 | parse, main | `parse_arguments`(-1), `fail` | — |
| 1.2 | 数字以外・空・int 超過を拒否し `Error: invalid argument: <値>` | parse, main | `parse_unsigned_int`, `bad_value` | — |
| 1.3 | coders = 0 を拒否 | parse, main | `parse_arguments`, `bad_value` | — |
| 1.4 | scheduler 完全一致 | parse | `parse_scheduler` | — |
| 1.5 | coders 以外の 0 を受理 | parse | `parse_unsigned_int` | — |
| 1.6 | 先頭0を受理 | parse | `parse_unsigned_int` | — |
| 1.7 | 不正時は stdout なし・stderr 1行 | main | `fail`, `bad_value` | — |
| 1.8 | 先頭の `+` 1つを受理 | parse | `parse_unsigned_int` | — |
| 2.1 | 1コーダー = 1スレッド | run, coder | `simulation_run`, `coder_routine` | 開始 |
| 2.2 | 全員同時開始、last_start 初期値 | run | `open_gate`, `wait_gate` | 開始 |
| 2.3 | 2本保持でコンパイル | coder, log | `compile_debug_refactor`, `log_compile_start` | サイクル |
| 2.4 | is debugging → 返却 → debug | coder, request | `coder_release` | サイクル |
| 2.5 | debug → refactor | coder | `sleep_until` | サイクル |
| 2.6 | refactor 後すぐ要求 | coder, request | `coder_acquire`, `coder_enqueue` | サイクル |
| 2.7 | 同時に2動作しない | coder | 逐次ループ | サイクル |
| 2.8 | 規定回数後も継続 | coder | `coder_routine` | サイクル |
| 3.1 | N 本を円環配置 | init | `fill_one`(left = i, right = i+1 mod n) | — |
| 3.2 | 1人なら1本 | init, coder | `lone_coder` | サイクル |
| 3.3 | ドングル mutex で重複保持なし | dongle, acquire | `lock_dongles`, `check_take` | 取得 |
| 3.4 | 2本同時取得、片方保持で待たない | acquire | `attempt`, `take_dongles` | 取得 |
| 3.5 | 両方の行列に同じ優先度で登録 | request | `coder_enqueue` | 取得 |
| 3.6 | クールダウン | request, acquire | `coder_release`(`available_at`)、`check_take` | 取得 |
| 3.7 | デッドロックなし | acquire, dongle | ロック順、all-or-nothing | 取得 |
| 3.8 | 1人ケース | coder | `lone_coder` | サイクル |
| 4.1 | 先頭の要求にだけ与える | acquire, heap | `check_take`, `heap_top_id` | 取得 |
| 4.2 | fifo = 全体の到着番号 | request | `next_sequence`(`sequence_mutex`), `coder_enqueue` | 取得 |
| 4.3 | edf = 期限 | request | `coder_enqueue` | 取得 |
| 4.4 | 同点は到着順 → コーダー番号 | request, heap | `t_request.sequence`, `request_before` | — |
| 4.5 | 初期要求を奇数番号から投入 | run | `open_gate` | 開始 |
| 4.6 | 決定的な全順序 | heap | `request_before` | — |
| 4.7 | edf で飢餓なし | acquire, request, run | 飢餓論証 | 取得・開始 |
| 4.8 | 自前ヒープ | heap, heap_operations | `heap_push`, `heap_remove`, `heap_sift_*` | — |
| 5.1 | burnout 判定 | monitor, log | `check_coder`, `log_burnout` | モニター |
| 5.2 | 10ms 以内 | monitor | 0.5ms 周期 | モニター |
| 5.3 | 独立したモニター | monitor | `monitor_routine` | モニター |
| 5.4 | burnout で停止 | log | `log_burnout`(`stop = 1`) | モニター |
| 5.5 | burned out は1行 | log | `stop` を同じ臨界区間で確認 | モニター |
| 5.6 | 直前のコンパイル開始と競合しない | log | `log_burnout` の再確認、`log_compile_start` | モニター |
| 5.7 | burnout = 0 | monitor | `check_coder` | モニター |
| 6.1 | 5形式 | log, log_format | `log_format_line` | — |
| 6.2 | 1回の write、mutex で直列化 | log | `write_lines`, `simulation_mutex` | — |
| 6.3 | taken x2 + compiling を1回で | log | `log_compile_start` | サイクル |
| 6.4 | 時刻の単調性 | log | 時刻を `simulation_mutex` 内で取得 | — |
| 6.5 | 停止後ログなし | log | `stop` 確認 | — |
| 6.6 | バッファなし出力 | log | `write(2)` | — |
| 6.7 | 隣の取得は is debugging の後 | coder | ログ → `coder_release` の順 | サイクル |
| 7.1 | 全員達成で停止 | coder, log | `log_debugging`(`finished_count`) | — |
| 7.2 | required = 0 | run | `open_gate`(開始前に `stop = 1`) | 開始 |
| 7.3 | 全員に通知して join | monitor, event, run | `notify_all`, `sleep_until`, `pthread_join` | — |
| 7.4 | 全資源の解放 | init | `simulation_destroy` | — |
| 7.5 | 実行後は終了コード0 | main | `main` | — |
| 7.6 | 失敗時の後始末と終了コード1 | init, run, main | `simulation_initialize`, `initialize_one`, `simulation_run` | 開始 |
| 8.1 | 警告なしビルド | Makefile | `CFLAGS` | — |
| 8.2 | Makefile ルール・再リンクなし | Makefile | `obj/` 依存 | — |
| 8.3 | グローバル変数なし | 全体 | 状態は `t_simulation` に集約 | — |
| 8.4 | ホワイトリスト | 全体 | — | — |
| 8.5 | 異常終了なし | 全体 | — | — |
| 8.6 | リークなし | init | `simulation_destroy` | — |
| 8.7 | データ競合なし | 全体 | ロック規約(Data Models) | — |
| 8.8 | norminette | 全体 | 1ファイル5関数以内など | — |
| 9.1 | README 1行目 | README | — | — |
| 9.2 | README セクション | README | — | — |
| 9.3 | Blocking cases / 同期機構 | README | — | — |
| 9.4 | 入力ルールと出力先の注意 | README | — | — |
| 9.5 | README.ja.md | README.ja | — | — |
| 9.6 | 独立テストスイート | test/ | Testing Strategy | — |
| 9.7 | test/README | test/ | — | — |

## Components and Interfaces

| Component | Intent | Req Coverage | Key Dependencies |
|-----------|--------|--------------|------------------|
| parse / main | 引数検証、エラー1行、終了コード | 1.x, 7.5, 7.6 | init, run |
| init | 確保・初期化・破棄 | 3.1, 3.2, 7.4, 7.6, 8.6 | — |
| run | 生成、ゲート、初期要求、join、stop | 2.1, 2.2, 4.5, 7.2, 7.3 | request, monitor, coder |
| time / event | 時刻、独自イベント、中断可能な sleep | 2.3〜2.5, 7.3 | — |
| log / log_format | 直列化出力、停止との整合 | 5.4〜5.6, 6.x | — |
| heap / heap_operations | 二分ヒープ | 4.1, 4.6, 4.8 | — |
| dongle / request / acquire | ロック、登録、裁定、取得、解放 | 3.3〜3.7, 4.1〜4.3, 4.7 | heap, event, log |
| coder | ライフサイクル、1人ケース | 2.x, 3.8, 6.7 | acquire, log, event |
| monitor | burnout、停止通知 | 5.x, 7.1, 7.3 | log, event |

### parse / main
```c
int	parse_arguments(int argc, char **argv, t_params *p);
/* 0 = OK, -1 = 個数違い, k (1..8) = 最初の不正な値の argv 添字 */
```
- `argc == 9`、7個の数値は `parse_unsigned_int`(先頭に `+` を1つだけ許し、その後は空でない数字だけの列、`INT_MAX` 以下。`+` だけ・`+-5`・`++5` は不正)、`n >= 1`(1個目の直後に確認)、scheduler は `strcmp` で `fifo`/`edf`。引数の順で最初の不正な値の添字を返す。
- `main` は失敗時に `fprintf(stderr, ...)` を1回だけ呼び、1 を返す。個数違いは `Error: invalid arguments (usage: ...)`、不正な値は `bad_value` が `Error: invalid argument: <値>`(空文字は `""`)を出す。その他は `Error: initialisation failed`、`Error: thread creation failed`。

### init
```c
int		simulation_initialize(t_simulation *simulation);     /* 0 = OK。失敗時は自分で部分解放して 1 */
void	simulation_destroy(t_simulation *simulation);  /* initialized_count 個ぶんの mutex/cond と全体の mutex/cond を破棄し、配列を free */
```
- 配列: `dongles[n]`, `coders[n]`, `request_pool[2n]`(各ドングルのヒープは `request_pool + 2i`、容量2)。1本のドングルを使うのは隣接2人だけで、各コーダーの要求は常に1件以下なので容量2で足りる。
- コーダー i(0始まり): `left = i`, `right = (i + 1) % n`。
- `initialize_one` はドングル i とコーダー i の4つの同期資源を all-or-nothing で初期化し、`initialized_count` を進める。

### run
```c
int		simulation_run(t_simulation *simulation);      /* 0 = OK, 1 = スレッド生成失敗 */
void	wait_gate(t_simulation *simulation);
int		simulation_stopped(t_simulation *simulation);
void	simulation_set_stop(t_simulation *simulation);
```
- `open_gate`: `start = now_microseconds()`、全員の `last_start = start`(`state_mutex` 下)、n >= 2 なら index 0,2,4,…,1,3,…(1始まりの奇数番号が先、次に番号順)に `coder_enqueue`(この順に到着番号が振られる)、`number_of_compiles_required == 0` なら `stop = 1`、`started = 1` で `gate` を broadcast。

### time / event
```c
long long	now_microseconds(void);
void		event_notify(t_event *event);                 /* flag = 1 + signal */
void		event_wait(t_event *event, long long until);  /* flag が立つか until(-1 = 無期限)まで。flag を消費 */
void		sleep_until(t_coder *coder, long long until);  /* 停止で早期に戻る */
void		wait_stop(t_coder *coder);
```
- フラグを消費する方式なので、判定から待機までの間に送られた通知は失われない。偽の起床は再判定になるだけ。

### log
```c
void		log_state(t_coder *coder, const char *message);   /* stop でなければ1行 */
long long	log_compile_start(t_coder *coder);                     /* taken x2 + compiling を1回の write、last_start を記録 */
int			log_burnout(t_coder *coder);                  /* 期限を再確認し、stop = 1 と burned out を同じ臨界区間で */
```
- すべて `simulation_mutex` を持ち、その中で `now_microseconds()` を読み、`stop` を確認してから、`write_lines()`(static)がローカルバッファ(`LOG_LINE_MAX * 3`)に `log_format_line()`(`src/util/log_format.c`)で行を組み立て、`write(1, ...)` 1回で出す。臨界区間1回につきシステムコール1回なので、出力先が遅くても `simulation_mutex` を持つ時間が短く済む。
- `log_compile_start` は同じ臨界区間で `state_mutex` を取り `last_start = now` を書く。コンパイル開始時刻 = `is compiling` の時刻 = edf の次の期限の基準。

### heap / heap_operations
```c
int		heap_push(t_heap *heap, t_request request);    /* 満杯なら 1 */
void	heap_remove(t_heap *heap, int id);   /* 任意位置の要求を削除し、上下に修復 */
int		heap_top_id(t_heap *heap);           /* 空なら -1 */
```
- 比較 `request_before`: `key` 昇順、同じなら `sequence`(到着番号)昇順、それも同じなら `id` 昇順。`sequence` は要求ごとに一意なので全順序。

### dongle / request / acquire
```c
void	lock_dongles(t_simulation *simulation, int *dongle_ids, int count);   /* dongle_ids は昇順 */
void	notify_neighbours(t_coder *coder);
void	coder_enqueue(t_coder *coder);   /* queued なら何もしない(初期要求) */
void	coder_dequeue(t_coder *coder);   /* 両ドングルのロック下で呼ぶ */
int		coder_acquire(t_coder *coder);   /* 1 = 2本保持, 0 = 停止 */
void	coder_release(t_coder *coder);   /* held = 0, available_at = now + dongle_cooldown、両隣に通知 */
```
- 到着番号 `next_sequence`: 全要求が `sequence_mutex` 下で `sequence++` を取る(fifo・edf 共通)。両ドングルのロック下で取るので、番号の順 = 要求がドングルに届いた順。\n- 優先度(`coder_enqueue`): edf は `last_start + time_to_burnout * 1000`(µs)、fifo は到着番号そのもの。
- `check_take`(両ドングルのロック下): どちらか `held` → -1、どちらかで先頭でない → -1、両方の `available_at` の遅い方が未来 → その時刻、それ以外 → 0(取得)。
- 取得・解放のあと、ドングルのロックの外で両隣に通知する。あるコーダーの判定を変えうるのは自分の2本の状態と行列の先頭だけで、それを変えるのは両隣の取得・解放だけ。

### coder
- `coder_routine`: `wait_gate` → n == 1 なら `lone_coder` → それ以外は `while (coder_acquire(coder)) compile_debug_refactor(coder);`。
- `compile_debug_refactor`: `log_compile_start` → `sleep_until(start + time_to_compile)` → `log_debugging`(is debugging + 回数、全員そろえば stop)→ `coder_release` → `sleep_until(+time_to_debug)` → `log_state("is refactoring")` → `sleep_until(+time_to_refactor)`。
- `lone_coder`: ドングル0を `held = 1` にして `has taken a dongle` を出し、`wait_stop` で停止まで待ち、`held = 0` に戻す。

### monitor
- 上記 System Flows のとおり。burnout の判定は `>`(厳密に超過)。

## Data Models

### Types (`include/codexion_types.h`)

| 型 | フィールド | 保護 |
|----|-----------|------|
| `t_request` | `key`(期限 µs または到着番号)、`sequence`(到着番号。同点の決め手)、`id`(コーダー index) | 所属ヒープのドングル mutex |
| `t_heap` | `data`, `size`, `capacity`(= 2) | 所属ドングルの mutex |
| `t_dongle` | `mutex`, `held`, `available_at`(µs)、`queue` | `mutex` |
| `t_event` | `mutex`, `condition`, `flag` | `mutex` |
| (定数・enum) | `t_scheduler`(`SCHEDULER_FIFO`/`SCHEDULER_EDF`/`SCHEDULER_COUNT`)、`MONITOR_PERIOD_MICROSECONDS`(500)、`LOG_LINE_MAX`(96、1行のバッファ長) | — |
| `t_params` | 8引数(`scheduler` は `t_scheduler`) | 初期化後は読み取りのみ |
| `t_coder` | `index`, `left`, `right` | 初期化後は不変 |
| | `queued` | 自分の両ドングルの mutex(登録・削除は両方のロック下) |
| | `last_start` | 書き込みは `simulation_mutex` + `state_mutex` 下(本人の `log_compile_start`、開始前の `open_gate`)。モニターは `state_mutex` 下で読む。本人は edf の優先度計算で無ロックで読む(書くのは本人だけなので競合しない) |
| | `compiles` | `simulation_mutex`(本人の `log_debugging` だけが読み書き) |
| | `event`, `thread`, `simulation` | — |
| `t_simulation` | `stop`, `started`, `finished_count` | `simulation_mutex` |
| | `priority`(t_priority_function) | 初期化時に `priority_function(params.scheduler)` で設定し、以後は読み取りのみ |
| | `start` | ゲートを開く前に書き、以後は読み取りのみ(ゲートで順序づけ) |
| | `sequence` | `sequence_mutex` |
| | `gate` | `simulation_mutex` と組の条件変数 |
| | `dongles`, `coders`, `request_pool`, `monitor`, `initialized_count` | メインスレッドのみ(生成前・join 後) |

## Correctness Arguments

### デッドロックしない(要件 3.7)
- Coffman の4条件のうち、相互排除(ドングルは排他)と横取りなし(取り上げない)は課題上崩せない。
- **保持と待機がない**: 2本は1つの臨界区間で両方取るか、何も取らない。待っているコーダーはドングルを1本も持たない。したがってドングルについての待ちの循環は生じない。
- **mutex の循環待機がない**: ドングル mutex は常に番号の昇順で、自分の2本だけ。それ以外は上記 Lock Order の固定順。mutex を持ったまま条件変数で待たない。
- **進行**: 優先度(期限または到着番号)・到着番号・コーダー番号による全順序で、待っている全コーダーのうち最優先の1人は、自分の両方の行列で先頭である(両方の行列に同じ要求が入っており、行列には待っている人の要求だけがある)。その人が待つのはドングルが物理的に空くこと(使用中のコーダーのコンパイル終了 + クールダウン)だけなので、必ず誰かが進む。fifo でも同じ。

### edf で飢餓が起きない(要件 4.7)
- 待っている間、コーダーの期限は変わらない。一方、隣がコンパイルすると隣の次の期限は「今 + time_to_burnout」になり、待っている人の期限(過去のコンパイル開始 + time_to_burnout)より必ず後ろになる。したがって待っている人は、両隣のコンパイルが有限回進むうちに近傍で最優先になり、以後は誰にも追い越されず、2本が空いてクールダウンが明けた時点で取得する。
- **戻ってきた隣による追い越しがない**: 要求は要求した瞬間に両方の行列へ入る。急ぐ隣が「もう一方のドングル」を待っている間に、リファクタリングから戻った急がないコーダーは共有ドングルの行列で先頭にならないので、自分の2本が空いていても取らずに待つ。共有ドングルは急ぐ隣のために空けておかれる(案A の失敗原因の除去。`docs/research/2026-10-21_failure-analysis.md` §1)。
- **開始時の並び**: 開始時は全員の期限が同じなので、同点は到着順で決まる。初期要求をスレッド起動前に「奇数番号が先、次に番号順」で入れるため到着順がその順になり、最初の波で奇数番号の全員(互いに隣り合わない)が同時にコンパイルでき、2波(奇数人数なら3波)の交代に入る。期限は直前のコンパイル順を引き継ぐので、良い並びがそのまま定常状態になる。素の番号順や、スレッドの生成・起動順に任せた到着順で同点を決めると直列化した並びに入り、実現可能な条件でも burnout する(分析記録 §2・§3、アブレーション b・d)。「到着順 + 開始時の一括投入」(アブレーション c)では効果が保たれることを確認済み(§3.1)。
- これは論証であり形式証明ではない。`test/test_liveness.c` の実現可能ケース(奇数・偶数、休憩 = コンパイル、小さい余裕、クールダウン、200人)の反復で確認する。

### その他の競合
- **burnout とコンパイル開始**: `last_start` の更新は `is compiling` を出す `simulation_mutex` 区間の中、burnout の再確認と出力も `simulation_mutex` 区間の中。どちらかが先に完了し、「コンパイル開始の後に同じ期限で burned out」は出ない(要件 5.6)。
- **停止後のログ**: すべてのログは `simulation_mutex` 下で `stop` を確認する。`burned out` は `stop = 1` と同じ区間で出るので最終行になる(要件 5.5, 6.5)。
- **解放とクールダウンの観測**: 隣はドングルの状態をそのドングルの mutex 下でしか読まないので、「保持中」か「解放済み + available_at」のどちらかを完全な形で見る。

## Error Handling
- 引数エラー: 標準エラーに1行(個数違いは usage、不正な値は `Error: invalid argument: <値>`)、標準出力なし、終了コード1(要件 1.x)。
- `malloc`・mutex/cond の初期化失敗: `simulation_initialize` が初期化済みの分だけ破棄・解放し、`main` が `Error: initialisation failed` を出して1。
- `pthread_create` の失敗: モニターの生成失敗はそのまま1。コーダーの生成失敗は `simulation_set_stop` → ゲートを開ける → 生成済みのスレッドを join → `simulation_destroy` → `Error: thread creation failed` → 1。
- 実行中の lock/unlock・`write` の戻り値は扱わない(`write` の失敗は無視する)。

## Testing Strategy
`test/` はプロジェクトの Makefile から独立した C のテストプログラム群で、`../codexion`(`make -C ..` でビルド)と、サニタイザ用にソースを使う。生成物は `test/build/`。出力は `tmpfile()`(`/tmp`)に取り、実行中にパイプで読まない。
- **`make -C test`**: テストプログラムをビルドし、`test_args` → `test_behaviour` → `test_liveness`(`RUNS` 回、既定3)を実行。
- **`harness.c`**: タイムアウト付きの実行(`fork`/`execv`/`alarm`)と stdout・stderr・終了コードの取得。
- **`check_log.c`** の `check_log()`(1回分のログの汎用検証): 行形式、コーダー番号、時刻の単調性、コーダーごとの状態遷移(take, take, compile, debug, refactor)、compile 前にちょうど2本、隣同士が同時に compile しない、クールダウン、compile 時間、期限後の compile なし、`burned out` の後に何もない、burnout が期限〜期限 + 10ms に報告される、終了条件(`done`/`burnout`)。丸め誤差 1ms を許容。`check_order()`: 3人以下でのスケジューラ順。
- **`test_args.c`**: 個数違いは usage の1行。不正な値(負数、小数、空、空白、`+` だけ、`+-5`、`++5`、16進、int 超過、0人、scheduler の大文字・余分な文字)を各位置で試し、stderr がちょうど `Error: invalid argument: <値>`(最初の不正な値、空は `""`)・stdout なし・終了コード1。境界値(0、`INT_MAX`、先頭0、先頭 `+`)は受理。`required = 0` は出力なし。
- **`test_behaviour.c`**: 1人ケース(1行目 `0 1 has taken a dongle`、800〜810ms で burnout、計2行)、パイプ越しで1行目が1秒以内に届く、開始順(edf 3人で `1 3 2`、fifo 4人で最初が 1 と 3)、3人以下でのスケジューラ順(`check_order()`)、burnout が唯一かつ最終行、全員達成。
- **`test_liveness.c`**: 実現可能な edf 14ケース + fifo 2ケースは `done`、実現不可能3ケースと1人2ケースは `burnout`。シナリオごとの失敗数と最初の失敗理由を表示。引数でシナリオ1つだけを指定して反復もできる。
- **`make -C test sanitize`**(`test_sanitize.c`): ASan/LSan/UBSan ビルド(完了、burnout、1人、クールダウン、200人、`required = 0`、不正引数)と TSan ビルド(200人を含む)。報告が1件でもあれば失敗。
- **手動の品質確認**: norminette(要件 8.8)、`nm -u` によるホワイトリスト確認(8.4)、valgrind があれば `--leak-check=full`(8.6)。
- ログは `/tmp` などローカルのファイルシステムかパイプに出す(Known Limitations)。

## Known Limitations
- **出力先が遅い環境**: ログの `write()` は `simulation_mutex` を持ったまま行い、同じ `simulation_mutex` を停止確認・ゲート・取得ログ・モニターの burnout 出力が使う。出力先への1回の書き込みが遅いと(WSL2 の `/mnt/c` 上のファイルで1行約 0.43ms、ext4 では約 2µs)、ロック待ちが全スレッドに波及する。`200 800 200 200 200 3 0 edf` をそこに書くと burnout し(提出用ビルドで 6/30)、burnout 表示が締切から 11〜44ms 遅れた例もあった。端末(pty)・パイプ・ext4 のファイル・`/dev/null` では 0/30。表示自体が遅い実端末(VS Code の端末、ssh 越しなど)は未検証(`docs/research/2026-10-21_failure-analysis.md` §3.2)。
- **緩和(実装済み)**: 取得2行 + `is compiling` を1回の `write()` にまとめ、コンパイル1回あたりの書き込みを3回から1回に減らした(2026-10-22)。README に出力先の注意を記載した。
- **未実施の緩和案**: 停止フラグ用の mutex をログ用から分ける、ゲートを別の mutex にする。裁定方式を変える必要はない。
