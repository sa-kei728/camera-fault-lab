# The camera and its GenTL functions

[日本語](../ja/interfaces/camera.md)

What an application sees of the virtual camera. [docs/requirements.md](../requirements.md) (Japanese only) says why. [The settings file](settings.md) says which images fail, and the values at the start. "At first" below means without that file.

## The file

`scripts/build.py` makes one file, `camera_fault_lab.cti`, for 64-bit Linux or Windows. An application loads it as a GenTL producer. It holds one interface with one camera, whose vendor is `CameraFaultLab` and whose model is `FaultLabCamera`.

## Features

The names and the types follow the SFNC.

| Name | Type | Access | Value |
| --- | --- | --- | --- |
| `DeviceVendorName` | string | read | `CameraFaultLab` |
| `DeviceModelName` | string | read | `FaultLabCamera` |
| `DeviceSerialNumber` | string | read | `0` |
| `Width` | integer | read, write when stopped | 64 to 4096 in steps of 8, 640 at first. Fixed with [a video](settings.md#a-video) |
| `Height` | integer | read, write when stopped | 64 to 4096 in steps of 2, 480 at first. Fixed with a video |
| `PixelFormat` | enumeration | read, write when stopped | only `Mono8` |
| `TestPattern` | enumeration | read, write when stopped | `GreyHorizontalRampMoving` at first, `VerticalLineMoving`, or `FrameCounter`: [the patterns](#the-patterns). Only `Off` with a video |
| `AcquisitionMode` | enumeration | read, write when stopped | only `Continuous` |
| `AcquisitionStart` | command | write 1 | |
| `AcquisitionStop` | command | write 1 | |
| `AcquisitionFrameRate` | float | read, write when stopped | 1 to 1000 Hz, 30 or that of the video at first. It decides [the time](#the-time) of each image |
| `ExposureTime` | float | read and write | 1 to 1000000 µs, 10000 at first. The camera only keeps the value, and the images and their times stay the same |
| `PayloadSize` | integer | read | bytes of one image: width × height |
| `TLParamsLocked` | integer | read and write | 0 or 1, 0 at first |

"When stopped" means that the feature cannot change from `AcquisitionStart` to `AcquisitionStop`, from `DSStartAcquisition` to `DSStopAcquisition`, and while `TLParamsLocked` is 1.

The description XML tells the limits and the steps, and the camera checks them too. So a value outside of them is refused also when it is written directly to the port of the camera.

The registers are little endian. An integer is unsigned and 4 bytes long, and a float is an IEEE 754 number of 8 bytes. Each write has to cover exactly one register.

## Images

- The numbers start at 1 at each start of the acquisition, and go up by 1. An application reads them as the frame ID of the buffer.
- The pixels depend only on the pattern, the size, and the number. With [a video](settings.md#a-video) in the settings file, they are those of the video.
- Images come when the stream and the camera have both started. [The pace](settings.md#pace) in the settings file says when each one is made.
- With `realtime`, which is the pace at first, an image is lost when no buffer is in the queue. `STREAM_INFO_NUM_UNDERRUN` counts these images.
- With `wait`, an image is made when the application waits for it and a buffer is in the queue. No frame rate holds it back, and `STREAM_INFO_NUM_UNDERRUN` stays 0.
- `STREAM_INFO_NUM_STARTED` counts an image that the settings file drops, and `STREAM_INFO_NUM_DELIVERED` does not.

### The patterns

- `GreyHorizontalRampMoving`: a gradient. The value of a pixel is the low byte of x + number, so it moves by one pixel each time.
- `VerticalLineMoving`: black, with a white line one pixel wide at x = number modulo width.
- `FrameCounter`: the gradient, with the number in white digits on a black box in the middle.

The number in `FrameCounter` has at least 6 digits, with zeros in front. They are as large as the image allows. When the image is too narrow for all digits, the last ones stay.

### The time

The timestamp of a buffer is number ÷ `AcquisitionFrameRate`, in nanoseconds from the start of the acquisition, plus the time of the stalls so far. It does not depend on when the application asks, so it is the same in each run. `BUFFER_INFO_TIMESTAMP` and `BUFFER_INFO_TIMESTAMP_NS` return the same value.

## Errors

The functions return the error codes of GenTL. These are the choices of this camera:

- Opening something that is already open returns `GC_ERR_RESOURCE_IN_USE`.
- `DSStartAcquisition` returns `GC_ERR_BUFFER_TOO_SMALL` when an announced buffer is smaller than `PayloadSize`.
- `EventGetData` returns `GC_ERR_TIMEOUT` when no image comes in time, and `GC_ERR_ABORT` after `EventKill`, or when the event is unregistered during the wait, also when it is registered again at once.
- Only the event for new buffers can be registered. All others return `GC_ERR_NOT_IMPLEMENTED`.
- Writing a value outside of the limits, or between two steps, returns `GC_ERR_INVALID_VALUE`.
- Writing a feature that cannot change during an acquisition returns `GC_ERR_ACCESS_DENIED` during one.
- Writing to a port other than that of the camera returns `GC_ERR_ACCESS_DENIED`.

These functions return `GC_ERR_NOT_IMPLEMENTED`:

- `GCGetPortURL`
- `GCReadPortStacked`
- `GCWritePortStacked`
- `EventGetDataInfo`
- `IFGetParentTL`
- `DevGetParentIF`
- `DSGetParentDev`
- `DSGetBufferChunkData`
- `DSGetNumBufferParts`
- `DSGetBufferPartInfo`
- `DSAnnounceCompositeBuffer`
- `DSGetBufferInfoStacked`
- `DSGetBufferPartInfoStacked`
- `DSGetNumFlows`
- `DSGetFlowInfo`
- `DSGetNumBufferSegments`
- `DSGetBufferSegmentInfo`

## Compatibility

This stays the same in later versions:

- The name of the file, `camera_fault_lab.cti`, and the vendor and the model of the camera.
- The names, the types, and the values of the features. A later version may add features and values.
- The numbers and the times of the images, and what each failure looks like to the application.

This can change in any version:

- The text of the error messages.
- The functions that return `GC_ERR_NOT_IMPLEMENTED`: a later version may have them.
- The C++ code. Only the `.cti` file is for applications.

Before version 1.0, a version with a new middle number may break this. Its release notes say so.
