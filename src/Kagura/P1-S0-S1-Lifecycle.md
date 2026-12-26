# Kagura P1 S0/S1 — Load / Revert / Init

## イベントと責務

| 順序 | SKSE / co-save | Kagura（S0/S1） |
|------|----------------|-----------------|
| Revert（ロード直前の巻き戻し） | `Serialization::Serialize::RevertCallback`（**ゲームスレッド**） | `Kagura::Shutdown()` → `ResetForLoad()`（**ownershipEpoch 発行値が無効化**） |
| 適用後 | フォーム・セーブデータが載る | 占有表は co-save に保存しない |
| `kDataLoaded` | ゲームデータ利用可能 | `Kagura::Init()` → **ゲームスレッド束縛** → `ResetForLoad()`（再度 epoch 更新・空の占有表） |
| `kPostLoadGame` | SexLabpp 既存処理 | S0/S1 では占有表に追加操作なし |
| 新規ゲーム | Revert → Load → `kDataLoaded` の通常経路 | 上記と同じ |

**Revert と `kDataLoaded` の両方で `ResetForLoad` が走る**のは意図的です。解放 API は **`TryAcquireCompatSlot` で受け取った `ownershipEpoch`** を必須とし、ロード後に同じ scene/gen/request/tid でも古い epoch では変更できません。

期限切れは `CollectAndReleaseExpiredCompatSlots` / `TickExpirations` 経由で **`TakePendingExpirations` まで保持**（捨てない・重複登録しない）。

## S0/S1 で行わないこと

- `Thread::Instance::DestroyAll()` の Revert 追加（`シーン進行のC++化計画.md` 4.4 — **P2 以降**）
- co-save への占有表シリアライズ
- Papyrus から占有表への直接アクセス（**ゲームスレッドの `AddTask` 経由** — 接続は S2 以降）

## EntryKind（互換 15 枠）

| 値 | S0/S1 |
|----|--------|
| `CompatApi` | 互換枠経由の Actor 予約のみ許可 |
| `NativeApi` | **拒否**（Native 経路は 15 枠非依存。S2 以降で実装） |
| `None` / 未知 | **拒否**（状態変更なし） |

## 期限切れ

- `CollectAndReleaseExpiredCompatSlots()` が **通知ベクトルを返す**（捨てない契約）。呼び出し側は S2 でキュー処理へ接続予定。
- 期限切れ枠は Actor を解放し、枠インデックスを再利用可能にする。同一 `SceneHandle` で別 `RequestId` の非期限枠は巻き込まない。