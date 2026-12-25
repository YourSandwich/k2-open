# The clang flags of firmware/rfid's C sources, one definition for build.sh and tests/firmware/fn_diff/fn_diff.sh: stock's code
# shape at -O0, MicroLIB's part at -Oz (firmware/rfid/README.md).
# usage: . firmware/rfid/cflags.sh; rfd0_cflags <include dir> <source file name>   (sets the array cflags)
rfd0_cflags() {
  cflags=(--target=thumbv8m.base-none-eabi -mcpu=cortex-m23 -mfloat-abi=soft -mno-unaligned-access -O0 -std=c99
    -fshort-enums -fshort-wchar -ffunction-sections -fdata-sections -Wall -Wextra
    -Wno-unused-parameter -Werror -I "$1")
  case $2 in
    # Stock's format_core picks its conversion by compares, not by a table: no jump table there.
    microlib_printf.c) cflags+=(-Oz -fno-builtin -fno-inline -fno-jump-tables) ;;
    microlib_*) cflags+=(-Oz -fno-builtin -fno-inline) ;;
  esac
}
