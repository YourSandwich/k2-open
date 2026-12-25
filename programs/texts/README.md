# Texts of the screen and of the app

What Creality's touch screen says in firmware `1.1.8.0`, and what the phone app shows on its page for the detectors. Each
file has one line for each text: its name, then the text in Chinese, English, German, Spanish, French, Italian, Portuguese,
Russian, Turkish, Japanese and Korean.

| File | Program | Texts |
|---|---|---|
| `display_server.tsv` | [`display-server`](../display_server/README.md) | 804 |
| `app_server.tsv` | [`app-server`](../app_server/README.md) | 12 |

**To change a text,** edit it here and [build the program again](../../docs/building.md#change-something). `\n` is a new
line, `\t` a tab, `\\` a backslash, and `\u202f` a character by its number.

**Keep every `%s` and `%d` in its place and order.** The program puts its words and numbers there, and it can crash when one
of them is missing or another kind.

The words are Creality's, and their names were chosen here. Three long texts are not here: the privacy policy, the terms of
the user experience programme and the warning before root. The build takes them from the image you downloaded. Without this
folder it takes all of them from there.

To compare every text with Creality's, letter by letter, you need `arm-none-eabi-as` and the unpacked firmware
(`tools/stock_image.sh`):

```bash
python3 tests/display_server/stock_data_check.py ~/k2-firmware/1.1.8.0/rootfs programs/display_server/stock_data.tsv
python3 tests/display_server/stock_data_check.py ~/k2-firmware/1.1.8.0/rootfs programs/app_server/stock_data.tsv
```
