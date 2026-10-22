# Codexion 要件仕様書

原典: `codection.pdf` (Version 1.5) / 日本語訳: [translation_ja.md](./translation_ja.md)

課題は「哲学者の食事問題(Dining Philosophers)」を「コーダーとUSBドングル」に置き換えた、
POSIXスレッドによる並行処理シミュレーションである。C言語で実装する。

## 1. プログラム概要

| 項目 | 内容 |
|---|---|
| プログラム名 | `codexion` |
| 言語 | C |
| 準拠規約 | 42 Norm |
| 並行処理モデル | 1コーダー = 1スレッド(`pthread_create`) |
| 資源 | ドングル(コーダーと同数)、コーダーの左右に1つずつ隣接コーダーと共有 |
| 停止条件 | (a) いずれかのコーダーがバーンアウト、または (b) 全コーダーが `number_of_compiles_required` 回以上コンパイル完了 |

## 2. コマンドライン引数

```
./codexion number_of_coders time_to_burnout time_to_compile time_to_debug \
           time_to_refactor number_of_compiles_required dongle_cooldown scheduler
```

全8引数は必須。1つでも欠けたり不正な場合はプログラムを起動せずエラーとする。

| 引数 | 型/単位 | 説明 | バリデーション |
|---|---|---|---|
| `number_of_coders` | 整数 | コーダー数(=ドングル数) | 正の整数であること |
| `time_to_burnout` | 整数(ms) | 最後のコンパイル開始/シミュレーション開始からこの時間コンパイルを開始できないと燃え尽きる | 正の整数であること |
| `time_to_compile` | 整数(ms) | コンパイルに要する時間(2ドングル保持中) | 正の整数であること |
| `time_to_debug` | 整数(ms) | デバッグに要する時間 | 正の整数であること |
| `time_to_refactor` | 整数(ms) | リファクタリングに要する時間 | 正の整数であること |
| `number_of_compiles_required` | 整数 | 全員がこの回数以上コンパイルしたら停止 | 正の整数であること |
| `dongle_cooldown` | 整数(ms) | ドングル解放後、再取得不可となる時間 | 0以上の整数であること |
| `scheduler` | 文字列 | 裁定ポリシー | `fifo` または `edf` のいずれか(それ以外は拒否) |

**不正入力の例(拒否対象)**: 負の数、非整数(小数・文字混じり)、`fifo`/`edf` 以外のスケジューラ文字列。

## 3. ドメインモデル

### 3.1 状態遷移(コーダー1人あたり)

```
[開始] → コンパイル待ち(ドングル取得試行)
       → コンパイル中 (time_to_compile)
       → デバッグ中 (time_to_debug)
       → リファクタリング中 (time_to_refactor)
       → コンパイル待ちに戻る (ループ)

任意の時点で: 最後のコンパイル開始から time_to_burnout ms 以内に
             次のコンパイルを開始できなければ「燃え尽き」
```

- 各状態は排他的(コンパイル中はデバッグ・リファクタリングをしない、など)。
- リファクタリング完了後は即座にドングル獲得を試みる。

```mermaid
stateDiagram-v2
    [*] --> WaitingForDongle : シミュレーション開始
    WaitingForDongle --> Compiling : 左右2個のドングルを獲得
    Compiling --> Debugging : time_to_compile 経過
    Debugging --> Refactoring : time_to_debug 経過
    Refactoring --> WaitingForDongle : time_to_refactor 経過(即座に再取得を試みる)
    WaitingForDongle --> BurnedOut : 最後のコンパイル開始からtime_to_burnout ms\n以内に次のコンパイルを開始できず\n(モニタースレッドが検出)
    BurnedOut --> [*]
    note right of WaitingForDongle
        number_of_compiles_required回以上
        コンパイル済みなら、モニタースレッドが
        全コーダー分を確認しシミュレーション終了
    end note
```

### 3.2 資源配置

- コーダー番号は `1` ~ `number_of_coders`。円環状に配置。
- コーダー1はコーダー `number_of_coders` の隣。コーダーNはN-1とN+1の間。
- ドングルはコーダーのペア数だけ存在する(=コーダー数と同数)。各コーダーは左右に1つずつドングルを持つ(哲学者問題のフォークと同型)。
- 1人だけの場合、ドングルは1つのみ(コンパイル不可能な自明ケース)。

### 3.3 ドングル(資源)のライフサイクル

```
利用可能 → (コーダーが左右2つを獲得) → 使用中
使用中   → (コンパイル終了・解放) → クールダウン中 (dongle_cooldown ms)
クールダウン中 → (時間経過) → 利用可能
```

