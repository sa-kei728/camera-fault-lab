# 公式の仮想カメラvikyの作り

Widthを変えてから画像が届くまでの流れは、[viky-flow.html](viky-flow.html) で1段ずつなぞれる。GitHubの上では表示されないので、ファイルを手元のブラウザーで開く。このメモには、動かし方と、自作するときに要るものを書く。

## 動かし方

Windows 11のスマート アプリ コントロールが有効だと、署名のない `genicam` のDLLが止められる。そのため、WSL2のUbuntu 24.04で動かした (Python 3.12、`genicam` 1.6.0、`harvesters` 1.4.3)。リポジトリのフォルダーで、次を実行する。

```bash
python3 -m venv .venv
.venv/bin/python -m pip install genicam==1.6.0 harvesters==1.4.3
.venv/bin/python samples/viky_grab.py --width 320 --address 0x50000000
```

`--address` を付けると、Widthを変える前と後に、そのアドレスの4バイトを表示する。カメラの説明XMLは `tmp/viky.xml` に書き出される。ほかのカメラの説明XMLなので、リポジトリには入れない。

## 自作するときに要るもの

| 要るもの | vikyでの形 |
|---|---|
| GenTLの関数を持つ共有ライブラリ | `viky.cti`。関数の名前は、`GC` (全体とポート)、`TL`、`IF`、`Dev`、`DS` (画像の受け渡し)、`Event` で始まる |
| 説明XMLと、その置き場所の答え | カメラの中のアドレスと長さを返す |
| レジスタの読み書き | `GCReadPort` と `GCWritePort` |
| 撮影の開始と停止 | レジスタへの書き込みと、`DSStartAcquisition`、`DSStopAcquisition` |
| 画像の受け渡し | `DSAnnounceBuffer` と `DSQueueBuffer` で受け取ったバッファに書き、イベントで知らせる |

## 自作するときに決めること

- **範囲の外の値:** vikyのレジスタは、直接書けば5000も受け付ける。自作のカメラでは、カメラの側でも断るかを決める。
- **`PayloadSize`:** vikyは、Widthに関わらず10240080を返す。実際の画像より大きい。Widthに合わせて変えるか、最大の値に固定するかを決める。
- **撮影中のWidth:** vikyは、撮影中でも変えられる。変えられないようにするかを決める。

## 確かめていないこと

- `genicam` の中で、GenTLの関数がどの順で呼ばれるか。上の表は、`viky.cti` が公開している関数の名前と、`harvesters` のソースから書いた。
- 範囲の外の値をレジスタに直接書いたまま、撮影するとどうなるか。
