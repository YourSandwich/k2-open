/* The number keys: display-server 1.1.8.0's k1_horizontal_ui/ui_custom_numbers_keys.c, by stock entry. Names are
 * ours: stock is stripped. GPLv3. */
#ifndef UI_CUSTOM_NUMBERS_KEYS_H
#define UI_CUSTOM_NUMBERS_KEYS_H

void HideNumberKeys(void); /* 0x1244b4 */
/* entered: OK with a number in the range; touched: a key, 1 when the number is out of the range */
void ShowNumberKeys(const char *title, int maximum, int minimum, void (*entered)(void *digits), void (*touched)(int off),
                    unsigned short x, unsigned short y, unsigned char kind); /* 0x124dac */

#endif
