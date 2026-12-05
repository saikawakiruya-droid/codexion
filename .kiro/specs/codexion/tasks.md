# Implementation Plan

> **改訂(2026-10-22)**: 本流を作り直し版(`feature/codexion_scratch`)に切り替えたため、タスク一覧を現在の実装に合わせて作り直した。以前の実装(案A)のタスク一覧は `feature/codexion_impl` の履歴にある。完了済みのものは [x]、残っているものは [ ]。
> ビルド・テストは WSL Ubuntu で行う。全タスク共通: 42 Norm(1ファイル5関数以内、1関数25行以内、引数4個以内、ローカル変数5個以内、`for` 禁止、宣言と代入の同時記述禁止)、グローバル変数禁止、ホワイトリスト外の関数禁止(`test/` は除く)、design.md の Lock Order を守る。

- [x] 1. 基盤: ヘッダ・ビルド・引数検証
- [x] 1.1 共通ヘッダ `include/codexion.h` に全型・定数・プロトタイプを定義する
  - `t_request`, `t_heap`, `t_dongle`, `t_event`, `t_params`, `t_coder`, `t_simulation`、`SCHEDULER_FIFO`/`SCHEDULER_EDF`、`MONITOR_PERIOD_MICROSECONDS`
  - 各フィールドの保護 mutex は design.md「Data Models」のとおり
  - _Requirements: 2.1, 3.1, 8.3_
- [x] 1.2 Makefile を作る(`obj/` への分割コンパイル、ヘッダと Makefile を依存に含める)
  - `make` を2回実行して2回目に何もビルドされない
  - _Requirements: 8.1, 8.2_
- [x] 1.3 引数検証とエラー表示を実装する(`src/setup/parse.c`, `main.c`)
  - 数字だけの列(先頭の `+` 1つは可)・`int` 範囲・`number_of_coders >= 1`・scheduler 完全一致。個数違いは usage の1行、不正な値は `Error: invalid argument: <値>` の1行(空は `""`)。stdout なし、終了コード1
  - `test/test_args.c` が全件 pass
  - _Requirements: 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8_

- [x] 2. コア: 時刻・イベント・ログ・ヒープ
- [x] 2.1 µs の時刻と独自イベント、停止で中断する sleep を実装する(`src/util/time.c`, `src/thread/event.c`)
  - フラグを消費する方式で通知を取りこぼさない。`sleep_until` は停止で即座に戻る
  - _Requirements: 2.3, 2.4, 2.5, 7.3_
- [x] 2.2 ログを実装する(`src/util/log.c`, `src/util/log_format.c`)
  - `simulation_mutex` の中で時刻を取り、`stop` を確認し、1回の `write()` で出す。行の整形は `src/util/log_format.c` の `log_format_line` に分ける
  - `log_compile_start`: 取得2行 + `is compiling` を同じ時刻で1回の `write()` にまとめ、同じ区間で `last_start` を記録する(2026-10-22 に1回の write へ変更)
  - `log_burnout`: 期限を再確認し、`stop = 1` と `burned out` を同じ区間で行う
  - _Requirements: 5.4, 5.5, 5.6, 6.1, 6.2, 6.3, 6.4, 6.5, 6.6_
- [x] 2.3 自前の二分ヒープを実装する(`src/dongle/heap.c`, `src/dongle/heap_operations.c`)
  - 比較は `key` → `sequence`(到着番号)→ `id`。push、任意要素の削除、先頭の参照
  - _Requirements: 4.6, 4.8_

- [x] 3. ドングルの裁定と取得
- [x] 3.1 ドングル mutex の昇順ロックと両隣への通知を実装する(`src/dongle/dongle.c`)
  - _Requirements: 3.3, 3.7_
- [x] 3.2 要求の優先度と登録・削除、解放(クールダウン)を実装する(`src/dongle/request.c`)
  - edf は `last_start + time_to_burnout`(µs)、fifo は `sequence_mutex` 下の全体の通し番号
  - 要求は両ドングルのロック下で両方のヒープに同じ内容で push する
  - 解放で `available_at = now + dongle_cooldown` とし、両隣に通知する
  - _Requirements: 3.5, 3.6, 4.2, 4.3_
- [x] 3.3 取得判定と待機ループを実装する(`src/dongle/acquire.c`)
  - 「両方空き かつ 両方の先頭 かつ 両方クールダウン明け」で2本同時に取る。それ以外は通知またはクールダウン明けまで待つ。停止なら要求を取り下げて戻る
  - _Requirements: 3.4, 3.7, 4.1, 4.7_

