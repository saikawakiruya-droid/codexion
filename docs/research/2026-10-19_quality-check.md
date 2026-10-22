# 品質確認ツールの状況と結果(Codexion)

kiro spec `codexion` タスク 1.3 / 5.2 の記録。

## 1. ツールの利用可否(2026-10-19、WSL Ubuntu)

| ツール | 状態 | 実行方法 |
|---|---|---|
| cc | 15.2.0、利用可 | `make` |
| norminette | 利用可(`~/norminette` に clone 済み、v3.3.60 系) | `cd ~/norminette && python3 -m norminette <cordection>/src/*.c <cordection>/include/*.h` |
| ThreadSanitizer | 利用可(`cc -fsanitize=thread` でビルド・実行できることを確認) | `make fclean && make CFLAGS="-Wall -Wextra -Werror -pthread -fsanitize=thread -g"` |
| valgrind | **未導入**。apt の候補は 1:3.26.0-0ubuntu1 | 導入にはユーザーによる `sudo apt install valgrind` が必要 |

- Git Bash から WSL のコマンドを渡すと `$?` などの展開が崩れるため、`_tmp/` のスクリプトに書いて
  `MSYS_NO_PATHCONV=1 wsl -d Ubuntu -- bash <script>` で実行する。

## 2. norminette(1.2 完了時点)

- `src/main.c`, `src/parse_args.c`, `src/arg_error.c`, `include/codexion.h`: エラーは `INVALID_HEADER` のみ。

## 3. 結果(5.2 で追記、2026-10-19、WSL Ubuntu / cc 15.2.0)

まとめ: 4項目すべて 0件(Norm は `INVALID_HEADER` のみ)。確認中に見つかった不具合は1件
(`nm -u` に `fwrite`。下記 3.4、`docs/bugs.md` 2026-10-19)で、修正済み。

### 3.1 メモリ(要件 8.5, 8.6)

valgrind は**依然として未導入**(`which valgrind` が空)。代わりに AddressSanitizer + LeakSanitizer +
UBSan で確認した。LSan が WSL で実際に働くことは、わざとリークさせた小プログラムで
`SUMMARY: AddressSanitizer: 42 byte(s) leaked` が出ることで確認済み。

```sh
make fclean && make CFLAGS="-Wall -Wextra -Werror -pthread -fsanitize=address,undefined -g"
ASAN_OPTIONS=detect_leaks=1 ./codexion <args>
```

| ケース | 引数 | 終了コード | 結果 | ASan/LSan/UBSan 報告 |
|---|---|---|---|---|
| 全員達成 | `5 1000 200 200 200 7 0 edf` | 0 | burnout なし | 0 |
| 全員達成 | `4 1000 200 200 200 7 0 fifo` | 0 | burnout なし | 0 |
| burnout | `4 310 200 100 100 10 0 edf` | 0 | 最終行 `burned out` | 0 |
| 1人 | `1 800 200 200 200 5 0 fifo` | 0 | `800 1 burned out` | 0 |
| 不正引数 | `0 800 200 200 200 5 0 fifo` | 1 | 標準出力なし | 0 |
| 不正引数(7個) | `4 800 200 200 200 5 0` | 1 | usage を stderr へ | 0 |
| 200人 | `200 800 200 200 200 3 0 edf` | 0 | burnout なし | 0 |

**ユーザーが後で実行する valgrind コマンド**(`sudo apt install valgrind` の後、通常ビルドで):

```sh
make re
for a in "5 1000 200 200 200 7 0 edf" "4 310 200 100 100 10 0 edf" \
         "1 800 200 200 200 5 0 fifo" "0 800 200 200 200 5 0 fifo" \
         "4 800 200 200 200 5 0"; do
  valgrind --leak-check=full --error-exitcode=42 ./codexion $a > /dev/null
  echo "[$a] exit=$?"   # 42 ならエラーあり。各実行の "definitely lost: 0" と "ERROR SUMMARY: 0" を確認
done
```

### 3.2 データ競合(要件 8.7)と burnout ログ精度(要件 4.5)

```sh
make fclean && make CFLAGS="-Wall -Wextra -Werror -pthread -fsanitize=thread -g"
./codexion <args>   # stderr の "WARNING: ThreadSanitizer" を数える
```

| 引数 | 終了コード | 結果 | TSan 警告 |
|---|---|---|---|
| `5 1000 200 200 200 7 0 edf` | 0 | burnout なし | 0 |
| `4 1000 200 200 200 7 0 fifo` | 0 | burnout なし | 0 |
| `4 310 200 100 100 10 0 edf` | 0 | `burned out` 1行 | 0 |
| `1 800 200 200 200 5 0 fifo` | 0 | `800 1 burned out` | 0 |
| `3 1000 200 200 200 7 0 fifo` | 0 | burnout なし | 0 |
| `3 1000 200 200 200 7 0 edf` | 0 | burnout なし | 0 |
| `4 410 200 200 200 5 50 fifo`(クールダウンあり) | 0 | `burned out` 1行 | 0 |
| `200 800 200 200 200 3 0 edf` | 0 | burnout なし | 0 |
| `200 800 200 200 200 3 0 fifo` | 0 | burnout なし | 0 |

burnout ログの精度(通常ビルド、各5回)。遅れ = 出力された時刻 −(そのコーダーの最後の
`is compiling` 時刻、無ければ 0)+ time_to_burnout:

