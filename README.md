# StepMania3.9(2026Codex版)

目前版本：**0.1**

平台：**Windows 10 / 11**

架構：**Win32 (x86) / x64**

所有程式碼皆由Codex產生(模型:GPT-5.6 Sol)。
這是以 StepMania 3.9 為基礎進行現代化與相容性改善的社群版本。目標是保留 StepMania 3.9 的操作與主題相容性，同時改善現代影片、音訊、輸入、畫面流暢度、64 位支援與 Unicode 檔名。

## 版本 0.1 更改內容

### 1：現代影片播放與 Discord Rich Presence

- 導入 FFmpeg 7.1 現代影片後端。
- 完成影片開檔、解碼、像素轉換、seek 與時間同步。
- 擴充 MP4、WebM、MKV 等現代容器辨識與播放。
- 已實機驗證 MP4 與 AV1 影片播放。
- Win32 保留舊版 AVI/MPEG 播放路徑作為相容回退。
- 修正紫色畫面、Gameplay 崩潰及影片貼圖格式問題。
- 加入 Discord Rich Presence，可顯示選歌、選單、遊玩中歌曲、難度與結算狀態。
- Discord 連線後的經過時間以單次遊戲階段計算，切換選單或歌曲不會重置。

###  2：輸入、判定與時間同步

- 健檢並改善 DirectInput 輸入時間戳。
- 加入視窗焦點變化與輸入時序診斷。
- 改善音符移動、音訊時間與遊戲時鐘之間的同步。
- 加入低負擔 frame-time 與 skip 診斷記錄。
- 原有精準度判定等級 1～8 及 JUSTICE 保留，未改變譜面判定視窗設計。
- 已實際遊玩驗證輸入與判定時序正常。

###  3：現代音訊與裝置穩定性

- 加入 WASAPI 音訊後端。
- 改善音訊裝置初始化、中斷與恢復處理。
- 改善遊戲執行中切換 Windows 輸出裝置的安全性。
- 加入音訊校正畫面與相關主題預設字串。
- 新版主題可顯示新選項；舊版主題缺少對應 metrics 時會使用程式預設值，不再因缺少字串而崩潰。
- 已實機驗證 MP3、Ogg/Vorbis 播放及選歌畫面切換輸出裝置。

###  4：OpenGL 與 Frame Pacing

- 建立 OpenGL、螢幕更新率、VSync 與 frame pacing 診斷紀錄。
- 改善無 VSync 時的 frame limiter 與幀時間穩定性。
- 預設無 VSync 幀率上限為 240 FPS，並提供 Unlimited 與 480 FPS 選項。
- VSync 仍可由使用者開啟或關閉。
- 改善 OpenGL 呈現等待與遊戲更新節奏，降低音符移動的微卡頓。
- `LogSkips=1` 時可記錄實際更新率、frame-time jitter、OpenGL presentation time、視窗焦點與 limiter 狀態。
- 已以 240 FPS 完成選歌、Gameplay、影片、輸入與貼圖回歸測試。

###  5：Win32 / x64 雙架構

- 保留 Win32 版，並建立獨立 x64 版本。
- 完成 SDL 1.2.6、Lua 5.0、libmad、libresample、Ogg/Vorbis 與 JPEG 的 x64 建置。
- 使用 Windows SDK 取代 x64 不相容的舊式 DDK 連結庫。
- Win32 與 x64 各自使用正確架構的 FFmpeg DLL，不共用二進位檔。
- 新增雙架構建置、PE 架構檢查與自動部署腳本。
- 兩個執行檔共用歌曲、主題、譜面與設定資料。
- 已在 x64 實機驗證選歌、Gameplay、MP3、Ogg、MP4 與 AV1。

###  6：Unicode 與日文路徑

- Windows 檔案系統邊界改用 UTF-16 API。
- 支援含日文、中文與其他 Unicode 字元的歌曲資料夾與檔名。
- 使用 `FindFirstFileW` / `FindNextFileW` 列舉檔案，並使用 Unicode 路徑開啟檔案。
- 修正載入視窗日文歌名的亂碼。
- 加入依執行檔位置自動校正工作目錄，可直接雙擊 `Program` 或 `Program-x64` 內的執行檔。
- 已實機驗證日文歌曲資料夾可讀取、播放並正常顯示遊戲內文字。

## 執行遊戲

| 架構 | 執行檔 | 適用情況 |
| --- | --- | --- |
| Win32 | `StepMania/Program/StepMania.exe` | 需要舊式 AVI/MPEG 後端或 32 位相容性 |
| x64 | `StepMania/Program-x64/StepMania64.exe` | 建議現代 64 位 Windows 使用 |

兩個版本共用 `StepMania` 目錄內的 `Songs`、`Themes`、`NoteSkins`、`Data` 與設定檔，但各自的 EXE 與 DLL 必須保持在獨立資料夾中。

## 建置

支援 Visual Studio 2022、MSVC v143 與 Windows 10/11 SDK。

- Visual Studio 方案：`src/StepMania3.9-2026Codex.sln`
- 雙架構自動建置：`Build-Release.cmd`
- 詳細說明：[`BUILDING.md`](BUILDING.md)

## 相容性說明

- 建議新安裝使用 x64；需要舊式影片回退時可選擇 Win32。
- 舊主題不需要補上新增選項的 metrics，缺少時會使用預設值。
- 本版保留 StepMania 3.9 譜面與主題架構，但大量修改過的舊社群素材仍應實際測試。
- 發行時請連同對應架構目錄中的 DLL 一併複製，不可只替換 EXE。

## 已知技術基礎

- 圖形：OpenGL 與 SDL 1.2.6
- 輸入：DirectInput 8
- 音訊：WASAPI 及舊版相容路徑
- 現代影片：FFmpeg 7.1
- Discord：內建 archived Discord RPC source

## 授權

StepMania 與各第三方元件仍分別適用其原有授權條款，請參閱專案與第三方目錄內的授權檔案。
