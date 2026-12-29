# camera-fault-lab

[English](README.md)

> カメラアプリの「うまくいかないとき」の処理を、実機なしで毎回同じ条件で試すための仮想カメラです。

## 概要

実物のカメラでは、狙った時に失敗を起こせないため、カメラアプリのエラー処理は試しにくいものです。この仮想カメラはGenTLで動き、設定ファイルで指定した番号の画像で、毎回同じ失敗を起こします。

- **抜け(drop):** 画像が届かず、番号が1つ飛ぶ。
- **途中切れ(incomplete):** 画像のデータが、一部だけ届く。
- **停止(stall):** 指定した時間、画像が届かない。
- **切断(disconnect):** カメラが応答しなくなる。

**状態:** 最初の版(v0.1)の要求仕様が確定した段階で、まだ動くものはありません。作業は[Issue](https://github.com/sa-kei728/camera-fault-lab/issues)で進めます。最初の区切りはIssue #1〜#3で、ここで続けるかどうかを決めます。

このプロジェクトはGenICamへの準拠を名乗るものではなく、EMVAとは無関係です。規格書とGenTL.hは、このリポジトリに入れません。

## はじめに

### 前提条件

- 予定: 64ビットのLinuxかWindows 11。カメラは要りません。汎用の開発ツールは [docs/ja/tools.md](docs/ja/tools.md) を参照してください。

### セットアップ

動かせるものは、まだありません。

## 開発

```sh
python3 scripts/check_docs.py
```

コーディングエージェントへの指示は [AGENTS.md](AGENTS.md)(英語)にあります。

## ドキュメント

- [要求仕様](docs/requirements.md)
- [開発ツール](docs/ja/tools.md)
- [エージェントハーネス](docs/ja/harness.md)
- [開発と保守のルール](docs/ja/rules.md)
- [脆弱性の報告](SECURITY.md)

## ライセンス

このリポジトリのコードと文書は[MIT License](LICENSE)です。GenTL.hなど、GenICamの部品と規格書は対象外で、それぞれの条件に従います。
