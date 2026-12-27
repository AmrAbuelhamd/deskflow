# SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
# SPDX-License-Identifier: MIT

if(WIN32)
  set(extra_libs version)
endif()

create_test(
  NAME PhoneKeysTests
  DEPENDS phone
  SOURCE PhoneKeysTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/phone"
)

create_test(
  NAME PhoneMessagesTests
  DEPENDS phone
  SOURCE PhoneMessagesTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/phone"
)

create_test(
  NAME PhoneLinkTests
  DEPENDS phone
  LIBS arch ${extra_libs}
  SOURCE PhoneLinkTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/phone"
)
