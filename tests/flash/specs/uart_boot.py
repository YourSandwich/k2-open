import ast, os
from devices import UartBoot

DEVICES = {'/dev/ttyS2': UartBoot(**ast.literal_eval(os.environ.get('K2_FLASH_PEER') or '{}')),
           **{f'/dev/ttyS{n}': None for n in (3, 4, 5)}}
