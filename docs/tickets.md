# 実装チケット

`implementation_plan.md` のステージ(S0〜S12)を、1コミット=1つの明確な変更単位になるよう
細分化したチケット一覧。ブランチ名は `cc_space/CLAUDE.md` のブランチ戦略(`feature/xxx` `fix/xxx` `test/xxx`)に従う。

各チケットは `develop` から切ったブランチで作業し、完了したら `develop` へのマージ許可を得てからマージする。

---

## S0: 環境準備

### T01: プロジェクト雛形の作成
- **ブランチ**: `feature/project_skeleton`
- **内容**: ディレクトリ構成(`srcs/` `includes/` 等)の決定、Norm準拠のヘッダーコメント方針の確認
- **完了条件**: 空でもよいので `main`/`includes`配置が決まり、以後のファイルを迷わず置ける状態
- **依存**: なし

### T02: Makefile作成
- **ブランチ**: `feature/makefile`
- **内容**: `NAME`, `all`, `clean`, `fclean`, `re` ルール。`cc -Wall -Wextra -Werror -pthread`。不要な再リンクをしない
- **完了条件**: ソースがまだ無くても `make` が空実行できる(ソース追加後すぐ使える状態)
- **依存**: T01
- **参照**: requirements_spec.md §6.2

---

## S1: 引数パース・バリデーション

### T03: 引数の個数・型チェック
- **ブランチ**: `feature/args_parsing`
- **内容**: 8引数の個数チェック、整数変換(`atoi`依存の落とし穴 = 先頭に文字が混じるケースなどを自前チェック)
- **完了条件**: 引数不足・非数値文字列を渡すとエラー終了する
- **依存**: T02
- **参照**: requirements_spec.md §2

### T04: 引数の範囲・schedulerバリデーション
- **ブランチ**: `feature/args_validation`
- **内容**: 負数・0の扱い(cooldownのみ0以上許容、他は正の整数)、`scheduler` が `fifo`/`edf` 以外なら拒否
- **完了条件**: 不正な範囲・不正なscheduler文字列で正しくエラー終了する
- **依存**: T03

---

## S2: データ構造設計

### T05: 共有データ構造の設計
- **ブランチ**: `feature/data_structures`
- **内容**: `t_coder` / `t_dongle` / `t_sim`(全体共有状態)構造体を定義。グローバル変数を使わず全関数にポインタで受け渡す設計
- **完了条件**: 構造体定義のみでコンパイルが通る(ロジックはまだ空でよい)
- **依存**: T04
- **参照**: requirements_spec.md §3, §6(グローバル変数禁止)

---

## S3: ログ基盤

### T06: タイムスタンプ計算
- **ブランチ**: `feature/logging_timestamp`
- **内容**: シミュレーション開始時刻を基準とした経過ミリ秒の計算(`gettimeofday`)
- **完了条件**: 単体で呼び出して単調増加する値が取れる
- **依存**: T05

### T07: 出力mutexで保護したログ関数
- **ブランチ**: `feature/logging_output`
- **内容**: `has taken a dongle` / `is compiling` / `is debugging` / `is refactoring` / `burned out` の5種のログ関数。出力用mutexで排他
- **完了条件**: メインスレッドから直接呼び、要件仕様書§5.1のフォーマット通りに出力される
- **依存**: T06
- **参照**: requirements_spec.md §5

---

## S4: ドングル同期プリミティブ

### T08: ドングルのmutex/condvar初期化・破棄
- **ブランチ**: `feature/dongle_sync_init`
- **内容**: 各ドングルに `pthread_mutex_t`/`pthread_cond_t` を割り当て、init/destroyのペアを確実に対応させる
- **完了条件**: 初期化・破棄がリークなく通る(この時点ではvalgrindの簡易チェックでOK)
- **依存**: T05

### T09: ドングル取得・解放API(取得順序=案A)
- **ブランチ**: `feature/dongle_acquire_release`
- **内容**: `decisions.md` の案A(番号の小さいドングルから取得)に沿った取得・解放ロジック
- **完了条件**: 単一スレッドでの手動シナリオテストで、取得順序が仕様通りになっている
- **依存**: T08
- **参照**: decisions.md(デッドロック回避方針)

### T10: dongle_cooldownの実装
- **ブランチ**: `feature/dongle_cooldown`
- **内容**: 解放後 `dongle_cooldown` ms が経過するまで再取得不可にする
- **完了条件**: 解放直後の取得試行が失敗し、cooldown経過後は成功する
- **依存**: T09

---

## S5: スケジューラのコア

### T11: 優先度付きキュー(ヒープ)の自前実装
- **ブランチ**: `feature/priority_queue`
- **内容**: 標準ライブラリ不使用でヒープを実装(挿入・取り出し)
- **完了条件**: 単体テストで挿入順に関わらず正しい順序で取り出せる
- **依存**: T05

### T12: FIFOスケジューラ
- **ブランチ**: `feature/scheduler_fifo`
- **内容**: 到着順にドングル要求を裁定
- **完了条件**: 複数要求を到着順通りに処理できる
- **依存**: T11

