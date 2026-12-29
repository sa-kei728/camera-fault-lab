# 説明XMLが、カメラの機能になるまで

`n.Width.value = 72` と書いたとき、カメラとアプリの間で何が起きるかのメモ。このリポジトリのカメラ (Issue 4) を例にする。

## 3つの規格の分担

| 規格 | 決めていること | このカメラでの例 |
|---|---|---|
| SFNC | 機能の名前と型 | 幅は `Width` という名前の整数 |
| GenApi | 機能とレジスタの対応を書くXMLの形 | `Width` の値は、0x1010番地の4バイトにある |
| GenTL | レジスタを読み書きする関数 | `GCReadPort`、`GCWritePort` |

アプリは `Width` という名前だけを知っていればよい。番地はカメラごとに違ってよく、説明XMLがその違いを隠す。

## 幅の説明

カメラが返す説明XMLから、幅に関わるところ。

```xml
<Integer Name="Width" NameSpace="Standard">
  <Visibility>Beginner</Visibility>
  <pIsLocked>TLParamsLocked</pIsLocked>
  <pValue>WidthReg</pValue>
  <Min>64</Min>
  <Max>4096</Max>
  <Inc>8</Inc>
</Integer>
<IntReg Name="WidthReg">
  <Address>0x1010</Address>
  <Length>4</Length>
  <AccessMode>RW</AccessMode>
  <pPort>Device</pPort>
  <Cachable>NoCache</Cachable>
  <Sign>Unsigned</Sign>
  <Endianess>LittleEndian</Endianess>
</IntReg>
```

- `Integer` はアプリに見せる機能、`IntReg` は値が入っている場所。
- `p` で始まる要素は、別の要素を名前で指す。`pValue` は値の場所、`pIsLocked` は「これが0でない間は書けない」、`pPort` は読み書きの相手。
- 要素の順番はスキーマが決めている。`Min` を `pValue` の前に書くだけで、検証に落ちる。
- `Endianess` は、規格のほうのつづり。`Endianness` と直すと落ちる。

## 72を書くと起きること

1. GenApiが `TLParamsLocked` を読む。1なら、ここで `AccessException` になる。
2. GenApiが範囲と刻みを確かめる。65なら、ここで `OutOfRangeException` になる。
3. GenApiが72を4バイトにし、`GCWritePort` で0x1010番地に書く。
4. カメラが、撮影中でないことと、範囲と刻みを、もう一度確かめてから値を変える。

1と2で止まった値は、カメラに届かない。4は、GenApiを使わずにレジスタへ直接書くアプリのためにある。

## 撮影中に幅を変えられない仕組み

`TLParamsLocked` は、アプリの側が書く機能。Harvesterは撮影を始めるときに1を、止めるときに0を書く。説明XMLの `pIsLocked` がこれを見るので、幅は撮影中だけ書けなくなる。

これはアプリが `TLParamsLocked` を書くことを当てにした仕組みなので、書かないアプリには効かない。そこでこのカメラは、撮影を始めたことを自分でも覚えておき、幅の書き込みを断る。

## 機能の型

| 型 | このカメラの機能 | 値の置き場所 |
|---|---|---|
| `Integer` | `Width`、`Height`、`PayloadSize`、`TLParamsLocked` | `IntReg` |
| `Float` | `ExposureTime`、`AcquisitionFrameRate` | `FloatReg` |
| `Enumeration` | `PixelFormat`、`TestPattern`、`AcquisitionMode` | `IntReg`。名前と数の対応はXMLにある |
| `Command` | `AcquisitionStart`、`AcquisitionStop` | `IntReg`。実行すると `CommandValue` の値を書く |
| `String` | `DeviceVendorName` など | XMLの中。変わらないので、レジスタは使わない |

## vikyとの違い

[viky-flow.md](viky-flow.md) の「自作するときに決めること」は、次のように決めた。理由は [D-4](../docs/decisions/D-4.md) にある。

- **範囲の外の値:** カメラの側でも断る。
- **`PayloadSize`:** いつも幅×高さ。
- **撮影中のWidth:** 変えられない。

## 手元で試す

```bash
.venv/bin/python tests/test_features.py build/linux/camera_fault_lab.cti
```

`tests/test_features.py` の `EDGES` に、受け付ける値と断る値の一覧がある。
