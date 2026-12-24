# Lỗi đã biết trong source base

Các lỗi phát hiện khi dựng sản phẩm từ base này. **Tất cả đã sửa** — #1–#7 trong `v1.1.0`,
#8–#11 trong `v1.1.1`, #12–#13 trong `v1.1.2`. Dự án mới clone từ tag `v1.1.2` trở đi không còn mang
chúng. Dự án tạo từ bản cũ hơn thì phải tự chép bản sửa sang (xem dòng *File* của từng mục).

| # | Lỗi | Mức | Trạng thái | Kiểm chứng |
|---|---|---|---|---|
| 1 | `HardwareSerial::flush()` là hàm rỗng | Cao với RS485 | ✅ Đã sửa v1.1.0 | Phần cứng |
| 2 | `HardwareSerial::write()` đánh mất tín hiệu đánh thức TXE, ghi đè khi ring đầy | **Nghiêm trọng** | ✅ Đã sửa v1.1.0 | Phần cứng, 2.000 khung |
| 3 | Bootloader kẹt ở "uart boot" dù app còn nguyên — BSF bị xoá giữa chừng, hoặc reset trong 5 s sau OTA | **Nghiêm trọng** | ✅ Đã sửa v1.1.0 (boot 0.0.2) | Phần cứng, 6 kịch bản |
| 4 | Vector USART2 phụ thuộc cờ; bật cả `TASK_MBMASTER_EN` và `TASK_ZIGBEE_EN` → `FATAL` | Cao | ✅ Đã sửa v1.1.0 | Build 4 tổ hợp cờ |
| 5 | `Serial2.begin()` nằm trong `#if TASK_ZIGBEE_EN`; baud cố định 115200 | Trung bình | ✅ Đã sửa v1.1.0 | Build |
| 6 | Không tắt được `TASK_MBMASTER_EN` — build hỏng | Trung bình | ✅ Đã sửa v1.1.0 | Build |
| 7 | Macro chân USART2 và RS485 đảo TX/RX so với silicon | Thấp | ✅ Đã sửa v1.1.0 | Build |
| 8 | `io_cfg_adc1()`: `ADC_InitTypeDef` không khởi tạo → rác vào CR1/CR2, kênh ADC ngoài đọc ra 0 | **Nghiêm trọng** | ✅ Đã sửa v1.1.1 | Phần cứng (dự án LoRa) |
| 9 | `io_rs485_dir_mode_output()` thiếu `GPIO_PuPd` → rác vào PUPDR, lan sang chân RX RS485 | Cao | ✅ Đã sửa v1.1.1 | Phần cứng, đọc PUPDR |
| 10 | `SPI.cpp` của bootloader: `setDataMode()` / `setClockDivider()` nạp struct rác vào SPI | Thấp (chưa ai gọi) | ✅ Đã sửa v1.1.1 (boot 0.0.3) | Build + boot chạy |
| 11 | `buzzer.c`: `NVIC_IRQChannelSubPriority` không gán | Thấp (đang vô hại) | ✅ Đã sửa v1.1.1 | Build |
| 12 | Cờ biên dịch trong `pio_build_flags.py` (`-std=gnu99`, `-std=gnu++11`, `-fno-use-cxa-atexit`) không tới file nguồn nào | Trung bình | ✅ Đã sửa v1.1.2 | Build `-v` |
| 13 | Version app gõ cứng `{0, 0, 0, 3}` — đổi `APP_VERSION` chỉ đổi tên file, board vẫn báo 0.0.0.3 | Trung bình | ✅ Đã sửa v1.1.2 | Phần cứng |

