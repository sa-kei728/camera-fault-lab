# Build and Test

[日本語](ja/development.md)

The same commands run on a PC and in the CI. On Windows, write `py` instead of `python3`.

## Prerequisites

- 64-bit Linux or Windows.
- Python 3.12 or later.
- CMake 3.25 or later and a C++17 compiler. On Ubuntu, these are the packages `cmake` and `g++`. On Windows, Visual Studio with "Desktop development with C++" brings both.

## Build

```sh
python3 scripts/build.py
```

The result is `build/linux/camera_fault_lab.cti`, or `build/windows/Release/camera_fault_lab.cti`.

The first build gets `GenTL.h` from the [GenICam package](https://www.emva.org/standards-technology/genicam/genicam-downloads/) on the site of the EMVA, and checks its hash. It is one request for 12 KB, and later builds do not send it again. If the site refuses, wait at least until the next day, or take the file from the package yourself and put it at `build/gentl/GenTL.h`. Never commit this file.

## Test

The tests with Harvester need some packages. Put them into an environment of their own once:

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-test.txt
```

Then run all tests with the Python of that environment:

```sh
.venv/bin/python scripts/test.py
```

On Windows, the path is `.venv\Scripts\python.exe`.

## Check the code

On Linux, after a build:

```sh
.venv/bin/python -m pip install -r requirements-lint.txt
.venv/bin/python scripts/lint.py
```

`python3 scripts/check_files.py` checks that nothing of GenICam is in the repository. It needs no packages.

## Editor

Visual Studio Code offers the recommended extensions when it opens the folder. Build once first, so that it finds `GenTL.h`.

## Smart App Control of Windows 11

Smart App Control can block a file without a signature, also the `.cti` file and the tests that you built yourself (error 4551). It decides for each file, so one test can run while another does not start. The build works. Use WSL2 for the tests instead.
