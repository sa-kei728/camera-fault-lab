# 要求と試験の対応表

[English](../coverage.md)

それぞれの要求を、どの試験や記録で確かめているかの一覧です。要求の全文は[docs/requirements.md](../requirements.md)にあります。要求の漏れがないことと、挙げた試験が実際にあることは、`tests/test_coverage.py` が確かめます。

`test_` か `check_` で始まる名前は、`tests/` にある関数です。まだ試験のない部分は「未完」と書き、試験を足すIssueを示します。

## カメラ

| ID | 要求 | 試験と記録 |
| --- | --- | --- |
| CAM-01 | 1つの `.cti` ファイルで、カメラが1台見つかる | `test_harvester.py` が、Harvesterで1台見つける。`test_lists_and_names` |
| CAM-02 | 撮影の開始と停止を繰り返せる | `test_each_start_begins_with_the_first_image` で10回 |
| CAM-03 | 画素の値が、模様、位置、番号だけで決まる | `check_patterns` が全画素を比べる。`test_ramp`、`test_line`、`test_counter` |
| CAM-04 | 番号、時刻、大きさ、画素形式、書いた大きさを返す | `test_a_thousand_images` が、1枚ずつすべての値を確かめる。`test_size_of_images` |
| CAM-05 | 空きバッファ不足の抜けを、失敗とは別に数える | `test_realtime_loses_images_without_a_buffer`、`test_an_image_without_a_buffer_has_no_failure` |
| CAM-06 | 小さすぎるバッファは、撮影の開始で断る | `test_small_buffer_is_refused` で、1バイト小さいバッファを試す |
| CAM-07 | 画像待ちや停止の途中でも、撮影を終えられる | `test_waiting_ends`。`test_the_acquisition_ends_in_a_stall` と `check_stop_in_a_stall` で、10秒の停止の途中でも1秒以内に終わる |
| CAM-08 | 2回目に開くと断る | `test_second_open_is_refused`。`check_second_open` が、vikyの例外と比べる |

## 機能

| ID | 要求 | 試験と記録 |
| --- | --- | --- |
| SET-01 | 機能をSFNCの名前で持つ | `check_types_and_defaults`。`test_interfaces.py` が、名前を文書と比べる |
| SET-02 | 範囲外の値と、刻みに合わない値を拒否する | `check_edges`、`test_limits` |
| SET-03 | 撮影中は、大きさを変えられない | `check_fixed_while_acquiring`、`test_size_of_images` |
| SET-04 | 説明XMLが、GenApi 1.1のスキーマに合う | `test_schema.py` を、変更のたびにCIで動かす |
| SET-05 | 露光時間が、画像にも時刻にも影響しない | `check_exposure_changes_nothing`、`test_exposure_time_does_not_change_the_image` |
| SET-06 | 3種類の模様を選べ、撮影中は変えられない | `check_patterns`、`check_fixed_while_acquiring` |

## 失敗

名前が `check` で始まる試験は、設定ファイルで失敗を指定し、Harvesterで受け取ります。ほかの試験は、失敗をコードの中で指定します。

| ID | 要求 | 試験と記録 |
| --- | --- | --- |
| FLT-01 | 4種類の失敗が、指定した番号で起きる | `check_repeated_runs`、`check_fetch`、`test_failures_and_their_log`、`test_an_incomplete_image`、`test_a_stall_begins_with_the_wait`、`test_a_disconnect_comes_at_each_start` |
| FLT-02 | 失敗を指定しなければ、起きない | `check_no_failures` が、`samples/normal.yaml` とHarvesterで1,000枚を受け取る。`check_recorder_without_failures`、`test_a_thousand_images` |
| FLT-03 | 切断の後も、開き直せる | `check_opening_again`、`test_a_disconnect_and_opening_again` |
| FLT-04 | ログに、失敗を1行1件のJSONで残す | `check_repeated_runs`、`test_failures_and_their_log`、`test_lines_of_the_log`、`test_the_log_is_a_file`、`test_the_log_goes_on_after_the_library_closes` |
| FLT-05 | `start` で、失敗を起こす撮影の回を選べる | `check_repeated_runs`、`check_opening_again`、`test_a_disconnect_and_opening_again`、`test_each_start_can_have_its_own_failure` |

## 設定ファイル

| ID | 要求 | 試験と記録 |
| --- | --- | --- |
| CFG-01 | 環境変数で、設定ファイルを指定する | Harvesterを使う `check_with_settings` と `check_without_settings`、`settings_test` |
| CFG-02 | 設定の誤りは、エラーにする | `check_mistakes` が、4種類をHarvesterで試す。`settings_test` が、それぞれをさらに細かく試す |
| CFG-03 | 理由と行番号を、標準エラー出力に書く | `check_mistakes` が、出力の文字列を比べる。`test_a_mistake_in_the_settings` が、`GCGetLastError` でも同じ理由を読む |
| CFG-04 | パスに、日本語や空白があってもよい | `check_with_settings` と `check_mistakes` が、そのようなフォルダーを使う。WindowsのCIでも試す |

