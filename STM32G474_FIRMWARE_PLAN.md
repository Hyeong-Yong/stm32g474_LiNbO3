# STM32G474 초기 펌웨어 구성 계획

## 1. 문서 목적

현재 STM32G474 프로젝트에 설정된 USB CDC, USART1, SPI1, ADC1을 기반으로 애플리케이션 계층을 구성하고 DAC8562 및 galvano UART 코드를 이식하기 위한 작업 계획이다.

이 문서는 최초 계획과 2026-08-24 구현 결과를 함께 기록한다. 아래의 확정 사양은 소스, IOC, CMake 및 VS Code 설정에 반영되었다.

## 2. 참조 기준

### 기능 코드 참조

- `example/stm32f411_galvanoScanner`
  - `galvano_uart.c/.h`
  - `uart.c/.h`
  - `spi.c/.h`
  - `dac8562.c/.h`
  - DAC8562 SYNC GPIO 처리
- MCU 종속 코드, STM32CubeIDE 프로젝트 파일, F4 HAL 드라이버는 복사하지 않는다.

### 폴더 및 빌드 환경 참조

- `example/stm32h750_OCT-OVT`
  - `App/ap`, `App/common`, `App/hw` 계층
  - 기능 활성화 매크로를 모으는 `hw_def.h`
  - `hwInit()` 후 `apInit()`/`apMain()`으로 이어지는 초기화 구조
  - 최상위 `CMakeLists.txt`의 App 소스 및 include 경로 등록 방식
  - `.vscode`의 CMake, IntelliSense, 빌드/플래시, Cortex-Debug 구성 방식
- H750 전용 주변장치, 메모리 섹션, 캐시/DMA 처리, MCU 플래그는 가져오지 않는다.

## 3. 현재 G474 프로젝트 조사 결과

### MCU 및 빌드

- MCU: STM32G474CEU6, UFQFPN48
- 시스템 클럭: 170 MHz
- 빌드: CMake + Ninja + GNU Arm toolchain
- 현재 Debug 빌드 산출물(`build/Debug/stm32g474.elf`)이 존재한다.
- `LN` 폴더는 현재 비어 있다.
- 최상위 `CMakeLists.txt`에는 CubeMX 생성 소스만 연결되어 있고 사용자 App 소스는 아직 없다.

### 현재 핀 및 주변장치

| 기능 | 현재 설정 | 핀 | 검토/변경 예정 |
|---|---|---|---|
| ADC1 | IN1, 12-bit, software trigger, single conversion | PA0 | G474 캘리브레이션 및 읽기 API 추가 |
| SPI1 SCK | Master, 8-bit | PA5 | DAC8562 타이밍에 맞춰 SPI mode 재검토 |
| SPI1 MOSI | TX only 용도 | PA7 | 유지 |
| SPI1 MISO | 미사용 | 없음 | DAC8562는 입력이 없어 불필요 |
| DAC8562 SYNC | GPIO output | **PA1** | active-low, 초기 idle high |
| USART1 TX | 115200, 8-N-1 | PC4 | UART 추상화 계층에 연결 |
| USART1 RX | 115200, 8-N-1 | PA10 | UART 추상화 계층에 연결 |
| USB FS DM | CDC Device | PA11 | CDC 계층에 연결 |
| USB FS DP | CDC Device | PA12 | CDC 계층에 연결 |

> DAC8562 SYNC는 사용자 확인에 따라 PA1로 확정했다.

### 발견된 설정 차이

- 최초 G474 SPI1은 CPOL=Low, CPHA=1Edge(SPI mode 0), 42.5 Mbit/s로 생성되어 있었다.
- F411의 DAC8562용 SPI는 CPOL=Low, CPHA=2Edge(SPI mode 1), prescaler 4를 사용한다.
- 사용자 확인에 따라 SPI mode 1(CPOL Low, CPHA 2Edge)로 변경했다.
- 현재 CubeMX의 SPI 방향 값은 `2LINES`이나 실제 핀은 SCK/MOSI만 생성되어 있다. 구현 시 TX-only simplex 설정과 HAL 동작을 함께 검증한다.
- F411 예제에는 MCU 내장 ADC 드라이버/설정이 없다. ADC 기능 코드는 현재 G474 CubeMX 설정을 기반으로 작성하고, H750의 `App/hw/src/adc.c`에서는 계층 구조와 API 형태만 참고한다.

