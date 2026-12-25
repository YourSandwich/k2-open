"""Compare two CythonDecompile.java output directories, stock's and ours, method by method.

    python3 tools/decompile/cython_method_diff.py <module> <stock dir> <our dir>

Each function becomes an ordered list of events: calls, interned names and constants by value, named C-API symbols,
strings, literal call arguments and py lines. Next to them it compares each function's condition operators (if,
while, for) in order and its goto count; a difference there is reported, never judged, since Ghidra's own inversion
with swapped branches reads the same as a flip. The conditions align by their operators only, so a finding can cite
a condition the other side matches exactly elsewhere, or pair conditions of two statements; its verdict cites the
true lines. It drops operands, branch contents, locals, parameters, other literals and field offsets, so a same
result does not mean the same logic. An unnamed callee takes its name from the
module's CALLEES table, and one the table leaves out is a finding; a module without a table keeps the addresses and
needs each to pair one to one across the module. A table holds only for the decompiles it was made from: on others
(a rebuild, a decompiler change) the tool stops with exit 2 and both sides' layouts. Rebuild it as the module's
decode.md "Callee table" says and enter the printed layouts. A tuple constant prints only the items the decompile
shows, on both sides alike.
Exit 0: every difference is listed in DOCUMENTED and none of them pending; 1: a finding or a pending entry; 2: input
it cannot read, or a callee table made on other decompiles.
"""
import difflib
import hashlib
import os
import re
import stat
import sys
from pathlib import Path

# The rack's judged differences, one entry per occurrence. The cites' decompile and C line numbers move with a
# rebuild or a change to CythonDecompile.java; the entries then go stale and are judged again.
RACK = 'filament_rack_wrapper'
RACK_MOVED_BLOCK = ('layout: Ghidra places the same block at another point of the function',
                    'content check: same events; decode.md "py_line map" keeps the statement order')
RACK_CROSSING = ('layout: py alignment around a moved block, not a reorder',
                 'decode.md "py_line map" is monotone for this method; linemap_check.txt')
RACK_ERROR_TAG = ("layout: Ghidra prints a statement's error branches in another order or count",
                  'content check: same events; decode.md "py_line map"; '
                  'e.g. get_velocity.c:14-121 against ours py 60/61')
RACK_DECIMAL_CLINE = ('not in the code: the same error tail on both sides; CythonDecompile.java:353 tags its C line '
                      'only on the side where Ghidra prints it in hex',
                      'stock __init__.c:2548 against ours :2547 `iVar3 = 5999;`; stock __init__.c:2851 '
                      '`iVar3 = 5999;` against ours :2850; stock check_rfid_valid.c:334 `iVar2 = 7000;` against '
                      'ours :334; stock RemainMaterial.save.c:977 `iVar1 = 4000;` against ours :977')
RACK_THREADSTATE = ('layout: the compiler orders PyThreadState_Get and the error tag the other way',
                    'stock RemainMaterial.init.c:264-265 against ours :264-265')
RACK_CONSTANT_RELOAD = ('layout: the same constant in the same call, once more through a variable',
                        'stock __init__.c:1350-1354 against ours :1352-1353; '
                        'ours get_material_type.c:614 against stock :628')
# The bus's judged differences, one entry per occurrence, cited as the rack's are.
S485 = 'serial_485_wrapper'
S485_SELF_PRINTER = ('known difference: stock reads self.printer where ours uses the local printer. Differs '
                     'with a printer object (test double, wrapped Printer) whose add_object or register_event_handler '
                     "rebinds or deletes the wrapper's `printer`, or a subclass whose `printer` property returns "
                     "another object; klippy's own Printer does neither. Delete this entry when __init__ reads "
                     "self.printer.lookup_object('gcode')",
                     'stock __init__.c:989-1009 against ours :992-1004; '
                     'the attribute written once per module (stock __init__.c:118, py 195; '
                     'ours klipper/modules/serial_485_wrapper.py:183); for klippy\'s own Printer, klippy.py:65-66, 85-89, '
                     '318-319 bind nothing between; notes/issues/serial_485_wrapper.md "`__init__` uses the local '
                     '`printer` where stock reads `self.printer`"')
S485_OBJECT_BASES = ('known difference: our (object) bases take the other class path (builtins.object looked '
                     'up at import, the (object,) tuples, CalculateMetaclass, the general __prepare__ path). Differs '
                     'only with builtins.object rebound or deleted before import, or at a MemoryError during import. '
                     'Delete this entry when (object) is dropped',
                     'stock _module.c:98, :501, :797 PyTuple_New(0); ours klipper/modules/serial_485_wrapper.py:25, :181; '
                     'notes/issues/serial_485_wrapper.md "Our classes name `(object)`, stock\'s name no base"')
S485_INLINED_BOOL = ("layout: stock inlines the bool of 'in', ours calls __Pyx_PyBool_FromLong",
                     'stock is_exist_in_send_list.c:231-243, PLTGOT 0x30d94 +0x1fc _Py_FalseStruct, +0x214 '
                     '_Py_TrueStruct; ours :242-252, 0x8648')
S485_SIGNATURE = ('not in the code: the same x - 1 call; the two clones match rules of 4 and 5 parameters',
                  'get_response.c:245 on both sides; stock 0x1a318 pppi rule, ours 0x19e68 pppii rule')
S485_TAG_ORDER = ('layout: a call and its error tag stored in the other order; the call order is recorded',
                  'e.g. stock get_response.c:720-721 against ours :734-735; '
                  'drive.txt get_response/first_try :694, _bg_thread/awaited_frame :424, '
                  'cmd_send_data_with_response/full_round_trip :1111; '
                  'pty.txt answered, burst, shutdown_in_flight; the compiled module passed both',
                  "the bus's (a) rerun on the frozen set")
S485_ERROR_TAG = ("layout: Ghidra prints a statement's error branches in another order or count",
                  'content check: same events; decode.md "py_line map" holds 844 of 844 method pairs; '
                  'drive.txt and pty.txt record the order')
