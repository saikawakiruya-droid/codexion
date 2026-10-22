# Requirements Document

## Project Description (Input)
- **誰が困っているか**: 42課題「Codexion」に取り組む学習者(本リポジトリの作者)。予定変更により、必須部分を短期間で完成させる必要がある。
- **現状**: 引数パース・バリデーション(`src/parse_args.c`, `src/arg_error.c`, `codexion.h`, `main.c`)、最小限の `Makefile`、`test/` の parse_args テスト(22ケース)のみ実装済み。シミュレーション本体(スレッド・ドングル同期・スケジューラ・モニター・終了処理)は未実装。既存の要件整理・設計決定は `docs/requirements_spec.md`, `docs/decisions.md`, `docs/tickets.md` にある。
- **何を変えるか**: C/pthread で必須部分を完成させる。N人のコーダーがN個のUSBドングルを円環で共有し、compile(2ドングル保持)→debug→refactor を繰り返す。burnout 監視モニタースレッド(10ms以内のログ)、`dongle_cooldown`、`fifo`/`edf` スケジューラ(自前ヒープの優先度付きキュー)、ログ直列化、終了条件(全員が規定回数コンパイル or burnout)、全リソース解放、42 Norm 準拠、README(英語版 `README.md` + 日本語版 `README.ja.md`)。

## Introduction
`codexion` は、円環状に座った N 人のコーダーが N 個の USB ドングルを共有し、コンパイル(ドングル2個を保持)→デバッグ→リファクタリングを繰り返す並行処理シミュレーションである。本仕様は 42 課題「Codexion」(Version 1.5)の必須部分を満たす実行ファイル・Makefile・README を対象とする。原典は `docs/translation_ja.md`、既存の決定は `docs/decisions.md` を正とする。

## Boundary Context
- **In scope**: 8引数の受付と検証(実装済み部分の維持)、コーダーのライフサイクル、ドングルの取得・解放・クールダウン、`fifo`/`edf` による裁定、バーンアウト検出、ログ出力、2種類の停止条件、全資源の解放、Makefile、README(英・日)、`test/` 配下のテスト。
- **Out of scope**: ボーナス部分(課題PDFに記載なし)、`_bonus` ファイル・`bonus` ルール、42標準ヘッダの挿入(ユーザーが拡張機能で行う)、GUI・可視化。
- **Adjacent expectations**: 評価環境は Linux(`cc`、pthread、`valgrind`、`norminette` が利用可能)を想定する。ビルド・検証は WSL Ubuntu 等の Linux 環境で行う。

## Requirements

### Requirement 1: 引数の受付と検証
**Objective:** As a 評価者, I want 不正な引数でシミュレーションが起動しないこと, so that 課題の入力ルールが守られていることを確認できる

#### Acceptance Criteria
1. When 引数の個数が8個でない状態で起動された, the Codexion program shall 使い方を標準エラーに出力し、シミュレーションを開始せずに非0の終了コードで終了する
2. If 数値引数のいずれかが負数・非整数・`int` の範囲外・空文字である, the Codexion program shall シミュレーションを開始せずに非0の終了コードで終了する
3. If `number_of_coders`・`time_to_burnout`・`number_of_compiles_required` のいずれかが0である, the Codexion program shall シミュレーションを開始せずに非0の終了コードで終了する
4. If `scheduler` が小文字の `fifo` または `edf` と完全一致しない, the Codexion program shall シミュレーションを開始せずに非0の終了コードで終了する
5. When `time_to_compile`・`time_to_debug`・`time_to_refactor`・`dongle_cooldown` に0が与えられた, the Codexion program shall その値を有効な入力として受け付ける
6. If 引数が不正である, the Codexion program shall 状態ログを1行も出力しない
7. The Codexion program shall 既存の引数検証ルール(`docs/decisions.md` 2026-09-10 決定1〜8)と同じ受理・拒否結果を保つ

### Requirement 2: コーダーのライフサイクル
**Objective:** As a 評価者, I want 各コーダーが課題どおりの順序で状態を遷移すること, so that シミュレーションの正しさをログから確認できる

#### Acceptance Criteria
1. The Codexion program shall `1` から `number_of_coders` までの番号を持つコーダーを、それぞれ独立した並行実行単位として動かす
2. When コーダーが2個のドングルを保持した, the Codexion program shall そのコーダーのコンパイルを開始し、`time_to_compile` ミリ秒の間ドングル2個を保持し続ける
3. When コンパイルが `time_to_compile` ミリ秒経過した, the Codexion program shall そのコーダーのドングル2個を解放し、デバッグを開始する
4. When デバッグが `time_to_debug` ミリ秒経過した, the Codexion program shall そのコーダーのリファクタリングを開始する
5. When リファクタリングが `time_to_refactor` ミリ秒経過した, the Codexion program shall そのコーダーに直ちにドングルの取得を試みさせる
6. The Codexion program shall 1人のコーダーにコンパイル・デバッグ・リファクタリングのうち2つ以上を同時に行わせない
7. While コーダーが `number_of_compiles_required` 回のコンパイルを完了済みで、シミュレーションが継続している, the Codexion program shall そのコーダーのサイクルを継続させる

