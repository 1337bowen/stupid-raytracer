# DB32 `bootstrap-1` Engineer's Reference & ISA Specification

A complete hardware, timing, MMIO, and instruction-set reference for the DB32 `bootstrap-1` profile, tailored for writing and optimizing a fixed-point CPU ray tracer.

---

## 1. Machine Architecture & Memory Map

### Cartridge Binary Format

A `.db32` cartridge consists of a fixed **32-byte little-endian header** immediately followed by the raw payload.

| Byte Offset | Size | Field | Value / Constraint |
| --- | --- | --- | --- |
| `0x00..0x03` | 4 B | Magic | ASCII `"DB32"` |
| `0x04..0x07` | 4 B | Version | `u32` profile ID: `1` = `bootstrap-1`, `2` = `gpu-1`, `3` = `spu-1`, `4` = `dynamic-1` |
| `0x08..0x0B` | 4 B | Payload Length | `u32` in `1..4096` bytes; total file size must equal `32 + payload_len` |
| `0x0C..0x0F` | 4 B | Entry Offset | `u32` 4-byte aligned offset to a full instruction in payload (defaults to `0`) |
| `0x10..0x1F` | 16 B | Reserved | Must be all `0` |

* **Payload limit:** `1..4096` bytes (**max 1,024 instructions** uncompressed). Self-extracting packers (`npm run pack`) are supported because RAM is executable.

### Address Space & Permissions

All bus accesses validate **alignment**, **full access span**, and **permissions**. Any violation triggers a **terminal fault** with PC, tick, and address context (no trap/exception handler).

| Address Range | Size | Access | Role |
| --- | --- | --- | --- |
| `0x00000..(payload_len - 1)` | `<= 4 KiB` | `R / X` | Cartridge ROM (exact payload mapped at `0x00000`) |
| `0x10000..0x2FFFF` | `128 KiB` | `R / W / X` | Working RAM (executable; zeroed on reset) |
| `0xF0000..0xF0017` | `24 B` | `R` (`u32`) | System MMIO page (aligned 32-bit reads only) |
| `0xF5000..0xF502B` | `44 B` | `R / W` (`u32`) | Video MMIO page (aligned 32-bit accesses only) |
| Everything else | — | **Fault** | Unmapped pages, unknown MMIO offsets, or GPU/SPU pages in `bootstrap-1` |

### Reset State

* `r0..r14 = 0`
* `r15 = 0x30000` (one byte past top of RAM; usable as a descending stack pointer or overwritten as a scratchpad base)
* `PC = entry`
* All `128 KiB` of RAM zeroed; display outputs solid black (`alpha = 255`).

---

## 2. Scanout, Timing & Execution Model

### How Scanlines Work

Your CPU never pushes pixels to the screen directly. Instead, it writes pixel bytes into ordinary RAM, and the Video Display Controller independently scans that RAM out to the display, one horizontal row (**scanline**) at a time:

1. Configure Video MMIO (`0xF5000`) with `FB_BASE`, `STRIDE`, `FORMAT`, and `ENABLE = 1`, then write `1` to `COMMIT` (`0xF5014`).
2. During active scanlines (`y = 0..119`), the controller reads `160` pixels per row starting at:
   ```text
   row_start = FB_BASE + (y * STRIDE)
   ```
3. At **line 120** (start of VBLANK), the controller:
   * Publishes the completed `160x120` image.
   * Latches any pending video configuration queued via `COMMIT`.
   * Increments the completed frame counter.
   * Wakes the CPU from `WFI`.
4. Lines `120..127` are the **Vertical Blanking Interval (VBLANK)** (`8` off-screen lines, `12,800` ticks).

### Frame Geometry & Cycle Budget

* **Resolution:** `160 x 120` active pixels.
* **Timing:** `128` scanlines/frame, `1,600` ticks/scanline -> **`204,800` ticks/frame** (`60 Hz` virtual clock).
* **Line 0:** Captured at tick `0`.
* **Same-tick ordering:** CPU instruction commit precedes GPU commit, SPU block execution, and video scanout events.
* **After `HALT`:** The CPU stops, but video scanout continues indefinitely.

### Instruction Cycle Costs (Fetch Included)

| Operation Class | Ticks |
| --- | --- |
| ALU, shifts, comparisons, branches, jumps, `NOP`, `WFI`, `HALT` | `1` |
| RAM or ROM load / store (`LB..LW`, `SB..SW`) | `2` |
| `MUL` | `4` |
| MMIO load / store (`0xF0000`, `0xF5000`) | `4` |

---

## 3. MMIO Reference (Aligned `u32` Only)

Byte/halfword accesses or unknown offsets on MMIO pages **fault**.

### System Page (`0xF0000`, Read-Only)