# Unnamed callees: (name, stock's address, ours), None where a side has none. A name is CythonDecompile.java's for
# that helper, else the symbol without its leading __ and the module's mangling. Ours from our unstripped symbols,
# stock's by objdump against them; a side's layout (read_side) ties its column to the decompile it was read from.
CALLEES = {
    RACK: (('40cb90e153c4b04c', '739075c0d0cd81cd'), [
        ('Pyx_ImportFrom', 0x4138, 0x3d30),
        ('Pyx_check_binary_version', 0x41a0, 0x3d98),
        ('Pyx_modinit_type_init_code', 0x4264, 0x3e5c),
        ('Pyx_InitCachedConstants', 0x42d4, 0x3ecc),
        ('Pyx_check_single_interpreter', 0x5514, 0x510c),
        ('Pyx_CyFunction_SetDefaultsTuple', 0x55ac, 0x51a4),
        ('Pyx_FetchCommonType', 0x571c, 0x5314),
        ('pyx_CyFunction_init', 0x5838, 0x5430),
        ('pyx_Generator_init', 0x5870, 0x5468),
        ('Pyx_Coroutine_patch_module', 0x58d4, 0x54cc),
        ('Pyx_patch_abc', 0x5a24, 0x561c),
        ('Pyx_Import', 0x5af8, 0x56f0),
        ('Pyx_Py3MetaclassPrepare', 0x5be4, 0x57dc),
        ('Pyx_CyFunction_Init', 0x5c4c, 0x5844),
        ('CyFunction_New', 0x5cec, 0x58e4),
        ('Pyx_Py3ClassCreate', 0x5d48, 0x5940),
        ('Pyx_InitStrings', 0x5e04, 0x59fc),
        ('Pyx_InitGlobals', 0x5eb4, 0x5aac),
        ('Pyx__PyObject_AsDouble', 0x8ec4, 0x8a3c),
        ('Pyx_PyLong_AbsNeg', 0x904c, 0x8bc4),
        ('ListComp_Append', 0x9418, 0x8f90),
        ('Pyx_PyList_Append', 0x9460, 0x8fd8),
        ('pyx_tp_new_scope_struct__send_data', 0x9570, 0x90e8),
        ('pyx_tp_new_scope_struct_1_genexpr', 0x95e8, 0x9160),
        ('pyx_tp_new_scope_struct_2_genexpr', 0x9668, 0x91e0),
        ('PyInt_EqObjC', 0xa670, 0xa21c),
        ('pyx_pf_cmd_filament_rack_pre_flush', 0xaa14, 0xa0b8),
        ('GetItemInt_Fast', 0xbf64, None),
        ('GetItemInt_List_Fast', 0xc0c8, 0xbc34),
        ('PyInt_SubtractObjC', 0x258a4, 0x254bc),
        ('PyInt_AddObjC', 0x25acc, 0x256e4),
    ]),
    S485: (('0b6b1029d6f1f53c', '21b60b58a8323928'), [
        ('Pyx_modinit_type_init_code', 0x3bac, 0x37c0),
        ('Pyx_check_binary_version', 0x3c34, 0x3848),
        ('Pyx_InitCachedConstants', 0x3cf8, 0x390c),
        ('Pyx_check_single_interpreter', 0x4af4, 0x4738),
        ('Pyx_CyFunction_SetDefaultsTuple', 0x4b8c, 0x47d0),
        ('Pyx_CalculateMetaclass', 0x4b98, 0x47dc),
        ('Pyx_FetchCommonType', 0x4db0, 0x49f4),
        ('pyx_CyFunction_init', 0x4ecc, 0x4b10),
        ('pyx_Generator_init', 0x4f04, 0x4b48),
        ('Pyx_Coroutine_patch_module', 0x4f68, 0x4bac),
        ('Pyx_patch_abc', 0x50b8, 0x4cfc),
        ('Pyx_Import', 0x518c, 0x4dd0),
        ('Pyx_Py3MetaclassPrepare', 0x5268, 0x4eac),
        ('Pyx_CyFunction_Init', 0x5380, 0x4fc4),
        ('CyFunction_New', 0x5420, 0x5064),
        ('Pyx_Py3ClassCreate', 0x547c, 0x50c0),
        ('Pyx_InitStrings', 0x5530, 0x5174),
        ('Pyx_InitGlobals', 0x55e0, 0x5224),
        ('Pyx_PyBool_FromLong', None, 0x8648),
        ('pyx_tp_new_scope_struct_2_cmd_send_data_with_response', 0x8d50, 0x88c8),
        ('pyx_tp_new_scope_struct_3_genexpr', 0x8dd0, 0x8948),
        ('pyx_tp_new_scope_struct__get_response', 0x8e50, 0x89c8),
        ('pyx_tp_new_scope_struct_1_genexpr', 0x8ed0, 0x8a48),
        ('Pyx_RaiseUnboundLocalError', 0xaec0, 0xaa34),
        ('Pyx__PyObject_PopNewIndex', 0xce34, 0xc8d4),
        ('Pyx__PyList_PopIndex', 0xce5c, 0xc8fc),
        ('PyObject_Append', 0xcf04, None),
        ('PyInt_EqObjC', 0x156ec, 0x15230),
    ]),
}
# (module, finding as printed, verdict, citation[, what a pending verdict still waits for])
DOCUMENTED = [
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: after py 220: '
           "stock [] ours [call eq; sym PyMethod_Type; call CallOneArg; ref 'M104 S140'; call Call2Args; "
           "ref 'M104 S140'; py 235; call GetAttrStr; ref 'gcode'; py 231; call GetAttrStr; "
           "ref 'run_script_from_command']",
     *RACK_MOVED_BLOCK),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: after py 220: '
           "stock [call GetAttrStr; ref 'gcode'; py 221; call GetAttrStr; ref 'run_script_from_command'; "
           "py 221; call eq; sym PyMethod_Type; call CallOneArg; ref 'M104 S140'; call Call2Args; "
           "ref 'M104 S140'] ours []",
     *RACK_MOVED_BLOCK),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: after py '
           "348: stock [ref 'reactor'; py 350; call GetAttrStr; ref 'pause'; py 350; call GetAttrStr; "
           "ref 'reactor'; py 350; call GetAttrStr; ref 'monotonic'; py 350; call eq; sym PyMethod_Type; "
           'call CallNoArg; call CallOneArg; py 350; call PyFloat_AddObjC; ref PyFloat_FromDouble(0.5); '
           'py 350; call eq; sym PyMethod_Type; call CallOneArg; call Call2Args; py 350; call GetAttrStr] ours []',
     *RACK_MOVED_BLOCK),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: after py '
           "348: stock [] ours [call GetAttrStr; ref 'reactor'; py 366; call GetAttrStr; ref 'pause'; "
           "py 366; call GetAttrStr; ref 'reactor'; py 366; call GetAttrStr; ref 'monotonic'; py 366; "
           'call eq; sym PyMethod_Type; call CallNoArg; call CallOneArg; py 366; call PyFloat_AddObjC; '
           'ref PyFloat_FromDouble(0.5); py 366; call eq; sym PyMethod_Type; call CallOneArg; call Call2Args]',
     *RACK_MOVED_BLOCK),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: line order: stock '
           '218 with ours 230, then stock 219 with ours 229',
     *RACK_CROSSING),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: line order: stock '
           '220 with ours 235, then stock 221 with ours 234',
     *RACK_CROSSING),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: line order: '
           'stock 342 with ours 360, then stock 343 with ours 358',
     *RACK_CROSSING),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: line order: '
           'stock 343 with ours 366, then stock 345 with ours 358',
     *RACK_CROSSING),
    (RACK, 'FilamentRackWrapper.__init__ FilamentRackWrapper___init__: after py 101: stock [] ours [py 121]',
     *RACK_DECIMAL_CLINE),
    (RACK, 'FilamentRackWrapper.blow FilamentRackWrapper_blow: after py 384: stock [py 384] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.blow FilamentRackWrapper_blow: after py 384: stock [] ours [py 389]',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.check_rfid_valid FilamentRackWrapper_check_rfid_valid: after py 136: stock '
           '[] ours [py 149]',
     *RACK_DECIMAL_CLINE),
    (RACK, 'FilamentRackWrapper.cmd_filament_rack_modify FilamentRackWrapper_cmd_filament_rack_modify: '
           'after py 477: stock [py 477] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_filament_rack_modify FilamentRackWrapper_cmd_filament_rack_modify: '
           'after py 477: stock [py 477] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_filament_rack_modify FilamentRackWrapper_cmd_filament_rack_modify: '
           'after py 477: stock [] ours [py 499; py 498]',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_restore_fan FilamentRackWrapper_cmd_restore_fan: after py 395: stock '
           '[py 395] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_restore_fan FilamentRackWrapper_cmd_restore_fan: after py 395: stock '
           '[py 395] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_restore_fan FilamentRackWrapper_cmd_restore_fan: after py 395: stock [] '
           'ours [py 400; py 399]',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_save_fan FilamentRackWrapper_cmd_save_fan: after py 389: stock [py 389] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_save_fan FilamentRackWrapper_cmd_save_fan: after py 389: stock [] ours [py 393]',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: after py 219: '
           'stock [py 219] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: after py 219: '
           'stock [py 219] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: after py 219: '
           'stock [] ours [py 229]',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: after py 220: '
           'stock [py 220] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: after py 218: '
           'stock [] ours [py 229; py 228]',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.is_different_type_material FilamentRackWrapper_is_different_type_material: '
           'after py 329: stock [] ours [py 344]',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.is_different_type_material FilamentRackWrapper_is_different_type_material: '
           'after py 335: stock [py 329] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: after py '
           '348: stock [] ours [py 364]',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: after py '
           '348: stock [py 348] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: after py '
           '345: stock [] ours [py 357]',
     *RACK_ERROR_TAG),
    (RACK, 'RemainMaterial.get_velocity RemainMaterial_get_velocity: after py 55: stock [py 55] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'RemainMaterial.get_velocity RemainMaterial_get_velocity: after py 55: stock [py 55] ours []',
     *RACK_ERROR_TAG),
    (RACK, 'RemainMaterial.get_velocity RemainMaterial_get_velocity: after py 55: stock [] ours [py 60]',
     *RACK_ERROR_TAG),
    (RACK, 'RemainMaterial.save RemainMaterial_save: after py 45: stock [] ours [py 51]',
     *RACK_DECIMAL_CLINE),
    (RACK, 'FilamentRackWrapper.check_rfid_valid FilamentRackWrapper_check_rfid_valid: after py 135: stock '
           '[] ours [call PyThreadState_Get]',
     *RACK_THREADSTATE),
    (RACK, 'FilamentRackWrapper.check_rfid_valid FilamentRackWrapper_check_rfid_valid: after py 135: stock '
           '[call PyThreadState_Get] ours []',
     *RACK_THREADSTATE),
    (RACK, 'FilamentRackWrapper.get_material_target_speed FilamentRackWrapper_get_material_target_speed: '
           'after py 274: stock [] ours [call PyThreadState_Get]',
     *RACK_THREADSTATE),
    (RACK, 'FilamentRackWrapper.get_material_target_speed FilamentRackWrapper_get_material_target_speed: '
           'after py 274: stock [call PyThreadState_Get] ours []',
     *RACK_THREADSTATE),
    (RACK, 'FilamentRackWrapper.get_material_target_temp FilamentRackWrapper_get_material_target_temp: '
           'after py 243: stock [] ours [call PyThreadState_Get]',
     *RACK_THREADSTATE),
    (RACK, 'FilamentRackWrapper.get_material_target_temp FilamentRackWrapper_get_material_target_temp: '
           'after py 243: stock [call PyThreadState_Get] ours []',
     *RACK_THREADSTATE),
    (RACK, 'FilamentRackWrapper.get_material_type FilamentRackWrapper_get_material_type: after py 305: '
           'stock [] ours [call PyThreadState_Get]',
     *RACK_THREADSTATE),
    (RACK, 'FilamentRackWrapper.get_material_type FilamentRackWrapper_get_material_type: after py 305: '
           'stock [call PyThreadState_Get] ours []',
     *RACK_THREADSTATE),
    (RACK, 'RemainMaterial.init RemainMaterial_init: after py 21: stock [] ours [call PyThreadState_Get]',
     *RACK_THREADSTATE),
    (RACK, 'RemainMaterial.init RemainMaterial_init: after py 21: stock [call PyThreadState_Get] ours []',
     *RACK_THREADSTATE),
    (RACK, 'RemainMaterial.init RemainMaterial_init: after py 31: stock [] ours [call PyThreadState_Get]',
     *RACK_THREADSTATE),
    (RACK, 'RemainMaterial.init RemainMaterial_init: after py 31: stock [call PyThreadState_Get] ours []',
     *RACK_THREADSTATE),
    (RACK, 'RemainMaterial.save RemainMaterial_save: after py 41: stock [] ours [call PyThreadState_Get]',
     *RACK_THREADSTATE),
    (RACK, 'RemainMaterial.save RemainMaterial_save: after py 41: stock [call PyThreadState_Get] ours []',
     *RACK_THREADSTATE),
    (RACK, 'RemainMaterial.save RemainMaterial_save: after py 48: stock [] ours [call PyThreadState_Get]',
     *RACK_THREADSTATE),
    (RACK, 'RemainMaterial.save RemainMaterial_save: after py 48: stock [call PyThreadState_Get] ours []',
     *RACK_THREADSTATE),
    (RACK, 'FilamentRackWrapper.__init__ FilamentRackWrapper___init__: after py 80: stock [ref '
           "'creality/userdata/config/system_config.json'] ours []",
     *RACK_CONSTANT_RELOAD),
    (RACK, 'FilamentRackWrapper.__init__ FilamentRackWrapper___init__: after py 99: stock [py 99] ours []',
     *RACK_DECIMAL_CLINE),
    (RACK, 'FilamentRackWrapper.get_material_target_speed FilamentRackWrapper_get_material_target_speed: '
           "after py 276: stock [] ours [ref 'list']",
     *RACK_CONSTANT_RELOAD),
    (RACK, 'FilamentRackWrapper.get_material_type FilamentRackWrapper_get_material_type: after py 307: '
           "stock [] ours [ref 'list']",
     *RACK_CONSTANT_RELOAD),
    (S485, "Serial_485_Wrapper.__init__ Serial_485_Wrapper___init__: after py 213: stock [ref 'printer'; "
           'py 214; call GetAttrStr] ours []',
     *S485_SELF_PRINTER),
    (S485, '_module module_exec: after py 16: stock [] ours [call Pyx_CalculateMetaclass; lit 0; '
           "ref PyTuple_Pack(1,GetBuiltinName('object')); py 25]",
     *S485_OBJECT_BASES),
    (S485, '_module module_exec: after py 16: stock [lit 0; sym DAT] ours '
           "[ref PyTuple_Pack(1,GetBuiltinName('object'))]",
     *S485_OBJECT_BASES),
    (S485, "_module module_exec: after py 190: stock [sym DAT] ours [ref PyTuple_Pack(1,GetBuiltinName('object'))]",
     *S485_OBJECT_BASES),
    (S485, '_module module_exec: after py 17: stock [] ours [call Pyx_CalculateMetaclass; lit 0; '
           "ref PyTuple_Pack(1,GetBuiltinName('object')); py 181]",
     *S485_OBJECT_BASES),
    (S485, '_module module_exec: after py 17: stock [lit 0; sym DAT] ours '
           "[ref PyTuple_Pack(1,GetBuiltinName('object'))]",
     *S485_OBJECT_BASES),
    (S485, "_module module_exec: after py 291: stock [sym DAT] ours [ref PyTuple_Pack(1,GetBuiltinName('object'))]",
     *S485_OBJECT_BASES),
    (S485, "_module entry: after py none: stock [] ours [ref GetBuiltinName('object'); call GetBuiltinName; "
           "ref 'object'; ref GetBuiltinName('object')]",
     *S485_OBJECT_BASES),
    (S485, "_module FUN#4: after py none: stock [] ours [ref PyTuple_Pack(1,GetBuiltinName('object')); "
           "call PyTuple_Pack; lit 1; ref GetBuiltinName('object'); ref PyTuple_Pack(1,GetBuiltinName('object'))]",
     *S485_OBJECT_BASES),
    (S485, "_module FUN#4: after py 190: stock [] ours [ref PyTuple_Pack(1,GetBuiltinName('object')); "
           "call PyTuple_Pack; lit 1; ref GetBuiltinName('object'); ref PyTuple_Pack(1,GetBuiltinName('object'))]",
     *S485_OBJECT_BASES),
    (S485, 'Serial_485_Wrapper.is_exist_in_send_list Serial_485_Wrapper_is_exist_in_send_list: after py '
           '295: stock [sym __DT_PLTGOT] ours []',
     *S485_INLINED_BOOL),
    (S485, 'Serial_485_Wrapper.is_exist_in_send_list Serial_485_Wrapper_is_exist_in_send_list: after py '
           '295: stock [] ours [call Pyx_PyBool_FromLong; py 265]',
     *S485_INLINED_BOOL),
    (S485, 'Serialhdl_485.get_response Serialhdl_485_get_response: after py 159: stock [] ours [lit ADDR]',
     *S485_SIGNATURE),
    (S485, 'Serial_485_Wrapper.cmd_send_data_with_response Serial_485_Wrapper_cmd_send_data_with_response: '
           'after py 262: stock [] ours [call PyThreadState_Get]',
     *S485_TAG_ORDER),
    (S485, 'Serial_485_Wrapper.cmd_send_data_with_response Serial_485_Wrapper_cmd_send_data_with_response: '
           'after py 262: stock [call PyThreadState_Get] ours []',
     *S485_TAG_ORDER),
    (S485, 'Serialhdl_485._bg_thread Serialhdl_485__bg_thread: after py 70: stock [] ours [call PyThreadState_Get]',
     *S485_TAG_ORDER),
    (S485, 'Serialhdl_485._bg_thread Serialhdl_485__bg_thread: after py 70: stock [call PyThreadState_Get] ours []',
     *S485_TAG_ORDER),
    (S485, 'Serialhdl_485.get_response Serialhdl_485_get_response: after py 171: stock [] ours [call '
           'PyThreadState_Get]',
     *S485_TAG_ORDER),
    (S485, 'Serialhdl_485.get_response Serialhdl_485_get_response: after py 171: stock [call '
           'PyThreadState_Get] ours []',
     *S485_TAG_ORDER),
    (S485, 'Serialhdl_485.get_response Serialhdl_485_get_response: after py 175: stock [] ours '
           '[call Pyx_RaiseUnboundLocalError]',
     *S485_TAG_ORDER),
    (S485, 'Serialhdl_485.get_response Serialhdl_485_get_response: after py 175: stock '
           '[call Pyx_RaiseUnboundLocalError] ours []',
     *S485_TAG_ORDER),
    (S485, 'Serialhdl_485.register_response Serialhdl_485_register_response: after py 184: stock [] ours '
           '[call PyThreadState_Get]',
     *S485_TAG_ORDER),
    (S485, 'Serialhdl_485.register_response Serialhdl_485_register_response: after py 184: stock [call '
           'PyThreadState_Get] ours []',
     *S485_TAG_ORDER),
    (S485, 'Serial_485_Wrapper.cmd_485_send_data Serial_485_Wrapper_cmd_485_send_data: after py 246: stock '
           '[py 246] ours []',
     *S485_ERROR_TAG),
    (S485, 'Serial_485_Wrapper.cmd_send_data_with_response Serial_485_Wrapper_cmd_send_data_with_response: '
           'after py 273: stock [py 273] ours []',
     *S485_ERROR_TAG),
    (S485, 'Serialhdl_485._bg_thread Serialhdl_485__bg_thread: after py 58: stock [py 58] ours []',
     *S485_ERROR_TAG),
    (S485, 'Serialhdl_485._bg_thread Serialhdl_485__bg_thread: after py 58: stock [] ours [py 58]',
     *S485_ERROR_TAG),
    (S485, 'Serialhdl_485.disconnect Serialhdl_485_disconnect: after py 124: stock [] ours [py 119]',
     *S485_ERROR_TAG),
    (S485, 'Serialhdl_485.disconnect Serialhdl_485_disconnect: after py 124: stock [py 124] ours []',
     *S485_ERROR_TAG),
    (S485, 'Serialhdl_485.get_response Serialhdl_485_get_response: after py 172: stock [py 172] ours []',
     *S485_ERROR_TAG),
    (S485, 'Serialhdl_485.raw_send pw_Serialhdl_485_raw_send: after py 142: stock [] ours [py 133]',
     *S485_ERROR_TAG),
    (S485, 'Serialhdl_485.stats Serialhdl_485_stats: after py 137: stock [py 137] ours []',
     *S485_ERROR_TAG),
    (S485, 'Serialhdl_485.stats Serialhdl_485_stats: after py 137: stock [] ours [py 131]',
     *S485_ERROR_TAG),
    # The condition and goto differences as they were read in both listings, with the reasons in full.
    (RACK, 'FilamentRackWrapper.blow FilamentRackWrapper_blow: conditions: at #22: stock [==] ours [!=]',
     "same (read): `'SET_PIN ... %.2f' % fan0_value` result check inverted with branches swapped: stock error "
     'first (py 384), ours body first, error after (py 389, a2 0x185)',
     'stock blow.c:192-221; ours blow.c:195-225'),
    (RACK, 'FilamentRackWrapper.blow FilamentRackWrapper_blow: gotos: stock 12 ours 13',
     "same (read): ours' two-line statements (fan0_value 383/384, last call 388/389) get one error tail per line "
     "(LAB_0000d5a8/LAB_0000d60c, LAB_0000d6bc from :177 and :220); stock's one-line statements share one tail "
     'each',
     'stock blow.c:23-53,180-226; ours blow.c:21-60,169-227; klipper/deviations.md 2 (our line numbers)'),
    (RACK, 'FilamentRackWrapper.check_rfid_valid FilamentRackWrapper_check_rfid_valid: gotos: stock 45 ours 46',
     "same (read): ours' respond_info spans 155-156, so the `%` failure has its own tail (iVar6 0x9c, goto "
     ":711); stock's shares line 141's tail (:704-707 -> :759-763); both are caught by the same `except Exception`",
     'stock check_rfid_valid.c:704-763; ours check_rfid_valid.c:704-766; klipper/deviations.md 2 (our line numbers)'),
    (RACK, 'FilamentRackWrapper.cmd_filament_rack_modify FilamentRackWrapper_cmd_filament_rack_modify: conditions: '
           'at #56: stock [] ours [!=]',
     'same (read): logging.info getattr check inverted (stock `==`, error py 477; ours `!=`, error :724 py 498); '
     'difflib paired stock :604 with ours :608 because only operators are compared',
     'stock cmd_filament_rack_modify.c:603-606; ours cmd_filament_rack_modify.c:603-604,724-730; alignment: pairs '
     'stock :604 with ours :608'),
    (RACK, 'FilamentRackWrapper.cmd_filament_rack_modify FilamentRackWrapper_cmd_filament_rack_modify: conditions: '
           'at #57: stock [==; ==] ours [!=]',
     'same (read): stock :611 PyTuple_New == ours :608; stock :623 PyUnicode_Format `==` vs ours :620 `!=`, '
     'inverted with branches swapped (ours error :716 py 499)',
     'stock cmd_filament_rack_modify.c:610-625,719; ours cmd_filament_rack_modify.c:607-620,713-722; alignment: '
     'pairs stock :604 with ours :608'),
    (RACK, 'FilamentRackWrapper.cmd_filament_rack_modify FilamentRackWrapper_cmd_filament_rack_modify: gotos: '
           'stock 18 ours 20',
     "same (read): ours' logging.info spans 498-499: separate tails for py 498 (LAB_0000f248, :714) and 499 "
     '(:722); stock one tail for 477',
     'stock cmd_filament_rack_modify.c:717-728; ours cmd_filament_rack_modify.c:711-731; klipper/deviations.md 2 (our '
     'line numbers)'),
    (RACK, 'FilamentRackWrapper.cmd_filament_rack_set_temp FilamentRackWrapper_cmd_filament_rack_set_temp: gotos: '
           'stock 12 ours 11',
     "same (read): ours' two statements reproduce stock's inline max: get() first, then "
     'get(type=remain_material.type), RichCompare(first, second, Py_GT) keeps the first if greater else the second '
     "(ties return the type= result on both); the goto count is the 374/376 tail split vs stock's single 356 tail",
     'stock cmd_filament_rack_set_temp.c:99,153,162,171-177; ours cmd_filament_rack_set_temp.c:98,149,157,168-173'),
    (RACK, 'FilamentRackWrapper.cmd_restore_fan FilamentRackWrapper_cmd_restore_fan: conditions: at #6: stock [==] '
           'ours [!=]',
     'same (read): run_script_from_command getattr check inverted (ours error :168 py 399)',
     'stock cmd_restore_fan.c:118-121; ours cmd_restore_fan.c:118-119,168-171'),
    (RACK, 'FilamentRackWrapper.cmd_restore_fan FilamentRackWrapper_cmd_restore_fan: conditions: at #10: stock '
           '[==] ours [!=]',
     'same (read): `%` format result check inverted (ours error :163 py 400)',
     'stock cmd_restore_fan.c:140-142; ours cmd_restore_fan.c:137,163-166'),
    (RACK, 'FilamentRackWrapper.cmd_restore_fan FilamentRackWrapper_cmd_restore_fan: gotos: stock 5 ours 8',
     "same (read): ours' call spans 399-400: tails for py 399 (LAB_0000cadc) and 400 plus the SetAttr tail goto "
     '(:110)',
     'stock cmd_restore_fan.c:85-173; ours cmd_restore_fan.c:85-172; klipper/deviations.md 2 (our line numbers)'),
    (RACK, 'FilamentRackWrapper.cmd_save_fan FilamentRackWrapper_cmd_save_fan: conditions: at #5: stock [==] ours '
           '[!=]',
     'same (read): `last_value` getattr check inverted (ours error :142 py 393)',
     'stock cmd_save_fan.c:107-111; ours cmd_save_fan.c:106-107,142-146'),
    (RACK, 'FilamentRackWrapper.cmd_save_fan FilamentRackWrapper_cmd_save_fan: gotos: stock 5 ours 6',
     "same (read): ours' fan0_last_value assignment spans 393-394: extra py 394 tail goto (:140)",
     'stock cmd_save_fan.c:99-147; ours cmd_save_fan.c:99-147; klipper/deviations.md 2 (our line numbers)'),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: conditions: at #23: stock '
           '[==] ours [!=]',
     'same (read): target_temp getattr check inverted (ours error :514 py 229)',
     'stock cmd_set_cool_temp.c:273-278; ours cmd_set_cool_temp.c:269-270,514-515'),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: conditions: at #29: stock '
           '[] ours [!=; ==; <; ==; ==; ==; == || ==; !=]',
     'same (read): ours :315 min_extrude_temp getattr (inverted vs stock :324), :318 RichCompare (inverted vs '
     'stock :331), :325 IsTrue, :335 `>= false` entering the M104 S140 block that stock places after SET_GCODE '
     '(:476-516); flow is SET_GCODE then M104 S140 on both, M104 S140 alone when false',
     'stock cmd_set_cool_temp.c:324-345,476-516; ours cmd_set_cool_temp.c:315-377'),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: conditions: at #31: stock '
           '[<; !=; ==; ==] ours []',
     'same (read): stock :335/:345/:347/:355 = ours :325/:335 (inverted)/:379/:385 (run_script getattr inverted)',
     'stock cmd_set_cool_temp.c:335-360; ours cmd_set_cool_temp.c:325-385,495'),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: conditions: at #43: stock '
           '[==] ours [!=]',
     'same (read): SET_GCODE `%` format check inverted (ours error :483 py 234)',
     'stock cmd_set_cool_temp.c:430-434; ours cmd_set_cool_temp.c:455,483-485'),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: conditions: at #46: stock '
           '[==; ==; == || ==; !=] ours []',
     "same (read): stock's M104 S140 block (gcode, run_script, unpack, result) is ours :338-:366, reached by "
     "ours' :477 jump after SET_GCODE",
     'stock cmd_set_cool_temp.c:476-516; ours cmd_set_cool_temp.c:336-377,477'),
    (RACK, 'FilamentRackWrapper.cmd_set_cool_temp FilamentRackWrapper_cmd_set_cool_temp: gotos: stock 12 ours 17',
     "same (read): split tails of ours' multi-line `>=` (229/230) and SET_GCODE call (231/234) plus the moved "
     "block's back-jump (:477)",
     'stock cmd_set_cool_temp.c (12); ours cmd_set_cool_temp.c (17); klipper/deviations.md 2 (our line numbers)'),
    (RACK, 'FilamentRackWrapper.get_material_target_speed FilamentRackWrapper_get_material_target_speed: gotos: '
           'stock 67 ours 68',
     "same (read): ours' respond_info `%` sits on line 300 and gets its own tail (:978-985); stock's shares "
     "281's; the max_volumetric_speed split (292/293) keeps the count (stock 279:9 = ours 292:6+293:3)",
     'stock get_material_target_speed.c:958-983; ours get_material_target_speed.c:820-828,922,978-985; '
     'klipper/deviations.md 2 (our line numbers)'),
    (RACK, 'FilamentRackWrapper.get_material_target_temp FilamentRackWrapper_get_material_target_temp: conditions: '
           'at #116: stock [] ours [!=]',
     'same (read): match test result: stock `if (iVar10 == 0) goto out`, ours `if (iVar10 != 0) {...break}` - '
     'inverted with branches swapped',
     'stock get_material_target_temp.c:1247,1290; ours get_material_target_temp.c:1253-1301'),
    (RACK, 'FilamentRackWrapper.get_material_target_temp FilamentRackWrapper_get_material_target_temp: conditions: '
           'at #119: stock [!=] ours []',
     'same (read): int(nozzle_temp) result: stock `!= NULL` -> shared success tail LAB_0001643c, ours `== NULL` '
     '-> error py 266 (inverted); `max is False` is the same pointer test (:1248/:1254) and the same operands '
     '(nozzle_temp vs maxTemp)',
     'stock get_material_target_temp.c:1248-1267; ours get_material_target_temp.c:1254-1272'),
    (RACK, 'FilamentRackWrapper.get_material_target_temp FilamentRackWrapper_get_material_target_temp: conditions: '
           'at #121: stock [!=] ours [==]',
     'same (read): int(nozzle_max_temp) result: stock `!= NULL goto` success tail, ours `== NULL` error py 267; '
     'both inside the try, both caught by `except Exception`',
     'stock get_material_target_temp.c:1269-1288; ours get_material_target_temp.c:1273-1300'),
    (RACK, 'FilamentRackWrapper.get_material_target_temp FilamentRackWrapper_get_material_target_temp: gotos: '
           'stock 75 ours 74',
     "same (read): -1: stock's three gotos for the shared success tail and exit (:1247, :1278, :1288) vs ours' "
     'two (:1270, :1291); maxTemp tail renamed (stock :1205/:1215, ours :1209/:1218)',
     'stock get_material_target_temp.c:1205-1290; ours get_material_target_temp.c:1209-1303'),
    (RACK, 'FilamentRackWrapper.get_material_type FilamentRackWrapper_get_material_type: gotos: stock 62 ours 63',
     "same (read): ours' respond_info `%` on line 331 gets its own tail (:973-979), stock's shares 312's "
     '(:952-1000)',
     'stock get_material_type.c:930-1022; ours get_material_type.c:929-1020; klipper/deviations.md 2 (our line '
     'numbers)'),
    (RACK, 'FilamentRackWrapper.is_different_type_material FilamentRackWrapper_is_different_type_material: '
           'conditions: at #8: stock [!=] ours [==]',
     'same (read): get_material_type() result check inverted (ours error :105 py 344); constants GOT+0x208/0x220 '
     '(stock) and +0x210/0x228 (ours) resolve to _Py_FalseStruct/_Py_TrueStruct (objdump -R stock 0x3ff9c/0x3ffb4, '
     'ours 0x40f98/0x40fb0)',
     'stock is_different_type_material.c:92-128; ours is_different_type_material.c:104-145'),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: conditions: at #15: '
           'stock [==] ours [!=]',
     'same (read): loop head: stock `if (self.printer == NULL) goto error` with a back-edge goto, ours the same '
     'test as the `while` condition (exit -> error :625 py 360)',
     'stock quickly_wait_heating.c:190-193,425,660-668; ours quickly_wait_heating.c:190-191,625-629'),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: conditions: at #33: '
           'stock [==; ==] ours [!=]',
     'same (read): window test result: stock `== 0` -> pause block first, ours `!= 0` -> can_extrude block '
     'first, pause block after (:536); chained compare identical (:303-325 vs :305-327)',
     'stock quickly_wait_heating.c:326-339; ours quickly_wait_heating.c:328-338,536-538'),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: conditions: at #40: '
           'stock [==; == || ==; ==; ==; ==; ==; == || ==] ours []',
     'same (read): stock #40-#42 are the pause block (= ours :592,:600,:615), #43-#46 the can_extrude getattr '
     'chain (= ours :340,:347,:354,:361); difflib pairs stock :463 with ours :382 across statements',
     'stock quickly_wait_heating.c:393-449; ours quickly_wait_heating.c:340-361,592-615; alignment: pairs stock '
     '#47 :463 (get_heater result) with ours #39 :382 (can_extrude getattr)'),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: conditions: at #48: '
           'stock [==] ours []',
     'same (read): can_extrude getattr check inverted (stock :466 `==`, ours :382 `!=`, error :525 py 364); '
     'get_heater() result likewise (stock :463 `!=`, ours :375 `==`)',
     'stock quickly_wait_heating.c:463-470; ours quickly_wait_heating.c:375-382,525; alignment: pairs stock #47 '
     ':463 (get_heater result) with ours #39 :382 (can_extrude getattr)'),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: conditions: at #63: '
           'stock [] ours [==; ==; ==; ==; == || ==; ==; ==; == || ==; ==]',
     "same (read): ours' pause block (reactor.pause(reactor.monotonic() + 0.5), back to the loop) = stock "
     ':337-:425',
     'stock quickly_wait_heating.c:337-425; ours quickly_wait_heating.c:536-623'),
    (RACK, 'FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: gotos: stock 34 '
           'ours 32',
     "same (read): -2: ours' while-loop structuring absorbs stock's loop-head and back-edge gotos; ours' 363/364 "
     'split adds tails (per-tag stock 348:8+350:8 vs ours 363:5+364:3+366:7)',
     'stock quickly_wait_heating.c (34); ours quickly_wait_heating.c (32)'),
    (RACK, 'RemainMaterial.__init__ RemainMaterial___init__: gotos: stock 4 ours 5',
     "same (read): ours' os.path.join(...) spans 17-18: the base_dir lookup failure gets a py 18 tail (goto "
     ':140)',
     'stock RemainMaterial.__init__.c:135-139; ours RemainMaterial.__init__.c:135-140; klipper/deviations.md 2 (our '
     'line numbers)'),
    (RACK, 'RemainMaterial.get_velocity RemainMaterial_get_velocity: conditions: at #6: stock [==] ours [!=]',
     "same (read): lookup_object('filament_rack') result check inverted (ours error :125 py 60). Ours' impl is "
     'the .isra clone behind a 2-insn pw (objdump ours 0x221f0 mov r0,r1; b 0x21e8c)',
     'stock RemainMaterial.get_velocity.c:71-75; ours RemainMaterial.get_velocity.c:72,125-127'),
    (RACK, 'RemainMaterial.get_velocity RemainMaterial_get_velocity: conditions: at #11: stock [==] ours [!=]',
     'same (read): get_material_target_speed(type=...) result check inverted (ours error :117 py 61)',
     'stock RemainMaterial.get_velocity.c:107-110; ours RemainMaterial.get_velocity.c:101,117'),
    (RACK, 'RemainMaterial.get_velocity RemainMaterial_get_velocity: gotos: stock 0 ours 3',
     "same (read): ours' statement spans 60-61: three gotos pick a2 60/61; stock one tail at 55",
     'stock RemainMaterial.get_velocity.c:134-139; ours RemainMaterial.get_velocity.c:93-133; klipper/deviations.md 2 '
     '(our line numbers)'),
    (S485, 'Serial_485_Wrapper.__init__ Serial_485_Wrapper___init__: conditions: at #109: stock [==] ours []',
     "known difference: stock line 214 reads self.printer again for lookup_object('gcode') (stock "
     ':989-997, decode.md:373); ours line 197 uses the local `printer`. Input: a printer whose add_object(name, '
     'obj) or register_event_handler(event, cb) - both receive the wrapper or its bound methods before line 214 - '
     "rebinds obj.printer to Q: stock sets self.gcode = Q.lookup_object('gcode'), ours the original printer's; if "
     'it deletes obj.printer, stock raises AttributeError and ours does not. Also a subclass whose `printer` '
     'property returns another object than the one assigned. Differs with a printer object (test double, wrapped '
     "Printer) whose add_object or register_event_handler rebinds or deletes the wrapper's `printer`; klippy's own "
     'Printer does neither.',
     'stock Serial_485_Wrapper.__init__.c:989-1009; ours Serial_485_Wrapper.__init__.c:991-1009; '
     'notes/issues/serial_485_wrapper.md "`__init__` uses the local `printer` where stock reads `self.printer`"'),
    (S485, 'Serial_485_Wrapper.__init__ Serial_485_Wrapper___init__: gotos: stock 41 ours 42',
     'same (read): +1 is ours\' register_event_handler("klippy:firmware_restart", ...) spanning 195-196: the '
     '_firmware_restart getattr failure gets a py 196 tail (goto :910); the self.printer difference adds no '
     'goto',
     'stock Serial_485_Wrapper.__init__.c:901-907; ours Serial_485_Wrapper.__init__.c:901-910; klipper/deviations.md '
     '2 (our line numbers)'),
    (S485, 'Serial_485_Wrapper.is_exist_in_send_list Serial_485_Wrapper_is_exist_in_send_list: conditions: at #17: '
           'stock [==] ours [!=]',
     'same (read): stock inlines the bool of `in` from GOT+0x1fc/+0x214 (_Py_FalseStruct/_Py_TrueStruct, objdump '
     '-R 0x30f90/0x30fa8); ours calls __Pyx_PyBool_FromLong (objdump ours 0x8648: same GOT slots 0x2ff90/0x2ffa8, '
     'INCREF, never NULL), so its `!= 0` test always passes',
     'stock Serial_485_Wrapper.is_exist_in_send_list.c:231-243; ours '
     'Serial_485_Wrapper.is_exist_in_send_list.c:242-255'),
    (S485, 'Serial_485_Wrapper.is_exist_in_send_list Serial_485_Wrapper_is_exist_in_send_list: gotos: stock 9 ours '
           '10',
     'same (read): the extra goto is that never-failing check (:251)',
     'stock Serial_485_Wrapper.is_exist_in_send_list.c:244; ours '
     'Serial_485_Wrapper.is_exist_in_send_list.c:247-251'),
    (S485, 'Serialhdl_485._bg_thread Serialhdl_485__bg_thread: conditions: at #71: stock [==] ours [!=]',
     "same (read): response.msg[ADDR_POS] result check inverted; ours' two-line statement (58-59) puts GetItem "
     'failures on py 59 (a2 0x3b) and str/add on 58 (0x3a); inside the try, caught and logged as err on both',
     'stock Serialhdl_485._bg_thread.c:658-688; ours Serialhdl_485._bg_thread.c:657-689'),
    (S485, 'Serialhdl_485._bg_thread Serialhdl_485__bg_thread: gotos: stock 75 ours 76',
     'same (read): +1 is the py 58 tail in ours (:684)',
     'stock Serialhdl_485._bg_thread.c:682-691; ours Serialhdl_485._bg_thread.c:678-690; klipper/deviations.md 2 (our '
     'line numbers)'),
    (S485, 'Serialhdl_485.disconnect Serialhdl_485_disconnect: conditions: at #34: stock [!=; !=] ours [==; ==]',
     'same (read): iterator end of `for pn in send_notifications.values()`: stock "if error set { if '
     'StopIteration clear; else fail }", ours "if no error goto end; if not StopIteration fail; clear" - the same '
     '__Pyx_IterFinish logic laid out the other way',
     'stock Serialhdl_485.disconnect.c:327-339; ours Serialhdl_485.disconnect.c:327-339'),
    (S485, 'Serialhdl_485.stats Serialhdl_485_stats: conditions: at #0: stock [==] ours []',
     'same (read): alignment artifact: stock :84 has the identical ours :84 (`serialqueue` getattr NULL); the '
     "real differences are 67's",
     'stock Serialhdl_485.stats.c:84; ours Serialhdl_485.stats.c:84; alignment: stock :84 has an identical ours '
     ':84; the real pair is stock :112/:123 vs ours :112/:116'),
    (S485, 'Serialhdl_485.stats Serialhdl_485_stats: conditions: at #5: stock [] ours [==]',
     'same (read): get_stats getattr check (stock :112 `==`, ours :112 `!=`) and the serialqueue argument '
     'getattr (stock :123 `!=`, ours :116 `==`) inverted with branches swapped; the call spans two lines on both '
     'sides',
     'stock Serialhdl_485.stats.c:111-125; ours Serialhdl_485.stats.c:111-123'),
    (S485, '_module module_exec: conditions: at #54: stock [] ours [==]',
     "known difference: ours' `class Serialhdl_485(object)` adds the CalculateMetaclass NULL check "
     '(ours :500-508); the cited ours :529 is an alignment artifact (identical to stock :523). Differs '
     'only with builtins.object rebound or deleted before import, or at a MemoryError during import.',
     'stock _module.c:501-509; ours _module.c:500-517; alignment: ours :529 identical to stock :523; the extra is '
     'ours :501; notes/issues/serial_485_wrapper.md "Our classes name `(object)`, stock\'s name no base"'),
    (S485, '_module module_exec: conditions: at #87: stock [] ours [==]',
     'known difference: same for `class Serial_485_Wrapper(object)` (ours :776-784). Differs only '
     'with builtins.object rebound or deleted before import, or at a MemoryError during import.',
     'stock _module.c:797-805; ours _module.c:776-793; notes/issues/serial_485_wrapper.md "Our classes name '
     '`(object)`, stock\'s name no base"'),
    (S485, '_module module_exec: gotos: stock 102 ours 104',
     'known difference: +2 = one CalculateMetaclass tail per class (per-tag stock 17:3/193:3 vs '
     'ours 25:4/181:4, all other tags equal) - same cause as the class entries above. '
     'Differs only with builtins.object rebound or deleted before import, or at a MemoryError during import.',
     'stock _module.c:42-1188 (102); ours _module.c:42-1144 (104); notes/issues/serial_485_wrapper.md "Our classes '
     'name `(object)`, stock\'s name no base"'),
    (S485, '_module entry: conditions: at #2: stock [] ours [!=]',
     'known difference: ours looks up builtins.object at import; stock caches OSError, IOError, hex '
     'only - same cause as the class entries above. Differs only with builtins.object rebound or deleted '
     'before import, or at a MemoryError during import.',
     'stock _module.c:1188-1202; ours _module.c:1144-1162; notes/issues/serial_485_wrapper.md "Our classes name '
     '`(object)`, stock\'s name no base"'),
    (S485, '_module FUN#4: conditions: at #0: stock [!= && != && != && != && != && != && != && != && != && != && '
           '!= && != && != && != && != && != && != && != && != && != && != && != && != && != && != && != && != && '
           '!= && != && != && != && != && != && != && != && != && != && != && != && != && != && != && != && != && '
           '!= && != && != && != && != && != && != && != && != && !=] ours [!= && != && != && != && != && != && != '
           '&& != && != && != && != && != && != && != && != && != && != && != && != && != && != && != && != && != '
           '&& != && != && != && != && != && != && != && != && != && != && != && != && != && != && != && != && != '
           '&& != && != && != && != && != && != && != && != && != && != && != && != && != && != && !=]',
     'known difference: two extra PyTuple_Pack(1, builtin_object) checks - same cause as the class entries above. '
     'Differs only with builtins.object rebound or deleted before import, or at a MemoryError during import.',
     'stock _module.c:1256-1460; ours _module.c:1225,1288; notes/issues/serial_485_wrapper.md "Our classes name '
     '`(object)`, stock\'s name no base"'),
]

