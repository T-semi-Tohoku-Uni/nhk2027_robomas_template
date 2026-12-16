# NHK2027 Robomas制御テンプレート

## 要件

- 絶縁ロボマスCAN基板のv3.1に対応

- 既存のコードから速度制御・角度(位置)制御・電流制御(定トルク回転)の機能を移行する

- 開発段階のテンプレートです。機構固有の設定と未実装の安全処理があるため、利用前に以下を確認してください。

## ファイル構成

通常の開発は `User/` 配下で行います。`Core/Src/main.c` はCubeMXの初期化後に `app_main()` を呼び、以後は `User/Src/user_main.c` の `setup()` と `loop()` が動作します。分離構成の詳細は `README_SEPARATION.md` を参照してください。

| ファイル | 役割 |
|---|---|
| `Core/Src/main.c` | CubeMXによるクロック・周辺機器初期化と `app_main()` 呼び出し |
| `User/Src/user_main.c` / `User/Inc/user_main.h` | `app_main()`・`setup()`・`loop()`、機構設定、HALコールバック、CAN指令解釈、ホーミング、ログ出力 |
| `User/Src/motor_control.c` | 共通指令の適用、操作API、PID、位置更新。HALやCANに依存しない制御演算 |
| `User/Src/can_comms.c` / `User/Inc/can_comms.h` | 上位／モーターCAN初期化、DLC変換、共通送信、モーター電流指令のパケット化 |
| `User/Inc/app_config.h` | CAN／試験入力の選択 |
| `User/Src/command_source.c` / `User/Inc/command_source.h` | CAN指令の保持、入力元の選択。共通指令 `MotorCommand` を制御処理へ渡す |
| `User/Src/test_command.c` / `User/Inc/test_command.h` | 試作機構を動かすための指令生成 |
| `User/Inc/motor_control.h` | モーター構造体、共通指令 `MotorCommand`、制御周期・エンコーダ定数、制御APIの宣言 |
| `User/Src/byte_convert.c` / `User/Inc/byte_convert.h` | ビッグエンディアンのバイト列と `int32_t`・`float` の変換 |
| `Core/Src/fdcan.c` | FDCAN1・FDCAN3の周辺機器／ピン初期化 |
| `Core/Src/gpio.c` | リミットスイッチ、EXTI、LED設定 |
| `Core/Src/tim.c` | TIM6による制御周期の設定 |
| `Core/Src/usart.c` | UART設定。`printf()` の出力処理はuser_main.cの `_write()` |
| `Core/Src/stm32g4xx_it.c` | CAN・タイマー・EXTIの割り込み入口 |
| `nhk2027_robomas_template.ioc` | STM32CubeMXの設定元 |
| `CMakeLists.txt` / `CMakePresets.json` | ビルド対象とDebug／Release設定 |

周辺機器設定は原則CubeMXで変更します。再生成時には `USER CODE` 範囲外の手書き変更が消えないか確認してください。`user_main.c` は制御演算と通信処理を呼び出す役割です。制御演算の変更は `motor_control.c`、CAN初期化や送信形式の変更は `can_comms.c`、試験指令の変更は `test_command.c` で行います。

TIM6コールバックは、`check_motor_communication()` → `update_homing()` → `update_motor_controls()` → `motor_can_send_all()` → `send_motor_feedback()` の順に処理します。前後の判定・入力切替・停止優先・周期は維持しています。HALのCAN受信・EXTIコールバックは、機構との対応があるため `user_main.c` に集約しています。

`motor_can_init()` はモーター側CANを開始し、`motor_can_send_all(motors, count)` は各モーターの最終電流指令を0x200／0x1FFの8 bytesへまとめて送信します。送信バッファとヘッダーは通信側で管理します。送信失敗は戻り値と `can_tx_error_count` に反映しますが、エラー時の停止・復旧処理は追加していません。

## 起動と制御の流れ

1. GPIO・UART・CAN・TIM6を初期化する。
2. 指令入力とモーターごとのCAN ID・上限・PIDゲインを初期化する。初期モードは全台停止です。
3. CANを開始し、いずれか1台のフィードバックを待つ。
4. 100 ms後、全台に `motor_set_home()` を呼んで現在位置をゼロとして設定する。
5. `setup()` の最後にTIM6を開始し、1 ms周期で制御する。以後 `app_main()` が `loop()` を繰り返し呼びます。`loop()` は現在空です。

