cmake_minimum_required(VERSION 3.20)
project(ExplodingKittens C)

set(CMAKE_C_STANDARD 11)
add_compile_options(-Wall -Wextra)

find_package(Curses REQUIRED)
include_directories(${CURSES_INCLUDE_DIR})

# Logica jocului (fara retea, fara ncurses) - folosita de server, de modul local si de teste
add_library(gamelogic STATIC game.c)

# Server: fara ncurses
add_executable(server server.c)
target_link_libraries(server gamelogic pthread)

# Client de retea: cu ncurses (se construieste doar daca exista client.c)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/client.c)
    add_executable(client client.c gui.c)
    target_link_libraries(client ${CURSES_LIBRARIES})
endif()

# Joc local (tu contra unui bot) - ruleaza logica + interfata fara server
add_executable(local_game local.c gui.c)
target_link_libraries(local_game gamelogic ${CURSES_LIBRARIES})

# Demo GUI (date false, fara server)
add_executable(gui_demo gui.c)
target_compile_definitions(gui_demo PRIVATE GUI_DEMO)
target_link_libraries(gui_demo ${CURSES_LIBRARIES})

# Test automat al logicii
add_executable(test_game test_game.c)
target_link_libraries(test_game gamelogic)
