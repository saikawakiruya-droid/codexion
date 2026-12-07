# 提出前チェックリスト(main を pull するところから)

作成日: 2026-12-08 / 対象: `main`(提出用ブランチ)

このファイルは、`main` に残してよい唯一の文書(提出物以外)。上から順に進め、できたら `[x]` を付ける。
コマンドは Linux(42 の環境、または WSL)で、リポジトリの直下から実行する。

> **書いた時点の状態**: `develop` は `9e3bed6`、`main` は `3110e99`。`develop` にだけある変更
> (ナノ秒時計、bool の戻り値、引数エラーに位置を出す、`QUEUE_CAPACITY`、取得の瞬間にコンパイル開始を記録)は
> **まだ `main` に入っていない**。手順 2 で必ず確認する。

---

## 0. 準備

- [ ] 道具がある: `cc`、`make`、`git`、`valgrind`、`norminette`(`which cc make git valgrind norminette`)
- [ ] 作業用のディレクトリを空にしてから始める(古い `obj/` や `codexion` が残っていないこと)

## 1. main を pull して状態を確かめる

```sh
git checkout main
git pull origin main
git status            # "nothing to commit, working tree clean"
git log --oneline -5
git ls-files          # 提出物だけか(手順 8 で再確認)
```

- [ ] ブランチは `main`、作業ツリーはきれい
- [ ] `git log` の先頭が、最後にコミットしたものと一致する

## 2. main が develop の最新を反映しているか

```sh
git fetch origin
git log --oneline main..origin/develop     # develop にだけあるコミット
```

- [ ] **出力が空**(反映済み)→ 手順 3 へ
- [ ] **出力がある**(未反映)→ 下の「2-A. develop を main に反映する」を先に行う。
  `develop` へのマージと同じく、**`main` の更新もユーザーの許可を得てから**行う

### 2-A. develop を main に反映する(必要なときだけ)

過去(2026-11-01)に行った手順。`main` はコメントなし・提出物だけ、にする。

1. [ ] `git merge origin/develop`(`main` 上で)。衝突は、コードは `develop` 側を採用する
2. [ ] 提出物以外を消す: `test/`、`docs/`、`.kiro/`、`_tmp/` など。**`docs/pre_submission_checklist.md` だけは残す**
3. [ ] `main.c`、`src/`、`include/` の**コメントをすべて取り除く**
   (`/* ... */` を消す → 3行以上の空行を1行にする → `{` 直後の空行を消す)
4. [ ] `README.md` が最新の動きと合っている(手順 7)。`develop` 側の README で上書きされて、
   **1行目の 42 ログイン名が消えていないか**を見る
5. [ ] コメントを消す前後で、コードが変わっていないことを確かめる(空白以外が一致):

```sh
for f in main.c src/*/*.c include/*.h; do
  a=$(git show origin/develop:$f | cc -E -P -Iinclude -x c - 2>&1 | tr -s " \t\n" " ")
  b=$(cc -E -P -Iinclude -x c $f 2>&1 | tr -s " \t\n" " ")
  [ "$a" = "$b" ] || echo "DIFF $f"
done
echo done          # DIFF が1行も出ないこと
```

6. [ ] 手順 3 以降の確認をすべてやり直す

## 3. ビルド

```sh
make fclean
make                       # 警告もエラーも出ない
make                       # 2回目: 何もしない("Nothing to be done" 相当)
ls codexion                # 実行ファイル名は codexion
make clean && ls obj 2>&1  # obj/ が消えている
make fclean && ls codexion 2>&1   # codexion も消えている
make re                    # 作り直せる
```

- [ ] `-Wall -Wextra -Werror -pthread` で警告なし(`make` の出力に `cc -Wall -Wextra -Werror -pthread` が見える)
- [ ] 2回目の `make` で**再リンクしない**
- [ ] `all`、`clean`、`fclean`、`re` がある。`NAME` は `codexion`
- [ ] `make` の後、`git status` に**ビルド生成物が出ない**(`.gitignore` の `obj/`、`/codexion`)

## 4. 規約・制約

### 4-1. 許可関数だけ使っているか

```sh
nm -u codexion
```

許可関数: `pthread_create`、`pthread_join`、`pthread_mutex_init/destroy/lock/unlock`、`pthread_cond_init/destroy/wait/timedwait/signal/broadcast`、
`gettimeofday`、`clock_gettime`、`usleep`、`write`、`malloc`、`free`、`printf`、`fprintf`、`strcmp`、`strlen`、`atoi`、`memset`

- [ ] 上の一覧以外が出ない。ただし、`__libc_start_main`、`__stack_chk_fail`、`__cxa_finalize` のように、
  コンパイラや起動処理が入れるものは問題ない
