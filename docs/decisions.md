# 意思決定記録

## 2026-09-05: EDFのタイブレークルール

**決定**: EDFで複数コーダーのdeadlineが同一の場合、まず**要求到着順**(ドングルを要求した時刻が早い方)を優先する。到着順も同一の場合は**ランダム**に決定する。

**理由**: 要求仕様書(`requirements_spec.md` §4)の通り、EDFは決定論的である必要がある一方、要求到着順まで一致する極端なケースは実運用上ごく稀。到着順優先はEDFの「緊急度優先」という思想と自然に噛み合うため第一基準に採用。それでも一致する場合はどちらを優先しても公平性上問題ないため、実装の単純さを優先しランダムとした。

**検討した代替案**:
- コーダー番号順(常に若い番号を優先): 実装は最も単純だが、番号の小さいコーダーが構造的に有利になり続ける点が気になり不採用。
- 到着順のみで固定(同点時は考慮しない): 到着タイムスタンプの精度次第では再帰的に同じ同点問題が起こりうるため、最終フォールバックとしてランダムを併用することにした。

## 2026-09-05: デッドロック回避方針

**決定**: 案A「資源の取得順序を固定する(奇数偶数戦略)」を採用する。各ドングルに一意なIDを振り、全コーダーが必ず番号の小さいドングルから先に取得する(円環上、最後の1人だけ取得順が非対称になる)。

**理由**: Coffmanの4条件のうち、相互排除・非横取りは課題要件上崩せない制約であるため、崩せる余地がある「循環待機」を資源取得順序の固定により構造的に排除するのが最もシンプルかつ実装・説明コストが低いと判断した。

**検討した代替案**:
- 案B(All-or-nothing一括取得): Hold and Wait自体を排除できデッドロックへの耐性はより強いが、2つのドングルの状態を同時に確認・更新する必要があり実装が複雑になる(mutex同士のロック順序も別途固定が必要)。今回は学習段階でまず単純な案Aから着手する判断とした。

**注記**: 案Aは循環待機(Coffman条件4)のみを解消し、保持と待機(条件2)は残る。そのため starvation(飢餓)対策は別途スケジューラ(上記EDFタイブレークルール含む)側で担保する必要がある。デッドロック防止とstarvation防止は実装・README上で明確に書き分けること。

**関連**: [implementation_plan.md](./implementation_plan.md) §5(レビュー観点)

## 2026-09-05: エラー処理の出力方針(実装時デバッグ用途と最終提出版の切り分け)

**決定**: エラーメッセージの具体的な文言・出力形式は課題側の要求事項に含まれないため、正式な「本番挙動」としては規定しない。ただし実装段階では、引数バリデーション等が正しく機能しているか確認するため、フラグ付き(タグ付き)のエラーメッセージを標準出力に出す。このデバッグ出力は**最終提出版では削除・無効化**する。

**実装方針(案)**: `#ifdef DEBUG` 等のコンパイル時ガードでエラーメッセージ出力を囲み、Makefileに `make debug`(`-DDEBUG` 付与)のような開発用ターゲットを用意する。`make`/`all`(通常ビルド、提出版)では `DEBUG` が定義されず、デバッグ出力は一切コンパイルされない。実行時フラグ(環境変数や追加引数)での切り替えは、課題側が「8引数固定・全て必須」と規定しているため採用しない。

**理由**:
- 課題(要件仕様書§9)には「クラッシュ厳禁・不正引数の拒否」以外、エラー処理の具体的な出力形式の指定がないため、独自のデバッグ用フォーマットを一時的に使うこと自体は問題ない。
- 一方で、最終提出版に検証用のノイズが残ると、README・ログ仕様(要件仕様書§5)で要求される出力フォーマットとの混同や、Norm/採点上の不要な出力とみなされるリスクがあるため、最終版では確実に取り除く。
- コンパイル時ガードを選んだ理由は、引数の個数・順序が固定されている(実行時フラグを追加引数として増やすと仕様違反になる)ため。

**検討した代替案**:
- デバッグ出力を最終版でも残す: 実装は単純だが、課題側の要求にない出力が本番動作に混じることを避けたいため不採用。
- 実行時フラグ(環境変数等)で切り替え: 引数仕様(8引数固定)を壊さない点は良いが、環境変数はテスト実行時に見落としやすく、Deepthought/ピア評価環境での再現性に不安があるため不採用。

**次のアクション**: T02(Makefile作成)時に `debug` ターゲットの設計を、T03/T04(引数パース・バリデーション)時に `#ifdef DEBUG` ガードの具体的な使い方を決める。

## 2026-09-05: 引数バリデーションの実装方針(数値チェック・0の扱い・エラー時終了タイミング・scheduler比較)

**決定**:
1. 数値チェックは `atoi` に丸投げせず、**独自の文字列バリデーション関数を実装**する(`atoi`は変換のみに使い、事前に文字列が正しい整数表記か検証する)。
2. 各引数で0を許容するかどうかは**項目ごとに個別判断**する(一律ルールにしない)。
3. 不正な引数は**最初に見つかった時点で即エラー終了**する(全件チェックして一括report、はしない)。
4. `scheduler` は小文字化してから `strcmp` にかける(**大文字小文字を区別しない**)。

**理由**:
- `atoi` は非数値の末尾を無視して部分変換してしまう(`"5abc"` → `5`)、`int` の範囲を超えると未定義動作になる、といった弱点があり、「非整数は拒否」「クラッシュ厳禁」という課題要件を満たすには`atoi`の戻り値だけに頼れないと判明したため、事前検証を自前実装することにした。
- 0の可否は引数ごとに意味が異なる(例: `dongle_cooldown=0` はクールダウンなしとして自然に成立するが、`number_of_coders=0` はコーダー不在で成立しない)ため、一律の可否ルールより項目ごとの判断が実態に合う。
- 課題原文にエラー時の網羅report要否の指定はなく、実装の単純さを優先し即時終了とした。
- `scheduler` の大文字小文字区別も課題原文に明記がなく、ユーザビリティを優先し区別しない方針とした。

**各引数の0の扱い(実装時の参考、確定ではなく都度確認)**:

| 引数 | 0を許容するか(案) | 理由 |
|---|---|---|
| `number_of_coders` | 不可 | コーダー0人は成立しない |
| `time_to_burnout` | 不可 | 0だと開始直後に必ず即burnoutし意味を成さない |
| `time_to_compile` | 要検討 | 0でもログ上は成立しうるが、極端なタイミング競合の温床になりうる |
| `time_to_debug` | 要検討 | 同上 |
| `time_to_refactor` | 要検討 | 同上 |
| `number_of_compiles_required` | 不可(推奨) | 0だと開始直後に終了条件を満たし、テストとしての意味が薄い |
| `dongle_cooldown` | 可 | クールダウンなしは自然な設定値 |

T03/T04着手時に、上記「要検討」の3項目について最終決定し本表を確定させる。

**検討した代替案**:
- 全項目一律で0を拒否: 実装は単純だが `dongle_cooldown=0`(クールダウンなし)という自然な設定ができなくなるため不採用。
- 不正引数を全件検出してからまとめてreport: ユーザーフレンドリーだが実装コストが上がるため、学習目的の本課題では見送り。

