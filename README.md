# camera-fault-lab

[日本語](README.ja.md)

> A virtual camera that fails on purpose, for people who want to test how their camera application handles errors without a real camera.

## Overview

A real camera rarely fails at the moment you want, so the error handling of a camera application is hard to test. This virtual camera runs on GenTL, and causes a failure at the image numbers that you write into a settings file, in the same way every time:

- **drop:** the image never arrives, and the numbers skip one.
- **incomplete:** the image arrives with only a part of its data.
- **stall:** no image arrives for a set time.
- **disconnect:** the camera stops answering.

**Status:** the requirements of the first version (v0.1) are settled, and there is no code yet. The work is in the [issues](https://github.com/sa-kei728/camera-fault-lab/issues). After issues #1 to #3, we decide whether to go on.

This project does not claim to conform to GenICam, and has no connection with the EMVA. The standards and `GenTL.h` are not in this repository, and must not be added to it.

## Getting Started

### Prerequisites

- Planned: 64-bit Linux or Windows 11. No camera is needed. For general development tools, see [docs/tools.md](docs/tools.md).

### Setup

There is nothing to run yet.

## Development

```sh
python3 scripts/check_docs.py
```

Instructions for coding agents are in [AGENTS.md](AGENTS.md).

## Documentation

- [Requirements](docs/requirements.md) (Japanese only)
- [Development tools](docs/tools.md)
- [Agent harness](docs/harness.md)
- [Rules of development and maintenance](docs/rules.md)
- [Security policy](SECURITY.md)

## License

The code and the documents in this repository are under the [MIT License](LICENSE). It does not cover the parts of GenICam, such as `GenTL.h`, or the standards. Those have their own terms.
