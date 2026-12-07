# Codexion コード読解ガイド(勉強用)

対象: `works/codexion` の実装(約1000行)。
目的: `main` から順にコードを追いながら「何をしているか・なぜそう書いたか」を理解する。
行番号は執筆時点のもの。ずれたら関数名で探すこと。

---

## 0. 先に全体像(3分で掴む)

### 問題

円卓にコーダーが `n` 人、ドングルが `n` 本。ドングル `i` はコーダー `i-1` とコーダー `i` の間にある(コーダー `i` は D(i) と D(i+1) を使う)。
compile するには**両隣の2本を同時に**持つ必要がある。

```
         coder0
    D0 /        \ D1          コーダー i の left = D(i)、right = D((i+1)%n)
 coder3          coder1      → 各ドングルを取り合うのは「隣り合う2人だけ」
    D3 \        / D2
         coder2
```

### 登場するスレッド

| スレッド | 数 | 役割 | 実装 |
|---|---|---|---|
| メイン | 1 | 引数解析→初期化→スレッド起動→join | `main.c`, `run.c` |
| コーダー | n | 取得→compile→debug→refactor を繰り返す | `coder.c` |
| モニター | 1 | 全員の burnout を 0.5ms 周期で監視 | `monitor.c` |

### この実装の設計の核(ここだけ覚えれば残りは細部)

1. **ドングルごとに待ち行列(二分ヒープ)を持つ**。1つの「要求」は**左右両方のヒープに同じキーで入る**。
2. **自分が両方のヒープの先頭**で、**両方が空いていて**、**クールダウンも明けている**ときだけ、2本まとめて取る。
3. 2本は**両方の mutex を持った状態で一気に**取る → 「1本だけ持って待つ」状態が存在しない → **デッドロックしない**。
4. 待つときは**コーダーごとの条件変数(event)**で寝る。ドングルが変化したら隣人を起こす。
5. 終了条件(burnout / 全員達成)は `simulation->stop` の1フラグ。ログ出力はこのフラグを見てから書くので、**burnout 後に余計な行が出ない**。

---

## 1. ファイル構成と読む順番

```
main.c                    エントリポイント
include/
  codexion_types.h        全構造体(まずここを読む)
  internal.h              内部関数の宣言一覧(目次として使える)
  codexion.h              公開関数・エラー文言
src/setup/
  parse.c                 引数の検証
  init.c                  malloc と mutex/cond の初期化・破棄
src/thread/
  run.c                   スレッド起動・ゲート・stop フラグ
  coder.c                 コーダーの1日(ループ)
  event.c                 条件変数ラッパ(sleep/wait の土台)
  monitor.c               burnout 監視
src/dongle/
  request.c               待ち行列への出し入れ・ドングル解放
  acquire.c               取得判定(いちばん重要)
  heap.c, heap_operations.c  二分ヒープ
  priority.c              fifo / edf の優先度関数
  dongle.c                2本まとめて lock/unlock、隣人への通知
src/util/
  log.c, log_format.c     排他付きログ出力
  log_write.c             write() の全部書き(部分書き込み・EINTR のやり直し)
  time.c                  時刻(ナノ秒)
```

**おすすめの読み順**: `codexion_types.h` → `main.c` → `parse.c` → `init.c` → `run.c` → `coder.c` → `acquire.c`/`request.c` → `heap*.c` → `event.c` → `monitor.c` → `log*.c`

---

## 2. データ構造(`codexion_types.h`)

```c
typedef struct s_request { long long key; long long sequence; int id; } t_request;
```
待ち行列の1要素。`key` が小さいほど優先。`sequence` は到着順の通し番号、`id` はコーダー番号。

```c
typedef struct s_heap { t_request *data; int size; int capacity; } t_heap;
```
配列ベースの最小ヒープ。**容量は常に 2**(1本のドングルを欲しがるのは両隣の2人だけだから)。この値は定数 `QUEUE_CAPACITY`(`codexion_types.h`)で、確保量・各ヒープの開始位置・`capacity` の3か所(init.c)が同じ定数を使う。

