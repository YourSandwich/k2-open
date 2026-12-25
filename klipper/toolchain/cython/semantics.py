# Probe module for notes/cython_build.md: one function per construct whose meaning
# could change once compiled (Cython's language_level, its inlining of builtins); names starting
# with _ are helpers. klipper/toolchain/cython/semantics_run.py runs it twice on the stock interpreter,
# compiled by klipper/toolchain/cython_build.sh and as plain source.
import shadowmod


def int_true_div():
    a, b = 7, 2
    return a / b

def int_true_div_negative():
    a, b = -7, 2
    return a / b

def int_const_div():
    return 7 / 2, -7 / 2, 7.0 / 2, 7 // 2

def int_floor_div():
    a, b = -7, 2
    return a // b, a % b

def literal_types():
    return type('a').__name__, type(b'a').__name__, type(u'a').__name__

def str_of_bytes():
    return str(b'ab')

def bytes_index():
    return b'ab'[0]

def isinstance_str():
    return isinstance(b'a', str), isinstance(u'a', str), isinstance('a', bytes)

def builtin_unicode():
    return unicode('x')

def builtin_basestring():
    return isinstance('x', basestring), isinstance(b'x', basestring)

def builtin_long():
    return long(3), type(long(3)).__name__

def builtin_xrange():
    return list(xrange(3))

def round_half():
    return round(2.5), round(3.5), round(-2.5)

def round_ndigits():
    return round(2.675, 2), round(1.5, 0)

def map_zip_filter_range():
    return (type(map(str, [1])).__name__, type(zip([1], [2])).__name__,
            type(filter(None, [1])).__name__, type(range(3)).__name__)

def dict_views():
    d = {1: 2}
    return type(d.keys()).__name__, type(d.values()).__name__, type(d.items()).__name__

def dict_iteritems_loop():
    return [k for k, v in {1: 2}.iteritems()]

def dict_iteritems_call():
    return {1: 2}.iteritems()

def dict_has_key():
    return {1: 2}.has_key(1)

def mixed_compare_constants():
    return 1 < 'a'

def mixed_compare_variables():
    a, b = 1, 'a'
    return a < b

def none_compare():
    return None < 1

def except_name_after_block():
    try:
        raise ValueError('x')
    except ValueError as err:
        pass
    return repr(err)

def listcomp_variable_leak():
    [item for item in range(3)]
    return item

def print_call(out):
    import sys
    sys.stdout, saved = out, sys.stdout
    try:
        print('a', 'b')
    finally:
        sys.stdout = saved
    return out.getvalue()

def exec_call():
    ns = {}
    exec('x = 1', ns)
    return ns['x']

def genexpr_outer_iterable():
    log = []
    def source():
        log.append('evaluated')
        return [1]
    gen = (x for x in source())
    return list(log)

def zero_arg_super():
    class Base(object):
        def name(self):
            return 'base'
    class Child(Base):
        def name(self):
            return 'child of ' + super().name()
    return Child().name()

def keyword_only_and_fstring(*, value=3):
    return f'{value}'

def nonlocal_counter():
    count = 0
    def bump():
        nonlocal count
        count += 1
    bump()
    return count

def implicit_relative_import():
    return shadowmod.__name__

def _logged(log, name, value):
    log.append(name)
    return value

def _obj(value):
    return value

def max_two_order():
    log = []
    max(_logged(log, 'a', 1), _logged(log, 'b', 2))
    return log

def min_two_order():
    log = []
    min(_logged(log, 'a', 1), _logged(log, 'b', 2))
    return log

def max_three_order():
    log = []
    max(_logged(log, 'a', 1), _logged(log, 'b', 3), _logged(log, 'c', 2))
    return log

def min_three_order():
    log = []
    min(_logged(log, 'a', 2), _logged(log, 'b', 1), _logged(log, 'c', 3))
    return log

def max_min_two_tie_constants():
    return max(1.0, 1), max(1, 1.0), min(1.0, 1), min(1, 1.0)

def max_min_two_tie():
    a, b = _obj(1.0), _obj(1)
    return max(a, b), max(b, a), min(a, b), min(b, a)

def max_min_three_tie():
    a, b, c = _obj(1.0), _obj(1), _obj(True)
    return max(a, b, c), max(c, b, a), min(a, b, c), min(c, b, a)

def max_list_literal_order():
    log = []
    max([_logged(log, 'a', 1), _logged(log, 'b', 2)])
    return log

def max_tuple_literal_order():
    log = []
    max((_logged(log, 'a', 1), _logged(log, 'b', 2)))
    return log

def max_key_order():
    log = []
    max(_logged(log, 'a', 1), _logged(log, 'b', 2), key=abs)
    return log

def max_iterable_tie():
    values = [_obj(1.0), _obj(1)]
    return max(values), min(values)
