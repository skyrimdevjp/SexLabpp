# PR #1 第3回敵対的レビュー対応報告

**対応前 HEAD:** `5e427dddff7d999ca47889d4a9ea2d85f31f9862`  
**対応後 HEAD:** `2380292889aab388091764b09d70d23c82a683bb`

## 総合判定

**S0/S1 実装・CMake 単体試験: PASS**  
**SexLabUtil DLL（xmake）: NOT RUN**（本環境に `xmake` 不在。手順は下記）

---

## 第2回報告の訂正

第2回では「`_tableEpoch` でロード後の古い解放を拒否」と **PASS** としたが、実装は **現在の表 epoch のみ** を照合しており、**解放側が保持する発行時 epoch と突き合わせていなかった**。そのため、ロード後に識別子が偶然再利用された場合の「古い通知」と「新しい占有」の区別が不十分だった。第3回で **`ownershipEpoch`（取得時トークン）を全解放経路で必須** とし、試験で訂正した。

---

## 必須1 — ロードをまたぐ所有権

| 操作 | 対応 |
|------|------|
| 互換枠解放 | `ReleaseCompatSlot(..., OwnershipEpoch)` — スロットの `ownershipEpoch` と一致必須 |
| Actor 予約解放 | `ReleaseActor` / 期限切れ収集 — 同 epoch のみ解放 |
| シーン解放 | `ReleaseScene` — 一致 epoch のみ |
| 遅延期限切れ | `CompatExpiration` に `ownershipEpoch` を保持 |

`ResetForLoad()` で表全体の epoch を進め、**取得時に返した `ownershipEpoch` を呼び出し元が保持**する契約に変更。

## 必須2 — 期限切れ通知の消失防止

- `CollectAndReleaseExpiredCompatSlots()` は期限切れを **`_pendingExpirations` にマージ**（`IsAlreadyPending` で重複抑制）。
- `TickExpirations()` は Collect の戻りを捨てず、**内部マージのみ**（二重マージなし）。
- `TryAcquireCompatSlot()` 先頭の `TickExpirations()` 経由でも通知は pending に残る。
- 消費側は `TakePendingExpirations()`（1 回でドレイン）。

## 必須3 — スレッド境界と軽量化

- スレッド未登録: `BindGameThreadFromCurrent()` 前は `IsGameThread()` → **false**（初期化前 API は拒否）。
- Actor 参照前にゲームスレッド検証。
- 不正スレッドの `IsActorReservedByOther` → **true**（未占有扱いにしない）。
- `Kagura::Shutdown` / `ResetForLoad` はオフスレッドで critical ログし処理スキップ（UNIT_TEST 時は静粛）。

---

## 単体試験（CMake）

```powershell
.\scripts\Build-KaguraCoreTests.ps1 -Configuration Debug
.\scripts\Build-KaguraCoreTests.ps1 -Configuration Release
```

**結果:** `Kagura ReservationTable tests: PASS`（Debug / Release）

**第3回追加分（`ReservationTableTests.cpp`）**

1. ロード後も同じ scene/gen/request でも **古い `ownershipEpoch` の解放拒否**
2. **他枠期限切れ後の `TryAcquire`** でも `TakePendingExpirations` に 1 件残る
3. **2 回 Tick** しても pending に重複登録されない
4. **未バインド／他スレッド** からの取得・予約・問い合わせ拒否

---

## SexLabUtil DLL（xmake）

リポジトリルートで（dotenv / VS 環境があるマシン）:

```powershell
cd E:\work\work_skyrim_backup\new\SexLabpp
xmake f -m debug -y
xmake build SexLabUtil
xmake f -m release -y
xmake build SexLabUtil
```

**本エージェント実行:** `where xmake` 失敗 → **NOT RUN**

---

## 変更ファイル（概要）

- `src/Kagura/Core/Types.h` — `ownershipEpoch`, `AcquiredCompatSlot`, `CompatExpiration`
- `src/Kagura/Core/ReservationTable.{h,cpp}` — 解放 API・pending 期限切れ
- `src/Kagura/Core/ThreadContext.cpp` — 未登録スレッドは非ゲーム扱い
- `src/Kagura/Kagura.cpp` — Shutdown スレッドチェック
- `src/Kagura/P1-S0-S1-Lifecycle.md` — 契約追記
- `tests/kagura/ReservationTableTests.cpp` — API 更新 + 第3回 4 ケース