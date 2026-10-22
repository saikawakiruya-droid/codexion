# Implementation Plan

> 実装はフェーズ(大項目)単位でサブエージェントに委譲する。各フェーズの完了時に kiro-review でレビューし、ユーザーの許可を得てから `develop` にマージする。
> ビルド・テストは WSL Ubuntu で行う(`wsl -d Ubuntu -- bash -lc 'cd "/mnt/c/Users/<user>/Desktop/cc_space/works/cordection" && make ...'`)。
> 全フェーズ共通: 42 Norm(1ファイル5関数以内、1関数25行以内、引数4個以内、ローカル変数5個以内、`for` 禁止、宣言と代入の同時記述禁止)、グローバル変数禁止、ホワイトリスト外の関数禁止(`test/` は除く)、design.md のロック順(dongle → log → state)を守る。
> Makefile は各タスクが自分の追加分(SRCS・テストバイナリ)だけを追記する。タスクは番号順に1つずつ実行する(Makefile を共有するため並列にしない)。

- [x] 1. Foundation: ディレクトリ整理・テスト基盤・共通型
- [x] 1.1 ヘッダと main を `include/` と `src/` に移し、ビルドとテストの基盤を整える
  - 共通ヘッダを `include/` に、エントリポイントを `src/` に移す。既存の引数検証の挙動は変えない
  - Makefile をヘッダの新しい場所に合わせる。`all/clean/fclean/re/debug` を維持し、変更がなければ再リンクしない
  - `test` ターゲットを、テストバイナリの一覧(最初は parse_args のみ)をビルドして順に実行する形にし、`$(NAME)` にも依存させる。テストバイナリは `src/main.c` 以外の必要なソースにリンクする
  - WSL で `make`・`make re`・`make test` を実行し、既存22ケース(引数の個数以外の不正入力の拒否、0の扱い、scheduler の完全一致を含む)がすべて通る。2回目の `make` で何もビルドされない
  - _Requirements: 1.2, 1.3, 1.4, 1.5, 1.7, 8.1, 8.2_
- [x] 1.2 シミュレーション用の型・定数・プロトタイプを共通ヘッダに定義する
  - design.md「Types」どおりに、状態種別・待ち要求・ヒープ・ドングル・コーダー・シミュレーション全体の型を定義する(部分破棄用の初期化済みカウンタを含む)
  - 各フィールドを守る mutex を、型定義のコメントに明記する
  - design.md のコードブロックにある関数を宣言する(「(static)」と書かれたものは除く)
  - ヘッダだけを追加した状態で `make` と `make test` が警告なしで通る
  - _Requirements: 2.1, 3.1, 8.1, 8.3_
- [x] 1.3 検証ツールの有無を確認する
  - WSL で valgrind と norminette が使えるか確認し、なければ導入方法をユーザーに報告する(勝手に導入しない)
  - `-fsanitize=thread` で小さなプログラムがビルド・実行できるか確認する
  - 各ツールの利用可否と実行コマンドを `docs/research/<実施日>_quality-check.md` に記録する
  - _Requirements: 8.6, 8.7, 8.8_

- [x] 2. Core: 時刻・ログと優先度付きキュー
- [x] 2.1 時刻取得・停止を意識した sleep・ログと停止フラグの直列化を実装する
  - シミュレーション開始を基準にした相対ミリ秒を返す
  - 指定時間を短い刻みで待ち、停止したら1ms以内に戻る sleep を作る
  - ログ用 mutex の中で停止を確認し、時刻を取り、`<ms> <id> <msg>` を1行出す。停止済みなら出力せず失敗を返す
  - compile 開始のログと同じ臨界区間で、そのコーダーの最終 compile 開始時刻を更新する
  - 停止フラグの設定・参照も同じ mutex で行う
  - `test/test_time_log.c` を作って `make test` に加え、design.md の該当 Unit 項目がすべて通る
  - _Requirements: 2.2, 2.3, 2.4, 2.5, 5.4, 6.1, 6.2, 6.4, 6.5, 7.6_
  - _Boundary: time, log_
- [x] 2.2 自前の優先度付きキュー(ヒープ)と比較規則を実装し、単体テストを作る
  - 容量を指定して確保する配列ヒープ(init/push/peek/pop/destroy)を作る。満杯の push と空の pop は失敗を返す
  - 比較は key → 到着番号 → コーダー番号の昇順とする(fifo は key = 0、edf は key = 期限)
  - 標準ライブラリの優先度付きキューやソートは使わない
  - `test/test_heap.c` を作って `make test` に加え、design.md の heap の Unit 5項目がすべて通る
  - _Requirements: 4.1, 4.2, 4.3, 4.4, 4.6, 9.6_
  - _Boundary: heap, heap_order_