### Requirement 3: ドングルの配置・取得・クールダウン
**Objective:** As a 評価者, I want ドングルが重複取得されずクールダウンが守られること, so that 資源共有の正しさを確認できる

#### Acceptance Criteria
1. The Codexion program shall `number_of_coders` 個のドングルを用意し、コーダー N の左右に隣接コーダー(コーダー1とコーダー `number_of_coders` は隣同士)と共有するドングルを1個ずつ配置する
2. Where `number_of_coders` が1である, the Codexion program shall ドングルを1個だけ用意する
3. The Codexion program shall 1個のドングルを同時に2人以上のコーダーに保持させない
4. When ドングルが解放された, the Codexion program shall そのドングルを解放時刻から `dongle_cooldown` ミリ秒が経過するまでどのコーダーにも取得させない
5. When コーダーがドングルを1個取得した, the Codexion program shall その時点で `has taken a dongle` ログを1行出力する
6. The Codexion program shall 各コーダーにドングルを1個ずつ、決まった順序(奇数番号のコーダーは左→右、偶数番号のコーダーは右→左)で取得させる
7. If 全コーダーが同時にドングルを要求した, the Codexion program shall 全コーダーが待ち続けて停止する状態(デッドロック)に陥らない
8. Where `number_of_coders` が1である, the Codexion program shall そのコーダーに1個のドングルを取得させ(`has taken a dongle` を1行出力)、2個目を得られないまま `time_to_burnout` 経過で burnout させる

### Requirement 4: スケジューリング(裁定)
**Objective:** As a 評価者, I want 同じドングルへの競合が指定ポリシーで決定的に裁定されること, so that 公平性とライブネスを確認できる

#### Acceptance Criteria
1. While `scheduler` が `fifo` である, when 複数のコーダーが同じドングルを待っている, the Codexion program shall 要求が先に到着したコーダーにドングルを与える
2. While `scheduler` が `edf` である, when 複数のコーダーが同じドングルを待っている, the Codexion program shall `last_compile_start + time_to_burnout`(未コンパイルのコーダーはシミュレーション開始時刻 + `time_to_burnout`)が最も早いコーダーにドングルを与える
3. If `edf` で期限が同一のコーダーが複数いる, the Codexion program shall 要求の到着が早いコーダーを優先し、到着順も同一ならコーダー番号の小さいコーダーを優先する
4. The Codexion program shall 同じ入力状態に対して常に同じ裁定結果を返す(乱数を用いない)
5. While `scheduler` が `edf` でパラメータが実現可能である, the Codexion program shall 各ドングルが待っているコーダーのうち burnout 期限の最も早い者に渡すことで、特定のコーダーがドングルを回してもらえない飢餓によって burnout しないようにする(原文: "no coder should be starved of dongles and burn out under edf, provided the parameters are feasible"。実現可能 = 理論上 burnout しない時間割が存在すること。目安: time_to_burnout > max(k×(compile+cooldown), compile+debug+refactor)、k は偶数人数なら2・奇数人数なら3。奇数人数・休憩がコンパイルと等しい・余裕が小さい組み合わせも含めて確認する。例: `3 700 200 100 100 15 0 edf`、`5 800 200 100 100 20 0 edf`、`6 610 200 100 100 10 0 edf`、`200 800 200 200 200 3 0 edf`)
6. The Codexion program shall 待ち行列の順序付けに、標準ライブラリの優先度付きキューを使わない自前実装の優先度付きキュー(ヒープ)を用いる

### Requirement 5: バーンアウト検出
**Objective:** As a 評価者, I want バーンアウトが正確に検出・報告されること, so that 停止タイミングの精度を確認できる

#### Acceptance Criteria
1. If コーダーが最後のコンパイル開始時刻(未コンパイルならシミュレーション開始時刻)から `time_to_burnout` ミリ秒以内に次のコンパイルを開始しなかった, the Codexion program shall そのコーダーを burnout と判定する
2. When burnout が発生した, the Codexion program shall 実際の burnout 時刻から10ミリ秒以内に `<timestamp> <X> burned out` を出力する
3. The Codexion program shall コーダーとは独立したモニターの実行単位で burnout を検出する
4. When burnout を検出した, the Codexion program shall シミュレーションを停止する
5. If 複数のコーダーがほぼ同時に burnout 条件を満たした, the Codexion program shall `burned out` ログを1行だけ出力する

