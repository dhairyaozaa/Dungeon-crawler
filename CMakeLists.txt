cmake_minimum_required(VERSION 3.28)
project(prj1 LANGUAGES CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

include(FetchContent)
FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.0.2
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM)
FetchContent_MakeAvailable(SFML)

add_executable(prj1
        main.cpp
        Game.cpp
        BitmapText.cpp
        EnemyAI.cpp
        Renderer.cpp
        HUD.cpp)
target_compile_features(prj1 PRIVATE cxx_std_17)
target_link_libraries(prj1 PRIVATE SFML::Graphics)

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT prj1)


add_custom_command(TARGET prj1 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:prj1>/assets
)