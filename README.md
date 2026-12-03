# 화물용 엘리베이터 (STM32 Cargo Elevator)

호출한 층까지 칸을 움직이는 3층 화물용 엘리베이터 펌웨어를 STM32F411RE로 구현한 2인 팀 프로젝트입니다. 버튼 3개 또는 PC의 UART 명령으로 1~3층을 호출하면, 스텝모터가 줄을 감거나 풀어 칸을 올리고 내립니다. 층마다 달린 포토센서(EE-SV3) 슬릿을 칸의 감지 막대가 가리면 해당 층으로 판단해 멈춥니다. 전원이 켜지거나 시스템이 중단된 뒤에는 센서에 감지될 때까지 내려가며 현재 층을 다시 찾습니다(HOMING). FND에 현재 층, LED에 도착 층, LCD에 날짜·시간(DS3231)과 온습도(DHT11)를 표시합니다.

- **담당 (이도성):** Elevator Driver 설계(층 감지·이동 FSM, 스텝모터·포토센서 드라이버), 보드 구성
- **팀원 (손승원):** UART 통신 설계, Application 설계, 소프트웨어 디버깅

> 📑 발표 자료: [Cargo_Elevator.pdf](docs/presentation/Cargo_Elevator.pdf) · 시연 영상: [demo.mp4](docs/presentation/demo.mp4) · [demo_uart.mp4](docs/presentation/demo_uart.mp4)

[![시연 장면](docs/images/demo_scenes.jpg)](docs/presentation/demo.mp4)

[![개요](docs/images/overview.png)](docs/images/overview.png)

## System Overview

[![HW 구조도](docs/images/hw_architecture.png)](docs/images/hw_architecture.png)

### System Flow

1. **층 호출** → 버튼(PC0·PC1·PC3) 또는 UART 패킷(`CMD_GOTO_FLOOR`)이 버튼 이벤트 큐에 등록
2. **ap_main** → 큐에서 이벤트를 꺼내 `Elevator_requestFloor()` 호출, 층별 효과음 출력
3. **Elevator (TIM9 1 ms ISR)** → 목표 층 > 현재 층이면 상승, 작으면 하강 상태로 전환, 2 ms마다 스텝모터 1 step 구동
4. **PhotoSensor** → 매 ISR에서 3개 센서를 읽어 감지된 층을 현재 층으로 갱신
5. **도착** → 목표 층 감지 시 모터 정지(코일 전류 차단), 도착음, LED ON
6. **표시** → FND(TIM2 1 ms 스캔)에 현재 층, LCD에 1초마다 날짜·시간·온습도

## 주요 기능

| 구성 | 동작 | 표시 |
| --- | --- | --- |
| 층 선택 버튼 ×3 | 1·2·3층 호출, 누르면 효과음 | - |
| UART (PC GUI) | 층 가기 명령, 현재 층 조회 | 송·수신 바이트 로그 |
| 스텝모터 28BYJ-48 | 줄을 감거나 풀어 칸 상승·하강 | - |
| 포토센서 EE-SV3 ×3 | 감지 막대가 슬릿을 가리면 해당 층 감지 | - |
| FND | - | 현재 층 숫자 |
| LED ×3 | - | 도착 층만 ON, 이동 중 OFF |
| LCD 16×2 | - | 날짜·시간(DS3231), 온습도(DHT11), 요일 |
| 부저 | 버튼 효과음, 도착음 (TIM1 PWM) | - |

[![기능 설명](docs/images/function.png)](docs/images/function.png)

## 상태 머신

[![엘리베이터 FSM](docs/images/fsm.png)](docs/images/fsm.png)

| 상태 | 동작 | 전이 조건 |
| --- | --- | --- |
| HOMING | 센서에 감지될 때까지 하강 | 어느 층이든 감지 → IDLE |
| IDLE | 정지, 호출 대기 | 목표 층 > 현재 층 → MOVING_UP / 목표 층 < 현재 층 → MOVING_DOWN |
| MOVING_UP | 모터 시계 방향 회전 | 목표 층 감지 → IDLE |
| MOVING_DOWN | 모터 반시계 방향 회전 | 목표 층 감지 → IDLE |

- 호출은 IDLE일 때만 접수하고, 같은 층 호출은 무시합니다.
- 센서 3개가 모두 미감지면(층 사이) 계속 하강해 위치를 찾습니다.

## 구현 상세

### ① Elevator Driver (담당)

스텝모터·포토센서 드라이버 위에 엘리베이터 상태(`curFloor`, `targetFloor`, `state`)를 하나의 구조체로 관리합니다. 모든 판단은 TIM9 1 ms ISR에서 처리하고, 외부에는 `Elevator_requestFloor()`(요청)와 `Elevator_getData()`(상태 주소 반환)만 공개해 Application과 역할을 나눴습니다.

