# AI checks

Source for the programs of firmware `1.1.8.0` that look at camera pictures: spaghetti, things on the plate, dirt, waste, and
the tests of flow and pressure advance. What they look for, when, and what leaves the printer is on [AI
checks](../../docs/ai_checks.md), Creality's bugs are in [the list](../../notes/issues/ai.md).

| Folder | Becomes | What it does |
|---|---|---|
| `ai_engine/` | `ai_engine` | takes a picture, chooses the check, prints a table of what was found |
| `ncnn_yolov5/` | `libncnn_yolov5.so` | the checks: `yolov5.cpp` runs a network, `platform_*.cpp` look for the plate, `gcode_rect.cpp` works out where the part lies in the picture, `data_tracker.cpp` keeps pictures when the user allows it |
| `yolo_attention/` | `yolo_attention` | finds the best line of the pressure advance test |
| `EMdetection/` | `EMdetection` | measures the lines of the flow test |
| `detection/` | `detection` | a test tool that nothing starts |

The trained networks are not here. The build takes them from the image you downloaded.

```bash
tests/master_server/headers.sh             # once, and tools/stock_image.sh
tests/ai/headers.sh                        # once: OpenCV, minizip and json, 150 MB
tests/ai/ncnn.sh                           # once: Tencent's ncnn, about ten minutes
programs/ai/build.sh ai_engine OUT         # one of them, by the name in the second column without .so
```

`tests/ai/parity.sh OUT` builds all five and compares each file with Creality's: they are the same bytes. Tables with every
function are in [`tests/ai/parity/`](../../tests/ai/parity). One class in `EMdetection`, which nothing calls, has no source here:
[its machine code comes from your image](../../docs/testing.md#two-parts-out-of-your-image).
