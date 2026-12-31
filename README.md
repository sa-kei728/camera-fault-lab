# camera-fault-lab

[日本語](README.ja.md)

> A virtual camera that fails on purpose, for people who want to test how their camera application handles errors without a real camera.

## Overview

A real camera rarely fails at the moment you want, so the error handling of a camera application is hard to test. This virtual camera runs on GenTL, and causes a failure at the image numbers that you write into a settings file, in the same way every time:

- **drop:** the image never arrives, and the numbers skip one.
- **incomplete:** the image arrives with only a part of its data.
- **stall:** no image arrives for a set time.
- **disconnect:** the camera stops answering.

**Status:** the requirements of the first version (v0.1) are settled, and the camera can be used from an application: its [features](docs/interfaces/camera.md), such as the size of the images, can be read and set, and [a settings file](docs/interfaces/settings.md) says which images fail. [Two recorders](samples/) show why a dropped image matters. The next version (v0.2) also [plays a video](docs/interfaces/settings.md), and `main` has this already. The files of each version are in the [releases](https://github.com/sa-kei728/camera-fault-lab/releases), and the work is in the [issues](https://github.com/sa-kei728/camera-fault-lab/issues).

This project does not claim to conform to GenICam, and has no connection with the EMVA. The standards and `GenTL.h` are not in this repository, and must not be added to it.

### Scope

The camera makes monochrome images of 8 bits (`Mono8`) with a test pattern, for 64-bit applications on Linux and Windows that load a GenTL producer. The CI tests it with [Harvester](https://github.com/genicam/harvesters). The camera leaves these things out:

- **Other processes:** each application gets a camera of its own. So two applications can open it at the same time, which a real camera refuses.
- **The connection:** packets that are sent again, IP addresses, and a lack of bandwidth.
- **Plugging and unplugging:** after a disconnect, the camera stays in the list.
- **Videos with color or compression:** the camera plays only uncompressed gray videos (Y4M, `Cmono`), and version 0.1.0 plays none.

## Getting Started

### Use a released version

Unpack the zip file for your system from the [releases](https://github.com/sa-kei728/camera-fault-lab/releases). Set `CAMERA_FAULT_CONFIG` to a [settings file](docs/interfaces/settings.md), such as `samples/drop.yaml` in the zip file, and let your application load `camera_fault_lab.cti`. The Linux file is built on Ubuntu 24.04. The Windows file has no signature, so [Smart App Control](docs/development.md#smart-app-control-of-windows-11) can block it.

The rest of this section builds the camera from its source.

### Prerequisites

- 64-bit Linux or Windows, Python, CMake, and a C++ compiler. No camera is needed. [docs/development.md](docs/development.md) has the details. For general development tools, see [docs/tools.md](docs/tools.md).

### Setup

```sh
python3 scripts/build.py
```

This makes `camera_fault_lab.cti`, which an application loads as a GenTL producer. The first build gets `GenTL.h`, and a schema for the tests, from the official GenICam package, and the source of [yaml-cpp](https://github.com/jbeder/yaml-cpp) from its release.

### Cause a failure

Install [Harvester](https://github.com/genicam/harvesters) into an environment of its own:

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-test.txt
```

Record 30 images without failures first, and then with a failure:

```sh
CAMERA_FAULT_CONFIG=samples/normal.yaml .venv/bin/python samples/recorder_after.py build/linux/camera_fault_lab.cti build/video.y4m
CAMERA_FAULT_CONFIG=samples/drop.yaml .venv/bin/python samples/recorder_after.py build/linux/camera_fault_lab.cti build/video.y4m
```

The first command reports a success. The second one says that image 10 is missing:

```text
成功: 30枚を保存しました。
失敗: 番号 10 の画像が届いていません。
```

`samples/recorder_before.py` does not look at the numbers, and reports a success both times. To test your own application, set `CAMERA_FAULT_CONFIG` to [your settings file](docs/interfaces/settings.md), and let the application load the `.cti` file.

### Judge the parts of a video

This needs the source of `main`, because version 0.1.0 plays no video. A script makes a video of ten parts on a belt, with the right answers. An application counts the parts, and finds the bad ones. The camera sends the video, first without failures, then with two:

```sh
.venv/bin/python samples/make_parts.py build/parts
CAMERA_FAULT_CONFIG=build/parts/normal.yaml .venv/bin/python samples/judge_parts.py build/linux/camera_fault_lab.cti build/parts/answers.json
CAMERA_FAULT_CONFIG=build/parts/faults.yaml .venv/bin/python samples/judge_parts.py build/linux/camera_fault_lab.cti build/parts/answers.json
```

The first result is the same as the right answers. In the second one, the application misses a good part, whose image arrived only in part, and a bad part, whose image was dropped:

```text
部品 10個、うち不良 2個
すべて正解と一致しました。
部品 8個、うち不良 1個
違い: 番号 31 の部品。正解は良品、アプリの結果は見ていない
違い: 番号 55 の部品。正解は不良、アプリの結果は見ていない
```

The application notices neither failure on its own: only the right answers show them.

### On Windows

In PowerShell, write `$env:CAMERA_FAULT_CONFIG = "samples/drop.yaml"` on a line of its own before the command. The Python is `.venv\Scripts\python.exe`, and the camera is `build/windows/Release/camera_fault_lab.cti`. Smart App Control of Windows 11 can block the file: [Build and test](docs/development.md#smart-app-control-of-windows-11).

## Development

```sh
python3 scripts/test.py
python3 scripts/check_docs.py
```

The tests need some packages: [Build and test](docs/development.md).

Instructions for coding agents are in [AGENTS.md](AGENTS.md).

## Documentation

- [Requirements](docs/requirements.md) (Japanese only)
- [Requirements and tests](docs/coverage.md)
- [Build and test](docs/development.md)
- [The settings file and the log](docs/interfaces/settings.md)
- [The camera and its GenTL functions](docs/interfaces/camera.md)
- [Development tools](docs/tools.md)
- [Agent harness](docs/harness.md)
- [Rules of development and maintenance](docs/rules.md)
- [Security policy](SECURITY.md)

## License

The code and the documents in this repository are under the [MIT License](LICENSE). It does not cover the parts of GenICam, such as `GenTL.h`, or the standards. Those have their own terms.