- [ ] `calloc`、`realloc`、`exit`、`strdup` などをソースが呼んでいない:
  `grep -nE '\b(calloc|realloc|exit|strdup|sleep|fwrite|puts)\(' main.c src/*/*.c`
- [ ] 標準ライブラリの優先度付きキューを使っていない(ヒープは自前: `src/dongle/heap*.c`)

### 4-2. グローバル変数がない

```sh
nm codexion | grep -E ' [BbDd] '
```

- [ ] 出るのは、ランタイムのもの(`completed.0`、`__bss_start`、`_edata`、`__data_start` など)だけで、
  自分の変数が無い。迷うものは `grep -n '^[a-z].*;$' main.c src/*/*.c`(関数の外の宣言)で確認する

### 4-3. Norm

```sh
norminette main.c src include
```

- [ ] エラー 0(42 ヘッダの `INVALID_HEADER` は手順 4-4 の後で消える)
- [ ] 注意: usage の `#define` は、行継続した文字列。今の norminette はエラーにしないが、
  評価で指摘されたら1行にする(`docs/decisions.md` の 2026-11-01 の記録)

### 4-4. 42 ヘッダ

- [ ] 全ての `.c` と `.h` の先頭に、42 ヘッダを入れる(Vim の `:Stdheader`)。
  ログイン名とメールが入るので、**自分で入れる**。入れたあと、`norminette` を再実行して 0 件になる
- [ ] ヘッダを入れたコミットの作者・メッセージを、手順 8 の点検に通す

## 5. 動作確認(手で動かす)

出力は `ミリ秒 コーダー番号 状態`。コーダー番号は 1 始まり。

### 5-1. 引数エラー

```sh
./codexion                                   ; echo "rc=$?"   # usage が stderr に出て rc=1
./codexion 0 800 200 100 100 5 0 edf         ; echo "rc=$?"   # Error: invalid argument 1: 0
./codexion 5 800 200 100 100 5 0 abc         ; echo "rc=$?"   # Error: invalid argument 8: abc
./codexion 5 -1 200 100 100 5 0 edf          ; echo "rc=$?"   # Error: invalid argument 2: -1
./codexion 5 800 200 100 100 5 0 edf extra   ; echo "rc=$?"   # 引数の数が違う
```

- [ ] どれも stdout には何も出ず、終了コードは 1
- [ ] 同じ数字が2つあっても、間違っている位置が分かる(`Error: invalid argument <位置>: <値>`)

### 5-2. 正常に終わる

```sh
./codexion 5 800 200 100 100 7 0 edf      ; echo "rc=$?"
./codexion 5 800 200 200 200 7 0 fifo     ; echo "rc=$?"
./codexion 200 800 200 200 200 3 0 edf    | tail -3   # 約 1.6 秒で終わる
./codexion 4 800 200 100 100 2 0 edf      | tail -3
```

- [ ] `burned out` が出ずに終わり、`rc=0`
- [ ] 終了後にプロセスが残らない(固まらない)
- [ ] 最後の行が `is debugging`(全員が必要回数に達した時点)

### 5-3. burnout する

```sh
./codexion 4 310 200 100 100 10 0 edf | tail -3     # 310 ms 付近で burned out
./codexion 1 800 200 200 200 5 0 fifo | cat         # has taken a dongle のあと 800 ms で burned out
```

- [ ] `burned out` が**最後の行**で、締め切り(`last_start + time_to_burnout`)から **10 ms 以内**に出る
- [ ] `burned out` の後ろに、他の行が1行も出ない
- [ ] 1人のときは、ドングル1本を取って、`time_to_burnout` ちょうどで burnout する

### 5-4. ログの正しさ

```sh
./codexion 200 800 200 200 200 3 0 edf > /tmp/log.txt
awk '{ if ($1 < p) c++; p = $1 } END { print "時刻の逆戻り:", c + 0 }' /tmp/log.txt   # 0
grep -c "has taken a dongle" /tmp/log.txt
grep -c "is compiling" /tmp/log.txt         # has taken の数は、これの2倍
```

- [ ] 時刻が前後しない(逆戻り 0)
- [ ] `is compiling` の直前に、同じコーダーの `has taken a dongle` が2行ある
- [ ] 行が途中で混ざらない(1行が割れていない)

## 6. 並行処理の検査

### 6-1. 自作テスト(`develop` から一時的に借りる)

テストは `main` には無い。**作業ツリーに取り出すだけ**で、コミットしない。

```sh
git archive origin/develop test | tar -x      # test/ を作る(git add しない)
make -C test                                   # args + behaviour + liveness(RUNS=3、約6分)
make -C test sanitize                          # ASan/LSan/UBSan と TSan
rm -rf test                                    # 終わったら消す
git status                                     # 作業ツリーがきれい
```

