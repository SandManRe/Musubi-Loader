cmake_minimum_required(VERSION 3.20)
project(Effects LANGUAGES CXX)
add_executable(ArrivalTest Test.cpp)
target_compile_features(ArrivalTest PRIVATE cxx_std_20)
