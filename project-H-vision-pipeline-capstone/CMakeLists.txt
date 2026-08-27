cmake_minimum_required(VERSION 3.16)
project(vision_pipeline_capstone LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent)

add_executable(vision_pipeline_capstone
    main.cpp
    mainwindow.h
    mainwindow.cpp
    framebuffer.h
    framebuffer.cpp
    captureworker.h
    captureworker.cpp
    frameworkertask.h
    frameworkertask.cpp
    pipelinestate.h
)

target_link_libraries(vision_pipeline_capstone PRIVATE Qt6::Widgets Qt6::Concurrent)