Cộng thêm các [bẫy không phải lỗi](#bẫy--không-phải-lỗi-nhưng-đã-làm-mất-thời-gian) ở cuối.

**Nâng board đang chạy lên bản sửa:**

| Lỗi | Cần nạp lại |
|---|---|
| #1, #2, #4–#9, #11–#13 | **app** — là code của app (#12 build lại cả boot) |
| #3, #10 | **bootloader** — nạp `release/boot/ak_base_kit_boot_v<x.y.z>.bin` của bản mới nhất (từ v1.1.1) tại `0x08000000`. Console in `[BOOT] version: 0.0.3` là đã lên bản mới |

---

## 1. `HardwareSerial::flush()` là hàm rỗng

**File:** `sources/application/platform/stm32l/arduino/cores/HardwareSerial.cpp`

```cpp
void HardwareSerial::flush() {

}
```

Ai gọi `flush()` cũng tưởng đã đợi xong trong khi chưa đợi gì. Vô hại với console (ghi rồi đi
tiếp), nhưng với **RS485 bán song công** thì hạ chân DE lúc ring còn dữ liệu là **cắt cụt khung**.

**Đã sửa:** đợi ring rỗng thật, có chặn số vòng (`SERIAL_TX_FULL_GUARD` trong `HardwareSerial.h`)
để không treo nếu bị gọi lúc ngắt đang tắt.

> Ring rỗng **chưa** có nghĩa byte cuối đã rời chân TX — nó còn trong thanh ghi dịch. Trước khi
> hạ DE vẫn phải đợi cờ `USART_FLAG_TC`.

---

## 2. `HardwareSerial::write()` đánh mất tín hiệu đánh thức TXE

**File:** `sources/application/platform/stm32l/arduino/cores/HardwareSerial.cpp`

Bản cũ:

```cpp
if (_tx_buffer_head == _tx_buffer_tail) {        // (A) quyết định TRƯỚC khi ghi
	_flag_trigger_putc = true;
}
_tx_buffer[_tx_buffer_head] = c;                 // không kiểm tra ring đầy
ENTRY_CRITICAL();
_tx_buffer_head = i;                             // (B)
EXIT_CRITICAL();
if (_flag_trigger_putc) {                        // (C)
	_pf_tringger_putc();
}
```

1. **Race giữa (A) và (B).** Ring còn một byte → (A) quyết định *không cần* đánh thức. Trước (B),
   ISR TXE rút nốt byte đó rồi **tắt** ngắt TXE. Byte vừa ghi nằm lại, không ai đánh thức. Lần ghi
   sau thấy ring **không** rỗng nên cũng không đánh thức → **kẹt cứng** tới khi ring quay vòng.
2. **Không kiểm tra ring đầy** — ghi đè lên byte chưa kịp gửi.

**Triệu chứng đo được:** hỏng theo cụm **đúng 6 khung** liên tiếp (256 byte ring ÷ 43 byte mỗi
phản hồi Modbus ≈ 5,95); master nhận hai byte đầu rồi im; ~4 % khung hỏng.

**Đã sửa:** chờ ring có chỗ (có chặn; hết chặn thì bỏ byte và trả 0 thay vì treo), rồi bật TXE
**vô điều kiện, ngay trong** critical section sau khi đặt `head`:

```cpp
ENTRY_CRITICAL();
_tx_buffer_head = i;
_pf_tringger_putc();
EXIT_CRITICAL();
```

| | trước | sau |
|---|---|---|
| 2.000 khung Modbus liên tục @9600 | ~4 % hỏng, theo cụm 6 | **0 %** |
| Thời gian đáp | 64,5 ms | 64,9 ms trung vị, 66,5 ms tối đa |

Đo trên AK MCU KIT 3I0 trong một dự án Modbus RTU slave dựng từ base này, 22/09/2026.

---

## 3. Bootloader kẹt ở "uart boot" dù app còn nguyên

**File:** `sources/boot/app/app.cpp` · nguyên nhân gốc ở `sys_boot_set()`
(`sources/application/sys/sys_boot.c`, `sources/boot/sys/sys_boot.c`)

`sys_boot_set()` **xoá rồi mới ghi** BSF. Trên **STM32L1 flash đã xoá đọc ra `0x00000000`**, nên
reset lọt vào giữa (IWDG, sụt nguồn, debugger treo lõi) để lại `fw_app_cmd.cmd = 0`. Bootloader
cũ chỉ chạy app khi `cmd == NONE`, còn lại rơi vào:

```
[BOOT] unexpected status
[BOOT] uart boot started
```

và **đứng chờ nạp UART mãi mãi**, nhìn từ ngoài như board treo.

Cùng một kiểu kẹt, ba đường dẫn tới:

| Đường dẫn | Khi nào |
|---|---|
| BSF bị xoá giữa chừng | App ghi lại BSF ở **lần boot đầu sau mỗi lần nạp firmware mới** (`task_fw` → `FW_CHECKING_REQ`), nên giai đoạn phát triển cửa sổ rủi ro mở rất thường. Gặp thật 23/09/2026: đọc thanh ghi bằng SWD `mode=HOTPLUG` treo lõi trong khi IWDG vẫn đếm |
| Reset trong **5 s sau OTA** | Bootloader ghi `cmd = UPDATE_RES` rồi chạy app; app đợi `FW_UPDATE_REQ_INTERVAL` (5 s) mới xoá về `NONE`. Reset trong khoảng đó → `UPDATE_RES` cũng không phải `NONE` |
| Board mới nạp app bằng SWD | BSF chưa ai ghi — lý do tồn tại target `pio run -e app -t bsf` |

Kèm một lỗi ngược chiều: BSF ghi "chạy app" nhưng **flash app trống** (xoá bằng SWD, nạp dở) thì
bootloader cũ **vẫn nhảy vào** — HardFault, reset vòng tròn — thay vì chờ nạp UART.

**Đã sửa (bootloader 0.0.2):** bootloader tự kiểm **bảng vector của app** thay vì chỉ tin BSF:

- con trỏ stack ban đầu nằm trong SRAM, căn 4 byte;
- vector reset là địa chỉ Thumb (bit 0 = 1) nằm trong vùng app.

Flash đã xoá đọc ra 0 → trượt cả hai. Hàm `app_image_is_plausible()`.

1. BSF không nói "chạy app" **nhưng** ảnh app hợp lệ → vá những trường BSF hỏng (lệnh ngoài
   `NONE..UPDATE_RES` về `NONE`, `psk` sai về `FIRMWARE_PSK`) rồi chạy app. Lệnh hợp lệ thì **giữ
   nguyên** — `UPDATE_RES` vẫn còn để app gửi thông báo "cập nhật xong". Header app (`bin_len`,
   `checksum`) app tự điền lại ở `FW_CHECKING_REQ`.
2. BSF nói "chạy app" **nhưng** ảnh app không hợp lệ → rơi xuống "unexpected status" → chờ nạp UART.
3. Luồng cập nhật từ external flash **không đổi**.

Chỉ đổi bootloader, **không đổi định dạng BSF** — app cũ lẫn app mới chạy được với bootloader mới,
và board ngoài hiện trường chỉ OTA app vẫn an toàn. Bootloader thêm 268 byte (6.820 / 8.192).

Đã chọn cách này thay vì BSF hai bản có CRC: cách đó an toàn hơn trước mất điện nhưng đổi định dạng
BSF, nên board chỉ được OTA app mới trong khi bootloader vẫn cũ sẽ **hỏng boot**.

**Kiểm chứng trên AK MCU KIT 3I0, 23/09/2026:**

| Kịch bản | Bootloader cũ (0.0.1) | Bootloader mới (0.0.2) |
|---|---|---|
| BSF bị xoá (`cmd 0`), app còn | kẹt uart boot | vá BSF → chạy app |
| `cmd = UPDATE_RES`, app còn | kẹt uart boot | chạy app, giữ `UPDATE_RES` |
| BSF bình thường | chạy app | chạy app, **không ghi flash** |
| BSF hợp lệ, **app trống** | nhảy vào rác | uart boot |
| BSF bị xoá, **app trống** | uart boot | uart boot |
| Nạp app bằng SWD lên BSF trống (board mới) | kẹt uart boot | vá BSF → chạy app |

Sau khi vá, app tự điền lại header vào BSF (`len 62176, checksum 0x61BE` — khớp với lúc trước khi
xoá).

**Cứu board còn mang bootloader cũ** — ghi lại lệnh hợp lệ; ô đang ở trạng thái đã xoá nên ghi
thẳng được:

```bash
STM32_Programmer_CLI -c port=SWD mode=UR -w32 0x08002044 0x00000001
```

`0x44` = bốn `firmware_header_t` (12 byte) + `fw_boot_cmd` (20 byte) → `fw_app_cmd.cmd`. Nếu cả
`psk` cũng mất thì chạy `pio run -e app -t bsf`.

---

## 4. Vector USART2 phụ thuộc cờ biên dịch

**File:** `sources/application/platform/stm32l/system.c`, `sources/application/app/app.h`

Bản cũ:

```c
#if defined (TASK_MBMASTER_EN) && defined (TASK_ZIGBEE_EN)
    default_handler,        //  USART2
#elif defined (TASK_MBMASTER_EN)
    vMBPUSART2ISR,          //  USART2
#elif defined (TASK_ZIGBEE_EN)
    uart2_irq,              //  USART2
#else
    default_handler,        //  USART2
#endif
```

Bật cả hai cờ: `Serial2.begin()` bật ngắt RXNE nhưng vector là `default_handler` →
`FATAL("SY", 0xEE)` ở byte đầu tiên nhận về. Dùng `Serial2` cho việc khác mà không bật Zigbee:
vector cũng là `default_handler`. Build vẫn xanh.

**Đã sửa:** USART2 có **một chủ duy nhất**, khai trong `app.h`:

| Cờ | Chủ của USART2 | Vector |
|---|---|---|
| `TASK_MBMASTER_EN` | mbmaster | `vMBPUSART2ISR` |
| `SERIAL2_EN` | Arduino `Serial2` | `uart2_irq` |
| không cờ nào | — | `default_handler` |

- `TASK_ZIGBEE_EN` **tự bật** `SERIAL2_EN` (Zigbee nói chuyện qua `Serial2`).
- Bật `TASK_MBMASTER_EN` cùng `SERIAL2_EN` (hoặc Zigbee) → **`#error` lúc biên dịch**, thông báo
  rõ ràng, thay vì `FATAL` lúc chạy.
- Vector trỏ `uart2_irq`, **không** trỏ thẳng `sys_irq_uart2`: `uart2_irq` bọc
  `task_entry_interrupt()` / `task_exit_interrupt()` mà kernel AK dùng để đếm độ sâu ngắt.

Kiểm bằng cách đọc thẳng ô vector 38 (mục thứ 54) trong `firmware.bin` rồi đối chiếu `nm`:

| Tổ hợp cờ | Build | Vector USART2 |
|---|---|---|
| Mặc định (`TASK_MBMASTER_EN`) | OK | `vMBPUSART2ISR` |
| Tắt mbmaster | OK | `default_handler` |
| Tắt mbmaster, `SERIAL2_EN` | OK | `uart2_irq` |
| `TASK_MBMASTER_EN` + `SERIAL2_EN` | `#error` | — |

```bash
python -c "import struct;d=open('firmware.bin','rb').read();print(hex(struct.unpack('<I',d[54*4:54*4+4])[0]))"
arm-none-eabi-nm firmware.elf | grep -i usart2
```

---

## 5. `Serial2.begin()` nằm trong `#if TASK_ZIGBEE_EN`; baud cố định

**File:** `sources/application/app/app.cpp`, `sources/application/platform/stm32l/io_cfg.h/.c`

Dùng `Serial2` cho việc khác mà không bật Zigbee thì USART2 **chưa từng được mở**. Thêm nữa,
`HardwareSerial::begin()` không có tham số baud và `io_uart2_cfg()` cố định **115200**.

**Đã sửa:**

- `Serial2.begin()` chạy theo `SERIAL2_EN` (cùng cờ quyết định vector ở #4).
- Baud lấy từ `SERIAL2_BAUDRATE`, mặc định 115200. Ví dụ Modbus:

```ini
    -DSERIAL2_EN
    -DSERIAL2_BAUDRATE=9600
```

---

## 6. Không tắt được `TASK_MBMASTER_EN`

**File:** `sources/application/app/app_modbus_pull.cpp`, `sources/application/app/shell.cpp`

Cờ trông như công tắc bật/tắt module, nhưng tắt đi là build hỏng:

```
app_modbus_pull.cpp:107:30: error: 'xMBMMaster' was not declared in this scope
```

`xMBMMaster` chỉ được khai khi bật cờ (`app_data.h`), nhưng `app_modbus_pull.cpp` luôn được biên
dịch và dùng nó vô điều kiện. Qua được chỗ đó thì `shell.cpp` cũng include, khai báo, đưa vào bảng
lệnh và gọi code Modbus — tất cả vô điều kiện.

Dự án không cần Modbus master — hoặc làm Modbus **slave**, vì mbmaster và slave tranh cùng USART2
và TIM4 — buộc phải tắt cờ này.

**Đã sửa:** bọc cả file `app_modbus_pull.cpp`, và trong `shell.cpp` bọc include, khai báo, dòng
bảng lệnh lẫn thân `shell_modbus`. Tắt mbmaster trả lại **7,8 KB flash** và 752 byte RAM
(58.180 → 50.384 byte flash).

---

## 7. Macro chân USART2 / RS485 đảo TX/RX so với silicon

**File:** `sources/application/platform/stm32l/io_cfg.h`

Theo datasheet STM32L151: **PA2 = USART2_TX, PA3 = USART2_RX** (AF7), khớp net `RS485_TX` /
`RS485_RX` trên AK MCU KIT 3I0. Bản cũ đặt ngược ở **hai** bộ macro, kèm sai tên AF:

```c
#define USART2_TX_PIN        GPIO_Pin_3        // thật ra là RX
#define USART2_TX_AF         GPIO_AF_USART1    // đây là USART2
#define USART2_RX_PIN        GPIO_Pin_2        // thật ra là TX
#define USART_RS485_TX_PIN   (GPIO_Pin_3)      // cùng lỗi
#define USART_RS485_RX_PIN   (GPIO_Pin_2)
```

Trước giờ **vô hại**: hai chân được cấu hình giống hệt nhau (AF, push-pull, kéo lên), và trên L1
`AF_USART1 == AF_USART2 == 7` — ở chế độ AF, chính USART quyết định chân nào phát. Nhưng sẽ thành
lỗi thật khi ai đó cấu hình riêng từng chân theo tên (TX open-drain, tạm chuyển TX sang GPIO để gửi
break), hoặc tra tên macro khi vẽ board mới.

**Đã sửa:** đổi lại `PIN`, `SOURCE` và `AF` cho cả `USART2_*` lẫn `USART_RS485_*`.

---

## Họ lỗi "struct cấu hình SPL không khởi tạo" (#8–#11)

`XXX_InitTypeDef s;` khai báo cục bộ mà **không** qua `XXX_StructInit(&s)` (hay `= {0}`) thì mọi
trường không gán là **rác trên stack**. Các hàm `XXX_Init()` của SPL OR thẳng các trường đó vào
thanh ghi. Nguy hiểm ở chỗ **rác đổi theo từng bản build** (stack đổi khi thêm code), nên "bản
trước chạy được" không chứng minh gì — và nó không bao giờ báo lỗi.

Đã rà **toàn bộ 62 biến** `*_InitTypeDef` cục bộ trong `sources/` (script so từng trường được gán
với định nghĩa struct của SPL), rồi đối chiếu tay với code SPL xem trường thiếu có được đọc không:

| Chỗ | Trường thiếu | Kết luận |
|---|---|---|
| `io_cfg.c` `io_cfg_adc1()` | `ADC_Resolution`, `ADC_ExternalTrigConv` | **Lỗi #8** |
| `io_cfg.c` `io_rs485_dir_mode_output()` | `GPIO_PuPd` | **Lỗi #9** — `GPIO_Init()` ghi PUPDR ở **mọi** mode |
| boot `SPI.cpp` `setDataMode()` / `setClockDivider()` | gần hết | **Lỗi #10** |
| `buzzer.c` `BUZZER_Init()` NVIC | `NVIC_IRQChannelSubPriority` | **Lỗi #11** |
| `io_cfg.c` `adc_bat_io_cfg()` | `GPIO_Speed`, `GPIO_OType` | Vô hại: chân analog, `GPIO_Init()` chỉ đọc hai trường này khi mode OUT/AF |
| `sys_cfg.c` (đưa mọi chân về analog) | `GPIO_OType` | Vô hại: như trên |
| `buzzer.c` biến `GPIO_InitStructure` | — | Vô hại: biến **toàn cục** nên tự bằng 0, và được gán đủ trước khi dùng |
| 53 biến còn lại | — | Gán đủ trường |

**Quy tắc cho code mới:** luôn gọi `XXX_StructInit(&s)` ngay sau khai báo, rồi mới gán trường.

### 8. `io_cfg_adc1()` — kênh ADC ngoài đọc ra 0

**File:** `sources/application/platform/stm32l/io_cfg.c` · gọi lúc khởi động ở **mọi** dự án
(`app.cpp`: "configure adc for thermistor and CT sensor")

Bản cũ chỉ gán 5/7 trường, bỏ `ADC_Resolution` và `ADC_ExternalTrigConv`. `ADC_Init()` OR rác vào
CR1/CR2. Dự án LoRa 18/09/2026: bản 1.5.0 CR2 = `0x361`, bản 1.5.1 (thêm code, stack đổi) CR2 =
`0x365` — khác đúng **bit 2 = `ADC_CFG` = chọn Bank B**. Ở Bank B "kênh 0" không còn là PA0 → đọc
ra 0. Rác còn bật cả DMA/DDS/DELS/PDD.

**Vrefint là kênh nội bộ, không phụ thuộc bank → vẫn đọc đúng.** Chính điều này đánh lạc hướng:
"ADC chạy tốt, chỉ kênh ngoài chết" trông y như lỗi phần cứng. Mất gần một buổi, thử sample time,
delay, bật clock COMP, nghi đứt mạch — tất cả sai. Chứng minh bằng GDB trên chip: xoá bit 2 → PA0
đọc 1144; bật lại → 0.

Base mặc định chỉ đọc Vrefint (`sys_ctr_get_vbat_voltage()`), nên lỗi **nằm im** cho tới khi dự án
đầu tiên đọc một kênh ngoài.

**Đã sửa** (chép từ LoRa `node-stm32`, đã chạy trên phần cứng — Vin đo lệch +0,09 % so với đồng hồ):
`ADC_StructInit()` trước khi gán, `ADC_Resolution_12b` tường minh, `NbrOfConversion = 1`, và
`ADC_BankSelection(ADC1, ADC_Bank_A)` sau `ADC_Init()`.

> Offset thanh ghi ADC của **STM32L1 khác F0/F1**: SQR5 = `0x40`, DR = `0x58`. Đọc nhầm offset
> từng dẫn tới kết luận sai "DR = 0 nên hỏng phần cứng".

### 9. `io_rs485_dir_mode_output()` — rác vào điện trở kéo của GPIOA

**File:** `sources/application/platform/stm32l/io_cfg.c` · cấu hình mặc định **có** gọi, qua
`mbportserial.c` của mbmaster

Không gán `GPIO_PuPd`. `GPIO_Init()` ghi PUPDR **ở mọi mode** (khác OSPEEDR/OTYPER chỉ ghi khi
OUT/AF), và ghi bằng `PUPDR |= GPIO_PuPd << (pin * 2)` **không cắt về 2 bit** — rác 32 bit dịch
trái lan sang **các chân cao hơn** của GPIOA, chứ không chỉ chân DIR.

**Đo trên chip, 23/09/2026** — nạp app base mặc định, đọc GPIOA lúc đang chạy. Hai bản chỉ khác
đúng chỗ sửa:

| | PUPDR | PA3 (**RS485 RX**) | PA4 |
|---|---|---|---|
| v1.1.0 | `0x241457D0` | `11` = **RESERVED** | `11` = **RESERVED** |
| v1.1.1 | `0x24145450` | kéo lên (đúng cấu hình UART) | không kéo |

`11` là giá trị **cấm dùng** theo reference manual. Rác rơi đúng vào chân thu RS485.

Dự án LoRa đã sửa chỗ này 18/09/2026, nhưng ghi chú bên đó tin rằng rác chỉ ảnh hưởng 2 bit của
chân DIR — phép đo trên cho thấy không phải.

**Đã sửa:** `GPIO_StructInit()` + `GPIO_PuPd = GPIO_PuPd_NOPULL`.

### 10. Bootloader `SPI.cpp` — setter nạp struct rác

**File:** `sources/boot/platform/stm32l/arduino/SPI/SPI.cpp`

`setDataMode()` và `setClockDivider()` khai `SPI_InitTypeDef` **cục bộ**, gán một hai trường rồi
gọi `SPI_Init()` — nạp rác vào gần hết CR1 (chế độ master/slave, độ rộng dữ liệu, NSS, tốc độ) và
CRCPR. Hiện **chưa ai gọi** hai hàm này trong bootloader nên chưa gây hỏng; bản của app
(`libraries/SPI`) giữ struct làm thành viên lớp nên đúng.

**Đã sửa:** một struct tĩnh `s_spi_init` dùng chung — `begin()` điền đủ, hai setter chỉ sửa trường
của mình. Bootloader lên **0.0.3**, kích thước không đổi (6.820 byte).

### 11. `buzzer.c` — SubPriority không gán

**File:** `sources/application/driver/buzzer/buzzer.c`

Gán `NVIC_IRQChannelPreemptionPriority` **hai lần**, không bao giờ gán `SubPriority`. Hiện vô hại vì
`NVIC_PriorityGroup_4` che hết phần sub; nhưng đổi priority group là rác chui thẳng vào mức ưu tiên
của ngắt TIM buzzer — ngắt đang ở preemption 0, cao hơn cả SysTick. Sửa từ dự án LoRa 18/09/2026.

---

## 12. Cờ biên dịch trong `pio_build_flags.py` không có tác dụng

**File:** `pio_build_flags.py`

Script thêm `-std=gnu99` (C), `-std=gnu++11 -fno-rtti -fno-exceptions -fno-use-cxa-atexit` (C++) —
khớp Makefile gốc — bằng `env.Append(...)`. Nhưng đây là POST script: lúc nó chạy PlatformIO đã tách
`projenv` (môi trường biên dịch code trong `src_dir`) ra khỏi `env`. Cờ **link** vẫn có tác dụng (bước
link dùng `env`), còn cờ **biên dịch** không tới được file nguồn nào. Kiểm bằng `pio run -v`: không
dòng lệnh nào có `-std=gnu99` hay `-std=gnu++11`; `-fno-rtti` có mặt chỉ vì platform tự thêm.

Hệ quả: tới v1.1.1 code được biên dịch bằng chuẩn mặc định của GCC 9.2 (gnu11 / gnu++14) chứ không
phải chuẩn chú thích mô tả, và `-fno-use-cxa-atexit` chưa từng bật. Code vẫn chạy — nhưng ai tin vào
chú thích (ví dụ viết code C++14 "vì đang là gnu++11 thì không được") sẽ bị dắt sai.

**Đã sửa:** `Import("env", "projenv")` và áp cờ biên dịch cho cả hai. Build sạch với đúng
gnu99/gnu++11: **0 cảnh báo, 0 lỗi** ở cả app lẫn boot; app nhỏ đi 72 byte flash, 8 byte RAM.

## 13. Version app gõ cứng

**File:** `sources/application/app/app.h`, `pio_build_flags.py`

`#define APP_VER {0, 0, 0, 3}` là thứ app in lúc khởi động và lệnh shell `ver` trả về. Nó không liên
quan gì tới `-DAPP_VERSION="x.y.z"` trong `platformio.ini` — biến đó chỉ dùng đặt tên file release.
Tài liệu dặn "đổi version thì sửa `-DAPP_VERSION`": làm đúng như vậy thì tên file đổi, còn board vẫn
báo `0.0.0.3` — không có cách nào biết board đang chạy bản nào.

**Đã sửa:** `APP_VERSION` là **nguồn duy nhất**. `pio_build_flags.py` tách nó ra
`APP_VER_MAJOR/MINOR/PATCH`, `app.h` dựng `APP_VER {major, minor, patch, 0}`. Trên AK MCU KIT 3I0,
app v1.1.2 in `App version: 1.1.2.0` lúc khởi động và ở lệnh `ver`. (Bootloader giữ version riêng
`BOOT_VER`, hiện 0.0.3.)

## 14. `sys_ctrl_delay_us/ms()` của bootloader không chờ — CHƯA SỬA

**File:** `sources/boot/platform/stm32l/sys_cfg.c`

`delay_coeficient` khởi tạo bằng 0 và không nơi nào trong bootloader gán lại, nên vòng chờ luôn có 0 lần lặp (GCC rút
hẳn hệ số thành hằng số 0, thấy bằng `objdump`, 24/12/2026). Các chỗ gọi (chờ flash SPI, chờ 1 s trước khi khởi động
lại) chạy không có khoảng nghỉ. Chưa sửa vì đổi nhịp của bootloader đã phát hành, cần thử lại OTA trên kit. Mã mới cần
chờ trong bootloader thì đừng dùng hai hàm này.

---

## Bẫy — không phải lỗi, nhưng đã làm mất thời gian

| Bẫy | Chi tiết |
|---|---|
| **`argv` của lệnh shell là cả dòng** | `shell_xxx(uint8_t* argv)` nhận nguyên dòng lệnh, kể cả tên lệnh. Base tự đếm offset (`*(argv + 4)` trong `shell_dbg`, `*(argv + 7)` trong `shell_modbus`). Lệnh mới phải bỏ token đầu |
| **Bản đồ flash** | Base này là chip **128K**: App ở **`0x08003000`**. Số `0x08009000` là của bản 256K — link sai chỗ thì board treo im lặng sau `jump_to_application()` |
| **SWD `mode=HOTPLUG` trên board đang chạy** | Treo lõi trong khi IWDG vẫn đếm → có thể reset giữa lúc ghi BSF (#3). Để board tự báo thanh ghi qua console; nếu bắt buộc đọc SWD thì gộp vào **một** lần gọi CLI |
| **`TIM_ClearITPendingBit(TIMx, TIM_IT_CC1)` không xoá `CC1OF`** | Của thư viện SPL, không phải của base. Dùng input capture thì xoá bằng `TIMx->SR = ~(TIM_SR_CC1IF \| TIM_SR_CC1OF \| TIM_SR_UIF)` trước khi bật — cờ sót làm lệch pha cả lần bắt sau |

