# Kagura P1 S0/S1 — Load / Revert / Init

## イベントと責務

SKSE のメッセージは **起動後の初回データ読み込みで一度だけ** `kDataLoaded` が来るのが通常です。**セーブを切り替えてロードしても `kDataLoaded` は再送されません**。占有表のリセットは **cosave の Revert（ロード直前）** を主軸に設計します。

| 状況 | SKSE / co-save | Kagura（S0/S1） |
|------|----------------|-----------------|
| **初回**（プラグイン読み込み後） | `kDataLoaded` | `Kagura::Init()` → ゲームスレッド束縛 → `ResetForLoad()` |
| **セーブ／ロード**（2 回目以降のロード） | `Serialization::RevertCallback`（**ゲームスレッド**） | `Kagura::Shutdown()` → `ResetForLoad()` のみ（`Init` は再実行されない） |
| 適用後 | フォーム・セーブデータが載る | 占有表は co-save に保存しない |
| `kPostLoadGame` | SexLabpp 既存処理 | S0/S1 では占有表に追加操作なし |

**コード上の `Init` フック位置は現状の `kDataLoaded` のまま**（初回束縛用）。ロードごとのクリアは Revert 経路で足りる。

## 所有権トークン（`ownershipEpoch`）

- `ResetForLoad()` でカウンタを進め、表を空にする（ロード境界の一括無効化）。
- **`TryAcquireCompatSlot` のたびにカウンタを進め、その値をスロットに発行する**（同一ロード内の枠再利用でもトークンは必ず変わる）。
- 解放 API は取得時に受け取った `ownershipEpoch` 必須。遅延した古い終了通知は不一致で拒否される。

## 期限切れ通知（pending）

- `CollectAndReleaseExpiredCompatSlots` / `TickExpirations` で `_pendingExpirations` にマージし、`TakePendingExpirations()` で取り出す（取得経路で捨てない・重複登録しない）。
- **`ResetForLoad()` は `_pendingExpirations.clear()` する**（前ロード由来の通知は破棄）。S0/S1 では消費先未実装のため、ここで直接のゲーム不具合は想定しない。
- **S2 契約（予定）:** 通知消費側はロード跨ぎの pending に依存しない。Revert で占有が消えたあと、シーン／要求キュー側に孤児状態が残らないよう片付けを接続する。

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

## 期限切れ（枠）

- `CollectAndReleaseExpiredCompatSlots()` が **通知を pending へ**（上記）。呼び出し側は S2 でキュー処理へ接続予定。
- 期限切れ枠は Actor を解放し、枠インデックスを再利用可能にする。同一 `SceneHandle` で別 `RequestId` の非期限枠は巻き込まない。