- [ ] `args: OK`、`behaviour: OK`、`liveness: OK`、`sanitizers: OK`
- [ ] 余裕があれば `make -C test RUNS=20 liveness`(不安定さを見る)
- [ ] **`rm -rf test` を忘れない**(`test/` を `main` にコミットしない)

### 6-2. valgrind

時間は valgrind で遅くなるので、`time_to_burnout` を大きくして試す。

```sh
valgrind --leak-check=full --show-leak-kinds=all ./codexion 5 3000 200 100 100 3 0 edf
valgrind --tool=helgrind ./codexion 5 3000 200 100 100 3 0 edf
valgrind --tool=drd      ./codexion 5 3000 200 100 100 3 0 fifo
```

- [ ] メモリリークが 0(`All heap blocks were freed`)
- [ ] helgrind と drd で、データ競合・ロックの取り違えの報告が 0。
  条件変数やロック順について出た警告は、**内容を読んで**、実際の問題か誤検出かを説明できるようにしておく
- [ ] 強制終了や途中失敗(`Ctrl+C`)をしても固まらない

### 6-3. 繰り返しと負荷

```sh
for i in $(seq 20); do ./codexion 5 800 200 100 100 7 0 edf | grep -c "burned out"; done | sort | uniq -c
for i in $(seq 20); do ./codexion 200 800 200 200 200 3 0 fifo | grep -c "burned out"; done | sort | uniq -c
```

- [ ] 実行できる条件で、burnout が 1 回も出ない(`0` だけ)
- [ ] 重い別プロセスを動かしながら(例: `yes > /dev/null &` を数個)でも、同じ結果になるか、
  burnout したら、それが妥当(負荷による)だと説明できる

## 7. README(英語)

`README.md` は英語で書く。次を確認する。

- [ ] **1行目(イタリック)**: `*This project has been created as part of the 42 curriculum by <login>.*`
- [ ] `Description`、`Instructions`(ビルド・実行)、`Resources`(参考文献 + **AI の使用箇所と用途**)がある
- [ ] `Blocking cases handled`(デッドロック、starvation、クールダウン、burnout の検出、ログの直列化)がある
- [ ] `Thread synchronization mechanisms`(mutex と cond をどこで何のために使うか、具体例つき)がある
- [ ] 書いてある内容が**今のコードと合っている**:
  - 時刻はナノ秒(`clock_gettime`)。開始は取得の瞬間
  - 引数エラーは `Error: invalid argument <position>: <value>`
  - ドングルを取る・コンパイル開始の記録・ログが、同じ区間で行われる
  - 古い説明(µs、`log_take` など)が残っていない
- [ ] `README.ja.md` を残すかどうか決める(提出の README は英語の `README.md`)

## 8. 履歴と個人情報の点検

```sh
git log --format='%an <%ae> %cn <%ce>%n%B' | grep -i -E 'session|@|users'
git ls-files                                         # 提出物だけか
grep -rn -i -E '/Users/|/mnt/|C:\\|@' README.md Makefile main.c src include
git ls-files | grep -E '\.(o|pdf)$|^codexion$'      # 何も出ない
```

- [ ] 作者とコミッターが、GitHub の noreply アドレス(または提出先で決めたアドレス)だけ
- [ ] コミットメッセージに、セッション URL・本名・メール・ローカルパス・トークンがない
- [ ] ファイルの中に、ローカルパスや個人情報がない(`@` は、README の URL やコードの中の正当なものか確認)
- [ ] 追跡対象に、`.o`、`.pdf`、バイナリが無い
- [ ] 履歴に残っていたら、**履歴を書き換える前にユーザーの許可を得る**(強制 push も同じ)

## 9. 提出

- [ ] 提出する前に、このファイル(`docs/pre_submission_checklist.md`)を `main` に残すか消すかを決める(残してよい、と決めてある)
- [ ] `git push origin main`(**push の前にユーザーの許可を得る**)
- [ ] 提出先のリポジトリを、**新しい場所に clone して**、最初からビルド・実行できる:

```sh
git clone <提出するリポジトリ> /tmp/cx_final && cd /tmp/cx_final
make && ./codexion 5 800 200 100 100 7 0 edf | tail -3
```

- [ ] ピア評価・Deepthought の前に、手順 3〜6 を **提出と同じ状態の `main`** でもう一度流す

## 10. 評価の準備

- [ ] 各ファイルの役割と、デッドロック・starvation・burnout 検出・ログの直列化の対策を、自分の言葉で説明できる
- [ ] 評価で求められる小さな仕様変更(Recode)に対応できるよう、`develop` の
  `docs/study/code_walkthrough.ja.md` と `docs/decisions.md` を読み返す(`main` には無い)
- [ ] `main` の README と、実際の動きが食い違っていないか、もう一度見る
