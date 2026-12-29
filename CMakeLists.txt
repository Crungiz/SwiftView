cmake_minimum_required(VERSION 3.16)
project(SwiftView VERSION 3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MINGW OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-O3 -march=native -DNDEBUG)
endif()
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent Multimedia MultimediaWidgets)

qt_add_executable(SwiftView WIN32
    main.cpp
    MediaLoader.h
    MediaLoader.cpp
    ExplorerHelper.h
    ExplorerHelper.cpp
    CustomWidgets.h
    CustomWidgets.cpp
    MediaViewport.h
    MediaViewport.cpp
    SwiftViewer.h
    SwiftViewer.cpp
    app.rc
)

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
