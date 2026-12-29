# ビルドと試験

[English](../development.md)

手元のPCでもCIでも、同じコマンドを使います。Windowsでは、`python3` の代わりに `py` と書きます。

## 前提条件

- 64ビットのLinuxかWindows。
- Python 3.12以降。
- CMake 3.25以降と、C++17のコンパイラ。Ubuntuでは `cmake` と `g++` のパッケージです。Windowsでは、Visual Studioの「C++によるデスクトップ開発」に両方が入っています。

## ビルド

```sh
python3 scripts/build.py
```

結果は `build/linux/camera_fault_lab.cti` か `build/windows/Release/camera_fault_lab.cti` です。

最初のビルドで、EMVAのサイトにある[GenICamのパッケージ](https://www.emva.org/standards-technology/genicam/genicam-downloads/)から `GenTL.h` と、説明XMLの試験に使うスキーマを取り、ハッシュを確かめます。要求は2回、合わせて19KBだけで、次からのビルドでは送りません。サイトに断られたら、少なくとも翌日まで待つか、自分でパッケージから取り出して `build/gentl/GenTL.h` と `build/gentl/GenApiSchema_Version_1_1.xsd` に置いてください。これらのファイルは、決してコミットしません。

yaml-cppのソース(1MB)も[GitHubのリリース](https://github.com/jbeder/yaml-cpp/releases/tag/yaml-cpp-0.9.0)から取り、ハッシュを確かめて、`.cti` に組み込みます。ソースは `build/yaml-cpp/` に置くだけで、インストールはしません。

## 試験

Harvesterを使う試験には、パッケージが要ります。最初に1回だけ、専用の環境に入れます。

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-test.txt
```

その環境のPythonで、すべての試験を動かします。

```sh
.venv/bin/python scripts/test.py
```

Windowsでは、パスが `.venv\Scripts\python.exe` になります。

説明XMLの試験にはPowerShellが要ります。スキーマの検証に、.NETの機能を使うためです。WindowsとWSL2にはPowerShellがあります。ない環境では、この試験は何も確かめなかったと表示し、代わりにCIが確かめます。

## コードの検査

Linuxで、ビルドの後に動かします。

```sh
.venv/bin/python -m pip install -r requirements-lint.txt
.venv/bin/python scripts/lint.py
```

`python3 scripts/check_files.py` は、GenICamのものがリポジトリに入っていないことを確かめます。パッケージは要りません。

## 配布物

ビルドの後に動かします。

```sh
python3 scripts/package.py
```

配布用のzipファイルを `build/package/` に作ります。中身は、`.cti` ファイル、設定ファイルの見本、ライセンス表示です。ライセンス表示には、yaml-cppと `GenTL.h` のものも入ります。`GenTL.h` そのものは入りません。

リリースのファイルは、PCではなくCIで作ったものを使います。CIは `main` のコミットごとに、試験の後でLinux用とWindows用のzipファイルを作り、展開した中のカメラを試験して、90日間保存します。

## エディタ

Visual Studio Codeでフォルダーを開くと、推奨の拡張機能が案内されます。`GenTL.h` を見つけられるように、先に1回ビルドしてください。

## Windows 11のスマート アプリ コントロール

スマート アプリ コントロールは、署名のないファイルを止めることがあります。自分でビルドした `.cti` ファイルと試験も対象です (エラー4551)。ファイルごとに判断するので、ある試験は動き、別の試験は始まらないことがあります。ビルドはできます。試験には、代わりにWSL2を使ってください。
