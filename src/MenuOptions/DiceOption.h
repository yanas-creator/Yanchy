#ifndef YANCHY_DICEOPTION_H
#define YANCHY_DICEOPTION_H

#include "AbstractOption.h"
#include <Adafruit_GFX.h>
#include <string>

class DiceOption : public AbstractOption {
public:
    DiceOption();

    std::string getTitle() override;
    std::string getDescription(const StackPage& stackPage) override;
    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override {}

    void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg);

private:
    void drawDiceFace(Adafruit_GFX* display, int x, int y, int size, int value, uint16_t fg);
    
    static int _currentRoll;

    // Roll animation state. Lives within a single wake: the animation runs
    // synchronously in onSelectButtonPressed, so no RTC persistence needed.
    bool _rolling = false;
    int _rollFrame = 0; // die face value shown during the animation
};

#endif //YANCHY_DICEOPTION_H
