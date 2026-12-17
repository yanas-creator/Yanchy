// Display Library for SPI e-paper panels from Dalian Good Display and boards from Waveshare.
// Requires HW SPI and Adafruit_GFX. Caution: the e-paper panels require 3.3V supply AND data lines!
//
// based on Demo Example from Good Display, available here: http://www.e-paper-display.com/download_detail/downloadsId=806.html
// Panel: GDEH0154D67 : http://www.e-paper-display.com/products_detail/productId=455.html
// Controller : SSD1681 : http://www.e-paper-display.com/download_detail/downloadsId=825.html
//
// Author: Jean-Marc Zingg
//
// Version: see library.properties
//
// Library: https://github.com/ZinggJM/GxEPD2
//
// The original code from the author has been slightly modified to improve the performance for Watchy Project:
// Link: https://github.com/sqfmi/Watchy

#pragma once

#include <GxEPD2_EPD.h>
#include "wave1681.h"

class WatchyDisplay : public GxEPD2_EPD
{
  public:
    // attributes
    static const uint16_t WIDTH = 200;
    static const uint16_t WIDTH_VISIBLE = WIDTH;
    static const uint16_t HEIGHT = 200;
    static const GxEPD2::Panel panel = GxEPD2::GDEH0154D67;
    static const bool hasColor = false;
    static const bool hasPartialUpdate = true;
    static const bool hasFastPartialUpdate = true;
    static const uint16_t power_on_time = 100; // ms, e.g. 95583us
    static const uint16_t power_off_time = 150; // ms, e.g. 140621us
    static const uint16_t full_refresh_time = 2600; // ms, e.g. 2509602us
    static const uint16_t partial_refresh_time = 500; // ms, e.g. 457282us
    // constructor
    WatchyDisplay(int16_t cs, int16_t dc, int16_t rst, int16_t busy);
    // methods (virtual)
    //  Support for Bitmaps (Sprites) to Controller Buffer and to Screen
    void clearScreen(uint8_t value = 0xFF); // init controller memory and screen (default white)
    void writeScreenBuffer(uint8_t value = 0xFF); // init controller memory (default white)
    void writeScreenBufferAgain(uint8_t value = 0xFF); // init previous buffer controller memory (default white)
    // write to controller memory, without screen refresh; x and w should be multiple of 8
    void writeImage(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void writeImageForFullRefresh(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void writeImagePart(const uint8_t bitmap[], int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                        int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void writeImage(const uint8_t* black, const uint8_t* color, int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void writeImagePart(const uint8_t* black, const uint8_t* color, int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                        int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    // for differential update: set current and previous buffers equal (for fast partial update to work correctly)
    void writeImageAgain(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void writeImagePartAgain(const uint8_t bitmap[], int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                             int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    // write sprite of native data to controller memory, without screen refresh; x and w should be multiple of 8
    void writeNative(const uint8_t* data1, const uint8_t* data2, int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    // write to controller memory, with screen refresh; x and w should be multiple of 8
    void drawImage(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void drawImagePart(const uint8_t bitmap[], int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                       int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void drawImage(const uint8_t* black, const uint8_t* color, int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void drawImagePart(const uint8_t* black, const uint8_t* color, int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                       int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    // write sprite of native data to controller memory, with screen refresh; x and w should be multiple of 8
    void drawNative(const uint8_t* data1, const uint8_t* data2, int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void refresh(bool partial_update_mode = false); // screen refresh from controller memory to full screen
    void refresh(int16_t x, int16_t y, int16_t w, int16_t h); // screen refresh from controller memory, partial screen
    void powerOff(); // turns off generation of panel driving voltages, avoids screen fading over time
    void hibernate(); // turns powerOff() and sets controller to deep sleep for minimum power use, ONLY if wakeable by RST (rst >= 0)

    bool darkBorder = false; // adds a dark border outside the normal screen area
    // When true, every bitmap byte written to the controller RAM is inverted,
    // so the whole rendered frame comes out as a negative (black <-> white).
    // Driven by Screen (Prev+Next chord toggle), persisted in NVS.
    bool invertOutput = false;

    // --- Fast custom waveform (Fastwave port, SSD1681 RAM LUT) ------------
    // Arming: custom LUT -> 0x32, EOPT 0x3F=0x07 (no discharge scan),
    // VCOM 0x2C=0x08 (DC-creep cure), analog rails held up once. Updates run
    // with activate 0x0C (mode-2 select, rails held) — never 0xFC/0x1C, which
    // reload the OTP LUT and discard the RAM one.
    bool fastWaveformArmed = false;
    bool fastDiffEnabled = false; // differential path on partial refreshes
    // Per-move serial diagnostics (VS dump + W->B/B->W popcount) in the
    // differential. Costly at 80 MHz (5000 popcounts + UART); gameplay loops
    // turn it off, the FastWave test loop keeps it on.
    bool fastDiagEnabled = true;
    bool loadFastWaveform();   // arm; throws the weak first update away
    uint32_t fastUpdate();     // drive with the real LUT; returns busy us
    uint32_t fastUpdateNull(); // null LUT: drives nothing, busy measurable

    // --- Top-up ghost fix (port of Fastwave inkvideo_154 topup_mask_build) ---
    // Instead of RAM2 = previous frame (which leaves a pixel that changed but
    // did not complete "unchanged" forever -> grey ghost trail), RAM2 = NEW ^
    // mask re-drives every pixel that changed within the last topupBb/topupWw
    // frames, then lets it age out. Costs no extra waveform time. Off by
    // default; the FastWave test option turns it on. Sokoban uses it too (v1.22.22).
    bool     fastTopUpEnabled = false;
    uint8_t  topupBb = 0;      // black top-up depth (frames of change history)
    uint8_t  topupWw = 0;      // white top-up depth (frames of change history)
    bool     topupReady() const { return _topupAllocated; }
    // Clear the change-history ring so a fresh game entry starts with no stale
    // re-drive history from a previous FastWave session.
    void     resetTopUp();

    // Restore the panel to its POR analog state after a FastWave differential.
    // The fast waveform writes VSH1/VSL at headroom (0x4B/0x3A vs POR 0x41/0x32)
    // and EOPT 0x07 (keep-pixel-voltage); the 0x12 soft reset does not restore
    // those analog registers, so without this the next full refresh runs on
    // over-driven rails and the whites creep grey over time. Rewrites 0x04
    // (POR voltages), 0x2C (POR VCOM 0x08) and EOPT to the discharge default.
    void     restorePORVoltages();

    // Rebuild the RAM LUT at a new drive_tp and rewrite 0x32 (voltages in 0x04
    // are untouched). Takes effect on the next differential. Used by the
    // FastWave test to sweep drive frames vs busy/contrast.
    void setFastDrive(uint8_t drive_tp);
    uint8_t fastDrive() const { return _fastDriveTp; }

    // FastWave tuning knobs (FastWave tuning app). settle/reset/fr rebuild the
    // RAM LUT like setFastDrive; they take effect on the next differential.
    // topupBb/topupWw/fastDoubleDrive are differential-side (no LUT rewrite).
    void setFastSettle(uint8_t settle_tp);
    void setFastReset(uint8_t reset_tp);
    void setFastFr(uint8_t fr);
    uint8_t fastSettle() const { return _fastSettleTp; }
    uint8_t fastReset() const { return _fastResetTp; }
    uint8_t fastFr() const { return _fastFr; }
    // Frames the armed LUT will run (timing law decode); 0 = bad order.
    uint16_t fastFrames() const;

    // Diagnostic: swap the two changing-class blocks (blk_black <-> blk_white)
    // and rewrite the LUT at the current drive_tp. Settles whether this SSD1681
    // indexes transition classes the other way round vs the SSD1683 convention
    // (trail empties -> swapped order; nothing changes -> order right). The
    // differential shadow is untouched: classification is the controller's, the
    // LUT only decides which table a class reads. FastWave triple chord toggles.
    void setFastBlockOrder(bool swap);
    bool fastBlockSwapped() const { return _fastBlockSwap; }

    // Diagnostic: run the same differential twice (two 0x0C activates, same
    // planes, same LUT). Distinguishes an incomplete white drive (trail empties
    // on pass 2) from a classification fault (nothing changes). Test only;
    // costs one extra waveform per move.
    bool fastDoubleDrive = false;
  private:
    static const uint8_t  TOPUP_RING   = 12;                // change-map slots
    static const uint16_t PLANE_BYTES = WIDTH * HEIGHT / 8; // 5000
    uint8_t *_topupRing    = nullptr; // TOPUP_RING * PLANE_BYTES (SRAM)
    uint8_t *_topupMask    = nullptr; // result mask (bb_mask)
    uint8_t *_topupScratch = nullptr; // hist_or accumulator (trail_mask)
    uint8_t  _topupPos     = 0;
    bool     _topupAllocated = false;
    uint8_t  _fastDriveTp = 10; // current drive_tp (FastWave sweep)
    uint8_t  _fastSettleTp = 1; // current settle_tp (VSS hold frames)
    uint8_t  _fastResetTp = 0;  // current reset_tp (opposite kick; 0 = none)
    uint8_t  _fastFr = WV_FR_100; // current frame-rate code
    bool     _fastBlockSwap = false; // diagnostic: LUT blocks 2/3 exchanged
    void _rebuildFastLut(); // rebuild from the four knobs + block order, rewrite 0x32

    bool     _topupAlloc();
    void     _topupPush(const uint8_t *cur, const uint8_t *prev); // hist_push
    void     _topupOr(uint8_t *dst, uint8_t n);                   // hist_or
    void     _topupBuild(const uint8_t *cur);                     // topup_mask_build
    void     _writePlaneMasked(uint8_t command, const uint8_t *fb, const uint8_t *mask); // mask may be null
    void     _captureNewFrame(const uint8_t *bitmap); // store frame in controller encoding (invertOutput applied)
    uint8_t  _frameFillValue() const;                 // shadow fill matching invertOutput
    void _writeScreenBuffer(uint8_t command, uint8_t value);
    void _writeImage(uint8_t command, const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void _writeImagePart(uint8_t command, const uint8_t bitmap[], int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                         int16_t x, int16_t y, int16_t w, int16_t h, bool invert = false, bool mirror_y = false, bool pgm = false);
    void _setPartialRamArea(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
    void _PowerOn();
    void _PowerOff();
    void _InitDisplay();
    void _Init_Full();
    void _Init_Part();
    void _Update_Full();
    void _Update_Part();

    void _transferCommand(uint8_t command);

    uint8_t _fastLut[WAVE1681_BYTES];
    // Differential shadow: what the glass currently shows (_prevFrame) and the
    // frame just captured from a full-screen writeImage (_newFrame). GxEPD2_BW
    // keeps its frame buffer private, so the writeImage override is the clean
    // way to see the frame without touching the vendored lib.
    uint8_t _prevFrame[WIDTH * HEIGHT / 8];
    uint8_t _newFrame[WIDTH * HEIGHT / 8];
    bool _fastDiffUsed = false; // a differential ran this cycle: writeImageAgain no-ops
    void _fastWriteLut(const uint8_t *lut);
    void _fastDifferential();
    uint32_t _fastUpdateActivate(uint8_t seq22, uint32_t timeout_ms);
};
