"""Contains audit for box_wrapper: every stock `in` / `not in` site keeps its operator in our source.

    python3 tests/klipper/box_wrapper_contains.py <our source>

Stock 1.1.8.0's 53 Contains calls (22 `in`, 31 `not in`; D final_118b, notes/box_wrapper.decode.md,
"Port constructs") map, function by function and in source order, onto the comparisons of ours that
Cython also compiles to the generic Contains. Our other `in` / `not in` sites are ones Cython lowers
differently, listed with the lowering: a literal tuple or list display becomes an `==` chain, a local
only ever bound to a dict or a set display is typed and becomes PyDict_ContainsTF or PySet_ContainsTF.
Fails on a count or operator that differs, or on a site of ours that is neither mapped nor lowered.
A generator expression's sites count for the function that holds it, as in D.
"""
import ast, sys

# (function, stock line, operator), in source order within each function
SITES = [
    ('BoxAction.break_move_to_cut', 3959, 'not in'),
    ('BoxAction.cut_hall_find_zero', 2691, 'not in'),
    ('BoxAction.go_to_extrude_pos', 2713, 'not in'),
    ('BoxAction.move_to_cut', 2547, 'not in'),
    ('BoxAction.move_to_safe_pos', 3188, 'not in'),
    ('BoxAction.z_down', 2519, 'not in'),
    ('BoxError.handle_event', 95, 'in'),
    ('BoxSave.recode_err', 1060, 'not in'),
    ('BoxSave.recode_err', 1060, 'not in'),
    ('BoxSave.recode_err', 1060, 'not in'),
    ('BoxSave.recode_err', 1073, 'not in'),
    ('BoxState.get_Tn_data', 786, 'in'),
    ('BoxState.get_Tn_data', 791, 'not in'),
    ('BoxState.get_Tn_inner_data', 844, 'in'),
    ('BoxState.get_Tn_inner_data', 851, 'not in'),
    ('BoxState.get_Tn_inner_data', 856, 'not in'),
    ('BoxState.get_tn_save_data', 972, 'not in'),
    ('BoxState.modify_Tn_data', 761, 'in'),
    ('BoxState.modify_Tn_data', 768, 'not in'),
    ('BoxState.modify_Tn_inner_data', 823, 'in'),
    ('BoxState.modify_Tn_inner_data', 831, 'not in'),
    ('BoxState.modify_Tn_inner_data', 836, 'not in'),
    ('BoxState.modify_tn_save_data', 961, 'not in'),
    ('BoxState.state_init', 746, 'in'),
    ('BoxState.update_same_material_list', 880, 'in'),
    ('BoxState.update_same_material_list', 880, 'in'),
    ('BoxState.update_same_material_list', 889, 'not in'),
    ('BoxState.update_tn_save_data', 927, 'not in'),
    ('MultiColorMeterialBoxWrapper.Tnn_retry_process', 4915, 'in'),
    ('MultiColorMeterialBoxWrapper.Tnn_retry_process', 4917, 'in'),
    ('MultiColorMeterialBoxWrapper.cmd_box_extrude_material', 4294, 'not in'),
    ('MultiColorMeterialBoxWrapper.cmd_extruder_extrude', 4308, 'not in'),
    ('MultiColorMeterialBoxWrapper.cmd_material_change_flush', 4350, 'not in'),
    ('MultiColorMeterialBoxWrapper.cmd_material_change_flush', 4351, 'not in'),
    ('MultiColorMeterialBoxWrapper.cmd_modify_Tnn_map', 5198, 'in'),
    ('MultiColorMeterialBoxWrapper.cmd_retrude_material_with_tnn', 5416, 'not in'),
    ('MultiColorMeterialBoxWrapper.error_clear', 4936, 'in'),
    ('MultiColorMeterialBoxWrapper.error_clear', 4939, 'not in'),
    ('MultiColorMeterialBoxWrapper.error_clear', 4940, 'not in'),
    ('MultiColorMeterialBoxWrapper.get_flush_len', 4464, 'in'),
    ('MultiColorMeterialBoxWrapper.get_flush_len', 4472, 'in'),
    ('MultiColorMeterialBoxWrapper.heart_process', 5606, 'in'),
    ('MultiColorMeterialBoxWrapper.is_different_type_material', 4421, 'not in'),
    ('MultiColorMeterialBoxWrapper.is_different_type_material', 4421, 'not in'),
    ('ParseData.get_rfid', 427, 'not in'),
    ('error.__init__', 128, 'not in'),
    ('error.__init__', 136, 'in'),
    ('error.__init__', 136, 'in'),
    ('error.__init__', 137, 'in'),
    ('error.__init__', 137, 'in'),
    ('error.__init__', 138, 'in'),
    ('error.__init__', 138, 'in'),
    ('error.__init__', 139, 'in'),
]


