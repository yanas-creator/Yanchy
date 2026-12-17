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

#include "Display.h"
#include "esp_heap_caps.h" // heap_caps_malloc / MALLOC_CAP_INTERNAL (top-up SRAM)

WatchyDisplay::WatchyDisplay(int16_t cs, int16_t dc, int16_t rst, int16_t busy) :
  GxEPD2_EPD(cs, dc, rst, busy, HIGH, 10000000, WIDTH, HEIGHT, panel, hasColor, hasPartialUpdate, hasFastPartialUpdate)
{
  selectSPI(SPI, SPISettings(20000000, MSBFIRST, SPI_MODE0)); // Set SPI to 20Mhz (default is 4Mhz)
}

void WatchyDisplay::clearScreen(uint8_t value)
{
  writeScreenBuffer(value);
  refresh(true);
  writeScreenBufferAgain(value);
}

void WatchyDisplay::writeScreenBuffer(uint8_t value)
{
  if (!_using_partial_mode) _Init_Part();
  if (_initial_write) _writeScreenBuffer(0x26, value); // set previous
  _writeScreenBuffer(0x24, value); // set current
  _initial_write = false; // initial full screen buffer clean done
  // The differential shadow must reflect this clear, not a stale frame. When
  // armed, sync both planes to the cleared pattern (invertOutput applied) so a
  // later differential classifies against what the controller RAM really holds.
  if (fastWaveformArmed)
  {
    uint8_t v = invertOutput ? uint8_t(~value) : value;
    memset(_prevFrame, v, sizeof(_prevFrame));
    memset(_newFrame, v, sizeof(_newFrame));
  }
}

void WatchyDisplay::writeScreenBufferAgain(uint8_t value)
{
  if (!_using_partial_mode) _Init_Part();
  _writeScreenBuffer(0x24, value); // set current
}

void WatchyDisplay::_writeScreenBuffer(uint8_t command, uint8_t value)
{
  if (invertOutput) value = ~value; // keep the global-clear consistent with the negative mode
  _startTransfer();
  _transferCommand(command);
  for (uint32_t i = 0; i < uint32_t(WIDTH) * uint32_t(HEIGHT) / 8; i++)
  {
    _transfer(value);
  }
  _endTransfer();
}

void WatchyDisplay::writeImage(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  _writeImage(0x24, bitmap, x, y, w, h, invert, mirror_y, pgm);
  // Capture full-frame writes as the new-frame shadow AFTER _writeImage: when
  // _initial_write is set, _writeImage calls writeScreenBuffer() which syncs the
  // shadow to the clear; capturing afterwards keeps the real frame authoritative
  // (otherwise the clear would clobber the shadow and the first differential
  // would ghost the intro frame). GxEPD2_BW's frame buffer is private, so this
  // override is the only clean way to see the frame. The shadow stores raw bytes;
  // invertOutput is applied inside _writeImage on the way to 0x24, so the
  // shadow must store the same controller encoding or the differential
  // classifies every pixel as changed (see _captureNewFrame).
  if (fastWaveformArmed && x == 0 && y == 0 && w == int16_t(WIDTH) && h == int16_t(HEIGHT))
    _captureNewFrame(bitmap);
}

void WatchyDisplay::writeImageForFullRefresh(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  _writeImage(0x26, bitmap, x, y, w, h, invert, mirror_y, pgm);
  _writeImage(0x24, bitmap, x, y, w, h, invert, mirror_y, pgm);
  // Same capture as writeImage, after the writes (see writeImage comment).
  if (fastWaveformArmed && x == 0 && y == 0 && w == int16_t(WIDTH) && h == int16_t(HEIGHT))
    _captureNewFrame(bitmap);
}

void WatchyDisplay::writeImageAgain(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  // The differential path already left both planes correct; the OTP fast-partial
  // re-write is redundant (and would clobber the 0x26 previous plane).
  if (_fastDiffUsed) return;
  _writeImage(0x24, bitmap, x, y, w, h, invert, mirror_y, pgm);
}

// Store a frame in controller encoding: invertOutput complements every byte,
// exactly as _writeImage does on the way to 0x24, so the shadow, RAM1 and both
// 0x26 writes classify against the same encoding. The top-up mask stays built
// from the raw plane (black = bit 0), as in the reference.
void WatchyDisplay::_captureNewFrame(const uint8_t *bitmap)
{
  if (invertOutput)
  {
    for (uint32_t i = 0; i < PLANE_BYTES; i++) _newFrame[i] = uint8_t(~bitmap[i]);
  }
  else
  {
    memcpy(_newFrame, bitmap, PLANE_BYTES);
  }
}

// Shadow fill value matching the current invertOutput (white glass = 0xFF raw,
// 0x00 when the output is inverted).
uint8_t WatchyDisplay::_frameFillValue() const
{
  return invertOutput ? uint8_t(0x00) : uint8_t(0xFF);
}