```c
typedef struct s_dongle {
    pthread_mutex_t mutex;   // このドングルと queue を守る
    int             held;    // 誰かが使用中か
    long long       available_at;  // クールダウン明けの時刻(µs)
    t_heap          queue;   // 待っているコーダーの要求
} t_dongle;
```

```c
typedef struct s_event { pthread_mutex_t mutex; pthread_cond_t condition; int flag; } t_event;
```
「起こされた」ことを覚えておくフラグ付きの条件変数(§7で詳しく)。コーダーごとに1個。

```c
typedef struct s_coder {
    int index, left, right;        // 自分の番号と両隣のドングル番号
    int queued;                    // いま待ち行列に入っているか
    long long last_start;          // 直近の compile 開始時刻(burnout 判定の基準)
    int compiles;                  // compile 完了回数
    pthread_mutex_t state_mutex;   // last_start を守る
    t_event event;
    ...
} t_coder;
```

`t_params` は引数の7個の数値(`number_of_coders`、各 time_to_*、`number_of_compiles_required`、`dongle_cooldown`)と `scheduler`。`t_scheduler` は `SCHEDULER_FIFO` / `SCHEDULER_EDF` の enum で、`SCHEDULER_COUNT` は `parse_scheduler` の名前表の大きさに使う。

`t_simulation` は全体の状態:
- `params`: 上の `t_params`
- `priority`: 優先度関数のポインタ(§7)
- `start`: 全員共通のゼロ時刻
- `monitor`: モニタースレッド
- `initialized_count`: 初期化できたコーダー数(`simulation_destroy` が初期化済みの分だけ破棄するのに使う)
- `stop`: 終了フラグ(`simulation_mutex` で守る)
- `started` / `gate`: 「全員そろうまで待て」の合図(§4)
- `sequence` / `sequence_mutex`: 要求の通し番号の発番機
- `request_pool`: 全ヒープの実体を1回の malloc で確保した領域(`2 * n` 個。ドングル i のヒープは `pool + 2*i`)
- `finished_count`: 必要回数に達したコーダー数

### mutex の一覧(何が何を守るか)

| mutex | 守るもの |
|---|---|
| `dongles[i].mutex` | `held`, `available_at`, `queue`(ドングル i の全部) |
| `simulation_mutex` | `stop`, `started`, `finished_count`、**ログの write 自体** |
| `sequence_mutex` | `sequence` カウンタ |
| `coder.state_mutex` | `last_start` |
| `coder.event.mutex` | `event.flag` と cond の待機 |

---

## 3. 起動まで: `main.c` → `parse.c` → `init.c`

### `main()`(main.c:17)

```
memset(0) → parse_arguments → simulation_initialize → simulation_run → simulation_destroy
```
- `memset` でゼロ初期化するので、`stop`/`started` などは 0 から始まる。
- `parse_arguments` の戻り値: **負 = 個数違い**、**正 = 不正な引数の位置**(`argv[status]` をそのままエラー表示に使える)、0 = OK。`bad_value` は `Error: invalid argument <位置>: <値>` を stderr に出す(同じ値が並んでも、どの位置が不正か分かる。空文字は `""` と表示)。
- 終了コード: 不正入力・初期化失敗・スレッド作成失敗・**ログの write 失敗(`Error: write failed`)**は 1。シミュレーションが走ってログも書けたら burnout でも 0。
- ログの write が失敗すると `write_lines` が `write_failed` と `stop` を立てる。全スレッドが終わったあと、`main` が `simulation.write_failed` を見て `Error: write failed` を出す。

### `parse_arguments()`(parse.c:45)

