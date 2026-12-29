# Examples

C code for the interfaces documented in this repository. It is a starting point for replacement software, not a complete program.

| File | Contents | Dependencies |
|---|---|---|
| `mcu.c`, `mcu.h` | Builds and reads [MCU](../docs/mcu-protocol.md) frames | None |
| `bcsp.c`, `bcsp.h` | BCSP transport of the [Bluetooth](../docs/bluetooth-protocol.md) module: framing, CRC, link establishment and retransmission | None |
| `i2c.c`, `i2c.h` | Transfers on the [I2C](../docs/hardware.md#i2c) buses | Windows CE |
| `gpio.c`, `gpio.h` | Processor [GPIO](../docs/hardware.md#gpio) | Windows CE |
| `mcu_listener.c` | `listener.exe`: shows and records the packets sent by the MCU | Windows CE |

`mcu.c` and `bcsp.c` do not access the ports or the clock, so they can be tested on a PC and used with recordings.

## Test status

| Code | On the PC | Head unit |
|---|---|---|
| `mcu.c`, `bcsp.c` | Passed, with frames recorded on the head unit | Used. Only names and comments changed since then |
| `i2c.c`, `gpio.c` | Passed, in the simulator | A previous version was used. The interface changed since then |
| `mcu_listener.c` | Passed, in the simulator | Not tested |

## Build and test

The compiler is described in [tools](../tools/README.md#requirements).

```
make -C examples
make -C examples test
python examples/tests/simulate.py
```

## MCU listener

1. Copy the contents of `build/examples`, except `ports.dll`, to the root of the card.
2. Insert the card and start the head unit, with the vehicle parked. The script closes `Manager.exe` and starts the listener.
3. Press the steering wheel buttons, engage the reverse gear or turn on the lights. Each packet is shown on the screen and recorded in `Listener\mcu.txt`, with the time in seconds, the command and the payload.
4. Turn off the ignition, remove the card and restart. The head unit then starts normally.

The firmware version of the MCU is not shown, since it is only sent in reply to a request.

## Risks

> [!WARNING]
> `i2c.c` and `gpio.c` write directly to the hardware. Incorrect values can leave the head unit without image or sound until the next restart, and their long-term effects are unknown.

- Use only the registers and pins documented for the same model, and read a register before writing to it.
- While `Manager.exe` is closed, there is no reverse camera, volume control or Bluetooth.
- `mcu.c` can build any command. Before sending one, see [Verifying a finding](../docs/analyzing-manager.md#verifying-a-finding). The listener never writes to the serial port.
