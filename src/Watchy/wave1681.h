// SSD1681 custom waveform (LUT) builder — port of bootdsc/Fastwave-Eink-Driver
// (ports/ssd1681-154/firmware/wave1681.h), for the GDEH0154D67 200x200 panel.
//
// ---------------------------------------------------------------------------
// Layout — 153 bytes for register 0x32
// ---------------------------------------------------------------------------
//   bytes   0..59   VS levels — 5 LUTs x 12 group bytes. LUT0..LUT3 are the
//                   source levels for the four transition classes, LUT4 VCOM.
//                   Each byte packs its four phases at 2 bits: [7:6]=A
//                   [5:4]=B [3:2]=C [1:0]=D. 12 groups.
//   bytes  60..143  TP/RP/SR — 12 groups x 7 bytes.
//   bytes 144..149  FR frame rate — 4 bits per group, two groups per byte.
//   bytes 150..152  XON — 2 bits per group.
//
// Voltages are NOT in this block; they go via 0x03 / 0x04 / 0x2C.
//
// ---------------------------------------------------------------------------
// The timing law (measured on the panel)
// ---------------------------------------------------------------------------
//   group bytes   [TPA, TPB, SRAB, TPC, TPD, SRCD, RP]   (TP-first order)
//   frames        (RP+1) * ( (SRAB+1)*(TPA+TPB) + (SRCD+1)*(TPC+TPD) )
//   busy          frames * frame_period   <- no extra frame
//
// Every repeat field is n+1: a stored 0 runs the group ONCE. Getting this
// wrong makes a waveform run 2x to 4x longer than intended while BUSY stays
// perfectly linear, so the error hides.
//
// A custom LUT lives in RAM and is DISCARDED by any 0x22 activate byte
// carrying b4 (load LUT from OTP) — 0x1C and 0xFC both do. Run a custom
// waveform with 0x0C (display only, rails already up) or 0x04.
//
// FR codes (measured; SSD1681 shares the SSD1683 table). 0x06..0x08 are NA on
// this family. The 0x09..0x0C run is the half-step rates.

#pragma once

#include <Arduino.h>

#define WAVE1681_BYTES 153

// VS level codes, 2 bits per phase.
enum : uint8_t { WV_VSS = 0, WV_VSH1 = 1, WV_VSL = 2, WV_VSH2 = 3 };

enum : uint8_t {
  WAVE1681_ORDER_TP_FIRST = 0,  // TPA TPB SRAB TPC TPD SRCD RP
  WAVE1681_ORDER_RP_FIRST = 1,  // RP TPA TPB TPC TPD SRAB SRCD
};

enum : uint8_t {
  WV_FR_25 = 0x01,
  WV_FR_50 = 0x02,
  WV_FR_75 = 0x03,
  WV_FR_100 = 0x04,  // 10.08 ms frame, default
  WV_FR_125 = 0x05,
  WV_FR_37 = 0x09,   // 37.5 Hz
  WV_FR_62 = 0x0A,   // 62.5 Hz
  WV_FR_87 = 0x0B,   // 87.5 Hz
  WV_FR_112 = 0x0C,  // 112.5 Hz
};

// True if the code is one the part defines.
static inline bool wv_fr_valid(uint8_t fr) {
  return (fr >= 0x01 && fr <= 0x05) || (fr >= 0x09 && fr <= 0x0C);
}

// A parametric three-phase waveform, applied ONLY to the two changing
// transition classes. The unchanged classes stay at zero, i.e. never driven —
// which is what stops a short waveform from smearing static content.
//
//   phase A = reset   opposite-polarity kick, helps the pigment let go
//   phase B = drive   target polarity. This is what sets contrast.
//   phase C = settle  VSS hold, lets the stack relax before power-down
//
// reset MUST be 0 when trail chasing: a re-driven pixel runs the whole LUT
// again, so the opposite-polarity kick replays as a dark flash on pixels that
// were already clean.
//
// blk_black / blk_white select which of the five blocks are the two CHANGING
// classes. Block order: 0 = LUTC (VCOM), 1 = WW, 2 = BW, 3 = WB, 4 = BB. The
// changing pair is 3 (ends black) and 2 (ends white); 1 / 4 must stay at zero
// or static content gets driven (grey field).
//
// The reference measured this order on the SSD1681 (same as the SSD1683), but
// the residual black trail at the sprite's old position does not clear however
// many to_white frames run — WatchyDisplay::setFastBlockOrder() swaps blocks
// 2 and 3 at runtime to settle it on this glass (FastWave diagnostic).
struct Wave1681 {
  uint8_t fr;         // frame-rate code, written to all 12 groups
  uint8_t reset_tp;   // opposite-polarity kick frames (0 = no kick)
  uint8_t drive_tp;   // target-polarity drive frames
  uint8_t settle_tp;  // VSS hold frames
  uint8_t rp;         // extra group repeats; 0 = run once
  bool invert;        // swap which rail drives toward black
  uint8_t blk_black, blk_white;
  // Black top-up DEPTH, in frames of change history, 0..20. Not a LUT field:
  // applied through the OLD plane, so it costs no waveform time. A pixel that
  // has just gone black is re-classified W->B for the next bb_tp frames, then
  // left alone. Driving the BB class from the LUT instead hits every black
  // pixel every frame: DC on static content, darkens the field.
  uint8_t bb_tp;
  uint8_t blk_bb;
  // Mirror of bb_tp for white. Re-driving white indiscriminately pulls the
  // field dark; restricting it to freshly-changed pixels is the same fix.
  uint8_t ww_tp;
  uint8_t vsh1, vsh2, vsl, vcom;
};

void wave1681_defaults(Wave1681 *w);
void wave1681_build(uint8_t *out153, const Wave1681 *w);

// Every VS phase at VSS: burns the full time cost with ZERO field across the
// pixel, so BUSY can be measured without touching the image. One group runs
// `tp` frames, the other eleven are skipped.
void wave1681_build_null(uint8_t *out153, uint8_t tp, uint8_t fr, uint8_t order);

// Frames the table will run, decoded under `order`. 0 means the order is wrong
// (or the group really is skipped).
uint16_t wave1681_frames(const uint8_t *out153, uint8_t order);