HEADER = re.compile(r'// (\S+) @ (\S+) (?:py_line \[([\d, ]*)\]|(DECOMPILE FAILED: .*))$')
LEGEND = re.compile(r'//   (\S+) = (.*)$')
CONSTANT = re.compile(r'(?:PyLong_FromLong|PyFloat_FromDouble|PyTuple_Pack|GetBuiltinName)\(.*\)$')
TOKEN = re.compile(r'/\* py (\d+) \*/|/\*.*?\*/|("(?:[^"\\\n]|\\.)*")'
                   r'|(\'(?:[^\'\\\n]|\\.)*\'|0x[0-9a-fA-F]+|\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)[UuLl]*'
                   r'|([A-Za-z_]\w*)|(\S)', re.S)
ADDRESS = re.compile(r'_(?:0x)?[0-9a-f]{8}(?![0-9A-Za-z])')
NAMED_ADDRESS = re.compile(r'(?:@ |_)(?:0x)?([0-9a-f]{8})(?![0-9A-Za-z])')
LOCAL = re.compile(r'[a-z]+Var\d+|local_\w+|param_\d+|a\d+(?:_\d+)?|(?:in|extraout|unaff)_\w+|\w*Stack_\w+')
JUMP = re.compile(r'(?:LAB|switchD|caseD)(?:_\w*)?|code_r0x[0-9a-f]+')
UNNAMED = re.compile(r'(?:FUN|func|thunk_FUN)(?:#\d+)?')
CONDITION = re.compile(r'\b(?:if|while|for)\s*\(')
OPERATOR = re.compile(r'==|!=|<=|>=|&&|\|\||->|<<|>>|[<>]|!')
QUOTED = re.compile(r'"(?:[^"\\\n]|\\.)*"|/\*.*?\*/', re.S)
C_WORDS = {'if', 'else', 'while', 'do', 'for', 'switch', 'case', 'default', 'break', 'continue', 'goto', 'return',
           'sizeof', 'void', 'undefined', 'undefined1', 'undefined2', 'undefined4', 'undefined8', 'int', 'uint',
           'char', 'uchar', 'short', 'ushort', 'long', 'ulong', 'longlong', 'ulonglong', 'bool', 'byte', 'word',
           'dword', 'qword', 'float', 'double', 'float10', 'code'}
