# Codexion 実装計画

関連: [requirements_spec.md](./requirements_spec.md) / [translation_ja.md](./translation_ja.md)

要件仕様書の内容をもとに、依存関係を意識して実装段階を分割した。
各段階は「その段階単体でビルド・手動テストできる単位」を意識して切ってある。
実装そのものはユーザーが進める(`CLAUDE.md` の厳守ルール)。ここでは段階の整理とレビュー観点の提示に留める。

## 1. 実装段階(ステージ一覧)

| # | ステージ | ゴール | 要件仕様書の対応節 |
|---|---|---|---|
| S0 | 環境準備 | Norm準拠のディレクトリ構成、Makefile雛形(`NAME/all/clean/fclean/re`)、空の `main` | §6.2 |
| S1 | 引数パース・バリデーション | 8引数のパースと型/範囲チェック、不正入力の拒否。データ構造・スレッドなしで単体検証可能 | §2 |
| S2 | データ構造設計 | `t_coder` / `t_dongle` / `t_simulation`(共有状態)構造体の定義。グローバル変数を使わず、全関数にポインタで受け渡す設計を確定 | §3, §6(グローバル変数禁止) |
| S3 | ログ基盤 | シミュレーション開始時刻を基準にした `timestamp_in_ms` 計算 + 出力用mutexで保護したログ関数。メインスレッドから直接呼んで書式を確認 | §5 |
| S4 | ドングル同期プリミティブ | ドングルごとの `pthread_mutex_t`/`pthread_cond_t`、状態(利用可能/使用中/クールダウン)、取得・解放API。シングルスレッドで手動シナリオテスト | §3.3, §6 |
| S5 | スケジューラのコア | FIFO/EDF用の優先度付きキュー(ヒープ)を自前実装。標準ライブラリ不使用。単体テストで挿入・取り出し順序を検証 | §4, §6(優先度付きキュー) |
| S6 | 単一コーダーの状態機械 | 1スレッドでの 取得→コンパイル→デバッグ→リファクタ→ループ。`number_of_coders=1` で検証(ドングル1個の自明ケース) | §3.1 |
| S7 | 複数コーダー統合・資源争奪 | 複数スレッド化、隣接コーダーとのドングル共有配置、デッドロック回避方策の適用 | §3.2, §7(デッドロック) |
| S8 | バーンアウト検出・モニタースレッド | 独立スレッドでの定期監視、10ms以内のログ精度確保、starvation防止(EDFのライブネス) | §4, §5.2, §7 |
| S9 | 終了条件・クリーンアップ | `number_of_compiles_required` 達成 or burnout での全体停止、`pthread_join`、mutex/condvar destroy、メモリ解放 | §1, §6 |
| S10 | エッジケース・堅牢性 | 不正引数の網羅テスト、1人ケース、極端な時間値、メモリリーク確認(valgrind等)、Norm確認 | §2, §6 |
| S11 | README作成 | 要件仕様書 §8 のチェックリストに従い作成(Blocking cases handled / Thread synchronization mechanisms を含む) | §7, §8 |
| S12 | ピアレビュー・防御準備 | Recode想定の口頭説明準備、`docs/decisions.md`・`docs/bugs.md` との整合性確認 | §9 |

## 2. 実装フロー(依存関係)

段階間の依存関係をフローチャートにした。並行して進められる箇所(S3/S4/S5)は横並びにしている。

```mermaid
flowchart TD
    S0["S0: 環境準備<br/>(Norm雛形 / Makefile)"] --> S1["S1: 引数パース・<br/>バリデーション"]
    S0 --> S2["S2: データ構造設計<br/>(t_coder / t_dongle / t_simulation)"]

    S2 --> S3["S3: ログ基盤<br/>(timestamp + 出力mutex)"]
    S2 --> S4["S4: ドングル同期<br/>プリミティブ"]
    S2 --> S5["S5: スケジューラ<br/>(自前ヒープ FIFO/EDF)"]

    S1 --> S6
    S3 --> S6
    S4 --> S6
    S5 --> S6

    S6["S6: 単一コーダーの<br/>状態機械 (1人検証)"] --> S7["S7: 複数コーダー統合・<br/>資源争奪 + デッドロック回避"]
    S7 --> S8["S8: バーンアウト検出・<br/>モニタースレッド"]
    S8 --> S9["S9: 終了条件・<br/>クリーンアップ"]
    S9 --> S10["S10: エッジケース・<br/>堅牢性テスト"]
    S10 --> S11["S11: README作成"]
    S11 --> S12["S12: ピアレビュー・<br/>防御準備"]

    style S0 fill:#eee
    style S12 fill:#eee
```

