cmake_minimum_required(VERSION 3.22)
project(KaguraReservationTableTests LANGUAGES CXX)

add_executable(KaguraReservationTableTests
    ReservationTableTests.cpp
    ../../src/Kagura/Core/ReservationTable.cpp
    ../../src/Kagura/Core/ReservationClock.cpp
    ../../src/Kagura/Core/ReservationValidation.cpp
    ../../src/Kagura/Core/ThreadContext.cpp
    ../../src/Kagura/Core/EntryKindContract.cpp)

target_compile_features(KaguraReservationTableTests PRIVATE cxx_std_23)
target_compile_definitions(KaguraReservationTableTests PRIVATE KAGURA_UNIT_TEST NOMINMAX)
target_include_directories(KaguraReservationTableTests PRIVATE ../../src)

if(MSVC)
    target_compile_options(KaguraReservationTableTests PRIVATE /utf-8)
endif()