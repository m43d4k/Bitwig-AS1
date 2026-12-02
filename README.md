# Bitwig-AS1

Bitwig Studio から TORAIZ AS-1 本体のプリセットを呼び出すための CLAP Note FX。

選択したバンクとプログラム番号を Bitwig プロジェクトに保存。

## インストール

`Bitwig-AS1.clap` を `~/Library/Audio/Plug-Ins/CLAP/` に配置する。

## 使い方

Bitwig-AS1 を HW Instrument の前に配置する。

### プリセットの選択

- **Bank**：User（U1〜U5）または Factory（F1〜F5）のバンクを選択する。バンクを変更すると、そのバンクの最初のプリセットが呼び出される。
- **Program**：バンク内のプリセット番号（1〜99）を入力する。Enter キーを押すか、入力欄からフォーカスを外すと確定する。
- **− / +**：前後のプリセットを呼び出す。バンクの境界を越えて連続して切り替えられる。

### Delay

Bank Select と Program Change の送信間隔を 0、5、10 ms から選択する。初期値は 0 ms。設定値は Bitwig プロジェクトに保存される。

## ビルド

### 必要環境

- macOS
- CMake 3.24 以上
- Ninja
- Git
- C++20 対応の Xcode ツールチェーン

### ビルド手順

リポジトリのルートで以下を実行する。

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --target Bitwig-AS1_CLAP
```

JUCE と clap-juce-extensions は初回の CMake 構成時に自動取得される。

### ビルド成果物

`build/CLAP/Bitwig-AS1.clap`

## テスト

```sh
cmake --build build --target ProgramChangerTests
ctest --test-dir build --output-on-failure
```

## 仕様書

詳細な動作仕様は [SPEC.md](SPEC.md) を参照。

## Author

[m43d4k](https://github.com/m43d4k)
