*This project has been created as part of the 42 curriculum by <login>.*

(本ファイルは `README.md` の日本語訳です。課題の提出物としての README は英語版 `README.md` です。)

# Codexion

## 概要(Description)

Codexion は C と POSIX スレッドで書かれた並行処理シミュレーションである。
`number_of_coders` 人のコーダーが円卓に座り、コーダーと同じ数の USB ドングルが
隣り合う2人の間に1本ずつ置かれている。**compile** するには両隣のドングル2本を
同時に持つ必要がある。compile が終わるとドングルを戻して **debug**、続いて
**refactor** し、また compile を試みる。直前の compile 開始(またはシミュレーション
開始)から `time_to_burnout` ms 以内に compile を始められないコーダーは
**burn out** し、シミュレーションが終了する。全員が `number_of_compiles_required`
回以上 compile した場合も終了する。

目標は、データ競合やデッドロックなしにドングルを共有することである。手書きの
優先度付きキューによる `fifo` または `edf`(期限の早い順)のスケジューラを使い、
モニタースレッドが 10 ms 以内に burnout を報告する。

## 使い方(Instructions)

### ビルド

```sh
make        # ./codexion をビルド
make clean  # オブジェクトファイルを削除
make fclean # オブジェクトファイルと実行ファイルを削除
make re     # 再ビルド
```

### 実行

```sh
./codexion number_of_coders time_to_burnout time_to_compile time_to_debug \
           time_to_refactor number_of_compiles_required dongle_cooldown scheduler
```

時間はすべてミリ秒。`scheduler` は `fifo` か `edf`。

```sh
./codexion 5 800 200 100 100 7 0 edf   # 全員が 7 回 compile したら終了
./codexion 4 310 200 100 100 10 0 edf  # 条件が厳しすぎて burnout する
./codexion 1 800 200 200 200 5 0 fifo  # ドングルが1本だけ: burnout する
./codexion 5 800 200 100 100 7 0 lifo  # 不正な scheduler: エラー、終了コード 1
```

出力は1行ごとに `timestamp_in_ms coder_id state`。state は
`has taken a dongle`、`is compiling`、`is debugging`、`is refactoring`、
`burned out` のいずれか。

### エラー

エラーはすべて stderr に1行出し、stdout には何も出さず、終了コード 1 で終わる。
シミュレーションが動いたときは、burnout で終わっても全員が十分 compile して
終わっても、終了コードは 0。

| ケース | メッセージ |
| --- | --- |
| 引数が8個ではない | `Error: invalid arguments (usage: ...)` |
| 数値が10進整数でない(文字、`-`、空白、小数点、`int` を超える値)、`number_of_coders` が 0、`scheduler` が `fifo`/`edf` ではない | `Error: invalid argument <位置>: <値>` |
| メモリ、mutex、条件変数が作れない(例: 巨大な `number_of_coders`) | `Error: initialisation failed` |
| スレッドが作れない(動いているスレッドは止めて join する) | `Error: thread creation failed` |
| ログが書けない(stdout が閉じている、ディスクが満杯) | `Error: write failed` |

特別な値: `number_of_compiles_required` が 0 なら、何も出さずにすぐ終わる。
コーダーが1人ならドングルも1本で、burnout する。パイプの読み手がいなくなると
(`| head -1`)、`SIGPIPE` でプロセスが終了する。

## 対処したブロッキングケース(Blocking cases handled)

### デッドロックの防止(Coffman 条件)

ドングルは排他的で、取り上げもできない。そこで、残る2条件を取り除く。

* **保持しながらの待機をしない。** コーダーは両方のドングルを1つの
  クリティカルセクションで確認して取る。取れなければ何も取らない。待っている
  コーダーはドングルを持たない。
* **循環待ちをしない。** ドングルの mutex は常に番号の小さい方から取る。
  ほかの mutex も固定の順序に従うため、待ちのサイクルは作られない。

### starvation の防止