## 2026-09-10: 引数パース(berse.c)の実装確定事項

`docs/research/2026-09-08_args-parsing-conditions.md` §5 の Q1〜Q7 をユーザー判断で確定し、
`src/berse.c` を実装。あわせて `codection.h`(共通ヘッダ、下記 9)へプロトタイプを追加し、
`main.c` を接続した。WSL の `cc -Wall -Wextra -Werror -I.` で通常/`-DDEBUG` 両ビルド + リンク成功、
正常系・異常系13ケースの挙動を確認済み。

**決定**:

1. **パース関数のシグネチャ**: `bool berse(char **argv, t_config *config)`。
   `true` = 全引数正当 / `false` = 不正あり。`exit` 不使用のため `main` が戻り値で終了判断する。
   単体パーサ(数値検証・scheduler検証)は `berse.c` 内の `static` ヘルパに分離。
   → 旧ドラフトの `perse(char*, int, t_config*)` / `berse(char**, t_config*)` の2シグネチャ案は破棄。
   - **個数チェック(`argc == 9`)は `main` が持つ**。引数の並びは仕様で固定(argv[1]=number_of_coders
     … argv[8]=scheduler)なので、位置判定に `argc` は不要。`berse` は「呼び出し側が9個を保証」を
     前提に固定インデックス `argv[1..8]` を読む。当初 `argc` を引数に取っていたが 2026-09-10 に除去。

2. **scheduler の大文字小文字(研究メモ Q4 / 2026-09-05「引数バリデーション」決定4 の変更)**:
   **完全一致・小文字のみ許容**(`strcmp(s,"fifo")` / `strcmp(s,"edf")` の2択)に変更する。
   - 理由: 課題本文 第V章「値は `fifo` か `edf` のいずれか**厳密に一致**しなければならない」に忠実。
     ホワイトリストに `tolower`/`strcasecmp` が無く手動小文字化はコスト増。実装が `strcmp` 2回で済む。
   - **これは 2026-09-05 の決定4(「小文字化してから比較・大文字小文字を区別しない」)を上書きする。**

3. **`time_to_compile` / `time_to_debug` / `time_to_refactor` の 0 許容(研究メモ Q1)**:
   **0 を許容**する(`>= 0`)。
   - 課題本文(翻訳 第V章)は個別フィールドに「正の整数」を要求しておらず、拒否対象は
     「負の数・非整数・`fifo`/`edf`以外」のみ。0 はいずれにも当たらない。
   - **要フォロー**: `docs/requirements_spec.md` §2 の表はこの3項目を「正の整数であること」と
     記載しており、本決定と食い違う。原典(PDF)に合わせて「0以上の整数」に緩める必要がある。
     → ユーザー確認のうえ requirements_spec.md §2 を更新する。

4. **数値文字列の厳格さ(研究メモ Q3)**: **先頭 `+` は許容**(`"+5"` → 5)。
   それ以外(`-`、前後空白、小数点、`0x`/`1e` 形式、数字以外の混入、空文字、`"+"` 単体)は拒否。
   `INT_MAX` 超過はオーバーフローとして拒否(`long long` に桁ごと積算し都度 `> INT_MAX` 判定)。
   先頭ゼロ(`"007"`, `"0"`)は形式として許容し、値の可否は各項目の最小値チェックで判断。

5. **各引数の最小値(研究メモ §3.3「要決定」の確定 / Q2・Q5)**:

   | 引数 | 最小値 | 上限 |
   |---|---|---|
   | `number_of_coders` | 1 | `INT_MAX`(実行時のスレッド生成失敗で扱う。パースでは明示上限を設けない = Q5) |
   | `time_to_burnout` | 1 | `INT_MAX` |
   | `time_to_compile` | 0 | `INT_MAX` |
   | `time_to_debug` | 0 | `INT_MAX` |
   | `time_to_refactor` | 0 | `INT_MAX` |
   | `number_of_compiles_required` | 1 | `INT_MAX`(Q2: 0 は拒否) |
   | `dongle_cooldown` | 0 | `INT_MAX` |

6. **エラー出力(2026-09-05「エラー処理の出力方針」の適用)**: `berse.c` の全エラーメッセージは
   `#ifdef DEBUG` ガード内の `report_error()` に集約。通常ビルドでは本文を持たない実体に置き換わり、
   提出版は完全無音。個数不足/超過も同じ経路で `false` を返す。

7. **エラー時の終了タイミング(2026-09-05 決定3 の踏襲)**: 最初に見つかった不正で即 `false` を返す。
   処理順は `main` で個数(`argc == 9`)→ `berse` 内で 数値7個(形式→最小値)→ scheduler。

8. **1人コーダー(`number_of_coders = 1`)**: パースは通す(研究メモ §6)。実行時に必ず burnout する
   自明ケースだが入力としては正当。`berse.c` では弾かない。

9. **ヘッダの一元化(ユーザー指示 2026-09-10)**: `codexion_define.h` を廃止し、共通宣言
   (`enum e_scheduler` / `t_config` / `berse()` プロトタイプ)を `codection.h` に集約。以後、共通ヘッダは
   `codection.h` 1本。壊れていた旧 `codexion_define.h` の修正内容は `docs/bugs.md` 2026-09-10 参照。
   ビルドは `src/*.c` のコンパイルに `-I.`(ルート)が必要 → Makefile(T02)に反映する。
   - 引数レイアウトのマクロも `codection.h` に集約: `N_NUMERIC 7`(数値引数の個数)、
     `IDX_SCHEDULER 8`(scheduler の argv インデックス)、`ARGC_EXPECTED 9`(= argv[0] 込みの個数、
     `main` の `argc` チェック用)。`main.c` の `9` 直書きは `ARGC_EXPECTED` に置換済み。

**検討した代替案**:
- scheduler を大小無視のまま維持: 2026-09-05 決定の継続だが、課題本文「厳密に一致」と `tolower` 不在に
  反するため変更。
- 3つの `time_*` を `>= 1` 必須: タイミング競合を避けられるが、原典が要求しておらず過剰制約と判断。

## 2026-09-11: ファイル名・識別子を課題名 `codexion` 系へ統一(ユーザー指示)

`docs/research/2026-09-08_args-parsing-conditions.md` §末尾の表(`codection.h`/`src/berse.c` の表記ゆれ)
で保留していた確認事項をユーザーに確認し、確定した。

**決定**:

1. `codection.h` → `codexion.h` にリネーム。インクルードガードも `CODECTION_H` → `CODEXION_H`。
2. `src/berse.c` → `src/parse_args.c` にリネーム。関数 `berse()` → `parse_args()`。
   シグネチャ・実装ロジックは変更なし(`bool parse_args(char **argv, t_config *config)`)。
3. `main.c` / `src/arg_error.c` の `#include "codection.h"` を `#include "codexion.h"` に、
   `main.c` の呼び出しを `parse_args(argv, &config)` に更新。
4. WSL の `cc -Wall -Wextra -Werror -pthread -I.` でリンクまで成功することを確認済み(norminette再チェックは未実施、次回着手時に確認)。
5. プロジェクトディレクトリ名 `works/cordection` 自体のリネームは、現在の作業ディレクトリ・
   `CLAUDE.md` の所在と重なるため保留。別途ユーザー確認のうえ実施する。

