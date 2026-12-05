*This project has been created as part of the 42 curriculum by &lt;login&gt;.*

(本ファイルは `README.md` の日本語訳です。課題の提出物としての README は英語版 `README.md` です。)

# Codexion

## 概要(Description)

Codexion は C と POSIX スレッドで書かれた並行処理シミュレーションである。
`number_of_coders` 人のコーダーが円卓に座り、コーダーと同じ数の USB ドングルが
隣り合う2人の間に1本ずつ置かれている。**compile** するには両隣のドングル2本を
同時に持つ必要があり、compile が終わるとドングルを戻して **debug**、続いて
**refactor** し、再び compile を試みる。直前の compile 開始(またはシミュレーション
開始)から `time_to_burnout` ms 以内に compile を*開始*できなかったコーダーは
**burn out** し、シミュレーションは終了する。全員が
`number_of_compiles_required` 回以上 compile した場合も終了する。

目標は、希少なドングルを安全に(ドングルの重複なし・デッドロックなし)、公平に
(各ドングルが自前の二分ヒープで実装した `fifo` / `edf` 方針で待ち行列を裁定)、
そしてパラメータ上可能な限りコーダーが飢餓に陥らないように共有しつつ、監視
スレッドが burnout を 10ms 以内に報告することである。

## 使い方(Instructions)

### ビルド

```sh
make            # ./codexion をビルド (cc -Wall -Wextra -Werror -pthread)
make clean      # オブジェクトファイルを削除
make fclean     # オブジェクトファイルとバイナリを削除
make re         # 再ビルド
```

### 実行

```sh
./codexion number_of_coders time_to_burnout time_to_compile time_to_debug \
           time_to_refactor number_of_compiles_required dongle_cooldown scheduler
```

時間はすべてミリ秒。`scheduler` は厳密に `fifo` か `edf`。

```sh
./codexion 5 800 200 100 100 7 0 edf     # 全員が7回 compile するまで動く
./codexion 4 310 200 100 100 10 0 edf    # 実現不可能: 310 で burnout
./codexion 1 800 200 200 200 5 0 fifo    # 1人・ドングル1本: burnout
```

出力は状態変化ごとに1行 `timestamp_in_ms X <state>`。状態は
`has taken a dongle`、`is compiling`、`is debugging`、`is refactoring`、
`burned out`。タイムスタンプはシミュレーション開始からの経過時間。

### 入力の扱い(課題で未規定の部分の選択)

* 引数はちょうど8個。数値は数字のみからなる10進整数(先頭に `+` を1つだけ
  付けてよい。`+5` は 5)で、`int` に収まること。`-`、`+` だけ、符号2つ
  (`+-5`、`++5`)、空白、小数点、16進表記は拒否。
* `number_of_coders` は1以上。他の数値は0でもよい:
  * `time_to_burnout` = 0: compile していないコーダーは即座に burnout;
  * `time_to_compile` / `time_to_debug` / `time_to_refactor` /
    `dongle_cooldown` = 0: その段階は時間がかからない;
  * `number_of_compiles_required` = 0: 全員がすでに「0回以上」compile している
    ので、出力なしで即座に終了する。
* 不正な値: stderr に1行 `Error: invalid argument <番号>: <値>`(引数の順で最初の
  不正な値と、その1始まりの位置。空の引数は `""` と表示)、stdout には何も出さず、終了コード 1。
* 引数の個数違い: stderr に1行 `Error: invalid arguments (usage: ...)`、
  stdout には何も出さず、終了コード 1。
* シミュレーションが実行された場合の終了コードは、burnout で終わっても全員が
  必要回数に達して終わっても 0。
* compile は終わった時点で1回と数える(debug 開始時にカウンタを増やす)。全員が
  必要回数に達して終わる場合、最後のメッセージは出さない。
* コーダーが1人の場合ドングルは1本: そのコーダーはそれを取り
  (`has taken a dongle`)、2本目は決して得られず burnout する。
  この場合だけ専用の短い処理(`src/thread/coder.c` の `lone_coder`)を通る。
  左右のドングルが同じ1本になるため、通常の処理では同じドングルの mutex を
  2回 lock して止まってしまい、そうでなくても1本を2本として扱ってしまうから。

### 注意・制限: 出力先

