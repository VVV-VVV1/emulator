
cmake_minimum_required(VERSION 3.21)

project(emulator)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Путь к установленному Qt
list(APPEND CMAKE_PREFIX_PATH "C:/Qt/6.12.0/mingw_64")

# Подключение Qt Widgets
find_package(Qt6 REQUIRED COMPONENTS Widgets)

# Существующий консольный эмулятор
add_executable(emulator
        main.cpp
        Memory.h
        Memory.cpp
        RegisterStack.h
        RegisterStack.cpp
        CPU.h
        CPU.cpp
        Assembler.h
        Assembler.cpp
)

# Новое графическое приложение
add_executable(emulator_gui WIN32
        gui_main.cpp
        Memory.h
        Memory.cpp
        RegisterStack.h
        RegisterStack.cpp
        CPU.h
        CPU.cpp
        Assembler.h
        Assembler.cpp
)

target_link_libraries(emulator_gui PRIVATE Qt6::Widgets)
