cmake_minimum_required(VERSION 3.22)
project(SingleFileDesktop VERSION 1.0.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network DBus WebChannel WebEngineWidgets)

add_library(singlefile-desktop STATIC
	mainwindow.cpp mainwindow.h capturebridge.cpp capturebridge.h captureoptions.cpp captureoptions.h
	browserpage.cpp browserpage.h paths.cpp paths.h theme.cpp theme.h
	singleinstance.cpp singleinstance.h resources.qrc)
target_link_libraries(singlefile-desktop PUBLIC
	Qt6::Widgets Qt6::Network Qt6::DBus Qt6::WebChannel Qt6::WebEngineWidgets)
target_include_directories(singlefile-desktop PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(singlefile-desktop PRIVATE -Wall -Wextra -Wpedantic)

add_executable(singlefile main.cpp)
target_link_libraries(singlefile PRIVATE singlefile-desktop)

include(CTest)
if(BUILD_TESTING)
	find_package(Qt6 REQUIRED COMPONENTS Test)
	add_executable(singlefile-desktop-tests tests.cpp)
	target_link_libraries(singlefile-desktop-tests PRIVATE singlefile-desktop Qt6::Test)
	add_test(NAME desktop COMMAND singlefile-desktop-tests)
	set_tests_properties(desktop PROPERTIES TIMEOUT 120)
endif()
