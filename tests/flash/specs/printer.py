import ast, os
from devices import Relay, Rs485Bus, Transparent, UartBoot

peer = ast.literal_eval(os.environ.get('K2_FLASH_PEER') or '{}')
mcu0, noz0, extruder = (peer.get(k, {}) for k in ('mcu0', 'noz0', 'extruder'))
inner = None if extruder is None else UartBoot(**extruder)
line = Relay if peer.get('relay') else Transparent
DEVICES = {'/dev/ttyS2': None if mcu0 is None else UartBoot(**mcu0),
           '/dev/ttyS3': None if noz0 is None else line(UartBoot(**noz0), inner),
           '/dev/ttyS4': None,
           '/dev/ttyS5': Rs485Bus(**peer.get('bus', {'nodes': []}))}