# Refcounting follows the calls it guards, and Ghidra merges or copies each function's one AddTraceback per
# error path: inside these calls only AddTraceback's py_line argument is kept.
SILENT = {'Py_INCREF', 'Py_DECREF', 'Py_XINCREF', 'Py_XDECREF', 'AddTraceback'}
# The argument that is a Python line number, by its 0-based position.
LINE_ARGUMENT = {'AddTraceback': 2, 'PyCode_New': 13}


class FormatError(Exception):
    """A decompile file this tool cannot read, with the file and line."""


# The largest decompile file is 264 KB (the rack's FilamentRackWrapper.__init__.c); the cap bounds any other.
MAX_FILE = 16 << 20


def read_file(path):
    """A decompile file's bytes: a regular file, not a link, at most MAX_FILE bytes; FormatError otherwise."""
    try:
        # O_NONBLOCK: opening a FIFO for reading would otherwise wait for a writer.
        with open(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), 'rb') as f:
            if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):
                raise FormatError(f'{path}: not a regular file')
            data = f.read(MAX_FILE + 1)
    except OSError as e:
        raise FormatError(f'{path}: cannot read: {e.strerror}') from e
    if len(data) > MAX_FILE:
        raise FormatError(f'{path}: larger than {MAX_FILE} bytes')
    return data