- `argc != 9` なら `-1`。
- 7個の数値を `fields[]`(各フィールドへのポインタ配列)にして、**同じループで順に検証**。
- ループ内の `if` 条件の後半 `... || params->number_of_coders < 1` は、i=0 で `number_of_coders` を読んだ直後に「1以上か」を見るためのもの(他の引数は 0 を許す)。毎周回評価されるが、i=1 以降は `number_of_coders` が変わらないので無害。(ループ条件そのものは `i < 7`。)
- 8個目は `parse_scheduler`: 名前表 `names[]` と `strcmp`。enum の値をそのまま添字に使っている。
- `parse_unsigned_int` と `parse_scheduler` は **`bool` を返す(成功なら `true`)**。そのため呼び出し側は `!parse_...(...)` で失敗を判定する。`parse_arguments` 自体は「何番目が不正か」を返すので `int` のまま。

### `parse_unsigned_int()`(parse.c:3)

文字列を 0 以上の `int` に変える。成功なら `true`、不正なら `false` を返す。ポイント:
- 先頭の `+` を1つだけ許す(`i = (text[0] == '+')`)。`+` だけ・空文字は `!text[i]` で拒否。
- 1文字ずつ数字か確認 → `value = value*10 + digit`。
- **各桁ごとに `INT_MAX` 超えを判定**するのでオーバーフローしない(`value` は `long long`)。

### `simulation_initialize()`(init.c:91)

1. `dongles`, `coders`, `request_pool` を malloc(`request_pool` は `2*n` 個)。
2. `initialize_global`: `simulation_mutex`, `gate`(cond), `sequence_mutex` を初期化。
3. 1人ぶんずつ `initialize_one`。途中で失敗したら `simulation_destroy` で**初期化済みの分だけ**破棄。

#### 初期化の「ok カウンタ」テクニック(init.c:35-47)

```c
ok  = (mutex_init(A) == 0);                 // 成功なら 1
ok += (ok == 1 && mutex_init(B) == 0);      // 前が成功したときだけ試す
ok += (ok == 2 && mutex_init(C) == 0);
ok += (ok == 3 && cond_init(D)  == 0);
if (ok == 4) return 0;
if (ok > 2) destroy(C);   // ok の値 = 「何個まで成功したか」
if (ok > 1) destroy(B);
if (ok > 0) destroy(A);
```
`&&` の短絡評価で「前が成功したときだけ次を試す」。失敗時は `ok` を見て**成功した分だけ**巻き戻す。
(42 の Norm で変数・行数に制限があるための書き方。読み方さえ分かれば単純。)

#### `fill_one()`(init.c:3)

- `coder->left = i`, `coder->right = (i+1) % n`。
- `dongle->queue.data = request_pool + 2*i` で、プールから2要素ずつ切り出す。

---

## 4. 実行: `run.c`

### `simulation_run()`(run.c:57)

```
monitor スレッド作成 → coder スレッド n 本作成 → open_gate() → monitor を join → coder を join
```
コーダーの作成に失敗したら `stop` を立てて、それでも `open_gate` を呼ぶ(待機中のスレッドを解放して正常に join するため)。モニターの作成に失敗したときは、まだコーダーが1本もいないので、何もせず即 `false` を返す(`stop` も `open_gate` も join も無し)。`i` は「作れたスレッド数」で、join は `while (i-- > 0)` で作れた分だけ。

### ゲート(スタートの号砲): `wait_gate` / `open_gate`

スレッドは作った直後から走り出すので、**作成順のばらつきで開始時刻がずれる**のを防ぐ仕組み。

- 各スレッドは最初に `wait_gate()`:
  ```c
  lock(simulation_mutex);
  while (!started) cond_wait(gate, simulation_mutex);   // started が立つまで寝る
  unlock(...);
  ```
  `while` なのは**スプリアスウェイクアップ**対策(起こされても条件を再確認する)。
- メインが全員作り終えたら `open_gate()`:
  1. `simulation->start = now`(全員共通のゼロ時刻)
  2. **コーダーごとに** `last_start = start` を設定し(最初の burnout 期限はここから数える)、続けて**最初の待ち行列を作る**(下記)。1つのループ内で行い、enqueue は `n > 1` のときだけ。EDF の key が `last_start` を読むので、この順序が必要
  3. `compiles_required == 0` なら `stop = 1`
  4. `started = 1` → `cond_broadcast` で全員を同時に起こす