- ドングルの状態は `pthread_mutex_t` で保護。待ち行列管理に `pthread_cond_t` を使用可。
- クールダウン中のドングルは取得不可。

```mermaid
stateDiagram-v2
    [*] --> Available : 初期状態
    Available --> InUse : 左右のコーダーが2個同時に獲得
    InUse --> Cooldown : コンパイル終了・両方解放
    Cooldown --> Available : dongle_cooldown ms 経過
    note right of InUse
        保持中は time_to_compile ms 固定
        (コンパイル完了まで解放しない)
    end note
    note right of Cooldown
        クールダウン中は
        どのコーダーからの要求も拒否
    end note
```

### 3.4 スレッド構成と資源共有の全体像

```mermaid
flowchart TB
    subgraph Coders["コーダースレッド (pthread_create × number_of_coders)"]
        C1["Coder 1"]
        C2["Coder 2"]
        C3["Coder ..."]
        CN["Coder N"]
    end

    subgraph Scheduler["裁定ロジック (fifo / edf, 自前ヒープ)"]
        Q["要求キュー\n(自前実装の優先度付きキュー)"]
    end

    subgraph Dongles["ドングル配列 (N個、各 pthread_mutex_t で保護)"]
        D1["Dongle 1"]
        D2["Dongle 2"]
        DN["Dongle N"]
    end

    Mon["モニタースレッド\n(pthread_create で1つ別途生成)"]
    Log["ログ出力\n(printf/write を単一mutexで保護)"]

    C1 -- "ドングル要求" --> Q
    C2 -- "ドングル要求" --> Q
    CN -- "ドングル要求" --> Q
    Q -- "fifo到着順 / edf deadline順に許可" --> D1
    Q --> D2
    Q --> DN

    C1 -. "状態変化を記録\n(last_compile_start等)" .-> Mon
    C2 -. "状態変化を記録" .-> Mon
    CN -. "状態変化を記録" .-> Mon
    Mon -- "time_to_burnout超過を検出\n→10ms以内に通知・全体停止" --> Log
    Mon -- "全員が\nnumber_of_compiles_required達成\nを検出→正常終了" --> Log

    C1 --> Log
    C2 --> Log
    CN --> Log
```

## 4. スケジューリング(裁定)ポリシー

複数コーダーが同一ドングルを要求した場合の裁定規則。

| ポリシー | 規則 |
|---|---|
| `fifo` | 要求到着順(First In, First Out)で許可 |
| `edf` | `deadline = last_compile_start + time_to_burnout` が最も早いコーダーを優先(Earliest Deadline First) |

- タイムスタンプ精度上まれに発生しうる同点deadlineに備え、決定論的なタイブレークルールを実装すること(例: コーダー番号の小さい方を優先、など明確な基準を定める)。
- **ライブネス要件**: パラメータが実現可能な範囲であれば、`edf` 使用時にいずれのコーダーも飢餓状態(starvation)によって燃え尽きてはならない。

```mermaid
flowchart TD
    A["複数コーダーが同じドングルを要求"] --> B{"scheduler は?"}
    B -- fifo --> C["要求到着時刻が最も早いコーダーに許可"]
    B -- edf --> D["deadline = last_compile_start + time_to_burnout\nが最も早いコーダーに許可"]
    D --> E{"deadlineが同点?"}
    E -- Yes --> F["タイブレークルールで決定\n(例: 要求到着順→それも同点ならランダム。\ndocs/decisions.md参照)"]
    E -- No --> G["そのコーダーに許可"]
    C --> H["許可されたコーダーがドングルを獲得"]
    F --> H
    G --> H
```

## 5. ログ出力仕様

### 5.1 フォーマット

```
<timestamp_in_ms> <coder_number> has taken a dongle
<timestamp_in_ms> <coder_number> is compiling
<timestamp_in_ms> <coder_number> is debugging
<timestamp_in_ms> <coder_number> is refactoring
<timestamp_in_ms> <coder_number> burned out
```

- `timestamp_in_ms`: シミュレーション開始からの経過時間(ミリ秒)。
- `coder_number`: 1-indexedのコーダー番号。

### 5.2 タイミング・整合性要件

| 要件 | 内容 |
|---|---|
| バーンアウト検出精度 | 実際の燃え尽き時刻から**10ms以内**にログを出力 |
| ログの排他性 | 1行の中で複数メッセージが混在しない(出力用ミューテックスで保護) |
| コンパイル直前ログ | 「is compiling」の前に「has taken a dongle」が2回出力される(左右分) |
| 推奨計時方法 | `gettimeofday()` によるリアルタイム計測で可(本課題では許容・推奨) |