ログは同期的に、直列化して書く。各 `write(2)` は、すべてのログ行・`stop` の確認・
burnout の報告が使うのと同じ mutex を持ったまま行うので、書き込みが遅いと全スレッドが
遅れる。コーダーが多く(例: 200人)、出力先が遅い場合(ネットワークや共有フォルダ、
たとえば WSL の `/mnt/c` では1回の書き込みに約 0.4ms かかる。表示の遅い端末も同様)、
ログを書く時間がシミュレーションを遅らせ、burnout や `burned out` 行の遅れを
起こしうる。大人数で評価するときは、出力を端末、パイプ(`| cat`)、ローカルの
ファイルシステム上のファイル、または `/dev/null` に送ること。

### テスト

C のテストプログラムによる独立したテストスイートが `test/` にある(`test/README.ja.md` 参照):
`make -C test`(引数・挙動・liveness)、`make -C test sanitize`
(AddressSanitizer/LeakSanitizer/UBSan と ThreadSanitizer ビルド)。

## 設計の概要

* **スレッド**: コーダーごとに1スレッド、監視スレッド1つ、そしてそれらを生成し、
  開始ゲートを開け、join して全てを解放するメインスレッド。
* **ドングル**: 各ドングルは mutex で状態を保護する: `held`、`available_at`
  (解放時刻 + クールダウン)、待ちリクエストの**二分最小ヒープ**
  (`src/dongle/heap.c`、`src/dongle/heap_operations.c`)。
* **リクエスト**: compile したいコーダーは、同じ優先度のリクエストを自分の
  2本のドングルの待ち行列に1つずつ入れる。優先度は
  * `edf`: burnout 期限 `last_compile_start + time_to_burnout`;
  * `fifo`: リクエストの到着番号。

  どのリクエストも、グローバルカウンタから**到着番号**を取る。両ドングルを
  ロックした状態で取るので、番号はリクエストがドングルに届いた順になる。
  **タイブレーク**(期限が等しい場合): 到着順、次にコーダー番号の小さい方。
  到着順が決まれば順序は全順序で、方針は決定的になる。
* **ドングルによる裁定**: ドングルは、テーブル上にありクールダウンが終わった時点で、
  ヒープの先頭のリクエストに与えられる。コーダーは**2本を同時に**、両ドングルの
  mutex を持った1つのクリティカルセクションで取るので、両方の待ち行列で先頭で
  ある必要がある。そうでなければ何も取らない。
* **開始**: 全コーダーは時刻0にドングルを要求する。この初期リクエストは開始
  ゲートを開ける前にメインスレッドが、奇数番号のコーダーを先に、次に番号順で
  (5人なら 1, 3, 5, 2, 4)投入する。初期の期限は全員等しいので、時刻0の到着順が
  この順番になる。最初の裁定はスレッドの起動順に依存せず、隣同士が交互に動ける。
* **待機**: ドングルを取れないコーダーは自分専用のイベント(mutex + 条件変数 +
  フラグ)で眠る。起こされるのは、両隣のどちらかがドングルを取る/戻すとき
  (自分のドングルやその待ち行列の先頭が変わるのはこの場合だけ)、シミュレーション
  終了時、そしてドングルのクールダウン終了時(タイムアウト)。
* **ログ**: 各行はローカルバッファで組み立て、シミュレーション mutex(`stop`
  フラグも保護)を持ったまま1回の `write(2)` で書く。コーダーがドングルを取った
  ときの `has taken a dongle` 2行と `is compiling` 1行(同じタイムスタンプ)は、
  1つのバッファにまとめて1回の `write(2)` で書く。
* **監視**: 0.5ms ごとに各コーダーの state mutex の下で直前の compile 開始時刻を
  読み、`now - last_compile_start > time_to_burnout` なら burnout を報告する。
  シミュレーションが止まったら(burnout または全員の達成)、全コーダーを起こす。
* **compile 回数の終わり**: compile を終えたコーダーは、`is debugging` の出力と
  回数の加算を同じ `simulation_mutex` の区間で行う。その compile で全員が必要回数に
  そろったら、そのコーダーがドングルを返す前に `stop` を立てる。返したドングルで
  起こされた隣は `stop` を見て何も出さないので、最終行はその `is debugging` になる。

## 対処したブロッキングケース(Blocking cases handled)

### デッドロック(Coffman の条件)

デッドロックには相互排除、保持と待機、横取り不可、循環待ちの4条件が同時に必要。
ドングルは排他的で取り上げられないので、残りの2つを設計で排除する:

* **ドングルについて保持と待機がない。** コーダーは1本を持ったままもう1本を
  待つことがない: 2本は1つのクリティカルセクションで確認して取るか、何も取らない。
  待っているコーダーはドングルを1本も持っていない。