### 初期キューの順序(run.c:37-48)— 見落としやすい工夫

```c
i = 0;
while (i < count) {
    ... coder_enqueue(coder);
    i += 2;
    if (i >= count && i % 2 == 0) i = 1;   // 偶数を回り終えたら奇数へ
}
```
`n=5` なら enqueue 順は **0, 2, 4, 1, 3**。`n=4` なら **0, 2, 1, 3**。

偶数番号は互いに隣り合わない(`n` が奇数のときの 4 と 0 を除く)ので、先に並べて**最初のラウンドで最大限同時に compile できる**ようにしている。

> 例 `n=4`(FIFO): 通し番号は c0=0, c2=1, c1=2, c3=3。
> D0 の先頭は c0、D1 は c0、D2 は c2、D3 は c2 → **c0 と c2 が両方取れて、c1 と c3 は待つ**。

---

## 5. コーダーの1日: `coder.c`

### `coder_routine()`(coder.c:36)

```c
wait_gate(sim);
if (number_of_coders == 1) return lone_coder(coder);
while (coder_acquire(coder))      // 取れたら true、停止なら false
    compile_debug_refactor(coder);
```

### `compile_debug_refactor()`(coder.c:19)

| 順 | コード | 意味 |
|---|---|---|
| 1 | `start = coder->last_start` | 取得の瞬間に `take_dongles` → `log_compile_start` が記録・出力済みの開始時刻を読む |
| 2 | `sleep_until(start + compile)` | compile 中(stop が立てば途中で抜ける) |
| 3 | `log_debugging(coder)` | `is debugging` 出力 + **回数カウント** + 全員達成なら `stop=1` |
| 4 | `coder_release(coder)` | ドングルを返す(クールダウン設定 + 隣人を起こす) |
| 5 | `sleep_until(now + debug)` | debug 中 |
| 6 | `log_state("is refactoring")` → `sleep_until(now + refactor)` | refactor 中 |

ポイント:
- **burnout の基準は「compile を開始した時刻」**(`last_start`)。ドングルを取った瞬間(`attempt` の中の `take_dongles` → `log_compile_start`)に、`held = 1`・`last_start`・`has taken a dongle`×2 + `is compiling` の出力を、同じ時刻・1回の write・`simulation_mutex` の同じ区間で行う。
- compile の回数は**debug 開始時**にカウント(= compile 終了の瞬間)。
- **時刻は絶対時刻(µs)で持つ**。`sleep` を単純に重ねると誤差が積み上がるため、`start + 期間` の「期限」に対して待つ。

### `lone_coder()`(coder.c:3)— 1人だけの特別処理

`n=1` だとドングルは1本で `left == right`。通常処理では**同じ mutex を2回 lock してフリーズ**する(`lock_dongles` が同じものを2回ロック)。そのため専用処理:
1本取る → `has taken a dongle` → `wait_stop()` で stop まで寝る(2本目は永遠に来ない)→ モニターが burnout を出して stop → 起きて解放して終了。

---

## 6. 核心: ドングル取得 `acquire.c` / `request.c`

### 6.1 `coder_acquire()`(acquire.c:56)

```c
pair_dongle_ids(coder, ids);      // 2本のIDを小さい順に並べる
coder_enqueue(coder);             // 両方のヒープに要求を積む
result = attempt(coder, ids, &wake);
while (result == 2) {             // 2 = まだ取れない
    event_wait(&coder->event, wake);   // 寝る(wake の時刻 or 通知まで)
    result = attempt(coder, ids, &wake);
}
if (result == 1) notify_neighbours(coder);
return result;                    // bool: true=取れた / false=停止(内部の attempt は 0/1/2 の int)
```

**「積む → 試す → 寝る → 起きて試す」のループ**。

