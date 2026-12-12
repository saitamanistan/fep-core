# テストとセッション記録

## 実行

```
wsl -e bash -lc 'cd /mnt/c/Users/kazuh/vscode/fep-core && make setup build test'
```

`make test` は `tests/*.c` を全部リンクして実行する。個別実行はまだ無い。

## セッション記録（打鍵の保存）

デモの打鍵をファイルに保存できる。

```bash
FEP_RECORD=session.txt ./build/bin/fep_demo
# 実辞書で記録する場合
FEP_DICT=dict/SKK-JISYO.L.utf8:dict/SKK-JISYO.L.idx FEP_RECORD=session.txt ./build/bin/fep_demo
```

形式は1行1キー。

```
TOGGLE
k
y
o
u
SPACE
LEFT
ENTER => 今日
ENTER => は
TOGGLE
```

- キー名: `a`-`z`, `SPACE`, `ENTER`, `ESC`, `BS`, `LEFT`, `RIGHT`, `TOGGLE`
- `=> ` の後ろは、そのキーで確定した文字列（UTF-8）。無ければ確定なし。
- `#` で始まる行はコメント。

## セッションの再生（テスト）

```bash
FEP_REPLAY=session.txt ./build/bin/fep_demo
```

`=>` の期待値と実際の確定文字列を比較し、差異があればキー番号付きで表示して終了コード1を返す。

## コミットするフィクスチャ

`tests/data/session_*.txt` は `tests/test_session.c` が再生する。テスト側の辞書は
`src/hal/demo_dict.c` のデモ辞書なので、**フィクスチャはデモ辞書で記録する**こと。

```bash
printf "\x14konnichiwa \r\x14" | FEP_RECORD=tests/data/session_basic.txt ./build/bin/fep_demo
```

実辞書（`dict/`）は git 管理外なので、それで記録したセッションはローカル再生専用。
コミットするフィクスチャには使わない。

## 注意

- テストはリポジトリ直下で実行する前提（`tests/data/...` を相対パスで開く）。
- 期待値の文字列は UTF-8。端末の表示ではなくバイト比較で判定する。