def own_nodes(fn):
    """The nodes of fn itself: nested functions are their own scope, comprehensions are not."""
    stack = list(ast.iter_child_nodes(fn))
    while stack:
        node = stack.pop()
        yield node
        if not isinstance(node, ast.FunctionDef):
            stack.extend(ast.iter_child_nodes(node))


def lowering(fn, right):
    if isinstance(right, (ast.Tuple, ast.List)):
        return 'literal display, == chain'
    if isinstance(right, ast.Name) and right.id not in {a.arg for a in fn.args.args}:
        values = [n.value for n in own_nodes(fn) if isinstance(n, ast.Assign)
                  for t in n.targets if isinstance(t, ast.Name) and t.id == right.id]
        for kind, name in ((ast.Dict, 'dict-typed local, PyDict_ContainsTF'),
                           (ast.Set, 'set-typed local, PySet_ContainsTF')):
            if values and all(isinstance(v, kind) for v in values):
                return name
    return None


def functions(tree):
    for cls in (n for n in tree.body if isinstance(n, ast.ClassDef)):
        stack = [(f'{cls.name}.{f.name}', f) for f in cls.body if isinstance(f, ast.FunctionDef)]
        while stack:
            qual, fn = stack.pop()
            yield qual, fn
            stack += [(f'{qual}.{n.name}', n) for n in own_nodes(fn) if isinstance(n, ast.FunctionDef)]


source, = sys.argv[1:]
stock = {}
for qual, line, op in SITES:
    stock.setdefault(qual, []).append((line, op))
ours, lowered = {}, []
for qual, fn in functions(ast.parse(open(source).read())):
    found = sorted((cmp.lineno, cmp.col_offset, i, 'in' if isinstance(op, ast.In) else 'not in', right)
                   for cmp in own_nodes(fn) if isinstance(cmp, ast.Compare)
                   for i, (op, right) in enumerate(zip(cmp.ops, cmp.comparators))
                   if isinstance(op, (ast.In, ast.NotIn)))
    for line, _, _, op, right in found:
        how = lowering(fn, right)
        if how:
            lowered.append(f'{qual} {line} `{op}`: {how}')
        else:
            ours.setdefault(qual, []).append((line, op))
failed = []
for qual in sorted(set(stock) | set(ours)):
    s, o = stock.get(qual, []), ours.get(qual, [])
    if [op for _, op in s] != [op for _, op in o]:
        failed.append(f'{qual}: stock {s}, ours {o}')
    else:
        print(f'{qual}: ' + ', '.join(f'{sl} `{op}` -> {ol}' for (sl, op), (ol, _) in zip(s, o)))
for line in lowered:
    print('lowered', line)
for line in failed:
    print('FAIL', line)
print(f'{len(SITES)} stock sites, {sum(map(len, ours.values()))} mapped sites of ours, {len(lowered)} lowered: '
      f'{"FAIL" if failed else "PASS"}')
sys.exit(bool(failed))