def read_side(root):
    """{method: [(function, py_line list or failure text, body)]}, the labels of all files, the highest address the
    files name and the layout: a digest of the function addresses."""
    methods, legend, top, addresses = {}, {}, 0, set()
    for path in sorted(Path(root).glob('*.c')):
        functions, current = [], None
        try:
            text = read_file(path).decode()
        except UnicodeDecodeError as e:
            raise FormatError(f'{path}: not UTF-8 at byte {e.start}') from e
        top = max([top] + [int(a, 16) for a in NAMED_ADDRESS.findall(text)])
        lines = text.split('\n')
        for number, line in enumerate(lines, 1):
            header = HEADER.match(line)
            if (header or line == '// labels') and current:
                functions.append((current[0], current[1], '\n'.join(current[2])))
                current = None
            if header:
                py = header.group(4) or [int(n) for n in header.group(3).replace(',', ' ').split()]
                current = (ADDRESS.sub('', header.group(1)), py, [])
                addresses.add(header.group(2))
            elif line == '// labels':
                for n, entry in enumerate(lines[number:], number + 1):
                    label = LEGEND.match(entry)
                    if entry and (not label or legend.setdefault(label.group(1), label.group(2)) != label.group(2)):
                        raise FormatError(f'{path}:{n}: not a legend line, or a label with two values: {entry!r}')
                break
            elif current:
                current[2].append(line)
            elif line.strip():
                raise FormatError(f'{path}:{number}: text before the first function header: {line!r}')
        if current:
            functions.append((current[0], current[1], '\n'.join(current[2])))
        methods[path.stem] = functions
    if not methods:
        raise FormatError(f'{root}: no decompile files (*.c)')
    return methods, legend, top, hashlib.sha256(' '.join(sorted(addresses)).encode()).hexdigest()[:16]