| Offset | Field | Behavior |
| --- | --- | --- |
| `+0x00` (`0`) | Machine ID | `0xDB320001` |
| `+0x04` (`4`) | ABI / Profile | `1` (`bootstrap-1`) |
| `+0x08` (`8`) | Tick Low | Low 32 bits of cycle counter; **reading latches high 32 bits into `+0x0C`** |
| `+0x0C` (`12`) | Tick High | Latched high 32 bits from last `+0x08` read |
| `+0x10` (`16`) | Completed Frames | Total frames finished (incremented at line `120`) |
| `+0x14` (`20`) | Seed | Fixed constant `1` |

### Video Page (`0xF5000`)

| Offset | Access | Reset Default | Function |
| --- | --- | --- | --- |
| `+0x00` (`0`) | `R/W` | `0x10000` | Pending framebuffer base address |
| `+0x04` (`4`) | `R/W` | `160` | Pending row stride in bytes (`>=` packed row width) |
| `+0x08` (`8`) | `R/W` | `3` (`I8`) | Pending pixel format (`0..4`) |
| `+0x0C` (`12`) | `R/W` | `0x28000` | Pending palette base (`RAM_BASE + 0x18000`) |
| `+0x10` (`16`) | `R/W` | `0` | Pending display enable (`0` or `1`) |
| `+0x14` (`20`) | `R/W` | `0` | **`COMMIT`**: write `1` to validate & snapshot pending config; read returns `queued` (`0`/`1`) |
| `+0x18` (`24`) | `RO` | `0` | Completed frames |
| `+0x1C` (`28`) | `RO` | `0` | Current scanline (`0..127`) |
| `+0x20` (`32`) | `RO` | `3` | Active pixel format |
| `+0x24` (`36`) | `RO` | `0` | Status: `bit 0` = active enabled, `bit 1` = commit queued |
| `+0x28` (`40`) | `R/W` | `0` | Pending border RGB (`0xRRGGBB`) |

> **Snapshot Rule:** Writing `1` to `COMMIT` validates RAM bounds and snapshots all pending registers. Subsequent writes to `+0..+16` or `+40` do **not** alter the already-queued snapshot.

### Pixel Formats

| ID | Format | Packing | Min Stride | Framebuffer Size | Palette Size (in RAM) |
| --- | --- | --- | --- | --- | --- |
| `0` | `I1` | 1 bpp, MSB-first | `20 B` | `2,400 B` | `6 B` (`2 x RGB`) |
| `1` | `I2` | 2 bpp, MSB-first | `40 B` | `4,800 B` | `12 B` (`4 x RGB`) |
| `2` | `I4` | 4 bpp, MSB-first | `80 B` | `9,600 B` | `48 B` (`16 x RGB`) |
| `3` | `I8` | 8 bpp | `160 B` | `19,200 B` | `768 B` (`256 x RGB`) |
| `4` | `RGB888` | 24 bpp (`R, G, B`) | `480 B` | `57,600 B` (`0xE100`) | None |

* The full framebuffer span (`base + 120 * stride`, including padding) and required palette entries must fit completely inside `0x10000..0x2FFFF`.

---

## 4. DB32 `bootstrap-1` ISA Specification

### Instruction Word Formats (32-bit Little-Endian)

Invalid reserved bits **fault**. All fetches must be 4-byte aligned.

```text
31                20 19    16 15    12 11     8 7         0
+-------------------+--------+--------+--------+-----------+
|      0 (12b)      | rb (4) | ra (4) | rd (4) | opcode(8) |  R-Type
+-------------------+--------+--------+--------+-----------+
|          imm16 (16b)       | ra (4) | rd (4) | opcode(8) |  I-Type
+-------------------+--------+--------+--------+-----------+
|             imm20 (20b)             | rd (4) | opcode(8) |  U / J-Type
+-------------------+--------+--------+--------+-----------+
|                  0 (24b)                     | opcode(8) |  System
+-------------------+--------+--------+--------+-----------+
```

> **Encoding Field Traps:**
> * **Stores (`SB`, `SH`, `SW`):** Source register `rs` is encoded in the **`rd` field (`bits 8..11`)**; base address register is in `ra` (`bits 12..15`).
> * **Branches (`BEQ`, `BNE`, `BLT`, `BLTU`):** First compared register is in **`rd` (`bits 8..11`)**; second is in `ra` (`bits 12..15`).

---

### Immediate Sizes, Extension & Reach