## 品質と公開

| ID | 要求 | 試験と記録 |
| --- | --- | --- |
| QLT-01 | 同じ設定で10回動かすと、同じ結果になる | Harvesterを使う `check_repeated_runs`(遅いアプリも混ぜる)、`test_ten_runs_are_the_same` |
| QLT-02 | LinuxとWindowsで、同じ試験が通る | CIが、UbuntuとWindows Serverですべての試験を動かす。Windows 11での確認をこれで代える理由は、[確認の記録](../../notes/windows-11.md)にある |
| QLT-03 | ビルドと試験が、それぞれ1コマンドで済む | `scripts/build.py` と `scripts/test.py`。CIでも同じものを使う |
| QLT-04 | カメラの中身が、GenTLの部分に頼らない | `camera_test`、`faults_test`、`settings_test` は、GenTLの部分なしでビルドする |
| QLT-05 | 未対応のGenTL関数は、エラーを返す | `test_missing_functions` が、すべて呼ぶ |
| PUB-01 | 規格書と `GenTL.h` をリポジトリに入れない | CIの `scripts/check_files.py`。この検査そのものは、`test_check_files.py` が試す |
| PUB-02 | READMEで準拠を名乗らず、EMVAと無関係であることを書く | [README](../../README.ja.md)の概要に書いた。公開の前に、もう一度読む |
| PUB-03 | 配布物に、yaml-cppのライセンス表示を入れる | `test_package.py` が、`scripts/package.py` の作るzipファイルの中身を調べる |

## 動画の再生(v0.2)

| ID | 要求 | 試験と記録 |
| --- | --- | --- |
| VID-01 | 設定の `video` で、動画の画像を画素の値を変えずに送る | `check_video` が、90枚の全画素を比べる。`test_every_image_is_as_in_the_file` |
| VID-02 | 動画は、モノクロ8ビットでインターレースでないY4Mファイル | `test_headers_that_work`、`test_headers_that_do_not_work`。Harvesterを使う `test_video.py` の `check_mistakes` |
| VID-03 | 画像の番号で、動画の何枚目かが決まる | `check_video`(2回目の撮影も確認する)、`test_the_camera_sends_the_video` |
| VID-04 | 幅と高さは、動画の値に固定する | `check_fixed_features`、`test_the_camera_sends_the_video` |
| VID-05 | `TestPattern` は `Off` に固定する | `check_fixed_features`。`check_schema` が、動画のときの説明XMLを検証する |
| VID-06 | 設定になければ、動画のフレームレートを使う | `check_video` と `check_frame_rate` が、機能の値と時刻を比べる |
| VID-07 | パスは設定ファイルの場所から数える | `check_video` は、設定ファイルとは別のフォルダーから起動する |
| VID-08 | `video` と一緒に大きさや模様を書くと、エラーになる | `test_video.py` の `check_mistakes`、`test_the_settings_can_change_only_the_frame_rate` |
| VID-09 | 使えない動画は、理由と行番号のあるエラーになる | `test_broken_video.py` の `check_reasons`、`test_headers_that_do_not_work`、`test_files_that_do_not_work` |
| VID-10 | 壊れた動画でも、アプリは落ちない | `check_short_files` と `check_reasons` は、アプリを別のプロセスで動かす。`test_a_header_that_ends_anywhere` |
| VID-11 | 撮影中に動画を読めなくなったら、エラーを返す | `test_a_video_that_becomes_shorter` は両方の進み方で試す。`check_shortened_video` は Harvester で試す |
| VID-12 | 動画が長くなっても、メモリの使用量は増えない | `test_long_video.py` の `check_memory` |
| VID-13 | 4 GiBを超える動画も使える | `test_long_video.py` の `check_large_file` |
| VID-14 | 4種類の失敗は、模様の時と同じ動きをする | `test_video_failures.py` の `check_failures_of_video`。10回実行する |
| VID-15 | 動画を指定しなければ、v0.1と同じ | v0.1の試験が通る。変更したのは、`test_settings.py`、`test_failures.py`、`faults_test.cpp`、`gentl_test.cpp` が期待するログの行に `format` を追加したことだけ |
| VID-16 | 動画と正解を作るサンプル | `test_parts.py` の `check_right_results` |
| VID-17 | 部品を判定し、正解との違いを表示するサンプルアプリ | `test_parts.py` の `check_right_results` と `check_wrong_results` |
| VID-18 | 動画が終わったら先頭に戻り、番号は続ける | `check_video` が、90枚の動画から200枚を受け取る |
| VID-19 | 動画のパスに、日本語や空白があってもよい | LinuxとWindowsの `check_video`。フォルダーと動画の名前に、日本語と空白がある |
| VID-20 | サンプルのスクリプトは、何度動かしても同じ内容を作る | `test_parts.py` の `check_same_bytes` が、2回の結果と、LinuxとWindowsでのハッシュを比べる |
