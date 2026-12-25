# RS485 transport for the K2 Plus bus devices (CFS, motor boards and the rest)
# Follows Klipper's klippy/serialhdl.py, Copyright (C) 2016-2021  Kevin O'Connor <kevin@koconnor.net>
# Mirrors stock extras/serial_485_wrapper.cpython-39.so of firmware 1.1.8.0
# (the same file in 1.1.7.0 and 1.1.8.2), its bugs included
# (notes/serial_485_wrapper.decode.md, notes/issues/serial_485_wrapper.md).
#
# This file may be distributed under the terms of the GNU GPLv3 license.
import logging, threading, os
import serial, msgproto, chelper

class error(Exception):
    pass

DefaultMessages_485 = {
    '#addr': 0,
}
TIMEOUT_MAX = 3600
HEAD_POS = 0
ADDR_POS = 1
LEN_POS = 2
STATE_POS = 3
CMD_POS = 4
DATA_POS = 5

class Serialhdl_485(object):
    def __init__(self, reactor, warn_prefix=''):
        self.reactor = reactor
        self.warn_prefix = warn_prefix
        self.serial_dev = None
        self.msgparser = msgproto.MessageParser(warn_prefix=warn_prefix)
        self.ffi_main, self.ffi_lib = chelper.get_ffi()
        self.serialqueue = None
        self.stats_buf = self.ffi_main.new('char[4096]')
        self.lock = threading.Lock()
        self.background_thread = None
        self.handlers = {}
        self.pending_notifications = {}
        self.send_notifications = {}
        self.msgparser._init_messages(DefaultMessages_485)
        self.mutex = reactor.mutex()
    def _bg_thread(self):
        response = self.ffi_main.new('struct pull_message *')
        try:
            val = os.nice(-20)
            logging.info("%scurrent nice = %d", self.warn_prefix, val)
        except:
            logging.info("%snice process failed", self.warn_prefix)
        while 1:
            self.ffi_lib.serial_485_queue_pull(self.serialqueue, response)
            count = response.len
            if count < 0:
                break
            if count > 0:
                try:
                    if response.msg[CMD_POS] == 0xa0:
                        notifications_addr = ''
                    else:
                        notifications_addr = '#addr_' + str(
                            response.msg[ADDR_POS])
                    notifications_cmd = '#cmd_' + str(response.msg[CMD_POS])
                    notifications = notifications_addr + notifications_cmd
                    hdl = (notifications_addr, notifications_cmd)
                except Exception as err:
                    logging.warning(err)
                    continue
                if notifications in self.send_notifications:
                    params = self.msgparser.parse(response.msg[0:count])
                    try:
                        with self.lock:
                            hdl = self.handlers.get(hdl, self.handle_default)
                            hdl(params)
                    except:
                        logging.exception("%sException in serial callback",
                                          self.warn_prefix)
                    try:
                        completion = self.send_notifications.pop(
                            notifications)
                        self.reactor.async_complete(completion, params)
                    except Exception as err:
                        logging.warning(err)
    def _start_session(self, serial_dev, serial_fd_type=b'u'):
        self.serial_dev = serial_dev
        self.serialqueue = self.ffi_main.gc(
            self.ffi_lib.serial_485_queue_alloc(serial_dev.fileno(),
                                                serial_fd_type),
            self.ffi_lib.serial_485_queue_free)
        self.background_thread = threading.Thread(target=self._bg_thread)
        self.background_thread.start()
        return True
    def connect_uart(self, serialport, baud, rts=True):
        logging.info("%s Starting serial connect" % self.warn_prefix)
        start_time = self.reactor.monotonic()
        while 1:
            if self.reactor.monotonic() > start_time + 50.:
                raise error("Unable to connect serial_485")
            try:
                serial_dev = serial.Serial(baudrate=baud, timeout=0,
                                           exclusive=True)
                serial_dev.port = serialport
                serial_dev.rts = rts
                serial_dev.open()
            except (OSError, IOError, serial.SerialException) as e:
                logging.warning("%sUnable to open serial port: %s",
                                self.warn_prefix, e)
                self.reactor.pause(self.reactor.monotonic() + 5.)
                continue
            ret = self._start_session(serial_dev, b'4')
            if ret:
                break
    def disconnect(self):
        if self.serialqueue is not None:
            self.ffi_lib.serial_485_queue_exit(self.serialqueue)
            if self.background_thread is not None:
                self.background_thread.join()
            self.background_thread = self.serialqueue = None
        if self.serial_dev is not None:
            self.serial_dev.close()
            self.serial_dev = None
        for pn in self.send_notifications.values():
            pn.complete(None)
        self.send_notifications.clear()
        # Stock walks the dict it just cleared: pending waiters never complete.
        for key, pn_list in self.send_notifications.items():
            for pn in pn_list:
                pn.complete(None)
        self.pending_notifications.clear()
    def stats(self, eventtime):
        if self.serialqueue is None:
            return ""
        self.ffi_lib.serial_485_queue_get_stats(
            self.serialqueue, self.stats_buf, len(self.stats_buf))
        return str(self.ffi_main.string(self.stats_buf).decode())
    def raw_send(self, cmd):
        self.ffi_lib.serial_485_queue_send(self.serialqueue, cmd, len(cmd))
    def raw_send_wait_ack(self, cmd, notifications, timeout):
        completion = self.reactor.completion()
        self.send_notifications[notifications] = completion
        self.ffi_lib.serial_485_queue_send(self.serialqueue, cmd, len(cmd))
        params = completion.wait(self.reactor.monotonic() + timeout)
        if params is None:
            try:
                self.send_notifications.pop(notifications)
            except Exception as err:
                logging.warning(err)
        return params
    def get_response(self, cmd, timeout, notifications_addr, notifications_cmd,
                     retries_en=True):
        cmd_str = ' '.join(hex(byte) for byte in cmd)
        if retries_en:
            retries = 1 if timeout >= TIMEOUT_MAX else 5
        else:
            retries = 1
        while 1:
            retries -= 1
            logging.info("retries = %d, cmd = %s" % (retries, cmd_str))
            params = self.raw_send_wait_ack(
                cmd, notifications_addr + notifications_cmd,
                timeout if timeout < TIMEOUT_MAX else 1)
            logging.info("cmd[%s] get response or timeout" % cmd_str)
            if params is not None or retries <= 0:
                with self.mutex:
                    completion = self.pending_notifications[
                        notifications_addr + notifications_cmd].pop(0)
                try:
                    self.reactor.async_complete(completion, params)
                except Exception as err:
                    logging.warning(err)
                return params
            logging.warning("do not get response, retries = %d, cmd = %s"
                            % (retries, cmd))
    def register_response(self, callback, notifications_addr,
                          notifications_cmd):
        with self.lock:
            if callback is None:
                del self.handlers[notifications_addr, notifications_cmd]
            else:
                self.handlers[notifications_addr, notifications_cmd] = callback
    def handle_default(self, params):
        logging.warning("%sgot %s", self.warn_prefix, params)