### 6.2 `attempt()`(acquire.c:31)

`lock_dongles(2本)` を持ったまま判定:

```
停止している? ─ yes → 自分の要求を取り下げて 0 を返す
      │ no
      ▼
check_take() の結果 wake:
    0     → 取れる! take_dongles() して 1 を返す
    -1    → 取れない(他人が使用中 or 先頭じゃない)→ 2。wake=-1 は「通知が来るまで寝る」
    ready → 先頭かつ空きだがクールダウン中 → 2。wake=ready は「その時刻まで寝る」
```

### 6.3 `check_take()`(acquire.c:3)— 取れる条件

```c
if (left->held || right->held)                     return -1;   // ① 両方空いている
if (heap_top_id(left)  != me || heap_top_id(right) != me) return -1;  // ② 両方の先頭が自分
ready = max(left->available_at, right->available_at);
if (ready > now) return ready;                                  // ③ クールダウン明け
return 0;
```

### 6.4 なぜデッドロックしないのか(重要)

**理由A: 2本を同時に取る(hold-and-wait が無い)**
取得は「両方の mutex を持った状態で `held=1` を2本ぶんまとめて立てる」操作。「1本だけ持って2本目を待つ」瞬間が存在しない。

**理由B: mutex の lock 順が固定**
`pair_dongle_ids` が ID の小さい順に並べ、`lock_dongles` はその順にロックする。
例: コーダー `n-1` は left=`n-1`, right=`0` だが、`0 → n-1` の順でロックする。全員が同じ順序規則なので mutex 同士の循環待ちが起きない。

**理由C: 常に誰かは進める(待ち行列の側の飢餓・循環待ち防止)**
1つの要求は左右のヒープに**同じ `key/sequence/id`** で入っている。つまり全要求に**全順序**がある。待っている要求のうち**最小のもの**は、自分が入っている両方のヒープで先頭になる(他に自分より小さい要求が無いので)。
→ 「全員が片方の先頭だけで、もう片方では負けている」という循環は作れない。最小の要求は(ドングルが空きクールダウンが明ければ)必ず取れる。

### 6.5 `coder_enqueue()`(request.c:25)

```c
if (coder->queued) return;      // 二重登録しない(open_gate で先に入れてあるため)
lock_dongles(2本);
coder->queued = 1;
request.sequence = next_sequence(sim);                  // 通し番号を発番
request.key      = sim->priority(coder, request.sequence);  // 優先度キー
request.id       = coder->index;
heap_push(left のqueue, request);
heap_push(right のqueue, request);   // 同じ request を両方に(戻り値は使わない。容量2は超えないため)
unlock_dongles(2本);
```

### 6.6 `coder_release()`(request.c:45)

両方ロック → 2本とも `held = 0`、`available_at = now + dongle_cooldown` → アンロック → `notify_neighbours`。
**クールダウンは「使い終わった時刻から」数える**。

### 6.7 `notify_neighbours()`(dongle.c:18)

左隣・右隣のコーダーの `event` を起こす。**呼ぶタイミングは2つ**:
1. 解放したとき(ドングルが空いた)
2. 取得したとき(自分が行列から抜けて、隣の先頭が変わった)

`left != coder`、`right != coder && right != left` の判定は、`n=1`(自分自身)と `n=2`(左右が同じ人)で同じ相手に二重通知しないため。

---

## 7. スケジューラ: `priority.c`

`priority_function()` が enum から**関数ポインタ**を返し、`simulation->priority` に保存される。`coder_enqueue` は fifo か edf かを意識せず `sim->priority(coder, seq)` を呼ぶだけ(if 分岐ではなく**差し替え可能な部品**にしている)。

| 方式 | key | 意味 |
|---|---|---|
| fifo | `sequence` | 並んだ順 |
| edf | `last_start + time_to_burnout` | **burnout の期限が近い人が先**(Earliest Deadline First) |

