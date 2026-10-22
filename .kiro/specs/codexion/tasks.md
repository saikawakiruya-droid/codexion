# Implementation Plan

> **改訂(2026-10-22)**: 本流を作り直し版(`feature/codexion_scratch`)に切り替えたため、タスク一覧を現在の実装に合わせて作り直した。以前の実装(案A)のタスク一覧は `feature/codexion_impl` の履歴にある。完了済みのものは [x]、残っているものは [ ]。
> ビルド・テストは WSL Ubuntu で行う。全タスク共通: 42 Norm(1ファイル5関数以内、1関数25行以内、引数4個以内、ローカル変数5個以内、`for` 禁止、宣言と代入の同時記述禁止)、グローバル変数禁止、ホワイトリスト外の関数禁止(`test/` は除く)、design.md の Lock Order を守る。

- [x] 1. 基盤: ヘッダ・ビルド・引数検証
- [x] 1.1 共通ヘッダ `include/codexion.h` に全型・定数・プロトタイプを定義する
  - `t_req`, `t_heap`, `t_dongle`, `t_event`, `t_params`, `t_coder`, `t_sim`、`SCHED_FIFO_MODE`/`SCHED_EDF_MODE`、`MONITOR_PERIOD_US`
  - 各フィールドの保護 mutex は design.md「Data Models」のとおり
  - _Requirements: 2.1, 3.1, 8.3_
- [x] 1.2 Makefile を作る(`obj/` への分割コンパイル、ヘッダと Makefile を依存に含める)
  - `make` を2回実行して2回目に何もビルドされない
  - _Requirements: 8.1, 8.2_
- [x] 1.3 引数検証とエラー表示を実装する(`src/setup/parse.c`, `src/main.c`)
  - 数字だけの列・`int` 範囲・`number_of_coders >= 1`・scheduler 完全一致。不正時は stderr 1行、stdout なし、終了コード1
  - `test/test_args.sh` が全件 pass
  - _Requirements: 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7_

- [x] 2. コア: 時刻・イベント・ログ・ヒープ
- [x] 2.1 µs の時刻と独自イベント、停止で中断する sleep を実装する(`src/util/time.c`, `src/thread/event.c`)
  - フラグを消費する方式で通知を取りこぼさない。`sleep_until` は停止で即座に戻る
  - _Requirements: 2.3, 2.4, 2.5, 7.3_
- [x] 2.2 ログを実装する(`src/util/log.c`, `src/util/log_fmt.c`)
  - `sim_mtx` の中で時刻を取り、`stop` を確認し、1回の `write()` で出す。行の整形は `src/util/log_fmt.c` の `log_fmt_line` に分ける
  - `log_take`: 取得2行 + `is compiling` を同じ時刻で1回の `write()` にまとめ、同じ区間で `last_start` を記録する(2026-10-22 に1回の write へ変更)
  - `log_burnout`: 期限を再確認し、`stop = 1` と `burned out` を同じ区間で行う
  - _Requirements: 5.4, 5.5, 5.6, 6.1, 6.2, 6.3, 6.4, 6.5, 6.6_
- [x] 2.3 自前の二分ヒープを実装する(`src/dongle/heap.c`, `src/dongle/heap_ops.c`)
  - 比較は `key` → `tie`。push、任意要素の削除、先頭の参照
  - _Requirements: 4.6, 4.8_

- [x] 3. ドングルの裁定と取得
- [x] 3.1 ドングル mutex の昇順ロックと両隣への通知を実装する(`src/dongle/dongle.c`)
  - _Requirements: 3.3, 3.7_
- [x] 3.2 要求の優先度と登録・削除、解放(クールダウン)を実装する(`src/dongle/request.c`)
  - edf は `last_start + time_to_burnout`(µs)、fifo は `seq_mtx` 下の全体の通し番号
  - 要求は両ドングルのロック下で両方のヒープに同じ内容で push する
  - 解放で `avail_at = now + dongle_cooldown` とし、両隣に通知する
  - _Requirements: 3.5, 3.6, 4.2, 4.3_
- [x] 3.3 取得判定と待機ループを実装する(`src/dongle/acquire.c`)
  - 「両方空き かつ 両方の先頭 かつ 両方クールダウン明け」で2本同時に取る。それ以外は通知またはクールダウン明けまで待つ。停止なら要求を取り下げて戻る
  - _Requirements: 3.4, 3.7, 4.1, 4.7_