**理由**: `berse`/`codection` は過去の決定(2026-09-10)で確定させた名称だったが、課題のプログラム名
`codexion`(要件仕様書§1・§6.2)との表記ゆれが `docs/research/2026-09-08_args-parsing-conditions.md`
で指摘済みのまま保留になっていた。ユーザーに確認したところ、課題名に統一する意図であることが判明したため、
本セッションで改名した。旧名称を参照する過去の `docs/bugs.md`・`docs/decisions.md` の既存エントリ・
`docs/research/*.md` は、当時の実際のファイル状態を記録した履歴であるため書き換えていない。

## 2026-09-11: norminette 対応(ユーザー指示で導入・チェック)

`docs/research/2026-09-10_norminette-check.md` の指摘を受けて確定した事項。

**決定**:

1. **`report_error` を `src/arg_error.c` に分離(案B採用)**: `#ifdef DEBUG` / `#else` で1関数を
   2通り定義する書き方は、42 Norm 上 (a) 二重定義が2関数とカウントされ 1ファイル5関数上限を超える
   (b) 関数形式マクロ化は `MACRO_FUNC_FORBIDDEN` で不可 (c) 関数本体内 `#ifdef` は `PREPOC_ONLY_GLOBAL`
   で不可、の3重に抵触するため単一ファイルでは書けないと判明。**別ファイル `src/arg_error.c` に
   `bool arg_fail(const char *what, const char *got)` を置き、ファイル単位で `#ifdef DEBUG` 二重定義**
   する形に変更(ファイルが違えば関数カウントは互いに影響しない)。`codection.h` にプロトタイプを追加。
   - あわせて `berse.c` 側の `name[N_NUMERIC]`(引数名の配列、メッセージ用)を削除。`#ifdef` 経由で
     未参照になると `-Werror=unused-variable` になるため、診断メッセージは「どの引数か」ではなく
     不正だった値そのものを出す形に変更(`arg_fail("numeric argument", argv[i+1])` など)。
   - `berse.c` は 4関数(`parse_uint` / `check_numeric` / `check_scheduler` / `berse`)に。

2. **main.c の usage メッセージは残す(複数行 fprintf に分割)**: `argc != ARGC_EXPECTED` 時の usage は
   正当なプログラム挙動とみなし、`#ifdef DEBUG` ガードの対象外とする(2026-09-05 決定はバリデーション
   エラーの診断メッセージが対象で、usage はそれとは別、と整理)。1行196桁だった文字列は
   `print_usage()` として分離し、`fprintf` を4回に分けて各行80桁以内に収めた。

3. **42 ヘッダはユーザーが挿入**: `codection.h` / `main.c` / `src/berse.c` / `src/arg_error.c` は
   いずれも `INVALID_HEADER`(42標準の11行ヘッダ未挿入)の状態で残っている。ユーザーが VS Code
   「42 Header」拡張で各自挿入する方針のため、Claude 側では追加しない。

**検証結果**: 上記適用後、4ファイルとも norminette のエラーは `INVALID_HEADER` のみ(他は解消)。
`cc -Wall -Wextra -Werror -I.` の通常/`-DDEBUG` 両ビルドが成功し、有効/無効な入力の組み合わせで
想定どおりの exit code・メッセージを確認済み。

**検討した代替案**:
- 案A(berse.c から DEBUG 診断を削除): 最小構成になるが、診断出力を残したいというユーザー希望により不採用。
- usage を `#ifdef DEBUG` ガード: 提出版で usage も消えてしまい、通常の誤用時に何も出ないのは
  ユーザビリティ上望ましくないと判断し不採用。
- 先頭 `+` を拒否: コードは1分岐減るが、`atoi` の挙動(先頭 `+` 受理)との整合と実害の無さから許容。

## 2026-09-30: `test/` の新設と Makefile 作成(T02 前倒し)

ユーザー指示で `parse_args()` のテスト環境を整備した。あわせて、この時点でまだ存在しなかった
プロジェクトルートの `Makefile`(T02)を最小限作成した(`make test` を成立させるために必須のため)。

**決定**:

1. **テストは `test/` に分離**(`cc_space/CLAUDE.md` テスト方針)。`test/test_parse_args.c` は
   `main.c` をリンクせず `src/parse_args.c` / `src/arg_error.c` に直接リンクする独立バイナリ。
   norminette のチェック対象・42採点対象には含めない。
2. **テーブル駆動方式**: 1ケース = `{ラベル, argv[9], 期待するbool, 期待するt_config}`。
   成功ケースは戻り値だけでなく `t_config` の全フィールドも突き合わせる。
3. **カバー範囲は22ケース**(正常系6 + 異常系16)。数値の形式チェック・各項目の最小値・
   scheduler の完全一致など、`docs/decisions.md` 2026-09-10/2026-09-11 で確定した仕様の
   分岐を一通り網羅(詳細は `test/README.md` 参照)。
4. **`make test` は `-DDEBUG` なしでビルド**: テスト側で期待値/実測値を出力するため、
   `arg_fail()` の診断メッセージが無くても失敗原因は分かる。stdout(テスト結果)と
   stderr(診断)のバッファリング差でログが読みにくくなるのも避けられる。診断を見たい
   場合は README 記載の手動コマンドで `-DDEBUG` 付きビルドする。
5. **Makefile は最小限の T02 相当を前倒しで作成**: `NAME`/`all`/`clean`/`fclean`/`re`
   (requirements_spec.md §6.2)に加え、`debug`(`-DDEBUG` 付き、`fclean` してから
   ビルドし直すことでフラグ混在を防ぐ)と `test` ターゲットを追加。`-I.` を全コンパイルに付与。

**検証結果**: `make` / `make test`(22/22 pass)/ `make debug` / `make clean` / `make fclean` /
`make re` を実プロジェクトディレクトリで実行し、いずれも想定どおり動作を確認。

**検討した代替案**:
- テストを `src/` 内や `main.c` に混在させる: ビルド成果物と採点対象に混じるため不採用。
- `make test` を `-DDEBUG` 付きでビルド: 診断は出るが stdout/stderr の混在で出力が読みにくくなる
  ケースがあったため、通常ビルドをデフォルトにし手動オプションとして残した。
- Makefile 作成を T02 として別途ユーザー確認を待つ: `make test` の要求上ビルドの土台が必須のため、
  最小限(該当ターゲットのみ)を今回作成し、本格的な拡張(ボーナス対応等)は改めてT02として扱う。

## 2026-10-19: 方針変更 — 実装をClaude(kiro経由のサブエージェント)が担当

**決定**: ユーザー指示により、`CLAUDE.md`「厳守ルール」(指示があるまでコードを書かない)を
本件(Codexion必須部分の全実装)について解除する。CLAUDE.md本体は変更しない。

- 進め方: kiro の spec ワークフロー(requirements → design → tasks)で仕様を固め、
  実装はフェーズごとにサブエージェントへ委譲し、kiro-review / kiro-verify-completion で検証する。
