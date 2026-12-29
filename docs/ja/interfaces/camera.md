# カメラとGenTLの関数

[English](../../interfaces/camera.md)

アプリから見た仮想カメラの姿です。理由と、v0.1でこれから足すものは [docs/requirements.md](../../requirements.md) にあります。設定ファイルはまだなく、決まった失敗が1つだけあります: [抜ける画像](#抜ける画像)。

## ファイル

`scripts/build.py` が、64ビットのLinuxかWindows用に、`camera_fault_lab.cti` を1つ作ります。アプリは、これをGenTLプロデューサーとして読み込みます。中にはインターフェースが1つ、カメラが1台あります。製造者は `CameraFaultLab`、型名は `FaultLabCamera` です。

## 機能

レジスタはすべて、符号なし、4バイト、リトルエンディアンです。

| 名前 | 型 | 読み書き | 値 |
| --- | --- | --- | --- |
| `Width` | 整数 | 読み取り | 320 |
| `Height` | 整数 | 読み取り | 240 |
| `PixelFormat` | 列挙 | 読み取り | `Mono8` |
| `PayloadSize` | 整数 | 読み取り | 76800 (バイト) |
| `AcquisitionMode` | 列挙 | 読み取り | `Continuous` |
| `AcquisitionStart` | コマンド | 1を書く | |
| `AcquisitionStop` | コマンド | 1を書く | |
| `TLParamsLocked` | 整数 | 読み書き | 最初は0 |

## 画像

- 番号は、撮影を開始するたびに1から始まり、1ずつ増えます。アプリは、バッファのフレームIDとして読みます。
- 画像は、1枚ごとに1画素ずつ動く濃淡です。画素の値は、x + 番号 の下位8ビットです。
- ストリームとカメラの両方が開始済みで、バッファがキューにあるとき、アプリが画像を待つと1枚作ります。フレームレートによる待ちはありません。

### 抜ける画像

カメラは、撮影のたびに10番の画像を作りますが、渡しません。アプリにエラーは返りません。9番の次に11番が届き、番号だけが抜けを示します。`STREAM_INFO_NUM_STARTED` は抜けた画像も数え、`STREAM_INFO_NUM_DELIVERED` は数えません。

## エラー

関数は、GenTLのエラーコードを返します。このカメラで決めたことは、次のとおりです。

- すでに開いているものを開くと、`GC_ERR_RESOURCE_IN_USE` を返します。
- 登録したバッファが `PayloadSize` より小さいと、`DSStartAcquisition` が `GC_ERR_BUFFER_TOO_SMALL` を返します。
- `EventGetData` は、時間内に画像が来ないと `GC_ERR_TIMEOUT`、`EventKill` の後は `GC_ERR_ABORT` を返します。
- 登録できるイベントは、新しいバッファの知らせだけです。ほかは `GC_ERR_NOT_IMPLEMENTED` を返します。
- カメラのポート以外に書き込むと、`GC_ERR_ACCESS_DENIED` を返します。

次の関数は、`GC_ERR_NOT_IMPLEMENTED` を返します。

- `GCGetPortURL`
- `GCReadPortStacked`
- `GCWritePortStacked`
- `EventGetDataInfo`
- `IFGetParentTL`
- `DevGetParentIF`
- `DSGetParentDev`
- `DSGetBufferChunkData`
- `DSGetNumBufferParts`
- `DSGetBufferPartInfo`
- `DSAnnounceCompositeBuffer`
- `DSGetBufferInfoStacked`
- `DSGetBufferPartInfoStacked`
- `DSGetNumFlows`
- `DSGetFlowInfo`
- `DSGetNumBufferSegments`
- `DSGetBufferSegmentInfo`
