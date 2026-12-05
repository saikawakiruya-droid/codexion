# Codexion コード読解ガイド

作成: 2026-11-01(ブランチ `feature/codexion_scratch`、コミット 2919a0e 時点のコード)

このファイルは、実装を**読んで理解する**ための案内。仕様そのものは `docs/translation_ja.md`、
決定の経緯は `docs/decisions.md`、既知の不具合は `docs/bugs.md` を参照。

---

## 1. 読む順番(おすすめ)

| 順 | ファイル | 何がわかるか |
|---|---|---|
| 1 | [include/codexion_types.h](../include/codexion_types.h) | 登場する構造体すべて。まずここで「誰が何を持っているか」を掴む |
| 2 | [main.c](../main.c) | 全体の流れ(解析 → 初期化 → 実行 → 片付け)。36行しかない |
| 3 | [src/thread/run.c](../src/thread/run.c) | スレッドの作り方と一斉スタート(gate) |
| 4 | [src/thread/coder.c](../src/thread/coder.c) | コーダー1人の一生(取る → コンパイル → 放す → デバッグ → リファクタ) |
| 5 | [src/dongle/acquire.c](../src/dongle/acquire.c) | ドングルを取る判定。**一番の山場** |
| 6 | [src/dongle/request.c](../src/dongle/request.c)、[heap.c](../src/dongle/heap.c)、[heap_operations.c](../src/dongle/heap_operations.c)、[priority.c](../src/dongle/priority.c) | 待ち行列(自作ヒープ)と FIFO/EDF |
| 7 | [src/thread/event.c](../src/thread/event.c) | 「起こす/待つ」の部品。sleep の代わり |
| 8 | [src/util/log.c](../src/util/log.c) | ログ出力と、停止判定(stop)がログと同じ mutex で行われる理由 |
| 9 | [src/thread/monitor.c](../src/thread/monitor.c) | burnout の見回り |
| 10 | [src/setup/parse.c](../src/setup/parse.c)、[init.c](../src/setup/init.c)、[src/util/time.c](../src/util/time.c)、[log_format.c](../src/util/log_format.c) | 周辺(引数、初期化と片付け、時刻、文字列の組み立て) |

ヘッダーの役割分担:
- [include/codexion.h](../include/codexion.h): `main.c` が使うものだけ(エラーメッセージの define と入口の4関数)
- [include/internal.h](../include/internal.h): `src/` の中だけで使う関数と定数
- [include/codexion_types.h](../include/codexion_types.h): 型だけ

---

## 2. 全体像

```
main
 ├─ parse_arguments         引数8個を t_params に
 ├─ simulation_initialize   配列の malloc、mutex/cond の init
 ├─ simulation_run
 │    ├─ pthread_create(monitor)            ─┐ どちらもまず wait_gate で
 │    ├─ pthread_create(coder × N)          ─┘ 開始の合図を待つ
 │    ├─ open_gate   開始時刻を決め、全員の要求を行列に入れ、broadcast
 │    └─ pthread_join(全部)
 └─ simulation_destroy      destroy と free
```

スレッドは **N+1 本**(コーダー N、モニター 1)。main スレッドは作って合図して join するだけ。

### コーダーのループ([coder.c:40-51](../src/thread/coder.c#L40-L51))

```
wait_gate
while (coder_acquire)          ← 2本取れたら 1、止まったら 0
    log_compile_start                   "has taken a dongle" ×2 + "is compiling"、last_start を記録
    sleep_until(compile)
    log_debugging              "is debugging"、compiles++、全員達成なら stop
    coder_release              2本を机に戻す(クールダウン開始)、両隣を起こす
    sleep_until(debug)
    log_state("is refactoring")
    sleep_until(refactor)
```

ポイント: `log_debugging` は `coder_release` の**前**。最後の1回で stop を立ててからドングルを返すので、
隣が余分なコンパイルを始めない(decisions.md 2026-11-01 の4件目)。

---

## 3. データ構造([codexion_types.h](../include/codexion_types.h))