- 詳細な設計判断は都度ユーザーに確認する。
- 仕様は `cordection/.kiro/specs/codexion/` に置く(テンプレートは `cc_space/.kiro/settings` からコピー)。
- git: D: (SSD) 未接続のため `works/cordection` で `git init`。`main`(提出物のみ)/`develop`(docs含む)、
  feature ブランチ運用。作者は GitHub noreply をローカル設定。
- フェーズ完了ごとに結果を報告し、許可を得てから `develop` にマージする。
- ビルド環境(WSL / Docker)が使えない間は仕様書フェーズまでで止める(ユーザー判断)。

**理由**: ユーザーの予定変更。学習目的よりも完成を優先する。
**注意**: 評価時のRecode対応のため、実装意図は decisions.md と README で説明可能な状態にしておく。

**検討した代替案**: CLAUDE.md の厳守ルール自体を書き換える案 → 本件限りの解除とし不採用。

## 2026-10-19: requirements 確定時の決定(kiro spec `codexion`)

**決定**:
1. **EDF のタイブレークを「到着順 → コーダー番号の小さい方」に変更**(2026-09-05 決定「到着順 → ランダム」を上書き)。
   - 理由: 課題本文は「完全に決定論的な EDF」を要求しており、ランダムはこれに反する。`rand` 系もホワイトリスト外。
2. **`number_of_compiles_required` はコンパイル完了時(time_to_compile 経過・ドングル返却時)に数える**。
   - 代替案: 開始時(`is compiling`)に数える → コンパイル途中で停止するため不採用。
3. **停止後はログを一切出さない**。burnout 時は `burned out` が最終行。全員達成時も終了メッセージを出さない。
   - 代替案: 正常終了時に独自の完了メッセージ → 課題のログ形式外のため不採用。
4. **ドングル取得は案A(片方ずつ、番号の小さいドングルから)を維持**(2026-09-05 決定を再確認)。
   - 1人ケース: ドングル1個を取って `has taken a dongle` を1行出し、2個目は得られず `time_to_burnout` で burnout。
   - 検討した代替案: 案B(左右両方に予約し、両方そろったら同時取得)。Hold and Wait が無くなりデッドロック・
     飢餓の説明が容易だが、ユーザー判断で案Aを維持(課題のログ例に近い、処理が単純)。

## 2026-10-19: design 確定時の決定(kiro spec `codexion`)

**決定**:
1. **ドングルの取得順 = 奇数偶数逆順**: コーダー k の左 = ドングル k-1、右 = ドングル k % n。
   奇数番号は 左→右、偶数番号は 右→左 の順に1個ずつ取る。2026-09-05 決定(案A)の「番号の小さい方から」の
   具体的な順序をこれに置き換える(案Aの「取得順の固定で循環待機を崩す」方針は同じ)。
   - 理由: 隣接コーダー間の共有ドングルが「両者の1個目」か「両者の2個目」のどちらかになり、
     全員が1個ずつ保持して輪になる状態が作れない。番号順より開始直後の並列性が高い(偶数人なら半数が即コンパイル)。
2. **待ち行列には1個ずつ並ぶ**: 1個目の列に並んで取得してから、2個目の列に並ぶ。到着番号は各列に並んだ時点で
   そのドングルの通し番号を取る。EDF の期限は並んだ時点の `last_compile_start + time_to_burnout`。
   - 検討した代替案: 要求時に両方の列へ予約 → 予約が保持と同じ働きをし、2人で即デッドロックする反例があり不採用。
     要求時の整理券で2個目にも並ぶ案 → ユーザー判断で不採用(単純さ優先)。
3. **テストは C のみ**: 単体テスト(parse_args, heap)に加え、`codexion` を実行してログを検査する
   C のシナリオテストを `test/` に置く(提出対象外なので `popen` 等ホワイトリスト外の関数も使用可)。
4. **ディレクトリ整理**: `codexion.h` → `include/codexion.h`、`main.c` → `src/main.c`。`-Iinclude`。

## 2026-10-19: ログ出力は printf ではなく write 1回/行

**決定**: ログ1行を `"<ts> <id> <msg>\n"` としてローカルバッファに組み立て、`write(1, buf, len)` を1回だけ呼ぶ。
`log_mtx` 保持前提の `log_line_locked()`(`src/log_line.c`)を設け、`log_state` とモニターの `burned out` 出力で共用する。

**理由**: stdout がパイプやファイルのとき `printf` は全バッファリングになり、`fflush` はホワイトリスト外。
`| grep` や `timeout` での実行時に、ログが実時刻に出ない・kill 時に失われる。これでは「burned out を10ms以内に表示」(要件 5.2)を
読み手側から保証できない。`write` なら出力が即座に、行単位で不可分に届く。

**検討した代替案**: printf のまま(パイプ時に要件違反)。`setvbuf` でバッファを切る(ホワイトリスト外)。

## 2026-10-19: ドングル取得を案B(両方そろったら同時取得)に変更 — 案A を上書き

**決定**: 最終検証で要件 4.5(EDF ライブネス)未達が判明したため(bugs.md 2026-10-19)、ユーザー判断で案B に変更する。
1. 要求時に「整理券」`{key, seq, coder_id}` を1枚発行し、左右両方のドングルの列に同じ券で並ぶ。
   key は edf なら `last_compile_start + time_to_burnout`、fifo なら 0。**seq は全体で1本の通し番号**(`t_sim.next_seq`、log_mtx で保護)。
2. 「両方の列で先頭 かつ 両方とも空き かつ 両方ともクールダウン明け」になったら2個同時に取得し、両方の列から券を外す。
   1個だけ保持して待つことはない(保持と待機を排除)。ログ `has taken a dongle` は取得時に2行続けて出す。
3. 2つのドングル mutex は、番号の小さいドングル → 大きいドングルの固定順でロックする(mutex 同士のデッドロック防止)。
   ロック順は「dongle(小) → dongle(大) → log → state」。待機は番号の小さいドングルの cond で上限1ms(クールダウン中は明け時刻まで)。
4. 奇数偶数逆順は不要になるため廃止(`first` = 番号の小さいドングル、`second` = 大きいドングル)。
5. 1人のとき: ドングルは1個しかなく2個そろわないため、`has taken a dongle` を出さずに `time_to_burnout` で burnout する(要件 3.8 を変更)。

**理由**:
- 券の優先順位 (key, seq, coder_id) が全体で一貫した全順序になる。いま待っている中で最優先の券は、必ず自分の両方の列で先頭になり、ドングルが空くのを待つだけで取得できる。
  そのため待ちの循環(デッドロック)が起きない。EDF では期限の早い人が両方の列で優先されるので、「2個目の列で先着者に負ける」飢餓がなくなる。
- 以前の反例(要求時に両方へ予約するとデッドロック)は「1個目を保持したまま2個目の予約を待つ」組み合わせが原因で、同時取得なら起きない。
- seq をドングルごとにすると、3人の輪で A<B、B<C、C<A という食い違いが起こり得るため、全体で1本にする。

**検討した代替案**: 案Aのまま、1個目を取る前に2個目の列も確認する改良(複雑さは案Bと同程度で、保持と待機が残る)。
要件 4.5 の「実現可能」の範囲を狭める(評価で指摘されるリスク)。

## 2026-10-20: 案B の押さえルールを「両隣より優先の人だけ」に修正、裁定 mutex を導入

