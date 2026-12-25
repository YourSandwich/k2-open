# init_probe --setup for mymovie: stock statements replayed before construction.
import mymodule.mymovie as mymovie  # toolhead.py:11
import numpy as np  # toolhead.py:12

_double_array = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]  # toolhead.py:96-99
double_array = np.array(_double_array, dtype=np.float64)  # toolhead.py:105
double_array_ptr_int = double_array.ctypes.data  # toolhead.py:106
mymovie.Py_set_cur_move_addr(double_array_ptr_int)  # toolhead.py:107
move = mymovie.PyMove()  # toolhead.py:448
# extras/bed_mesh.py:113-115 with config/F008_CR0CN240319C13/printer.cfg:368-369 (defaults .025, 5.)
splitter = mymovie.PyMoveSplitter(0.01, 1.0)