```c
void Elevator_requestFloor(uint8_t floor)
{
    if (elevator.state != ELEV_IDLE) return;                  // 이동 중 호출 무시
    if (floor < 1 || floor > ELEVATOR_FLOOR_COUNT || floor == elevator.curFloor) return;

    elevator.targetFloor = floor;
    elevator.state = (floor > elevator.curFloor) ? ELEV_MOVING_UP : ELEV_MOVING_DOWN;
}
```

[![Elevator 구현](docs/images/impl_elevator.png)](docs/images/impl_elevator.png)

### ② 층 감지와 HOMING

층마다 포토센서를 두고, ISR마다 세 센서를 갱신해 감지된 층 번호(1~3)를 돌려줍니다. 층 사이에서는 `UNKNOWN(0)`이 되므로, 이동 중에는 감지된 값이 있을 때만 현재 층을 갱신합니다. 전원 ON 직후에는 HOMING 상태로 시작해 가장 먼저 감지되는 층까지 내려가 위치를 맞춥니다.

### ③ 스텝모터 속도 제어

TIM9은 1 ms마다 호출되지만 `ELEVATOR_STEP_INTERVAL_MS = 2`로 2 tick에 1 step만 출력해 칸이 줄을 감는 토크를 확보했습니다. 정지 시에는 `StepMotor_release()`로 코일 출력을 모두 끕니다.

### ④ FND 현재 층 표시

`Elevator_getData()`로 받은 상태 주소에서 현재 층을 읽어, 0(층 사이)이 아닐 때만 FND 값을 갱신합니다. 그래서 층 사이를 지날 때도 마지막 층 번호가 유지됩니다. FND 출력은 TIM2 1 ms 인터럽트에서 `fnd_show_number()`로 스캔합니다.

[![FND 구현](docs/images/impl_fnd.png)](docs/images/impl_fnd.png)

### ⑤ UART 패킷 프로토콜

PC와 바이너리 패킷으로 통신합니다. 수신은 1바이트 인터럽트마다 상태 머신(`WAIT_START → WAIT_LEN → WAIT_DATA → WAIT_CHK`)으로 조립하고, 체크섬이 맞으면 함수 포인터로 등록한 `packet_do_func()`를 실행합니다.

```
[SOF 0xAA] [LEN] [CMD] [PAYLOAD ...] [CHK]
LEN = 1 + payload 길이,  CHK = LEN + CMD + PAYLOAD 합 (하위 8비트)
```

| 명령 | 방향 | CMD | 내용 |
| --- | --- | --- | --- |
| CMD_GOTO_FLOOR | PC → STM32 | 0x10 | payload 0/1/2 → 1/2/3층 호출 (버튼 이벤트 큐에 등록) |
| CMD_GET_FLOOR | PC → STM32 | 0x11 | 현재 층 조회 |
| 응답 | STM32 → PC | CMD + 0x80 (0x90, 0x91) | RSP_OK 0x00 / RSP_ERR 0x01, 또는 현재 층 |

[![UART 프로토콜](docs/images/uart_protocol.png)](docs/images/uart_protocol.png)

[![UART GUI](docs/images/uart_gui.png)](docs/images/uart_gui.png)

### ⑥ Sequence Diagram

[![버튼 호출 시퀀스](docs/images/seq_button.png)](docs/images/seq_button.png)

[![UART 시퀀스](docs/images/seq_uart.png)](docs/images/seq_uart.png)

## 트러블슈팅

### ① 3층에서 1층을 호출하면 2층에서 멈춤

[![트러블슈팅 영상](docs/images/trouble_scenes.jpg)](docs/presentation/troubleshooting.mp4)

- **현상:** 3층에서 1층 버튼을 누르면 칸이 1층까지 내려가지 않고 2층 센서에서 멈춤
- **원인:** 큐에서 `btn1stFloor` 이벤트를 꺼냈을 때 `Elevator_requestFloor()`에 1이 아닌 2를 넘기고 있었음
- **해결:** 이벤트별 인자를 층 번호와 일치하도록 수정

| | Before | After |
| --- | --- | --- |
| `btn1stFloor` 처리 | `Elevator_requestFloor(2);` | `Elevator_requestFloor(1);` |
| 3층 → 1층 호출 | 2층에서 정지 | 1층까지 하강 |

[![트러블슈팅 코드](docs/images/trouble_code.png)](docs/images/trouble_code.png)

## 하드웨어

### BOM