* **mutex の循環待ちがない。** コーダーがロックするのは自分の2本のドングル
  mutex だけで、常に番号の小さい方から取り、それを持ったまま条件変数で待つことは
  ない。その他のロックは固定順序に従う: dongle -> simulation(`stop`/出力)->
  coder state、および dongle -> 到着カウンタ。simulation・state・event の
  mutex を持ったままドングルをロックすることはなく、event mutex を持ったまま
  別のロックを取ることもない。
* **進行性。** スケジューラの順序は待っている全コーダー上の1つの全順序
  (期限または到着番号、次に到着順、次にコーダー番号)。待っている全コーダー中で
  その順序の1位のコーダーは
  自分の両方の待ち行列で先頭なので、待つのはドングルが物理的に空くことだけ。
  それを持っているのは compile 中のコーダーで、`time_to_compile`(+クールダウン)
  後に解放する。よって常に誰かが前進する。

### 飢餓と `edf` での liveness

`edf` では待っているコーダーの優先度はその burnout 期限である。待っている間は
変わらないが、compile した隣人は期限が後ろへずれる。したがって待っている
コーダーは隣人の有限回の compile の後に近傍で1位となり、以降は誰にも追い越されず、
2本のドングルが空いてクールダウンが終わり次第与えられる。

厄介な競合は、refactor から戻ったコーダーと、そのコーダーと共有していない
*もう1本*のドングルを待っている緊急の隣人との間で起きる: 空いている共有ドングルを
compile 1回分まるごと取られてはならない。緊急の隣人のリクエストは共有ドングルの
ヒープにすでに入っているので、戻ってきたコーダーはそこで先頭ではなく、自分の
2本が両方テーブル上にあっても待つ。ドングルはより緊急なコーダーのために確保される。

初期リクエストはどのスレッドよりも先に奇数番号から投入されるので、期限が等しい
開始時には隣り合わないコーダー同士(1, 3, 5, ...)が同時に始める。これがない最初の版では
スレッドの起動順で決まり、200人で隣人同士が連鎖して最初の1巡が直列化し、
実現可能なパラメータで burnout が発生した。

`fifo` では各ドングルが到着順に厳密にリクエストを処理する。FIFO は期限を保証
しないので、`edf` で燃え尽きない場合でも burnout しうる。

### ドングルのクールダウン

コーダーがドングルを解放すると `available_at` は `解放時刻 + dongle_cooldown` になる。
`available_at` が未来のドングルは与えられず、待ち行列の先頭のコーダーはその時刻まで
時間指定で待ってから再確認する。

### 正確な burnout 検出

監視スレッドは 0.5ms ごとに、現在時刻と各コーダーの直前の compile 開始時刻
(コーダーの state mutex の下で読む)を比較する。compile 開始時刻は
`is compiling` を出力するのと同じクリティカルセクションで記録されるので、ログと
監視の認識は一致する。`burned out` を出力する前に、監視は出力のクリティカル
セクション内で期限を再確認するので、その間に `is compiling` を出力したコーダーは
報告されない。眠り(compile、debug、refactor)はコーダーのイベントでの時間指定
待ちなので、シミュレーション終了と同時に終わる。

### 時刻の表し方

時刻はすべて `long long` のナノ秒で持ち、`clock_gettime(CLOCK_REALTIME)` で
取得する。判定の途中では何も丸めない。ミリ秒になるのはログを出力するときだけで、
引数の `time_to_*` は使う場所で一度だけナノ秒にする。`CLOCK_REALTIME` を使うのは、
`pthread_cond_timedwait` が期限を既定でこの時計で解釈するためで、`CLOCK_MONOTONIC`
に必要な `pthread_condattr_setclock` は許可関数にない。そのため、期限は
`timespec` に分けるだけで `pthread_cond_timedwait` にそのまま渡せる。
1970 年からのナノ秒数を符号付き 64bit で持つので、2262 年 4 月まで溢れない。

### ログの直列化

全出力は1つの mutex を通る。各行は完全に整形したバッファの1回の `write()` で
(ドングルを取ったときの3行は、1つのバッファと1回の `write()` を共有する)、
stdio のバッファリングがないのでパイプ越しでも即座に表示され、混ざることもない。
タイムスタンプはクリティカルセクション内で読むので逆行しない。コーダーは
ドングルを戻す前に `is debugging` を出力するので、隣人の `has taken a dongle` が
そのドングルを使った compile の終了より前に現れることはない。burnout の行は
同じクリティカルセクションで `stop` を立て、他の行はすべて先に `stop` を確認する
ので、`burned out` は常に最後の行になる。

