# Claude Agent Plan: Port Vanilla Conquer (C&C / Red Alert) to ESP32-P4

## Goal
Port **Vanilla Conquer** (open-source C&C engine) to run on **ESP32-P4** using **Rust + ESP-IDF**, with freeware game data loaded from SD card. Output via MIPI-DSI display.

---

## Agent Overview

The agent operates in **phases**, each with clear inputs, outputs, and success criteria. Each phase can be run as an independent Claude session with its context passed forward.

---

## Phase 1 — Codebase Audit

**Objective:** Understand the full scope of Vanilla Conquer source code.

**Agent tasks:**
- Clone `github.com/TheAssemblyArmada/Vanilla-Conquer`
- Inventory all source files by category:
  - Pure C/C++ logic (portable)
  - x86 ASM files (needs rewrite)
  - Windows/DOS platform calls (needs replacement)
  - DirectX / SDL calls (needs replacement)
  - Audio subsystem files
  - Network subsystem files
- Output a JSON manifest: `{ "file": "...", "type": "portable|asm|platform|audio|net", "lines": N, "priority": "high|med|low" }`

**Success criteria:**
- Full file inventory produced
- Total line counts per category known
- Biggest blockers identified

**Output:** `audit.json`, `audit_summary.md`

---

## Phase 2 — Platform Abstraction Layer (PAL) Design

**Objective:** Design a clean HAL/PAL that sits between game logic and ESP32-P4 hardware.

**Agent tasks:**
- Based on audit, define Rust traits for each subsystem:

```rust
trait Display    { fn blit_frame(&mut self, buf: &[u8]); }
trait Audio      { fn play_sample(&mut self, data: &[i16], rate: u32); }
trait Storage    { fn read_file(&self, path: &str) -> Vec<u8>; }
trait Input      { fn poll(&self) -> InputEvent; }
trait Timer      { fn ticks_ms(&self) -> u64; }
```

- Map each trait to ESP32-P4 hardware:
  - `Display` → MIPI-DSI via `esp-idf-hal`
  - `Audio` → I2S peripheral
  - `Storage` → SDMMC / SD card via SPI
  - `Input` → GPIO / USB HID
  - `Timer` → ESP32 hardware timer

- Define memory budget:

| Region | Size | Used for |
|--------|------|----------|
| Internal SRAM | 768 KB | Stack, critical code |
| External PSRAM | 32 MB | Frame buffers, game state |
| Flash | 16 MB | Firmware |
| SD Card | unlimited | Game data (.mix files) |

**Output:** `pal/traits.rs`, `memory_map.md`

---

## Phase 3 — ASM Translation: x86 → RISC-V + Rust

**Objective:** Translate all x86 ASM to RISC-V ASM (called from Rust), with pure Rust fallback for simple routines.

### Strategy: Three-Tier System

Rather than rewriting everything to pure Rust, use the right tool per routine:

```
Tier 1 — Pure Rust
  Simple logic, file I/O, non-critical loops
  → Compiler optimizes well, safest approach

Tier 2 — Rust inline asm! macro
  Hot pixel blitters, palette loops, tight inner loops
  → Hand-optimized RISC-V asm called inline from Rust

Tier 3 — External .S assembly files
  Large complex routines, DMA-critical code
  → Standalone RISC-V .S files linked via build.rs
```

---

### x86 → RISC-V Translation Reference

| x86 Instruction | RISC-V Equivalent | Notes |
|-----------------|-------------------|-------|
| `mov eax, ebx` | `mv a0, a1` | Register move |
| `mov eax, [esi]` | `lw a0, 0(s0)` | Load word from memory |
| `mov [edi], eax` | `sw a0, 0(a1)` | Store word to memory |
| `lodsb` | `lb a0, 0(s0)` + `addi s0, s0, 1` | No single equiv — 2 instrs |
| `stosb` | `sb a0, 0(a1)` + `addi a1, a1, 1` | No single equiv — 2 instrs |
| `rep movsd` | loop or `memcpy` | Use Rust `copy_from_slice` |
| `add eax, 4` | `addi a0, a0, 4` | Immediate add |
| `sub eax, ebx` | `sub a0, a0, a1` | Subtract |
| `cmp eax, ebx` | `beq/bne a0, a1, label` | Compare+branch combined |
| `jne label` | `bne a0, a1, label` | Branch if not equal |
| `jz label` | `beqz a0, label` | Branch if zero |
| `loop label` | `addi + bnez` | No `loop` instr in RISC-V |
| `shl eax, 2` | `slli a0, a0, 2` | Shift left logical |
| `shr eax, 2` | `srli a0, a0, 2` | Shift right logical |
| `mul eax, ebx` | `mul a0, a0, a1` | Same! M-extension |
| `push eax` | `addi sp, sp, -4` + `sw a0, 0(sp)` | Manual stack management |
| `pop eax` | `lw a0, 0(sp)` + `addi sp, sp, 4` | Manual stack management |
| `xor eax, eax` | `li a0, 0` | Zero a register |
| `test eax, eax` | `beqz a0, label` | Test for zero |
| `and eax, 0xFF` | `andi a0, a0, 0xFF` | Bitwise AND immediate |
| `or eax, ebx` | `or a0, a0, a1` | Bitwise OR |

