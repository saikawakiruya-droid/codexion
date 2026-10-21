# Codexion テストスイート

`codexion` のテスト。プロジェクトのビルドとは独立している: プロジェクトの
`Makefile` はこのフォルダを参照せず、このフォルダはプロジェクトのバイナリ
(`../codexion`、`make -C ..` でビルド)とソース(サニタイザ用ビルドのみ。
`test/build/` に生成)だけを使う。

必要なもの: bash、awk、`timeout`(coreutils)、`-fsanitize=address,undefined`
と `-fsanitize=thread` に対応した cc。

## 使い方

```sh
make -C test                 # 引数 + 挙動 + liveness(RUNS=5)
make -C test RUNS=20         # 同上、liveness の各シナリオを20回
make -C test liveness RUNS=20
make -C test sanitize        # ASan/LSan/UBSan ビルドと TSan ビルド
make -C test clean
```

どのスクリプトも失敗時は 0 以外で終了するので、`make` はそこで止まる。
`VERBOSE=1` で liveness の各失敗理由を表示し、`KEEP_FAILED_LOGS=<dir>` で
失敗した実行のログを保存する。

## ファイル

| ファイル | 確認内容 |
| --- | --- |
| `check_log.awk` | 1回分のログの検証: 行フォーマット、コーダー番号、タイムスタンプが減らないこと、コーダーごとの状態遷移(take, take, compile, debug, refactor)、compile の前にちょうど2本のドングル、ドングルを共有する隣人が同時に compile していないこと、ドングルのクールダウン、compile 時間、burnout 期限後に compile していないこと、`burned out` の後に何も出ないこと、burnout が期限から期限+10ms の間に報告されること、終了条件(`done`: burnout なしで全員が必要回数 compile、`burnout`: `burned out` がちょうど1行)。 |
| `run_case.sh` | バイナリをタイムアウト付きで1回実行し、ログを `check_log.awk` で検証する。 |
| `liveness.sh` | シナリオ表を繰り返し実行する: 実現可能な `edf` ケース(奇数・偶数人数、短い debug/refactor、クールダウン、200人)と `fifo` の2ケースは burnout なしで完了すること。実現不可能なケースと1人のケースは正しく burnout すること。シナリオごとの失敗数を表示する。 |
| `test_args.sh` | 不正な入力(個数違い、負数、非整数、オーバーフロー、0人、不正なスケジューラ)は stderr に1行、stdout なし、0 以外の終了コードで拒否されること。境界の正しい値(0、大きな値、先頭の0)は受け付けること。 |
| `test_behaviour.sh` | 1人のケース(ドングル1本を取り、800ms で burnout)、パイプ越しでもバッファされない出力、決定的な開始順(奇数番号のコーダーが先)、2人・3人でのスケジューラ順(`check_order.awk`)、burnout が唯一かつ最後の行であること、必要回数での正常終了。 |
| `check_order.awk` | 3人以下では全てのペアがドングルを共有するため、あるコーダーが compile を始めるとき、既に待っていた他のコーダーがスケジューラ順で先であってはならない(`fifo`: 先に到着、`edf`: 期限が早い)。 |
| `sanitize.sh` | ASan/LSan/UBSan ビルド(完了、burnout、1人、200人、不正な引数)と TSan ビルド(200人を含む)を実行し、サニタイザの報告が1件でもあれば失敗とする。 |

## 注意

* タイムスタンプはミリ秒に切り捨てられるため、検証では 1ms の丸め誤差を
  許容する(`check_order.awk` では 2ms)。
* liveness の結果はマシンの負荷に左右される。他に負荷のない状態で実行すること。
* ThreadSanitizer 下ではプログラムが大幅に遅くなるため、そこではタイミング
  ではなくサニタイザの報告だけを確認する。