**背景**: 案B(先頭の整理券がドングルを押さえる)を実装したところ、押さえが連鎖して同時に1人しかコンパイルできず、
`5 1000 200 200 200 7 0 edf` でも burnout した(実装担当の報告、bugs.md 2026-10-19 の続き)。

**決定**(ユーザー判断):
1. 整理券がドングルを押さえる(他人に取らせない)のは、その券の持ち主が**自分の両方の列で先頭**のとき(= 待っている両隣より優先)だけ。
   それ以外の券は押さえない。
2. コーダー C が2個を取得できる条件: 両方とも空き かつ 両方クールダウン明け かつ、C の各ドングルの列の先頭が「C 自身」または「押さえていない人」。
3. 列・整理券・取得判定は、全体で1本の**裁定 mutex** `t_sim.arb_mtx` と `t_sim.arb_cond` で守る。整理券番号 `next_seq` も arb_mtx で守る。
   各ドングルの状態(`holder`, `available_at`)は従来どおりドングル自身の `mtx` で守り、arb_mtx を持ったまま更新する。
   ロック順: arb_mtx → dongle mtx(番号順) → log_mtx → state_mtx。待機は arb_cond の timedwait(1ms またはクールダウン明けまで)。
   解放時とモニターの停止時は arb_cond を broadcast する。

**理由**:
- いちばん優先の券(edf なら期限が最も近い)は必ず両隣より優先なので、両方を押さえられ、使用中の人のコンパイル終了とクールダウン明けで必ず取得できる(飢餓なし)。
- 押さえる人同士は隣り合わない(隣同士なら一方が負けている)ので、押さえが連鎖しない。空いたドングルは押さえていない人が使えるので、並列性が保たれる。
- 判定に隣の人の列まで見る必要があり、ドングル mutex を最大4個ロックするより、裁定 mutex 1本の方が単純で説明しやすい。判定は一瞬なので直列化の影響は小さい。

**検討した代替案**: ドングル mutex を最大4個、番号順にロックして判定する(mutex を増やさずに済むが実装と Norm 対応が複雑)。
案A に戻して要件 4.5 の範囲を狭める。

## 2026-10-20: 案B を撤回し案A に戻す — 要件 4.5 の解釈を原文に合わせて修正

**決定**(ユーザー確認済み): 2026-10-19/20 の案B(両方同時取得・裁定 mutex)を撤回し、実装済みの案A(ドングルごとの待ち行列、
奇数偶数逆順で1個ずつ取得)に戻す。案B の未コミット作業は破棄し、案B の仕様変更コミットは打ち消した(この記録と、上の案B の2エントリは履歴として残す)。

**理由**: 課題原文を読み直した結果、前提を取り違えていた。
- 原文は「`scheduler`: The arbitration policy used by **dongles** to decide who gets them」「the **dongle** must grant access according to scheduler」で、
  裁定の主体は各ドングル(ドングルごとの待ち行列)。ログ例もドングルを1個ずつ取っている。案A がこの想定どおりで、案B は想定から外れていた。
- 要件 4.5 の原文は「no coder should be **starved of dongles** and burn out under edf, provided the parameters are feasible」。
  求められているのは、edf で各ドングルが期限の近い者を優先して飢餓を防ぐことで、最終検証が独自に選んだ際どいパラメータ
  (`6 610 200 100 100` など)で理論上最適な並列度を出すことまでは求めていない。これを要件と取り違えたのが案B の発端。
- requirements.md 4.5 を原文どおりの表現に修正し、確認には評価で一般的な現実的パラメータを使う。

**教訓**: 検証担当が出した「要件未達」は、課題原文の文言と照らしてから設計変更に進む。

## 2026-10-20: 不正引数のエラー表示と 0 の扱いを変更(課題文のみの監査を受けて)

**決定**(ユーザー判断):
1. 値が不正な引数でも、**通常ビルドで stderr に1行のエラー**を出す(例: `Error: invalid argument: FIFO`)。終了コードは1のまま。
   2026-09-05 / 09-11 の「診断は DEBUG ビルドのみ」を上書きする。
2. `time_to_burnout = 0` と `number_of_compiles_required = 0` を**エラーにしない**(2026-09-10 決定5 の最小値を変更。最小値は coders=1、それ以外はすべて 0)。
   - `time_to_burnout = 0`: 開始直後に burnout し、`0 <id> burned out` が最終行になる。
   - `number_of_compiles_required = 0`: 全員が「0回以上コンパイル済み」を満たすため、スレッドを起動せずログなしで終了コード0。

**理由**: 課題が拒否対象に挙げているのは「負の数・非整数・fifo/edf 以外」だけで、0 を拒否するのは独自の制限になる。
エラー表示がないと、評価者には「拒否されたのか落ちたのか」が分かりにくい。

## 2026-10-21: 失敗原因の分析結果と要件 4.5 の再修正

**決定**:
1. 2026-10-20 に requirements.md 4.5 へ加えた「理論上最適な並列度での無 burnout までは求めない」を**取り消す**。
   「実現可能」は理論上 burnout しない時間割が存在すること、と定義し直す。確認には奇数人数・休憩=コンパイル・小さい余裕を含める。
   2026-10-20「案B を撤回し案A に戻す」の理由のうち、4.5 の解釈に関する部分は誤りだった(課題文だけを渡した監査で、案A が実現可能な条件で飢餓を起こすことが確認された)。
2. 課題文だけを渡してゼロから作り直した `feature/codexion_scratch` が、独立監査の20ケース × 10回ですべて burnout 0。
   以前の実装(案A・案B)が失敗した原因と、作り直しのどの要素がそれを防いでいるかを `docs/research/2026-10-21_failure-analysis.md` にまとめた。
   要素を1つずつ外した実験は計算モデルによる結果で、実機での確認は SSD 接続後に行う。

**教訓**(詳細は分析記録 §4・§5): 動的な要件(ライブネス)は設計段階で論証と崩す条件のテストを用意する。検証で問題が出たら、
設計変更や要件緩和の前に、まず原因を特定する。

## 2026-10-22: 本流を作り直し版(feature/codexion_scratch)に切り替える

**決定**(ユーザー指示): 課題文だけで作り直した `feature/codexion_scratch` を本流とする。`docs/` と `.kiro/` は
`feature/codexion_impl` から移した。`feature/codexion_impl`(案A の実装と経緯)は記録として残す。

**理由**: 独立監査で全ケース合格。以前の実装(案A)は奇数人数・休憩が短い条件で飢餓を起こす(docs/research/2026-10-21_failure-analysis.md)。
作り直し版の200人ケースの burnout は、ログを WSL の `/mnt/c` に書いたときだけ起きる環境起因の問題で、端末・パイプ出力では 0/30。

**注意**: `.kiro/specs/codexion/` の design.md / tasks.md は案A(以前の実装)を前提に書かれている。作り直し版の設計は README.md
(Blocking cases handled / Thread synchronization mechanisms)にある。仕様書を作り直し版に合わせて更新するかは別途判断する。
未決: 出力負荷を下げる修正(取得2行+compiling を1回の write にまとめる)と、README への出力先の注意書き。

## 2026-10-22: src/ を役割ごとのフォルダに分け、標準ヘッダーを codexion.h に集約

