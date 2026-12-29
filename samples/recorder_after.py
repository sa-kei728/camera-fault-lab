"""Record a video, and report the images that never arrived.

This is recorder_before.py with one difference: it looks at the number of each
image. The numbers start at 1 and go up by 1, so a jump means missing images.
"""

import sys

from video import FETCH_TIMEOUT_SECONDS, VideoWriter, read_arguments, started_camera


def main() -> int:
    args = read_arguments(__doc__)
    missing: list[int] = []
    expected = 1
    with started_camera(args.producer) as camera, args.output.open("wb") as file:
        nodes = camera.remote_device.node_map
        video = VideoWriter(file, nodes.Width.value, nodes.Height.value)
        for _ in range(args.count):
            with camera.fetch(timeout=FETCH_TIMEOUT_SECONDS) as buffer:
                missing += range(expected, buffer.frame_id)
                expected = buffer.frame_id + 1
                video.write(buffer.payload.components[0].data.tobytes())
    if missing:
        numbers = ", ".join(map(str, missing))
        print(f"失敗: 番号 {numbers} の画像が届いていません。")
        return 1
    print(f"成功: {args.count}枚を保存しました。")
    return 0


if __name__ == "__main__":
    sys.exit(main())
