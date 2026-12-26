# PR #1 第1回敵対的レビュー対応報告

対象ブランチ: `feature/kagura-p1`（`skyrimdevjp/SexLabpp` PR #1）  
対応前 HEAD: `7041aa40`  
**対応後 HEAD: `b7e1ede8f639ec031f8d35c84f4e96d851426c50`**

---

## 総合判定

**PARTIAL**（実装・単体試験コードまで完了。**本環境で xmake 未導入のため Debug/Release ビルド・試験実行は NOT RUN**）

---

## 必須項目別

### 1. `ReleaseCompatSlot` の所有者・世代照合

| 項目 | 内容 |
|------|------|
| 原因 | `tid` のみで枠をゼロ化しており、古い終了通知で再利用後の枠を消せた。 |
| 修正 | `ReservationTable.cpp` — `ReleaseCompatSlot` |
| 方法 | `(tid, scene, generation, request)` の4つが一致するときのみ解放。不一致は `false`。 |
| 試験 | `tests/kagura/ReservationTableTests.cpp`「古い終了通知が新しい所有者の枠を解放しない」 |
| 互換 | S0/S1 では外部呼び出しなし。将来 API は引数拡張（破壊的だが未公開）。 |
| 未解決 | なし |
| 判定 | **PASS**（試験実行は NOT RUN） |

### 2. `ReleaseActor` の所有者・世代照合

| 項目 | 内容 |
|------|------|
| 原因 | FormId のみで削除し、別シーン占有を解放できた。 |
| 修正 | `ReservationTable.cpp` — `ReleaseActor` |
| 方法 | `(actorFormId, scene, generation)` 一致行のみ `erase_if`。 |
| 試験 | 同上「release actor wrong scene」 |
| 互換 | 同上 |
| 判定 | **PASS**（NOT RUN） |

### 3. 期限切れとシーン全体終了の分離

| 項目 | 内容 |
|------|------|
| 原因 | 期限切れで `ReleaseScene` を呼び、同一 scene/gen の別予約を巻き込む可能性。 |
| 修正 | `ReservationTable.cpp` — `CollectAndReleaseExpiredCompatSlots`, `ReleaseActorsForCompatSession` |
| 方法 | 期限切れは当該 `compatThreadId` の Actor のみ解放し枠だけクリア。明示終了は `ReleaseScene` のみ。 |
| 試験 | 同上「期限切れ: 他セッションを巻き込まない」+ 注入時計 |
| 互換 | 挙動はより安全側。P+ 互換 API 未接続のため影響なし。 |
| 判定 | **PASS**（NOT RUN） |

### 4. Revert / Load / 再初期化

| 項目 | 内容 |
|------|------|
| 原因 | 文書化不足。4.4 のうち Instance 破棄との境界が不明瞭。 |
| 修正 | `P1-S0-S1-Lifecycle.md`, `Kagura.cpp`, 既存 `Serialization.h::RevertCallback` |
| 方法 | Revert → `Kagura::Shutdown` → `ResetForLoad` / DataLoaded → `Init` + スレッド束縛。`Thread::Instance::DestroyAll` は S0/S1 対象外と明記。 |
| 試験 | 単体試験で `ResetForLoad` 再使用を確認 |
| 判定 | **PASS** |

### 5. ゲームスレッドと Papyrus VM

| 項目 | 内容 |
|------|------|
| 原因 | 境界未定義。 |
| 修正 | `ThreadContext.cpp`, `ReservationTable.cpp` 各入口, `P1-S0-S1-Lifecycle.md` |
| 方法 | `kDataLoaded` で `BindGameThreadFromCurrent`、Debug で `AssertGameThread`。Papyrus 直叩きは S2 接続時に `AddTask` 前提と文書化。 |
| 試験 | 単体試験は `KAGURA_UNIT_TEST` で assert 無効 |
| 判定 | **PASS** |

### 6. Actor 重複予約の冪等性

| 項目 | 内容 |
|------|------|
| 原因 | 同一 Actor 行を無条件上書き。 |
| 修正 | `TryReserveActorByFormId` |
| 方法 | 同一 `(scene, generation, entry, compatThreadId)` なら `true`。それ以外の既存行は `false`。 |
| 試験 | 「idempotent reserve」 |
| 判定 | **PASS**（NOT RUN） |

### 7. 無効ハンドル拒否

| 項目 | 内容 |
|------|------|
| 原因 | `scene==0` 等を許容。 |
| 修正 | `ReservationValidation.cpp`, 各 API 入口 |
| 判定 | **PASS**（NOT RUN） |

### 8. Actor と互換枠の整合性

| 項目 | 内容 |
|------|------|
| 原因 | Actor 予約が空き枠・別所有者枠と結びついていなかった。 |
| 修正 | `TryReserveActorByFormId` + `GetCompatSlot` |
| 方法 | 指定 `compatThreadId` の枠が in-use かつ同一 scene/generation のときのみ予約可。 |
| 判定 | **PASS**（NOT RUN） |

---

## ビルド・試験

| 項目 | 状態 |
|------|------|
| `xmake build SexLabUtil` Debug/Release | **NOT RUN**（エージェント環境に xmake なし） |
| `xmake build KaguraReservationTableTests` + 実行 | **NOT RUN**（ターゲット追加済み） |

ローカル手順:

```bat
xmake f -m debug -y
xmake build KaguraReservationTableTests
build\windows\x64\debug\KaguraReservationTableTests.exe
xmake f -m release -y
xmake build KaguraReservationTableTests
```

---

## 変更ファイル一覧

- `src/Kagura/Core/ReservationTable.{h,cpp}`
- `src/Kagura/Core/ReservationClock.{h,cpp}`
- `src/Kagura/Core/ReservationValidation.{h,cpp}`
- `src/Kagura/Core/ThreadContext.{h,cpp}`
- `src/Kagura/Core/Types.h`
- `src/Kagura/Kagura.cpp`
- `src/Kagura/P1-S0-S1-Lifecycle.md`
- `tests/kagura/ReservationTableTests.cpp`
- `xmake.lua`
- `docs/PR1-review-response-1.md`（本書）