アプリケーションの起動処理は `User/Src/user_main.c` の `setup()` にあります。モーター・指令の初期化 → CAN開始 → フィードバック待ち → 位置ゼロ設定 → TIM6開始の順序は維持しています。フィードバックが1台も来なければ `setup()` 内で待機し、`loop()` には到達しません。`Core/Src/main.c` の `while (1)` には通常到達しないため、処理は `loop()` に記述してください。

周期処理は「スイッチ確認 → 選択した入力元から指令取得・適用 → 停止／ホーミング／通常制御の選択 → 多回転位置更新 → フィードバックの受信状態確認 → 電流指令算出 → モーターCAN送信」の順です。指令未設定のモーターは停止を維持します。

## モーターの対応と単位

| 配列 | フィードバックCAN ID | 現在の扱い |
|---|---|---|
| `motors[0]` | `0x201` | PC1で原点復帰。CAN／試験入力から指令を受ける |
| `motors[1]` | `0x202` | PC0で原点復帰。CAN／試験入力から指令を受ける |
| `motors[2]` | `0x203` | 起動時位置をゼロとして使用 |
| `motors[3]` | `0x204` | 起動時位置をゼロとして使用 |

| 構造体の要素 | 内容 |
|---|---|
| `can_id`, `speed_limit_rpm`, `current_limit` | モーターごとの設定 |
| `mode` | 利用者が指定する制御モード |
| `feedback` | CAN受信値、最終受信時刻、多回転位置 |
| `target` | 位置・速度・電流の目標値 |
| `position_pid`, `speed_pid` | 各制御器のゲインと内部状態 |
| `current_command` | 最終的にESCへ送る電流指令 |

`feedback.encoder_raw` は0〜8191の1回転内エンコーダ値です。電流フィードバックと指令の生値を、アンペアやNmとして直接扱わないでください。換算係数は使用するモーター／ESC仕様に合わせます。

多回転位置は前回エンコーダ値との差を半回転未満と仮定して更新します。長い受信途絶後の回転量を復元する機能ではありません。

## モーター制御テンプレート

`Motor` は設定、CANフィードバック、制御目標、位置・速度PID、最終電流指令を保持します。指令は `MotorCommand` を通して渡します。周期処理が指令を反映するため、入力側から `motors[]` を直接変更しないでください。

- `MOTOR_CONTROL_CURRENT`: `target.current` をそのまま定トルク（電流）指令として送信
- `MOTOR_CONTROL_SPEED`: `target.speed_rpm` を速度 PID で電流指令へ変換
- `MOTOR_CONTROL_POSITION`: `target.position_count` を位置 PID、続いて速度 PID で電流指令へ変換
- `MOTOR_CONTROL_DISABLED`: 電流指令を 0 に固定

位置の内部単位は多回転エンコーダカウント、速度はモーターから受け取る rpm、電流は ESC に送る生の `int16_t` 指令値です。機構側の rad / deg / mm への変換は、CAN受信時または目標設定時の境界で行ってください。

## 指令入力モード

制御コアは `MotorCommand` だけを受け取り、指令入力は `CommandSource` で切り替えます。

ビルドはVS Code左下のBuildボタンに統一できます。Debug／Releaseは最適化などの設定であり、入力元の選択とは独立しています。旧Testプリセットは削除しました。選択中の場合はDebugへ切り替えてください。

### 入力元を選ぶ

`User/Inc/app_config.h` の次の1行を変更します。既定値はCAN入力です。

```c
#define APP_INPUT_MODE APP_INPUT_CAN
```

試験時は `APP_INPUT_TEST` に変更し、保存 → Build → マイコンへの書き込みを行います。両モードとも指令未設定時は停止です。起動ログの `Command input: CAN` または `Command input: TEST` で、書き込んだモードを確認できます（モーターフィードバック待ちの後に表示）。

### 試験動作を書く

`User/Src/test_command.c` の `test_command_update()` 内、全台停止を設定するループの後に記述します。例えば0x203へ電流指令を出す場合は次のようにします。

```c
if (count > 2U) {
    commands[2] = (MotorCommand){
        .mode = MOTOR_CONTROL_CURRENT,
        .current = 100,
    };
}
```

速度試験は `.mode = MOTOR_CONTROL_SPEED, .speed_rpm = 300`、位置試験は `.mode = MOTOR_CONTROL_POSITION, .position_count = 1024.0f` に置き換えます。値は記述例です。設定した指令は毎周期継続し、自動停止時間はありません。停止させるには停止指令を生成する処理を記述するか、全台停止のみのプログラムに戻して書き込みます。

