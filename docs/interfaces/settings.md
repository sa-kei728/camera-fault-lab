# The settings file and the log

[日本語](../ja/interfaces/settings.md)

Which images fail, and how, is in a YAML file. [docs/requirements.md](../requirements.md) (Japanese only) says why. [The camera and its GenTL functions](camera.md) says what an application sees.

## Name the file

Write the path of the file into the environment variable `CAMERA_FAULT_CONFIG` before the application starts. The path may have spaces and characters of any language.

```sh
CAMERA_FAULT_CONFIG=samples/drop.yaml python3 my_application.py
```

In PowerShell:

```powershell
$env:CAMERA_FAULT_CONFIG = "samples\drop.yaml"
```

The camera reads the file at each `GCInitLib`, so a change counts from the next call. Without the variable, or when it is empty, the camera has the values "at first" below and no failures.

### Without failures

[samples/normal.yaml](../../samples/normal.yaml) causes no failures. Test the application with it first: it has to get every image, and to report nothing. Then use a file with failures, such as [samples/drop.yaml](../../samples/drop.yaml). So you see both that the application notices a failure, and that it does not report one that did not happen.

## Example

```yaml
camera: {width: 640, height: 480, fps: 30, pattern: ramp}
pace: wait
log: faults.jsonl
faults:
  - {frame: 120, kind: drop}
  - {frame: 200, kind: incomplete, filled: 0.5}
  - {frame: 300, kind: stall, ms: 1500}
  - {frame: 500, kind: disconnect, start: 1}
```

## Items

The file is in UTF-8. Every item can be left out.