```
t_simulation ─┬─ params          引数(ms のまま)
              ├─ priority        FIFO/EDF の優先度関数(関数ポインタ)
              ├─ start           開始時刻(µs)。ログの 0ms
              ├─ stop / started  停止フラグ / 開始の合図
              ├─ finished_count  必要回数に達した人数
              ├─ sequence        要求の通し番号(到着順)
              ├─ dongles[N] ─── t_dongle: held, available_at, queue(t_heap)
              ├─ coders[N]  ─── t_coder : left, right, last_start, compiles, event, thread
              └─ request_pool[2N]  全ヒープの中身の置き場(1本のドングルに2枠)
```

- **ドングル i はコーダー i の左**、コーダー i の右はドングル `(i+1) % N`([init.c:17-19](../src/setup/init.c#L17-L19))。
- **ヒープの容量は2**: ドングル1本を欲しがるのは両隣の2人だけなので、2枠で足りる。
  そのため `request_pool` を 2N 個まとめて確保し、各ドングルに2個ずつ割り当てる([init.c:12-14](../src/setup/init.c#L12-L14))。
  動的な realloc がない。
- **時間は内部ではすべてマイクロ秒**(`long long`)。引数の ms は使う場所で `* 1000LL` する。
  ログに出すときだけ `(timestamp - start) / 1000` で ms にする([log_format.c:40-41](../src/util/log_format.c#L40-L41))。

---

## 4. 仕組みごとの解説

### 4.1 一斉スタート(gate)— [run.c:3-46](../src/thread/run.c#L3-L46)

全スレッドを作り終えてから `started = 1` にして `pthread_cond_broadcast(&gate)` する。
それまで各スレッドは `wait_gate` の `pthread_cond_wait` で眠っている。
こうすると「先に作られたスレッドだけ先に動く」ことがなく、全員の `last_start` が同じ `start` になる。

`open_gate` では、全員の最初の要求を**誰も動く前に**入れておく。入れる順は
番号(1始まり)で「奇数番目が先、次に偶数番目」([run.c:28-39](../src/thread/run.c#L28-L39)、内部の index では 0,2,4,… → 1,3,5,…)。
1つ飛ばしなので、最初に互いにドングルを共有しない人たちが並んで先頭になり、最初の組が決まった形で動き出す。

`number_of_compiles_required == 0` なら、開始と同時に stop([run.c:41-42](../src/thread/run.c#L41-L42))。

### 4.2 ドングルを取る(調停)— [acquire.c](../src/dongle/acquire.c)

`coder_acquire` の流れ:

1. `coder_enqueue`: 自分の要求を**左右両方の**ドングルのヒープに入れる(開始時に入れた分が残っていれば何もしない)
2. `attempt`: 両ドングルの mutex を取って `check_take` で判定
3. 取れなければ `event_wait` で眠り、起こされたら(または指定時刻になったら)2 に戻る
4. 取れたら `notify_neighbours`(両隣の行列の先頭が変わったので)

`check_take` の条件([acquire.c:11-30](../src/dongle/acquire.c#L11-L30)) — 4つすべてそろって初めて取る:

| 条件 | 満たさないときの戻り値 |
|---|---|
| 左右どちらも `held` でない | -1(通知を待つ) |
| 左右**両方の**ヒープの先頭が自分 | -1 |
| 両方のクールダウンが明けている(`available_at <= now`) | 明ける時刻(その時刻まで待つ) |
| — | 0(今すぐ取る) |

**2本を同時に取る**(1本だけ持って待つ、をしない)ので、「1本ずつ持って全員が2本目を待つ」デッドロックが原理的に起きない。

### 4.3 待ち行列(自作の優先度付きキュー)— [heap.c](../src/dongle/heap.c)、[heap_operations.c](../src/dongle/heap_operations.c)

最小ヒープ。順序は `request_before`([heap.c:7-14](../src/dongle/heap.c#L7-L14)):
`key` が小さい → `sequence`(到着番号)が小さい → `id` が小さい、の順で先。
この3段で同点がなくなり、EDF でも結果が決まる(課題のタイブレーク要件)。

- `heap_push`: 末尾に置いて上へ(sift up)
- `heap_remove`: 先頭に限らず、その id の要求を探して消す。最後の要素で埋めて、上下両方向に直す
- `heap_top_id`: 先頭のコーダー番号(空なら -1)

容量2なので計算量はほぼ気にしなくていいが、構造としては一般のヒープになっている。

### 4.4 FIFO と EDF — [priority.c](../src/dongle/priority.c)

違いは「`key` に何を入れるか」だけ。`simulation->priority` に起動時に関数ポインタを入れ([init.c:56](../src/setup/init.c#L56))、
`coder_enqueue` が要求を作るときに呼ぶ([request.c:50](../src/dongle/request.c#L50))。

| スケジューラ | key | 意味 |
|---|---|---|
| fifo | `sequence` | 先に要求した人が先 |
| edf | `last_start + time_to_burnout` | burnout の期限が近い人が先 |

`sequence` は `next_sequence` で全体の通し番号として取る。両ドングルの mutex を持った状態で取るので、番号順 = ドングルに要求が届いた順になる([request.c:15-28](../src/dongle/request.c#L15-L28))。

### 4.5 起こす・待つ(t_event)— [event.c](../src/thread/event.c)

コーダーごとに「mutex + 条件変数 + フラグ」の組を1つ持つ。

- `event_notify`: フラグを立てて `pthread_cond_signal`
- `event_wait(until)`: フラグが立つか、絶対時刻 `until` になるまで待つ。抜けるときにフラグを消費する
  - `until < 0` なら期限なし → `pthread_cond_wait`
  - それ以外は `pthread_cond_timedwait`。期限は `struct timespec` で渡す必要があるので、
    [microseconds_to_timespec](../src/util/time.c#L11-L16) で µs を秒(`tv_sec`)とナノ秒(`tv_nsec` = 余りの µs × 1000)に分ける
  - 期限は `gettimeofday` の時計から作る。`pthread_cond_timedwait` は既定で CLOCK_REALTIME と比べるので、同じ実時間の時計でそろう

**フラグがある理由**: 条件変数だけだと、相手が `wait` に入る前に送った signal は消えてしまう(lost wakeup)。
フラグに残しておけば、あとから `wait` に来ても「もう通知が来ていた」とわかる([event.c:14](../src/thread/event.c#L14) のコメント)。

この部品を2つの用途に使い回している:
- ドングル待ち(`coder_acquire` 内)
- **中断できる sleep**: `sleep_until`([event.c:40-45](../src/thread/event.c#L40-L45))。`usleep` と違い、stop したらモニターの `notify_all` で即座に起きられる

### 4.6 止める(stop)— [log.c](../src/util/log.c)、[monitor.c](../src/thread/monitor.c)

止まる理由は2つ。どちらも **`simulation_mutex` の中で、ログを出すのと同じ区間で** `stop = 1` にする。

| 理由 | どこで | 何をする |
|---|---|---|
| 全員が必要回数に達した | コーダー自身の `log_debugging`([log.c:43-59](../src/util/log.c#L43-L59)) | `compiles++`、ちょうど達したら `finished_count++`、全員なら stop |
| 誰かが burnout | モニターの `check_coder` → `log_burnout`([log.c:69-92](../src/util/log.c#L69-L92)) | 期限をもう一度確かめてから stop と "burned out" を不可分に |

すべてのログ関数は `simulation_mutex` を取ったあと `if (!simulation->stop)` を確かめてから出力する。
だから **stop を立てた行が必ず最後の行**になり、burnout のあとに別の行が出ることはない。

`log_burnout` が期限を**もう一度**確かめる理由: モニターが `check_coder` で「過ぎている」と見てから
`simulation_mutex` を取るまでの間に、コーダーが `log_compile_start` でコンパイルを始めて `last_start` を更新しているかもしれないため。

モニターは止まったら `notify_all` で全員の event を起こす([monitor.c:20-27](../src/thread/monitor.c#L20-L27))。
眠っているコーダーが起きて stop に気づき、ループを抜けて join される。

### 4.7 ログ — [log.c](../src/util/log.c)、[log_format.c](../src/util/log_format.c)

- 1回の出力でまとめる行は最大3行(`has taken a dongle` ×2 + `is compiling`)。ローカルバッファに組み立てて `write` 1回
  ([log.c:11-24](../src/util/log.c#L11-L24))。printf を使わないのは、バッファリングと、mutex を持つ時間を短くするため
- 時刻は mutex の中で読む → 出力される時刻が前後しない
- `log_compile_start` は出力と同じ時刻を `last_start` に記録する → ログの "is compiling" の時刻と burnout 判定の基準が一致する

### 4.8 コーダーが1人のとき — [coder.c:7-21](../src/thread/coder.c#L7-L21)

ドングルは1本しかない(左右が同じドングル 0)。1本取って "has taken a dongle" を出し、あとは stop まで待つだけ。
モニターが `time_to_burnout` 後に burnout を出して終わる。
`open_gate` でも N=1 のときは要求を入れない([run.c:34](../src/thread/run.c#L34))。

---

## 5. mutex の一覧とロックの順番

| mutex | 個数 | 守るもの |
|---|---|---|
| `dongles[i].mutex` | N | `held`、`available_at`、`queue`(ヒープ)、コーダーの `queued` |
| `sequence_mutex` | 1 | `sequence`(通し番号) |
| `simulation_mutex` | 1 | `stop`、`started`、`finished_count`、`compiles`、**標準出力** |
| `coders[i].state_mutex` | N | `last_start`(モニターとコーダーが両方触る) |
| `coders[i].event.mutex` | N | `event.flag` |

**2つ以上を同時に持つときの順番**(この順を全員が守るので循環待ちにならない):

```
ドングル(番号の小さい方 → 大きい方)  →  sequence_mutex または simulation_mutex
                    simulation_mutex  →  state_mutex
event.mutex は他を持たずに単独で取る
```

- ドングル2本は必ず番号の昇順で取る:`pair_dongle_ids` が昇順に並べ([request.c:4-13](../src/dongle/request.c#L4-L13))、`lock_dongles` がその順で lock([dongle.c:8-15](../src/dongle/dongle.c#L8-L15))。
  最後のコーダーは左が N-1、右が 0 なので、ここで入れ替わるのが要点
- ドングル → simulation_mutex:`attempt` の中の `simulation_stopped`([acquire.c:56](../src/dongle/acquire.c#L56))
- simulation_mutex → state_mutex:`log_compile_start`、`log_burnout`

---

## 6. よくある疑問

**Q. なぜ sleep に `usleep` を使わないのか?**
stop したときにすぐ起きられないから。`sleep_until` は `pthread_cond_timedwait` で待つので、`notify_all` で中断できる。
`usleep` を使っているのはモニターの見回り間隔(500µs、[internal.h:16](../include/internal.h#L16))だけ。

**Q. 両隣にしか通知しないのはなぜ?**
コーダーが取れるかどうかは自分の2本のドングルの状態だけで決まり、その2本を共有するのは左右の隣だけだから([dongle.c:23-41](../src/dongle/dongle.c#L23-L41))。
N=2 のときは左右が同じ人なので、二重に起こさないよう `right != left` を見ている。

**Q. クールダウン中に待っているコーダーは誰が起こす?**
誰も起こさない。`check_take` がクールダウン明けの時刻を返し、その時刻を期限にして `event_wait` で自分で起きる([acquire.c:27-28](../src/dongle/acquire.c#L27-L28)、[acquire.c:88-92](../src/dongle/acquire.c#L88-L92))。

**Q. 停止したとき、行列に残った要求は?**
`attempt` が stop を見たら `coder_dequeue` で取り下げてから 0 を返す([acquire.c:56-60](../src/dongle/acquire.c#L56-L60))。
ヒープは `request_pool` の中なので、最後に `free(request_pool)` で一緒に解放される。

**Q. `compiles` を `state_mutex` ではなく `simulation_mutex` で守っているのは?**
読み書きするのが `log_debugging`(simulation_mutex の中)だけになったから。モニターはもう読まない(decisions.md 2026-11-01)。

**Q. 初期化に途中で失敗したら?**
`initialized_count` まで成功した分だけ `simulation_destroy` が destroy する([init.c:70-91](../src/setup/init.c#L70-L91))。
1組の中で途中まで成功した分は `initialize_one` が自分で巻き戻す([init.c:40-48](../src/setup/init.c#L40-L48))。
`ok += (ok == k && ...)` は「前が成功したときだけ次を試し、成功した数を数える」書き方。

---

## 7. 気づいた点(コードの動作には影響なし)

- [log_format.c:29-32](../src/util/log_format.c#L29-L32) のコメントで、`"timestamp_in_ms X message\n"` の `\n` が実際の改行になって、コメントが2行に割れている。コメントの中なのでビルドにも動作にも影響はない
