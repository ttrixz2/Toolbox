# Toolbox

My small C projects combined into one Windows app. Plain Win32, no extra libraries to install.

## Run it
Double-click `Toolbox.exe`.

## Build it
Open this folder in CLion and press Build (64-bit MinGW, Windows 10 or 11).

## Where things are
- `src/main.c`: the window and sidebar
- `src/ui.c`: colours, fonts, buttons (the colours are at the top of `ui.h`)
- `src/pages/`: one file per tool

## Share it
Send people `Toolbox.exe` and `THIRD_PARTY_NOTICES.txt`. They need 64-bit Windows 10 or 11.
The map page also needs Microsoft WebView2, which most PCs already have.
If it's missing, the page shows a download button and everything else still works.

## Add a tool
1. Copy a small page such as `src/pages/squawk.c` and rename its `Page`.
2. Declare it in `src/pages/pages.h`.
3. Add it to the list at the top of `src/main.c` and to `CMakeLists.txt`.

The XOR cipher is for fun and learning. Don't rely on it for anything important.
