# uroa-py

ブロック編集からPythonの編集・解析・バイトコード生成、ブラウザーのC++ VM実行、ESP32への転送・実行・デバッグまでを扱う教材用開発環境です。

現在はWeb側の独立化を完了した段階です。ESP32のソースは別リポジトリー `D:/usr/prj/esp32` にあり、このリポジトリーにはまだ取り込んでいません。同じC++ VMのRaspberry Pi・Pico・Colab対応は将来の作業です。

```powershell
cd web
npm.cmd ci
npm.cmd run dev
```

表示されたURLを開くとdiagramへ移動します。Node.js 22.12以降を使用します。

- [Webの構成と起動](web/README.md)
- [作業案内](AGENTS.md)
- [ビルド・静的確認](web/docs/build-and-test.md)
- [独立化の記録・残る依存](web/docs/web-independence.md)

Gitはルートの `.git` で管理します。`web/.git` はありません。元のuroa・esp32の履歴やGit構成は変更していません。
