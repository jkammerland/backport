cmake_minimum_required(VERSION 3.20)
project(backport_consumer LANGUAGES CXX)

find_package(backport CONFIG REQUIRED)

add_executable(consumer_app main.cpp)
target_link_libraries(consumer_app PRIVATE backport::backport)
target_compile_features(consumer_app PRIVATE cxx_std_20)