## 4. 목표 폴더 구조

H750 예제의 구조를 따르되 이번 초기 범위에 필요한 파일만 만든다.

```text
App/
├─ ap/
│  ├─ ap.c
│  └─ ap.h
├─ common/
│  ├─ def.h
│  ├─ include/
│  │  ├─ cli.h
│  │  ├─ crc.h
│  │  └─ qbuffer.h
│  └─ src/
│     ├─ cli.c
│     ├─ crc.c
│     └─ qbuffer.c
└─ hw/
   ├─ hw.c
   ├─ hw.h
   ├─ hw_def.h
   ├─ include/
   │  ├─ adc.h
   │  ├─ button.h
   │  ├─ cdc.h
   │  ├─ flash.h
   │  ├─ gpio.h
   │  ├─ led.h
   │  ├─ spi.h
   │  ├─ uart.h
   │  └─ galvano/
   │     ├─ dac8562.h
   │     └─ galvano_uart.h
   └─ src/
      ├─ adc.c
      ├─ button.c
      ├─ cdc.c
      ├─ flash.c
      ├─ gpio.c
      ├─ led.c
      ├─ spi.c
      ├─ uart.c
      └─ galvano/
         ├─ dac8562.c
         └─ galvano_uart.c
```

초기 단계에 CLI, CRC, LED, button, internal flash를 포함했다. timer 및 전체 galvano 프로토콜/스캔 상태 머신은 후속 범위로 남긴다.

## 5. 구현 단계

### 단계 1: 기준 상태 보존 및 CubeMX 설정 정리

1. 변경 전 Debug 빌드를 다시 수행하여 기준 빌드 성공 여부를 기록한다.
2. `stm32g474.ioc`에서 DAC8562 SYNC GPIO를 추가한다.
   - 확정 핀: PA1
   - 이름: `DAC8562_SPI_SYNC`
   - 모드: GPIO Output Push-Pull
   - Pull: No pull
   - 초기 출력: High(SYNC 비활성)
3. SPI1을 DAC8562 기준으로 재검토한다.
   - Master, MSB first, 8-bit
   - SCK=PA5, MOSI=PA7, software NSS
   - 확정 설정: CPOL Low, CPHA 2Edge(mode 1)
   - 속도는 우선 기존 prescaler 4를 사용하되 DAC8562 허용 SCLK와 실측 여유를 확인한다.
4. ADC1은 PA0/ADC1_IN1의 현재 설정을 유지하고 G4 캘리브레이션 절차를 추가할 수 있도록 준비한다.
5. USART1 및 USB CDC 핀/클럭 설정이 재생성 후에도 유지되는지 확인한다.
6. CubeMX 재생성 후 사용자 코드가 생성 영역 밖의 `App`에 남는 구조를 유지한다.

### 단계 2: App 계층 생성

1. 위 목표 구조대로 `App` 폴더를 생성한다.
2. `def.h`에 공통 타입, 채널 상수, 기본 매크로만 둔다.
3. `hw_def.h`에 이번 범위의 기능 플래그와 채널 수를 정의한다.
   - `_USE_HW_ADC`
   - `_USE_HW_USB`, `_USE_HW_CDC`
   - `_USE_HW_UART`
   - `_USE_HW_SPI`
   - `_USE_HW_GPIO`
   - `_USE_HW_DAC8562`
4. `hwInit()`에서 하위 드라이버 초기화 순서를 한곳에서 관리한다.
   - GPIO → UART → SPI → ADC → CDC/USB
5. `main.c`의 CubeMX 초기화가 끝난 뒤 `hwInit()`과 `apInit()`을 호출하고, 무한 루프는 `apMain()`이 담당하도록 연결한다.
6. CubeMX 재생성에 안전하도록 `main.c` 수정은 USER CODE 블록 내부에 한정한다.

### 단계 3: UART 및 USB CDC 계층

