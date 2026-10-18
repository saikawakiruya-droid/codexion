# test/ — Codexion テストハーネス

このプロジェクトの単体テスト置き場。提出物(採点対象)とは独立させている
(`cc_space/CLAUDE.md` のテスト方針: テストはプロジェクトから分離できる構成にし、
norminette のチェック対象にも 42 の採点対象にもしない)。

## 中身

- **`test_parse_args.c`** — `parse_args()`(`src/parse_args.c`)のテーブル駆動テスト。
  `main.c` はリンクせず、`src/parse_args.c` と `src/arg_error.c` に直接リンクする。

各テストケースは1行の表形式データ: `argv[9]`(プログラム名 + 8個の位置引数)、
`parse_args()` が `true`/`false` のどちらを返すべきか、そして `true` の場合のみ
生成されるべき `t_config` の値。テスト本体は `parse_args()` を呼び、戻り値を比較し、
成功ケースについては `t_config` の全フィールドを期待値と突き合わせる。

### カバー範囲(22ケース)

- **正常系**: `fifo`/`edf` それぞれでの中間値、`number_of_coders = 1` かつ
  `time_to_*` が `0` の縮退ケース、先頭 `+` 記号、先頭ゼロ(`"007"`)、`INT_MAX` ちょうど。
- **異常系(数値)**: `>= 1` が必要な項目(`number_of_coders` / `time_to_burnout` /
  `number_of_compiles_required`)が `0`、負数、非数値文字列、小数点、数字の後に
  余分な文字(`"5abc"`)、前後の空白、空文字列、`INT_MAX + 1`(オーバーフロー)、
  16進表記(`"0x10"`)、`"+"` 単体。
- **異常系(scheduler)**: 大文字小文字違い(`"FIFO"`)、無関係な値、空文字列。

これらの境界値をなぜその値にしたかは `docs/decisions.md`(2026-09-10 / 2026-09-11)を参照
(例: `time_to_compile`/`debug`/`refactor` はなぜ `0` を許容し `number_of_coders` は許容しないか)。

## 実行方法

プロジェクトルートで:

```sh
make test
```

`test/test_parse_args` をビルドして実行する。全ケース(および成功ケースの全フィールド)が
期待どおりなら終了コード `0`、そうでなければ `1`。出力はケースごとの `[PASS]`/`[FAIL]` 行と
最後のサマリ行、フィールド不一致があればさらに詳細行を出す。

`parse_args()` が「なぜ」拒否したかまで見たい場合(テスト本体自体は失敗時に期待値/実測値を
出すのでDEBUGなしでも十分だが)、手動でDEBUG診断つきビルドもできる:

```sh
cc -Wall -Wextra -I. -DDEBUG test/test_parse_args.c src/parse_args.c src/arg_error.c -o test/test_parse_args
./test/test_parse_args
```

## ケースの追加方法

`test_parse_args.c` の `cases[]` 配列に1エントリ追加するだけでよい: ラベル、9個の
`argv` 文字列、`expect_ok`、(`expect_ok` が `true` のときのみ検査される)期待する
`t_config`。他のファイルの変更は不要。

## なぜ別フォルダにしているか

`cc_space/CLAUDE.md` のテスト方針どおり: テストはプロジェクトから分離できる構成にし、
プロジェクト側・テスト側それぞれに `README.md` を置く。これにより `test/*.c` は
採点対象(norm準拠が必須)に影響を与えずに、任意のlibc関数やスタイルを自由に使える。
