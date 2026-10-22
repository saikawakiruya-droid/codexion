# Requirements Document

## Project Description (Input)
- **誰が困っているか**: 42課題「Codexion」に取り組む学習者(本リポジトリの作者)。予定変更により、必須部分を短期間で完成させる必要がある。
- **現状**: 引数パース・バリデーション(`src/parse_args.c`, `src/arg_error.c`, `codexion.h`, `main.c`)、最小限の `Makefile`、`test/` の parse_args テスト(22ケース)のみ実装済み。シミュレーション本体(スレッド・ドングル同期・スケジューラ・モニター・終了処理)は未実装。既存の要件整理・設計決定は `docs/requirements_spec.md`, `docs/decisions.md`, `docs/tickets.md` にある。
- **何を変えるか**: C/pthread で必須部分を完成させる。N人のコーダーがN個のUSBドングルを円環で共有し、compile(2ドングル保持)→debug→refactor を繰り返す。burnout 監視モニタースレッド(10ms以内のログ)、`dongle_cooldown`、`fifo`/`edf` スケジューラ(自前ヒープの優先度付きキュー)、ログ直列化、終了条件(全員が規定回数コンパイル or burnout)、全リソース解放、42 Norm 準拠、README(英語版 `README.md` + 日本語版 `README.ja.md`)。

## Introduction
`codexion` は、円環状に座った N 人のコーダーが N 個の USB ドングルを共有し、コンパイル(ドングル2個を保持)→デバッグ→リファクタリングを繰り返す並行処理シミュレーションである。本仕様は 42 課題「Codexion」(Version 1.5)の必須部分を満たす実行ファイル・Makefile・README を対象とする。原典は `docs/translation_ja.md`、既存の決定は `docs/decisions.md` を正とする。

> **改訂(2026-10-22)**: 上の Project Description は仕様作成時(2026-10-18)の状況である。2026-10-22 に、課題文だけから作り直した実装(`feature/codexion_scratch`)を本流にした(`docs/decisions.md` 2026-10-22)。本書の受け入れ基準は、課題文と作り直し版の実装(`src/`, `include/`, `Makefile`, `README.md`, `test/`)に合わせて書き直した。以前の実装(案A: ドングルを1本ずつ、奇数偶数逆順で取る)を前提にした基準は削除した。記録済みの決定と実装が食い違う箇所は、該当基準の直後に **[要確認]** として明記した。

## Boundary Context
- **In scope**: 8引数の受付と検証、コーダーのライフサイクル、ドングルの取得・解放・クールダウン、`fifo`/`edf` による各ドングルの裁定、開始ゲートと初期要求の投入、バーンアウト検出、ログ出力、2種類の停止条件、全資源の解放、Makefile、README(英・日)、`test/` 配下の独立したテストスイート。
- **Out of scope**: ボーナス部分(課題PDFに記載なし)、`_bonus` ファイル・`bonus` ルール、42標準ヘッダの挿入(ユーザーが拡張機能で行う)、GUI・可視化、出力先そのものが遅い環境(WSL2 の `/mnt/c` 上のファイルなど)での時間精度の保証(README に注意書きを置く。要件 9.4)。
- **Adjacent expectations**: 評価環境は Linux(`cc`、pthread、`norminette` が利用可能。`valgrind` は環境による)を想定する。ビルド・検証は WSL Ubuntu 等の Linux 環境で行う。ログの出力先は端末・パイプ・ローカルファイルシステム(ext4 等)を想定する。

## Requirements

### Requirement 1: 引数の受付と検証
**Objective:** As a 評価者, I want 不正な引数でシミュレーションが起動せず、その理由が分かること, so that 課題の入力ルールが守られていることを確認できる