ヒープの比較(`request_before`, heap.c:3)は `key → sequence → id` の順に比べる。**同点でも必ず順序が決まる**ので全順序になる(§6.4C の前提)。

> EDF の key は**積んだ時点**の `last_start` で計算される。積んだ後は `last_start` が変わらない(compile を始めると行列から抜けている)ので、key は常に有効。

---

## 8. 二分ヒープ: `heap.c` / `heap_operations.c`

配列表現: 要素 `i` の親は `(i-1)/2`、子は `2i+1`, `2i+2`。先頭 `data[0]` が最小。

- `heap_push`: 末尾に置いて `sift_up`(親より小さければ入れ替えを繰り返す)。追加できたら `true`、容量超過なら `false` を返す(`bool`)。
- `heap_sift_down`: 2つの子のうち小さい方と比べて、自分が負けていれば入れ替え。
- `heap_remove(id)`: 先頭ではなく**任意の ID を取り除く**。
  1. 線形探索(要素は最大2個なので O(1) と同じ)
  2. 末尾の要素を空いた位置へ移して `size--`
  3. 移した要素は上にも下にも動き得るので、**`sift_down` と `sift_up` の両方**を呼ぶ
- `heap_top_id`: 空なら `-1`、そうでなければ先頭の ID。

「なぜヒープ?」→ 課題の要件(fifo/edf を二分ヒープで実装)。容量が2なので実質は配列比較でも足りるが、構造としては汎用のヒープになっている。

---

## 9. 待機の仕組み: `event.c`

### `t_event` = 「フラグ付き条件変数」

```c
event_notify:  lock; flag = 1; cond_signal; unlock;
event_wait:    lock;
               while (!flag && !タイムアウト) cond_wait / cond_timedwait;
               flag = 0; unlock;
```

**なぜ `flag` が要るのか**: 素の `cond_signal` は、**誰も待っていない瞬間に呼ぶと消える**(失われた起床, lost wake-up)。
たとえば、コーダーが `attempt` で「取れない」と判定してから `event_wait` で寝るまでの間に隣人が解放して通知すると、素の cond では通知が空振りして**永久に寝てしまう**。`flag` に覚えさせておけば、後から `event_wait` に入っても即座に抜けられる。

### `event_wait(event, until)` の `until` の意味

| `until` | 動作 |
|---|---|
| `< 0` | 通知が来るまで無期限(`cond_wait`) |
| `>= 0` | 絶対時刻 `until`(µs)まで(`cond_timedwait`)。着いたら `ETIMEDOUT` |

`acquire` の `wake`(= `check_take` の戻り値)がそのままここに入る: **「-1: 誰かが変化させるまで寝る」/「時刻: クールダウンが明けるまで寝る」**。

### `sleep_until()` / `wait_stop()`

`sleep_until`: `stop` でなく、かつ期限前なら `event_wait(期限)` を繰り返す。**compile/debug/refactor の待ち時間は `usleep` ではなくこれ**なので、モニターが stop を立てて `notify_all` すると**途中でも即座に起きて終われる**。

### 時刻まわり(`time.c`)

`gettimeofday` で µs 単位の絶対時刻。`cond_timedwait` は `CLOCK_REALTIME` 基準の絶対時刻を取るので、同じ時計(`gettimeofday`)から作った `timespec` を渡している(`microseconds_to_timespec`)。

---

## 10. 監視: `monitor.c`

```c
wait_gate();
while (!simulation_stopped()) {
    i = 0;
    while (i < count && !check_coder(coder[i])) i++;   // 誰か burnout したら止まる
    if (i == count) usleep(500);                       // 誰もいなければ 0.5ms 休む
}
notify_all();    // 寝ているコーダー全員を起こして終了に気付かせる
```

`check_coder`:
1. `state_mutex` の中で `last_start` と `now` を取る
2. `now - last > burnout * 1000` なら `log_burnout()` を呼ぶ

