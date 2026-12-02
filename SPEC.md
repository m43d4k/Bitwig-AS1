# Bitwig-AS1 仕様

## 1. 概要

TORAIZ AS-1 の音色プログラムを選択する、Bitwig Studio 向けの個人用 CLAP Note Effect。
Max for Live 版 `bank-program-changer` を移植元とする。

- Bank Select / Program Change による音色選択
- MIDI Thru
- プロジェクトへの状態保存・復元、および復元時の音色選択

## 2. プラグイン仕様・接続

| 項目 | 仕様 |
| --- | --- |
| 形式 | CLAP |
| 機能タグ | `note-effect` |
| ノートポート | 入出力各 1（MIDI ダイアレクト対応） |
| オーディオポート | 入出力各 0 |
| ビルド成果物 | `build/CLAP/Bitwig-AS1.clap` |

同一トラックに以下の順で配置する。

```text
Bitwig-AS1 → HW Instrument → TORAIZ AS-1
```

- Bitwig-AS1：音色選択、MIDI 出力、状態管理。
- HW Instrument：外部 MIDI ポートと出力チャンネルの指定。AS-1 の音声を同じトラックに戻す場合は音声入力も指定する。
- Bitwig Studio：MIDI Clock および Start/Stop の送信（同期設定）。
- AS-1：`MIDI Control Enable` をオンにし、受信チャンネルを HW Instrument の出力に合わせる。`MIDI Clock Mode` は `Slave` に設定する。

## 3. UI・操作

| 項目 | 値・表示 | 初期値 | 動作 |
| --- | --- | --- | --- |
| Bank | U1〜U5、F1〜F5 | U1 | バンクを選択し、Program を 1 に戻して送信 |
| Program | 1〜99 | 1 | 現在のバンク内で音色を選択して送信 |
| Decrease / Increase | − / + | — | 前後の音色へ 1 つ移動して送信 |
| Delay | 0 / 5 / 10 ms | 0 ms | Bank Select と Program Change の送信間隔を設定 |

- User / Factory バンクを識別できる表示とし、選択中の Bank と Program を表示する。
- Program は整数として扱い、範囲外の値は最寄りの端に丸める。

### 前後移動

バンクの順序は `U1 → U2 → U3 → U4 → U5 → F1 → F2 → F3 → F4 → F5` とする。

- Program 99 から進むと次のバンクの Program 1 に移動する。
- Program 1 から戻ると前のバンクの Program 99 に移動する。
- 全体の両端（F5 / 99 と U1 / 1）は循環する。

## 4. MIDI 仕様

### 4.1 音色選択

音色選択を送信するときは、同一バンク内の移動も含め、以下の順とする。

1. Bank Select LSB（CC#32）
2. Program Change

同じ処理ブロックに UI から複数の音色選択が入った場合、すべての操作を反映した最後の音色だけを送信する。
処理ブロックをまたぐ操作には、Delay と保留中の送信のルールを適用する。

生成する両メッセージの MIDI チャンネルは 1 とする。AS-1 宛ての出力チャンネルは HW Instrument で指定する。

| Bank | U1 | U2 | U3 | U4 | U5 | F1 | F2 | F3 | F4 | F5 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| CC#32 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |

Program Change の値は表示上の Program 番号 − 1（0〜98）。
バンクの対応（U5 = 4、F1 = 5 を含む）は Max for Live 版の実機確認記録に従う。

### 4.2 Delay と保留中の送信

Delay は CC#32 の送信から Program Change の送信までの間隔とする。処理ブロックをまたいでも指定間隔を維持する。

| 条件 | 動作 |
| --- | --- |
| Delay = 0 ms | 待ち時間を挟まず CC#32、Program Change の順に送信 |
| Delay = 5 / 10 ms | CC#32 を先に送り、Program Change のみ遅延 |
| 保留中に新しい音色を選択 | 旧 Program Change を破棄し、新しい選択を送信 |
| 保留中に Delay を 5 / 10 ms へ変更 | 変更時点から新しい間隔で Program Change を再予約 |
| 保留中に Delay を 0 ms へ変更 | 保留中の Program Change を即時送信 |
| 保留なしで Delay を変更 | MIDI 出力なし |
| ホストからのリセット、インスタンス削除 | 保留中の Program Change を破棄 |