| Name | Value | At first |
| --- | --- | --- |
| `camera` | The features of the camera when it is opened, or a video: see below | |
| `pace` | `realtime` or `wait`: [when an image is made](#pace) | `realtime` |
| `log` | The path of [the log](#the-log). A relative path begins at the folder of the settings file | no log |
| `faults` | The list of [failures](#failures) | none |

These are the items of `camera`. The application can change them later through [the features](camera.md#features), which have the same limits.

| Name | Value | At first |
| --- | --- | --- |
| `width` | 64 to 4096 in steps of 8 | 640 |
| `height` | 64 to 4096 in steps of 2 | 480 |
| `fps` | 1 to 1000 images per second | 30 |
| `pattern` | `ramp` (`GreyHorizontalRampMoving`), `line` (`VerticalLineMoving`), or `counter` (`FrameCounter`) | `ramp` |
| `video` | The path of [a video](#a-video) that the camera sends instead of a pattern. A relative path begins at the folder of the settings file | no video |

### A video

```yaml
camera: {video: parts.y4m}
pace: wait
```

The camera sends the images of the video, and does not change a pixel. Image 1 of each acquisition is the first one of the video. After the last one, the video begins again, and the numbers go on.

- The width and the height are those of the video, and `TestPattern` is `Off`. The application cannot change them. `width`, `height`, or `pattern` together with `video` is a mistake.
- The frame rate is that of the video. `fps` in the settings, or the application, can change it.
- An image that is dropped, or lost for want of a buffer, is missing from the video, too: the next image shows the next scene. A stall skips nothing.

The video is a file in the format Y4M (YUV4MPEG2), which has no compression:

- The pixels are `Cmono`: 8 bits of gray. Color does not work, and neither does a file without `C`, which means color.
- The images are progressive: `Ip`, `I?`, or no `I`.
- The size and the frame rate are inside the limits above. The frame rate is a fraction, such as `F30:1`. A video without one does not work, even when the settings have `fps`.
- The first line, and the line before each image, have at most 256 bytes with the end of the line.

The camera reads through the whole video at `GCInitLib`, and keeps the file open until `GCCloseLib`. Do not change the file while an application uses the camera.

When an image cannot be read any more during an acquisition, for example because the file became shorter, the camera acts as after a `disconnect`: the images before it still arrive, and then waiting for an image, and reading or writing a feature, return `GC_ERR_IO` until the application opens the camera again. The reason is on the standard error output. It is not in the log, which has only the failures from the settings file:

```text
camera-fault-lab: video "/home/me/parts.y4m": image 3 cannot be read any more
```

### Pace

- `realtime`: images come at the frame rate, like those of a real camera. An image is lost when no buffer is free, so the result depends on the speed of the application.
- `wait`: an image is made when the application asks for one. No image is lost because the application is slow, so each run gives the same result. Use this for tests.

### Failures

| Name | Value |
| --- | --- |
| `frame` | The number of the image, from 1. Needed |
| `kind` | `drop`, `incomplete`, `stall`, or `disconnect`. Needed |
| `filled` | Only for `incomplete`, and needed there: how much of the image arrives, from 0 to less than 1. A part of a byte is cut off |
| `ms` | Only for `stall`, and needed there: how long no image comes, from 1 to 600000 milliseconds |
| `start` | The acquisition that fails, from 1. Without it, each one does |

The acquisitions are counted from when the application first loads the producer. Closing the camera, `GCCloseLib`, or unloading the file does not set the count back: the producer stays in memory until the process ends. So the count also goes on after `update` of the `Harvester`, which unloads the file and loads it again.

- `drop`: the image never arrives. There is no error, and only the numbers show the gap.
- `incomplete`: the image arrives with only its first bytes. `BUFFER_INFO_IS_INCOMPLETE` is true, `BUFFER_INFO_SIZE_FILLED` is the size of what arrived, and `BUFFER_INFO_DATA_SIZE` is the full size.
- `stall`: the image arrives later by this time, and so do all images after it. Their timestamps are later, too.
- `disconnect`: neither this image nor a later one arrives. Waiting for an image, and reading or writing a feature, return `GC_ERR_IO` until the application opens the camera again.

With `wait`, a stall or a disconnect begins when the application has all images before it and asks for the next one.

### Failures with Harvester

Harvester 1.4.3 shows some failures in its own way:

- `incomplete`: `fetch` skips the image and returns the next one. `try_fetch` returns `None`, like at a timeout. Only a callback for `Events.INCOMPLETE_BUFFER`, and a warning in the log of Harvester, tell of the image.
- `disconnect`: `fetch` raises `IoException`. So does the first `destroy` of the `ImageAcquirer`, because the camera does not take the command to stop, and the camera stays open. Call `destroy` again, then `update` of the `Harvester`, and create a new `ImageAcquirer`. A `with` block calls `destroy` only once.

## Mistakes

The camera does not start when the file has a mistake: `GCInitLib` returns `GC_ERR_ERROR`. With Harvester there is no exception, only a list without cameras. So the reason is on the standard error output, too, with the file and the line. Only a file that cannot be read has no line:

```text
camera-fault-lab: /home/me/settings.yaml:7: unknown name "frames" in a failure
```

These are mistakes:

- The file cannot be read, it is not YAML, or it has a second YAML document.
- A name is unknown, or it is there twice.
- A value is missing, has the wrong form, or is outside of its limits.
- Two failures have the same image number at the same start.
- `video` is together with `width`, `height`, or `pattern`, or the camera cannot use [the video](#a-video).
- The log cannot be written, or it is the settings file or the video itself.

## The log

The log has one line of JSON for each failure that happened, with the names of the settings file:

```json
{"format": 1, "start": 1, "frame": 120, "kind": "drop"}
{"format": 1, "start": 1, "frame": 200, "kind": "incomplete", "filled": 0.5}
{"format": 1, "start": 1, "frame": 300, "kind": "stall", "ms": 1500}
{"format": 1, "start": 1, "frame": 500, "kind": "disconnect"}
```

- `format` is the number of the format of the log, and is in every line. It is not the version of the camera. Version 0.1.0 wrote no `format`: read such a line as format 1. The other names are the same. When the number is one that your program does not know, do not use the line.
- `start` is always there, and says which acquisition it was.
- There is no time in it. With `wait`, the same settings give the same file.
- A failure that did not happen is not there. So `incomplete` is missing when its image was lost for want of a buffer.
- Each line is written at once. It stays when the application crashes.
- The file begins empty when a process first loads the producer. When the same process calls `GCInitLib` again, also after it unloaded the producer, the lines go on in the same file. The folder has to exist.

## Compatibility

A later version reads the settings files of every released version, with the same meaning. [tests/formats/](../../tests/formats/) has files of the released versions, and the tests read them each time.

This stays the same:

- The names, the values, and the limits of the items. A later version may add items and allow more values.
- What an item means when it is left out.
- The names and the values in a log of the same `format`. A later version may add names to a line without a new number, so a program that reads the log has to skip the names that it does not know.

This can change in any version:

- The text of the messages on the standard error output.
- The order of the names in a line of the log, and its spaces. Read it as JSON.

An older version does not read a file with newer items: it says which name it does not know, and does not start. So the settings file, unlike the log, has no number for its format. [D-34](../decisions/D-34.md) (Japanese only) says why.
