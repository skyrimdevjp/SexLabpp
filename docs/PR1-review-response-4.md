# PR #1 第4回敵対的レビュー対応報告

**対応前 HEAD:** `a86f1cb5ff85ce5a6e94417e60209192cc5f5214`  
**対応後 HEAD:** `6a5fe2147142f207b4293b2a27bb997bcec4ceeb`

## 総合判定

**実装・CMake 単体試験: PASS（下記）**  
**SexLabUtil DLL（xmake）: NOT RUN**（エージェント環境。手順は下記）

---

## P1-13 — 同一ロード内の再取得と古い解放通知

**対応:** `AllocateOwnershipEpoch()` を追加。`ResetForLoad()` と **`TryAcquireCompatSlot` の成功ごと** にカウンタを進め、発行値をスロットに記録。枠再利用後もトークンは必ず変わる。

**試験:** 取得 → 解放 → 同識別子で再取得 → **旧トークンでの `ReleaseCompatSlot` 拒否**（`ReservationTableTests.cpp`）。

## P1-14 — ロード時の pending 消失

**S0/S1:** 実装変更なし（`ResetForLoad` で `_pendingExpirations.clear()` は維持）。

**設計:** `P1-S0-S1-Lifecycle.md` に **S2 契約**を追記 — 消費側はロード跨ぎ pending に依存せず、Revert 後にシーン／要求側の孤児状態を残さない接続を S2 で行う。

## P2-04 — ロード手順書

**訂正:** `kDataLoaded` はセーブ切替ごとに再送されない旨を明記。ロードごとの占有クリアは **Revert → `Shutdown` → `ResetForLoad`** を主軸とし、`Init` は初回 `kDataLoaded` の束縛用であることを記載（**コードのフック位置は未変更**）。

---

## 単体試験

```powershell
.\scripts\Build-KaguraCoreTests.ps1 -Configuration Debug
.\scripts\Build-KaguraCoreTests.ps1 -Configuration Release
```

## SexLabUtil DLL（xmake）

```powershell
cd E:\work\work_skyrim_backup\new\SexLabpp
git rev-parse HEAD
xmake f -p windows -a x64 -m debug --skyrim_runtime=se -y
xmake build SexLabUtil
xmake f -p windows -a x64 -m release --skyrim_runtime=se -y
xmake build SexLabUtil
```