**決定**(ユーザー判断): スレッドの処理を追いやすくするため、src/ を4つに分ける。
`src/thread/`(run.c 起動・開始ゲート・join、coder.c、monitor.c、event.c コーダーごとの待機)、
`src/dongle/`(dongle.c、request.c、acquire.c、heap.c、heap_ops.c)、`src/setup/`(parse.c、init.c)、`src/util/`(time.c、log.c)、
`src/main.c` は直下。各 .c で個別に読み込んでいた標準ヘッダーは `include/codexion.h` にまとめ、各 .c は `#include "codexion.h"` だけにする。

**理由**: スレッドの流れ(起動 → コーダー/モニター → 待機)を1つのフォルダで追えるようにする。42 でよく使われるヘッダー集約の書き方に合わせる。
**検討した代替案**: スレッドだけ分けて他は直下のまま。

## 2026-10-22: 作り直し版をこれまでの決定に合わせる(ユーザー指示)

**決定**:
1. 不正な値の引数: stderr に `Error: invalid argument: <不正だった値>` の1行(2026-10-20 決定1)。引数の個数違いは従来の usage 表示でよい。
2. 先頭の `+` を受け付ける(`+5` → 5。2026-09-10 決定4)。
3. edf の同点は「到着順 → コーダー番号の小さい方」(2026-10-19 決定1)。開始時の要求は、スレッドを動かす前に「奇数番号が先、次に番号順」でまとめて投入するので、開始時の到着順がその順番になる。
   「奇数が先」は同点の決め方ではなく、開始時の投入順の役割になる。
   実機の要素外し実験の版 c(同点=到着順+開始時の一括投入)で、飢餓防止の効果が保たれることを確認済み(failure-analysis §3.1)。
4. テストは C で書く(2026-10-19 design 決定3)。bash+awk のテストを C に置き換える。
5. 1人のとき: 1本取って `has taken a dongle` を1行出し、burnout(2026-10-19 決定4。作り直し版はすでにこの動作)。

## 2026-10-28: 短縮した識別子を省略しない名前に統一する

**決定**(ユーザー指示・範囲もユーザーが選択): `src/` と `include/` の型・構造体メンバー・関数・マクロ・引数・ローカル変数の
短縮名を、省略しない英単語に直す。ループ変数の `i`・`j` と、C で慣習的な `argc`・`argv`・`id` は残す。
ファイル名も `heap_ops.c` → `heap_operations.c`、`log_fmt.c` → `log_format.c` に変える。
- 主な対応: `t_sim` → `t_simulation`(メンバー `sim` → `simulation`)、`t_req` → `t_request`、`mtx` → `mutex`、
  `sim_mtx` → `simulation_mutex`、`seq_mtx` → `sequence_mutex`、`avail_at` → `available_at`、`cap` → `capacity`、
  `seq` → `sequence`、`ev` → `event`、`idx` → `index`、`n_mtx_ok` → `initialized_count`、`req_pool` → `request_pool`
- `t_params` のメンバーは課題の引数名に合わせる(`number_of_coders`、`time_to_burnout`、…、`dongle_cooldown`、`scheduler`)
- 関数: `sim_*` → `simulation_*`(`sim_init` → `simulation_initialize`)、`parse_args` → `parse_arguments`、
  `now_us` → `now_microseconds`、`us_to_ts` → `microseconds_to_timespec`、`pair_ids` → `pair_dongle_ids`、
  `log_fmt_line` → `log_format_line` など。マクロ: `SCHEDULER_FIFO`/`SCHEDULER_EDF`、`MONITOR_PERIOD_MICROSECONDS`
- README・`.kiro/specs`・`implementation_plan.md` の名前も合わせた。`decisions.md`・`bugs.md`・調査記録・会話ログは当時の記録として旧名のまま残す。
- `test/` のテストプログラムは実行ファイルだけを使うので対象外(テスト側の短縮名は今回は直していない)。

**理由**: 読みやすさ。名前から役割が分かるようにする。
**検討した代替案**: 型・メンバー・関数名だけ直してローカル変数は残す / `t_params` のメンバーだけ引数名に合わせる。
**確認**: 警告なしでビルド、norminette は 42 ヘッダー無し以外のエラー 0、`make -C test`(args・behaviour・liveness)と `make -C test sanitize` がすべて合格。

## 2026-10-29: 構造体の定義を include/structs.h に分ける

**決定**(ユーザー指示): 構造体の typedef(`t_request`、`t_heap`、`t_dongle`、`t_event`、`t_params`、`t_coder`、`t_simulation`)を
`include/structs.h` に移す。`include/codexion.h` には標準ヘッダー・定数マクロ・関数プロトタイプを残し、`structs.h` を読み込む。
各 .c は今までどおり `#include "codexion.h"` だけ(2026-10-22 の「ヘッダー集約」は維持)。`structs.h` は単体でも読み込めるよう `<pthread.h>` だけ自分で読み込む。
Makefile の `HEADER` に `structs.h` を追加(テストの Makefile は `include/*.h` を見るので変更不要)。

**理由**: 型の定義とプロトタイプを分けて読みやすくする。
**確認**: 警告なしでビルド、norminette は 42 ヘッダー無し以外のエラー 0、`make -C test` と `make -C test sanitize` がすべて合格。

## 2026-11-01: main.c を直下に、ヘッダーを公開用と内部用に分け、スケジューラを enum + 関数ポインタにする

**決定**(ユーザー指示、分け方とファイル名はユーザーが選択):
1. `src/main.c` をプロジェクト直下の `main.c` に移す。Makefile の `SRCS` は `main.c` と `src/...` をパス付きで並べ、`obj/` に同じ構成で出力する。テストの Makefile も `$(ROOT)/main.c` を加える。
2. ヘッダーを3つにする。
   - `include/codexion.h`: main.c が呼ぶ関数(`parse_arguments`、`simulation_initialize`、`simulation_run`、`simulation_destroy`)の宣言だけ。`codexion_types.h` を読み込む。main.c はこれだけを読み込む。
   - `include/codexion_types.h`(旧 `structs.h`): 型の定義。
   - `include/internal.h`: `src/` の .c が読み込むヘッダー。標準ヘッダー・定数・それ以外の全プロトタイプ。`codexion.h` も読み込む。
   2026-10-22 の「各 .c は `codexion.h` だけ」は、「main.c は `codexion.h`、src/ は `internal.h` だけ」に置き換わる。
3. スケジューラを `t_scheduler` enum(`SCHEDULER_FIFO`、`SCHEDULER_EDF`、`SCHEDULER_COUNT`)にし、優先度の計算を関数ポインタ `t_priority_function` で扱う。
   `src/dongle/priority.c` に `fifo_priority`(到着番号)と `edf_priority`(期限)を置き、`priority_function(scheduler)` が enum を添字にした配列から関数を返す。
   初期化時に `simulation->priority` に入れ、`coder_enqueue` は `simulation->priority(coder, sequence)` を呼ぶだけ(if による分岐をなくした)。
   引数解析も enum を添字にした名前の配列(`names[SCHEDULER_FIFO] = "fifo"`)で照合する。

