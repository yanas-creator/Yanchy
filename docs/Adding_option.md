# Adding options/features

Features in TinyWatchy are called options. They're instantiated in the `TinyWatchy.cpp` so you can Dependency Inject anything you need.

## Base AbstractOption interface

Every watchface **has to** extend `AbstractOption` interface.

`AbstractOption` consts of following methods:

- `virtual std::string getTitle() = 0;`: Used to get title of the option. It's supposed to be static. Length is maximum 10 characters.
- `virtual std::string getDescription(const StackPage& stackPage) = 0;`: Used to get description aka actual information/menu from your feature. This is basically all the output you have. Be concise, maximum 20 characters. StackPage contains property selected which you can use.
- `virtual void onNextButtonPressed() = 0;`: Handler for next button press. It won't be called unless your option is selected (if you allow such a thing). You can use it to do whatever you like. Can be submenu, doesn't have to be.
- `virtual void onPrevButtonPressed() = 0;`: As above just button for previous option.
- `virtual bool onSelectButtonPressed(const StackPage& stackPage) = 0;`: Handler for select button. If you return true, `selected` variable that is provided by `StackPage` will be set to true and `next`/`prev`/`back` handlers will activate. You can return false and just execute simple action like it's done in `NTPOption`
- `virtual void onBackButtonPressed() = 0;`: Back button handler. It's called only if your option is selected. The user will go back whether you like it or not but you can use it to return description to normal state or cancel pending operation.

What you do inside them is entirely up to you with limitations, don't draw on the screen, don't interrupt too much.

Simplest example option is `MenuOption.h` which simply displays default option and does nothing. `NTPOption` is bit more complicated executing simple action on select. 

## Enabling option

To add your option to the rest of the firmware you need to register it in
`Menu::buildMenu()` (`src/Menu.cpp`). Since the lot 4b refactor, `Menu` owns
all options through an eager registry (`std::vector<std::unique_ptr<AbstractOption>>`)
built at runtime — there are no typed member options anymore.

1. Include your option header in `Menu.cpp` (guarded by your feature macro if
   the option is optional, e.g. `#if YANCHY_FEATURE_GAME_TETRIS`).
2. In `buildMenu()`, create the option with the `add` lambda, which takes
   ownership and returns the raw pointer used by the pages:
```cpp
    AbstractOption* myOption = add(std::make_unique<MyOption>(nvs));
```
   Dependency-inject whatever your constructor needs (`nvs`, `smallRTC`,
   `accelerometer`, ... — all available as `buildMenu()` parameters).
3. Add the pointer to the right page in the `_pages.push_back({...})` block
   (page 0 = main menu, or a submenu page). `_pages` represents the menu
   structure; you can also add a submenu via `SubMenuOption`.

Note: page indices are positional — if you disable a feature, the pages that
follow it shift (same behavior as the old static `_pages[8]` array).

For optional features, guard both the include and the `add` line with the
same `#if YANCHY_FEATURE_*` macro (see `src/features.h`).
