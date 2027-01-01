cmake_minimum_required(VERSION 3.16)
project(SwiftView VERSION 3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MINGW OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-O3 -DNDEBUG)
endif()
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent Multimedia MultimediaWidgets)

qt_add_executable(SwiftView WIN32
    src/main.cpp
    src/MediaLoader.h
    src/MediaLoader.cpp
    src/ExplorerHelper.h
    src/ExplorerHelper.cpp
    src/CustomWidgets.h
    src/CustomWidgets.cpp
    src/MediaViewport.h
    src/MediaViewport.cpp
    src/SwiftViewer.h
    src/SwiftViewer.cpp
    app.rc
)

target_include_directories(SwiftView PRIVATE src)


qt_add_resources(SwiftView "app_icons"
    PREFIX "/"
    FILES icon.ico
)

target_link_libraries(SwiftView PRIVATE
    Qt6::Widgets
    Qt6::Concurrent
    Qt6::Multimedia
    Qt6::MultimediaWidgets
)

if(WIN32)
    target_compile_definitions(SwiftView PRIVATE NOMINMAX)
    target_link_libraries(SwiftView PRIVATE ole32 oleaut32 shell32 shlwapi uuid)
endif()