#### Acceptance Criteria
1. If 引数の個数が8個でない, the Codexion program shall 使い方を含む1行のエラー(`Error: invalid arguments (usage: ...)`)を標準エラーに出力し、シミュレーションを開始せずに終了コード1で終了する
2. If 数値引数のいずれかが、空文字である・数字(`0`〜`9`)以外の文字を含む(符号 `+`/`-`、前後の空白、小数点、`0x` などの表記を含む)・`int` の範囲を超える, the Codexion program shall 1.1 と同じ1行のエラーを標準エラーに出力し、シミュレーションを開始せずに終了コード1で終了する
   - **[要確認]** 先頭の `+`(例: `+4`)は、`docs/decisions.md` 2026-09-10 決定4 では「許容」と決めていたが、作り直し版の実装(`src/setup/parse.c`)・README・テスト(`test/test_args.sh`)は拒否する。本書は実装に合わせて拒否と記載した。
3. If `number_of_coders` が0である, the Codexion program shall 1.1 と同じ1行のエラーを標準エラーに出力し、シミュレーションを開始せずに終了コード1で終了する
4. If `scheduler` が小文字の `fifo` または `edf` と完全一致しない, the Codexion program shall 1.1 と同じ1行のエラーを標準エラーに出力し、シミュレーションを開始せずに終了コード1で終了する
5. When `number_of_coders` 以外の数値引数(`time_to_burnout`・`time_to_compile`・`time_to_debug`・`time_to_refactor`・`number_of_compiles_required`・`dongle_cooldown`)に0が与えられた, the Codexion program shall その値を有効な入力として受け付ける(0 のときの挙動は 5.6・7.2 を参照)
6. When 数値引数に先頭の0を含む数字列(例: `004`)が与えられた, the Codexion program shall それを10進数として受け付ける
7. If 引数が不正である, the Codexion program shall 標準出力に何も出力せず、標準エラーにはちょうど1行だけ出力する

### Requirement 2: コーダーのライフサイクル
**Objective:** As a 評価者, I want 各コーダーが課題どおりの順序で状態を遷移すること, so that シミュレーションの正しさをログから確認できる

#### Acceptance Criteria
1. The Codexion program shall `1` から `number_of_coders` までの番号を持つコーダーを、それぞれ1つのスレッド(`pthread_create`)として動かす
2. When シミュレーションが開始する, the Codexion program shall 全スレッドの生成を終えてから開始時刻を記録し、全コーダーを同時に動かし始める(各コーダーの最終コンパイル開始時刻の初期値は、この開始時刻とする)
3. When コーダーが2個のドングルを保持した, the Codexion program shall そのコーダーのコンパイルを開始し、`time_to_compile` ミリ秒の間ドングル2個を保持し続ける
4. When コンパイルが `time_to_compile` ミリ秒経過した, the Codexion program shall そのコーダーの `is debugging` を出力してからドングル2個をテーブルに戻し、デバッグを開始する
5. When デバッグが `time_to_debug` ミリ秒経過した, the Codexion program shall そのコーダーのリファクタリングを開始する
6. When リファクタリングが `time_to_refactor` ミリ秒経過した, the Codexion program shall そのコーダーに直ちに次のドングル要求を出させる
7. The Codexion program shall 1人のコーダーにコンパイル・デバッグ・リファクタリングのうち2つ以上を同時に行わせない
8. While コーダーが `number_of_compiles_required` 回のコンパイルを完了済みで、シミュレーションが継続している, the Codexion program shall そのコーダーのサイクルを継続させる

### Requirement 3: ドングルの配置・取得・クールダウン
**Objective:** As a 評価者, I want ドングルが重複取得されず、デッドロックせず、クールダウンが守られること, so that 資源共有の正しさを確認できる

