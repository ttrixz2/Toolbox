cmake_minimum_required(VERSION 3.20)
project(Toolbox C RC)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(Toolbox WIN32
        src/main.c
        src/ui.c
        src/util.c
        src/pages/calculator.c
        src/pages/xor.c
        src/pages/keygen.c
        src/pages/http.c
        src/pages/clicker.c
        src/pages/clipboard.c
        src/pages/tiler.c
        src/pages/startup.c
        src/pages/spammer.c
        src/pages/squawk.c
        src/pages/temperature.c
        src/pages/points.c
        src/pages/spicetify.c
        src/pages/flightdeck.c
        res/app.rc)

target_include_directories(Toolbox PRIVATE src)
target_compile_definitions(Toolbox PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00)
target_link_libraries(Toolbox PRIVATE
        user32 gdi32 comctl32 comdlg32 shell32 advapi32
        dwmapi uxtheme winhttp bcrypt winmm ole32)

if (MINGW)
    target_compile_options(Toolbox PRIVATE -Wall -Wextra)
    # One self-contained exe, no MinGW DLLs needed next to it.
    target_link_options(Toolbox PRIVATE -static $<$<CONFIG:Release>:-s>)
endif ()
