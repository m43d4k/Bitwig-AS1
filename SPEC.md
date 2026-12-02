# Bitwig-AS1 仕様

## 目的

Bitwig Studio で TORAIZ AS-1 の音色プログラムを選ぶ個人用の CLAP Note Effect。Max for Live 版 `bank-program-changer` を基に、Bank Select と Program Change による音色の選択、MIDI thru、Bitwig プロジェクトへの状態保存・復元を提供する。

## 対象ホスト

ビルド成果物は `build/CLAP/Bitwig-AS1.clap` に配置する。

Bitwig では同じトラックに `Bitwig-AS1 → HW Instrument` の順で配置する。外部 MIDI ポートと AS-1 宛ての出力チャンネルは `HW Instrument` で選ぶ。AS-1 の音声を同じトラックに戻す場合は、`HW Instrument` で音声入力も選ぶ。 [Bitwig の HW Instrument](https://www.bitwig.com/userguide/latest/hardware/)

## UI と操作

| 操作 | 値・表示 | 動作 |
| --- | --- | --- |
| Bank | `U1`〜`U5`、`F1`〜`F5` | バンクを選び、Program を `1` に戻して選択を送信する。 |
| Program | `1`〜`99` | 現在のバンク内で音色を選び、選択を送信する。数値は整数として扱い、範囲外の値は最寄りの端に丸める。 |
| Decrease / Increase | `−` / `+` | 前後の音色へ 1 つ移動して選択を送信する。 |
| Delay | `0 / 5 / 10 ms` | Bank Select から Program Change までの間隔を設定する。 |

- Bank は User と Factory を識別できる表示にする。選択中のバンクとプログラム番号を表示する。
- 前後移動の順序は `U1 → U2 → U3 → U4 → U5 → F1 → F2 → F3 → F4 → F5`。各バンクの `99` から進むと次のバンクの `1`、`1` から戻ると前のバンクの `99` になる。全体の両端 `F5 / 99` と `U1 / 1` は循環する。
- 新規インスタンスの初期値は `U1 / 1`、Delay `0 ms`。

## MIDI 出力

### プログラム選択

1. Bank Select LSB を `CC#32` で送る。表示上のバンクと MIDI 値の対応は次のとおり。

   | バンク | U1 | U2 | U3 | U4 | U5 | F1 | F2 | F3 | F4 | F5 |
   | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
   | CC#32 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |

2. Program Change を送る。値は画面のプログラム番号から `1` を引いた `0`〜`98`。

`U5 = 4` と `F1 = 5` を含むバンクの対応は、Max for Live 版の実機確認記録に従う。

- プログラム選択は毎回 `CC#32 → Program Change` の順で送る。同一バンク内の移動もこの順序で送る。
- Delay が `0 ms` の場合は待ち時間を挟まず順番に送る。`5 / 10 ms` の場合は `CC#32` を先に送り、Program Change だけを遅延させる。指定間隔は処理ブロックをまたいでも維持する。
- 新しい選択が来た時点で前の Program Change が保留中なら、それを破棄して新しい選択を送る。
- Delay 変更時に Program Change が保留中なら、変更時点から新しい間隔で再予約する。`0 ms` への変更時は保留中の Program Change をすぐに送る。Delay の変更では `CC#32` を再送せず、保留がなければ MIDI 出力は発生しない。
- インスタンスの削除時は保留中の Program Change を破棄する。

### MIDI 入出力と thru

- CLAP の MIDI 入出力を各 1 ポート持つ。生成した Bank Select と Program Change は MIDI チャンネル 1 で出力する。物理ポートと送信チャンネルは Bitwig の `HW Instrument` で選ぶ。
- 受け取ったチャンネル MIDI メッセージは、内容・チャンネル・ブロック内の時刻を保って出力する。
- AS-1 の MIDI Clock Mode は本体で `Slave` に設定する。MIDI Clock と Start/Stop の送信は Bitwig の同期設定で行う。

## 新規挿入と状態の保存・復元

- 保存状態のない新規挿入時は、初期値 `U1 / 1`、Delay `0 ms` を表示するだけとする。音色選択を操作したときに Bank Select と Program Change を送る。
- Bank、Program、Delay をインスタンスごとに Bitwig プロジェクトへ保存する。旧版で保存したプロジェクトからもこの3項目を復元する。保留中の送信は一時状態として扱う。
- 復元開始時に保留中の Program Change を破棄する。Bank と Program はそれぞれ保存値を適用する。通常操作の「Bank 選択で Program を `1` に戻す」処理は復元中に適用しない。
- 保存済みプロジェクトを開いて全項目を復元した後、画面を同期する。最初の処理ブロックで確定した Bank Select を送り、復元した Delay の経過後に Program Change を一度送る。
- エディターの開閉で送信は発生しない。状態の復元と送信はエディターを開いていない状態でも行う。

## 受け入れ条件

- 自動検証で、全 10 バンクの MIDI 値、Program Change の両端、全バンク境界の前後移動、`U5 / 99 ↔ F1 / 1`、`F5 / 99 ↔ U1 / 1` を確認する。
- 自動検証で、Delay の 3 設定、処理ブロックをまたぐ遅延、連続操作での保留の置換、Delay 変更時の再予約と即時送信、旧版を含む状態復元時の送信回数と順序を確認する。
- Bitwig Studio で CLAP を読み込み、後段の `HW Instrument` で選んだ外部ポートとチャンネルに、`CC#32` と Program Change が順番どおり届くことを確認する。トランスポート停止中の操作と、演奏中の Note On/Off の通過・重複の有無も確認する。
- Bitwig Studio に新規挿入すると初期値が表示され、Bank Select・Program Change が出力されないことを確認する。保存済みプロジェクトを開くと、保存された Bank Select と Program Change が一組だけ出力されることを確認する。
- AS-1 の `MIDI Control Enable` をオンにし、受信チャンネルを `HW Instrument` の出力に合わせる。`U1 / 1`、`U5 / 99`、`F1 / 1`、`F5 / 99` の選択と、Delay 3 設定での反応を確認する。
- DAW と実機の確認は、ビルド成果物のパス・読み込み手順・確認項目をユーザーに渡して行う。

## 移植元

`m4l-AS1` の `devices/bank-program-changer/`（参照コミット `d00a72f`）。動作の根拠は `SPEC.md`、`bank_pc_controller_as1.js`、`ui_as1.maxpat`、`logic_as1.maxpat`、`patching-notes.md`。AS-1 の設定と実機確認結果は `AS1_MIDI_REFERENCE.md` に記録されている。