**読み方**:
- S0→S1、S0→S2 は独立(引数パースとデータ構造設計はどちらから着手してもよい)。
- S2完了後、S3(ログ)・S4(ドングル同期)・S5(スケジューラ)は互いに独立して並行開発・単体テスト可能。
- S6でこれらを合流させ、まず1コーダーの最小構成で動作確認してから複数コーダーへ拡張する(S7)ことで、デバッグ範囲を小さく保てる。
- S8以降は直列(モニター→停止処理→堅牢性→ドキュメント→防御準備)。

## 3. 付録: ランタイムの状態遷移(設計レビュー用参考図)

実装段階のフローとは別に、プログラム実行時のロジックも整理しておく。壁打ち・レビュー時の共通認識用。

### 3.1 コーダー1人のライフサイクル

```mermaid
stateDiagram-v2
    [*] --> Idle: シミュレーション開始
    Idle --> Waiting: ドングル要求
    Waiting --> Compiling: 左右2つのドングル取得成功
    Waiting --> BurnedOut: time_to_burnout 超過(取得できないまま)
    Compiling --> Debugging: time_to_compile 経過(ドングル2つ解放)
    Debugging --> Refactoring: time_to_debug 経過
    Refactoring --> Waiting: time_to_refactor 経過(再度ドングル要求)
    BurnedOut --> [*]
    Compiling --> [*]: number_of_compiles_required 達成(全員分)
```

### 3.2 ドングル1個の状態遷移

```mermaid
stateDiagram-v2
    [*] --> Available
    Available --> InUse: いずれかの隣接コーダーが取得
    InUse --> Cooldown: 解放(コンパイル終了)
    Cooldown --> Available: dongle_cooldown 経過
```

### 3.3 モニタースレッドの監視ループ(概念)

```mermaid
flowchart TD
    M0["モニタースレッド開始"] --> M1{"各コーダーについて<br/>deadline = last_compile_start<br/>+ time_to_burnout を超過?"}
    M1 -- Yes --> M2["burned out ログ出力<br/>(10ms以内)"] --> M3["シミュレーション全体を停止<br/>(全スレッドへ通知)"]
    M1 -- No --> M4{"全コーダーが<br/>number_of_compiles_required<br/>達成?"}
    M4 -- Yes --> M5["正常終了として<br/>シミュレーション停止"]
    M4 -- No --> M1
```

## 4. レビュー観点(各ステージ完了時のチェックポイント)

- **S1**: 負数・非整数・不正schedulerを渡した際に正しく拒否されるか。
- **S4/S5**: mutex/condvarの獲得順序が常に同じか(デッドロック回避の基本方針、要決定 → `docs/decisions.md` に記録)。
- **S7**: コーダー全員が同時に片方のドングルだけ取得する状況(古典的デッドロック)が起きないか。
- **S8**: バーンアウトログが10ms以内に出ているか(タイマー精度の実測)。EDFでstarvationが起きていないか。
- **S9**: `valgrind --leak-check=full` 等でリークがないか、全mutex/condvarがdestroyされているか。
- **S10**: `number_of_coders=1` の自明ケースが正しく動くか。

## 5. 次のアクション

- タイブレークルール(EDFで同一deadlineの場合の優先順位)を決定し、`docs/decisions.md` に記録する。
- デッドロック回避方針(資源獲得順序 固定 / タイムアウト付き取得 など)を決定し、同じく `docs/decisions.md` に記録する。
- 上記2点が決まり次第、S0から着手する。
