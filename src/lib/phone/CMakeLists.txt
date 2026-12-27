# SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
# SPDX-License-Identifier: MIT

# An Android phone on a USB cable as a screen of the server. The helper that runs on the phone needs
# a JDK and the Android SDK; without them, Deskflow is built without the phone.
option(REQUIRE_PHONE_HELPER "Stop if the phone's helper can't be built" OFF)

find_package(Java 11 COMPONENTS Development)

file(GLOB helper_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/helper/org/deskflow/phone/*.java")

if(WIN32)
  set(d8_name d8.bat)
else()
  set(d8_name d8)
endif()

set(android_jar)
set(d8)
foreach(sdk "$ENV{ANDROID_HOME}" "$ENV{ANDROID_SDK_ROOT}" "$ENV{HOME}/Library/Android/sdk" "$ENV{HOME}/Android/Sdk"
            "$ENV{LOCALAPPDATA}/Android/Sdk")
  if(sdk AND NOT (android_jar AND d8))
    file(TO_CMAKE_PATH "${sdk}" sdk)
    file(GLOB android_jar "${sdk}/platforms/android-3[3-9]*/android.jar")
    file(GLOB d8 "${sdk}/build-tools/3*/${d8_name}")
    list(SORT android_jar COMPARE NATURAL) # the oldest one that will do, as newer ones may deprecate things
    list(SORT d8 COMPARE NATURAL ORDER DESCENDING)
  endif()
endforeach()

set(helper "${CMAKE_CURRENT_BINARY_DIR}/helper/classes.dex")
if(Java_FOUND AND android_jar AND d8)
  list(GET android_jar 0 android_jar)
  list(GET d8 0 d8)
  message(STATUS "Phone helper: ${d8}, ${android_jar}")
  add_custom_command(
    OUTPUT "${helper}"
    COMMAND ${CMAKE_COMMAND} -E rm -rf helper
    COMMAND ${CMAKE_COMMAND} -E make_directory helper/classes
    COMMAND "${Java_JAVAC_EXECUTABLE}" -Xlint:all,-options --release 11 -encoding UTF-8
            -classpath "${android_jar}" -d helper/classes ${helper_sources}
    COMMAND "${Java_JAR_EXECUTABLE}" cf helper/classes.jar -C helper/classes .
    COMMAND "${d8}" --release --min-api 29 --lib "${android_jar}" --output helper helper/classes.jar
    DEPENDS ${helper_sources}
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    COMMENT "Building the phone's helper"
    VERBATIM
  )
elseif(REQUIRE_PHONE_HELPER)
  message(FATAL_ERROR "The phone's helper needs a JDK and the Android SDK (platform 33 or later and build-tools)")
else()
  message(STATUS "Phone helper: no, it needs a JDK and the Android SDK")
  set(helper)
endif()

add_custom_command(
  OUTPUT Helper.cpp
  COMMAND ${CMAKE_COMMAND} "-DIN=${helper}" -DOUT=Helper.cpp -P "${CMAKE_CURRENT_SOURCE_DIR}/EmbedHelper.cmake"
  DEPENDS ${helper} EmbedHelper.cmake
  VERBATIM
)

add_library(phone STATIC
  Helper.h
  "${CMAKE_CURRENT_BINARY_DIR}/Helper.cpp"
  PhoneKeys.cpp
  PhoneKeys.h
  PhoneLink.cpp
  PhoneLink.h
  PhoneMessages.cpp
  PhoneMessages.h
)

target_link_libraries(phone PUBLIC common base Qt6::Core)