**二重チェック**がポイント: 1 は mutex の外で判定してしまうので、その後に別スレッドが `last_start` を更新するかもしれない。そこで `log_burnout`(§11)が**ログ用の mutex を持った状態でもう一度確認**してから初めて stop を立てて出力する。これで「ぎりぎりで compile を始めたのに burnout と誤報する」ことを防ぐ。

周期 0.5ms なので burnout の検知遅れは課題の要件(10ms 以内)を十分満たす。

---

## 11. ログ: `log.c` / `log_format.c`

### 共通ルール: **`simulation_mutex` を持ち、`stop` が立っていなければ書く**

```c
lock(simulation_mutex);
if (!simulation->stop) write_lines(...);
unlock(simulation_mutex);
```
→ ① 行が混ざらない(1スレッドずつ出力)② `burned out` の**後に何も出ない**(stop 立てと同じ mutex 内で判定するから)。

### 4つのログ関数

| 関数 | 出力 | 追加の処理 |
|---|---|---|
| `log_compile_start` | `has taken a dongle`×2 + `is compiling` | `last_start = now` |
| `log_debugging` | `is debugging` | `compiles++`、必要数に達したら `finished_count++`、全員達成なら `stop=1` |
| `log_state` | 任意のメッセージ(`is refactoring` など) | なし |
| `log_burnout` | `burned out` | `stop=1`(まだ stop でなく期限超過のときだけ)。戻り値 `bool`: 出力して stop を立てたら `true`。`check_coder` の戻り値になり、monitor の走査を止める |

### lock の順序(デッドロック防止)

`log_compile_start` と `log_burnout` はどちらも **`simulation_mutex` → `state_mutex`** の順。逆順で取る関数が無いので循環しない。
また `attempt` は dongle の mutex を持ったまま `simulation_stopped`(`simulation_mutex`)を呼ぶので、**dongle mutex → `simulation_mutex`** の順もある。こちらも逆順で取る箇所が無いので循環しない。

### 1回の `write` でまとめて出す理由

`write_lines` は `has taken a dongle`×2 と `is compiling` を**バッファに連結して `log_write_all`**(通常は1回の `write(1, ...)`)で出す。同じタイムスタンプで連続3行にでき、他の行が間に入らない。

### `log_write_all()` と write の失敗(log_write.c)

- `write` が途中までしか書かなかったら残りを書き直し、シグナルで中断(`EINTR`)されたらやり直す。0 バイトや他のエラーなら `false`。
- 1文字ずつ書く案は採らない: `write` が約25倍になり、`simulation_mutex` を持つ時間が伸びて burnout の原因になる。
- `false` なら `write_lines` が `write_failed = 1`・`stop = 1` にする(ログが出せないシミュレーションに意味はないため)。
- `SIGPIPE`(パイプの読み手がいない)はプロセスごと終了する。`signal` は許可関数にないので防げない。

### `log_format_line()`(log_format.c:28)

`printf` を使わず手書きで `"<ms> <coder番号+1> <メッセージ>\n"` を組み立てる:
- タイムスタンプ = `(timestamp - start) / 1000`(ms)
- `put_number`: 数字を逆順に `digits[]` に溜めてから反転コピー(自前の itoa)
- コーダー番号は内部 0 始まりなので **+1** して表示

---

## 12. 1サイクルをまとめて追う(n=4, fifo の例)

```
[open_gate]  enqueue 順: c0, c2, c1, c3
             D0:{c0,c3} D1:{c0,c1} D2:{c1,c2} D3:{c2,c3}   各先頭は c0,c0,c2,c2
             started=1 → 全員起床

c0: attempt → D0,D1 とも空き・先頭が自分 → take → log_compile_start (t=0) → compile 開始
c2: 同様に D2,D3 を取る
c1: D1 は held、先頭も c0 → check_take = -1 → event_wait(無期限)で寝る
c3: 同様に寝る

c0: compile 終了 → log_debugging → coder_release
      D0,D1 の held=0, available_at = now+cooldown
      → notify_neighbours: c3 と c1 を起こす
c1: 起床 → attempt → D1 空き。D2 は c2 が使用中 → -1 → また寝る
...c2 が release すると D1側も D2側もそろい、c1 が取れる…
```
この「**解放 → 隣人を起こす → 隣人が再判定**」の連鎖が全体を回している。

