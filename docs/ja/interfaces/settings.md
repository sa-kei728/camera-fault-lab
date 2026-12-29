# 設定ファイルとログ

[English](../../interfaces/settings.md)

どの画像がどう失敗するかを、YAMLファイルに書きます。理由は [docs/requirements.md](../../requirements.md)、アプリから見た姿は[カメラとGenTLの関数](camera.md)にあります。

## ファイルを指定する

アプリを始める前に、環境変数 `CAMERA_FAULT_CONFIG` にファイルのパスを入れます。パスには、空白や日本語などの文字があってもかまいません。

```sh
CAMERA_FAULT_CONFIG=samples/drop.yaml python3 my_application.py
```

PowerShellでは、次のようにします。

```powershell
$env:CAMERA_FAULT_CONFIG = "samples\drop.yaml"
```

カメラは `GCInitLib` のたびにファイルを読みます。変更は、次に呼ばれた時から効きます。環境変数がないか空のときは、下の表の「初期値」で動き、失敗は起こしません。

### 失敗を起こさない設定

[samples/normal.yaml](../../../samples/normal.yaml) は、失敗を起こしません。先にこの設定でアプリを試し、すべての画像が届き、何も報告しないことを確認してください。次に、[samples/drop.yaml](../../../samples/drop.yaml) のような失敗を起こす設定で試します。こうすると、アプリが失敗に気づくことと、起きていない失敗を報告しないことの両方が分かります。

## 例

```yaml
camera: {width: 640, height: 480, fps: 30, pattern: ramp}
pace: wait
log: faults.jsonl
faults:
  - {frame: 120, kind: drop}
  - {frame: 200, kind: incomplete, filled: 0.5}
  - {frame: 300, kind: stall, ms: 1500}
  - {frame: 500, kind: disconnect, start: 1}
```

## 項目

ファイルの文字コードはUTF-8です。どの項目も省けます。

| 名前 | 値 | 初期値 |
| --- | --- | --- |
| `camera` | カメラを開いた時の機能の値。下の表を参照 | |
| `pace` | `realtime` か `wait`: [画像を作る時](#進み方) | `realtime` |
| `log` | [ログ](#ログ)のパス。相対パスは、設定ファイルのあるフォルダーから数える | ログなし |
| `faults` | [失敗](#失敗)の一覧 | なし |

`camera` の項目は次のとおりです。アプリは後から、[機能](camera.md#機能)で変えられます。範囲は同じです。

| 名前 | 値 | 初期値 |
| --- | --- | --- |
| `width` | 64〜4096、8刻み | 640 |
| `height` | 64〜4096、2刻み | 480 |
| `fps` | 1秒に1〜1000枚 | 30 |
| `pattern` | `ramp` (`GreyHorizontalRampMoving`)、`line` (`VerticalLineMoving`)、`counter` (`FrameCounter`) | `ramp` |

### 進み方

- `realtime`: 実物のカメラのように、フレームレートどおりに画像が来ます。空いたバッファがないと画像が抜けるので、結果はアプリの速さで変わります。
- `wait`: アプリが求めた時に画像を作ります。アプリが遅くても画像は抜けず、何度動かしても同じ結果になります。試験にはこちらを使います。

### 失敗

| 名前 | 値 |
| --- | --- |
| `frame` | 画像の番号。1以上。必須 |
| `kind` | `drop`、`incomplete`、`stall`、`disconnect` のどれか。必須 |
| `filled` | `incomplete` だけで使い、そこでは必須。画像のうち届く割合。0以上1未満。端数のバイトは切り捨てる |
| `ms` | `stall` だけで使い、そこでは必須。画像が来ない時間。1〜600000ミリ秒 |
| `start` | 失敗を起こす撮影の回。1以上。省くと、毎回起こす |

撮影の回数は、アプリがプロデューサーを最初に読み込んだ時から数えます。カメラを閉じても、`GCCloseLib` を呼んでも、ファイルの読み込みを解除しても、回数は戻りません。プロデューサーは、プロセスが終わるまでメモリに残ります。そのため、ファイルを読み込み直す `Harvester` の `update` の後も、回数は続きます。

- `drop`: 画像が届きません。エラーは出ず、番号だけが抜けを示します。
- `incomplete`: 画像の先頭の部分だけが届きます。`BUFFER_INFO_IS_INCOMPLETE` は真、`BUFFER_INFO_SIZE_FILLED` は届いた大きさ、`BUFFER_INFO_DATA_SIZE` は本来の大きさです。
- `stall`: その画像と後の画像が、すべてこの時間だけ遅れて届きます。時刻も同じだけ遅れます。
- `disconnect`: その画像も、後の画像も届きません。画像待ちと機能の読み書きは、アプリがカメラを開き直すまで `GC_ERR_IO` を返します。

`wait` では、手前の画像がすべて渡った後、アプリが次の画像を求めた時に、停止や切断が始まります。

### Harvesterでの失敗の見え方

Harvester 1.4.3では、次の失敗の見え方が変わります。

- `incomplete`: `fetch` はその画像を飛ばし、次の画像を返します。`try_fetch` は、時間切れと同じ `None` を返します。欠けた画像が来たことは、`Events.INCOMPLETE_BUFFER` のコールバックと、Harvesterのログの警告でしか分かりません。
- `disconnect`: `fetch` が `IoException` を出します。`ImageAcquirer` の1回目の `destroy` も、カメラが停止の命令に答えないので同じ例外を出し、カメラは開いたままになります。`destroy` をもう一度呼び、`Harvester` の `update` を呼んでから、`ImageAcquirer` を作り直してください。`with` のブロックは、`destroy` を1回しか呼びません。

## 誤り

ファイルに誤りがあると、カメラは起動しません。`GCInitLib` が `GC_ERR_ERROR` を返します。Harvesterでは例外が出ず、カメラの一覧が空になるだけです。そのため、理由をファイル名と行番号を付けて、標準エラー出力にも書きます。行番号が付かないのは、ファイルを読めないときだけです。

```text
camera-fault-lab: /home/me/settings.yaml:7: unknown name "frames" in a failure
```

次のものを誤りとします。

- ファイルを読めない、YAMLになっていない、または2つ目のYAMLの文書がある。
- 知らない名前がある、または同じ名前が2回ある。
- 値がない、形が違う、または範囲の外にある。
- 同じ回の同じ番号に、失敗が2つある。
- ログを書けない、またはログが設定ファイル自身になっている。

## ログ

起きた失敗を、1件につき1行のJSONで書きます。項目の名前は設定ファイルと同じです。

```json
{"start": 1, "frame": 120, "kind": "drop"}
{"start": 1, "frame": 200, "kind": "incomplete", "filled": 0.5}
{"start": 1, "frame": 300, "kind": "stall", "ms": 1500}
{"start": 1, "frame": 500, "kind": "disconnect"}
```

- `start` はいつもあり、何回目の撮影かを表します。
- 時刻は書きません。`wait` なら、同じ設定で同じファイルになります。
- 起きなかった失敗は書きません。たとえば、`incomplete` にする画像がバッファ不足で抜けたときは、その行がありません。
- 1行ごとにすぐ書き出します。アプリが落ちても残ります。
- プロセスがプロデューサーを最初に読み込んだ時に、空から始めます。同じプロセスが `GCInitLib` をもう一度呼んだときは、読み込みを解除した後でも、同じファイルの続きに書きます。フォルダーは先に作っておいてください。
