# バグ記録

実装中に発生したバグ・不具合(デッドロック、starvation、ログのインターリーブ、コンパイルエラー等)を、
発生箇所(ファイル:行)とともに記録する。日付・箇所・症状・原因・対応状況をセットで書く。

---

## 2026-09-10: berse.c ドラフトの引数パース実装の不具合(実装置き換えで解消)

`src/berse.c` の初期ドラフトに以下の問題があり、`bool berse(int argc, char **argv, t_config *config)`
への全面書き換えで解消した(`docs/decisions.md` 2026-09-10)。

| # | 箇所 | 症状 | 原因 | 対応 |
|---|---|---|---|---|
| B1 | src/berse.c:3-9 (旧) | `perse()` がどのパスでも `return` せず、本体 `atoi` が呼び出しになっていない | 未実装スタブ。戻り値 `bool` の関数で値を返さない → 未定義動作 | `parse_uint()` static ヘルパとして書き直し。全経路で `true`/`false` を返す |
| B2 | src/berse.c:11 (旧) | ドライバが `argc` を受け取らず、個数チェック(argc==9)ができない | シグネチャに `argc` が無い | 個数チェックは `main` の担当と決定(2026-09-10)。`berse(char **argv, t_config *)` は argv[1..8] を固定インデックスで読む。呼び出し側が 9 個を保証する前提 |
| B3 | src/berse.c:18 (旧) | `while (argv[i] != '\0')` が型不一致(`char *` と `int 0`) | NULL 終端判定を `'\0'` で書いた | 仕様固定の固定回数ループ(`i < N_NUMERIC`)に変更。NULL 終端に依存しない |
| B4 | src/berse.c:19 (旧) | `valid &= (perse(...) == -1)` のロジックが逆。エラー時に `valid` が真になり、かつ真のときエラー表示 | 成功/失敗の規約が未整理(bool と `-1` センチネルの混在) | 全ヘルパを `bool`(true=成功)に統一。1件でも false で即 `return false` |
| B5 | src/berse.c:19-20 (旧) | 全引数を走査してからしか結果が返らない | decisions.md 2026-09-05 決定3「最初の不正で即終了」と不整合 | 個数→数値(形式→最小値)→scheduler の順で最初の不正で即 `return false` |
| B6 | src/berse.c:20 (旧) | エラーメッセージが常時 stderr に出力される | `#ifdef DEBUG` ガードなし。提出版でノイズになる | 全メッセージを `#ifdef DEBUG` 内の `report_error()` に集約。通常ビルドは無音 |

**対応状況**: 解消済み(2026-09-10、`src/berse.c` を実装で置換)。

---

## 2026-09-10: codexion_define.h がコンパイル不能 → 解消(codection.h へ一元化)

| 項目 | 内容 |
|---|---|
| 箇所 | codexion_define.h:3-4, 7, 13-20, 23(旧) |
| 症状 | `#include "codection.h"` する全ファイルがコンパイルエラー。`src/berse.c` も単体ビルド不可 |
| 原因 | (1) `# IFNDEF` / `# DEFINE` / `#ENDIF` はプリプロセッサ指令として認識されない(大文字・スペース)。インクルードガードが機能しない (2) `enum e_scheduler` に `NULL = -1` を定義(`NULL` は `<stddef.h>` のマクロ) (3) `struct` メンバにC++形式の既定値初期化子(`int number_of_coders = -1;` 等)— C では不可 |
| 対応状況 | **解消済み(2026-09-10)**。ユーザー指示で **ヘッダを `codection.h` に一元化**し `codexion_define.h` は削除。ガードを `#ifndef CODECTION_H`、enum は `{ fifo, edf }`(`NULL` 削除)、struct は `typedef struct s_config { ... } t_config;`(初期化子なし、値は `berse()` が全て設定)に修正。`fifo`/`edf` は未接頭辞のまま残置(研究メモ §7 の改名は別途判断。改名時は `src/berse.c` の `check_scheduler()` 2箇所を追随) |