配列は0x201から順にindex 0〜3です。未指定のモーターは毎周期停止します。試験関数は1 ms周期の割り込み内で呼ばれるため、`HAL_Delay()`、待ちループ、`printf()` を入れないでください。

試験モードでは上位CANの駆動指令を無視しますが、モーターCANの送受信は必要です。0x201・0x202は有効な駆動指令を与えると、未原点復帰なら先に探索します。停止指令は探索より優先します。スイッチ極性と探索方向は実機に合わせてください。

### 本番CANへ移す

`APP_INPUT_MODE` を `APP_INPUT_CAN` に戻し、同じBuildボタンでビルド・書き込みを行います。試験関数は呼ばれなくなります。

現在の本番CAN指令は `user_main.c` の0x230受信処理で、8 bytes中の前半 `int32_t` を0x202、後半を0x201の出力軸角度[deg]として、減速比36でカウントへ換算しています。速度・電流のCAN設定関数はありますが、それを呼ぶ受信ID／パケット定義は未実装です。追加する際は `command_source_set_can_speed()` / `command_source_set_can_current()` を使います。

CAN入力・試験入力とも `MotorCommand` → `apply_motor_command()` → ホーミング／制御演算 → モーターCAN送信という共通経路です。入力を切り替えてもゲインと制御部は共有します。


電流モードはESC内部の電流制御を利用する定トルク指令です。STM32側で電流フィードバックを使うPIDは実行しません。

## 制御内部の操作API

以下は `apply_motor_command()` が利用する制御内部のAPIです。利用者の試験コードは前述の `test_command.c` に書き、`MotorCommand` を生成してください。`main()` で一度だけ `motors[]` を変更しても、次の周期で入力元の指令に上書きされます。

| 関数 | 動作 |
|---|---|
| `motor_disable(motor)` | 停止モードへ変更し、電流目標・最終電流指令を0にし、両PIDをリセット |
| `motor_set_current(motor, value)` | 電流上限に収めて電流制御へ変更 |
| `motor_set_speed_rpm(motor, rpm)` | 速度上限に収め、速度PIDをリセットして速度制御へ変更 |
| `motor_set_position_count(motor, count)` | 位置目標を設定し、位置PIDをリセットして位置制御へ変更 |
| `motor_set_home(motor)` | 現在位置・位置目標をゼロにし、両PIDをリセット。物理的に原点を探す関数ではない |

速度・位置APIを毎周期呼ぶと対応するPID状態も毎周期消えます。`apply_motor_command()` はモード切替時にAPIを呼び、同じモードの継続中は目標値だけを更新します。したがって `test_command.c` から毎周期 `MotorCommand` を生成して構いません。`motor_set_home()` は `homing_done_201/202` を変更しません。

角度指定専用のAPIはありません。出力軸角度から位置カウントへの変換は、実機の減速比を使います。

```c
position_count = output_deg / 360.0f * gear_ratio * 8192.0f;
```

## ホーミングと停止

0x201・0x202が未原点復帰で、停止以外の指令を受けた場合、通常の指令より優先して `HOMING_SPEED_RPM`（500 rpm）で探索します。`MOTOR_CONTROL_DISABLED` の指令は探索より優先され、停止中は探索を開始・再開しません。試験中に停止する場合も、`test_command.c` で停止指令を生成します。

停止指令は制御周期で電流0として送信されます。これは出力停止であり、位置保持や機械的なブレーキではありません。停止しても原点復帰の完了状態は維持します。未完了のまま駆動指令を与えると探索を再開します。探索中は内部の速度目標が上書きされますが、入力元の指令は保持され、毎周期適用されます。

| ピン | 対象 | 周期処理での原点判定 | EXTIコールバック |
|---|---|---|---|
| PC0 | 0x202 | LOWで初回原点設定 | 発生するたび原点設定 |
| PC1 | 0x201 | HIGHで初回原点設定 | 原点未完了時だけ原点設定 |

両方ともプルアップ・立ち上がりEXTIです。押すとGNDにつながる配線なら押下はLOW・立ち下がりになります。判定と実配線を合わせてください。PC2〜PC7もEXTIが有効ですがモーターとの対応処理はありません。チャタリング除去と探索タイムアウトは未実装です。

