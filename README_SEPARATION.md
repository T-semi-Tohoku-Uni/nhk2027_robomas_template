# `User/` ディレクトリ分離構成ガイド (`README_SEPARATION.md`)

本テンプレートでは、STM32CubeMX が自動生成するコード（`Core/`）と開発者が記述するアプリケーションコード（`User/`）を明確に分離しています。
環境構築（CubeMX設定変更）以外の通常開発において **`Core/Src/main.c` を一切編集せずに開発できる構成** になっています。

---

## 1. 実装構造

### ディレクトリ構成

```text
nhk2027_mcu_template/
├── Core/                       # STM32CubeMX 自動生成領域（原則手動編集しない）
│   ├── Inc/
│   │   ├── main.h              # ピン定義・Error_Handler() 宣言
│   │   ├── fdcan.h / tim.h ... # 各ペリフェラルハンドル（hfdcan1, htim6 等）の extern 宣言
│   └── Src/
│       ├── main.c              # クロック・ペリフェラル初期化後に app_main() を呼ぶのみ
│       └── fdcan.c / tim.c ... # 各ペリフェラルの MX_*_Init() 実装
│
├── User/                       # ユーザー実装領域（普段の開発はここで行う）
│   ├── Inc/
│   │   ├── user_main.h         # app_main(), setup(), loop() の宣言
│   │   ├── can_comms.h         # FDCAN通信関数・TxHeader・エラーカウンタの宣言
│   │   └── byte_convert.h      # uint8_t ⇔ float / int32_t 変換関数の宣言
│   └── Src/
│       ├── user_main.c         # メイン処理（setup / loop）および全HALコールバック・_write()
│       ├── can_comms.c         # FDCAN初期設定・CAN_SEND()・DLC変換の実装
│       └── byte_convert.c      # ビッグエンディアン配列変換関数の実装
│
└── CMakeLists.txt              # User/ 配下のソース・インクルードパスを登録
```

### 各ファイルの役割

| ファイル | 役割・含まれる主な要素 |
| :--- | :--- |
| `Core/Src/main.c` | `HAL_Init()`、`SystemClock_Config()`、`MX_*_Init()` の実行後、`USER CODE 2` で `app_main()` を呼び出す。 |
| `User/Src/user_main.c` | ・`app_main()`: `setup()` 実行後に `while (1) { loop(); }` を回すエントリ関数<br>・`setup()`: 起動時に1回実行するユーザー初期化処理（CANフィルタ開始、TIM6割り込み開始など）<br>・`loop()`: メインループ処理<br>・HAL割り込みコールバック一式（`HAL_FDCAN_RxFifo1Callback`, `HAL_TIM_PeriodElapsedCallback` 等）<br>・`_write()`: `printf` を `huart2` へ出力するリターゲット関数 |
| `User/Src/can_comms.c` | ・共有変数: `TxHeader`, `can_tx_error_count`, `can_rx_error_count`<br>・FDCAN初期設定: `interboard_comms_CAN_RxTxSettings_init()` 他<br>・送信関数: `CAN_SEND()`<br>・DLC変換: `fdcan_dlc_to_bytes()`, `bytes_to_fdcan_dlc()` |
| `User/Src/byte_convert.c` | ・ビッグエンディアン型変換関数: `u8_to_float()`, `u8_to_int()`, `float_to_u8()`, `int_to_u8()` |

### 実行フロー

```text
Reset
 └─> main() [Core/Src/main.c]
      ├─ HAL_Init() / SystemClock_Config()
      ├─ MX_GPIO_Init() / MX_USART2_UART_Init() / MX_FDCAN1_Init() / MX_TIM6_Init() / MX_FDCAN3_Init()
      └─ app_main() [User/Src/user_main.c]
          ├─ setup()        <-- 初期設定はここに記述
          └─ while (1)
              └─ loop()     <-- メインループ処理はここに記述
```

---

## 2. 使用方法（開発手順）

