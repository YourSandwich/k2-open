"""Connect to an MCU as klippy does, compare its identify data, replay config commands.

usage: mcu_probe.py <port> <baud, 0 for a pipe> <expected.dict> [commands.txt]
Runs on the stock interpreter inside the rootfs; unhandled MCU messages are logged by stock serialhdl.
"""
import logging, sys

sys.path.insert(0, '/usr/share/klipper/klippy')
import reactor, serialhdl

port, baud, expected = sys.argv[1], int(sys.argv[2]), sys.argv[3]
commands = open(sys.argv[4]).read().splitlines() if len(sys.argv) > 4 else []
logging.basicConfig(level=logging.INFO, stream=sys.stdout, format='%(message)s')


def probe(eventtime):
    ser = serialhdl.SerialReader(main, warn_prefix='probe: ')
    if baud:
        ser.connect_uart(port, baud)
    else:
        ser.connect_pipe(port)
    identify = ser.get_msgparser().raw_identify_data
    print(f'identify {len(identify)} B, equal to {expected}: {identify == open(expected, "rb").read()}')
    for line in commands:
        print('send', line)
        ser.send(line)
    print('get_config ->', ser.send_with_response('get_config', 'config'))
    main.pause(main.monotonic() + 1.)
    ser.disconnect()
    main.end()


main = reactor.Reactor()
main.register_callback(probe)
main.run()
