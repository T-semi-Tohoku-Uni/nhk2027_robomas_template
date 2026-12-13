# nhk2027のロボマス制御用テンプレート

## 要件

- 絶縁ロボマスCAN基板のv3.1に対応

- 既存のコードから速度制御・角度(位置)制御・電流制御(定トルク回転)の機能を移行する

- 既存のものにはバグがあるようなので、改良する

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

`Core/Inc/app_config.h` の次の1行を変更します。既定値はCAN入力です。

```c
#define APP_INPUT_MODE APP_INPUT_CAN
```

試験時は `APP_INPUT_TEST` に変更し、保存 → Build → マイコンへの書き込みを行います。両モードとも指令未設定時は停止です。起動ログの `Command input: CAN` または `Command input: TEST` で、書き込んだモードを確認できます（モーターフィードバック待ちの後に表示）。

### 試験動作を書く

`Core/Src/test_command.c` の `test_command_update()` 内、全台停止を設定するループの後に記述します。例えば0x203へ電流指令を出す場合は次のようにします。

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

現在の本番CAN指令は `main.c` の0x230受信処理で、8 bytes中の前半 `int32_t` を0x202、後半を0x201の出力軸角度[deg]として、減速比36でカウントへ換算しています。速度・電流のCAN設定関数はありますが、それを呼ぶ受信ID／パケット定義は未実装です。追加する際は `command_source_set_can_speed()` / `command_source_set_can_current()` を使います。

CAN入力・試験入力とも `MotorCommand` → `apply_motor_command()` → ホーミング／制御演算 → モーターCAN送信という共通経路です。入力を切り替えてもゲインと制御部は共有します。

現在、フィードバック未受信／500 ms超の受信途絶ではその周期の出力を停止しますが、復帰時は保持した指令で再開します。上位CAN指令のタイムアウト判定はありません。0x201の受信途絶1200 ms超でMCUを再起動する既存処理も残っています。