各ドングルは、待っているコーダーをバイナリ min ヒープで持つ。`edf` ではキーが
burnout の期限、`fifo` では到着順で、同じ場合は到着順、次にコーダー番号で決める。
コーダーは、両方のキューで先頭のときだけドングルを取る。`edf` では、待っている
コーダーの期限は変わらず、compile した隣人の期限は後ろにずれる。そのため、
いずれ先頭になり、以後は追い越されない。

### ドングルのクールダウン

コーダーがドングルを戻すと、そのドングルは `戻した時刻 + dongle_cooldown` まで
使えない。待っているコーダーは、その時刻まで時間付きの待機をして、もう一度確認する。

### 正確な burnout 検出

モニタースレッドは 0.5 ms ごとに各コーダーの最後の compile 開始時刻を調べ、
`now - last_start > time_to_burnout` になった時点で burnout を報告する。10 ms の
制限に十分収まる。sleep は時間付き待機なので、シミュレーションが終わると
すべてのスレッドがすぐに止まる。

### ログの直列化

出力は1つの mutex を通り、1行ごとに `write` を1回呼ぶので、行が混ざらない。
タイムスタンプはクリティカルセクションの中で読むため、逆戻りしない。
`burned out` を出すと、同じクリティカルセクションで `stop` を立て、以後は何も
出さない。`write` が失敗したら、シミュレーションを止めて終了コード 1 で終わる。

## スレッド同期の仕組み(Thread synchronization mechanisms)

| 仕組み | 用途 |
| --- | --- |
| ドングルごとの `pthread_mutex_t` | ドングルの空き、クールダウン、待ちキュー |
| コーダーごとの `pthread_mutex_t` | モニターと共有する最後の compile 開始時刻 |
| コーダーごとのイベント(`pthread_mutex_t` + `pthread_cond_t` + フラグ) | 待機・sleep 中のコーダーを起こす |
| simulation mutex + `pthread_cond_t` | stop フラグ、ログ出力、開始ゲート、compile の回数 |
| カウンタ用の `pthread_mutex_t` | リクエストの到着番号 |

* **コーダーとドングル。** ドングルは、その mutex を持っている間だけ読み書きする。
  コーダーは判断の間、両方のドングルの mutex を持つので、隣り合う2人が同じ
  ドングルを取ることはない。
* **コーダーを起こす。** ドングルを取る・戻すたびに、両隣のイベントに通知する。
  フラグは待つ側が消費するまで立ったままなので、待つ側が眠る直前に送った通知は
  失われない。
* **コーダーとモニター。** コーダーは最後の compile 開始時刻を自分の mutex の下で
  書き、モニターは同じ mutex の下で読む。書きかけの値を見ることはない。
  モニターは simulation mutex の下で `stop` を立ててシミュレーションを止め、
  全コーダーを起こす。main スレッドは、全スレッドを join してから解放する。

防げる競合の例:

* コーダーがドングルを戻している最中に、隣人が判断している。隣人はドングルを
  その mutex の下でしか読まないので、「使用中」(戻したときの通知で起こされる)か、
  戻し終えた完全な状態のどちらかを見る。書きかけの状態は見ない。
* コーダーが期限ちょうどに compile を始め、同時にモニターが調べている。新しい
  compile 開始時刻と `is compiling` の行は1つのクリティカルセクションで書かれ、
  モニターの再確認もクリティカルセクションなので、burnout と報告されたあとに
  compile が出ることはない。

## 参考資料(Resources)

* POSIX スレッド: `man pthread_mutex_lock`、`man pthread_cond_timedwait`
* E. W. Dijkstra, *Hierarchical ordering of sequential processes* (1971):
  食事する哲学者の問題。
* E. G. Coffman, M. Elphick, A. Shoshani, *System Deadlocks* (1971):
  デッドロックの4条件。
* C. L. Liu, J. W. Layland, *Scheduling Algorithms for Multiprogramming in a
  Hard-Real-Time Environment* (1973): earliest deadline first。
* Cormen, Leiserson, Rivest, Stein, *Introduction to Algorithms*:
  バイナリヒープと優先度付きキュー。

### AI の利用(Use of AI)

AI アシスタント(Claude)を、課題の分析、スケジューリングとデッドロック回避の
設計の相談、コードのレビューと作成の補助、テストプログラムと README の作成に
使った。
