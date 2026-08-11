STM32 ↔ Arduino Nano UART Mode Toggle

A two-node UART link between an STM32 Nucleo-F446RE and an Arduino Nano where each board can act as either a transmitter or a receiver, and the two are always kept in complementary modes. 
Holding the active transmitter's button for 3 seconds switches the transmitter role to the other board; a short click on the transmitting node toggles the other board's onboard LED.

All register-level code (GPIO, UART, SysTick) is written manually against the datasheets. 
No builtin methods such as HAL, Arduino Serial library or digitalWrite()/digitalRead() are used.

How it works
Exactly one board is the transmitter at any time; the other is the receiver. Only the transmitter's button transmits a signal, the receiver's button is inert until it becomes the transmitter.
Short click on the transmitter sends a command over UART that toggles the other board's onboard LED.
Holding the transmitter's button for 3 seconds, the transmitter converts itself to receiver and hands over the control of transmitting to the other board.
On becoming the new transmitter, a board's LED blinks twice, then stays solid on for as long as it remains the transmitter. A board that becomes receiver simply turns its LED off.
At power-up, by default the STM32 boots as transmitter and the Nano boots as receiver.

STM32 (TX) --- short click ---> toggles Nano's LED
STM32 (TX) --- 3s hold     ---> STM32 becomes RX, Nano becomes TX (LED blinks x2, then solid)
Nano (TX)   --- short click ---> toggles STM32's LED
Nano (TX)   --- 3s hold     ---> Nano becomes RX, STM32 becomes TX (LED blinks x2, then solid)


NOTE:
Common ground between both boards is required — the UART link will be unreliable or non-functional without it.
Both boards can be powered from a single USB hub connected to one laptop port. Keep the explicit GND jumper wire between the boards regardless — it's doing real work for UART signal integrity and isn't replaced by a shared USB ground path. If you see brownout resets or unreliable ST-Link enumeration, switch to a powered hub.
USART1_BRR = 1667 assumes the default 16 MHz HSI clock with no PLL/prescaler reconfiguration. If you add clock setup elsewhere, recompute this value.
SysTick is configured for a 1 ms tick (SYSTICK_LOAD = 16000 - 1 at 16 MHz) and drives a software millis() used for button-hold timing and the blink delay.
The 3-second hold and short-click blink use a blocking delayMs() — acceptable here since nothing else needs to run during the brief announcement sequence.
Nano build notes
Compiled through the Arduino IDE as a .ino, but GPIO and UART0 are driven directly via DDRx/PORTx/PINx and UCSR0x/UDR0x registers rather than Serial/digitalWrite()/digitalRead().
UBRR0 = 103 gives 9600 baud at the Nano's 16 MHz clock (F_CPU/16/baud - 1), independent of the STM32's BRR value — the two boards only need to agree on the resulting baud rate, not the divisor.
Button-hold and blink timing use the Arduino core's millis()/delay(), since Timer0 is already running for the core regardless — no need to hand-roll a timer ISR for this.
Serial.begin() must never be called elsewhere in this sketch — it would silently reconfigure UCSR0/UBRR0 set up by uartInit().

Known limitations
Button-hold and short-click detection use simple time-based debouncing, not multi-sample filtering — mechanically noisy buttons may occasionally register a spurious click.
The blink-then-solid announcement and the 3-second hold detection both block their board's main loop; no other UART or button handling occurs during those windows.
