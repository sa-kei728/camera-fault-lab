# カメラとGenTLの関数

[English](../../interfaces/camera.md)

アプリから見た仮想カメラの姿です。理由は [docs/requirements.md](../../requirements.md) にあります。どの画像で失敗を起こすかと、最初の値は、[設定ファイル](settings.md)に書きます。下の「初期値」は、設定ファイルがないときの値です。

## ファイル

`scripts/build.py` が、64ビットのLinuxかWindows用に、`camera_fault_lab.cti` を1つ作ります。アプリは、これをGenTLプロデューサーとして読み込みます。中にはインターフェースが1つ、カメラが1台あります。製造者は `CameraFaultLab`、型名は `FaultLabCamera` です。

## 機能

名前と型は、SFNCに合わせています。

| 名前 | 型 | 読み書き | 値 |
| --- | --- | --- | --- |
| `DeviceVendorName` | 文字列 | 読み取り | `CameraFaultLab` |
| `DeviceModelName` | 文字列 | 読み取り | `FaultLabCamera` |
| `DeviceSerialNumber` | 文字列 | 読み取り | `0` |
| `Width` | 整数 | 読み書き (停止中) | 64〜4096、8刻み。最初は640。[動画](settings.md#動画)のときは固定 |
| `Height` | 整数 | 読み書き (停止中) | 64〜4096、2刻み。最初は480。動画のときは固定 |
| `PixelFormat` | 列挙 | 読み書き (停止中) | `Mono8` だけ |
| `TestPattern` | 列挙 | 読み書き (停止中) | 最初は `GreyHorizontalRampMoving`。ほかに `VerticalLineMoving` と `FrameCounter`: [模様](#模様)。動画のときは `Off` だけ |
| `AcquisitionMode` | 列挙 | 読み書き (停止中) | `Continuous` だけ |
| `AcquisitionStart` | コマンド | 1を書く | |
| `AcquisitionStop` | コマンド | 1を書く | |
| `AcquisitionFrameRate` | 小数 | 読み書き (停止中) | 1〜1000 Hz。最初は30か、動画の値。画像の[時刻](#時刻)を決める |
| `ExposureTime` | 小数 | 読み書き | 1〜1000000 µs。最初は10000。値を持つだけで、画像と時刻には影響しない |
| `PayloadSize` | 整数 | 読み取り | 1枚のバイト数。幅×高さ |
| `TLParamsLocked` | 整数 | 読み書き | 0か1。最初は0 |

「停止中」の機能は、次のどれかの間は変えられません: `AcquisitionStart` から `AcquisitionStop` まで、`DSStartAcquisition` から `DSStopAcquisition` まで、`TLParamsLocked` が1の間。

範囲と刻みは、説明XMLが伝え、カメラも確かめます。カメラのポートへ直接書いても、範囲の外の値は入りません。

レジスタは、整数が符号なしの4バイト、小数が8バイトのIEEE 754で、どちらもリトルエンディアンです。1回の書き込みは、ちょうど1つのレジスタにします。

## 画像

- 番号は、撮影を開始するたびに1から始まり、1ずつ増えます。アプリは、バッファのフレームIDとして読みます。
- 画素の値は、模様、大きさ、番号だけで決まります。設定ファイルに[動画](settings.md#動画)があるときは、動画の画素です。
- 画像は、ストリームとカメラの両方が開始すると来ます。1枚ずつをいつ作るかは、設定ファイルの[進み方](settings.md#進み方)で決まります。
- 初期値の `realtime` では、キューにバッファがないと画像が抜けます。`STREAM_INFO_NUM_UNDERRUN` が、その枚数を数えます。
- `wait` では、バッファがキューにあるとき、アプリが画像を待つと1枚作ります。フレームレートによる待ちはなく、`STREAM_INFO_NUM_UNDERRUN` は0のままです。
- 設定ファイルの `drop` で抜けた画像を、`STREAM_INFO_NUM_STARTED` は数え、`STREAM_INFO_NUM_DELIVERED` は数えません。

### 模様

- `GreyHorizontalRampMoving`: 濃淡です。画素の値は x + 番号 の下位8ビットで、1枚ごとに1画素ずつ動きます。
- `VerticalLineMoving`: 黒地に、幅1画素の白い縦線です。xの位置は、番号を幅で割った余りです。
- `FrameCounter`: 濃淡の中央に黒い箱を置き、番号を白い数字で描きます。

`FrameCounter` の番号は6桁以上で、足りない桁は0で埋めます。数字は、画像に入る範囲で最も大きくします。幅が足りないときは、下の桁だけを残します。

### 時刻

バッファの時刻は、番号÷`AcquisitionFrameRate` です。撮影の開始からの時間を、ナノ秒で表します。`stall` が起きた後は、その時間も足します。アプリがいつ受け取っても変わらないので、何度動かしても同じです。`BUFFER_INFO_TIMESTAMP` と `BUFFER_INFO_TIMESTAMP_NS` は、同じ値を返します。

## エラー

関数は、GenTLのエラーコードを返します。このカメラで決めたことは、次のとおりです。

- すでに開いているものを開くと、`GC_ERR_RESOURCE_IN_USE` を返します。
- 登録したバッファが `PayloadSize` より小さいと、`DSStartAcquisition` が `GC_ERR_BUFFER_TOO_SMALL` を返します。
- `EventGetData` は、時間内に画像が来ないと `GC_ERR_TIMEOUT`、`EventKill` の後と、待っている間にイベントの登録が解除されたときは `GC_ERR_ABORT` を返します。すぐに登録し直しても同じです。
- 登録できるイベントは、新しいバッファの知らせだけです。ほかは `GC_ERR_NOT_IMPLEMENTED` を返します。
- 範囲の外の値や、刻みに合わない値を書くと、`GC_ERR_INVALID_VALUE` を返します。
- 撮影中に変えられない機能に撮影中に書くと、`GC_ERR_ACCESS_DENIED` を返します。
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

## 互換性

新しいバージョンでも変えないもの:

- ファイル名 `camera_fault_lab.cti` と、カメラのベンダー名とモデル名。
- 機能の名前、型、値。新しいバージョンで、機能や値が増えることはあります。
- 画像の番号と時刻と、それぞれの失敗のアプリからの見え方。

どのバージョンでも変わることがあるもの:

- エラーの文。
- `GC_ERR_NOT_IMPLEMENTED` を返す関数。新しいバージョンで使えるようになることがあります。
- C++のコード。アプリ向けのものは `.cti` ファイルだけです。

1.0より前は、真ん中の番号が上がるバージョンで、この約束を破ることがあります。そのときは、リリースノートに書きます。