- [x] 4. シミュレーションの組み立て
- [x] 4.1 確保・初期化・破棄を実装する(`src/setup/init.c`)
  - 円環配置(`left = i`, `right = (i + 1) % n`)、順位 `tie`、ヒープ容量2、同期資源の all-or-nothing 初期化と部分破棄
  - _Requirements: 3.1, 3.2, 4.4, 7.4, 7.6, 8.6_
- [x] 4.2 スレッド生成・開始ゲート・初期要求の投入・join を実装する(`src/thread/run.c`)
  - 全スレッド生成後に開始時刻を記録し、初期要求を順位順に投入してからゲートを開ける。`required == 0` なら開始前に停止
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
  - `check_log.awk`, `check_order.awk`, `run_case.sh`, `test_args.sh`, `test_behaviour.sh`, `liveness.sh`, `sanitize.sh`、独自の `Makefile`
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
- [ ] 7.2 `src/util/log.c` の1回 write 化と README の注意書きの後で、テストを通しで再実行する
  - `make -C test RUNS=20` と `make -C test sanitize` が全件 pass(ログは `/tmp` かパイプに出す)
  - _Requirements: 4.7, 5.2, 6.2, 6.3, 8.6, 8.7_
- [ ] 7.3 作り直し版のソースで norminette を実行し、`INVALID_HEADER` 以外のエラーを0にする(作り直し版での実施記録がない)
  - _Requirements: 8.8_
- [ ] 7.4 `make re && nm -u obj/*.o obj/*/*.o` でホワイトリスト外の関数がないことを確認する
  - _Requirements: 8.4_
- [ ] 7.5 valgrind が使える環境で `--leak-check=full` を実行する(完了・burnout・1人・不正引数・`required = 0`)
  - 現状は LeakSanitizer で代替している。valgrind は WSL に未導入(導入はユーザー判断)
  - _Requirements: 8.6_
- [ ] 7.6 1人ケースで `has taken a dongle` を出すかを決める(ユーザー判断。`docs/conversation_log/2026-10-22/01_single_coder_dongle.md`)
  - 変える場合は `src/thread/coder.c`、README(英・日)、`test/test_behaviour.sh`、`test/liveness.sh` の期待値、requirements.md 3.8 を合わせる
  - _Requirements: 3.8_
- [ ] 7.7 決定記録と実装の食い違いを解消する(ユーザー確認のうえ `docs/decisions.md` に追記)
  - 同点の決め方(2026-10-19「到着順 → 番号」→ 実装は固定順位)、先頭 `+`(2026-09-10「許容」→ 実装は拒否)、テストの言語(2026-10-19「C のみ」→ 実装は bash + awk)
  - _Requirements: 1.2, 4.4, 9.6_
- [ ] 7.8 表示の遅い実端末(VS Code の端末、ssh 越しなど)での 200人ケースを確認する(任意)
  - _Requirements: 5.2_
- [ ] 7.9 提出前に各ファイルへ 42 標準ヘッダを挿入する(ユーザー、拡張機能で実施)
- [ ] 7.10 `develop` へのマージ(ユーザーの許可を得てから)

## Implementation Notes
- WSL のコマンドは Git Bash から `bash -lc '...'` で渡すと `$?` 等が崩れる。スクリプトファイルに書き `MSYS_NO_PATHCONV=1 wsl -d Ubuntu -- bash <script>` で実行する。
- 時間に敏感なテスト・実験のログは WSL の `/mnt/c` に書かない(1行約 0.43ms かかり、共通ロックを通じて全スレッドを遅らせる)。`/tmp` などの ext4 かパイプに出す。
- ログ出力は printf 禁止。`sim_mtx` を持った `write()` 1回で出す(decisions.md 2026-10-19)。新しいログを足すときも `stop` の確認と時刻の取得を同じ臨界区間で行う。
- cc は書式に `%` を含まない `fprintf` を `fwrite` に置き換える(ホワイトリスト外)。`main.c` の `fprintf(stderr, "Error: %s\n", msg)` の形を保つ。最終確認で `nm -u` を必ず見る。
- `sim_destroy` は `sim_init` 成功後に1回だけ呼ぶ(`sim_init` は失敗時に自分で後始末する)。
- 停止を検出した `attempt` は要求を両方の行列から取り下げる。各ヒープの容量は2なので、要求を残したまま再登録しない(`queued` フラグで二重登録を防いでいる)。
- ドングル mutex を持ったまま `event_wait` しない。取得・解放後の `notify_neighbours` はドングルのロックの外で呼ぶ。
- 1ファイル5関数の上限に注意する(ログの整形を `src/util/log_fmt.c` に分けたのもこのため)。
- タイムスタンプはミリ秒に切り捨てて出すので、ログ検証では 1ms(順序検証では 2ms)の丸め誤差を許容する。
