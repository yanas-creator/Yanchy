# Features

So far Yanchy consists of following features, with easy way of adding new ones:

- **Power Efficiency**: Yanchy focuses on long battery life. Therefore focus is on offline operation with sudden bursts of online communication rather than staying online. This might be preferable to others and not preferable to… others.
- **Simplicity**: Yanchy's code is OOP (Object Oriented Programming), written with industry standards and simplified for ease of developing, debugging and for newcomers.
- **Customization**: Yanchy's code keeps watchfaces and features as very basic but very powerful blocks. You can make very simple features and watchfaces but nothing is stopping you from doing whatever you want inside them. There's almost no limitation except than keeping to the UI/UX standards.
- **Many watchfaces**: Yanchy allows for adding multiple watchfaces as well as switching between them on the fly. Each watchface's limitation is only that it has to display every information provided to it.
- **NTP Sync**: Yanchy allows for syncing time using NTP over WiFi.
- **Accelerometer**: Yanchy uses accelerometer for means of waking up the device. Instead of waking up the device every minute to update time, double tap gesture of accelerometer is used to wake up and update time.
- **Step counter**: Step counter feature of accelerometer is available, it turns off at night to preserve battery but the hours are configurable.
- **Dark/light theme**: a global light/dark theme. Toggle with the Next+Prev chord or the menu `>Theme` option (Light/Dark); the choice is persisted in NVS so it survives a power-off. Every render — watchfaces, menu options and games — picks its colours via `themeBg()`/`themeFg()` instead of hardcoded black/white, and dark-by-design screens (weather, tide, vault, …) follow the theme too.
- **FastWave fast refresh**: a custom RAM-LUT waveform that cuts a partial e-ink update from ~458 ms to ~120–152 ms. Toggle with the Prev+Select chord or the menu `>FastWave` option (Off/On); the choice is persisted in NVS. Default **OFF** — opt-in, so you can compare the gain side by side. See [FASTWAVE.md](FASTWAVE.md).
- **Settings toggles in the menu**: the ">Yanchy…" page exposes `>Theme` and `>FastWave` as on/off switches (Select toggles), alongside WiFi/Settings/Reboot.
- **Notes**: keep up to ~15 KB of text on the watch. `>Put in Notes` opens a SoftAP web portal (SSID "Yanchy", http://192.168.4.1) that pre-fills the note already stored; `>View Notes` renders it full-screen with lightweight Markdown (headings, **bold**, *italic*, `---` rules), pagination and the light/dark theme.
- **Shopping list**: a Notes-like list store, one item per line, entered via the same SoftAP portal (`>Put List`). `>View List` shows the list full-screen, up to 10 items per page, with the active line on a grey band and a `>` marker: Next moves down, Prev moves up — hold Next or Prev to scroll smoothly — Select strikes the item under the cursor through / un-struck (flags persisted in NVS); Back quits. A line starting with `#` is a section header — shown inverted, starts a new page (unless it is the first line), and is skipped by the cursor (not selectable, not strikable). `>Reset List` un-strikes every item and confirms with a `Reset done!` line.
- **Vault**: a Notes-like text store protected by an access code, for sensitive text.
- **Screenshot capture**: hold Back+Select for 2 s to dump the 200×200 e-ink framebuffer to a PNG on the PC over serial — works out of game (capture mode) and inside every real-time game loop, where the game keeps running after the dump. See [Screenshot.md](Screenshot.md).
- **More to come**: Standard bs