#### Acceptance Criteria
1. The Codexion program shall `number_of_coders` 個のドングルを用意し、各コーダーの左右に、隣接コーダー(コーダー1とコーダー `number_of_coders` は隣同士)と共有するドングルを1個ずつ配置する
2. Where `number_of_coders` が1である, the Codexion program shall ドングルを1個だけ用意する
3. The Codexion program shall 各ドングルの状態を、そのドングル専用の mutex で保護し、1個のドングルを同時に2人以上のコーダーに保持させない
4. The Codexion program shall コーダーに2個のドングルを同時に(両方のドングルの mutex を持った1つの臨界区間で)取得させ、1個だけ保持したままもう1個を待たせない
5. When コーダーがドングルを要求する, the Codexion program shall そのコーダーの要求を、同じ優先度で左右両方のドングルの待ち行列に登録してから取得を試みさせる
6. When ドングルが解放された, the Codexion program shall そのドングルを解放時刻から `dongle_cooldown` ミリ秒が経過するまでどのコーダーにも取得させない
7. If 全コーダーが同時にドングルを要求した, the Codexion program shall 全コーダーが待ち続けて停止する状態(デッドロック)に陥らない
8. Where `number_of_coders` が1である, the Codexion program shall そのコーダーに1個のドングルを取得させて `has taken a dongle` を1行出力し、2個目は得られないまま `time_to_burnout` の経過で burnout させる
   - **[要確認]** 1人ケースで `has taken a dongle` を出すかは未決(`docs/conversation_log/2026-10-22/01_single_coder_dongle.md`)。2人以上は2個同時取得なので、モデルに合わせるなら「何も取らずに burnout」になる。本書は現在の実装(`src/thread/coder.c` の `lone_coder`)どおり1行出す形で記載した。

### Requirement 4: スケジューリング(各ドングルによる裁定)
**Objective:** As a 評価者, I want 同じドングルへの競合が指定ポリシーで決定的に裁定され、edf で飢餓が起きないこと, so that 公平性とライブネスを確認できる

#### Acceptance Criteria
1. The Codexion program shall 各ドングルを、そのドングルの待ち行列の先頭の要求にだけ与え、それも「テーブル上にある(誰も保持していない) かつ クールダウン明け」のときに限る(先頭でないコーダーは、自分の2個のドングルが空いていても待つ)
2. While `scheduler` が `fifo` である, the Codexion program shall 要求の優先度を、要求を登録した時点で全体共通の通し番号から取った到着番号とし、番号の小さい(先に到着した)要求を先にする
3. While `scheduler` が `edf` である, the Codexion program shall 要求の優先度を `last_compile_start + time_to_burnout`(未コンパイルのコーダーはシミュレーション開始時刻 + `time_to_burnout`、内部はマイクロ秒精度)とし、期限の早い要求を先にする
4. If `edf` で期限が同一の要求が複数ある, the Codexion program shall コーダーごとに固定の順位(奇数番号のコーダーが先、同じ偶奇の中では番号の小さい方。例: 5人なら 1, 3, 5, 2, 4)で優先する
   - **[要確認]** `docs/decisions.md` 2026-10-19「requirements 確定時の決定」1 は、同点を「到着順 → コーダー番号の小さい方」と決めている。作り直し版は到着順を使わず固定順位で決める(理由: `docs/research/2026-10-21_failure-analysis.md` §2・§3。素の番号順では直列化して burnout する)。本書は実装に合わせた。決定記録の更新が必要。
5. When シミュレーションを開始する, the Codexion program shall 全コーダーの最初の要求を、スレッドを動かし始める前にメインスレッドが 4.4 の順位順に登録する(`fifo` の到着番号もこの順になる)
6. The Codexion program shall 同じ要求の集合に対して常に同じ裁定結果を返す(優先度と順位による全順序を用い、乱数を用いない)
7. While `scheduler` が `edf` でパラメータが実現可能である, the Codexion program shall 特定のコーダーがドングルを回してもらえない飢餓によって burnout しないようにする(原文: "no coder should be starved of dongles and burn out under edf, provided the parameters are feasible"。**実現可能** = 理論上 burnout しない時間割が存在すること(`docs/decisions.md` 2026-10-21)。目安: `time_to_burnout > max(k × (time_to_compile + dongle_cooldown), time_to_compile + time_to_debug + time_to_refactor)`、k は偶数人数なら2、奇数人数なら3。確認には奇数人数・休憩がコンパイルと等しい・余裕が小さい組み合わせを含める。例: `3 700 200 100 100 15 0 edf`、`5 800 200 100 100 20 0 edf`、`7 800 200 100 100 15 0 edf`、`4 410 200 100 100 20 0 edf`、`2 410 200 0 0 10 0 edf`、`200 800 200 200 200 3 0 edf`)
8. The Codexion program shall 待ち行列の順序付けに、標準ライブラリを使わない自前実装の優先度付きキュー(二分ヒープ)を用いる