void WatchyDisplay::_writeImage(uint8_t command, const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  if (_initial_write) writeScreenBuffer(); // initial full screen buffer clean
#if defined(ESP8266) || defined(ESP32)
  yield(); // avoid wdt
#endif
  int16_t wb = (w + 7) / 8; // width bytes, bitmaps are padded
  x -= x % 8; // byte boundary
  w = wb * 8; // byte boundary
  int16_t x1 = x < 0 ? 0 : x; // limit
  int16_t y1 = y < 0 ? 0 : y; // limit
  int16_t w1 = x + w < int16_t(WIDTH) ? w : int16_t(WIDTH) - x; // limit
  int16_t h1 = y + h < int16_t(HEIGHT) ? h : int16_t(HEIGHT) - y; // limit
  int16_t dx = x1 - x;
  int16_t dy = y1 - y;
  w1 -= dx;
  h1 -= dy;
  if ((w1 <= 0) || (h1 <= 0)) return;
  if (!_using_partial_mode) _Init_Part();
  _setPartialRamArea(x1, y1, w1, h1);
  _startTransfer();
  _transferCommand(command);
  for (int16_t i = 0; i < h1; i++)
  {
    for (int16_t j = 0; j < w1 / 8; j++)
    {
      uint8_t data;
      // use wb, h of bitmap for index!
      int16_t idx = mirror_y ? j + dx / 8 + ((h - 1 - (i + dy))) * wb : j + dx / 8 + (i + dy) * wb;
      if (pgm)
      {
#if defined(__AVR) || defined(ESP8266) || defined(ESP32)
        data = pgm_read_byte(&bitmap[idx]);
#else
        data = bitmap[idx];
#endif
      }
      else
      {
        data = bitmap[idx];
      }
      if (invert || invertOutput) data = ~data;
      _transfer(data);
    }
  }
  _endTransfer();
#if defined(ESP8266) || defined(ESP32)
  yield(); // avoid wdt
#endif
}

