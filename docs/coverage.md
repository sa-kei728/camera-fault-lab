# Requirements and Tests

[日本語](ja/coverage.md)

Which test or record shows that each requirement holds. [docs/requirements.md](requirements.md) (Japanese only) has the full requirements. `tests/test_coverage.py` checks that no requirement is missing here, and that the named tests exist.

A name that begins with `test_` or `check_` is a function in `tests/`. "Open" marks what no test shows yet, with the issue that will add it.

## Camera

| ID | Requirement | Tests and records |
| --- | --- | --- |
| CAM-01 | One `.cti` file shows one camera | `test_harvester.py` finds one camera with Harvester; `test_lists_and_names` |
| CAM-02 | The acquisition can start and stop again and again | `test_each_start_begins_with_the_first_image`, 10 times |
| CAM-03 | The pixels depend only on the pattern, the place, and the number | `check_patterns` compares all pixels; `test_ramp`, `test_line`, `test_counter` |
| CAM-04 | Each image has its number, time, size, format, and filled bytes | `test_a_thousand_images` looks at each value of each image; `test_size_of_images` |
| CAM-05 | Images lost without a free buffer are counted apart from the failures | `test_realtime_loses_images_without_a_buffer`, `test_an_image_without_a_buffer_has_no_failure` |
| CAM-06 | A buffer that is too small is refused at the start | `test_small_buffer_is_refused`, one byte too small |
| CAM-07 | An acquisition can end during a wait or a stall | `test_waiting_ends`; `test_the_acquisition_ends_in_a_stall`, 10 seconds long, ends within 1 second |
| CAM-08 | Opening the camera a second time is refused | `test_second_open_is_refused`; `check_second_open` compares the error with that of viky |

## Features

| ID | Requirement | Tests and records |
| --- | --- | --- |
| SET-01 | The features have the names of the SFNC | `check_types_and_defaults`; `test_interfaces.py` compares the names with the document |
| SET-02 | Values outside of the limits or between the steps are refused | `check_edges`, `test_limits` |
| SET-03 | The size cannot change during an acquisition | `check_fixed_while_acquiring`, `test_size_of_images` |
| SET-04 | The description XML is valid for GenApi 1.1 | `test_schema.py`, in the CI for each change |
| SET-05 | The exposure time changes neither the image nor the time | `check_exposure_changes_nothing`, `test_exposure_time_does_not_change_the_image` |
| SET-06 | Three patterns, which cannot change during an acquisition | `check_patterns`, `check_fixed_while_acquiring` |

## Failures

These tests set the failures in the code. Open: the same with a settings file and Harvester, for `drop` and `incomplete` in [issue 7](https://github.com/sa-kei728/camera-fault-lab/issues/7), for `stall` in [issue 8](https://github.com/sa-kei728/camera-fault-lab/issues/8), and for `disconnect` in [issue 9](https://github.com/sa-kei728/camera-fault-lab/issues/9).

| ID | Requirement | Tests and records |
| --- | --- | --- |
| FLT-01 | The four kinds happen at the chosen numbers | `test_failures_and_their_log`, `test_an_incomplete_image`, `test_a_stall_begins_with_the_wait`, `test_a_disconnect_comes_at_each_start` |
| FLT-02 | Without failures in the settings, none happens | `test_a_thousand_images` |
| FLT-03 | After a disconnect, the camera can be opened again | `test_a_disconnect_and_opening_again` |
| FLT-04 | The log has one line of JSON for each failure | `test_failures_and_their_log`, `test_lines_of_the_log`, `test_the_log_is_a_file`, `test_the_log_goes_on_after_the_library_closes` |
| FLT-05 | `start` chooses the acquisition that fails | `test_a_disconnect_and_opening_again`, `test_each_start_can_have_its_own_failure` |

## Settings file

| ID | Requirement | Tests and records |
| --- | --- | --- |
| CFG-01 | An environment variable names the settings file | `check_with_settings` and `check_without_settings` with Harvester; `settings_test` |
| CFG-02 | A mistake in the settings is an error | `check_mistakes` tries the four kinds with Harvester; `settings_test` tries more of each |
| CFG-03 | The reason and the line go to the standard error output | `check_mistakes` compares the text; `test_a_mistake_in_the_settings` finds the same in `GCGetLastError` |
| CFG-04 | The path may have Japanese characters and spaces | `check_with_settings` and `check_mistakes` use such a folder, also in the CI on Windows |

## Quality and publication

| ID | Requirement | Tests and records |
| --- | --- | --- |
| QLT-01 | Ten runs with the same settings are the same | `test_ten_runs_are_the_same`. Open: with a settings file and Harvester, [issue 10](https://github.com/sa-kei728/camera-fault-lab/issues/10) |
| QLT-02 | The same tests pass on Linux and Windows | The CI runs all tests on Ubuntu and Windows Server. [The record for Windows 11](../notes/windows-11.md) (Japanese only) says why that is enough |
| QLT-03 | One command builds, and one tests | `scripts/build.py` and `scripts/test.py`, also in the CI |
| QLT-04 | The camera does not need the part of GenTL | `camera_test`, `faults_test`, and `settings_test` are built without it |
| QLT-05 | A GenTL function that is missing returns an error | `test_missing_functions` calls all of them |
| PUB-01 | The standards and `GenTL.h` are not in the repository | `scripts/check_files.py` in the CI, and `test_check_files.py` tests that check |
| PUB-02 | The README claims no conformance and no connection with the EMVA | The [README](../README.md) says so in its overview. It is read again before the release |
| PUB-03 | What is delivered has the license of yaml-cpp | Open: [issue 11](https://github.com/sa-kei728/camera-fault-lab/issues/11) |