**理由**: main から見える入口と内部の実装を分ける。スケジューラの追加・切り替えを、分岐ではなく表で扱う。
**検討した代替案**: 内部ヘッダーを src/ のフォルダごとに分ける / main が呼ぶ関数の本体を直下の codexion.c にまとめる。
関数ポインタをグローバル変数の表に置く案は、42 の Norm(グローバル変数の制限)を避けて、関数内のローカル配列にした。
**確認**: 警告なしでビルド、norminette は 42 ヘッダー無し以外のエラー 0(関数ポインタの typedef に合わせて前方宣言の桁を揃えた)、`make -C test` と `make -C test sanitize` がすべて合格。

## 2026-11-01: ソースのコメントは develop 側だけ残して日本語にし、main 側はコメントなしにする

**決定**(ユーザー指示): develop に入れる版(現在の `feature/codexion_scratch`)のソース・ヘッダーのコメントをすべて日本語にした。
ヘッダー内のファイル名だけの見出し(`/* thread/run.c */` など)はそのまま。1行は全角を2桁と数えて80桁以内。
main に入れる版はコメントをすべて取り除く。**main 側の作り方とマージの時期は未決**(main・develop へのマージはユーザーの許可が必要)。

**理由**: (ユーザー指示)提出・公開する main は簡潔にし、学習・開発用の develop には日本語の説明を残す。

## 2026-11-01: main.c のエラーメッセージを codexion.h の define にする