### Requirement 5: バーンアウト検出
**Objective:** As a 評価者, I want バーンアウトが正確に検出・報告されること, so that 停止タイミングの精度を確認できる

#### Acceptance Criteria
1. If コーダーが最後のコンパイル開始時刻(未コンパイルならシミュレーション開始時刻)から `time_to_burnout` ミリ秒を超えて次のコンパイルを開始していない, the Codexion program shall そのコーダーを burnout と判定する(コンパイル開始時刻は `is compiling` を出力した時刻とする)
2. When burnout が発生した, the Codexion program shall 実際の burnout 時刻から10ミリ秒以内に `<timestamp> <X> burned out` を出力する(出力先が端末・パイプ・ローカルファイルの場合)
3. The Codexion program shall コーダーとは独立したモニタースレッドで burnout を検出する
4. When burnout を検出した, the Codexion program shall シミュレーションを停止する
5. If 複数のコーダーがほぼ同時に burnout 条件を満たした, the Codexion program shall `burned out` ログを1行だけ出力する
6. If モニターが burnout を判定する直前に、そのコーダーが `is compiling` を出力していた, the Codexion program shall そのコーダーをその期限について burnout と報告しない(ログに「コンパイル開始の後に、同じ期限で burned out」が現れない)
7. Where `time_to_burnout` が0である, the Codexion program shall 開始直後にいずれかのコーダーを burnout とし、`burned out` を最終行として出力する

### Requirement 6: ログ出力
**Objective:** As a 評価者, I want ログが課題の形式どおりで混在しないこと, so that 自動・目視で検証できる

#### Acceptance Criteria
1. The Codexion program shall 状態変化を `<timestamp_in_ms> <X> has taken a dongle` / `is compiling` / `is debugging` / `is refactoring` / `burned out` の5形式のみで標準出力に出力する(`timestamp_in_ms` はシミュレーション開始からの経過ミリ秒(切り捨て)、`X` は1始まりのコーダー番号)
2. The Codexion program shall ログを1つの mutex で直列化し、1行(または 6.3 のまとまり)を1回の `write()` で出力して、1行の中に2つ以上のメッセージを混在させない
3. When コーダーがコンパイルを開始する, the Codexion program shall そのコーダーの `has taken a dongle` 2行と `is compiling` 1行を、同じタイムスタンプで、この順に、1回の `write()` で出力する
4. The Codexion program shall 出力されるタイムスタンプを行の出力順に対して単調非減少にする(時刻は直列化用 mutex の中で取得する)
5. When シミュレーションが停止した, the Codexion program shall それ以降の状態ログを一切出力しない(burnout 時は `burned out` が最終行となり、全員達成時も終了メッセージを出さない)
6. The Codexion program shall 標準入出力ライブラリのバッファを使わずに出力し、出力先がパイプやファイルでも各行を出力した時点で届ける
7. The Codexion program shall 隣接コーダーの `has taken a dongle` を、そのドングルを使っていたコーダーの `is debugging` より前に出力しない

### Requirement 7: 停止条件と終了
**Objective:** As a 評価者, I want シミュレーションが規定の条件で停止し正常に終了すること, so that 停止判定とクリーンな終了を確認できる