---

## 2026-09-10: berse() のプロトタイプ未宣言 / main.c 未接続 → 解消

| 項目 | 内容 |
|---|---|
| 箇所 | codection.h(プロトタイプなし)、main.c:5(`argc != 2` の雛形のまま、`berse` を呼ばない) |
| 症状 | 現状 `berse()` はどこからも呼ばれず、`main.c` は8引数課題として機能しない |
| 原因 | 地ならし(研究メモ §7)が未実施 |
| 対応状況 | **解消済み(2026-09-10)**。`codection.h` に `bool berse(char **argv, t_config *config);` を追加(`argc` は不要 = B2)。ユーザーが `main.c` を `t_config config;` 宣言 → `argc != 9` → `berse(argv, &config)` の形に修正。WSL の `cc -Wall -Wextra -Werror -I.` で通常/`-DDEBUG` 両ビルド + リンク成功、正常系・異常系13ケースの挙動を確認済み |

### 未解決の軽微な指摘(main.c)

| # | 箇所 | 内容 | 状況 |
|---|---|---|---|
| M1 | main.c | `t_config config;` が未初期化。`berse` 成功時は全フィールド設定されるので実害なしだが `= {0}` か `memset` 推奨 | 未対応(意図的に維持。42 Normは非const変数の宣言時初期化に厳しいため要検証してから対応) |
| M2 | main.c | 引数個数エラーの `fprintf` を DEBUG ガードするか | **解消(2026-09-11)**。decisions.md 2026-09-11 決定2: usageは正当な挙動とみなし常時出力のまま維持、80桁制限のため複数行 `fprintf` に分割 |
| M3 | main.c / 全体 | 行が80桁超、インデントがスペース・`{` 行末。42 Norm 未通過 | **解消(2026-09-11)**。下記「norminette 対応」参照 |
| M4 | ビルド | `#include "codection.h"` はルート基準。`src/*.c` のコンパイルに `-I.` が必要 | **解消(2026-10-19)**。ヘッダを `include/` に移し Makefile は `-Iinclude`(kiro spec codexion タスク 1.1) |

---

## 2026-09-11: norminette 導入・全ファイルの norm 違反 → ほぼ解消(42ヘッダのみ残)

`docs/research/2026-09-10_norminette-check.md` 参照。WSL に `norminette`(GitHubからclone、pip不可のため
バージョン文字列を直書きパッチ)を導入し `codection.h` / `main.c` / `src/berse.c` をチェック。

**主な指摘と対応**:

| 指摘 | 対応 |
|---|---|
| `codection.h`: 84桁コメント | コメントを短縮・分割して解消 |
| `main.c`: スペースインデント、`return 1;`、`) {`、196桁usage行、関数内空行 など約30件 | 全面書き直し(タブ、`return (1);`、`{`を次行、usageを`print_usage()`+4行`fprintf`に分割) |
| `src/berse.c`: `TOO_MANY_FUNCS`(6関数、上限5) | 原因は `report_error` の `#ifdef DEBUG`/`#else` 二重定義。`src/arg_error.c` に分離して解消(decisions.md 2026-09-11 決定1) |
| 全ファイル共通: `INVALID_HEADER`(42標準11行ヘッダ未挿入) | **未対応**。ユーザーが VS Code「42 Header」拡張で挿入する方針(decisions.md 2026-09-11 決定3) |

**検証結果**: `INVALID_HEADER` を除く全エラーが解消。`cc -Wall -Wextra -Werror -I.` 通常/`-DDEBUG`
両ビルド成功、有効/無効な入力パターンで exit code・メッセージとも想定どおり。

**対応状況**: 42ヘッダ挿入待ち(ユーザー対応)。それ以外は解消済み。

---

## 2026-10-19: `nm -u` にホワイトリスト外の `fwrite` が出る → 解消(5.2)

