cmake_minimum_required(VERSION 3.22)

project(tgbot)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# cJSON
add_library(cJSON
    STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/cJSON.c)

target_include_directories(cJSON
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Telegram BOT
add_library(tgbot
    STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/tgbot.c)

target_include_directories(tgbot
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include)

find_library(curl-lib curl)

target_link_libraries(tgbot
    PRIVATE
    cJSON
    ${curl-lib})