| Class | Instructions | Width | Extension | Effective Range / Reach |
| --- | --- | --- | --- | --- |
| **Arithmetic I-Type** | `ADDI` | `16-bit` | Sign-extended | `-32,768 .. +32,767` |
| **Bitwise I-Type** | `ANDI`, `ORI`, `XORI` | `16-bit` | **Zero-extended** | `0 .. 65,535` (`0x0000..0xFFFF`) |
| **Memory Offsets** | `LB..LW`, `SB..SW` | `16-bit` | Sign-extended | `-32,768 .. +32,767` bytes (`wrap32` sum) |
| **Indirect Jump** | `JALR` | `16-bit` | Sign-extended | `-32,768 .. +32,767` bytes (`wrap32`, no bit-0 clear) |
| **Upper Immediate** | `LUI` | `20-bit` | `imm20 << 12` | Bits `31..12` (`0x00000000..0xFFFFF000`) |
| **Conditional Branch** | `BEQ`, `BNE`, `BLT`, `BLTU` | `16-bit` | Sign-extended, `<< 2` | `PC + 4` +/- `131,072 B` (`-32,768..+32,767` instrs) |
| **Direct Jump / Call** | `JAL` (`j` pseudo) | `20-bit` | Sign-extended, `<< 2` | `PC + 4` +/- `2,097,152 B` (`-524,288..+524,287` instrs) |
| **Shifts** | `SHL`, `SHR`, `SAR` | `0-bit` | Register only (`rb & 31`) | Shift count `0..31` |
| **Pseudo Load Imm** | `li` (`LUI` + `ORI`) | `32-bit` | `(val >> 12)` & `(val & 0xFFF)` | Full 32-bit (`8 bytes`, `2 ticks`) |

---

### Complete Opcode Table (`0..32`)

`r0` is hardwired to `0`; writes to `r0` are silently discarded.

| Op | Mnemonic | Fmt | Syntax | Imm | Semantics | Ticks |
| ---: | --- | --- | --- | --- | --- | ---: |
| `0` | `NOP` | Sys | `nop` | — | No operation (`bits 31..8 == 0`) | `1` |
| `1` | `ADD` | R | `add rd, ra, rb` | — | `rd = wrap32(ra + rb)` | `1` |
| `2` | `SUB` | R | `sub rd, ra, rb` | — | `rd = wrap32(ra - rb)` | `1` |
| `3` | `MUL` | R | `mul rd, ra, rb` | — | `rd = (ra * rb)[31:0]` (low 32 bits) | `4` |
| `4` | `AND` | R | `and rd, ra, rb` | — | `rd = ra & rb` | `1` |
| `5` | `OR` | R | `or rd, ra, rb` | — | `rd = ra | rb` | `1` |
| `6` | `XOR` | R | `xor rd, ra, rb` | — | `rd = ra ^ rb` | `1` |
| `7` | `SHL` | R | `shl rd, ra, rb` | — | `rd = ra << (rb & 31)` | `1` |
| `8` | `SHR` | R | `shr rd, ra, rb` | — | `rd = (u32)ra >> (rb & 31)` (logical) | `1` |
| `9` | `SAR` | R | `sar rd, ra, rb` | — | `rd = (i32)ra >> (rb & 31)` (arithmetic) | `1` |
| `10` | `SLT` | R | `slt rd, ra, rb` | — | `rd = ((i32)ra < (i32)rb) ? 1 : 0` | `1` |
| `11` | `SLTU` | R | `sltu rd, ra, rb` | — | `rd = ((u32)ra < (u32)rb) ? 1 : 0` | `1` |
| `12` | `ADDI` | I | `addi rd, ra, imm16` | `s16` | `rd = wrap32(ra + sext16(imm16))` | `1` |
| `13` | `ANDI` | I | `andi rd, ra, imm16` | `u16` | `rd = ra & zext16(imm16)` | `1` |
| `14` | `ORI` | I | `ori rd, ra, imm16` | `u16` | `rd = ra | zext16(imm16)` | `1` |
| `15` | `XORI` | I | `xori rd, ra, imm16` | `u16` | `rd = ra ^ zext16(imm16)` | `1` |
| `16` | `LUI` | U | `lui rd, imm20` | `u20` | `rd = imm20 << 12` | `1` |
| `17` | `LB` | I | `lb rd, off(ra)` | `s16` | `rd = sext8(Mem8[wrap32(ra + off)])` | `2`* |
| `18` | `LBU` | I | `lbu rd, off(ra)` | `s16` | `rd = zext8(Mem8[wrap32(ra + off)])` | `2`* |
| `19` | `LH` | I | `lh rd, off(ra)` | `s16` | `rd = sext16(Mem16[wrap32(ra + off)])` (2B aligned) | `2`* |
| `20` | `LHU` | I | `lhu rd, off(ra)` | `s16` | `rd = zext16(Mem16[wrap32(ra + off)])` (2B aligned) | `2`* |
| `21` | `LW` | I | `lw rd, off(ra)` | `s16` | `rd = Mem32[wrap32(ra + off)]` (4B aligned) | `2`/`4`† |
| `22` | `SB` | I | `sb rs, off(ra)` | `s16` | `Mem8[wrap32(ra + off)] = rs[7:0]` | `2`* |
| `23` | `SH` | I | `sh rs, off(ra)` | `s16` | `Mem16[wrap32(ra + off)] = rs[15:0]` (2B aligned) | `2`* |
| `24` | `SW` | I | `sw rs, off(ra)` | `s16` | `Mem32[wrap32(ra + off)] = rs` (4B aligned) | `2`/`4`† |
| `25` | `BEQ` | I | `beq rA, rB, label` | `s16*4` | `if (rA == rB) PC = PC + 4 + sext16(imm16) * 4` | `1` |
| `26` | `BNE` | I | `bne rA, rB, label` | `s16*4` | `if (rA != rB) PC = PC + 4 + sext16(imm16) * 4` | `1` |
| `27` | `BLT` | I | `blt rA, rB, label` | `s16*4` | `if ((i32)rA < (i32)rB) PC = PC + 4 + sext16(imm16) * 4` | `1` |
| `28` | `BLTU` | I | `bltu rA, rB, label` | `s16*4` | `if ((u32)rA < (u32)rB) PC = PC + 4 + sext16(imm16) * 4` | `1` |
| `29` | `JAL` | J | `jal rd, label` | `s20*4` | `target = PC + 4 + sext20(imm20) * 4`; if valid: `rd = PC + 4; PC = target` | `1` |
| `30` | `JALR` | I | `jalr rd, off(ra)` | `s16` | `target = wrap32(ra + sext16(off))` (4B aligned); if valid: `rd = PC + 4; PC = target` | `1` |
| `31` | `WFI` | Sys | `wfi` | — | `PC += 4`; stall CPU until next line `120` vblank (`bits 31..8 == 0`) | `1+` |
| `32` | `HALT` | Sys | `halt` | — | `PC += 4`; stop CPU permanently (`bits 31..8 == 0`) | `1` |

