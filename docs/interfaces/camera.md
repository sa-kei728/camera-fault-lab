# The camera and its GenTL functions

[日本語](../ja/interfaces/camera.md)

What an application sees of the virtual camera. [docs/requirements.md](../requirements.md) (Japanese only) says why, and what v0.1 will add. The settings file and the failures do not exist yet.

## The file

`scripts/build.py` makes one file, `camera_fault_lab.cti`, for 64-bit Linux or Windows. An application loads it as a GenTL producer. It holds one interface with one camera, whose vendor is `CameraFaultLab` and whose model is `FaultLabCamera`.

## Features

All registers are unsigned, 4 bytes long, and little endian.

| Name | Type | Access | Value |
| --- | --- | --- | --- |
| `Width` | integer | read | 320 |
| `Height` | integer | read | 240 |
| `PixelFormat` | enumeration | read | `Mono8` |
| `PayloadSize` | integer | read | 76800 (bytes) |
| `AcquisitionMode` | enumeration | read | `Continuous` |
| `AcquisitionStart` | command | write 1 | |
| `AcquisitionStop` | command | write 1 | |
| `TLParamsLocked` | integer | read and write | 0 at first |

## Images

- Every image is the same for now: the value of a pixel is the low byte of x + y.
- The numbers start at 1 at each start of the acquisition.
- An image is made when the application waits for it, the stream and the camera have both started, and a buffer is in the queue. No frame rate holds it back.

## Errors

The functions return the error codes of GenTL. These are the choices of this camera:

- Opening something that is already open returns `GC_ERR_RESOURCE_IN_USE`.
- `DSStartAcquisition` returns `GC_ERR_BUFFER_TOO_SMALL` when an announced buffer is smaller than `PayloadSize`.
- `EventGetData` returns `GC_ERR_TIMEOUT` when no image comes in time, and `GC_ERR_ABORT` after `EventKill`.
- Only the event for new buffers can be registered. All others return `GC_ERR_NOT_IMPLEMENTED`.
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
