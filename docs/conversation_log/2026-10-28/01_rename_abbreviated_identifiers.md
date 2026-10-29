# 2026-10-28 01 短縮した名前を省略しない名前に直す

開始: 2026-10-28 深夜

## 依頼
- 「名前について、短縮した名前を修正してください」(コードの編集を明示的に依頼)

## 確認したこと
- 範囲: 構造体・関数・変数すべて(ループ用の i, j は残す)。ファイル名(heap_ops.c, log_fmt.c)も直す。

## 作業の要点
- `include/codexion.h` と `src/` 全ファイルの識別子を書き換え。対応表は `docs/decisions.md` 2026-10-28 を参照。
- 80桁を超える行は折り返し、長い式はローカル変数(`simulation`、`count` など)を置いて短くした。動作は変えていない。
- `Makefile` のファイル名を更新。

## 2026-10-29(日付変更)
- 確認: 警告なしでビルド。norminette(uvx で実行)は 42 ヘッダー無しのエラーだけ(変更前から)。
  `make -C test` と `make -C test sanitize` がすべて合格。
- README(英・日)、`.kiro/specs/codexion/*.md`、`docs/implementation_plan.md` の旧名を新しい名前に更新。
- コミット: コード(refactor)とドキュメント(docs)を分けてコミット。

## 未決事項
- `test/` のテストプログラム内の短縮名(`t_coder_st` など)も直すか
- 42 ヘッダーをいつ付けるか(norminette の INVALID_HEADER)

## 変更したファイル
- `include/codexion.h`、`src/**/*.c`(`src/dongle/heap_operations.c`、`src/util/log_format.c` に改名)、`Makefile`
- `README.md`、`README.ja.md`、`.kiro/specs/codexion/{design,requirements,research,tasks}.md`、`docs/implementation_plan.md`
- `docs/decisions.md`、本ファイル

## 構造体の定義ファイルを分ける(2026-10-29)
- 依頼: 「構造体の定義ファイルは分けてください」
- `include/structs.h` を新規作成し、構造体の typedef をすべて移動。`codexion.h` は標準ヘッダー・定数・プロトタイプと `#include "structs.h"`。
- Makefile の `HEADER` に追加。`.kiro/specs/codexion/design.md` のディレクトリ構成と Types の見出しを更新。決定は `docs/decisions.md` 2026-10-29。
- 確認: ビルド・norminette(ヘッダー以外 0)・全テスト合格。
