cmake_minimum_required(VERSION 3.25)
project(NaiveProxyRegressions LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 REQUIRED COMPONENTS Core Network Qml)
add_executable(naiveproxy-regressions main.cpp
    ../../client/ui/models/protocols/naiveProxyConfigModel.cpp
    ../../client/containers/containers_defs.cpp ../../client/containers/containers_defs.h
    ../../client/protocols/protocols_defs.cpp ../../client/protocols/protocols_defs.h)
target_include_directories(naiveproxy-regressions PRIVATE ../../client)
target_link_libraries(naiveproxy-regressions PRIVATE Qt6::Core Qt6::Network Qt6::Qml)
enable_testing()
add_test(NAME naiveproxy-config COMMAND naiveproxy-regressions)