Delay の変更によって CC#32 を再送しない。

### 4.3 MIDI Thru

受信したチャンネル MIDI メッセージは、Bank Select と Program Change を含め、内容・チャンネル・ブロック内の時刻・受信順を維持して出力する。
同じ時刻に受信した MIDI とデバイスが生成したメッセージがある場合は、受信した MIDI を先に出力する。

上流からも音色選択を行う場合、Bitwig-AS1が生成するBank SelectおよびProgram Changeとの競合を避けること。デバイスは競合の検出や送信タイミングの調整を行わない。

## 5. 状態管理

### 5.1 保存対象

Bank、Program、Delay をインスタンスごとに Bitwig プロジェクトへ保存する。旧版の保存状態からもこの 3 項目を復元する。
保留中の送信は一時状態とし、保存対象に含めない。

### 5.2 送信条件

| イベント | MIDI 出力 |
| --- | --- |
| 保存状態のない新規挿入 | なし（初期値を表示するのみ） |
| 音色選択操作 | 処理ブロック内で最後に選択された Bank / Program を送信 |
| 保存状態の復元 | 復元された Bank / Program を一度送信 |
| エディターの開閉 | なし |

### 5.3 復元処理

1. 保留中の Program Change を破棄する。
2. Bank、Program、Delay の保存値を適用する。Bank の復元時に Program を 1 へリセットしない。
3. 全項目の復元後に UI を同期する。
4. 最初の処理ブロックで CC#32 を送信し、復元した Delay の経過後に Program Change を一度送信する。

状態復元と MIDI 送信は、エディターが閉じていても行う。

## 6. 回帰テスト

機能変更後も以下の動作が維持されていることを確認する。

### 6.1 自動検証

- [ ] CLAP 機能タグ、ノートポート数と MIDI ダイアレクト、オーディオポート数
- [ ] 全 10 バンクの MIDI 値、Program Change の両端
- [ ] 全バンク境界の前後移動（U5 / 99 ↔ F1 / 1、F5 / 99 ↔ U1 / 1 を含む）
- [ ] Delay の全 3 設定、処理ブロックをまたぐ遅延
- [ ] 連続操作による保留の置換、Delay 変更時の再予約・即時送信
- [ ] 同じ処理ブロック内の UI 操作では最後の音色だけを送信
- [ ] ホストからのリセットで保留中の Program Change を破棄
- [ ] 旧版を含む状態復元時の送信回数と順序

### 6.2 Bitwig Studio

- [ ] ブラウザーの Note FX に表示され、HW Instrument の前に挿入できる
- [ ] HW Instrument で指定した外部ポート・チャンネルに CC#32、Program Change が順番どおり届く
- [ ] トランスポート停止中も音色選択ができる
- [ ] 演奏中の Note On/Off が重複なく通過する
- [ ] 新規挿入時は初期値が表示され、音色選択メッセージが送信されない
- [ ] 保存済みプロジェクトを開くと保存された Bank Select / Program Change が一組だけ出力される

### 6.3 AS-1 実機

- [ ] U1 / 1、U5 / 99、F1 / 1、F5 / 99 の音色選択
- [ ] Delay の全 3 設定での反応

DAW・実機検証はユーザーが行う。ビルド成果物のパス、読み込み手順、確認項目を提示する。

## 7. 参照資料

### 移植元

- リポジトリ：`m4l-AS1`
- ディレクトリ：`devices/bank-program-changer/`
- 参照コミット：`d00a72f`
- 動作仕様：`SPEC.md`、`bank_pc_controller_as1.js`、`ui_as1.maxpat`、`logic_as1.maxpat`、`patching-notes.md`
- AS-1 の設定・実機確認記録：`AS1_MIDI_REFERENCE.md`

### Bitwig 公式資料

- [HW Instrument](https://www.bitwig.com/userguide/latest/hardware/)
- [ブラウザー](https://www.bitwig.com/userguide/latest/browsers/)