class Serial_485_Wrapper(object):
    def __init__(self, config):
        self.printer = printer = config.get_printer()
        self.name = config.get_name().split()[-1]
        logging.info("serial_485: self.name: %s" % self.name)
        self.printer.add_object("serial_485 " + self.name, self)
        self.reactor = printer.get_reactor()
        self.baud = config.getint('baud', 460800, minval=2400)
        self.serial_port = config.get('serial')
        self.warn_prefix = 'Serial_485: '
        self._serial = Serialhdl_485(self.reactor, self.warn_prefix)
        printer.register_event_handler("klippy:connect", self._connect)
        printer.register_event_handler("klippy:disconnect", self._disconnect)
        printer.register_event_handler("klippy:shutdown", self._shutdown)
        printer.register_event_handler("klippy:firmware_restart",
                                       self._firmware_restart)
        self.gcode = printer.lookup_object('gcode')
        self.gcode.register_command('SERIAL_SEND_STR', self.cmd_485_send_data)
        self.last_params = None
        self.send_list = []
        self.reactor.register_timer(self.send_queue_process, self.reactor.NOW)
    def handle_callback(self, params):
        self.last_params = params
    def _connect(self):
        self._serial.connect_uart(self.serial_port, self.baud)
    def _disconnect(self):
        self._serial.disconnect()
    def _shutdown(self):
        # Stock removes from the list it iterates, so every other entry stays.
        for args in self.send_list:
            self.send_list.remove(args)
        self._serial.disconnect()
    def _firmware_restart(self):
        self._shutdown()
    def register_response(self, cb, notifications_addr, notifications_cmd):
        self._serial.register_response(cb, notifications_addr,
                                       notifications_cmd)
    def cmd_485_send_data(self, gcmd):
        logging.info("gcmd = %s" % gcmd)
        data = gcmd.get_command_parameters().get('STR')
        self._serial.raw_send(data.encode())
    def cmd_send_data_with_response(self, data, timeout, retries_en=True):
        addr = data[ADDR_POS - 1]
        cmd = data[CMD_POS - 1]
        if addr >= 0xfc and addr <= 0xfe and cmd == 0xa0:
            notifications_addr = ''
        else:
            notifications_addr = '#addr_' + str(addr)
        notifications_cmd = '#cmd_' + str(cmd)
        notifications = notifications_addr + notifications_cmd
        completion = self.reactor.completion()
        with self._serial.mutex:
            if notifications in self._serial.pending_notifications:
                self._serial.pending_notifications[notifications].append(
                    completion)
            else:
                self._serial.pending_notifications[notifications] = [completion]
        self.add_send_data(data, timeout, notifications_addr, notifications_cmd,
                           retries_en)
        params = completion.wait()
        if params is None:
            logging.info("cmd_485_send_data_with_response timeout")
            return params
        params_data = ' '.join(hex(byte) for byte in params['#msg'])
        logging.info("cmd_485_send_data_with_response params: %s",
                     params_data)
        return params['#msg']
    def add_send_data(self, *args):
        self.send_list.append(args)
    def send_queue_process(self, eventtime):
        if self.send_list:
            send_list_copy = list(self.send_list)
            for args in send_list_copy:
                self._serial.get_response(*args)  # stock: one exception stops this timer for good
                self.remove_send_data(args)
        return self.reactor.monotonic() + 0.01
    def remove_send_data(self, args):
        if args in self.send_list:
            self.send_list.remove(args)
    def is_exist_in_send_list(self, data, timeout):
        notifications_addr = '#addr_' + str(data[ADDR_POS - 1])
        notifications_cmd = '#cmd_' + str(data[CMD_POS - 1])
        # Stock's 4-tuple never matches the 5-tuples it queues.
        args = (data, timeout, notifications_addr, notifications_cmd)
        return args in self.send_list