| 引数 | burnout 行 | 遅れ(5回) | `burned out` の後の行 |
|---|---|---|---|
| `200 410 200 200 200 3 0 edf` | 毎回1行 | 0, 1, 0, 0, 0 ms | なし(毎回最終行) |
| `200 410 200 200 200 3 0 fifo` | 毎回1行 | 0, 0, 0, 0, 0 ms | なし(毎回最終行) |
| `200 800 200 200 200 3 0 edf` | なし(5回とも) | — | — |
| `200 800 200 200 200 3 0 fifo` | なし(5回とも) | — | — |

200人でも遅れは最大1ms で、要件の 10ms 以内に収まる。

### 3.3 Norm(要件 8.8)

```sh
cd ~/norminette && python3 -m norminette <cordection>/src/*.c <cordection>/include/*.h
```

対象 15 ファイル(`src/*.c` 14、`include/codexion.h` 1)。エラーは全ファイルで `INVALID_HEADER` のみ
(15件)、それ以外は 0。42 ヘッダはユーザーが挿入する方針(decisions.md 2026-09-11 決定3)。

### 3.4 ホワイトリスト・グローバル変数(要件 8.3, 8.4)

```sh
make re && nm -u src/*.o | awk 'NF==2{print $2}' | sort -u
```

プロジェクト内で定義される関数(`parse_args`, `sim_run`, `heap_*` など)を除いた外部シンボル:

| シンボル | 判定 |
|---|---|
| `pthread_create`, `pthread_join` | 許可 |
| `pthread_mutex_init` / `lock` / `unlock` / `destroy` | 許可 |
| `pthread_cond_init` / `timedwait` / `broadcast` / `destroy` | 許可 |
| `gettimeofday`, `usleep`, `write`, `malloc`, `free`, `memset`, `strcmp`, `fprintf` | 許可 |
| `stderr` | `fprintf` の引数(stdio の変数) |
| `__stack_chk_fail`, `_GLOBAL_OFFSET_TABLE_` | コンパイラ・リンカが挿入するもの |

`-DDEBUG` ビルド(`make debug`)でも同じ一覧。

- **修正前(RED)**: `src/main.o` に `fwrite` が出ていた。`fprintf(stderr, "固定文字列\n")` を cc が
  `fwrite` に置き換えるため。`put_err_line()`(`fprintf(stderr, "%s\n", line)`)経由に変えて解消
  (出力は同じ。`docs/bugs.md` 2026-10-19)。
- **グローバル変数**: `nm src/*.o` のデータ領域シンボル(`B/b/D/d/C/G/S`)は 0件。ソース上も
  ファイルスコープの変数は無い。関数内の `static const int min[]`(`src/parse_args.c`)は読み取り専用の
  定数表で、グローバル変数には当たらない。

### 3.5 最終確認

`make re` → `make`(`Nothing to be done for 'all'`、再リンクなし)→ `make test`(50/50 pass)。

## 4. valgrind による確認(2026-10-23、本流 = feature/codexion_scratch、提出用ビルド)

### 4.1 sudo なしで valgrind を使う手順(WSL Ubuntu)
apt でのインストールには sudo が必要なため、パッケージを展開して使った。
1. `apt-get download valgrind libc6-dbg` → `dpkg -x <deb> ~/vg_local`
2. `export VALGRIND_LIB=~/vg_local/usr/libexec/valgrind`、実行は `~/vg_local/usr/bin/valgrind`
3. glibc のデバッグ情報が必須(ないと「memcmp の redirection を設定できない」で停止)。valgrind は
   `<extra-debuginfo-path>/<ライブラリのディレクトリ>/<.gnu_debuglink の名前>` を探すので、`~/vgdbg/usr/lib/x86_64-linux-gnu/` に
   `ld-linux-x86-64.so.2` と `libc.so.6` の debuglink 名で `.build-id` のファイルへのシンボリックリンクを置き、`--extra-debuginfo-path=$HOME/vgdbg` を付ける。
   スクリプト: `_tmp/vg_install.sh`、`_tmp/vg_dbg.sh`、`_tmp/vg_link2.sh`、`_tmp/vg_run.sh`、`_tmp/vg_hg.sh`(gitignore 対象)

### 4.2 memcheck(`--leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all`)
| ケース | 引数 | 結果 |
|---|---|---|
| 全員達成 fifo | `4 1000 100 100 100 3 0 fifo` | All heap blocks were freed、ERROR SUMMARY 0 |
| 全員達成 edf+cooldown | `5 1500 100 100 100 3 10 edf` | 同上 |
| burnout | `4 310 200 100 100 10 0 edf` | 同上 |
| 1人 | `1 800 200 200 200 5 0 fifo` | 同上 |
| required=0 | `4 800 200 200 200 0 0 edf` | 同上 |
| burnout=0 | `4 0 200 200 200 5 0 fifo` | 同上 |
| 不正な値 | `... FIFO` | 同上(終了コード1) |
| 引数の個数違い | `4 800 200` | 同上(終了コード1) |
| 50人 | `50 3000 100 100 100 2 0 edf` | 同上 |

### 4.3 helgrind / drd(データ競合)
`4 2000 100 100 100 3 0 fifo`、`5 3000 100 100 100 3 10 edf`、`4 310 200 100 100 10 0 edf`、`1 800 200 200 200 5 0 fifo` の4ケース × 2ツールで、
すべて ERROR SUMMARY 0(suppressed は valgrind 標準の glibc 内部向け抑制)。
