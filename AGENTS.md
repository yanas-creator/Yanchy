# Agent Instructions for Yanchy Repository

This document outlines the structure, conventions, and critical information necessary for an AI agent to work effectively within the Yanchy codebase.

## 1. Project Overview and Architecture
The project is a firmware-like structure heavily focused on time/data handling, display management, and configuration options.

### Core Components and Control Flow
The system revolves around several core classes that interact with hardware and user settings.
*   **`TinyWatchy`**: The central hub for instantiating all other components and acting as the interface between hardware and features.
*   **`Screen`**: Controls what is displayed.
*   **`Menu`**: Manages menu options and button control.
*   **`NTP`**: Handles time synchronization.
*   **`WiFiHelper`**: Manages network connectivity.
*   **`DateTime`**: Handles time structures.
*   **Data Flow**: Configuration options (`MenuOptions/`) and face data (`Faces/`) are controlled via the core components. Ensure any new feature correctly instantiates necessary core classes.

### Code Organization
*   **Source Code**: Primarily resides in the `src/` directory.
*   **Resources**: Static assets, icons, and configuration material are stored in `resources/`.
*   **Customization**: New features are added through the `Faces/` and `MenuOptions/` directories, which guide the pattern for adding new components.
*   **Data Files**: Configuration and setup files like `platformio.ini` and script files like `install.sh` are at the root.

## 2. Naming Conventions and Style Patterns
*   **C++ Style**: Adheres to standard C++ practices, using `.cpp` and `.h` for source and header files, respectively.
*   **Naming**: Class and variable names should be descriptive (e.g., `TinyWatchy`, `ScreenInfo`).
*   **File Extensions**: Use `.cpp` for source files and `.h` for headers.
*   **Build System**: The presence of `platformio.ini` suggests reliance on PlatformIO for compilation.

## 3. Build, Test, and Configuration
*   **Build System**: The project appears to use PlatformIO, indicated by the presence of `platformio.ini`.
*   **Installation Script**: `install.sh` is available for initial setup or installation tasks.
*   **Testing**: Unit tests are located in the `tests/` directory. The agent should focus on understanding the patterns in `tests/` files to replicate testing approaches.
*   **Configuration**: Critical configuration resides in `platformio.ini` and various files within `resources/`.

## 4. Important Gotchas and Patterns
*   **Configuration Sensitivity**: Private configuration details (like passwords) are stored in files in `.gitignore`, meaning agents should not rely on reading certain files for secret information, and should treat files listed in `.gitignore` as sensitive boundaries.
*   **External Dependencies**: Dependencies are managed via PlatformIO; assume necessary libraries are linked correctly unless build errors suggest otherwise.
*   **Watchface/Option Integration**: When adding new watchfaces (`Faces/`) or options (`MenuOptions/`), the agent must ensure dependencies are correctly established in the `TinyWatchy` class chain.
*   **Resource Management**: Asset paths (images, fonts) are relative to the `resources/` structure.

## 5. Further Reading
Consult the following files for specific guidance:
*   `src/`: For core logic and architecture.
*   `docs/Adding_watchface.md` and `docs/Adding_option.md`: For guidance on adding new features.
*   `Code_structure.md`: For a detailed overview of component relationships.
*   `README.md`: For high-level project goals.
