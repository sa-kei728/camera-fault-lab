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
| CAM-07 | An acquisition can end during a wait or a stall | `test_waiting_ends`; `test_the_acquisition_ends_in_a_stall` and `check_stop_in_a_stall`, 10 seconds long, end within 1 second |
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

The tests with names that begin with `check` use a settings file and Harvester. The others set the failures in the code.

| ID | Requirement | Tests and records |
| --- | --- | --- |
| FLT-01 | The four kinds happen at the chosen numbers | `check_repeated_runs`, `check_fetch`, `test_failures_and_their_log`, `test_an_incomplete_image`, `test_a_stall_begins_with_the_wait`, `test_a_disconnect_comes_at_each_start` |
| FLT-02 | Without failures in the settings, none happens | `check_no_failures` gets 1,000 images with `samples/normal.yaml` and Harvester; `check_recorder_without_failures`, `test_a_thousand_images` |
| FLT-03 | After a disconnect, the camera can be opened again | `check_opening_again`, `test_a_disconnect_and_opening_again` |
| FLT-04 | The log has one line of JSON for each failure | `check_repeated_runs`, `test_failures_and_their_log`, `test_lines_of_the_log`, `test_the_log_is_a_file`, `test_the_log_goes_on_after_the_library_closes` |
| FLT-05 | `start` chooses the acquisition that fails | `check_repeated_runs`, `check_opening_again`, `test_a_disconnect_and_opening_again`, `test_each_start_can_have_its_own_failure` |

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
| QLT-01 | Ten runs with the same settings are the same | `check_repeated_runs` with Harvester, also with a slow application; `test_ten_runs_are_the_same` |
| QLT-02 | The same tests pass on Linux and Windows | The CI runs all tests on Ubuntu and Windows Server. [The record for Windows 11](../notes/windows-11.md) (Japanese only) says why that is enough |
| QLT-03 | One command builds, and one tests | `scripts/build.py` and `scripts/test.py`, also in the CI |
| QLT-04 | The camera does not need the part of GenTL | `camera_test`, `faults_test`, and `settings_test` are built without it |
| QLT-05 | A GenTL function that is missing returns an error | `test_missing_functions` calls all of them |
| PUB-01 | The standards and `GenTL.h` are not in the repository | `scripts/check_files.py` in the CI, and `test_check_files.py` tests that check |
| PUB-02 | The README claims no conformance and no connection with the EMVA | The [README](../README.md) says so in its overview. It is read again before the release |
| PUB-03 | What is delivered has the license of yaml-cpp | `test_package.py` looks into the zip file that `scripts/package.py` makes |

## Playback of a video (v0.2)

| ID | Requirement | Tests and records |
| --- | --- | --- |
| VID-01 | `video` in the settings sends the images of a video, with the same pixels | `check_video` compares every pixel of 90 images; `test_every_image_is_as_in_the_file` |
| VID-02 | The video is a Y4M file, 8-bit mono and not interlaced | `test_headers_that_work`, `test_headers_that_do_not_work`; `check_mistakes` in `test_video.py` with Harvester |
| VID-03 | The number of the image chooses the image of the video | `check_video`, also in a second acquisition; `test_the_camera_sends_the_video` |
| VID-04 | The size is fixed to that of the video | `check_fixed_features`, `test_the_camera_sends_the_video` |
| VID-05 | `TestPattern` is fixed to `Off` | `check_fixed_features`; `check_schema` checks the description XML with a video |
| VID-06 | The frame rate comes from the video, unless the settings have one | `check_video` and `check_frame_rate` compare the feature and the times |
| VID-07 | The path is relative to the settings file | `check_video` starts in another folder than that of the settings file |
| VID-08 | `video` together with a size or a pattern is an error | `check_mistakes` in `test_video.py`, `test_the_settings_can_change_only_the_frame_rate` |
| VID-09 | A video that cannot be used is an error with a reason and the line | `check_reasons` in `test_broken_video.py`; `test_headers_that_do_not_work`, `test_files_that_do_not_work` |
| VID-10 | A broken video does not crash the application | `check_short_files` and `check_reasons` run the application as another process; `test_a_header_that_ends_anywhere` |
| VID-11 | A video that cannot be read any more ends the acquisition with an error | `test_a_video_that_becomes_shorter` with both paces; `check_shortened_video` with Harvester |
| VID-12 | A longer video does not need more memory | `check_memory` in `test_long_video.py` |
| VID-13 | A video may be larger than 4 GiB | `check_large_file` in `test_long_video.py` |
| VID-14 | The four failures work as with the patterns | `check_failures_of_video` in `test_video_failures.py`, with 10 runs |
| VID-15 | Without a video, everything is as in v0.1 | The tests of version 0.1 pass. Only `format` was added to the lines of the log that `test_settings.py`, `test_failures.py`, `faults_test.cpp`, and `gentl_test.cpp` expect |
| VID-16 | A sample makes a video and its right answers | `check_right_results` in `test_parts.py` |
| VID-17 | A sample application judges the parts and shows where it differs from the right answers | `check_right_results` and `check_wrong_results` in `test_parts.py` |
| VID-18 | When the video ends, it starts again and the number goes on | `check_video` gets 200 images of a video with 90 |
| VID-19 | The path of the video may have Japanese characters and spaces | `check_video` on Linux and Windows: the folder and the video have such names |
| VID-20 | The sample makes the same bytes each time | `check_same_bytes` in `test_parts.py` compares two runs, and the hashes on Linux and Windows |
