# 1枚抜けても、アプリは気づかない

10番の画像だけが抜ける仮想カメラで、2つの録画アプリを動かした結果。WSL2のUbuntu 24.04で確かめた。

## 結果

| アプリ | 表示 | 終了コード |
|---|---|---|
| `samples/recorder_before.py` (番号を見ない) | `成功: 30枚を保存しました。` | 0 |
| `samples/recorder_after.py` (番号を見る) | `失敗: 番号 10 の画像が届いていません。` | 1 |

2つのアプリが保存した映像は、1バイトも違わない。どちらも1〜9番と11〜31番の30枚が入っている。**違うのは、抜けたことを報告するかどうかだけ。**

## なぜ気づかないか

1. カメラは10番の画像を作るが、渡さない。アプリには、エラーも時間切れも起きない。
2. アプリは、次に届いた11番を10枚目として保存する。
3. カメラは撮影を続けるので、30枚はそろう。枚数を数えても、抜けは分からない。

手がかりは、画像に付いてくる番号 (フレームID) だけ。Harvesterでは `buffer.frame_id` で読める。9の次が11なら、10が抜けている。

## 直したところ

```python
missing += range(expected, buffer.frame_id)
expected = buffer.frame_id + 1
```

次に来るはずの番号を覚えておき、届いた番号までの間を「抜けた番号」に足す。何枚続けて抜けても、同じ2行で数えられる。

## 動かし方

ビルドの準備は [docs/ja/development.md](../docs/ja/development.md) にある。ビルドの後、リポジトリのフォルダーで、次を実行する。10番を落とす指定は [samples/drop.yaml](../samples/drop.yaml) にある。

```bash
mkdir -p tmp
export CAMERA_FAULT_CONFIG=samples/drop.yaml
.venv/bin/python samples/recorder_before.py build/linux/camera_fault_lab.cti tmp/before.y4m
.venv/bin/python samples/recorder_after.py build/linux/camera_fault_lab.cti tmp/after.y4m
```

`.y4m` は圧縮しない映像の形式。濃淡の模様が、1枚ごとに1画素ずつ左へ動く。抜けたところでは2画素動くが、見て気づくのは難しい。

## 確かめていないこと

- 最後の画像が抜けたとき。次の番号が来ないので、この直し方では分からない。
- 実物のカメラの番号の付け方。0から始まるものや、途中で0に戻るものがあれば、直し方も変わる。
- `.y4m` を再生ソフトで開くこと。
