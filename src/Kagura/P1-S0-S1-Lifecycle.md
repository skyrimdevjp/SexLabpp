# Kagura P1 S0/S1 — Load / Revert / Init（`シーン進行のC++化計画.md` 4.4 との関係）

## 責務（本 PR の範囲）

| 順序 | イベント | Kagura の処理 |
|------|----------|----------------|
| 1 | `Serialization::Serialize::RevertCallback` | `Kagura::Shutdown()` → `ReservationTable::ResetForLoad()` |
| 2 | セーブデータ適用・フォーム再構築 | （S0/S1 では co-save に占有表は書かない） |
| 3 | `SKSE::MessagingInterface::kDataLoaded` | `Kagura::Init()` → ゲームスレッド ID を束縛 → `ResetForLoad()` |

## S0/S1 で**やらない**こと（4.4 のうち P2 以降）

- `Thread::Instance::DestroyAll()` の Revert への追加（生 `RE::Actor*` の Instance 破棄）
- co-save への占有表シリアライズ
- Papyrus からの直接 API 呼び出し（将来は `SKSE::GetTaskInterface()->AddTask` でゲームスレッドに寄せる）

## スレッド境界

- **占有表・互換枠**: ゲーム（メイン）スレッドのみ（`Core::BindGameThreadFromCurrent` / `AssertGameThread`）。
- **Papyrus VM**: S0/S1 では占有表に触れない。接続時はタスクキュー経由とする（PR #1 第5項）。