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

## 2026-11-01(日付変更)
- 依頼: main.c を直下に / fifo・edf を enum の関数ポインタで / structs.h の改名 / main が呼ぶ関数だけ codexion.h、他は別の include に
  - 確認した結果: 「codexion.h は main 用、他は internal.h に1つ」、型のヘッダーは `codexion_types.h`
  - `main.c` を直下へ、`include/internal.h` を新設、`src/dongle/priority.c`(fifo_priority / edf_priority / priority_function)を追加。
    Makefile と test/Makefile を更新。norminette 対策で前方宣言の桁を関数ポインタの typedef に揃えた。
- 依頼(作業中に追加): 「main のソースのコメントはなくして、develop の方だけ残して日本語にして」
  - develop に入る版(このブランチ)のコメントを全部日本語化。
  - main と develop はどちらも初期取り込み(引数解析のみ)の段階で、このブランチはまだどちらにも入っていない。
- 確認: ビルド・norminette(ヘッダー以外 0)・全テスト合格(sanitize は構成変更時に実施)。
- 決定は `docs/decisions.md` 2026-11-01(2件)。

### 未決事項
- main に入れるコメントなし版の作り方と、develop / main へのマージ時期(ユーザーの許可待ち)
- 依頼: fail のメッセージをソース内に書きたくない(enum か define で渡す)→ `codexion.h` の define に。
  usage は複数の define の連結だと norminette の PREPROC_CONSTANT になったため、依頼(途中で改行して1つにまとめる)どおり
  行末の `\` で継続した1つの define にした。出力は1行のまま。決定は `docs/decisions.md` 2026-11-01(3件目)。
- usage の行継続の意味を説明(norminette は通るが Norm の文書の「複数行マクロ禁止」に読める余地がある)。ユーザー判断で今の形のまま。
- 依頼: 「マージ操作すすめて」(develop・main へのマージの許可)
  - develop へマージ(4f148a2、衝突した文書は作業ブランチの版を採用)→ main へマージ(99af537)→ main でコメント削除(55c5b91)。
  - 確認: プリプロセス後の一致、ビルド・norminette・全テスト合格。決定は `docs/decisions.md` 2026-11-01(4件目)。
  - この記録のコミットは作業ブランチのみ(develop にはまだ入っていない)。リモートへの push はしていない。
- 依頼: 実行結果から、意図どおり効率よく進んでいるか確認 → 11条件を実行してログを集計。
  すべて理論上の最短から +0.1〜0.3%(200人で +1.8%)、burnout なし。記録: `docs/research/2026-11-01_efficiency-check.md`
- 依頼(作業中に追加): 「行えるのにコンパイルしていないコーダーはいない?」→ ログからドングル状態を 1ms 刻みで再現して検出。
  2〜7人は 0。200人は開始直後と波の切り替わりの数ms だけ(スレッドを起こす遅れとログの mutex 待ち)。同じ調査記録に追記。
- 質問: 「コンパイル回数が終わった時点でまだコンパイルしている人はいる?」→ いる(2〜3人、終了と同じ ms に始めた余分な1回が打ち切られる)。
  違反ではない。なくす案(放す前に達成人数を数えて stop)を提示、未決。同じ調査記録に追記。
- 質問: 新しい mutex が必要か → 不要(simulation_mutex で finished_count を守る)と回答。
- 依頼: 「それで実装して」→ `log_debugging()` を追加、モニターは burnout のみに。README・design.md・decisions.md・調査記録を更新。
- 依頼: 「リモートへの反映終わらせといて」→ リモートが無かったため確認のうえ、private の `codexion` を作成して main・develop を push。
  先に作業ブランチ → develop(0507f8c)→ main(1b90843、コメントを消し直し)とマージ。公開前の個人情報点検も実施。
  ついでに、日本語化で `\n` が改行になっていた log_format.c のコメントを修正(047480f)。
  この記録のコミットは作業ブランチのみ(リモートには未反映)。
