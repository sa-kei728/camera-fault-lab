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

The first build gets `GenTL.h`, and the schema that a test checks the description XML with, from the [GenICam package](https://www.emva.org/standards-technology/genicam/genicam-downloads/) on the site of the EMVA, and checks their hashes. These are two requests for 19 KB together, and later builds do not send them again. If the site refuses, wait at least until the next day, or take the files from the package yourself: `build/gentl/GenTL.h` and `build/gentl/GenApiSchema_Version_1_1.xsd`. Never commit them.

It also gets the source of yaml-cpp, 1 MB, from [its release on GitHub](https://github.com/jbeder/yaml-cpp/releases/tag/yaml-cpp-0.9.0), checks its hash, and builds it into the `.cti` file. The source stays in `build/yaml-cpp/`, and nothing is installed.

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

The test of the description XML needs PowerShell, because .NET has a validator for schemas. Windows and WSL2 have it. Without it, that test says that it checked nothing, and the CI checks it.

## Check the code

On Linux, after a build:

```sh
.venv/bin/python -m pip install -r requirements-lint.txt
.venv/bin/python scripts/lint.py
```

`python3 scripts/check_files.py` checks that nothing of GenICam is in the repository. It needs no packages.

## Package

After a build:

```sh
python3 scripts/package.py
```

This writes a zip file for others into `build/package/`. It has the `.cti` file, the samples of the settings file, and the licenses, also those of yaml-cpp and `GenTL.h`. `GenTL.h` itself is not in it.

The files of a release come from the CI, and not from a PC. For each commit on `main`, the CI makes the zip files for Linux and Windows after the tests, unpacks them, tests the camera in them, and keeps them for 90 days.

## Editor

Visual Studio Code offers the recommended extensions when it opens the folder. Build once first, so that it finds `GenTL.h`.

## Smart App Control of Windows 11

Smart App Control can block a file without a signature, also the `.cti` file and the tests that you built yourself (error 4551). It decides for each file, so one test can run while another does not start. The build works. Use WSL2 for the tests instead.