## スレッド同期の仕組み(Thread synchronization mechanisms)

| プリミティブ | 保護対象・用途 |
| --- | --- |
| ドングルごとの `pthread_mutex_t` | そのドングルの `held`、`available_at`、リクエストヒープ |
| コーダーごとの `pthread_mutex_t`(`state_mutex`) | 監視と共有する `last_start` |
| コーダーごとの自作イベント(`pthread_mutex_t` + `pthread_cond_t` + フラグ) | 待機中・睡眠中のコーダーを起こす(隣人の変化、クールダウン終了、終了) |
| `simulation_mutex` + `gate`(`pthread_cond_t`) | `stop` フラグ、出力、開始ゲート(`started`) |
| `sequence_mutex` | グローバルな到着カウンタ(リクエストの到着番号) |

* **コーダー間(ドングル)**: コーダーは両ドングルの mutex を持っている間だけ
  確認と取得を行うので、隣り合う2人が共有ドングルを同時に空きと見て取ることは
  ない(ドングルの重複なし)。取得・解放の後、ドングルのロックの外で両隣に通知する。
* **自作イベント**: 通知側はイベント mutex の下で `flag = 1` にして signal する。
  待つ側は `flag == 0` の間 `pthread_cond_wait` / `pthread_cond_timedwait` で眠り、
  起きたらフラグを戻す。判断してから眠るまでの間に送られた通知はフラグが立った
  ままなので失われず、偽の起床は再確認を1回増やすだけである。
* **コーダーと監視**: コーダーは `last_start` を `state_mutex` の下で
  書き、監視は同じ mutex の下で読むので、更新途中の値を見ることはない。
  監視は `simulation_mutex` の下(`burned out` を出力するクリティカルセクション)で
  `stop` を立ててシミュレーションを止め、全コーダーのイベントに通知する。
  コーダーは毎回のログ出力の前と毎回の待機ループで `simulation_mutex` の下で `stop` を
  確認し、リクエストを取り下げて戻る。メインスレッドは全スレッドを join してから
  mutex を破棄しメモリを解放する。
* **開始ゲート**: スレッドは、メインスレッドが全員を生成し、開始時刻を設定し、
  初期リクエストを投入するまで `gate` で待つ。

この仕組みで防いでいる競合の例:

* コーダー2がコーダー3と共有するドングルを解放するのと同時に、コーダー3が判断
  している。コーダー3はそのドングルを mutex の下でしか読まないので、「保持中」を
  見る(そして解放後の通知で起こされる)か、クールダウン込みの解放済み状態を
  完全な形で見るかのどちらかで、書きかけの状態を見ることはない。
* コーダー3が期限ちょうどに compile を始めるのと同時に、監視がそのコーダーを確認
  している。新しい `last_start` は `is compiling` を出力する `simulation_mutex` の区間内で
  書かれ、監視も `simulation_mutex` の区間内で期限を再確認して `burned out` を出力する。
  監視が新しい compile 開始を見るか、先に `burned out` を出力して
  `is compiling` が出力されないかのどちらかである。同じ期限について、compile を
  始めたコーダーが burnout と報告されるログになることはない。

## 参考資料(Resources)

* POSIX スレッド: `man pthread_mutex_lock`、`man pthread_cond_timedwait`、
  [The Open Group Base Specifications: pthread.h](https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/pthread.h.html)
* E. W. Dijkstra, *Hierarchical ordering of sequential processes* (1971):
  食事する哲学者の問題。
* E. G. Coffman, M. Elphick, A. Shoshani, *System Deadlocks* (1971):
  デッドロックの4つの必要条件。
* C. L. Liu, J. W. Layland, *Scheduling Algorithms for Multiprogramming in a
  Hard-Real-Time Environment* (1973): Earliest Deadline First。
* Cormen, Leiserson, Rivest, Stein, *Introduction to Algorithms*、「ヒープソート」の章:
  二分ヒープと優先度付きキュー。

### AI の利用

このリポジトリでは AI アシスタント(Claude)を利用した: 課題の分析、裁定方式の
検討(2本同時取得、ドングルごとの厳密な待ち行列、タイブレーク、開始ゲート)、
C コード・Makefile・テストプログラム・この README の作成、liveness とサニタイザの
実験の実行と分析。全ての設計判断は上に記載しており、レビューと説明ができるように
している。