**決定**(ユーザー指示): main.c の関数内に文字列を書かず、`include/codexion.h` の `#define` を渡す。
`ERROR_FORMAT`("Error: %s\n")、`ERROR_INVALID_VALUE_FORMAT`、`EMPTY_VALUE`、`ERROR_INITIALIZATION`、`ERROR_THREAD_CREATION`、`ERROR_USAGE`。
`ERROR_USAGE` は1つの define にまとめ、80桁に収めるためソース上だけ行末の `\`(行の継続)で改行する。出力は従来どおり1行。
**検討した代替案**: enum でエラー番号にする(番号→文字列の表を .c に書くことになるので不採用)/ usage を複数の define に分けて連結する
(他のマクロを参照する define は norminette の PREPROC_CONSTANT エラーになったので不採用)。
**注意**: Norm の文書は複数行マクロを禁止しているが、現行の norminette は行継続した文字列の define をエラーにしない。評価で指摘された場合は、usage を短くするなどで1行にする。

## 2026-11-01: develop・main へマージし、main だけコメントを取り除く

**決定**(ユーザー許可): `feature/codexion_scratch` を develop にマージ(4f148a2)。docs・`.kiro`・`.gitignore` の衝突は作業ブランチの版を採用した
(develop の文書は `feature/codexion_impl` 経由で作業ブランチに引き継がれており、作業ブランチの版が上位互換。マージ結果は作業ブランチと同一)。
続けて develop を main にマージ(99af537)し、main の上でだけ `main.c`・`src/`・`include/` のコメントを取り除いた(55c5b91)。テストのソースは対象外。
usage の define(行継続)は今の形のままにする(ユーザー判断)。

**確認**: コメントを除いた版と develop の版をプリプロセスして比べ、空白以外が一致(コードは同じ)。ビルド・norminette(ヘッダー以外 0)・
`make -C test`・`make -C test sanitize` が main で合格。

**今後の注意**: main だけにコメント削除のコミットがあるので、次に develop を main にマージすると、develop 側でコメントを変えた箇所が衝突する。
その場合は、develop をマージしたあと、同じ手順(`/* ... */` を取り除き、3行以上の空行を1行にし、`{` 直後の空行を消す)でもう一度コメントを除き、
プリプロセス後の一致とテストを確認してからコミットする。

## 2026-11-01: 全員の達成をコーダー自身が判定し、ドングルを返す前に止める

**決定**(ユーザー指示): `log_debugging()`(src/util/log.c)を追加し、`is debugging` の出力と同じ `simulation_mutex` の区間で
`compiles++` を行う。ちょうど必要回数に達したら `finished_count++`(`t_simulation` に追加、`simulation_mutex` で保護)、
全員そろったらその場で `stop = 1`。`compile_debug_refactor` はこれを `coder_release` の**前**に呼ぶ。モニターは burnout だけを見る。
新しい mutex は追加しない。`compiles` はモニターが読まなくなったので、保護を `state_mutex` から `simulation_mutex` に移した。

**理由**: 以前は、最後の組がドングルを返した直後に、すでに達成済みの隣が同じ ms に取得して `is compiling` を出し、
そのあとモニターが停止に気づくため、余分なコンパイルが始まった直後に打ち切られていた(docs/research/2026-11-01_efficiency-check.md)。
**検討した代替案**: 毎回全員の `compiles` を見て回る(1回ごとに全員ぶんの `state_mutex` を取るので不採用)/ 新しい mutex でカウンタを守る(不要)。
**結果**: 余分なコンパイルの打ち切りは 4〜200人の5条件で 0。5人・休憩 400ms の条件で、終了と同じ ms に1人が始めているが、
これは最後の人とドングルを共有しない人が、最後の人のコンパイル中に正当に始めたもの(シミュレーションがまだ終わっていない時点)。
200人の終了は 1628ms → 1609ms。ビルド・norminette・`make -C test`・`make -C test sanitize` 合格。

## 2026-11-01: GitHub の private リポジトリに main と develop を反映する

**決定**(ユーザー選択): リモートが無かったので、GitHub に private リポジトリ `codexion` を新規作成して origin に登録し、
main と develop だけを push した(作業ブランチと以前の実装のブランチは push しない)。デフォルトブランチは main。
push の前に、作業ブランチの最新を develop にマージ(0507f8c)し、develop を main にマージ(1b90843)した。main 側は
2026-11-01 の手順でコメントを消し直し、プリプロセス後のコードが develop と一致すること、ビルド・norminette・全テスト合格を確認した。

**公開前の点検**(cc_space の方針どおり): 作者・コミッターは全件 GitHub の noreply アドレス。コミットメッセージにセッション URL・
メールアドレス・ローカルパスなし。ファイルの履歴にあるローカルパスは伏せ字(`/mnt/c/Users/<user>/...`)だけ。課題 PDF は .gitignore で除外。
**注意**: public にする場合は、docs/ の会話ログ・調査記録もそのまま公開される。その前にもう一度点検する。

## 2026-12-06: 時刻を gettimeofday(µs)から clock_gettime(CLOCK_REALTIME)(ns)に変える

**決定**(ユーザー指示): 内部の時刻をすべてナノ秒(`long long`)にする。取得は `clock_gettime(CLOCK_REALTIME)`。
`now_microseconds` を `now_nanoseconds` に、`microseconds_to_timespec` を `nanoseconds_to_timespec` に改名。
ミリ秒の引数は `NS_PER_MS`(1000000LL)でナノ秒にし、ログの表示だけ `/ NS_PER_MS` でミリ秒に切り捨てる。
モニターの見回り間隔(`usleep` の引数)は µs のまま(`usleep` が µs を取るため)。
符号付き 64bit のナノ秒は 2262 年 4 月まで溢れない(README に記載)。

**理由**: 実スレッドでのシミュレーションなので、環境が返せる最大の分解能を保ちたい。分解能を落とすと、負荷による burnout の
出方やタイミングの揺らぎを観察して原因を調べる、という実スレッドを使う意味が薄れる。`gettimeofday` はカーネルの ns の時刻を
µs に切り捨てて返すので、判定の前に情報が落ちていた。また `pthread_cond_timedwait` の期限は `timespec`(ns)なので、
内部も ns なら期限をそのまま渡せ、変換が単純になる。
時計を `CLOCK_REALTIME` にしたのは、`timedwait` が期限を既定でこの時計で解釈するため。`CLOCK_MONOTONIC` にするには
`pthread_condattr_setclock` が必要だが許可関数にない(docs/research/2026-12-06_timestamp-precision.md の第4節)。
**検討した代替案**: `gettimeofday`(µs)のまま(判定の前に ns を µs に落とす。`gettimeofday` は非推奨)/
`CLOCK_MONOTONIC` + `pthread_condattr_setclock`(許可関数外)/ 単調時計で計測して `timedwait` の期限だけ壁時計で作る(複雑で、待機中の飛びは防げない)。
**残る弱点**: `CLOCK_REALTIME` は NTP や手動変更で飛びうる。これは `gettimeofday` のときと同じで、この変更では変わらない。

## 2026-12-06: コンパイル開始の記録を、ドングルを取る瞬間に移す(取得・last_start・ログを同じ臨界区間で)

**決定**(ユーザー指示): `attempt`(src/dongle/acquire.c)で、両ドングルの mutex に加えて `simulation_mutex` を持ち、
stop の確認 → 取れるかの判定 → 取得(`held = 1`)→ `log_compile_start` までを1つの区間で行う。`log_compile_start` は
mutex を取らず、`now` を1回読んで `last_start` の記録と `has taken a dongle`×2 + `is compiling` の出力(1回の write)に使う。
`compile_debug_refactor` は開始時刻を `coder->last_start` から読む(自分のスレッドだけが書くので競合しない)。
ロック順は 両ドングル mutex → `simulation_mutex` → `state_mutex` で、従来の順序と矛盾しない。

**理由**: 取得とコンパイル開始は同じ瞬間なので、burnout の起点・ログの時刻・compile の終了の基準を1つの時刻にそろえたい。
以前は取得の後、`unlock` と `simulation_mutex` の待ち(他のログ出力で混む)を挟んで時刻を読み直していたため、その分だけ開始が遅れていた。
時刻の読み取りを `simulation_mutex` の内側に保つので、ログの時刻は前後に戻らない(取得時刻を mutex の外で読む案の問題)。
stop の確認と出力が同じ区間なので、stop 後に `is compiling` が出ることもない(以前は取得済みで stop を見てから抜けていた)。
**検討した代替案**: 今のまま(取得とログの間にずれが残る)/ 取得時に mutex の外で時刻を読み、あとでログに使う(ログ時刻が前後しうる)。
**結果**: ビルド(-Wall -Wextra -Werror)・test(args, behaviour, liveness)・sanitize(tsan 含む)合格。200人 edf/fifo と5人 edf を
各3回で、ログの時刻の逆戻りは 0。200人の終了は ~1608ms で変化なし。
**注意**: 2本のドングル mutex を持ったまま write() するようになった。両隣は元々そのドングルを待つので影響は小さい。

## 2026-12-08: develop を main に反映する(提出前の点検のため)

**決定**(ユーザー指示): `develop`(`11993d8`)を `main` にマージ(`0679bc5`)した。手順は 2026-11-01 の記録と同じ。
衝突したソース(`main.c`、`src/`、`include/`)は `develop` の版を採用し、提出物以外(`test/`、`docs/`、`.kiro/`)を消して、
コメントをすべて取り除いた。`docs/pre_submission_checklist.md` だけは `main` に残す(ユーザー許可)。
README は自動でマージでき、1行目の 42 ログイン名は残った。

**確認**: コメントを除いた版と `develop` の版をプリプロセスして比べ、全ファイルで空白以外が一致。コメント除去のスクリプトは、
前回の `main`(55c5b91)を7ファイルでバイト単位まで再現した。`-Wall -Wextra -Werror` でビルドでき、2回目の `make` は再リンクしない。
`make -C test`(args、behaviour、liveness)と `make -C test sanitize` が `main` で合格。`test/` は確認後に消してコミットしていない。
**未確認**: norminette と valgrind はこの環境に無いので実行していない(提出前に 42 の環境で行う)。

## 2026-12-08: ログの write が失敗したら止めて、終了コード 1 にする

**決定**(ユーザー指示): ログの `write` が失敗したら、シミュレーションを止めて終了コード 1 で終わる。
- `src/util/log_write.c` の `log_write_all()` を追加: `write` が途中までしか書かなかったら残りを書き直し、`EINTR` もやり直す。
  0 バイトやほかのエラーなら `false`。
- `write_lines`(log.c)が `false` を受けたら `simulation->write_failed = 1` と `stop = 1` を、`simulation_mutex` を持ったまま立てる。
  ほかのログ関数は `stop` を見て何も出さず、モニターが全コーダーを起こして、全スレッドが終わる。
- `main` が `simulation.write_failed` を見て、stderr に `Error: write failed` を出し、終了コード 1 で終わる。
- `log_write_all` を別ファイルにしたのは、`log.c` が Norm の「1ファイル5関数」を超えるため。

**理由**: ログが出せないシミュレーションは意味がない。以前は失敗を黙って捨てていて、標準出力を閉じても `/dev/full` でも終了コード 0 だった。
**検討した代替案**: 無視して続ける(失敗に気づけない)/ `ft_putstr_fd` 風に1文字ずつ書く(課題は Libft 不可で自作になるうえ、
`write` が1行あたり約25回になる。`simulation_mutex` を持つ時間が伸びて、WSL の `/mnt/c`(1回約 0.4 ms)では1行10 ms 近くかかり burnout の原因になる)。
**限界**: パイプの読み手がいないときの `SIGPIPE` はプロセスごと終了する(シェルでは 141)。`signal` は許可関数にないので防げない。
テスト(`test_edge`)は、この動きが変わらないことだけを記録する。

**確認**: 閉じた標準出力と `/dev/full`、6通りの引数で、終了コード 1 と `Error: write failed` ちょうど1行。修正前のコードでは同じテストが12件失敗した。
境界値(1人・2人・0・`INT_MAX`・`+5`・`007`)、不正引数、メモリ不足(`RLIMIT_AS`)も確認。valgrind(memcheck・helgrind・drd)は 2026-12-08 時点で
エラー 0・リーク 0。norminette は 42 ヘッダ以外のエラー 0。

## 2026-12-08: README を、サブエージェントによる突き合わせの結果で直す

**決定**(ユーザー指示): PDF・README・コードを別々のサブエージェントに読ませ、お互いの報告を突き合わせさせた(結果は NG 0 件)。
README の不一致を直した: `time_to_burnout` = 0 の説明(「compile していないコーダーは」が不正確)、`last_compile_start` → `last_start`。
足した説明: `initialisation failed` / `thread creation failed` / `write failed`、先頭の 0、巨大な `number_of_coders`、
達成後も compile を続けること、burnout の報告遅れ(約 0.5 ms)、write の失敗の扱い、`SIGPIPE`。
