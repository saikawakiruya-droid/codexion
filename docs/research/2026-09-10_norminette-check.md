# norminette チェック結果と対応方針

日付: 2026-09-10
対象: `codection.h` / `main.c` / `src/berse.c`
関連: [decisions.md](../decisions.md)(2026-09-10 決定6・9)/ [bugs.md](../bugs.md)

## 0. 環境

- 42 環境に `pip` / `sudo` が無いため、`norminette`(v3.3.60)を GitHub から WSL の `~/norminette` に
  clone し `python3 -m norminette <file>` で実行(`__main__.py` の `version("norminette")` 呼び出しだけ
  パッケージメタデータが無く落ちるのでバージョン文字列を直書きにパッチ)。ランタイム依存なし(pure stdlib)。
- 実行例: `cd ~/norminette && python3 -m norminette /mnt/c/.../cordection/src/berse.c`

## 1. チェック結果(生)

### codection.h — 2種

| エラー | 行 | 内容 |
|---|---|---|
| `INVALID_HEADER` | 1 | 42 ヘッダ(11行の定型コメント)が無い |
| `LINE_TOO_LONG` | 43 | `berse` プロトタイプ前のコメントが 84 桁(上限 80) |

### main.c — 全面的にスタイル未対応(INVALID_HEADER + 約30件)

| 種別 | 例 | 対応 |
|---|---|---|
| `INVALID_HEADER` | line 1 | 42 ヘッダ追加 |
| `SPACE_BEFORE_FUNC` | `int main` | `int` と `main` の間はタブ |
| `TOO_FEW_TAB` / `SPACE_REPLACE_TAB` | 全行 | インデントを**スペース→タブ**に |
| `EMPTY_LINE_FUNCTION` | line 5, 14 | 関数本体内の空行禁止 |
| `VAR_DECL_START_FUNC` | line 6 | 宣言は関数先頭に(空行を挟まない) |
| `NO_SPC_AFR_PAR` | `) {` | `{` は次行に置く(K&R 禁止) |
| `LINE_TOO_LONG` | line 8(196桁) | usage 文字列を分割 or 短縮。**M2 とセットで方針決定**(下記) |
| `RETURN_PARENTHESIS` | `return 1;` | `return (1);` |
| `SPACE_EMPTY_LINE` | line 10, 13 | インデント付き空行の末尾スペース除去 |
| `BRACE_SHOULD_EOL` | line 16 | ファイル末尾 `}` の後に改行 |

### src/berse.c — INVALID_HEADER + 構造エラー

| エラー | 行 | 内容 |
|---|---|---|
| `INVALID_HEADER` | 15 | 42 ヘッダが無い(先頭の説明コメントはヘッダとして無効) |
| `NL_AFTER_PREPROC` | 21, 27 | `#ifdef DEBUG` / `#else` の直後に関数定義が続いている |
| `NEWLINE_PRECEDES_FUNC` | 27 | 関数間に空行が必要 |
| **`TOO_MANY_FUNCS`** | 102 | **1ファイル 5関数まで。現状 6** |

## 2. 根本原因: `report_error` の `#ifdef DEBUG` / `#else` 二重定義

`berse.c` の `report_error()` を DEBUG 版・無音版で2つ定義しているのが norm 上の複合違反:

1. **関数数**: 二重定義は 2関数とカウント → `parse_uint` `check_numeric` `check_scheduler` `berse` と
   合わせて 6 > 5(`TOO_MANY_FUNCS`)。
2. **マクロ化は不可**: 関数形式マクロは `MACRO_FUNC_FORBIDDEN`、非定数 `#define` は `PREPROC_CONSTANT` で禁止。
3. **関数本体内 `#ifdef` も不可**: `PREPOC_ONLY_GLOBAL`(プリプロセッサはグローバルスコープのみ)。

→ 「1関数の中で DEBUG 出力を切り替える」書き方は norm では作れない。

## 3. 対応方針(2案)

### 案A(最小・推奨候補): berse.c から DEBUG 診断を落とす

