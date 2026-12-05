# タイムスタンプの精度の調査(gettimeofday と clock_gettime)

調査日: 2026-12-06
依頼: 「タイムスタンプの制度について調べて」。Codexion の文脈なので「精度」の意味で調べた。
(RFC 3161 などの「信頼できるタイムスタンプ制度」の話なら、別途依頼してほしい。)

**注意**: 以下は仕様と一般的な知識に基づく整理で、この環境(WSL2 Ubuntu)での実測はしていない。
実測値が必要なら、`clock_getres` と、`usleep` の超過時間を測る小さなテストを別途用意する。

## 1. 課題が求める精度

- ログ形式は `<timestamp_in_ms> <coder> <message>`。単位はミリ秒、起点はシミュレーション開始(requirements_spec.md の 5.1)。
- `burned out` は実際の燃え尽き時刻から **10ms 以内**に出す(同 5.2)。
- 使ってよい時計関数は `gettimeofday` と `clock_gettime`。課題は `gettimeofday` を「許容・推奨」としている。

## 2. 時計の比較

| 項目 | `gettimeofday` | `clock_gettime(CLOCK_MONOTONIC)` | `clock_gettime(CLOCK_REALTIME)` |
|---|---|---|---|
| 型・単位 | `timeval`(秒 + マイクロ秒) | `timespec`(秒 + ナノ秒) | 同左 |
| 表現上の分解能 | 1µs | 1ns | 1ns |
| 実際の分解能(Linux) | 内部はナノ秒の時計を µs に切り捨て。実用上 µs | `clock_getres` は通常 1ns(高分解能タイマー) | 同左 |
| 手動での時刻変更(`date`、`settimeofday`) | 影響を受ける(飛ぶ) | 影響を受けない | 影響を受ける |
| NTP の時刻調整 | 段差(step)も微調整(slew)も受ける | 微調整(slew)は受ける。段差は受けない | 同左(gettimeofday と同じ) |
| 規格上の扱い | POSIX.1-2008 で obsolescent(非推奨) | 現行 | 現行 |
| 呼び出しコスト(Linux x86-64) | vDSO でカーネルに入らず、数十 ns | 同左 | 同左 |

要点:
- 「経過時間の測定」には単調時計(`CLOCK_MONOTONIC`)が本来向いている。壁時計は後ろに戻ったり飛んだりしうる。
- 精度(分解能)だけで見れば、課題の 10ms 要件に対して µs でもナノ秒でも十分すぎる。**差が出るのは精度ではなく、時計が飛ぶ可能性(堅牢性)**。
- `CLOCK_MONOTONIC_RAW` は NTP の微調整も受けないが、`pthread_cond_timedwait` では使えない(後述)。この課題では不要。

## 3. 待機の精度は時計の精度とは別

時計が µs 精度でも、**起きるタイミング**は OS のスケジューリングで決まる。

- `usleep(n)` は「少なくとも n µs 待つ」であり、超過する。Linux では既定の timer slack が 50µs あり、負荷が高いとさらに遅れる。
  WSL2 は仮想化のぶん、ベアメタルより遅れが大きくなりやすい(数百 µs〜ms 単位のぶれがありうる)。
- `pthread_cond_timedwait` も同様に、期限を過ぎてから起きる。
- 負荷が高い条件(コーダー数 200 など)では、CPU を奪い合うので起床がさらに遅れる。
- `usleep` は POSIX.1-2008 で削除された(obsolete)関数だが、課題の許可リストに入っているので使ってよい。

結論として、10ms 要件を満たせるかは「時計の種類」より「**モニターがどれだけ頻繁に起きるか**と**ログを出すまでの経路が短いか**」で決まる。

## 4. 条件変数と時計の対応(重要)

`pthread_cond_timedwait` の `abstime` は、**既定で `CLOCK_REALTIME`** で解釈される。
単調時計で待つには `pthread_condattr_setclock(&attr, CLOCK_MONOTONIC)` を使うが、この関数は**課題の許可リストにない**。

よって、許可された関数だけで条件変数の期限付き待機を使うなら、時計は壁時計(`gettimeofday` か `CLOCK_REALTIME`)に揃えるのが自然。
時計をまたぐと(例: 期限を `CLOCK_MONOTONIC` で計算して `timedwait` に渡す)、期限がずれて即時に起きる、または極端に長く待つ。

## 5. このプロジェクトの現状

- [src/util/time.c](../../src/util/time.c): `now_microseconds()` は `gettimeofday` で µs を返す。
- [src/thread/event.c](../../src/thread/event.c): `event_wait` は絶対時刻 `until`(`gettimeofday` の時計、µs)を `timespec` に変換して `pthread_cond_timedwait` に渡す。
  時計が `CLOCK_REALTIME` と一致しているので、**第4節の不一致は起きていない**。
- [src/util/log_format.c](../../src/util/log_format.c): `(timestamp - start) / 1000` で ms に**切り捨て**。表示は最大 1ms 小さく出る。10ms 要件には影響しない。
- [include/internal.h](../../include/internal.h): `MONITOR_PERIOD_MICROSECONDS` は 500µs。モニターは最大約 0.5ms + 起床遅れで検出するので、10ms に対して余裕がある。

## 6. 評価と選択肢

現状で課題の要件(10ms)は満たしている見込み。リスクは次の 2 点だけで、どちらも実行中に起きる確率は低い。

