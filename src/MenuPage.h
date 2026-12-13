/*

This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

Yanchy is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Yanchy is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Yanchy. If not, see <http://www.gnu.org/licenses/>.

*/
#ifndef YANCHY_MENUPAGE_H
#define YANCHY_MENUPAGE_H

#include <functional>
#include <memory>
#include <vector>
#include "MenuOptions/AbstractOption.h"

// Lot 4c: lazy registry entry. The option object is created on first access
// (get()) instead of at boot, so options the user never visits cost nothing
// beyond the factory. Menu owns the entries (in a deque, for stable addresses);
// MenuPage only holds pointers into them, mirroring the former raw-pointer
// design.
struct MenuEntry {
    std::function<std::unique_ptr<AbstractOption>()> factory;
    std::unique_ptr<AbstractOption> option;  // null until first get()

    AbstractOption* get() {
        if (!option) option = factory();
        return option.get();
    }
};

struct MenuPage {
    std::vector<MenuEntry*> items;
};

#endif //YANCHY_MENUPAGE_H