def resolve(label, legend, depth=0):
    """A label's value, with the labels inside a constant's value resolved in turn and its addresses left out."""
    if depth > 8:
        raise FormatError(f'label {label} nests more than 8 deep')
    value = legend[label]
    if not CONSTANT.match(value):
        return value
    return re.sub(r'[A-Za-z_]\w*', lambda m: resolve(m.group(), legend, depth + 1) if m.group() in legend
                  else ADDRESS.sub('', m.group()), value)


def normalized(literal, top):
    """A literal's value; ADDR for one inside the side's named addresses. Ghidra prints a data address passed as
    an argument as a number (CythonDecompile turns pointer inference off); Python ints reach code as labels."""
    if literal[:2] != '0x' and not literal.isdigit():
        return literal
    value = int(literal, 16) if literal[:2] == '0x' else int(literal)
    return 'ADDR' if 0x10000 <= value <= top else str(value)


def events(body, legend, top, names=None):
    """The event list of one function body, from its first '{' on. An unnamed callee is `call FUN@<address>`, or
    `call <name>` where names ({address: name}) has it."""
    tokens = list(TOKEN.finditer(body, body.find('{') + 1 if '{' in body else len(body)))
    out, frames, star_closed = [], [], False  # a frame: [call name or None, opener index, commas so far]
    for i, m in enumerate(tokens):
        py, string, literal, ident, punct = m.groups()
        prev = tokens[i - 1].group() if i else ''
        nxt = tokens[i + 1].group() if i + 1 < len(tokens) else ''
        muted = any(frame[0] in SILENT for frame in frames)
        if py:
            out.append(f'py {py}')
        elif punct == '(':
            call = None
            if i and tokens[i - 1].group(4) and prev not in C_WORDS:
                call = ADDRESS.sub('', prev)
                address = NAMED_ADDRESS.search(prev)
                if UNNAMED.fullmatch(call) and address:
                    call = (names or {}).get(int(address.group(1), 16), f'{call}@{address.group(1)}')
            elif prev == ')' and star_closed:
                call = '*'
            if call and not muted and call not in SILENT:
                out.append(f'call {call}')
            frames.append([call, i, 0])
        elif punct == ')':
            star_closed = bool(frames) and tokens[frames.pop()[1] + 1].group() == '*'
        elif punct == ',' and frames:
            frames[-1][2] += 1
        elif literal:
            negative = prev == '-' and i > 1 and tokens[i - 2].group() in ('(', ',')
            if not (frames and frames[-1][0] and nxt in (',', ')') and (negative or prev in ('(', ','))):
                continue
            value = ('-' if negative else '') + normalized(literal, top)
            if LINE_ARGUMENT.get(frames[-1][0]) == frames[-1][2] and value.lstrip('-').isdigit():
                out.append(f'py {value}')
            elif not muted:
                out.append(f'lit {value}')
        elif string and not muted:
            out.append(f'str {string}')
        elif ident and nxt != '(' and not muted:
            name = ADDRESS.sub('', ident)
            label = ident if ident in legend else ident[1:] if ident[:1] == '_' and ident[1:] in legend else None
            if label:
                out.append('ref ' + resolve(label, legend))
            elif name not in C_WORDS and not LOCAL.fullmatch(name) and not JUMP.fullmatch(name):
                out.append(f'sym {name}')
    return out