1. **実行中に壁時計が飛ぶ**(NTP の段差調整、手動変更、WSL2 のホストとの時刻同期)。
   飛ぶと、経過時間が負や巨大になり、誤った `burned out` や、待機が終わらない状態になりうる。
   WSL2 はホスト側とのずれを補正するために時計が動くことがあるので、長時間の実行では 0 ではない。
2. **`gettimeofday` が非推奨**: 評価者に指摘される可能性はあるが、課題自身が許容している。

| 選択肢 | 内容 | 利点 | 欠点 |
|---|---|---|---|
| A. 現状維持 | `gettimeofday` のまま | `timedwait` と時計が一致。変更不要 | 時計が飛ぶと誤動作しうる |
| B. `CLOCK_REALTIME` の `clock_gettime` に置換 | `now_microseconds` だけ差し替え | 非推奨関数を避ける。`timedwait` と一致のまま | 時計が飛ぶ問題は残る |
| C. 単調時計に変更 | `CLOCK_MONOTONIC` + `pthread_condattr_setclock` | 時計が飛んでも安全 | `pthread_condattr_setclock` が許可リスト外。使えない |
| D. 単調時計で計測し、`timedwait` の期限だけ壁時計で作る | 待機のたびに「残り時間」を単調時計で計算し、`REALTIME + 残り` を期限にする | 飛びの影響を小さくできる | 実装が複雑になる。待機中の飛びは防げない |

推奨: **A か B**。課題の要件に対して十分で、`timedwait` との時計の一致が保たれる。
B は変更が 1 関数だけで済むが、効果は「非推奨関数を避ける」という見た目の話にとどまる。
決めるのはユーザー。決まったら docs/decisions.md に記録する。

## 7. 参考(一般的な仕様。この調査では外部ページを開いていない)

- POSIX: `clock_gettime`、`gettimeofday`(obsolescent の注記)、`pthread_cond_timedwait`(既定の時計は `CLOCK_REALTIME`)、`pthread_condattr_setclock`
- Linux man-pages: `clock_gettime(2)`(各 CLOCK の説明)、`time(7)`、`vdso(7)`、`usleep(3)`

## 8. 追記: 内部は µs のまま、ms への変換は表示だけにする(ユーザーから提供された考え方)

主張の要点:
- 時間は取得できる最細の分解能(µs / ns)のまま内部で保持し、ms への切り捨ては表示時だけにする。
  途中で ms に丸めると、判定したい差(最小入力単位 1ms)と同じ大きさの誤差を持つ物差しになる。
- 例: burnout 100ms、最後の compile が 100999µs、確認が 200000µs。µs で比べると 99001µs で burnout ではないが、
  ms に切り捨てて比べると 200 - 100 = 100ms で burnout と誤判定する(早期誤判定)。
- 課題の 10ms 許容は「真の burnout から報告までの遅延」(スケジューリング、usleep の寝過ごし、監視間隔)の上限。
  避けられる丸め誤差まで許す意味ではない。

### 現コードの確認(grep 結果)
内部はすべて µs。ms への変換は表示の 1 箇所だけで、この考え方に合っている。
- 期限・閾値は `time_to_* * 1000LL`(ms → µs への変換で、情報は失わない):
  [priority.c:15](../../src/dongle/priority.c), [request.c:72](../../src/dongle/request.c), [coder.c:30-37](../../src/thread/coder.c),
  [monitor.c:16](../../src/thread/monitor.c), [log.c:84](../../src/util/log.c)
- µs → ms の切り捨ては [log_format.c:40](../../src/util/log_format.c) の表示のみ。比較・判定には使っていない。

問題なし。第5節の「表示は最大 1ms 小さく出る」は表示だけの話で、判定には影響しない。

## 9. 解説: 時刻の取得方法

流れ: ハードウェアのカウンタ(TSC など) → カーネルの時刻管理(基準時刻 + 換算係数。NTP の微調整は係数の変更で実現)
→ vDSO(共有ページを seqlock で読む。システムコールなし、1 回数十 ns) → libc の `gettimeofday` / `clock_gettime` → `timeval`(µs)/ `timespec`(ns)。
`gettimeofday` は ns の値を µs に切り捨てて返す。vDSO が使えない clocksource ではシステムコールになり、1 回数百 ns〜µs かかる
(WSL2 でどちらになるかは未確認。この課題の精度には影響しない)。

| 時計 | 基準 | 変動 |
|---|---|---|
| `CLOCK_REALTIME`(`gettimeofday` も同じ) | 1970-01-01 UTC からの経過 | 手動変更・NTP の段差で飛ぶ |
| `CLOCK_MONOTONIC` | 任意の起点(ブート時など) | 飛ばない(slew はある) |

このプロジェクトでの使い方:
- `now_microseconds()`([time.c](../../src/util/time.c))が `tv_sec * 1000000 + tv_usec` で 1 つの µs 値にする。`start` を開始時に 1 回保存し、ログは `(timestamp - start) / 1000`。
- 待機の期限は絶対 µs で持ち、[event.c](../../src/thread/event.c) で `timespec` にして `pthread_cond_timedwait` に渡す。
- ログの時刻は `simulation_mutex` を持った状態で取る([log.c](../../src/util/log.c))。行順と時刻順が一致する。

取得時の注意: 1 つの出来事には 1 回だけ取って使い回す / 起点を引いてから ms にする / `tv_sec` は `long long` にキャストしてから掛ける。