1. F411/H750의 채널 기반 UART API를 G474 HAL에 맞춰 이식한다.
2. 물리 USART1과 가상 USB CDC를 각각 논리 UART 채널로 제공한다.
3. USART1은 초기 115200 baud 폴링 송수신, USB CDC RX는 링 버퍼 방식으로 구현했다.
4. `galvano_uart`는 하위 UART API만 사용하도록 해 MCU 및 전송 매체 의존성을 분리한다.
5. galvano UART 및 기본 CLI 물리 포트는 USART1, 초기 baud rate는 115200으로 확정했다.

### 단계 4: SPI 및 DAC8562

1. F411 SPI API의 필요한 부분만 G474용으로 이식한다.
   - `spiInit`, `spiBegin`, `spiTransfer8`, `spiTransfer16`, `spiTransfer`
   - 이번 범위에서 사용하지 않는 SPI DMA 코드는 제외하거나 비활성화한다.
2. CubeMX가 생성한 `hspi1`을 App SPI 채널에 연결하고 HAL 핸들을 중복 정의하지 않는다.
3. DAC8562 전송은 항상 24-bit 프레임(cmd 8-bit + data 16-bit)을 한 SYNC low 구간에서 보낸다.
4. SYNC 제어 순서는 다음으로 통일한다.
   - 부팅/대기: High
   - 프레임 시작: Low
   - 3 byte 전송
   - 프레임 종료: High
5. F411의 레지스터 초기화 순서를 유지한다.
   - reset
   - channel A/B power-up
   - internal reference enable
   - gain 설정
   - LDAC 동작 설정
   - A/B 출력 0 V 설정
6. F411 코드의 byte 순서와 논리 GPIO 값이 읽기 어렵게 구현된 부분은 명시적인 MSB/LSB 전송 및 active-low 상수로 정리한다.
7. 전압 변환은 기존 ±10 V 아날로그 회로(저항비 4.166667, 2.5 V reference)가 G474 보드에도 동일하다는 전제에서 이식하며, 다른 회로이면 보정 상수를 분리한다.
8. 범위 초과 입력은 mid-scale(0 V)로 복귀시키는 기존 정책을 유지하되 API는 성공/실패를 반환하도록 정리한다.

### 단계 5: ADC 계층

1. CubeMX 생성 `hadc1`을 App ADC 모듈에서 `extern`으로 사용한다.
2. 부팅 시 G4용 single-ended ADC calibration을 수행한다.
3. 초기 API는 다음 최소 기능으로 구성한다.
   - `adcInit()`
   - `adcReadRaw(channel)`
   - `adcReadVoltage(channel)`
4. software-trigger continuous conversion과 circular DMA를 사용한다.
5. raw-to-voltage 계산은 12-bit full scale와 실제 VDDA를 기준으로 한다. 정밀도가 필요하면 VREFINT 보정을 후속 단계로 추가한다.
6. 초기 시험용 DMA 버퍼는 12-bit 샘플 100개로 구성했다. H750의 16-bit/다중 ADC/non-cache 버퍼 코드는 G474에 복사하지 않았다.

### 단계 6: CMake 구성

1. H750 예제와 같은 방식으로 최상위 `CMakeLists.txt`에 App 소스를 등록한다.
2. 소스 범위는 명시적인 `file(GLOB ... CONFIGURE_DEPENDS)` 패턴으로 다음을 포함한다.
   - `App/ap/*.c`
   - `App/common/src/*.c`
   - `App/hw/*.c`
   - `App/hw/src/*.c`
   - `App/hw/src/galvano/*.c`
3. include 경로를 등록한다.
   - `App/ap`
   - `App/common`
   - `App/common/include`
   - `App/hw`
   - `App/hw/include`
   - `App/hw/include/galvano`
4. 기존 `stm32cubemx` 라이브러리와 G474용 CPU/FPU/linker 설정은 현재 생성 구성을 유지한다.
5. H750 CMake의 Cortex-M7/FPv5 옵션 및 H750 전용 linker 옵션은 복사하지 않는다.

### 단계 7: VS Code 환경 정렬

