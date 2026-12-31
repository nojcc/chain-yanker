# Handwritten assembly

Five functions of the game were handwritten assembly in the original, so the decompilation can never have matching C for them. The port has a translation of each, in `chain-yanker/game/handwritten.c`. Each translation follows the original one instruction at a time: the same order, the same float behaviour, and the same results in odd cases. `chain-yanker/handwritten.txt` lists the five, and `scripts/waiting.py` reads that list.

| Function | Address | What it does |
|---|---|---|
| `Adjust_theta` | `0x1F7D48` | Brings an angle into a half turn either way |
| `Adjust_theta_vec` | `0x1F7DA0` | The same for three angles |
| `capVu0Sin` | `0x1F7EF0` | The sine of an angle |
| `capVu0Cos` | `0x1F7FB8` | Its cosine |
| `func_00156508` | `0x156508` | Turns a 16-bit float into a normal one |

`Adjust_theta_vec` reads a table at `0x3BF110`. `capVu0Sin` and `capVu0Cos` read a table at `0x3BF140`. Those tables come from the player's copy of the game at run time, as the port's other data does. The translations are the only game functions the port has that the decompilation does not have matching C for, besides the ones [game code](game-code.md#where-the-functions-come-from) already lists.

`Adjust_theta` adds 1 with an instruction that stops on overflow. That happens for a very large positive angle. The port does that add in unsigned arithmetic, so it wraps and the program keeps running.

`capVu0Sin` loses accuracy near zero, by up to about 0.0003, because the original gets the sine from the cosine with a square root. `Adjust_theta` leaves exactly pi and -pi as they are. Both follow from the original's instructions.