### 基本的なコード記述場所
1. **起動時の初期化処理**: `User/Src/user_main.c` の `setup()` 内に記述します。
2. **メインループ処理**: `User/Src/user_main.c` の `loop()` 内に記述します。
3. **割り込み処理（タイマ周期制御・CAN受信など）**: `User/Src/user_main.c` の各 `HAL_*Callback()` 内に記述します。
4. **CAN送信 / バイト配列変換**:
   `#include "can_comms.h"` および `#include "byte_convert.h"` をインクルードして呼び出します（`user_main.c` にはインクルード済み）。
   ```c
   float target[2] = {1.5f, -2.0f};
   uint8_t tx_buf[8] = {0};
   float_to_u8(target, tx_buf, 2U); // 要素数 2 (8 bytes)
   CAN_SEND(0x100U, 8U, tx_buf, &hfdcan1, &TxHeader);
   ```

### STM32CubeMX (`.ioc`) でピンやペリフェラルを追加した場合
1. STM32CubeMX で設定を変更し、**GENERATE CODE** を実行します。
2. `Core/Inc/` と `Core/Src/` に新しいペリフェラルのファイル（例: `adc.h`, `spi.h`, `tim.h`）が自動生成・更新されます。
3. 使いたい `User/Src/*.c` 側で該当ヘッダ（例: `#include "spi.h"`）をインクルードするだけで、`hspi1` などのハンドルをそのまま使用できます（**`main.c` の編集は不要です**）。

### `User/` に新しい `.c` / `.h` ファイルを追加する場合
モジュールを増やす場合（例: `motor_ctrl.c`, `motor_ctrl.h`）は以下の手順で行います。
1. ヘッダを `User/Inc/motor_ctrl.h`、ソースを `User/Src/motor_ctrl.c` に作成します。
2. ルート直下の **`CMakeLists.txt` の `target_sources` に `.c` ファイルを追記**します（`User/Inc` は登録済みのためヘッダ側の追記は不要です）。
   ```cmake
   target_sources(${CMAKE_PROJECT_NAME} PRIVATE
       User/Src/user_main.c
       User/Src/can_comms.c
       User/Src/byte_convert.c
       User/Src/motor_ctrl.c   # <-- 追加したファイルを登録
   )
   ```

---

## 3. 注意事項（必ず確認してください）

### ⚠️ 1. `Core/Src/main.c` の `while (1)` には処理を書かない
`main.c` の `USER CODE 2` で呼び出される `app_main()` が内部に無限ループ `while (1)` を持っているため、**処理は `main.c` 側の `while (1)` には一切到達しません**。メインループ処理は必ず `User/Src/user_main.c` の `loop()` に記述してください。

### ⚠️ 2. 新規 `.c` ファイルの `CMakeLists.txt` 登録忘れに注意
新しい `.c` ファイルを作成した際、`CMakeLists.txt` への追記を忘れるとコンパイル対象になりません。
特に **`HAL_*Callback()` などの `__weak` 関数のみを記述したファイルを登録し忘れた場合、リンクエラーにならず HAL 側の空関数が使われ続ける（コールバックが一切呼ばれない）** ため注意してください。

### ⚠️ 3. HALコールバック関数の定義場所は `user_main.c` に集約する
`HAL_TIM_PeriodElapsedCallback` や `HAL_FDCAN_RxFifo1Callback` などのコールバック関数は、プロジェクト全体で1箇所にしか定義できません（複数ファイルで定義すると `multiple definition` リンクエラーになります）。
コールバック関数自体はすべて `User/Src/user_main.c` に置き、別モジュールの処理を呼びたい場合はコールバック内から各モジュールの関数を呼び出してください。

### ⚠️ 4. CubeMX の Code Generator 設定を変更しない
STM32CubeMX の **Project Manager > Code Generator** にある
`Generate peripheral initialization as a pair of '.c/.h' files per peripheral`
のチェックは常に **ON** のままにしてください。OFF にすると `fdcan.h` 等が参照できなくなり、`User/` 側からペリフェラルハンドル（`hfdcan1` 等）が見えなくなります。

### ⚠️ 5. 実機運用時の CAN フィルタ設定と割り込み内 `printf` 禁止
* `User/Src/can_comms.c` の `interboard_comms_CAN_filter_init()` は初期状態でテスト用に全標準ID（`0x000`〜`0x7FF`）を受信する設定になっています。実機ロボットでは不要な受信割り込み負荷を下げるため、`FilterID1` / `FilterID2` を必要なID範囲に絞ってください。
* 割り込みコールバック（`HAL_FDCAN_RxFifo1Callback`, `HAL_TIM_PeriodElapsedCallback` 等）の中で `printf` を使用すると、UART送信待ちによる制御周期破綻やデッドロックの原因になるため使用しないでください。