## CAN通信仕様

上位CANのデータ変換はビッグエンディアンです。FDCAN1送信はCAN FD＋BRSなので、上位側も設定を合わせます。

| バス／方向 | ID | 内容 |
|---|---|---|
| FDCAN1受信 | `0x230` | 8 bytes。先頭 `int32_t` は0x202、後半は0x201の出力軸目標角度[deg]。減速比36でカウントへ換算 |
| FDCAN1送信 | `0x211` | 4 bytesの `float`。0x201のモーター軸角度[rad]、減速比補正なし。10制御周期ごとに送信 |
| FDCAN1送信 | `0x520` | 通信途絶通知。8 bytes中、先頭4 bytesに `int32_t` の1、残りは0 |
| FDCAN3受信 | `0x201`〜`0x204` | 先頭から角度・速度・電流を各2 bytesのビッグエンディアンとして読む |
| FDCAN3送信 | `0x200` | 4台分の電流指令。各2 bytes、0x201から順に格納 |

CAN入力モードでは `0x230` の受信で0x201・0x202の共通指令が位置モードへ変わり、停止状態から有効化されます。以後は最後の指令を保持します。試験入力モードではこの上位CAN指令を制御へ反映しません。現在の受信処理には、上位CANから停止・速度・電流指令を指定するパケット定義はありません。

0x205〜0x208向けの `0x1FF` 送信分岐もありますが、現在の配列は4台・0x201〜0x204固定です。8台を使うには台数・ID・受信処理などの変更が必要です。

## 機構に合わせて変更する設定

| 設定 | 現在値／変更箇所 |
|---|---|
| 台数・CAN ID | `motors[4]`、初期化・受信・制御ループの固定台数 |
| 電流上限 | `MOTOR_CURRENT_LIMIT` = 16384、各 `current_limit`、速度PIDの `output_limit` |
| 速度上限 | `MOTOR_SPEED_LIMIT_RPM` = 5200、各 `speed_limit_rpm`、位置PIDの `output_limit` |
| 位置PID | 初期化部の `kp=1.2, ki=0, kd=0` |
| 速度PID | 初期化部の `kp=5, ki=1, kd=0` |
| 制御周期 | TIM6設定と `motor_control.h` の `CONTROL_PERIOD_S` = 0.001。変更時は両方を合わせる |
| 減速比 | CAN受信の `36.0f`。試験入力の角度換算も実機に合わせる |
| ホーミング | 固定CAN ID判定、PC0/PC1判定、`HOMING_SPEED_RPM` |

初期値は対象機構での動作保証値ではありません。ゲインは速度ループから調整し、その後に位置ループを調整します。PIDには出力制限と積分値制限があります。加減速制限は未実装です。

## 現在の制約と確認手順

- 起動待ちは1台受信で抜けます。未受信の他モーターも制御ループに入りますが、電流指令は0に抑えられます。後から接続したモーターの初回位置を個別にゼロ設定する処理はありません。
- 各モーターのフィードバック未受信・500 ms超の受信途絶では、その周期の出力を0にします。通信復帰時は保持していた指令で再開し、PID状態も自動リセットされません。
- 0x201・0x202について500 ms超〜1199 ms未満の途絶を上位へ通知し、0x201の受信途絶が1200 msを超えるとMCUを再起動します。
- 上位CAN指令のタイムアウトはなく、最後の目標を保持します。
- CAN指令の周期処理へのコピーは短時間の割り込み禁止で保護しています。入力側で `motors[]` を直接操作する使い方は想定していません。
- モーターCAN送信失敗時の停止・復旧処理は未実装です。モーター送信も `CAN_SEND()` 経由となり、キュー追加失敗は `can_tx_error_count` で数えます。物理バス上の全通信エラーを網羅するカウンターではありません。

変更後は次を確認してください。

1. ビルドし、モーターを駆動せずスイッチの押下レベルとEXTI発生を確認する。
2. 対象の `feedback` が更新されることを確認する。
3. 試験入力で原点未検出中に停止指令を生成し、送信電流が0になり、複数周期後も探索を再開しないことを確認する。
4. 明示的な駆動指令で探索を再開し、原点検出後の動作を確認する。
5. 電流制御、速度制御、位置制御の順に対象機構で検証する。

今後の設計課題は、通信異常からの復帰方針、上位CANの停止指令・指令タイムアウト、設定の集約です。