### Known Hard Cases

**1. Segment registers — don't exist on RISC-V:**
```asm
; x86 — ES:DI segment:offset
mov es:[di], al        ; no equivalent

; RISC-V — flat memory model (ESP32-P4 is flat anyway)
sb a0, 0(a1)           ; just use flat pointer ✅
```

**2. FLAGS register — RISC-V has none:**
```asm
; x86 — flags set implicitly by arithmetic
add eax, ebx
jo  overflow_label     ; jump on overflow flag

; RISC-V — must detect overflow explicitly
add  a0, a0, a1
# overflow detection via sltu/xor pattern
sltu t0, a0, a1        # unsigned overflow check
bnez t0, overflow_label
```

**3. REP string ops — most common in blitters:**
```asm
; x86 — copies ECX dwords ESI→EDI
rep movsd

; RISC-V — either manual loop or let Rust handle it:
```
```rust
// Rust — compiler emits optimal RISC-V (often vectorized)
dst[..len].copy_from_slice(&src[..len]);  // ✅ best option
```

---

### Tier 2 Example — Inline RISC-V asm! in Rust

```rust
// Fast palette-indexed pixel blit — inner loop in RISC-V asm
pub unsafe fn blit_line_riscv(
    dst: *mut u16,      // RGB565 output
    src: *const u8,     // 8bpp indexed input  
    palette: *const u16,// 256-entry palette
    width: usize,
) {
    core::arch::asm!(
        "beqz {w}, 2f",       // if width==0, skip
        "1:",
        "lbu t0, 0({src})",   // load palette index (unsigned byte)
        "slli t0, t0, 1",     // index * 2 (u16 palette entries)
        "add t0, t0, {pal}",  // palette base + offset
        "lhu t1, 0(t0)",      // load RGB565 colour
        "sh t1, 0({dst})",    // store to output
        "addi {src}, {src}, 1",
        "addi {dst}, {dst}, 2",
        "addi {w}, {w}, -1",
        "bnez {w}, 1b",       // loop until width==0
        "2:",
        src = inout(reg) src => _,
        dst = inout(reg) dst => _,
        pal = in(reg) palette,
        w   = inout(reg) width => _,
        out("t0") _,
        out("t1") _,
        options(nostack),
    );
}
```

---

### Tier 3 Example — External .S file + build.rs

```S
# src/asm/blit_sprite.S — RISC-V assembly
# void blit_sprite(u8* dst, const u8* src, u32 w, u32 h, u32 stride)
# a0=dst  a1=src  a2=width  a3=height  a4=stride

    .section .iram.text     # place in fast IRAM on ESP32
    .global blit_sprite
    .type blit_sprite, @function

blit_sprite:
    beqz a3, .done          # height == 0?
.row_loop:
    mv   t0, a2             # t0 = column counter
    mv   t1, a0             # t1 = dst row pointer
    mv   t2, a1             # t2 = src row pointer
.col_loop:
    lbu  t3, 0(t2)          # load src pixel
    beqz t3, .skip_pixel    # index 0 = transparent
    sb   t3, 0(t1)          # write to dst
.skip_pixel:
    addi t1, t1, 1
    addi t2, t2, 1
    addi t0, t0, -1
    bnez t0, .col_loop
    add  a0, a0, a4         # dst += stride
    add  a1, a1, a4         # src += stride
    addi a3, a3, -1
    bnez a3, .row_loop
.done:
    ret
    .size blit_sprite, . - blit_sprite
```

```rust
// build.rs — compile .S files automatically
fn main() {
    cc::Build::new()
        .file("src/asm/blit_sprite.S")
        .file("src/asm/draw_rect.S")
        .file("src/asm/txt_print.S")
        .flag("-march=rv32imc")   // ESP32-P4 RISC-V ISA
        .compile("cnc_asm");
    println!("cargo:rerun-if-changed=src/asm/");
}
```

