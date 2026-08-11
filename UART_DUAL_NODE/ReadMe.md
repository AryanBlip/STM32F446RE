# STM32 ↔ Arduino Nano Dual-Role UART Link

A bare-metal, two-node UART control interface between an **STM32 Nucleo-F446RE** and an **Arduino Nano (ATmega328P)**. The core idea is to build a peer-to-peer system where either board can act as the active transmitter or receiver, with a clean handoff mechanism between them without using standard libraries, HAL, or core abstractions.

Everything here works directly at the register level against the hardware datasheets (`DDRx`/`PORTx`/`UCSR0x` on the ATmega328P and `RCC`/`GPIOx`/`USARTx` on the STM32).

---

## Why Built-in LEDs & How This Scales

To keep the hardware setup clean, simple and easy to debug on a workbench, onboard LEDs were used (`PA5` on the Nucleo, `D13` on the Nano) for all visual feedback. 

The short-click of a button currently just toggles an LED, this setup is fundamentally a bare-metal serial link that can transmit any arbitrary signal or payload. 

* **Morse Code / Pulse Transmission:** The short-click trigger and timing loop can easily be extended to send timed pulses or dot/dash sequences over UART.
* **Remote Execution Triggers:** The simple byte commands used for role handshakes can be swapped for custom packet frames, sensor dumps, or state triggers between heterogeneous microcontrollers.

---

## Behavior & Handoff Logic

At any given point, **exactly one board is the Transmitter (TX)** and the **other is the Receiver (RX)**.

+------------------+                   +------------------+
|   STM32 Nucleo   | <=== USART1 ====> |   Arduino Nano   |
|   (F446RE Node)  |   (PA9 / PA10)    |   (ATmega328P)   |
+------------------+                   +------------------+

### Operational Rules
1. **Boot Default:** The STM32 boots up as the active Transmitter; the Arduino Nano boots up as the Receiver.
2. **Short Click (Transmitter):** Pressing the active transmitter's button sends a command over UART that toggles the receiver's onboard LED. The receiver's button is intentionally inert while in RX mode.
3. **3-Second Hold (Role Handover):** Holding the active transmitter's button for 3 seconds hands over the control of transmitting to the other board. It converts itself into a receiver and instructs the other node to take over as the transmitter.
4. **Role State Indicators:**
   * **Becoming TX:** The board blinks its onboard LED **twice**, then holds it **solid ON** to signal it is in control.
   * **Becoming RX:** The board immediately turns its onboard LED **OFF**.

---

## Hardware Setup & Connections

A basic 3-wire connection between the two development boards is used:

| STM32 Nucleo-F446RE | Arduino Nano | Description |
| :--- | :--- | :--- |
| **PA9 (USART1_TX)** | **RX0 (PD0)** | Serial Data (STM32 $\rightarrow$ Nano) |
| **PA10 (USART1_RX)**| **TX1 (PD1)** | Serial Data (Nano $\rightarrow$ STM32) |
| **GND** | **GND** | **Common Ground Connection** |

> **Grounding Note:** Keep the physical GND jumper between both boards even if they are plugged into the same USB hub. Relying on host-side USB ground paths introduces weird signal drift and intermittent UART corruption. If you run into brownout resets or ST-Link drops, power the setup from an external powered hub.

---

## Clock & Baud Rate Calculations

Both boards communicate at **9600 Baud**. Because we aren't using helper libraries to set up clock dividers automatically, these had to be calculated manually from the raw clock frequencies:

### STM32 Nucleo-F446RE (16 MHz Internal HSI)
Running on the default 16 MHz HSI clock with no PLL or prescalers enabled:
$$\text{USART\_BRR} = \frac{16,000,000}{9600} = 1666.66 \approx 1667 \text{ (0x0683)}$$

The SysTick timer is configured for a 1 ms tick to drive a simple software `millis()` counter used for button-hold timing:
$$\text{SYSTICK\_LOAD} = 16,000 - 1 = 15,999$$

### Arduino Nano (16 MHz External Crystal)
Targeting 9600 baud in asynchronous normal speed mode ($U2X0 = 0$):
$$\text{UBRR0} = \frac{16,000,000}{16 \times 9600} - 1 = 103 \text{ (0x067)}$$

---

## Code & Build Notes

* **STM32 Side:** Written in standard C against CMSIS register definitions. Can be compiled directly in STM32CubeIDE or via an `arm-none-eabi-gcc` toolchain without HAL middleware.
* **Arduino Side:** Written as a `.ino` sketch for quick flashing through the IDE, but bypassing standard core functions. Pins and serial registers are manipulated directly (`UCSR0A-C`, `UBRR0`, `UDR0`, `PORTB`, `DDRB`, `PIND`). 
* **Important:** Do **not** add `Serial.begin()` anywhere in the Nano code—it will overwrite the manual configuration set in `uartInit()`. The sketch uses native `millis()` / `delay()` calls for timing, which is acceptable since Timer0 is already running under the hood.

---

## Known Trade-offs

* **Simple Debouncing:** Button detection relies on straightforward time checks rather than multi-sample filtering. Exceptionally noisy mechanical switches might occasionally trigger a false positive click.
* **Blocking Announcement Delay:** The 3-second hold check and the "blink-twice" handover sequence use blocking delay loops. No button presses or UART messages are processed during those short execution windows.