- **箇所**: `src/main.c` `print_usage()`(usage の2〜5行目)
- **症状**: `nm -u src/*.o` に `fwrite` が出る(`src/main.o`)。ソースは `fprintf` しか呼んでいないが、
  評価で `nm` を見られるとホワイトリスト(要件 8.4)外の関数に見える。
- **原因**: `fprintf(stderr, "固定文字列\n")` のように書式に `%` が無い呼び出しを、cc(gcc 15.2、-O0 でも)が
  `fwrite()` に置き換える。
- **対応**: `put_err_line()`(`fprintf(stderr, "%s\n", line)`)を経由させる形に変更。出力内容は同じ。
  変更後 `nm -u` は `fprintf` のみ(通常・`-DDEBUG` 両ビルド)、`make test` 50/50 pass。
- **注意**: `-O2` 等で最適化すると `__fprintf_chk` に置き換わる(Makefile は最適化なしなので該当しない)。

---

## 2026-10-19: 要件 4.5(EDF ライブネス)未達 — 実現可能なパラメータでも burnout する

| 項目 | 内容 |
|---|---|
| 箇所 | src/coder.c(片方ずつ取得)、src/dongle.c(ドングルごとの待ち行列)、src/init.c(奇数偶数逆順) |
| 症状 | `6 610 200 100 100 5 0 edf` で 6/20、`8 610 200 100 100 5 0 edf` で 10/20、`8 700 …` で 6/20 回 burnout(1サイクル 400ms に対し time_to_burnout に 200ms 以上の余裕がある)。fifo でも同様 |
| 原因 | 案A(1個目を持ったまま2個目を待つ)の保持と待機により、待ちが連鎖して隣同士の交互コンパイルが崩れる。EDF の比較は同じドングルの列に並んだ者同士にしか効かず、締切の早いコーダーが2個目の列で先着者に負ける |
| 発見 | kiro-validate-impl(最終検証)で NO-GO |
| 対応状況 | **撤回(2026-10-20)**。課題原文の 4.5 は「ドングル裁定による飢餓の防止」で、際どいパラメータでの理論最適の並列度は求めていなかった(decisions.md 2026-10-20)。案B への作り替えは取り消し、案A を維持。不具合ではなく検証側の解釈の誤り |

---

## 2026-10-20: 奇数人数・休憩が短い条件で EDF でも burnout(要件 4.5 違反)— 原因特定済み、未修正

| 項目 | 内容 |
|---|---|
| 箇所 | src/coder.c take_dongles(1本ずつ順に取得)、src/dongle.c dongle_take / can_take(キューにいる人だけで渡す相手を決める) |
| 症状 | `3 700 200 100 100 15 0 edf` 10/10、`5 800 200 100 100 20 0 edf` 8/10、`7 800 200 100 100 15 0 edf` 5/10 で burnout。fifo でも同様。いずれも実現可能(3人は 1→2→3 の600ms 周期で間に合う) |
| 原因 | 2本目のドングルには1本目を取ってから申し込むため、急ぐ待ち人の申込みが2本目のキューにまだない。ドングルはキューにいる人だけで判断し、空いていれば即座に渡すので、同じミリ秒に休憩から戻った急がない隣人に2本目が渡る。EDF の比較そのものが起きない。引き金は「休憩明け(debug+refactor)と解放(compile)の時刻が同じミリ秒にそろうこと」(休憩210ms なら 0/10)。奇数偶数の取得順・cooldown・monitor は無関係(実験で確認) |
| 発見 | 課題文のみを渡した監査エージェント(2026-10-20)、原因調査は debug サブエージェント(`_tmp/dbg/` に計測版と実験スクリプト) |
| 対応状況 | **このブランチでは未修正**。課題文だけで作り直した `feature/codexion_scratch` では解消済み(両方のキューへ同時に登録してから2本同時に取得+開始時の順位順の一括投入)。分析は docs/research/2026-10-21_failure-analysis.md |
