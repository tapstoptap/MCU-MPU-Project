# Host verification

A PC-side test that runs the real application modules against fake HAL functions.
It needs no board. `host_test.c` replaces the GPIO, I2C and tick functions with stubs
(`mock_inc/main.h`, `mock_inc/i2c.h`), then drives the scheduler tick by tick.

Run (needs gcc; from the repository root):

```
./tests/host/run.sh
```

Expected last line: `ALL HOST VERIFICATION TESTS PASSED! (ticks=..., i2c_recover=...)`.
Any failed check stops the program with an assertion message.

## What it checks

- Exact light pin codes: `00` off, `01` amber, `10` green, `11` red.
- Never two greens: asserted on every simulated GPIO write (pin level) and after every tick.
- All three durations stay valid (1 to 99 s, R = G + A) after every tick.
- AUTO order and timing: all-red 2 s, then R1_G2, R1_A2, G1_R2, A1_R2.
- AUTO to MANUAL during amber (amber finishes, then the phase holds).
- MANUAL 60 s inactivity returns to AUTO through amber.
- TUNING: invalid save shows the error, a held button does not jump after the error, a valid save is applied.
- DHT20: reading and conversion (28.5 C, 65.2 %), stuck-busy timeout and re-init.
- LCD and DHT20 unplug: bus recovery is called, the LCD re-initialises.
- Fuzz: 100,000 ticks (10 ms each, 16 min 40 s of simulated time) of random button presses, fixed seed 42.

This test does not replace the checks on the real board; it only covers logic that does not depend on the hardware.