### T13: EDFスケジューラ + タイブレーク
- **ブランチ**: `feature/scheduler_edf`
- **内容**: `deadline = last_compile_start + time_to_burnout` で優先度付け。同点は到着順→さらに同点ならランダム
- **完了条件**: 同一deadlineのケースでも決定的(ランダム要素を除き再現可能)に動作する
- **依存**: T11
- **参照**: decisions.md(EDFタイブレークルール)

---

## S6: 単一コーダーの状態機械

### T14: 1コーダーのライフサイクル実装
- **ブランチ**: `feature/single_coder_lifecycle`
- **内容**: 取得→コンパイル→デバッグ→リファクタ→ループを1スレッドで実装。`number_of_coders=1` で動作確認
- **完了条件**: ログが要件仕様書の例と同じ形式・順序で出力される
- **依存**: T07, T10, T12/T13

---

## S7: 複数コーダー統合・資源争奪

### T15: 複数スレッド化と円環配置
- **ブランチ**: `feature/multi_coder_ring`
- **内容**: `number_of_coders` 分のスレッド生成、隣接コーダーとのドングル共有配置(コーダー1とNが隣接)
- **完了条件**: 3〜5人程度で実行し、全員が正常にコンパイルサイクルを回せる
- **依存**: T14

### T16: 案A(奇数偶数取得順序)の適用検証
- **ブランチ**: `feature/deadlock_prevention_odd_even`
- **内容**: 円環最後のコーダーの取得順序が意図通り反転しているか確認・修正
- **完了条件**: 長時間実行してもデッドロック(全員停止)が発生しない
- **依存**: T15

---

## S8: バーンアウト検出・モニタースレッド

### T17: モニタースレッドの実装
- **ブランチ**: `feature/monitor_thread`
- **内容**: 独立スレッドで各コーダーのdeadline超過を定期監視し、10ms以内にログ出力
- **完了条件**: 意図的にburnoutを起こし、10ms以内にログが出ることを実測確認
- **依存**: T16
- **参照**: requirements_spec.md §5.2

### T18: EDFのライブネス検証
- **ブランチ**: `test/edf_liveness`
- **内容**: 実現可能なパラメータでEDF使用時にstarvationが起きないことをテストで確認
- **完了条件**: 長時間実行でstarvationによるburnoutが再現しない
- **依存**: T17

---

## S9: 終了条件・クリーンアップ

### T19: 終了条件判定
- **ブランチ**: `feature/termination`
- **内容**: 全員が `number_of_compiles_required` 達成、または誰かがburnoutでシミュレーション停止
- **完了条件**: 両方の停止条件が正しく検出される
- **依存**: T17

### T20: 全スレッドjoin・リソース解放
- **ブランチ**: `feature/cleanup`
- **内容**: `pthread_join`、mutex/condvar destroy、malloc分の解放
- **完了条件**: valgrindでリークゼロ
- **依存**: T19

---

## S10: エッジケース・堅牢性

### T21: 不正引数の網羅テスト
- **ブランチ**: `test/invalid_args`
- **内容**: 負数・非整数・不正scheduler等のケースを網羅
- **依存**: T04

### T22: メモリリークチェック
- **ブランチ**: `test/memory_leak_check`
- **内容**: `valgrind --leak-check=full` での確認
- **依存**: T20

### T23: Norm確認
- **ブランチ**: `test/norm_check`
- **内容**: norminetteでの確認、ボーナスファイルがある場合も含む
- **依存**: T20

---

## S11: README作成

### T24: README.md本文作成
- **ブランチ**: `feature/readme`
- **内容**: Description / Instructions / Resources(AI利用箇所含む) / Blocking cases handled / Thread synchronization mechanisms を全て記述
- **完了条件**: requirements_spec.md §8 のチェックリストを全て満たす
- **依存**: T20
- **参照**: requirements_spec.md §7, §8

---

## S12: ピアレビュー・防御準備

### T25: 防御準備
- **ブランチ**: `test/defense_prep`
- **内容**: Recode想定の口頭説明準備、`decisions.md`・`bugs.md` との整合性最終確認
- **依存**: T24

---

## 運用メモ

- 各チケットはSSD側リポジトリ(`D:\WorkSpaceclaude_code\codection`)で `develop` から分岐して作業する。
- 実装作業自体(コード生成)はユーザーが行う(`CLAUDE.md` 厳守ルール)。Claudeはレビュー・バグ指摘・質問対応を担当する。
- `develop` へのマージは都度ユーザーの許可を得る。
- **2026-09-05以降、タスク管理はGitHub Issue(+マイルストーン)を正とする。** `gh` CLIをセットアップし、T01〜T25を `saikawakiruya-droid/codection` のIssue #1〜#25として起票済み。マイルストーンはS0〜S12の各ステージに対応(13個)。
- このファイル(`tickets.md`)は初期設計時のスナップショットとして残すが、進捗管理・ステータス更新はGitHub Issue側で行う。内容に食い違いが出た場合はGitHub Issueを正とする。
