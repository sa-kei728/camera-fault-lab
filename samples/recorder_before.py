"""Record a video, and never look at the numbers of the images.

This is the mistake that the virtual camera makes visible: an image is
missing, and the application says that all is well. recorder_after.py is the
same application without the mistake.
"""

import sys

from video import FETCH_TIMEOUT_SECONDS, VideoWriter, read_arguments, started_camera


def main() -> int:
    args = read_arguments(__doc__)
    with started_camera(args.producer) as camera, args.output.open("wb") as file:
        nodes = camera.remote_device.node_map
        video = VideoWriter(file, nodes.Width.value, nodes.Height.value)
        for _ in range(args.count):
            with camera.fetch(timeout=FETCH_TIMEOUT_SECONDS) as buffer:
                video.write(buffer.payload.components[0].data.tobytes())
    print(f"成功: {args.count}枚を保存しました。")
    return 0


if __name__ == "__main__":
    sys.exit(main())