#### Acceptance Criteria
1. When 全コーダーのコンパイル完了回数がそれぞれ `number_of_compiles_required` 以上になった, the Codexion program shall シミュレーションを停止する(コンパイル回数はコンパイル完了後、ドングルをテーブルに戻した時点で数える)
2. Where `number_of_compiles_required` が0である, the Codexion program shall 状態ログを1行も出力せずにシミュレーションを終了し、終了コード0で終了する
3. When シミュレーションが停止した, the Codexion program shall 待機中・作業中(コンパイル・デバッグ・リファクタリングの時間待ちを含む)のすべてのコーダーに停止を通知して終了処理に入らせ、すべてのスレッドの終了を待ってからプロセスを終了する
4. When シミュレーションが停止した, the Codexion program shall 確保したメモリと同期資源(mutex・条件変数)をすべて解放してから終了する
5. When シミュレーションが実行された(burnout・全員達成のどちらで停止した場合も), the Codexion program shall 終了コード0で終了する
6. If スレッドの生成・メモリ確保・同期資源の初期化に失敗した, the Codexion program shall クラッシュせずに既に確保した資源を解放し、標準エラーに1行のエラーを出力して終了コード1で終了する

### Requirement 8: 提出物の制約と品質
**Objective:** As a 評価者, I want 提出物が42の共通ルールと課題の制約を満たすこと, so that 0点要因なく評価できる

#### Acceptance Criteria
1. The Codexion program shall `cc -Wall -Wextra -Werror -pthread` で警告なくビルドできる
2. The Makefile shall `$(NAME)`(`codexion`)・`all`・`clean`・`fclean`・`re` ルールを持ち、変更がなければ再リンクしない
3. The Codexion program shall グローバル変数を使わない
4. The Codexion program shall 課題のホワイトリスト(`pthread_*`, `gettimeofday`, `clock_gettime`, `usleep`, `write`, `malloc`, `free`, `printf`, `fprintf`, `strcmp`, `strlen`, `atoi`, `memset`)以外の外部関数を使わない
5. The Codexion program shall セグメンテーション違反・バスエラー・二重解放などで異常終了しない
6. The Codexion program shall メモリリークを起こさない(`valgrind --leak-check=full` または LeakSanitizer で確保済みブロックのリークが0)
7. The Codexion program shall データ競合を起こさない(ThreadSanitizer または helgrind で競合報告が0)
8. The Codexion program shall 提出対象の `.c`/`.h` で norminette のエラーを `INVALID_HEADER` 以外0にする

### Requirement 9: README とテスト
**Objective:** As a 評価者・学習者, I want 設計と同期の仕組みが文書化されテストで確認できること, so that 防御(Recode含む)で説明できる

#### Acceptance Criteria
1. The README.md shall 英語で書かれ、1行目にイタリックで `This project has been created as part of the 42 curriculum by <login>` を持つ
2. The README.md shall Description・Instructions・Resources(AI の利用箇所と用途を含む)・Blocking cases handled・Thread synchronization mechanisms の各セクションを持つ
3. The README.md shall Blocking cases handled でデッドロック(Coffman 条件)・飢餓・クールダウン・バーンアウト検出精度・ログ直列化への対処を説明し、Thread synchronization mechanisms で使用した同期プリミティブ(独自のイベントを含む)と、ドングル・ログ・モニター状態への競合防止の具体例を説明する
4. The README.md shall 課題が決めていない入力ルール(0 の扱い、拒否する表記、エラー表示、終了コード、1人ケース)と、出力先が遅い環境での注意(ログの書き込み待ちが全スレッドを遅らせうること)を記載する
5. The README.ja.md shall README.md と同じ内容を日本語で提供する
6. The test suite shall プロジェクト本体の Makefile から独立した `test/`(独自の Makefile、bash と awk のスクリプト)に置かれ、引数検証・挙動(1人ケース、パイプ越しの出力、開始順、スケジューラ順、burnout 最終行、全員達成)・ログの汎用検証(形式、単調性、状態遷移、重複保持なし、クールダウン、burnout 精度)・ライブネス(実現可能/不可能なケースの反復)・サニタイザ(ASan/LSan/UBSan、TSan)を自動で検証できる
   - **[要確認]** `docs/decisions.md` 2026-10-19「design 確定時の決定」3 は「テストは C のみ」と決めていたが、作り直し版のテストは bash + awk で書かれている。本書は実装に合わせた。
7. The test suite shall `test/README.md` と `test/README.ja.md` に実行方法と各ファイルの確認内容を記載する
