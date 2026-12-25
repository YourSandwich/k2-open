# display-server

Source for `/usr/bin/display-server` of firmware `1.1.8.0`: Creality's program on the touch screen, 71 pages drawn with LVGL
8.3.3. It draws and asks, and `master-server` does the work.

No open licence is known for the three fonts (`ui_font_26`, `ui_font_29`, `ui_font_34`), so the build takes them from your
image like the pictures.

What you have to know for a screen of your own is on [Touch screen](../../docs/touch_screen.md), Creality's bugs are in [the
list](../../notes/issues/display_server.md).

| Folder | Content |
|---|---|
| `UserMain/` | the start: log, signals, frame buffer, touch, threads, the loop that draws |
| `Message/ServerMessage.c` | the queues and shared memories: packs every command, unpacks every answer. [The contract](../../notes/protocol/display_server/contracts/commands.md) |
| `custom/` | what changes the pages when a message comes (`commu_thread.c`), and one small function for each command a button sends (`lvgl_cmd.c`) |
| `k1_horizontal_ui/` | the pages, one file each. `ui.c` opens and closes them, `ui_Screen_Widgets.c` has the pop-ups for errors |
| `include/`, `Base/` | headers and the messages in protobuf |
| [`../texts/display_server.tsv`](../texts/README.md) | what the pages say, in 11 languages |
| `stock_data.tsv` | what the build takes from the image you downloaded: pictures, three fonts, three long legal texts and three passwords |

**To find the file of a page, or what a page can move or heat,** look at the [list by
file](../../notes/protocol/display_server/INVENTORY.md).

```bash
tests/master_server/headers.sh             # once, and tools/stock_image.sh
tests/display_server/headers.sh            # once: LVGL with Creality's changes
programs/display_server/build.sh OUT       # OUT/display-server. Never publish it, it has Creality's pictures in it
python3 -I tests/master_server/static_parity.py tests/display_server/parity/ui_Screen_Settings/parity.tsv
tests/display_server/pages_diff.sh OUT/display-server OUT/pages
```

The last two compare with Creality's: one page function by function, and the pictures and messages of the running program.
