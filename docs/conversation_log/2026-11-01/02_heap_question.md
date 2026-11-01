# 2026-11-01 heap についての質問

開始: 2026-11-01

## 依頼

- 「heapってなに?」(`include/codexion_types.h` を開いた状態で)

## 回答の要点

- 二分ヒープ(親 ≤ 子、先頭が常に最小、配列で持つ、追加・削除 O(log n))の説明
- メモリの「ヒープ領域」とは別物であること
- 本プロジェクトでは各ドングルの待ち行列として `t_heap` を自作し、先頭の要求にだけドングルを渡す。
  FIFO/EDF は `key` の入れ方で切り替える

## 作成したファイル

- `docs/research/2026-11-01_heap.md`

## 決定事項・未決事項

- なし

## 追加の質問: `size` と `capacity` の違い

- `capacity` は枠の数(2、固定)、`size` は今入っている数(0〜2、push/remove で増減)と回答
- `docs/research/2026-11-01_heap.md` に追記

## 追加の質問: `finished_count` とは

- 必要回数(`number_of_compiles_required`)のコンパイルを終えたコーダーの人数。`src/util/log.c` で
  `compiles` がちょうど必要回数になった瞬間に +1、全員(`number_of_coders`)そろったら `stop = 1`
- `simulation_mutex` で守る。各コーダーを1回しか数えないよう `==` で判定している、と回答
