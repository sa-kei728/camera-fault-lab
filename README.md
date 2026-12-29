# camera-fault-lab

[日本語](README.ja.md)

> A virtual camera that fails on purpose, for people who want to test how their camera application handles errors without a real camera.

## Overview

A real camera rarely fails at the moment you want, so the error handling of a camera application is hard to test. This virtual camera runs on GenTL, and causes a failure at the image numbers that you write into a settings file, in the same way every time:

- **drop:** the image never arrives, and the numbers skip one.
- **incomplete:** the image arrives with only a part of its data.
- **stall:** no image arrives for a set time.
- **disconnect:** the camera stops answering.

**Status:** the requirements of the first version (v0.1) are settled, and the camera can be used from an application: its [features](docs/interfaces/camera.md), such as the size of the images, can be read and set, and [a settings file](docs/interfaces/settings.md) says which images fail. [Two recorders](samples/) show why a dropped image matters. Nothing is released yet. The work is in the [issues](https://github.com/sa-kei728/camera-fault-lab/issues).

This project does not claim to conform to GenICam, and has no connection with the EMVA. The standards and `GenTL.h` are not in this repository, and must not be added to it.

### Scope

The camera makes monochrome images of 8 bits (`Mono8`) with a test pattern, for 64-bit applications on Linux and Windows that load a GenTL producer. The CI tests it with [Harvester](https://github.com/genicam/harvesters). Version 0.1 leaves these things out:

- **Other processes:** each application gets a camera of its own. So two applications can open it at the same time, which a real camera refuses.
- **The connection:** packets that are sent again, IP addresses, and a lack of bandwidth.
- **Plugging and unplugging:** after a disconnect, the camera stays in the list.
- **Your own images:** the camera cannot play a video or show a picture.

## Getting Started

### Prerequisites

- 64-bit Linux or Windows, Python, CMake, and a C++ compiler. No camera is needed. [docs/development.md](docs/development.md) has the details. For general development tools, see [docs/tools.md](docs/tools.md).

### Setup

```sh
python3 scripts/build.py
```

This makes `camera_fault_lab.cti`, which an application loads as a GenTL producer. The first build gets `GenTL.h`, and a schema for the tests, from the official GenICam package, and the source of [yaml-cpp](https://github.com/jbeder/yaml-cpp) from its release.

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