- `report_error` を廃止。`check_*` は不正時に単に `return (false)`。
- `berse.c` は 4関数、`#ifdef` 無し、norm クリーン。新規ファイル不要。
- **decisions.md 2026-09-05「エラー処理の出力方針」の berse.c 該当分を撤回**(元々「開発補助」であり必須ではない)。
- デバッグ時に引数を目視したい場合は、呼び出し側 `main`(または一時的な printf)で対応。

### 案B(診断を残す): `src/arg_error.c` に分離

- 新規ファイル `src/arg_error.c` に `bool arg_fail(const char *what, const char *got)` を1つ置き、
  **ファイル単位で** `#ifdef DEBUG` / `#else` の二重定義(別ファイルなら 2関数でも上限内)。
- `codection.h` に `bool arg_fail(const char *what, const char *got);` を追加。
- `berse.c` は `arg_fail("numeric argument", argv[i+1])` / `arg_fail("scheduler", s)` を呼ぶ(4関数)。
- **検証済み**: `codection.h` / `berse.c` / `arg_error.c` の3ファイルとも `norminette: OK!`、
  かつ `cc -Wall -Wextra -Werror -I.` の通常/`-DDEBUG` 両ビルド成功。

いずれの案でも `berse.c` は以下も同時に修正:
- 42 ヘッダ追加、先頭の説明コメントは短縮してヘッダの後ろに移動。
- `report_error` 用の `name[N_NUMERIC]` 配列を削除(未使用になると `-Werror=unused-variable`。
  メッセージは「どの数値引数か」ではなく不正値そのものを出す方針に変更)。

## 4. usage メッセージ(main.c line 8)の扱い — M2 と統合で要決定

- 現状: `argc != 9` のとき長い usage 文字列を無条件 `fprintf`(196桁 = `LINE_TOO_LONG`)。
- decisions.md 2026-09-05 は「エラー出力は `#ifdef DEBUG` ガード、提出版は無音」。
- 選択肢:
  1. usage も `#ifdef DEBUG` ガード + 短い文字列に分割(提出版は無音・完全一致)。
  2. usage は「正当なプログラム挙動」とみなして残すが、80桁に収まるよう複数行 `fprintf` に分割。
- → ユーザー判断。決めたら decisions.md に追記。

## 5. 42 ヘッダ

- 3ファイルすべて `INVALID_HEADER`。11行の定型コメント(`By:` / `Created:` / `Updated:` + アスキーアート)が必須。
- norminette は構造を検証(アートの桁揃え含む)。ログイン名・メールの中身は緩め。
- **要ユーザー情報**: 42 ログイン名とメール(例 `<login>@student.42tokyo.jp`)。
  もしくは VS Code「42 Header」拡張(`Alt+Enter` / `Ctrl+Alt+H`)で各自挿入。

## 6. 対応結果(2026-09-11 追記)

ユーザー判断: 案B(`src/arg_error.c` に分離)/ usage は残して複数行分割 / 42ヘッダは拡張で自挿入。
詳細は `docs/decisions.md` 2026-09-11 と `docs/bugs.md` 2026-09-11 参照。

- `src/arg_error.c` を新設し `arg_fail()` を配置。`codection.h` にプロトタイプ追加。
- `src/berse.c` から `report_error` / `name[N_NUMERIC]` を削除、`arg_fail()` を呼ぶ形に変更(4関数)。
- `main.c` を全面書き直し(タブ・`return ()`・ブレース位置・`print_usage()` への usage 分離)。
- 検証: 4ファイルとも norminette のエラーは **`INVALID_HEADER` のみ**に減少(それ以外は解消)。
  `cc -Wall -Wextra -Werror -I.` 通常/`-DDEBUG` 両ビルド成功、複数の有効/無効入力で挙動確認済み。

**残作業**:

1. 42ヘッダ挿入(ユーザーが VS Code「42 Header」拡張で各自)。
2. Makefile(T02)で `-I.` と、`make debug`(`-DDEBUG`)ターゲット。
3. ヘッダ挿入後に全ファイル再 norminette で `OK!` を確認。