## 6. 実装制約(必須部分)

| 制約 | 内容 |
|---|---|
| グローバル変数 | **禁止** |
| スレッド | 各コーダーに1つ(`pthread_create`)。別途モニタースレッドが必須 |
| 同期プリミティブ | `pthread_mutex_t`(必須)、`pthread_cond_t`(待ち行列管理に利用可) |
| 優先度付きキュー | FIFO/EDF実装用に**自前でヒープを実装**すること(標準ライブラリの優先度付きキュー使用禁止) |
| コンパイルフラグ | `-Wall -Wextra -Werror -pthread` |
| メモリ管理 | 確保したメモリは全て解放、リークなし |
| クラッシュ | セグフォルト・バスエラー・二重解放等での異常終了不可(未定義動作除く) |

### 6.1 使用可能な外部関数(ホワイトリスト)

```
pthread_create, pthread_join,
pthread_mutex_init, pthread_mutex_lock, pthread_mutex_unlock, pthread_mutex_destroy,
pthread_cond_init, pthread_cond_wait, pthread_cond_timedwait,
pthread_cond_signal, pthread_cond_broadcast, pthread_cond_destroy,
gettimeofday, clock_gettime, usleep, write,
malloc, free, printf, fprintf,
strcmp, strlen, atoi, memset
```

- libft の使用は**不可**。
- 上記以外の外部関数を使う場合は `_bonus.{c/h}` に分離し、Makefile に `bonus` ルールを設けること(必須部分とボーナス部分は別評価)。

### 6.2 Makefile 要件

- ルート直下に配置。
- 最低限のルール: `NAME`, `all`, `clean`, `fclean`, `re`。
- `cc` を使用し、`-Wall -Wextra -Werror`(pthread利用のため `-pthread` も必要)。
- 不要な再リンクをしないこと。
- ボーナスがある場合は `bonus` ルールを追加。

## 7. 対処すべき並行処理上の問題(README記載必須項目と対応)

| 問題 | 対応方針の例 |
|---|---|
| デッドロック(Coffmanの4条件) | 資源獲得順序の固定、タイムアウト付き取得、待機グラフでの循環回避 など |
| starvation(飢餓) | `edf` でのdeadline優先、`fifo` での到着順保証、タイブレークの明確化 |
| クールダウン処理 | 解放時刻を記録し `dongle_cooldown` 経過まで再取得をブロック |
| バーンアウトの正確な検出 | 独立したモニタースレッドによる定期チェック、`pthread_cond_timedwait` などでの待機 |
| ログの直列化 | 出力用ミューテックスで `printf`/`write` 呼び出しを保護 |

README.md にはこれらを説明する「Blocking cases handled」セクションと、
使用した同期プリミティブ(`pthread_mutex_t` / `pthread_cond_t` / 独自イベント実装)を
具体例とともに説明する「Thread synchronization mechanisms」セクションが必須。

## 8. README.md 要件チェックリスト

- [ ] 1行目(イタリック): `This project has been created as part of the 42 curriculum by <login1>[, ...]`
- [ ] Description セクション
- [ ] Instructions セクション(コンパイル・インストール・実行方法)
- [ ] Resources セクション(参考文献 + AI利用箇所・用途の説明)
- [ ] Blocking cases handled セクション(本課題固有・必須)
- [ ] Thread synchronization mechanisms セクション(本課題固有・必須)
- [ ] 英語で記述

## 9. 提出・評価に関する留意事項

- 採点対象は指定Gitリポジトリ内の成果物のみ。
- Deepthought(自動採点)を使う場合、ピア評価の後に実行され、どこかでエラーが発生すると評価が停止する。
- 評価時に「Recode」(小規模な仕様変更・追加実装をその場で行う)を求められる場合があるため、
  コードの各部分について実装意図を説明できる状態にしておくこと(AI丸投げ実装は評価で破綻するリスクが高い、と課題側からも明記されている)。

## 10. 未確定・要確認事項(ユーザーへの確認ポイント)

- タイブレークの具体的な基準(コーダー番号順か、要求到着順か等)は課題本文に明記がないため、実装方針として決定し `docs/decisions.md` に記録すること。
- ボーナス部分の課題内容は本PDFに記載がない(必須部分のみ)。ボーナスに着手する場合は別途課題要件の追加確認が必要。