def conditions(body):
    """Each if, while and for condition's comparison and logical operators in text order ('truth' for none), and
    the number of gotos."""
    text = QUOTED.sub('', body)
    out = []
    for m in CONDITION.finditer(text):
        depth, end = 1, m.end()
        while depth and end < len(text):
            depth += {'(': 1, ')': -1}.get(text[end], 0)
            end += 1
        ops = [op for op in OPERATOR.findall(text, m.end(), end - 1) if op not in ('->', '<<', '>>')]
        out.append(' '.join(ops) or 'truth')
    return out, len(re.findall(r'\bgoto\b', text))


def by_name(functions):
    """{function name, a repeat numbered from #2: (py_line list or failure text, body)}."""
    out, seen = {}, {}
    for name, py, body in functions:
        seen[name] = seen.get(name, 0) + 1
        out[name if seen[name] == 1 else f'{name}#{seen[name]}'] = (py, body)
    return out


def unnamed_call(event):
    """A call to a function Ghidra left unnamed and no table names."""
    return event.startswith('call ') and '@' in event


def key(event):
    """What an event is aligned by: a py line without its number, an unnamed callee without its address."""
    if event.startswith('py '):
        return 'py'
    return event.split('@')[0] if unnamed_call(event) else event


def partners(a, b, ea, eb):
    """{stock function: our function}: named ones by name, unnamed ones greedily by their most similar events."""
    out = {f: f for f in a if f in b and not UNNAMED.fullmatch(f)}
    ua, ub = [f for f in a if UNNAMED.fullmatch(f)], [g for g in b if UNNAMED.fullmatch(g)]
    for _, f, g in sorted((-difflib.SequenceMatcher(None, [key(e) for e in ea[f]], [key(e) for e in eb[g]],
                                                    autojunk=False).ratio(), f, g)
                          for f in ua for g in ub):
        if f not in out and g not in out.values():
            out[f] = g
    return out


