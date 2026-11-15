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

    void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected);

private:
    void drawDiceFace(Adafruit_GFX* display, int x, int y, int size, int value);
    
    static int _currentRoll;
};

#endif //YANCHY_DICEOPTION_H