1. H750 예제를 기준으로 다음 파일을 G474용으로 구성한다.
   - `.vscode/c_cpp_properties.json`
   - `.vscode/extensions.json`
   - `.vscode/tasks.json`
   - `.vscode/launch.json`
   - `.vscode/settings.json`
2. IntelliSense는 `build/Debug/compile_commands.json`과 G4 HAL/CMSIS/App include 경로를 사용한다.
3. 디버그 대상은 `STM32G474CEUx`, SVD는 STM32G474용으로 설정한다.
4. Build, Clean Rebuild, SWD Flash, Build+Flash 작업을 제공한다.
5. H750 예제의 절대 CubeCLT 경로는 그대로 복사하지 않고 현재 프로젝트에서 사용하는 Cube 번들 설정 또는 환경변수를 우선 사용한다.
6. 기존 STM32 VS Code 확장 기반 launch 설정과 Cortex-Debug 설정 중 실제 설치 환경에서 동작하는 하나를 주 디버그 경로로 확정한다.

## 6. 검증 계획

### 정적/빌드 검증

- CMake Debug configure 및 clean build 성공
- warning 및 중복 HAL 핸들/콜백 정의 확인
- `compile_commands.json` 생성 및 App 파일 IntelliSense 확인
- Flash/RAM 사용량과 map 파일 확인
- CubeMX 재생성 후 App 코드와 빌드 설정이 보존되는지 확인

### 보드 검증

1. USB CDC가 PC에서 열거되고 양방향 송수신되는지 확인한다.
2. USART1에서 설정 baud rate의 TX/RX 루프백을 확인한다.
3. 오실로스코프/로직 애널라이저로 SPI1을 확인한다.
   - SYNC idle high 및 frame 동안 low
   - 정확히 24개 SCLK
   - MSB first
   - CPOL/CPHA
   - SCLK 주파수
4. DAC8562 초기화 후 A/B가 0 V인지 확인하고, 알려진 코드/전압 점을 단계적으로 측정한다.
5. ±10 V 출력 시험은 외부 아날로그 회로와 부하 조건을 확인한 뒤 진행한다.
6. PA0에 0 V, 중간 전압, 기준 전압을 입력해 ADC raw 값과 환산 전압을 비교한다.
7. USB/UART 통신 중 DAC 전송과 ADC 읽기를 반복하여 상호 간섭이나 blocking timeout을 확인한다.

## 7. 완료 조건

- H750 예제 형식의 `App` 계층이 G474 프로젝트에 구성되어 있다.
- USB CDC, USART1, SPI1, ADC1이 App API를 통해 초기화 및 기본 동작한다.
- DAC8562 SYNC GPIO가 설정되고 24-bit 명령 프레임과 A/B 출력 제어가 동작한다.
- galvano UART 드라이버가 USART/CDC 하위 API와 분리되어 빌드된다.
- CMake configure/build 및 VS Code build/debug/flash 흐름이 G474에 맞게 동작한다.
- 보드 검증 결과와 확정된 핀/SPI mode/baud rate가 코드 주석 또는 별도 기록에 반영되어 있다.

## 8. 구현 결과 및 남은 보드 확인

- DAC8562 SYNC PA1, SPI mode 1, USART1 115200, ADC circular DMA 100 samples, USB CDC 논리 UART 채널, Cortex-M4F hard-float, LED PC6, button PC13을 반영했다.
- CLI는 USART1과 USB CDC 두 논리 포트를 모두 감시하며 입력이 들어온 포트로 응답한다.
- Debug clean build와 ST-Link 다운로드에 성공했고, 실행 중 HAL tick과 ADC DMA 완료 횟수가 증가하는 것을 SWD로 확인했다.
- USB는 HSI48 ready와 D+ pull-up enable까지 확인했지만, Windows에서 한 차례 `장치 설명자 요청 실패`가 발생한 뒤 포트가 비활성화되어 최종 CDC 열거는 확인하지 못했다. USB 케이블 재연결 후 `usb status` 진단 명령과 Device Manager를 다시 확인해야 한다.
- ADC VDDA/VREFINT 정밀 보정 및 DAC8562 후단 회로 저항비 실측 보정은 후속 보드 캘리브레이션 항목이다.