- [x] 4. シミュレーションの組み立て
- [x] 4.1 確保・初期化・破棄を実装する(`src/setup/init.c`)
  - 円環配置(`left = i`, `right = (i + 1) % n`)、ヒープ容量2、同期資源の all-or-nothing 初期化と部分破棄
  - _Requirements: 3.1, 3.2, 7.4, 7.6, 8.6_
- [x] 4.2 スレッド生成・開始ゲート・初期要求の投入・join を実装する(`src/thread/run.c`)
  - 全スレッド生成後に開始時刻を記録し、初期要求を「奇数番号が先、次に番号順」で投入してからゲートを開ける(時刻0の到着順がこの順になる)。`required == 0` なら開始前に停止
  - スレッド生成失敗時も停止 → ゲート → 生成済みだけ join
  - _Requirements: 2.1, 2.2, 4.5, 7.2, 7.3, 7.6_
- [x] 4.3 コーダーのライフサイクルと1人ケースを実装する(`src/thread/coder.c`)
  - `is debugging` を出してから返却し、その後 `compiles++`
  - 1人ケースは1本取って `has taken a dongle` を出し、停止まで待つ
  - _Requirements: 2.3, 2.4, 2.5, 2.6, 2.7, 2.8, 3.8, 6.7, 7.1_
- [x] 4.4 モニターを実装する(`src/thread/monitor.c`)
  - 0.5ms 周期、burnout は `>` で判定し `log_burnout` で再確認、全員達成で停止、最後に全員へ通知
  - _Requirements: 5.1, 5.2, 5.3, 5.7, 7.1, 7.3_

- [x] 5. 検証
- [x] 5.1 独立テストスイートを作る(`test/`)
  - (当初は bash + awk。2026-10-22 の決定4で C に置き換え。タスク 8.3)
  - _Requirements: 9.6, 9.7_
- [x] 5.2 ライブネスとサニタイザを確認する
  - 独立監査の20ケース × 10回で burnout 0(`docs/decisions.md` 2026-10-21)
  - `make -C test sanitize` で ASan/LSan/UBSan・TSan の報告0
  - _Requirements: 4.7, 8.5, 8.6, 8.7_
- [x] 5.3 200人ケースの burnout の原因を特定する
  - 裁定のバグではなく、遅い出力先への書き込み待ちが共通ロックで波及していた(`docs/research/2026-10-21_failure-analysis.md` §3.2)。端末・パイプ・ext4 では 0/30
  - _Requirements: 5.2, 4.7_

- [x] 6. ドキュメント
- [x] 6.1 README.md(英語)と README.ja.md を書く
  - Description / Instructions(Input rules を含む)/ Design overview / Blocking cases handled / Thread synchronization mechanisms / Resources(AI の利用を含む)
  - 出力先が遅い環境での注意書きを追加する(2026-10-22)
  - _Requirements: 9.2, 9.3, 9.4, 9.5_
- [x] 6.2 test/README.md と test/README.ja.md を書く
  - _Requirements: 9.7_
- [x] 6.3 kiro spec(本ディレクトリ)を作り直し版に合わせて更新する(2026-10-22)

- [ ] 7. 残作業
- [ ] 7.1 README.md / README.ja.md の1行目の `<login>` を実際のログイン名にする(ユーザー)
  - _Requirements: 9.1_
- [x] 7.2 `src/util/log.c` の1回 write 化と README の注意書きの後で、テストを通しで再実行する
  - `make -C test RUNS=20` と `make -C test sanitize` が全件 pass(ログは `/tmp` かパイプに出す)
  - _Requirements: 4.7, 5.2, 6.2, 6.3, 8.6, 8.7_
- [x] 7.3 作り直し版のソースで norminette を実行し、`INVALID_HEADER` 以外のエラーを0にする(作り直し版での実施記録がない)
  - _Requirements: 8.8_
- [x] 7.4 `make re && nm -u obj/*.o obj/*/*.o` でホワイトリスト外の関数がないことを確認する
  - _Requirements: 8.4_
- [x] 7.5 valgrind が使える環境で `--leak-check=full` を実行する(完了・burnout・1人・不正引数・`required = 0`)
  - 現状は LeakSanitizer で代替している。valgrind は WSL に未導入(導入はユーザー判断)
  - _Requirements: 8.6_
- [x] 7.6 1人ケースで `has taken a dongle` を出すかを決める(ユーザー判断。`docs/conversation_log/2026-10-22/01_single_coder_dongle.md`)
  - 2026-10-22 決定5 で「1本取って `has taken a dongle` を1行出し、burnout」に確定(現在の実装どおり。変更なし)
  - _Requirements: 3.8_