---

## 13. 動作確認のしかた(自分で確かめる)

Linux/WSL で:

```sh
make
./codexion 5 800 200 100 100 7 0 edf      # 全員7回 compile して終了(burnout なし)
./codexion 4 310 200 100 100 10 0 edf     # 310ms で誰かが burnout
./codexion 1 800 200 200 200 5 0 fifo     # 1人: has taken a dongle → burnout
./codexion 5 800 200 100 100 0 0 fifo     # 回数0: 何も出さず即終了
```

観察ポイント:
- `has taken a dongle` が2行 → `is compiling` が**同じタイムスタンプ**で出る。
- 隣り合うコーダーが**同時に compile していない**こと。
- `burned out` が**最後の行**で、その後に出力が無いこと。

デバッグ用: `valgrind --tool=helgrind ./codexion ...`、`cc -fsanitize=thread` でビルド(データレース確認)。

---

## 14. 理解度チェック(読み終わったら答えてみる)

1. なぜドングルのヒープの容量は 2 で足りるのか?
2. `n=3` のとき、コーダー2の `pair_dongle_ids` はどの順を返す?(left=2, right=0)なぜ入れ替える?
3. `check_take` が `-1` と「時刻」を使い分けているのはなぜ? 全部「時刻」ではだめか?
4. `event.flag` を無くすと、どんな順序で何が起きて止まるか?
5. `log_burnout` が `check_coder` と別に再チェックするのはなぜ?
6. `heap_remove` で `sift_down` と `sift_up` の**両方**を呼ぶのはなぜ?
7. `edf_priority` の key は、積んだ後に `last_start` が変わると古くならないか?
8. `n=2` のとき `notify_neighbours` で左右が同じ人になる。二重通知を避ける条件はどこ?
9. `compiles_required == 0` のときに、コーダーはどうやって何もせず終わる?(ヒント: `open_gate` と `attempt`)
10. 「`sleep_until` を `usleep` に置き換える」と何が困る?

<details>
<summary>ヒント(クリックで開く)</summary>

1. 1本のドングルを使うのは両隣の2人だけ。
2. `0, 2` を返す。lock 順を全員で固定してデッドロックを防ぐため。
3. `-1` は「他人の動き待ち」で、いつ起きるか分からないので通知頼み。時刻は「クールダウン明け」で、通知が来ないので自分で起きる必要がある。
4. `attempt` で「取れない」と判定 → 隣が release して notify(誰も待っていないので空振り)→ 自分が `cond_wait` → 誰も起こさない。
5. mutex の外の判定の後で `last_start` が更新されうる(TOCTOU)ため。
6. 末尾から持ってきた要素が、移した先の親より小さい(上へ)か子より大きい(下へ)か分からないため。
7. 行列にいる間は compile を始められないので `last_start` は変わらない。
8. `if (right != coder && right != left)`(dongle.c:30)。
9. `open_gate` が `stop=1` にする → `attempt` が `simulation_stopped` を見て `dequeue` して 0 を返す。
10. stop が立っても期限まで起きない(burnout 後の終了が遅れる)。
</details>

---

## 付録: 用語集

| 用語 | 意味 |
|---|---|
| hold-and-wait | 資源を持ったまま別の資源を待つこと。デッドロックの条件の1つ |
| lost wake-up | 通知が、待ち始める前に来て消えてしまうこと |
| スプリアスウェイクアップ | cond_wait が通知なしで起きること。だから `while` で条件を再確認する |
| TOCTOU | 確認(Check)と使用(Use)の間に状態が変わること |
| EDF | Earliest Deadline First。期限が近いものを先に処理する |
| 全順序 | どの2要素も必ず比較できる順序(key→sequence→id で実現) |
