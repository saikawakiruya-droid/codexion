# Codexion テストスイート

`codexion` のテスト。C のプログラムとして書かれており、プロジェクトのビルド
とは独立している: プロジェクトの `Makefile` はこのフォルダを参照せず、この
フォルダはプロジェクトのバイナリ(`../codexion`、`make -C ..` でビルド)と
ソース(サニタイザ用ビルドのみ)だけを使う。生成物はすべて `test/build/` に
置かれる。テストプログラムは採点対象ではないので、42 Norm や使用可能関数の
制限の対象外(`fork`、`execv`、`tmpfile`、`poll` などを使う)。

必要なもの: Linux 上の cc と make。`make sanitize` には
`-fsanitize=address,undefined` と `-fsanitize=thread` に対応した cc。

## 使い方

```sh
make -C test                 # 引数 + 挙動 + 境界値と失敗 + liveness(RUNS=3、約6分)
make -C test RUNS=20         # 同上、liveness の各シナリオを20回
make -C test liveness RUNS=20
make -C test sanitize        # ASan/LSan/UBSan ビルドと TSan ビルド
make -C test clean

# liveness のシナリオを1つだけ、例えば10回:
test/build/test_liveness ./codexion 10 done "5 800 200 100 100 20 0 edf"
```

どのテストプログラムも失敗時は 0 以外で終了するので、`make` はそこで止まる。
プログラムの出力は一時ファイル(`tmpfile()`、つまり `/tmp`)に取り、実行中に
パイプで読むことはしないので、検証側がシミュレーションを遅くしない。

## ファイル

| ファイル | 内容・確認内容 |
| --- | --- |
| `harness.h`、`harness.c` | 共通の補助関数: タイムアウト付きでバイナリを実行し、stdout・stderr・終了コードを取得する。引数文字列の分割。 |
| `check_log.c` | `check_log()`: 1回分のログの検証: 行フォーマット、コーダー番号、タイムスタンプが減らないこと、コーダーごとの状態遷移(take, take, compile, debug, refactor)、compile の前にちょうど2本のドングル、ドングルを共有する隣人が同時に compile していないこと、ドングルのクールダウン、compile 時間、burnout 期限後に compile していないこと、`burned out` の後に何も出ないこと、burnout が期限から期限+10ms の間に報告されること、終了条件(`done`: burnout なしで全員が必要回数 compile、`burnout`: `burned out` がちょうど1行)。`check_order()`: 3人以下では全てのペアがドングルを共有するため、あるコーダーが compile を始めるとき、既に待っていた他のコーダーがスケジューラ順で先であってはならない(`fifo`: 先に到着、`edf`: 期限が早い)。 |
| `test_args.c` | 引数の個数違い: stderr に usage の1行、終了コード 1。不正な値(負数、非整数、ゴミ、空白、`+` だけ、`+-5`、`++5`、オーバーフロー、0人、不正なスケジューラ)を各位置で: stderr にちょうど `Error: invalid argument <位置>: <値>`(最初の不正な値と、その1始まりの位置。空は `""`)、stdout なし、終了コード 1。境界の正しい値(0、`INT_MAX`、先頭の0、先頭の `+`)は受け付けること。`number_of_compiles_required = 0` では何も出力しないこと。 |
| `test_behaviour.c` | 1人のケース(時刻0にドングル1本を取り、800ms で burnout、計2行)、パイプ越しでもバッファされない出力、決定的な開始(初期リクエストはゲートを開ける前に奇数番号から投入されるので、3人の edf では時刻0の同点が 1, 3, 2 の順、4人の fifo では 1 と 3 が先に始める)、2人・3人でのスケジューラ順(`check_order()`)、burnout が唯一かつ最後の行であること、必要回数での正常終了。どのログも `check_log()` でも検証する。 |
| `test_edge.c` | 失敗ケースと境界値。ログを書けない場合(標準出力を閉じた、`/dev/full`)を複数の引数で: プログラムは自分で止まり、終了コード 1、stderr はちょうど `Error: write failed` であること。誰も読まないパイプ: `SIGPIPE` でプロセスが終了する(終了コード 141。既知の限界として記録)。3000スレッド分のメモリがない場合(`RLIMIT_AS`): 終了コード 1 と2つのエラー行のどちらか。動く境界値: `time_to_burnout` 0(最後に `burned out` が1行)、各時間が 0、`INT_MAX` の burnout。 |
| `test_liveness.c` | シナリオ表を繰り返し実行する: 実現可能な `edf` ケース(奇数・偶数人数、短い debug/refactor、クールダウン、200人)と `fifo` の2ケースは burnout なしで完了すること。実現不可能なケースと1人のケースは、期限どおりの `burned out` がちょうど1行、最後に出ること。シナリオごとの失敗数と最初の失敗理由を表示する。 |
| `test_sanitize.c` | ASan/LSan/UBSan ビルド(完了、burnout、1人、クールダウン、200人、required = 0、不正な引数)と TSan ビルド(200人を含む)を実行し、サニタイザの報告・クラッシュ・タイムアウトが1件でもあれば失敗とする。 |

## 注意

* タイムスタンプはミリ秒に切り捨てられるため、検証では 1ms の丸め誤差を
  許容する(`check_order()` では 2ms)。
* liveness の結果はマシンの負荷に左右される。他に負荷のない状態で、テスト
  フォルダをローカルのファイルシステムに置いて実行すること。
* ThreadSanitizer 下ではプログラムが大幅に遅くなるため、そこではタイミング
  ではなくサニタイザの報告だけを確認する。