*\*Byte/halfword loads and stores fault on MMIO pages (`0xF0000`, `0xF5000`).*
*†`LW`/`SW` cost `2` ticks for RAM/ROM and `4` ticks for MMIO.*

---

### Assembler Directives & Pseudo-Instructions

| Syntax | Expansion / Behavior | Size |
| --- | --- | --- |
| `li rd, value` | `lui rd, (value >> 12)` + `ori rd, rd, (value & 0xFFF)` *(always 2 instrs)* | `8 B` |
| `mov rd, rs` | `add rd, rs, r0` | `4 B` |
| `j label` | `jal r0, label` | `4 B` |
| `.profile <name>` | Selects cartridge version (`bootstrap-1`=1, `gpu-1`=2, `spu-1`=3, `dynamic-1`=4) | — |
| `.entry label` | Sets cartridge entry offset (defaults to `0` if omitted) | — |
| `.equ NAME, expr` | Constant definition; supports simple `+` / `-` expressions | — |
| `.byte` / `.word` | Emits 8-bit or 32-bit little-endian data | — |
| `.align N` | Aligns output cursor (use `.align 4` before code or `.word` after `.byte`) | — |
| `;` or `//` | Line comments | — |

---

## 5. Raytracer Engineering Notes

### Constant-Loading Optimization (Save Bytes & Ticks)
Because `li` is always `8 B` / `2 ticks`:
* `addi rd, r0, imm` -> `4 B` / `1 tick` for signed constants in `-32,768..+32,767`.
* `ori rd, r0, imm` -> `4 B` / `1 tick` for unsigned constants in `0..65,535` (zero-extended, safe for `0x8000..0xFFFF`).
* `lui rd, imm20` -> `4 B` / `1 tick` for 4 KiB-aligned bases like `0x10000` (`lui r1, 0x10`) or `0xF5000` (`lui r7, 0xF5`).

### Control Flow & Performance
* **No `BGE` / `BGEU`:** Structure loops around `blt` / `bltu` on the continuing condition (e.g., `bltu x, 160, pixel_loop`).
* **Pointer walking:** Walk the RGB888 framebuffer cursor with `addi r7, r7, 3` and `sb` (`0(r7)`, `1(r7)`, `2(r7)`) instead of computing `y * 480 + x * 3` per pixel.
* **Cycle profiling:** Read `0xF0008` then `0xF000C` before and after a routine to get exact 64-bit virtual tick counts.
* **Fixed-point discipline:** `MUL` costs `4 ticks` and keeps only the low 32 bits. Use `Q4` for positions/`t`, `Q10` for unit directions/normals, and `Q8` for colors/weights; keep `divide` numerators `< 2^28`.
* **RAM budget (`RGB888`):**
  * Single-buffered: `57,600 B` (`0x10000..0x1E0FF`) -> `73,472 B` free.
  * Double-buffered: `115,200 B` (`0x10000..0x2C1FF`) -> `15,872 B` free (pair with `COMMIT` + `WFI` for tear-free swaps).