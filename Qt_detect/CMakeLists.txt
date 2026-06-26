cmake_minimum_required(VERSION 3.16)
project(ImageAnnotator LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 必须引入 Widgets 模块
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
target_link_libraries(your_project_name Qt6::Core Qt6::Gui Qt6::Widgets)  # 链接所需库
add_executable(ImageAnnotator
    main.cpp
    mainwindow.cpp
    mainwindow.h
    annotationmodel.h
    annotationmodel.cpp
    annotationviewmodel.h
    annotationviewmodel.cpp
)

# 链接库
target_link_libraries(ImageAnnotator PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)