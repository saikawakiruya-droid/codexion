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
| M4 | ビルド | `#include "codection.h"` はルート基準。`src/*.c` のコンパイルに `-I.` が必要 | 未対応。Makefile(T02)着手時に反映 |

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