def compare(stock_dir, our_dir, table=None):
    """{method: [finding as printed]} over the methods of both sides, and under `(callees)` each unnamed callee
    that pairs with more than one on the other side or, given a table (a CALLEES entry), is not in it."""
    stock, stock_legend, stock_top, stock_layout = read_side(stock_dir)
    ours, our_legend, our_top, our_layout = read_side(our_dir)
    names = ({}, {})
    if table:
        layouts, callees = table
        if layouts != (stock_layout, our_layout):
            raise FormatError(f'the callee table is for the layouts {layouts}, the decompiles have '
                              f'{(stock_layout, our_layout)}')
        names = ({s: n for n, s, _ in callees if s is not None}, {o: n for n, _, o in callees if o is not None})
    findings, callee_pairs, unnamed = {}, set(), (set(), set())
    for method in sorted(stock.keys() | ours.keys()):
        found = findings[method] = []
        if method not in ours or method not in stock:
            found.append(f'{method}: only in {"stock" if method in stock else "ours"}')
            continue
        a, b = by_name(stock[method]), by_name(ours[method])
        all_a = {f: [] if isinstance(py, str) else events(body, stock_legend, stock_top, names[0])
                 for f, (py, body) in a.items()}
        all_b = {g: [] if isinstance(py, str) else events(body, our_legend, our_top, names[1])
                 for g, (py, body) in b.items()}
        for seen, functions in zip(unnamed, (all_a, all_b)):
            seen.update(e[5:] for es in functions.values() for e in es if unnamed_call(e))
        partner = partners(a, b, all_a, all_b)
        found += [f'{method} {f}: only in stock' for f in a if f not in partner]
        found += [f'{method} {g}: only in ours' for g in b if g not in partner.values()]
        for function in [f for f in a if f in partner]:
            other = partner[function]
            where = f'{method} {function}' + ('' if other == function else f' (ours {other})')
            (py_a, body_a), (py_b, body_b) = a[function], b[other]
            if isinstance(py_a, str) or isinstance(py_b, str):
                found.append(f'{where}: stock {py_a if isinstance(py_a, str) else "decompiled"}, '
                             f'ours {py_b if isinstance(py_b, str) else "decompiled"}')
                continue
            ea, eb = all_a[function], all_b[other]
            # Our source keeps stock's statement order but not its line numbers: py events align by position, and
            # the line pairs they give must keep their order; a statement may span several lines on either side.
            keys = [[key(e) for e in side] for side in (ea, eb)]
            pairs = set()
            for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, *keys, autojunk=False).get_opcodes():
                if tag == 'equal':
                    pairs.update((ea[i], eb[j]) for i, j in zip(range(i1, i2), range(j1, j2)) if ea[i][:3] == 'py ')
                    callee_pairs.update((ea[i][5:], eb[j][5:]) for i, j in zip(range(i1, i2), range(j1, j2))
                                        if unnamed_call(ea[i]))
                else:
                    after = next((e for e in reversed(ea[:i1]) if e.startswith('py ')), 'py none')
                    found.append(f'{where}: after {after}: stock [{"; ".join(ea[i1:i2])}] '
                                 f'ours [{"; ".join(eb[j1:j2])}]')
            ordered = sorted((int(x[3:]), int(y[3:])) for x, y in pairs)
            found += [f'{where}: line order: stock {a1} with ours {b1}, then stock {a2} with ours {b2}'
                      for (a1, b1), (a2, b2) in zip(ordered, ordered[1:]) if b2 < b1]
            (ca, ga), (cb, gb) = conditions(body_a), conditions(body_b)
            found += [f'{where}: conditions: at #{i1}: stock [{"; ".join(ca[i1:i2])}] ours [{"; ".join(cb[j1:j2])}]'
                      for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, ca, cb, autojunk=False).get_opcodes()
                      if tag != 'equal']
            if ga != gb:
                found.append(f'{where}: gotos: stock {ga} ours {gb}')
    module_wide = []
    for side, other, index in (('stock', 'ours', 0), ('ours', 'stock', 1)):
        partners_of = {}
        for pair in sorted(callee_pairs):
            partners_of.setdefault(pair[index], []).append(pair[1 - index])
        module_wide += [f'(callees): {side} {c} pairs with {other} {", ".join(m)}'
                        for c, m in partners_of.items() if len(m) > 1]
        if table:
            module_wide += [f'(callees): {side} {c} is not in the table' for c in sorted(unnamed[index])]
    if module_wide:
        findings['(callees)'] = module_wide
    return findings


def report(module, findings):
    """Printed lines and the exit status. Each DOCUMENTED entry covers one occurrence of its finding: 1 on an
    occurrence no entry covers, on an entry left over, or on a covered occurrence whose verdict is still pending."""
    entries = {}
    for m, finding, verdict, cite, *pending in DOCUMENTED:
        if m == module:
            entries.setdefault(finding, []).append(
                f'PENDING {finding} ({verdict}; {cite}) until {pending[0]}' if pending
                else f'documented: {finding} ({verdict}; {cite})')
    lines = []
    for method, method_findings in findings.items():
        lines += [entries[f].pop(0) if entries.get(f) else f'FINDING {f}'
                  for f in method_findings] or [f'same: {method}']
    lines += [f'FINDING documented but not found: {f}' for f, left in entries.items() for _ in left]
    failed = sum(line.startswith('FINDING') for line in lines)
    pending = sum(line.startswith('PENDING ') for line in lines)
    lines.append(f'{module}: {sum(m != "(callees)" for m in findings)} methods, '
                 f'{sum(not f for f in findings.values())} same, '
                 f'{sum(map(len, findings.values()))} differences, '
                 f'{sum(line.startswith("documented: ") for line in lines)} documented, {pending} pending, '
                 f'{failed} findings')
    return lines, int(failed + pending > 0)


def main(argv):
    if len(argv) != 4:
        print('usage: cython_method_diff.py <module> <stock dir> <our dir>', file=sys.stderr)
        return 2
    module, stock_dir, our_dir = argv[1:]
    for d in (stock_dir, our_dir):
        if not Path(d).is_dir():
            print(f'not a directory: {d}', file=sys.stderr)
            return 2
    try:
        lines, status = report(module, compare(stock_dir, our_dir, CALLEES.get(module)))
    except FormatError as e:
        print(e, file=sys.stderr)
        return 2
    print('\n'.join(lines))
    return status


if __name__ == '__main__':
    sys.exit(main(sys.argv))