```rust
// src/asm_bridge.rs — safe Rust wrappers
extern "C" {
    fn blit_sprite(dst: *mut u8, src: *const u8,
                   w: u32, h: u32, stride: u32);
}

pub fn draw_sprite(dst: &mut [u8], src: &[u8], w: u32, h: u32, stride: u32) {
    assert!(dst.len() >= (h * stride) as usize);
    unsafe { blit_sprite(dst.as_mut_ptr(), src.as_ptr(), w, h, stride); }
}
```

---

### Agent tasks per ASM file

1. Read original x86 ASM + all comments
2. Identify the intent — what does this routine DO?
3. Classify: Tier 1 (pure Rust) / Tier 2 (inline asm!) / Tier 3 (.S file)
4. Translate instructions using reference table above
5. Handle FLAGS and segment register edge cases explicitly
6. Place hot routines in `.iram.text` section for zero wait-state execution
7. Write unit tests comparing pixel output to reference screenshots

### Key ASM modules (priority order)

| Module | Function | Tier | Complexity |
|--------|----------|------|------------|
| `BLITTERS.ASM` | Sprite/pixel blitting | 3 (.S file) | 🔴 High |
| `DRAWRECT.ASM` | Rectangle drawing | 2 (inline asm!) | 🟡 Medium |
| `TXTPRNT.ASM` | Text rendering | 2 (inline asm!) | 🟡 Medium |
| `KEYFBUFF.ASM` | Keyboard buffer | 1 (pure Rust) | 🟡 Medium |
| `RAWFILE.ASM` | Raw file I/O | 1 (pure Rust) | 🟢 Low |
| `MEMFLAG.ASM` | Memory flagging | 1 (pure Rust) | 🟢 Low |

**Output:** `src/asm/` (.S files), `src/asm_bridge.rs` (safe wrappers), `build.rs`

---

## Phase 4 — Graphics Pipeline

**Objective:** Replace VGA/DirectDraw rendering with ESP32-P4 MIPI-DSI output.

**Agent tasks:**
- Original game: 320×200 @ 8bpp with 256-color palette
- Target: scale to 320×240 or 480×320 via ESP32-P4 PPA (Pixel Processing Accelerator)
- Implement palette expansion: `u8 index → RGB565`
- Double-buffer in PSRAM (two 320×240×2 byte buffers = ~300 KB)
- Use DMA transfer to push frame to display

**Pipeline:**
```
Game renders → 320×200 8bpp buffer (PSRAM)
     ↓
Palette expand → 320×200 RGB565 (PSRAM)
     ↓
PPA scale/letterbox → 320×240 RGB565
     ↓
DMA → MIPI-DSI → Display
```

**Output:** `src/display/mipi_dsi.rs`

---

## Phase 5 — Audio Pipeline

**Objective:** Replace SoundBlaster/HMI-SOS audio with I2S output.

**Agent tasks:**
- Parse `.mix` audio files from SD card
- Implement simple software mixer (4–8 channels)
- Output via ESP32-P4 I2S at 22050 Hz mono or 44100 Hz stereo
- Use DMA ring buffer to avoid audio glitches

**Output:** `src/audio/i2s_mixer.rs`

---

## Phase 6 — File System / MIX Archive Reader

**Objective:** Read C&C `.mix` archive files from SD card.

**Agent tasks:**
- Implement MIX file format parser in Rust:
  - Header: file count + checksum
  - Index: CRC32 ID → offset + size
  - Data: raw concatenated files
- Cache hot files in PSRAM
- Implement LRU cache for sprite data

**MIX format is well documented — this is the most straightforward phase.**

**Output:** `src/fs/mix_reader.rs`

---

## Phase 7 — Game Logic Integration

**Objective:** Compile original C++ game logic against new PAL.

**Agent tasks:**
- Use `bindgen` to generate Rust FFI bindings to C++ game logic
- Or: rewrite core systems in Rust using original as reference:
  - Map/terrain system
  - Unit AI and pathfinding
  - Combat system
  - Campaign mission loader
- Strip video (FMV) playback — too heavy for ESP32-P4
- Strip multiplayer networking (optional stretch goal)

**Output:** `src/game/` module

---

## Phase 8 — Build System & CI

**Objective:** Reliable cross-compilation from host PC to ESP32-P4.

**Agent tasks:**
- Set up `cargo` with `xtensa-esp32p4-espidf` target (RISC-V)
- Configure `esp-idf-sys` and `esp-idf-hal` dependencies
- Write `Cargo.toml` with feature flags:
  - `feature = "display-mipi"` / `"display-spi"`
  - `feature = "audio-i2s"` / `"audio-none"`