- [x] 3. ドングルの取得・解放・クールダウン
- [x] 3.1 ドングルごとの待ち行列による取得と、クールダウン付きの解放を実装する
  - 取得: 自分の要求(期限または0、そのドングルの通し番号、コーダー番号)を列に入れ、「空き かつ クールダウン明け かつ 列の先頭が自分」になるまで待つ。取得したら列から外し、他の待機者を起こす
  - 待機は上限付きの時間待ちとする(クールダウン中は明け時刻まで、それ以外は1ms)。停止を検出したら失敗を返す
  - 解放: 保持者を空にし、クールダウン明け時刻を「現在 + dongle_cooldown」にして待機者を起こす
  - ドングルの mutex を2つ同時に持たない。ロック順は dongle → log → state
  - `test/test_dongle.c`(テスト内で `t_sim` と1個のドングルを手で初期化する)を作って `make test` に加え、重複保持なし・クールダウン中は取得不可がすべて通る。順序の確認は、テスト内で待ち行列の容量を3以上にして3つ以上のスレッドを待たせ、fifo/edf の順に渡ることを確かめる
  - _Requirements: 3.3, 3.4, 3.7, 4.1, 4.2, 4.3, 4.5_
  - _Depends: 2.1, 2.2_

- [x] 4. シミュレーションの組み立て(統合)
- [x] 4.1 初期化と後始末を実装する
  - コーダー数ぶんのドングル(各待ち行列の容量は2)とコーダーを確保し、mutex と cond を初期化する
  - コーダー k の左をドングル k-1、右をドングル k % n とし、奇数は左→右、偶数は右→左の順に1個目・2個目を決める。1人のときは2個目なし
  - 途中で失敗したら、初期化済みのぶんだけを破棄・解放して失敗を返す
  - 後始末で、全 mutex・cond の破棄と全メモリの解放を行う
  - `make` が警告なしで通る(実行時の確認は 4.4 と 5.2 で行う)
  - _Requirements: 3.1, 3.2, 3.6, 3.8, 7.3, 7.5_
- [x] 4.2 コーダーのライフサイクルを実装する
  - 停止まで、1個目を取得 → ログ → 2個目を取得 → ログ → compile 開始ログ → compile 時間待つ → 両方解放 → 完了回数を加算 → debug ログ → 待つ → refactor ログ → 待つ、を繰り返す
  - 1人のとき(2個目なし)は、1個目を取ってログを出したあと、停止を検出するまで1msの sleep を繰り返す
  - 停止を検出したら、保持中のドングルを解放して終了する
  - 規定回数を達成したあとも、停止するまでサイクルを続ける
  - `make` が警告なしで通る(実行時の確認は 4.4 で行う)
  - _Requirements: 2.1, 2.2, 2.3, 2.4, 2.5, 2.6, 2.7, 3.5, 3.8, 6.3_
- [x] 4.3 モニターを実装する
  - 約1ms ごとに、ログ用 mutex の中で全コーダーの期限(最終 compile 開始 + time_to_burnout)を番号順に確認する。超過したコーダーがいれば、停止を立てて `burned out` を1行だけ出す
  - burnout がいなければ全員の完了回数を確認し、全員が規定回数以上なら停止を立てる(メッセージなし)
  - 停止後、ログ用 mutex を離してから全ドングルの待機者を起こして終了する
  - `make` が警告なしで通る(実行時の確認は 4.4 で行う)
  - _Requirements: 5.1, 5.2, 5.3, 5.4, 5.5, 6.5, 7.1_
- [x] 4.4 スレッドの起動・join と main を接続し、動作を確認する
  - 初期化 → 開始時刻の記録 → コーダースレッド生成 → モニター生成 → 全 join → 後始末、の順で実行する
  - スレッド生成に失敗したら、停止して待機者を起こし、生成済みのスレッドだけ join して後始末し、非0で終わる
  - main は引数検証に成功したらシミュレーションを実行し、その結果を終了コードにする(正常停止は0)
  - `./codexion 1 800 200 200 200 5 0 fifo` で `has taken a dongle` 1行と、800〜810ms の `burned out` が出る
  - `./codexion 5 1000 200 200 200 7 0 edf` と `./codexion 4 1000 200 200 200 7 0 fifo` が burnout なしで終了コード0になる
  - `./codexion 4 310 200 100 100 10 0 edf` が `burned out` を最終行に1行だけ出して終わる
  - _Requirements: 2.1, 7.2, 7.4, 7.5, 1.1, 1.6_
  - _Depends: 4.1, 4.2, 4.3_

