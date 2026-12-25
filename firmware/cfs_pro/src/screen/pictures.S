/* CFS Pro main board: Creality's digits and pictures (pictures.h), 0x0801f2d0-0x08021a3c of cfs6_236. The bytes are
 * not here: stock_keys.py cuts them out of the user's image into stock_pictures.bin for one build. GPLv3. */
    .section .rodata.pictures, "a", %progbits

    .macro picture name, offset, size
    .global \name
    .type \name, %object
\name:
    .incbin "include/stock_pictures.bin", \offset, \size
    .size \name, \size
    .endm

    picture bits_large_digits, 0, 1230
    picture bits_large_e, 1230, 123
    picture bits_colon, 1353, 14
    picture bits_small_digits, 1367, 900
    picture picture_percent, 2267, 2332
    picture bits_swirl, 4599, 180
    picture picture_celsius, 4779, 1364
    picture bits_hot, 6143, 350
    picture picture_wet, 6493, 828
    picture picture_dry, 7321, 828
    picture picture_medium, 8149, 828
    picture bits_lamp, 8977, 28
    picture picture_thermometer, 9005, 1088
