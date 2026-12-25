import ast, os
from devices import Rs485Bus

DEVICES = {'/dev/ttyS5': Rs485Bus(**ast.literal_eval(os.environ.get('K2_FLASH_PEER') or "{'nodes': []}")),
           **{f'/dev/ttyS{n}': None for n in (2, 3, 4)}}
