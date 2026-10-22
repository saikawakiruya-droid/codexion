# Research & Design Decisions

## Summary
- **Feature**: `codexion`
- **Discovery Scope**: Extension(既存の引数パースに、シミュレーション本体を追加する)
- **Key Findings**:
  - 「要求時に左右両方の待ち行列へ予約する」方式は、予約が保持と同じ働きをするため、取得順を固定してもデッドロックする(2人で反例あり)。待ち行列には1個ずつ並ぶ。
  - 停止フラグをログ用 mutex で守り、ログ出力と停止判定を同じ臨界区間で行うと、「停止後ログなし」「burnout と is compiling の競合」「タイムスタンプの単調性」の3要件をまとめて満たせる。
  - 1個のドングルを奪い合うのは隣接する2人だけなので、各ドングルの待ち行列は最大2要素で済む。ヒープは容量を引数で受け取る汎用実装にし、単体テストでは大きな容量で順序を検証する。

## Research Log

### 既存コードの調査
- **Context**: Extension のため、既存資産との整合を確認した。
- **Findings**:
  - `parse_args(char **argv, t_config *config)` は `bool` を返し、`exit` を使わない。`main` が `argc == ARGC_EXPECTED` を確認する。
  - 診断出力は `#ifdef DEBUG` 付きの `arg_fail()`(`src/arg_error.c`)に集約されている(Norm の関数数制限対策)。
  - `test/test_parse_args.c` は `src/parse_args.c` と `src/arg_error.c` に直接リンクする独立バイナリで、22ケースある。
  - Makefile は `-I.` を前提にしている。`include/` に移すと `-Iinclude` に変わり、`test` ターゲットも直す必要がある。
- **Implications**: 既存の関数シグネチャは変えない。ヘッダ移動に合わせて Makefile と test のビルド行を直す。

### デッドロックと待ち行列の組み合わせ
- **Context**: 案A(取得順の固定)とスケジューラの待ち行列を組み合わせたときの安全性。
- **Findings**:
  - 2人(ドングル d0, d1)の反例: コーダー1が d0 を保持して d1 を待つ。コーダー2は d1 の列の先頭にいるが、d0 を待っている。互いに待ち合って止まる。
  - 列に並んでいるのが「何も持たない人」か「1個目だけ持つ人」に限られれば、待ちの関係は取得順に沿う。したがって循環しない。
  - 奇数偶数逆順(奇数: 左→右、偶数: 右→左)では、隣接2人の共有ドングルが「両者の1個目」か「両者の2個目」のどちらかになる。そのため、全員が1個ずつ持って輪になれない。n が奇数のときは、コーダー n とコーダー1がどちらも奇数になる。d(n-1) は n-1 と n の両者にとって1個目なので、片方は何も持たずに待つことになり、輪は閉じない。
- **Implications**: 1個目の列に並んで取得してから、2個目の列に並ぶ。到着番号は、その列に並んだ時点での、そのドングル固有の通し番号にする。

### 計時と精度
- **Context**: burnout ログは10ms以内に出す必要がある。停止の伝播も遅らせない。
- **Findings**: `gettimeofday` のミリ秒で十分である(課題でも推奨)。`usleep` は長く寝過ごすことがあるため、短い刻み(500µs)で目標時刻まで繰り返し、各回で停止フラグを確認する。
- **Implications**: `precise_sleep` は停止時に1ms以内で戻る。モニターは約1ms間隔で巡回する。

## Architecture Pattern Evaluation

| Option | Description | Strengths | Risks / Limitations | Notes |
|---|---|---|---|---|
| ドングルごとの mutex + cond + ヒープ | 各ドングルが自分の待ち行列を持つ | 競合は隣接2人のみで局所的。課題の「各ドングルを mutex で保護」に素直に合う | ヒープの容量が2で小さい | 採用 |
| 全体で1本のヒープ(中央裁定) | 全要求を1つの優先度付きキューで裁定する | ヒープとしての意味が大きい | 全体ロックが必要。2個のドングルの状態を同時に確認する案Bに近くなる | 不採用 |
| 予約(両方の列へ同時に並ぶ) | 要求時に左右両方の列へ登録する | 2個目の列でも要求時刻の順になる | デッドロック反例あり | 不採用 |

## Design Decisions

### Decision: 停止フラグの保護を log mutex で兼ねる
- **Context**: 要件 5.4, 5.5, 6.2, 6.4, 6.5 と、burnout 判定と compile 開始の競合。
- **Alternatives Considered**:
  1. 停止フラグ専用の mutex を別に設ける
  2. log mutex で停止フラグも守る
- **Selected Approach**: 2。ログ関数は log mutex の中で停止を確認し、時刻を取り、出力する。`is compiling` のときは、同じ臨界区間で `last_compile_start` も更新する。モニターも log mutex の中で burnout を判定し、停止を立てて `burned out` を出す。
- **Rationale**: 出力・判定・停止が1つの直列化点に集まるため、ログの順序と停止のタイミングを説明しやすい。
- **Trade-offs**: log mutex の競合が増えるが、ログ頻度は低いので問題にならない。

### Decision: ヒープの比較関数を1つに統一する
- **Context**: fifo と edf の2つのポリシー(要件 4.1〜4.4)。
- **Selected Approach**: 要求を `{key, seq, coder_id}` で表す。fifo では key = 0、edf では key = 期限とする。比較は key → seq → coder_id の辞書順。
- **Rationale**: ポリシーごとの分岐が key の計算だけになり、タイブレーク(到着順 → 番号)が自然に入る。

### Decision: ヒープは汎用で作り、要求の取り消しは持たない
- **Context**: Simplification。停止時は待ち行列ごと破棄されるので、取り消し API は不要。
- **Selected Approach**: `init / push / peek / pop / destroy` のみを持つ。

## Risks & Mitigations
- 寝過ごしによる burnout ログの遅延 — モニターは1ms間隔で巡回し、ログ時刻は判定時の現在時刻にする。
- 停止時に cond 待ちのままになる — 停止後にモニターと main が全ドングルの cond を broadcast する。待機は上限付きの timedwait にする。
- ロック順の逆転 — 全体のロック順を「dongle mutex → log mutex → coder state mutex」に固定する。dongle mutex は2つ同時に持たない。
- Norm 違反(1ファイル5関数、1関数25行) — ファイルを責務ごとに細かく分け、最後に norminette で確認する。

## References
- `docs/translation_ja.md` — 課題原文の和訳
- `docs/decisions.md` — 2026-09-05〜2026-10-19 の決定
- Coffman, Elphick, Shoshani, "System Deadlocks" (1971) — デッドロックの4条件