- [x] 7.7 決定記録と実装の食い違いを解消する(ユーザー確認のうえ `docs/decisions.md` に追記)
  - 2026-10-22「作り直し版をこれまでの決定に合わせる」で、実装を決定側に合わせると決定した(同点 = 到着順 → 番号、先頭 `+` を許容、不正な値のエラー表示、テストは C)。実装はタスク 8
  - _Requirements: 1.2, 4.4, 9.6_
- [ ] 7.8 表示の遅い実端末(VS Code の端末、ssh 越しなど)での 200人ケースを確認する(任意)
  - _Requirements: 5.2_
- [ ] 7.9 提出前に各ファイルへ 42 標準ヘッダを挿入する(ユーザー、拡張機能で実施)
- [ ] 7.10 `develop` へのマージ(ユーザーの許可を得てから)

- [x] 8. 2026-10-22 の決定に実装を合わせる(`docs/decisions.md`「作り直し版をこれまでの決定に合わせる」)
- [x] 8.1 不正な値のエラー表示と先頭 `+` の受理(`src/setup/parse.c`, `main.c`)
  - 不正な値は stderr に `Error: invalid argument: <値>` の1行(引数の順で最初の不正な値、空は `""`)、終了コード1。個数違いは従来の usage の1行
  - `+5` → 5。`+` だけ・`+-5`・`++5` は不正
  - _Requirements: 1.1, 1.2, 1.3, 1.4, 1.7, 1.8_
- [x] 8.2 同点を「到着順 → コーダー番号」にする(`include/codexion.h`, `src/dongle/heap.c`, `src/dongle/request.c`, `src/setup/init.c`, `src/thread/run.c`)
  - `t_request` に到着番号 `sequence`(全要求が `sequence_mutex` 下で取る)を持たせ、比較は `key` → `sequence` → `id`。固定順位 `tie` は削除
  - 開始時の一括投入(奇数番号が先、次に番号順。ゲートを開ける前)は維持し、時刻0の到着順をその順にする
  - 実現可能ケースの liveness で burnout 0 を確認する
  - _Requirements: 4.2, 4.4, 4.5, 4.6, 4.7_
- [x] 8.3 テストを C に置き換える(`test/`)
  - `harness.c`, `check_log.c`(`check_log`, `check_order`), `test_args.c`, `test_behaviour.c`, `test_liveness.c`, `test_sanitize.c`、独自の `Makefile`(`make -C test` で全てをビルドして実行、`make -C test sanitize` は別ターゲット)。bash + awk のファイルは削除
  - _Requirements: 9.6, 9.7_
- [x] 8.4 README(英・日)、test/README(英・日)、requirements.md・design.md を新しい動作に合わせる
  - _Requirements: 9.4, 9.5, 9.7_

## Implementation Notes
- WSL のコマンドは Git Bash から `bash -lc '...'` で渡すと `$?` 等が崩れる。スクリプトファイルに書き `MSYS_NO_PATHCONV=1 wsl -d Ubuntu -- bash <script>` で実行する。
- 時間に敏感なテスト・実験のログは WSL の `/mnt/c` に書かない(1行約 0.43ms かかり、共通ロックを通じて全スレッドを遅らせる)。`/tmp` などの ext4 かパイプに出す。
- ログ出力は printf 禁止。`simulation_mutex` を持った `write()` 1回で出す(decisions.md 2026-10-19)。新しいログを足すときも `stop` の確認と時刻の取得を同じ臨界区間で行う。
- cc は書式に `%` を含まない `fprintf` を `fwrite` に置き換える(ホワイトリスト外)。`main.c` の `fprintf(stderr, "Error: %s\n", message)` の形を保つ。最終確認で `nm -u` を必ず見る。
- `simulation_destroy` は `simulation_initialize` 成功後に1回だけ呼ぶ(`simulation_initialize` は失敗時に自分で後始末する)。
- 停止を検出した `attempt` は要求を両方の行列から取り下げる。各ヒープの容量は2なので、要求を残したまま再登録しない(`queued` フラグで二重登録を防いでいる)。
- ドングル mutex を持ったまま `event_wait` しない。取得・解放後の `notify_neighbours` はドングルのロックの外で呼ぶ。
- 1ファイル5関数の上限に注意する(ログの整形を `src/util/log_format.c` に分けたのもこのため)。
- タイムスタンプはミリ秒に切り捨てて出すので、ログ検証では 1ms(順序検証では 2ms)の丸め誤差を許容する。
