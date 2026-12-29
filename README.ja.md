# camera-fault-lab

[English](README.md)

> カメラアプリの「うまくいかないとき」の処理を、実機なしで毎回同じ条件で試すための仮想カメラです。

## 概要

実物のカメラでは、狙った時に失敗を起こせないため、カメラアプリのエラー処理は試しにくいものです。この仮想カメラはGenTLで動き、設定ファイルで指定した番号の画像で、毎回同じ失敗を起こします。

- **抜け(drop):** 画像が届かず、番号が1つ飛ぶ。
- **途中切れ(incomplete):** 画像のデータが、一部だけ届く。
- **停止(stall):** 指定した時間、画像が届かない。
- **切断(disconnect):** カメラが応答しなくなる。

**状態:** 最初のバージョン(v0.1)の要求仕様が確定し、カメラをアプリから使えるようになりました。画像の大きさなどの[機能](docs/ja/interfaces/camera.md)を、読み書きできます。どの画像で失敗を起こすかは、[設定ファイル](docs/ja/interfaces/settings.md)に書きます。画像の抜けがなぜ問題かは、[2つの録画アプリ](samples/)が示します。各バージョンのファイルは[リリース](https://github.com/sa-kei728/camera-fault-lab/releases)にあります。作業は[Issue](https://github.com/sa-kei728/camera-fault-lab/issues)で進めます。

このプロジェクトはGenICamへの準拠を名乗るものではなく、EMVAとは無関係です。規格書とGenTL.hは、このリポジトリに入れません。

### 対応範囲

8ビットの白黒画像(`Mono8`)のテストパターンを、GenTLプロデューサーを読み込む64ビットのアプリに渡します。LinuxとWindowsで動きます。CIでは[Harvester](https://github.com/genicam/harvesters)を使って試験しています。v0.1では、次のことを再現しません。

- **別のプロセスとの取り合い:** 仮想カメラは、アプリごとに別々に作られます。実物と違い、2つのアプリが同時に開けます。
- **接続規格に固有の動き:** パケットの再送、IPアドレス、帯域の不足は扱いません。
- **抜き差しの通知:** 切断しても、カメラの一覧には残ります。
- **自分の画像:** 動画の再生や、写真の表示はできません。

## はじめに

### リリースしたバージョンを使う

[リリース](https://github.com/sa-kei728/camera-fault-lab/releases)から、使うシステムのzipファイルを取得して展開します。`CAMERA_FAULT_CONFIG` に[設定ファイル](docs/ja/interfaces/settings.md)(zipファイルの中の `samples/drop.yaml` など)を指定し、アプリに `camera_fault_lab.cti` を読み込ませてください。Linux用のファイルは、Ubuntu 24.04でビルドしています。Windows用のファイルには署名がないため、[スマート アプリ コントロール](docs/ja/development.md#windows-11のスマート-アプリ-コントロール)が止めることがあります。

この後の手順では、ソースからビルドします。

### 前提条件

- 64ビットのLinuxかWindows、Python、CMake、C++のコンパイラ。カメラは要りません。詳しくは [docs/ja/development.md](docs/ja/development.md) にあります。汎用の開発ツールは [docs/ja/tools.md](docs/ja/tools.md) を参照してください。

### セットアップ

```sh
python3 scripts/build.py
```

アプリがGenTLプロデューサーとして読み込む `camera_fault_lab.cti` ができます。最初のビルドで、GenICamの公式のパッケージから、`GenTL.h` と、試験に使うスキーマを取ります。[yaml-cpp](https://github.com/jbeder/yaml-cpp)のソースも、公式のリリースから取ります。

### 失敗を起こす

[Harvester](https://github.com/genicam/harvesters)を、専用の環境に入れます。

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-test.txt
```

30枚の録画を、先に失敗なしで、次に失敗ありで動かします。

```sh
CAMERA_FAULT_CONFIG=samples/normal.yaml .venv/bin/python samples/recorder_after.py build/linux/camera_fault_lab.cti build/video.y4m
CAMERA_FAULT_CONFIG=samples/drop.yaml .venv/bin/python samples/recorder_after.py build/linux/camera_fault_lab.cti build/video.y4m
```

1つ目は成功と報告します。2つ目は、10番の画像が届いていないと報告します。

```text
成功: 30枚を保存しました。
失敗: 番号 10 の画像が届いていません。
```

`samples/recorder_before.py` は番号を見ないので、どちらでも成功と報告します。自分のアプリを試すときは、`CAMERA_FAULT_CONFIG` に[自分の設定ファイル](docs/ja/interfaces/settings.md)を指定し、アプリに `.cti` ファイルを読み込ませてください。

WindowsのPowerShellでは、コマンドの前の行に `$env:CAMERA_FAULT_CONFIG = "samples/drop.yaml"` と書きます。Pythonは `.venv\Scripts\python.exe`、カメラは `build/windows/Release/camera_fault_lab.cti` です。Windows 11のスマート アプリ コントロールが、このファイルを止めることがあります。[ビルドと試験](docs/ja/development.md#windows-11のスマート-アプリ-コントロール)を見てください。

## 開発

```sh
python3 scripts/test.py
python3 scripts/check_docs.py
```

試験にはパッケージが要ります。[ビルドと試験](docs/ja/development.md)を見てください。

コーディングエージェントへの指示は [AGENTS.md](AGENTS.md)(英語)にあります。

## ドキュメント

- [要求仕様](docs/requirements.md)
- [要求と試験の対応表](docs/ja/coverage.md)
- [ビルドと試験](docs/ja/development.md)
- [設定ファイルとログ](docs/ja/interfaces/settings.md)
- [カメラとGenTLの関数](docs/ja/interfaces/camera.md)
- [開発ツール](docs/ja/tools.md)
- [エージェントハーネス](docs/ja/harness.md)
- [開発と保守のルール](docs/ja/rules.md)
- [脆弱性の報告](SECURITY.md)

## ライセンス

このリポジトリのコードと文書は[MIT License](LICENSE)です。GenTL.hなど、GenICamの部品と規格書は対象外で、それぞれの条件に従います。
