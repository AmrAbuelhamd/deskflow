# SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
# SPDX-License-Identifier: MIT

# Writes the file IN, if there is one, into the C++ source OUT
set(size 0)
set(bytes "0")
if(IN)
  file(SIZE "${IN}" size)
  file(READ "${IN}" hex HEX)
  string(REGEX REPLACE "(..)" "0x\\1," bytes "${hex}")
endif()

file(WRITE "${OUT}" "#include \"phone/Helper.h\"

namespace deskflow::phone {

const unsigned char kHelper[] = {${bytes}};
const int kHelperSize = ${size};

} // namespace deskflow::phone
")