- Set up GitHub Actions CI to catch regressions
- Flash script: `cargo espflash flash --monitor`

**Output:** `Cargo.toml`, `.github/workflows/build.yml`, `flash.sh`

---

## Phase 9 — Testing & Optimization

**Objective:** Get it actually playable.

**Agent tasks:**
- Benchmark frame time — target 15 fps minimum, 30 fps ideal
- Profile with ESP32 JTAG + OpenOCD
- Optimize hot paths:
  - Move sprite blitter to IRAM (zero wait-state)
  - Use PSRAM as L2 cache for game data
  - Tune I2S DMA buffer sizes
- Memory pressure testing — find leaks
- Playtest: can you complete Mission 1 of Tiberian Dawn?

**Success criteria:**
- Boots to main menu ✅
- Mission 1 playable at ≥15 fps ✅
- Audio plays without glitches ✅
- Input responsive ✅

---

## Phase 10 — Stretch Goals

| Goal | Complexity |
|------|------------|
| Multiplayer via ESP32-C6 WiFi companion chip | 🔴 Hard |
| FMV video playback (H.264 hardware decoder) | 🟡 Medium |
| Red Alert support (same engine) | 🟢 Low — just swap data |
| Custom PCB with built-in display + controls | 🔴 Hard |
| Port OpenRA instead (C#/.NET) | 🔴 Probably impossible |

---

## Context to Pass Between Agent Sessions

Each phase should save a `context.json`:

```json
{
  "phase_completed": 3,
  "asm_files_done": ["BLITTERS.ASM", "RAWFILE.ASM"],
  "asm_files_remaining": ["KEYFBUFF.ASM", "DRAWRECT.ASM"],
  "blockers": ["BLITTERS.ASM line 340 — unknown undocumented trick"],
  "memory_used_kb": 412,
  "next_task": "Rewrite KEYFBUFF.ASM"
}
```

---

## Repo Structure

```
cnc-esp32p4/
├── Cargo.toml
├── build.rs                  # compiles .S files via cc crate
├── src/
│   ├── main.rs
│   ├── pal/                  # Platform Abstraction Layer
│   │   ├── traits.rs
│   │   ├── display/
│   │   ├── audio/
│   │   ├── input/
│   │   └── timer/
│   ├── asm/                  # Tier 3: RISC-V .S source files
│   │   ├── blit_sprite.S
│   │   ├── draw_rect.S
│   │   └── txt_print.S
│   ├── asm_bridge.rs         # Safe Rust wrappers around .S functions
│   ├── fs/                   # MIX file reader
│   └── game/                 # Game logic FFI or rewrite
├── original/                 # Vanilla Conquer source (submodule)
├── data/                     # Symlink to SD card mount
├── docs/
│   ├── audit.json
│   ├── memory_map.md
│   ├── asm_translation.md    # x86→RISC-V notes per file
│   └── audit_summary.md
└── .github/
    └── workflows/
        └── build.yml
```

---

## Estimated Effort

| Phase | Estimated Time (1 skilled dev) |
|-------|-------------------------------|
| 1 — Audit | 1–2 days |
| 2 — PAL Design | 3–5 days |
| 3 — ASM Translation (x86→RISC-V) | 2–4 weeks (faster than full Rust rewrite) |
| 4 — Graphics | 1–2 weeks |
| 5 — Audio | 1 week |
| 6 — MIX Reader | 2–3 days |
| 7 — Game Logic | 4–8 weeks |
| 8 — Build System | 2–3 days |
| 9 — Testing | 2–4 weeks |
| **Total** | **~4–8 months** |

---

## Key Resources

- Vanilla Conquer source: https://github.com/TheAssemblyArmada/Vanilla-Conquer
- Free game data: https://cncnz.com/features/freeware-classic-command-conquer-games/
- ESP-IDF Rust: https://github.com/esp-rs/esp-idf-hal
- MIX format docs: https://wiki.modenc.ru/MIX
- ESP32-P4 datasheet: https://www.espressif.com/en/products/socs/esp32-p4
- Vanilla Conquer PS Vita port (reference): https://github.com/Northfear/Vanilla-Conquer-vita
- RISC-V ISA spec: https://riscv.org/technical/specifications/
- Rust inline asm! docs: https://doc.rust-lang.org/reference/inline-assembly.html
- RISC-V asm programmer's guide: https://github.com/riscv-non-isa/riscv-asm-manual
- cc crate (compile .S in build.rs): https://docs.rs/cc