- [x] 5. Validation: シナリオテストと品質確認
- [x] 5.1 C のシナリオテストを作る
  - `test/test_scenarios.c` で `./codexion` を実行して全行を解析し、design.md の Scenario 項目(1人、burnout、全員達成 ×2、奇数人数の継ぎ目確認 `3 1000 200 200 200 7 0 fifo`/`edf`、形式・単調性・compile 直前の取得2回、不正引数)を検証する
  - `make test` で parse_args・time_log・heap・dongle・scenarios の全テストを実行する
  - `make test` が全件 pass する(10回連続で実行しても失敗しない)
  - _Requirements: 3.8, 5.2, 5.5, 6.1, 6.3, 6.4, 6.5, 7.1, 7.4, 1.6, 9.6_
- [x] 5.2 メモリ・データ競合・Norm を確認して修正する
  - valgrind `--leak-check=full` を、全員達成・burnout・1人・不正引数の各ケースで実行し、リーク0・エラー0にする
  - `-fsanitize=thread` ビルドで代表ケースの競合報告を0にする。人数の多いケース(例: 200人)でも burnout ログの精度を確認する
  - norminette で、提出対象の `.c`/`.h` のエラーを `INVALID_HEADER` 以外0にする
  - ホワイトリスト外の関数(`test/` を除く)を使っていないことを `nm -u` 等で確認する
  - 4項目の結果を `docs/research/<実施日>_quality-check.md` に記録し、すべて0件(または `INVALID_HEADER` のみ)である
  - _Requirements: 4.5, 8.1, 8.3, 8.4, 8.5, 8.6, 8.7, 8.8_

- [x] 6. README(英・日)とテスト手順書
- [x] 6.1 README.md・README.ja.md と test/README を仕上げる
  - 1行目にイタリックで `This project has been created as part of the 42 curriculum by <login>` を書く(login はユーザーに確認する)
  - Description / Instructions / Resources(AI の利用箇所を含む)/ Blocking cases handled(Coffman 条件と奇数偶数逆順、飢餓と EDF・タイブレーク、クールダウン、burnout 検出精度、ログ直列化)/ Thread synchronization mechanisms(各 mutex・cond が守るもの、ロック順、コーダーとモニター間の通信例)を書く
  - README.ja.md に同じ内容を日本語で書く
  - test/README.md と test/README.ja.md に、全テストの実行方法と品質確認の手順を書く(このタスクが test/README の最終版を担当する)
  - requirements.md 9.1〜9.5、9.7 のチェック項目をすべて満たす
  - _Requirements: 9.1, 9.2, 9.3, 9.4, 9.5, 9.7_

## Implementation Notes
- WSL のコマンドは Git Bash から `bash -lc '...'` で渡すと `$?` 等が崩れる。スクリプトファイルに書き `MSYS_NO_PATHCONV=1 wsl -d Ubuntu -- bash <script>` で実行する。
- Makefile: テストは `TEST_NAMES` に名前を足し `test/<name>.c` を置くと LIB_SRCS とリンクされる。test_scenarios は popen で `./codexion` を起動するため LIB_SRCS のリンクは不要(5.1 でリンク対象を分けるか判断)。
- ログ出力は printf 禁止。`log_line_locked`(log_mtx 保持前提、write 1回/行)を使う(decisions.md 2026-10-19)。
- dongle_take が false を返したら(停止)、そのコーダーは二度と dongle_take を呼ばず終了処理へ進む(停止時の要求は列に残るため、再度呼ぶと容量2の列が溢れる)。
- クールダウン待ち中の待機者が停止に即応するかはモニターの全ドングル broadcast に依存する。モニターは sim_stop 後に必ず全ドングルを broadcast する。
- edf の key は d->mtx を取る前に state_mtx で読む(ロックを重ねない)。
- sim_destroy は sim_init 成功後に1回だけ呼ぶ(sim_init は失敗時に自分で後始末する。2回呼ぶと log_mtx を二重破棄)。
- simulation.c の wake_dongles と monitor.c の wake_all_dongles は同じ処理(dongle.c が Norm の5関数上限のため共通化していない)。
- cc は書式に % を含まない fprintf を fwrite に置き換える(ホワイトリスト外)。定数文字列は fprintf(stderr, "%s\n", s) で出す。最終確認で nm -u を必ず見る。