void WatchyDisplay::writeImagePart(const uint8_t bitmap[], int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                                    int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  _writeImagePart(0x24, bitmap, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
}

void WatchyDisplay::writeImagePartAgain(const uint8_t bitmap[], int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
    int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  _writeImagePart(0x24, bitmap, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
}

void WatchyDisplay::_writeImagePart(uint8_t command, const uint8_t bitmap[], int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                                     int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  if (_initial_write) writeScreenBuffer(); // initial full screen buffer clean
#if defined(ESP8266) || defined(ESP32)
  yield(); // avoid wdt
#endif
  if ((w_bitmap < 0) || (h_bitmap < 0) || (w < 0) || (h < 0)) return;
  if ((x_part < 0) || (x_part >= w_bitmap)) return;
  if ((y_part < 0) || (y_part >= h_bitmap)) return;
  int16_t wb_bitmap = (w_bitmap + 7) / 8; // width bytes, bitmaps are padded
  x_part -= x_part % 8; // byte boundary
  w = w_bitmap - x_part < w ? w_bitmap - x_part : w; // limit
  h = h_bitmap - y_part < h ? h_bitmap - y_part : h; // limit
  x -= x % 8; // byte boundary
  w = 8 * ((w + 7) / 8); // byte boundary, bitmaps are padded
  int16_t x1 = x < 0 ? 0 : x; // limit
  int16_t y1 = y < 0 ? 0 : y; // limit
  int16_t w1 = x + w < int16_t(WIDTH) ? w : int16_t(WIDTH) - x; // limit
  int16_t h1 = y + h < int16_t(HEIGHT) ? h : int16_t(HEIGHT) - y; // limit
  int16_t dx = x1 - x;
  int16_t dy = y1 - y;
  w1 -= dx;
  h1 -= dy;
  if ((w1 <= 0) || (h1 <= 0)) return;
  if (!_using_partial_mode) _Init_Part();
  _setPartialRamArea(x1, y1, w1, h1);
  _startTransfer();
  _transferCommand(command);
  for (int16_t i = 0; i < h1; i++)
  {
    for (int16_t j = 0; j < w1 / 8; j++)
    {
      uint8_t data;
      // use wb_bitmap, h_bitmap of bitmap for index!
      int16_t idx = mirror_y ? x_part / 8 + j + dx / 8 + ((h_bitmap - 1 - (y_part + i + dy))) * wb_bitmap : x_part / 8 + j + dx / 8 + (y_part + i + dy) * wb_bitmap;
      if (pgm)
      {
#if defined(__AVR) || defined(ESP8266) || defined(ESP32)
        data = pgm_read_byte(&bitmap[idx]);
#else
        data = bitmap[idx];
#endif
      }
      else
      {
        data = bitmap[idx];
      }
      if (invert || invertOutput) data = ~data;
      _transfer(data);
    }
  }
  _endTransfer();
#if defined(ESP8266) || defined(ESP32)
  yield(); // avoid wdt
#endif
}

void WatchyDisplay::writeImage(const uint8_t* black, const uint8_t* color, int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  if (black)
  {
    writeImage(black, x, y, w, h, invert, mirror_y, pgm);
  }
}

void WatchyDisplay::writeImagePart(const uint8_t* black, const uint8_t* color, int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                                    int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  if (black)
  {
    writeImagePart(black, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
  }
}

void WatchyDisplay::writeNative(const uint8_t* data1, const uint8_t* data2, int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  if (data1)
  {
    writeImage(data1, x, y, w, h, invert, mirror_y, pgm);
  }
}

void WatchyDisplay::drawImage(const uint8_t bitmap[], int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  writeImage(bitmap, x, y, w, h, invert, mirror_y, pgm);
  refresh(x, y, w, h);
  writeImageAgain(bitmap, x, y, w, h, invert, mirror_y, pgm);
}

void WatchyDisplay::drawImagePart(const uint8_t bitmap[], int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                                   int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  writeImagePart(bitmap, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
  refresh(x, y, w, h);
  writeImagePartAgain(bitmap, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
}

void WatchyDisplay::drawImage(const uint8_t* black, const uint8_t* color, int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  if (black)
  {
    drawImage(black, x, y, w, h, invert, mirror_y, pgm);
  }
}

void WatchyDisplay::drawImagePart(const uint8_t* black, const uint8_t* color, int16_t x_part, int16_t y_part, int16_t w_bitmap, int16_t h_bitmap,
                                   int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  if (black)
  {
    drawImagePart(black, x_part, y_part, w_bitmap, h_bitmap, x, y, w, h, invert, mirror_y, pgm);
  }
}

void WatchyDisplay::drawNative(const uint8_t* data1, const uint8_t* data2, int16_t x, int16_t y, int16_t w, int16_t h, bool invert, bool mirror_y, bool pgm)
{
  if (data1)
  {
    drawImage(data1, x, y, w, h, invert, mirror_y, pgm);
  }
}

void WatchyDisplay::refresh(bool partial_update_mode)
{
  if (partial_update_mode)
  {
    if (fastDiffEnabled && fastWaveformArmed)
    {
      _fastDifferential();
      return;
    }
    refresh(0, 0, WIDTH, HEIGHT);
    // The OTP partial also displayed the captured frame: keep the shadow in
    // sync so the first differential classifies against what the glass shows.
    if (fastWaveformArmed) memcpy(_prevFrame, _newFrame, sizeof(_prevFrame));
  }
  else
  {
    // Always reset to a clean full-refresh state: the fast differential leaves
    // the controller in a fast-waveform state (RAM LUT + EOPT 0x07 keep-pixel-
    // voltage), and a bare _Update_Full() does not discharge it, so a trace can
    // remain after a game/Bubble exit. _Init_Full() soft-resets (0x12) and
    // re-loads the OTP LUT (_PowerOn 0xF8), clearing that state.
    // Force a re-power-on: the differential leaves _power_is_on true, so a bare
    // _Init_Full() would skip _PowerOn (0xF8) and leave the rails/VCOM in the
    // fast state, which drifts (whites greying over time). Clearing the flag
    // makes _PowerOn reload the OTP waveform and balanced rails.
    _power_is_on = false;
    // Hard reset (RST pulse) before the soft-reset init: the fast differential
    // leaves the controller in a state the 0x12 soft reset does not fully clear,
    // so pulse RST to bring it back to a true power-on state before reloading.
    _reset();
    _Init_Full();
    // Restore the POR analog state before the full refresh: the differential
    // leaves VSH1/VSL at headroom and EOPT 0x07, which the soft reset does not
    // clear, so without this the full refresh over-drives the glass and the
    // whites creep grey over time.
    restorePORVoltages();
    _Update_Full();
    // Discharge the glass after the full refresh: the fast differential leaves
    // pixels mid-transition (EOPT 0x07 keeps the pixel voltage, no discharge
    // scan), and the 0xF4 full refresh drives them to the new value but does
    // not release the residual charge. Without a discharge the mi-driven pixels
    // slowly revert to their old state (ghosting: previous screens reappear
    // after ~1 min, FastWave only). _PowerOff() (0x83) ramps the rails down and
    // discharges the panel, clearing the residual charge. A second full refresh
    // after the power-off re-drives the glass with the OTP LUT, ensuring the
    // pixels are fully settled to their new value.
    _PowerOff();
    _Init_Full();
    restorePORVoltages();
    _Update_Full();
    _initial_refresh = false; // initial full update done
    // A full refresh displays the captured frame; keep the shadow in sync so a
    // later differential classifies against what the glass really shows.
    if (fastWaveformArmed) memcpy(_prevFrame, _newFrame, sizeof(_prevFrame));
  }
}

void WatchyDisplay::refresh(int16_t x, int16_t y, int16_t w, int16_t h)
{
  if (_initial_refresh) return refresh(false); // initial update needs be full update
  // intersection with screen
  int16_t w1 = x < 0 ? w + x : w; // reduce
  int16_t h1 = y < 0 ? h + y : h; // reduce
  int16_t x1 = x < 0 ? 0 : x; // limit
  int16_t y1 = y < 0 ? 0 : y; // limit
  w1 = x1 + w1 < int16_t(WIDTH) ? w1 : int16_t(WIDTH) - x1; // limit
  h1 = y1 + h1 < int16_t(HEIGHT) ? h1 : int16_t(HEIGHT) - y1; // limit
  if ((w1 <= 0) || (h1 <= 0)) return; 
  // make x1, w1 multiple of 8
  w1 += x1 % 8;
  if (w1 % 8 > 0) w1 += 8 - w1 % 8;
  x1 -= x1 % 8;
  if (!_using_partial_mode) _Init_Part();
  _setPartialRamArea(x1, y1, w1, h1);
  _Update_Part();
}

void WatchyDisplay::powerOff()
{
  _PowerOff();
}

void WatchyDisplay::hibernate()
{
  //_PowerOff(); // Not needed before entering deep sleep
  if (_rst >= 0)
  {
    _writeCommand(0x10); // deep sleep mode
    _writeData(0x1);     // enter deep sleep
    _hibernating = true;
  }
}

void WatchyDisplay::_setPartialRamArea(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
  _startTransfer();
  _transferCommand(0x11); // set ram entry mode
  _transfer(0x03);    // x increase, y increase : normal mode
  _transferCommand(0x44);
  _transfer(x / 8);
  _transfer((x + w - 1) / 8);
  _transferCommand(0x45);
  _transfer(y % 256);
  _transfer(y / 256);
  _transfer((y + h - 1) % 256);
  _transfer((y + h - 1) / 256);
  _transferCommand(0x4e);
  _transfer(x / 8);
  _transferCommand(0x4f);
  _transfer(y % 256);
  _transfer(y / 256);
  _endTransfer();
}

void WatchyDisplay::_PowerOn()
{
  if (!_power_is_on)
  {
    _startTransfer();
    _transferCommand(0x22);
    _transfer(0xf8);
    _transferCommand(0x20);
    _endTransfer();
    _waitWhileBusy("_PowerOn", power_on_time);
  }
  _power_is_on = true;
}

void WatchyDisplay::_PowerOff()
{
  if (_power_is_on)
  {
    _startTransfer();
    _transferCommand(0x22);
    _transfer(0x83);
    _transferCommand(0x20);
    _endTransfer();
    _waitWhileBusy("_PowerOff", power_off_time);
  }
  _power_is_on = false;
  _using_partial_mode = false;
}

void WatchyDisplay::_InitDisplay()
{
  if (_hibernating) _reset();
  _writeCommand(0x12); // soft reset
  _waitWhileBusy("_SoftReset", 10); // 10ms max according to specs

  _startTransfer();
  _transferCommand(0x01); // Driver output control
  _transfer(0xC7);
  _transfer(0x00);
  _transfer(0x00);
  _transferCommand(0x3C); // BorderWavefrom
  _transfer(darkBorder ? 0x02 : 0x05);
  _transferCommand(0x18); // Read built-in temperature sensor
  _transfer(0x80);
  _endTransfer();

  _setPartialRamArea(0, 0, WIDTH, HEIGHT);
}

void WatchyDisplay::_Init_Full()
{
  _InitDisplay();
  _PowerOn();
  _using_partial_mode = false;
}

void WatchyDisplay::_Init_Part()
{
  _InitDisplay();
  _PowerOn();
  _using_partial_mode = true;
}

void WatchyDisplay::_Update_Full()
{
  _startTransfer();
  _transferCommand(0x22);
  _transfer(0xf4);
  _transferCommand(0x20);
  _endTransfer();
  _waitWhileBusy("_Update_Full", full_refresh_time);
}

void WatchyDisplay::_Update_Part()
{
  _startTransfer();
  _transferCommand(0x22);
  //_transfer(0xcc); // skip temperature load (-5ms)
  _transfer(0xfc);
  _transferCommand(0x20);
  _endTransfer();
  _waitWhileBusy("_Update_Part", partial_refresh_time);
}

void WatchyDisplay::_transferCommand(uint8_t value)
{
  if (_dc >= 0) digitalWrite(_dc, LOW);
  SPI.transfer(value);
  if (_dc >= 0) digitalWrite(_dc, HIGH);
}

// --- Fast custom waveform (Fastwave port) ----------------------------------

void WatchyDisplay::_fastWriteLut(const uint8_t *lut)
{
  _writeCommand(0x32);
  _writeData(lut, WAVE1681_BYTES);
}

// Rebuild the RAM LUT from the four tuning knobs (drive/settle/reset/fr) and
// the block order, then rewrite 0x32. The voltages live in the 0x04 register
// (set once at arm time), so they are untouched; only the TP/VS levels in the
// LUT change. Takes effect on the next differential.
void WatchyDisplay::_rebuildFastLut()
{
  Wave1681 w;
  wave1681_defaults(&w);
  w.drive_tp  = _fastDriveTp;
  w.settle_tp = _fastSettleTp;
  w.reset_tp  = _fastResetTp;
  w.fr        = _fastFr;
  if (_fastBlockSwap)
  {
    const uint8_t t = w.blk_black;
    w.blk_black = w.blk_white;
    w.blk_white = t;
  }
  wave1681_build(_fastLut, &w);
  _fastWriteLut(_fastLut);
}

// Rebuild the RAM LUT at a new drive_tp and rewrite 0x32. Used by the FastWave
// tuning app to sweep drive frames vs busy/contrast.
void WatchyDisplay::setFastDrive(uint8_t drive_tp)
{
  if (!fastWaveformArmed) return;
  if (drive_tp < 1) drive_tp = 1;
  if (drive_tp > 20) drive_tp = 20;
  _fastDriveTp = drive_tp;
  _rebuildFastLut();
  Serial.printf("Fast drive set to %u frames\r\n", (unsigned)drive_tp);
}

// Settle (VSS hold) frames. Rebuilds the LUT; takes effect next differential.
void WatchyDisplay::setFastSettle(uint8_t settle_tp)
{
  if (!fastWaveformArmed) return;
  if (settle_tp > 4) settle_tp = 4;
  _fastSettleTp = settle_tp;
  _rebuildFastLut();
  Serial.printf("Fast settle set to %u frames\r\n", (unsigned)settle_tp);
}

// Reset (opposite-polarity kick) frames. Must stay 0 with trail chasing: a
// re-driven pixel replays the kick as a dark flash on already-clean pixels.
void WatchyDisplay::setFastReset(uint8_t reset_tp)
{
  if (!fastWaveformArmed) return;
  if (reset_tp > 3) reset_tp = 3;
  _fastResetTp = reset_tp;
  _rebuildFastLut();
  Serial.printf("Fast reset set to %u frames\r\n", (unsigned)reset_tp);
}

// Frame-rate code. Rebuilds the LUT; takes effect next differential.
void WatchyDisplay::setFastFr(uint8_t fr)
{
  if (!fastWaveformArmed) return;
  if (!wv_fr_valid(fr)) return;
  _fastFr = fr;
  _rebuildFastLut();
  Serial.printf("Fast fr set to 0x%02X\r\n", (unsigned)fr);
}

// Frames the armed LUT will run (timing-law decode). 0 = bad order.
uint16_t WatchyDisplay::fastFrames() const
{
  return wave1681_frames(_fastLut, WAVE1681_ORDER_TP_FIRST);
}

// Diagnostic: swap the two changing-class blocks and rewrite the LUT. The
// reference measured block order 2 = BW / 3 = WB on this controller family,
// but the residual black trail at the sprite's old position does not clear
// however many to_white frames run, with RAM1/RAM2 verified correct — so
// settle it on this glass: trail empties with the blocks swapped -> SSD1681
// indexes the classes the other way round; nothing changes -> order right and
// the fault is elsewhere (VSH1/VCOM or VS shape). Rebuilds at the current
// knobs; the differential shadow is untouched.
void WatchyDisplay::setFastBlockOrder(bool swap)
{
  if (!fastWaveformArmed) return;
  _fastBlockSwap = swap;
  _rebuildFastLut();
  Serial.printf("Fast LUT blocks %s\r\n", swap ? "SWAPPED (diag)" : "normal");
}

uint32_t WatchyDisplay::_fastUpdateActivate(uint8_t seq22, uint32_t timeout_ms)
{
  _startTransfer();
  _transferCommand(0x22);
  _transfer(seq22);
  _transferCommand(0x20);
  _endTransfer();
  // Microsecond-resolved busy wait: _waitWhileBusy returns nothing and adds
  // 1 ms of margin. BUSY is high while the panel drives (busy_level HIGH).
  const uint32_t start = micros();
  const uint32_t limit = timeout_ms * 1000UL;
  while (digitalRead(_busy) == _busy_level)
  {
    if (micros() - start > limit) break;
    yield(); // avoid wdt
  }
  return micros() - start;
}

bool WatchyDisplay::loadFastWaveform()
{
  if (fastWaveformArmed) return true;

  // MATCH THE WORKING REFERENCE EXACTLY: fr 100 Hz (10.08 ms, longer pulse
  // whitens better than fr 125), drive 5, settle 1, POR rails. The reference
  // whitens with these; the Yanchy was using fr 125 + drive 14-20 (over-drive).
  Wave1681 w;
  wave1681_defaults(&w);   // sets fr=FR_100, drive=5, settle=1, vsh1=0x41, vcom=0x08
  w.fr = WV_FR_100;
  // The white drive (VSH1) lands short on this glass at drive 3-5 — the trail
  // at the sprite's old position stays grey and WW top-up makes it worse (weak
  // drive re-driven = grey). The black drive is compensated by the BB top-up,
  // the white one is not, so buy the white impulse with global drive frames.
  // Visually validated config (FastWave tuning, F8): drive 8 + settle 0 = 8
  // frames ≈ 121 ms busy, cleanest ghosting. Less over-drive than the old
  // 10/1 while still whitening cleanly on this glass.
  w.drive_tp = 8;
  w.settle_tp = 0;
  w.vsh1 = 0x4B; // +17 V
  w.vsl  = 0x3A; // -17 V — balance the black drive (was -15 V, disk greys/ovalises)
  wave1681_build(_fastLut, &w);
  // Keep the tuning knobs in sync with the armed LUT so the FastWave tuning
  // app starts from the validated config and setFast*/setFastBlockOrder rebuild
  // from these values.
  _fastDriveTp  = w.drive_tp;
  _fastSettleTp = w.settle_tp;
  _fastResetTp  = w.reset_tp;
  _fastFr       = w.fr;

  // EOPT 0x07: keep pixel voltage, no discharge scan (reference uses 0x07).
  _writeCommand(0x3F);
  _writeData((uint8_t)0x07);

  // RAM option 0x21 = 0x00 (no bypass/inverse on either plane), like the
  // reference's EPD_SetRamOption(RAM_NORMAL, RAM_NORMAL) before every frame.
  // POR is already 0x00 and nothing else writes it, but state it explicitly.
  _writeCommand(0x21);
  _writeData((uint8_t)0x00);
  _writeData((uint8_t)0x00);

  // Voltages: VSH1/VSH2/VSL at POR values (0x04 is one three-byte register,
  // all three go together), VCOM -0.2 V to cure DC creep. VGH (0x03) stays
  // at POR.
  _writeCommand(0x04);
  _writeData(w.vsh1);
  _writeData(w.vsh2);
  _writeData(w.vsl);
  _writeCommand(0x2C);
  _writeData(w.vcom);
  // Log the exact voltage bytes written: the white-drive isolation test's next
  // lever is verifying the 0x04 POR value landed, so the monitor must show what
  // was actually sent (POR: VSH1 0x41 / VSH2 0xA8 / VSL 0x32; headroom 0x4B/0x3A).
  Serial.printf("Fast voltages written: 0x04 = %02X %02X %02X, 0x2C = %02X\r\n",
                w.vsh1, w.vsh2, w.vsl, w.vcom);

  // Custom RAM LUT. Written before any activate byte carrying b4
  // (0xFC/0x1C reload the OTP LUT and discard it).
  _fastWriteLut(_fastLut);

  // Hold the analog rails up ONCE. Per-update rail ramp costs +91 ms up and
  // +141 ms down. 0xC0 = clock on + analog on; 0x20 starts the sequence.
  _writeCommand(0x22);
  _writeData((uint8_t)0xC0);
  _writeCommand(0x20);
  _waitWhileBusy("_FastRailsUp", 2000);

  // NOTE: a throwaway null-LUT update was removed here. It was meant to let
  // VCOM/EOPT take effect, but its 0x0C activate (with no field) appears to
  // lock the controller onto its OTP LUT, so the real RAM LUT written after it
  // was ignored and every update ran the fixed ~324 ms OTP sequence instead of
  // the drive-sized RAM LUT. Without the throwaway the RAM LUT is honoured.
  _fastWriteLut(_fastLut);

  // Reset the differential shadow: nothing has been captured yet. The caller
  // arms capture before the next full-screen write, which seeds the shadow.
  // Fill in controller encoding (invertOutput applied), like _captureNewFrame.
  const uint8_t fill = _frameFillValue();
  memset(_prevFrame, fill, sizeof(_prevFrame));
  memset(_newFrame, fill, sizeof(_newFrame));
  _fastDiffUsed = false;

  fastWaveformArmed = true;
  return true;
}

uint32_t WatchyDisplay::fastUpdate()
{
  if (!fastWaveformArmed) return 0;
  // 0x0C: b3 (load LUT mode 2) + b2 (display), rails already up. Must NOT carry
  // b4 (load LUT mode 1 / OTP reload), which would discard the RAM LUT.
  return _fastUpdateActivate(0x0C, 2000);
}

// --- Top-up ghost fix (port of Fastwave inkvideo_154 topup_mask_build) ------
// SRAM only: the ESP32-D0WDQ6 on the Watchy has no PSRAM, so the reference's
// MALLOC_CAP_SPIRAM allocation is replaced by internal SRAM. Allocated lazily
// on first top-up use; on failure the caller falls back to the plain shadow
// differential (no top-up), so a tight heap degrades gracefully.
bool WatchyDisplay::_topupAlloc()
{
  if (_topupAllocated) return true;
  _topupRing    = (uint8_t *)heap_caps_malloc(TOPUP_RING * PLANE_BYTES, MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
  _topupMask    = (uint8_t *)heap_caps_malloc(PLANE_BYTES, MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
  _topupScratch = (uint8_t *)heap_caps_malloc(PLANE_BYTES, MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
  if (!_topupRing || !_topupMask || !_topupScratch)
  {
    Serial.printf("Top-up alloc failed (ring %p mask %p scr %p) — plain differential\r\n",
                  _topupRing, _topupMask, _topupScratch);
    return false;
  }
  memset(_topupRing, 0, TOPUP_RING * PLANE_BYTES);
  _topupPos = 0;
  _topupAllocated = true;
  Serial.printf("Top-up ready: ring %u slots x %u B + 2 masks = %u B SRAM\r\n",
                (unsigned)TOPUP_RING, (unsigned)PLANE_BYTES,
                (unsigned)(TOPUP_RING * PLANE_BYTES + 2 * PLANE_BYTES));
  return true;
}

// Clear the change-history ring (fresh game entry: no stale re-drive history
// from a previous FastWave session). No-op if the ring was never allocated —
// _topupAlloc memsets it on first use anyway.
void WatchyDisplay::resetTopUp()
{
  if (_topupAllocated && _topupRing)
  {
    memset(_topupRing, 0, TOPUP_RING * PLANE_BYTES);
    _topupPos = 0;
  }
}

// Restore the panel to its POR analog state after a FastWave differential. The
// fast waveform drives VSH1/VSL at headroom (0x4B/0x3A vs POR 0x41/0x32) and
// sets EOPT 0x07 (keep-pixel-voltage, no discharge). The 0x12 soft reset does
// NOT restore these analog/OPT registers, so a full refresh right after a
// differential runs on over-driven rails with no discharge scan, and the whites
// creep grey over time. Rewriting the POR voltages + VCOM + EOPT here puts the
// panel back in its factory state before the next full refresh.
void WatchyDisplay::restorePORVoltages()
{
  // POR voltages: VSH1 0x41 (+15 V), VSH2 0xA8, VSL 0x32 (-15 V).
  _writeCommand(0x04);
  _writeData((uint8_t)0x41);
  _writeData((uint8_t)0xA8);
  _writeData((uint8_t)0x32);
  // POR VCOM 0x08 (0x00 is not a defined value; the register starts at 0x08).
  _writeCommand(0x2C);
  _writeData((uint8_t)0x08);
  // EOPT back to the discharge default (full discharge scan) instead of the
  // differential's 0x07 keep-pixel-voltage.
  _writeCommand(0x3F);
  _writeData((uint8_t)0x00);
}

// Push this frame's change map (cur XOR prev) into the ring slot.
void WatchyDisplay::_topupPush(const uint8_t *cur, const uint8_t *prev)
{
  if (!_topupAllocated) return;
  uint8_t *slot = _topupRing + (uint32_t)_topupPos * PLANE_BYTES;
  for (uint32_t i = 0; i < PLANE_BYTES; i++) slot[i] = cur[i] ^ prev[i];
  _topupPos = (uint8_t)((_topupPos + 1) % TOPUP_RING);
}

// OR the most recent n change maps into dst.
void WatchyDisplay::_topupOr(uint8_t *dst, uint8_t n)
{
  if (!_topupAllocated || !dst) return;
  if (n > TOPUP_RING) n = TOPUP_RING;
  if (n < 1) n = 1;
  memcpy(dst, _topupRing + (uint32_t)((_topupPos + TOPUP_RING - 1) % TOPUP_RING) * PLANE_BYTES, PLANE_BYTES);
  for (uint8_t k = 1; k < n; k++)
  {
    const uint8_t *h = _topupRing + (uint32_t)((_topupPos + TOPUP_RING - 1 - k) % TOPUP_RING) * PLANE_BYTES;
    for (uint32_t i = 0; i < PLANE_BYTES; i++) dst[i] |= h[i];
  }
}

// Top-up mask: pixels that changed within the last topupBb frames and are BLACK
// now (black = 0 in the plane), plus those changed within topupWw frames and
// WHITE now (white = 1). Feeds _writePlaneMasked so those pixels are
// re-classified as changed and re-driven, then age out of the ring.
void WatchyDisplay::_topupBuild(const uint8_t *cur)
{
  if (!_topupAllocated) return;
  memset(_topupMask, 0, PLANE_BYTES);
  if (topupBb)
  {
    _topupOr(_topupScratch, topupBb);
    for (uint32_t i = 0; i < PLANE_BYTES; i++) _topupMask[i] |= _topupScratch[i] & ~cur[i];
  }
  if (topupWw)
  {
    _topupOr(_topupScratch, topupWw);
    for (uint32_t i = 0; i < PLANE_BYTES; i++) _topupMask[i] |= _topupScratch[i] & cur[i];
  }
}

// Full-frame plane write with fb XOR mask per byte (top-up: a masked pixel
// differs between RAM1 and RAM2, so the controller drives it again).
void WatchyDisplay::_writePlaneMasked(uint8_t command, const uint8_t *fb, const uint8_t *mask)
{
  if (!_using_partial_mode) _Init_Part();
  _setPartialRamArea(0, 0, WIDTH, HEIGHT);
  _startTransfer();
  _transferCommand(command);
  for (uint32_t i = 0; i < uint32_t(WIDTH) * uint32_t(HEIGHT) / 8; i++)
    _transfer(mask ? (fb[i] ^ mask[i]) : fb[i]);
  _endTransfer();
}

void WatchyDisplay::_fastDifferential()
{
  // Rails must be up for the 0x0C activate (no b6 ramp). _PowerOn would use
  // 0xF8, which carries b4 and reloads the OTP LUT, discarding the RAM one —
  // so raise them with 0xC0 instead.
  if (!_power_is_on)
  {
    _writeCommand(0x22);
    _writeData((uint8_t)0xC0);
    _writeCommand(0x20);
    _waitWhileBusy("_FastRailsUp", 2000);
    _power_is_on = true;
  }

  bool topup = false;
  if (fastTopUpEnabled && (topupBb || topupWw))
  {
    if (_topupAllocated)
      topup = true;
    else if (_topupAlloc())
      topup = true; // else: fall through to the plain shadow differential
  }

  if (topup)
  {
    // RAM2 = NEW ^ mask: recently-changed pixels are re-driven, then age out.
    _topupPush(_newFrame, _prevFrame);
    _topupBuild(_newFrame);
    _writePlaneMasked(0x26, _newFrame, _topupMask);
  }
  else
  {
    // Previous (displayed) frame to 0x26. Only the two changing classes are
    // driven; unchanged pixels keep their voltage. Written through
    // _writePlaneMasked (null mask) so invertOutput is NOT applied a second
    // time: the shadow already stores the controller encoding.
    _writePlaneMasked(0x26, _prevFrame, nullptr);
  }

  // DIAGNOSTIC: dump the white/black drive blocks and the shadow difference so
  // we can see, on serial, what the controller is actually asked to drive.
  //   - VS bytes: block 2 (BW, ends white) and block 3 (WB, ends black), group 0.
  //   - timing bytes: group 0 [TPA TPB SRAB TPC TPD SRCD RP].
  //   - shadow diff: count of pixels where _prevFrame and _newFrame differ.
  //     For the white-isolation frame this must equal WIDTH*HEIGHT (every pixel
  //     is a BW transition). If it is 0 the shadow lies and nothing classifies
  //     BW; if it is full but the glass stays black the drive itself is at fault.
  // Gated by fastDiagEnabled: gameplay loops skip the 5000-popcount scan and
  // the UART dumps (costly at 80 MHz); the FastWave test loop keeps them on.
  if (fastDiagEnabled)
  {
    const uint8_t *vs = _fastLut;
    Serial.printf("FastLut VS blk2(BW)=%02X blk3(WB)=%02X | TP=[%02X %02X %02X %02X %02X %02X %02X]\r\n",
                  vs[2 * 12 + 0], vs[3 * 12 + 0],
                  _fastLut[60 + 0], _fastLut[60 + 1], _fastLut[60 + 2],
                  _fastLut[60 + 3], _fastLut[60 + 4], _fastLut[60 + 5], _fastLut[60 + 6]);
    uint32_t diffBits = 0, toBlack = 0, toWhite = 0;
    for (uint32_t i = 0; i < sizeof(_prevFrame); i++)
    {
      uint8_t d = _prevFrame[i] ^ _newFrame[i];
      diffBits += (uint32_t)__builtin_popcount(d);
      // Bit convention: 1 = white, 0 = black. W->B = prev white & new black;
      // B->W = prev black & new white. The B->W count is the trail budget:
      // every one of those pixels gets one weak white drive per move.
      toBlack += (uint32_t)__builtin_popcount(_prevFrame[i] & ~_newFrame[i]);
      toWhite += (uint32_t)__builtin_popcount(~_prevFrame[i] & _newFrame[i]);
    }
    Serial.printf("FastDifferential shadow diff: %u / %u pixels differ (W->B %u, B->W %u)\r\n",
                  (unsigned)diffBits, (unsigned)(WIDTH * HEIGHT),
                  (unsigned)toBlack, (unsigned)toWhite);
  }

  // Re-arm the RAM LUT before the activate: any 0x22 carrying a load-LUT bit
  // (or a reset) can restore the LUT to POR, so re-write it every cycle (the
  // reference's arm_wave). 153 bytes is ~60 us, cheaper than a clobbered LUT
  // falling back to the fixed ~324 ms OTP sequence. 0x0C = b3 (load LUT mode 2)
  // + b2 (display); it must NOT carry b4 (load LUT mode 1 / OTP reload).
  _fastWriteLut(_fastLut);
  uint32_t busy_us = _fastUpdateActivate(0x0C, 2000);

  // DIAGNOSTIC: double differential. Same planes, same LUT, two activate
  // passes. The block-order swap test confirmed class order 2=BW/3=WB and
  // normal polarity, yet the BW trail never clears however many to_white frames
  // run — so either the first drive is incomplete (2nd pass finishes it) or the
  // trail pixels are never classified BW at all (2nd pass changes nothing).
  // Trail empties on pass 2 -> incomplete drive; nothing changes -> the pixels
  // are not classified BW (shadow/classification fault). Costs one extra
  // waveform (~150 ms/move) for the test only.
  if (fastDoubleDrive) {
    _fastWriteLut(_fastLut);
    busy_us += _fastUpdateActivate(0x0C, 2000);
  }
  _fastDiffUsed = true; // writeImageAgain becomes a no-op this cycle
  // The glass now shows the new frame: it becomes the shadow for next time.
  memcpy(_prevFrame, _newFrame, sizeof(_prevFrame));
  Serial.printf("Fast differential%s: busy %u us\r\n", topup ? " (top-up)" : "", (unsigned)busy_us);
}

uint32_t WatchyDisplay::fastUpdateNull()
{
  if (!fastWaveformArmed) return 0;
  // Null LUT: every phase at VSS, full time cost, zero field. The image
  // cannot change — proves the timing law on serial with no glass risk.
  uint8_t nullLut[WAVE1681_BYTES];
  wave1681_build_null(nullLut, 1, WV_FR_100, WAVE1681_ORDER_TP_FIRST);
  _fastWriteLut(nullLut);
  const uint32_t busy_us = _fastUpdateActivate(0x0C, 2000);
  _fastWriteLut(_fastLut); // real LUT back for subsequent updates
  return busy_us;
}