| 부품 | 모델/사양 | 수량 | 용도/인터페이스 |
| --- | --- | --- | --- |
| MCU 보드 | NUCLEO-F411RE (100 MHz) | 1 | 메인 제어 |
| 스텝모터 | 28BYJ-48 + ULN2003 | 1 | 줄 감기·풀기로 칸 이동 / GPIO 4핀 |
| 포토센서 | EE-SV3 (슬릿형) | 3 | 층 감지 / GPIO 입력 |
| LCD | 16×2 Character LCD (I2C) | 1 | 날짜·시간·온습도 / I2C1 |
| RTC | DS3231 | 1 | 날짜·시간 / I2C1 |
| 온습도 센서 | DHT11 | 1 | 온습도 / 1-Wire (GPIO) |
| FND | 4-digit 7-Segment | 1 | 현재 층 / GPIO |
| 버튼 | Tact Switch | 3 | 층 호출 / GPIO 입력 |
| LED | - | 3 | 도착 층 표시 / GPIO 출력 |
| 부저 | Passive Buzzer | 1 | 효과음 / TIM1 PWM |

### Pin Map

| 기능 | 핀 | 설정 |
| --- | --- | --- |
| 층 호출 버튼 1F / 2F / 3F | PC0 / PC1 / PC3 | GPIO Input |
| 포토센서 1F / 2F / 3F | PB1 / PB2 / PB12 | GPIO Input |
| 스텝모터 IN1~IN4 | PC10, PC11, PC12, PD2 | GPIO Output |
| LED 1F / 2F / 3F | PB15 / PB14 / PB13 | GPIO Output |
| DHT11 | PC8 | GPIO (1-Wire) |
| 부저 | PA11 | TIM1 CH4 PWM |
| LCD · DS3231 | PB8 (SCL), PB9 (SDA) | I2C1 |
| PC 통신 | PA2 (TX), PA3 (RX) | USART2 |

[![보드 핀 배치](docs/images/pinmap.png)](docs/images/pinmap.png)

### Timer & Interrupt

| 타이머 / 인터럽트 | 설정 | 역할 |
| --- | --- | --- |
| TIM9 | 1 ms | `Elevator_ISR()` — 센서 갱신, 상태 판단, 2 ms마다 1 step |
| TIM2 | 1 ms | `fnd_show_number()` — FND 스캔 |
| TIM1 CH4 | PWM | 부저 음 높이(ARR)·음량(CCR) 설정 |
| USART2 RX | 1바이트 수신 인터럽트 | `rx_parse_byte()` — 패킷 조립 |

## 소프트웨어 구조

[![SW 구조도](docs/images/sw_architecture.png)](docs/images/sw_architecture.png)

```
STM32_Cargo_Elevator/
├── Core/Src/
│   ├── main.c
│   ├── ap/
│   │   ├── ap_main.c              # super loop, 버튼 이벤트 큐, UART 명령 처리
│   │   └── service/
│   │       ├── sound/             # 효과음
│   │       └── watch/             # DS3231 시간 읽기
│   ├── common/
│   │   ├── queue/                 # 이벤트 원형 큐
│   │   └── delay/
│   └── driver/
│       ├── Elevator/              # 엘리베이터 FSM (담당)
│       ├── PhotoSensor/  stepmotor/
│       ├── uart_protocol/         # 패킷 송수신
│       └── lcd/  fnd/  led/  button/  buzzer/  ds3231/  DHT11/  HCSR04/
└── docs/
    ├── images/
    └── presentation/              # 발표 PDF, 시연·트러블슈팅 영상
```

`Core/Src` 소스만 정리되어 있어 CubeIDE 프로젝트 파일(`.ioc`, `Core/Inc`, `Drivers/`)은 포함되어 있지 않습니다.

## 결론 및 고찰

- 배운 점
  - 포인터로 상태 구조체 주소를 넘겨 코드 재사용성과 가독성을 높이고, 모듈 간 역할을 나눌 수 있었음 (이도성)
  - 모듈화된 드라이버를 조립하는 것보다 실제 기구(모터 방향, 축 반지름, 센서 위치, 전선 길이)를 구현하는 것이 더 어려웠음 (손승원)
- 개선 계획
  - 포인터를 더 응용해 스택·동적 Queue 구조로 다양한 상황에서도 안정적으로 동작하도록 개선
  - 기구 설계(모터·축·센서 배치)를 먼저 정하고 펌웨어를 진행

## 빌드 및 실행

1. STM32CubeIDE에서 NUCLEO-F411RE 프로젝트를 만들고 위 Pin Map과 타이머(TIM1 PWM, TIM2·TIM9 1 ms, I2C1, USART2)를 설정합니다.
2. `Core/Src` 폴더를 프로젝트에 덮어쓰고 빌드합니다.
3. 전원을 켜면 HOMING으로 현재 층을 찾은 뒤 IDLE에서 호출을 기다립니다.
4. UART 제어 시 USART2(115200 bps, 8N1)로 PC GUI를 연결해 패킷을 보냅니다.

## 개발 환경

NUCLEO-F411RE · STM32CubeMX / STM32CubeIDE · C (HAL)