### Requirement 6: ログ出力
**Objective:** As a 評価者, I want ログが課題の形式どおりで混在しないこと, so that 自動・目視で検証できる

#### Acceptance Criteria
1. The Codexion program shall 状態変化を `<timestamp_in_ms> <X> has taken a dongle` / `is compiling` / `is debugging` / `is refactoring` / `burned out` の5形式のみで標準出力に出力する(`timestamp_in_ms` はシミュレーション開始からの経過ミリ秒、`X` は1始まりのコーダー番号)
2. The Codexion program shall 1行の中に2つ以上のメッセージを混在させない
3. When コーダーがコンパイルを開始する, the Codexion program shall その `is compiling` の直前に、そのコーダーの `has taken a dongle` を2行出力済みにする
4. The Codexion program shall 出力されるタイムスタンプを行の出力順に対して単調非減少にする
5. When シミュレーションが停止した, the Codexion program shall それ以降の状態ログを一切出力しない(burnout 時は `burned out` が最終行となり、全員達成時も終了メッセージを出さない)

### Requirement 7: 停止条件と終了
**Objective:** As a 評価者, I want シミュレーションが規定の条件で停止し正常に終了すること, so that 停止判定とクリーンな終了を確認できる

#### Acceptance Criteria
1. When 全コーダーのコンパイル完了回数がそれぞれ `number_of_compiles_required` 以上になった, the Codexion program shall シミュレーションを停止する(コンパイル回数はコンパイル完了時=ドングル解放時に数える)
2. When シミュレーションが停止した, the Codexion program shall 待機中・作業中のすべてのコーダーを停止させ、すべての並行実行単位の終了を待ってからプロセスを終了する
3. When シミュレーションが停止した, the Codexion program shall 確保したメモリと同期資源をすべて解放してから終了する
4. When シミュレーションが停止した, the Codexion program shall 終了コード0で終了する
5. If 並行実行単位の生成やメモリ確保に失敗した, the Codexion program shall クラッシュせずに既に確保した資源を解放し、非0の終了コードで終了する
6. When 停止条件が満たされた, the Codexion program shall 最も長い単一動作(`time_to_compile`・`time_to_debug`・`time_to_refactor` の最大値)を超えて終了を遅らせない

### Requirement 8: 提出物の制約と品質
**Objective:** As a 評価者, I want 提出物が42の共通ルールと課題の制約を満たすこと, so that 0点要因なく評価できる

#### Acceptance Criteria
1. The Codexion program shall `cc -Wall -Wextra -Werror -pthread` で警告なくビルドできる
2. The Makefile shall `$(NAME)`(`codexion`)・`all`・`clean`・`fclean`・`re` ルールを持ち、変更がなければ再リンクしない
3. The Codexion program shall グローバル変数を使わない
4. The Codexion program shall 課題のホワイトリスト(`pthread_*`, `gettimeofday`, `clock_gettime`, `usleep`, `write`, `malloc`, `free`, `printf`, `fprintf`, `strcmp`, `strlen`, `atoi`, `memset`)以外の外部関数を使わない
5. The Codexion program shall セグメンテーション違反・バスエラー・二重解放などで異常終了しない
6. The Codexion program shall メモリリークを起こさない(`valgrind --leak-check=full` で確保済みブロックのリークが0)
7. The Codexion program shall データ競合を起こさない(ThreadSanitizer または helgrind で競合報告が0)
8. The Codexion program shall 提出対象の `.c`/`.h` で norminette のエラーを `INVALID_HEADER` 以外0にする

### Requirement 9: README とテスト
**Objective:** As a 評価者・学習者, I want 設計と同期の仕組みが文書化されテストで確認できること, so that 防御(Recode含む)で説明できる

#### Acceptance Criteria
1. The README.md shall 英語で書かれ、1行目にイタリックで `This project has been created as part of the 42 curriculum by <login>` を持つ
2. The README.md shall Description・Instructions・Resources(AI の利用箇所と用途を含む)・Blocking cases handled・Thread synchronization mechanisms の各セクションを持つ
3. The README.md shall Blocking cases handled でデッドロック(Coffman 条件)・飢餓・クールダウン・バーンアウト検出精度・ログ直列化への対処を説明する
4. The README.md shall Thread synchronization mechanisms で使用した同期プリミティブと、ドングル・ログ・モニター状態への競合防止の具体例を説明する
5. The README.ja.md shall README.md と同じ内容を日本語で提供する
6. The test suite shall プロジェクト本体から分離された `test/` に C で置かれ、引数検証・優先度付きキューの順序付け・シミュレーションの代表シナリオ(1人ケース、burnout、全員達成、停止後ログなし、ログ形式)を自動で検証できる
7. The test suite shall `test/README.md` と `test/README.ja.md` に実行方法を記載する
